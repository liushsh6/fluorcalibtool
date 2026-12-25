#include "edition.hpp"
#include "database/codec/ItemPackageCodec.h"
#include "database/store/ItemRepository.h"
#include "middle/service/ItemEditSession.h"
#include "public/qrcode/QrCodeSrv.h"
#include "settings/AppConfig.h"
#include "settings/DbgCfg.h"
#include "settings/LogCfg.h"
#include "settings/SysCfg.h"
#include "widgets/page/HomePageWgt.h"
#include "widgets/page/MeasPageWgt.h"
#include "widgets/page/CardPageWgt.h"
#include "widgets/page/CalibPageWgt.h"
#include "widgets/page/DebugPageWgt.h"
#include "widgets/widget/MainWindow.h"
#include <QAction>
#include <QApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QMessageBox>
#include <QPointer>
#include <QGroupBox>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTableView>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QToolButton>

class EditionUiTest : public QObject {
  Q_OBJECT
private slots:
  void editionWorkflow() {
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    cfg::App::instance().setFileName(temp.filePath("settings.ini"));
    cfg::App::instance().createSettings<SysCfg>("System");
    cfg::App::instance().createSettings<DbgCfg>("Debug");
    cfg::App::instance().createSettings<LogCfg>("Logger");
    MainWindow window(nullptr, temp.path());
    window.show();
    QCoreApplication::processEvents();
    auto *home = window.findChild<HomePageWgt *>();
    auto *experiment = window.findChild<MeasPageWgt *>();
    auto *fitting = window.findChild<CalibPageWgt *>();
    auto *card = window.findChild<CardPageWgt *>();
    auto *debug = window.findChild<DebugPageWgt *>();
    auto *stack = window.findChild<QStackedWidget *>("stackedWidget");
    auto *menu = window.findChild<QMenu *>("menuFile");
    auto *itemButton = window.findChild<QToolButton *>("tbtnItem");
    auto *debugButton = window.findChild<QToolButton *>("tbtnDebug");
    auto *strip = window.findChild<QWidget *>("stripBar");
    QVERIFY(home && experiment && fitting && card && debug && stack && menu &&
            itemButton && debugButton && strip);
    const bool lite = FLUORCALIBTOOL_LITE;
    auto *about = window.findChild<QAction *>("actionAbout");
    QVERIFY(about);
    QCOMPARE(about->text(), QString::fromUtf8("关于"));
    QCOMPARE(menu->menuAction()->isVisible(), !lite);
    QCOMPARE(itemButton->isHidden(), lite);
    QCOMPARE(debugButton->isHidden(), lite);
    QCOMPARE(debugButton->isEnabled(), !lite);
    QCOMPARE(strip->isHidden(), lite);
    QCOMPARE(experiment->findChild<QGroupBox *>("groupBox_7")->isHidden(), lite);
    QCOMPARE(fitting->findChild<QWidget *>("formulaPane")->isHidden(), lite);
    QCOMPARE(card->findChild<QGroupBox *>("groupBoxCard")->isHidden(), lite);
    QCOMPARE(card->findChild<QGroupBox *>("groupBox")->isHidden(), lite);
    QCOMPARE(debug->findChild<QPushButton *>("btnAsNewReagent")->isHidden(), lite);
    auto *table = home->findChild<QTableView *>("tableView");
    QVERIFY(table);
    QCOMPARE(table->isColumnHidden(3), lite);
    QCOMPARE(table->isColumnHidden(5), lite);
    auto *button = home->findChild<QPushButton *>("btnImportQr");
    QCOMPARE(button != nullptr, lite);
    QCOMPARE(home->findChild<QPushButton *>("btnAdd")->isHidden(), lite);
    QCOMPARE(home->findChild<QPushButton *>("btnImportProject")->isHidden(), lite);
    QCOMPARE(home->findChild<QPushButton *>("btnExportProject")->isHidden(), lite);
    auto *action = window.findChild<QAction *>("actionImportQr");
    QVERIFY(action);
    QCOMPARE(action->isEnabled(), !lite);

    auto item = makeDefaultItemPo();
    item.name = QStringLiteral("EditionTest");
    item.code = QStringLiteral("EDITION");
    item.batchNumber = QStringLiteral("Batch");
    TemporaryIdAllocator ids(item);
    FittingPo curve;
    curve.id = ids.next();
    curve.name = QStringLiteral("Curve");
    curve.coefficients = calibfit::Coefficients{};
    curve.coefficients->scalar_count = 2;
    curve.coefficients->scalars[0] = 1;
    item.curves.append(curve);
    item.rangeProfiles[0].name = QStringLiteral("Range");
    item.rangeProfiles[0].ranges = {{0, 100, "normal", true}};
    item.bindings.append({item.subItems[0].id, item.sampleTypes[0].id,
                          curve.id, item.rangeProfiles[0].id});
    QByteArray data;
    QString error;
    QVERIFY2(ItemPackageCodec::encodeQr(item, data, &error), qPrintable(error));
    std::string imageError;
    const auto path = temp.filePath("import.png");
    QCOMPARE(QrCodeSrv::writeQrCode(data.toStdString(), path.toStdString(), imageError), 0);
    bool dialogOpened = false;
    QPointer<QFileDialog> observedDialog;
    int ticks = 0;
    QTimer timer;
    connect(&timer, &QTimer::timeout, this, [&] {
      for (auto *w : QApplication::topLevelWidgets()) {
        if (!w->isVisible()) continue;
        if (auto *message = qobject_cast<QMessageBox *>(w)) {
          QTest::qFail(qPrintable(message->text()), __FILE__, __LINE__);
          message->reject();
          return;
        }
        if (auto *d = qobject_cast<QFileDialog *>(w)) {
          dialogOpened = true;
          if (observedDialog != d) {
            observedDialog = d;
            d->setDirectory(QFileInfo(path).absolutePath());
            return;
          }
          if (++ticks > 40) {
            QTest::qFail("QR file selection did not complete", __FILE__, __LINE__);
            d->reject();
            return;
          }
          auto *filename = d->findChild<QLineEdit *>("fileNameEdit");
          auto *box = d->findChild<QDialogButtonBox *>();
          auto *open = box ? box->button(QDialogButtonBox::Open) : nullptr;
          if (filename && open) {
            filename->setText(path);
            if (ticks == 1)
              fprintf(stderr, "QR picker directory=%s file=%s selected=%s enabled=%d\n",
                      qPrintable(d->directory().absolutePath()), qPrintable(filename->text()),
                      qPrintable(d->selectedFiles().join(",")), int(open->isEnabled()));
            if (open->isEnabled())
              open->click();
          } else {
            d->selectFile(path);
            QMetaObject::invokeMethod(d, "accept", Qt::QueuedConnection);
          }
          return;
        }
      }
    });
    timer.start(100);
    if (lite) button->click(); else action->trigger();
    timer.stop();
    QVERIFY(dialogOpened);
    auto &session = ItemEditSession::instance();
    QVERIFY(session.hasItem());
    QCOMPARE(session.current().name, item.name);
    QCOMPARE(ItemRepository::instance().count(), qint64(1));
    QCOMPARE(itemButton->isEnabled(), !lite);
    QCOMPARE(table->isColumnHidden(3), lite);
    QCOMPARE(table->isColumnHidden(5), lite);

    auto navigate = [&](int id) {
      return QMetaObject::invokeMethod(&window, "switchPage", Q_ARG(int, id));
    };
    QVERIFY(navigate(EItem));
    QCOMPARE(stack->currentIndex(), int(lite ? EHome : EItem));
    QVERIFY(navigate(ETest));
    QCOMPARE(stack->currentIndex(), int(ETest));
    QCOMPARE(strip->isHidden(), lite);
    QVERIFY(navigate(EFitting));
    QCOMPARE(stack->currentIndex(), int(EFitting));
    QCOMPARE(strip->isHidden(), lite);
    QVERIFY(navigate(EGenerate));
    QCOMPARE(stack->currentIndex(), int(EGenerate));
    QCOMPARE(strip->isHidden(), lite);
    QVERIFY(!card->findChild<QLabel *>("lblCode")->pixmap(Qt::ReturnByValue).isNull());
    QVERIFY(navigate(EDebug));
    QCOMPARE(stack->currentIndex(), int(lite ? EGenerate : EDebug));
    QCOMPARE(strip->isHidden(), lite);
    QCOMPARE(debugButton->isEnabled(), !lite);
    QVERIFY(navigate(EHome));
    QCOMPARE(strip->isHidden(), lite);
    DeviceServer::instance().stop();
    session.clear();
  }
};
QTEST_MAIN(EditionUiTest)
#include "EditionUiTest.moc"
