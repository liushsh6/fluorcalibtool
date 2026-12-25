#include "edition.hpp"
#include "database/calibfit/fluor/SignalAnalyzer.h"
#include "database/store/DatabaseInitializer.hpp"
#include "database/store/ItemRepository.h"
#include "middle/service/ItemEditSession.h"
#include "public/network/CmdFrame.h"
#include "public/network/DeviceServer.h"
#include "public/settings/DbgCfg.h"
#include "public/settings/LogCfg.h"
#include "public/settings/SysCfg.h"
#include "signal.pb.h"
#include "widgets/page/DebugPageWgt.h"
#include "widgets/page/MeasPageWgt.h"
#include "widgets/widget/MainWindow.h"
#include "widgets/widget/StripRangeWgt.h"
#include "widgets/widget/TableViewClipboard.h"

#include <QAbstractButton>
#include <QApplication>
#include <QChartView>
#include <QStringList>
#include <QFile>
#include <QLegendMarker>
#include <QLegend>
#include <QLineSeries>
#include <QListWidget>
#include <QMessageBox>
#include <QMouseEvent>
#include <QNetworkDatagram>
#include <QNetworkProxy>
#include <QPersistentModelIndex>
#include <QPointer>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableView>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QUdpSocket>
#include <QtEndian>
#include <QtTest>
#include <QxDao/QxSqlDatabase.h>
#include <array>

class MeasurementWorkflowTest : public QObject {
  Q_OBJECT

public:
  static void initMain() {
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
  }

private:
  QTemporaryDir directory;
  DeviceServer &server = DeviceServer::instance();
  QUdpSocket *listener = nullptr;
  QTcpServer *acceptor = nullptr;
  QUdpSocket discovery;
  QTcpSocket device;
  QByteArray received;
  QMessageBox::StandardButton expectedAnswer = QMessageBox::NoButton;

  static QByteArray frame(const google::protobuf::Message &message) {
    const auto payload = message.SerializeAsString();
    CmdFrame packet;
    if (!packet.setPayload(payload.data(), int(payload.size())))
      return {};
    char bytes[CmdFrame::MAX_FRAME_LEN];
    int size = sizeof(bytes);
    return packet.cobsStream(bytes, &size) ? QByteArray(bytes, size)
                                           : QByteArray();
  }
  void connectInstrument() {
    server.stop();
    device.abort();
    discovery.close();
    received.clear();
    QVERIFY(listener->bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(acceptor->listen(QHostAddress::LocalHost, 0));
    QVERIFY(discovery.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    fluor::Client::UdpProbe probe;
    probe.set_version(1);
    probe.set_device("Desktop");
    probe.set_serial_number("workflow-device");
    const auto bytes = frame(probe);
    QCOMPARE(discovery.writeDatagram(bytes, QHostAddress::LocalHost,
                                     listener->localPort()),
             qint64(bytes.size()));
    QTRY_VERIFY_WITH_TIMEOUT(discovery.hasPendingDatagrams(), 1000);
    discovery.receiveDatagram();
    device.setProxy(QNetworkProxy::NoProxy);
    device.connectToHost(QHostAddress::LocalHost, acceptor->serverPort());
    // The server can accept before the client processes its connected event.
    // The idle-frame test writes immediately, without waiting for a request.
    QTRY_COMPARE_WITH_TIMEOUT(device.state(), QAbstractSocket::ConnectedState,
                              1000);
    QTRY_COMPARE_WITH_TIMEOUT(server.clients().size(), 1, 1000);
    QCOMPARE(server.clients().first().sendPort, device.localPort());
    QCOMPARE(server.clients().first().serialNumber,
             QStringLiteral("workflow-device"));
  }
  fluor::Server::Msg request() {
    const bool arrived = QTest::qWaitFor(
        [&] {
          received += device.readAll();
          return received.contains('\0');
        },
        1000);
    if (!arrived) {
      QTest::qFail("No acquisition command arrived at the instrument", __FILE__,
                   __LINE__);
      return {};
    }
    const int length = received.indexOf('\0') + 1;
    const auto bytes = received.left(length);
    received.remove(0, length);
    CmdFrame packet;
    int consumed = bytes.size();
    char payload[CmdFrame::MAX_PAYLOAD_LEN];
    int payloadLength = sizeof(payload);
    fluor::Server::Msg message;
    if (!packet.setCobsStream(bytes.constData(), &consumed) ||
        consumed != bytes.size() || !packet.payload(payload, &payloadLength) ||
        !message.ParseFromArray(payload, payloadLength))
      QTest::qFail("Acquisition command is not a valid protocol frame",
                   __FILE__, __LINE__);
    return message;
  }
  static std::vector<uint16_t> samples(int increment = 0) {
    std::vector<uint16_t> values(600, 20);
    for (int peak = 0; peak < 6; ++peak)
      for (int offset = -20; offset <= 20; ++offset)
        values[size_t(peak * 100 + 40 + offset)] =
            uint16_t(20 + (21 - qAbs(offset)) * (5 + peak + increment));
    return values;
  }
  void sendScan(int increment = 0, uint32_t pointCount = 600,
                bool compressed = false) {
    const auto values = samples(increment);
    QByteArray payload(int(values.size() * sizeof(uint16_t)), '\0');
    for (int i = 0; i < int(values.size()); ++i)
      qToLittleEndian<quint16>(values[size_t(i)],
                               reinterpret_cast<uchar *>(payload.data()) +
                                   i * sizeof(uint16_t));
    fluor::Client::Msg response;
    response.set_version(1);
    auto *scan = response.mutable_signal_acq();
    scan->set_sample_count(pointCount);
    scan->set_compressed(compressed);
    scan->set_data_le(payload.constData(), payload.size());
    const auto bytes = frame(response);
    QCOMPARE(device.state(), QAbstractSocket::ConnectedState);
    QCOMPARE(device.write(bytes), qint64(bytes.size()));
  }
  static ItemPo fixture(int algorithm = 0) {
    auto item = makeDefaultItemPo();
    item.name = item.code = QStringLiteral("Workflow%1").arg(algorithm);
    item.batchNumber = QStringLiteral("B");
    item.collectingPoints = 600;
    item.peakAlgor = algorithm;
    item.peaks.clear();
    for (int peak = 0; peak < 6; ++peak)
      item.peaks.append({PeakType(peak), peak * 100 + 5, peak * 100 + 75, 10});
    item.subItems[0].formulaType = qint64(FormulaType::P1Only);
    TemporaryIdAllocator ids(item);
    item.sampleTypes.append({ids.next(), SampType::Serum});
    return item;
  }
  static int firstVisibleColumn(QTableView *table) {
    for (int column = 0; column < table->model()->columnCount(); ++column)
      if (!table->isColumnHidden(column))
        return column;
    return -1;
  }
  static QVector<int> visibleColumns(QTableView *table) {
    QVector<int> columns;
    for (int column = 0; column < table->model()->columnCount(); ++column)
      if (!table->isColumnHidden(column))
        columns.append(column);
    return columns;
  }
  static QVector<QtCharts::QLineSeries *> waves(QtCharts::QChartView *chart) {
    QVector<QtCharts::QLineSeries *> result;
    for (auto *series : chart->chart()->series())
      if (auto *line = qobject_cast<QtCharts::QLineSeries *>(series))
        if (line->count() == 600)
          result.append(line);
    return result;
  }
  auto answerPrompt(QMessageBox::StandardButton answer) {
    return QScopedValueRollback<QMessageBox::StandardButton>(expectedAnswer,
                                                            answer);
  }
  bool eventFilter(QObject *object, QEvent *event) override {
    if (event->type() == QEvent::Show) {
      if (auto *box = qobject_cast<QMessageBox *>(object)) {
        // A modal warning runs its own event loop. Report its text instead of
        // leaving an unattended runner blocked until the CTest timeout.
        QTimer::singleShot(0, box, [this, box] {
          if (!box->isVisible())
            return;
          auto *button = box->button(expectedAnswer);
          expectedAnswer = QMessageBox::NoButton;
          if (button) {
            button->click();
          } else {
            QTest::qFail(qPrintable("Unexpected dialog: " + box->text()),
                         __FILE__, __LINE__);
            box->reject();
          }
        });
      }
    }
    return QObject::eventFilter(object, event);
  }
  static QStringList csvCells(const QString &line) {
    QStringList cells;
    QString cell;
    bool quoted = false;
    for (int i = 0; i < line.size(); ++i) {
      const auto c = line.at(i);
      if (c == QLatin1Char('"')) {
        if (quoted && i + 1 < line.size() && line.at(i + 1) == c) {
          cell += c;
          ++i;
        } else
          quoted = !quoted;
      } else if (c == QLatin1Char(',') && !quoted) {
        cells.append(cell);
        cell.clear();
      } else if (c != QLatin1Char('\r'))
        cell += c;
    }
    cells.append(cell);
    return cells;
  }

private slots:
  void initTestCase() {
    qRegisterMetaType<EntityId>("EntityId");
    qRegisterMetaType<uint32_t>("uint32_t");
    qputenv("XDG_DATA_HOME", directory.filePath("appdata").toUtf8());
    QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::NoProxy));
    cfg::App::instance().setFileName(directory.filePath("test.ini"));
    cfg::App::instance().createSettings<DbgCfg>("debug");
    cfg::App::instance().createSettings<LogCfg>("log");
    cfg::App::instance().createSettings<SysCfg>("sys");
    TableViewClipboard::install(qApp);
    qApp->installEventFilter(this);
    qx::QxSqlDatabase::getSingleton()->setTraceSqlQuery(false);
    listener = server.findChild<QUdpSocket *>();
    acceptor = server.findChild<QTcpServer *>();
    QVERIFY(listener && acceptor);
    QString error;
    QVERIFY2(DatabaseInitializer::createTables(
                 directory.filePath("database_v2.db"), &error),
             qPrintable(error));
  }
  void init() { connectInstrument(); }
  void cleanup() {
    server.stop();
    device.abort();
    ItemEditSession::instance().clear();
    qInstallMessageHandler(nullptr);
  }
  void acquisitionThroughSaveReloadAndExport_data() {
    QTest::addColumn<int>("algorithm");
    for (int algorithm = 0; algorithm < 14; ++algorithm)
      QTest::newRow(qPrintable(QString::number(algorithm))) << algorithm;
  }
  void acquisitionThroughSaveReloadAndExport() {
    QFETCH(int, algorithm);
    auto &session = ItemEditSession::instance();
    QVERIFY(session.create(fixture(algorithm)));
    MeasPageWgt page;
    page.onEnter(ETest);
    page.resize(1480, 850);
    page.show();
    auto *solutions = page.findChild<QListWidget *>("listSlobIndex");
    auto *data = page.findChild<QTableView *>("tableViewData");
    auto *result = page.findChild<QTableView *>("tableViewResult");
    auto *stats = page.findChild<QTableView *>("tableViewStatis");
    auto *chart = page.findChild<QtCharts::QChartView *>();
    auto *measure = page.findChild<QPushButton *>("btnMeasure");
    QVERIFY(solutions && data && result && stats && chart && measure);
    solutions->setCurrentRow(1);
    page.findChild<QSpinBox *>("sbxCount")->setValue(2);
    page.findChild<QSpinBox *>("sbxInterval")->setValue(2);
    QSignalSpy states(&server, &DeviceServer::acquisitionStateChanged);
    QTest::mouseClick(measure, Qt::LeftButton);
    const auto command = request();
    QCOMPARE(command.version(), uint32_t(1));
    QVERIFY(command.has_signal_acq());
    QCOMPARE(command.signal_acq().point_count(), uint32_t(600));
    QCOMPARE(command.signal_acq().repeat_count(), uint32_t(2));
    QCOMPARE(command.signal_acq().interval_ms(), uint32_t(2000));
    sendScan();
    QTRY_COMPARE_WITH_TIMEOUT(data->model()->rowCount(), 1, 1500);
    QCOMPARE(data->model(), result->model());
    QCOMPARE(data->selectionModel(), result->selectionModel());
    QCOMPARE(visibleColumns(data).size(), 600);
    QCOMPARE(visibleColumns(result).size(), 7);
    const int resultColumn = firstVisibleColumn(result);
    QVERIFY(resultColumn >= 0);
    data->setCurrentIndex(data->model()->index(0, 0));
    data->selectRow(0);
    const QPersistentModelIndex firstRow(data->model()->index(0, 0));
    const auto waveList = waves(chart);
    QCOMPARE(waveList.size(), 1);
    QPointer<QtCharts::QLineSeries> firstWave(waveList.first());
    const auto markers = chart->chart()->legend()->markers(firstWave);
    QCOMPARE(markers.size(), 1);
    QVERIFY(QMetaObject::invokeMethod(markers.first(), "clicked"));
    QVERIFY(!firstWave->isVisible());
    sendScan(1);
    QTRY_COMPARE_WITH_TIMEOUT(data->model()->rowCount(), 2, 1500);
    QVERIFY(firstRow.isValid());
    QVERIFY(firstWave);
    QVERIFY(!firstWave->isVisible());
    QCOMPARE(data->selectionModel()->selectedRows().size(), 1);
    QCOMPARE(result->currentIndex().row(), 0);
    QCOMPARE(states.count(), 2);
    QVERIFY(!server.isAcquiring());
    std::array<PeakInfo, 6> peaks{};
    for (int peak = 0; peak < int(peaks.size()); ++peak) {
      const auto &configured = session.current().peaks.at(peak);
      peaks[size_t(peak)] = {
          PeakType(configured.peakType), uint32_t(configured.startPos),
          uint32_t(configured.endPos), uint32_t(configured.number)};
    }
    SignalAnalyzer analyzer;
    analyzer.setPeakInfo(peaks.data(), peaks.size());
    double total = 0;
    for (int row = 0; row < 2; ++row) {
      const auto values = samples(row);
      QVERIFY(
          analyzer.analyze(values.data(), values.size(), PeakAlgor(algorithm)));
      const double expected = analyzer.peakResultBy(PeakType::PT_C);
      QCOMPARE(result->model()->index(row, resultColumn).data().toDouble(),
               expected);
      QCOMPARE(data->model()->index(row, 40).data().toInt(),
               int(values.at(40)));
      total += expected;
    }
    QVERIFY(qAbs(stats->model()->index(0, 0).data().toDouble() - total / 2) <
            qMax(1.0, qAbs(total)) * 1e-14);
    for (auto *table : {data, result}) {
      const auto copied = TableViewClipboard::selectedText(table);
      QVERIFY(!copied.isEmpty());
      const auto columns = visibleColumns(table);
      const auto cells = copied.split(QLatin1Char('\t'));
      QCOMPARE(cells.size(), columns.size());
      for (int i = 0; i < columns.size(); ++i)
        QCOMPARE(cells.at(i), table->model()->index(0, columns.at(i))
                                  .data(Qt::DisplayRole).toString());
    }
    const auto temporary = firstRow.data(Qt::UserRole).toLongLong();
    QVERIFY(temporary < 0);
    QVERIFY(page.save());
    const auto identity = session.current().id;
    const auto savedRow = firstRow.data(Qt::UserRole).toLongLong();
    QVERIFY(savedRow > 0);
    QVERIFY(firstRow.isValid());
    QCOMPARE(session.current().measurements.at(0).id, savedRow);
    QCOMPARE(result->selectionModel()->selectedRows().size(), 1);
    QVERIFY(firstWave);
    QVERIFY(!firstWave->isVisible());
    const auto path = directory.filePath(QString("flow%1.csv").arg(algorithm));
    QString error;
    QVERIFY2(page.exportData(path, &error), qPrintable(error));
    QFile csv(path);
    QVERIFY(csv.open(QIODevice::ReadOnly));
    const auto lines = QString::fromUtf8(csv.readAll()).split('\n');
    const int results = lines.indexOf(QStringLiteral("\"计算结果\""));
    QVERIFY(results >= 0);
    for (int row = 0; row < 2; ++row) {
      const auto cells = csvCells(lines.at(results + 2 + row));
      QCOMPARE(cells.size(), 8);
      for (int column = 0; column < 7; ++column)
        QCOMPARE(cells.at(column + 1).toDouble(),
                 result->model()
                     ->index(row, resultColumn + column)
                     .data()
                     .toDouble());
    }
    QVERIFY(page.onLeave(EItem));
    QVERIFY2(session.open(identity, &error), qPrintable(error));
    page.onEnter(ETest);
    QCOMPARE(data->model()->rowCount(), 2);
    QCOMPARE(data->model()->index(0, 0).data(Qt::UserRole).toLongLong(),
             savedRow);
    QCOMPARE(data->model()->index(0, 40).data().toInt(), int(samples().at(40)));
    QVERIFY(page.onLeave(EHome));
  }
  void filtersDeleteAndCancelLeavePreserveTheRightRecords() {
    auto &session = ItemEditSession::instance();
    auto doc = fixture();
    doc.name = doc.code = "FilteredFlow";
    QVERIFY(session.create(doc));
    MeasPageWgt page;
    page.onEnter(ETest);
    page.show();
    auto *samplesList = page.findChild<QListWidget *>("listSampType");
    auto *solutions = page.findChild<QListWidget *>("listSlobIndex");
    auto *data = page.findChild<QTableView *>("tableViewData");
    auto *result = page.findChild<QTableView *>("tableViewResult");
    auto *measure = page.findChild<QPushButton *>("btnMeasure");
    QVERIFY(samplesList && solutions && data && result && measure);
    for (int sample = 0; sample < 2; ++sample) {
      samplesList->setCurrentRow(sample);
      solutions->setCurrentRow(sample + 1);
      // An idle/late waveform must not create a record for the new selection.
      sendScan(9);
      QTest::qWait(50);
      QCOMPARE(device.state(), QAbstractSocket::ConnectedState);
      QCOMPARE(server.clients().size(), 1);
      QCOMPARE(session.current().measurements.size(), sample);
      QTest::mouseClick(measure, Qt::LeftButton);
      QVERIFY(request().has_signal_acq());
      sendScan(sample);
      QTRY_COMPARE_WITH_TIMEOUT(session.current().measurements.size(),
                                sample + 1, 1000);
      QCOMPARE(data->model()->rowCount(), 1);
    }
    solutions->setCurrentRow(0);
    QCOMPARE(data->model()->rowCount(), 1);
    solutions->setCurrentRow(1);
    QCOMPARE(data->model()->rowCount(), 0);
    samplesList->setCurrentRow(0);
    QCOMPARE(data->model()->rowCount(), 1);
    data->selectRow(0);
    {
      auto answer = answerPrompt(QMessageBox::Cancel);
      QVERIFY(!page.onLeave(EHome));
    }
    QCOMPARE(samplesList->currentRow(), 0);
    QCOMPARE(solutions->currentRow(), 1);
    QCOMPARE(result->selectionModel()->selectedRows().size(), 1);
    QTest::mouseClick(measure, Qt::LeftButton);
    QVERIFY(request().has_signal_acq());
    sendScan(2);
    QTRY_COMPARE_WITH_TIMEOUT(data->model()->rowCount(), 2, 1000);
    QCOMPARE(session.current().measurements.size(), 3);
    {
      auto answer = answerPrompt(QMessageBox::Yes);
      QTest::mouseClick(page.findChild<QPushButton *>("btnDelRows"),
                        Qt::LeftButton);
    }
    QCOMPARE(data->model()->rowCount(), 1);
    QCOMPARE(session.current().measurements.size(), 2);
    samplesList->setCurrentRow(1);
    solutions->setCurrentRow(0);
    QCOMPARE(data->model()->rowCount(), 1);
    {
      auto answer = answerPrompt(QMessageBox::Yes);
      QTest::mouseClick(page.findChild<QPushButton *>("btnClearAll"),
                        Qt::LeftButton);
    }
    QCOMPARE(data->model()->rowCount(), 0);
    QCOMPARE(session.current().measurements.size(), 1);
    {
      auto answer = answerPrompt(QMessageBox::Save);
      QVERIFY(page.onLeave(EHome));
    }
    const auto count = session.current().measurements.size();
    sendScan(3);
    QTest::qWait(30);
    QCOMPARE(session.current().measurements.size(), count);
  }
  void mainWindowDragAfterMeasurementAndDisconnectRecovery() {
    if (FLUORCALIBTOOL_LITE) QSKIP("Debug page is unavailable in the lite edition.");
    MainWindow window(nullptr, directory.path());
    connectInstrument();
    QVERIFY(QMetaObject::invokeMethod(&window, "switchPage",
                                      Q_ARG(int, int(EDebug))));
    window.show();
    auto *page = window.findChild<DebugPageWgt *>();
    auto *strip = window.findChild<StripRangeWgt *>();
    QVERIFY(page && strip);
    auto *data = page->findChild<QTableView *>("tableViewData");
    auto *result = page->findChild<QTableView *>("tableViewResult");
    auto *chart = page->findChild<QtCharts::QChartView *>();
    auto *measure = page->findChild<QPushButton *>("btnTest");
    QVERIFY(page && strip && data && result && chart && measure);
    page->findChild<QSpinBox *>("sbxCount")->setValue(1);
    QTest::mouseClick(measure, Qt::LeftButton);
    QVERIFY(request().has_signal_acq());
    QVERIFY(!window.isEnabled());
    sendScan();
    QTRY_COMPARE_WITH_TIMEOUT(data->model()->rowCount(), 1, 1000);
    QVERIFY(window.isEnabled());
    data->setCurrentIndex(data->model()->index(0, 0));
    data->selectRow(0);
    QSignalSpy committed(strip, &StripRangeWgt::rangeCommitted);
    QSignalSpy previewed(strip, &StripRangeWgt::rangePreviewed);
    QPointer<QtCharts::QLineSeries> wave(waves(chart).first());
    const QPersistentModelIndex row(data->model()->index(0, 0));
    for (int iteration = 0; iteration < 5; ++iteration) {
      const auto before = page->peakRanges().first();
      const int resultColumn = firstVisibleColumn(result);
      const auto value = result->model()->index(0, resultColumn).data();
      const qreal width = strip->width() - 140;
      const QPoint from(qRound(46 + width * (before.startPos + before.endPos) /
                                        (2.0 * page->pointCount())),
                        50);
      const QPoint to =
          from + QPoint(qRound(width * 5 / page->pointCount()), 0);
      QTest::mousePress(strip, Qt::LeftButton, Qt::NoModifier, from);
      QMouseEvent movement(QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton,
                           Qt::NoModifier);
      QApplication::sendEvent(strip, &movement);
      QCoreApplication::processEvents();
      QCOMPARE(committed.count(), iteration);
      QCOMPARE(page->peakRanges().first().startPos, before.startPos);
      QCOMPARE(result->model()->index(0, resultColumn).data(), value);
      QVERIFY(previewed.count() > iteration);
      QTest::mouseRelease(strip, Qt::LeftButton, Qt::NoModifier, to);
      QCOMPARE(committed.count(), iteration + 1);
      QCOMPARE(page->peakRanges().first().startPos,
               committed.last().at(1).toInt());
      QCoreApplication::processEvents();
      QVERIFY(!window.grab().isNull());
      QVERIFY(row.isValid());
      QVERIFY(wave);
      QCOMPARE(data->selectionModel()->selectedRows().size(), 1);
      QCOMPARE(result->currentIndex().row(), 0);
    }
    for (int invalidFrame = 0; invalidFrame < 2; ++invalidFrame) {
      QTest::mouseClick(measure, Qt::LeftButton);
      QVERIFY(request().has_signal_acq());
      QVERIFY(!window.isEnabled());
      auto answer = answerPrompt(QMessageBox::Ok);
      sendScan(0, invalidFrame == 0 ? 601 : 600, invalidFrame == 1);
      QTRY_VERIFY_WITH_TIMEOUT(window.isEnabled(), 1000);
      QVERIFY(!server.isAcquiring());
      QCOMPARE(data->model()->rowCount(), 1);
      QVERIFY(row.isValid());
      QVERIFY(server.clients().isEmpty());
      connectInstrument();
    }
    page->findChild<QSpinBox *>("sbxCount")->setValue(2);
    QTest::mouseClick(measure, Qt::LeftButton);
    QVERIFY(request().has_signal_acq());
    sendScan(1);
    QTRY_COMPARE_WITH_TIMEOUT(data->model()->rowCount(), 2, 1000);
    QVERIFY(!window.isEnabled());
    {
      auto answer = answerPrompt(QMessageBox::Ok);
      device.abort();
      QTRY_VERIFY_WITH_TIMEOUT(window.isEnabled(), 1000);
    }
    QVERIFY(!server.isAcquiring());
    QCOMPARE(data->model()->rowCount(), 2);
    {
      auto answer = answerPrompt(QMessageBox::Yes);
      QTest::mouseClick(page->findChild<QPushButton *>("btnDelRows"),
                        Qt::LeftButton);
    }
    QCOMPARE(data->model()->rowCount(), 1);
    {
      auto answer = answerPrompt(QMessageBox::Yes);
      QTest::mouseClick(page->findChild<QPushButton *>("btnClearAll"),
                        Qt::LeftButton);
    }
    QCOMPARE(data->model()->rowCount(), 0);
    QVERIFY(!window.grab().isNull());
  }
};

QTEST_MAIN(MeasurementWorkflowTest)
#include "MeasurementWorkflowTest.moc"
