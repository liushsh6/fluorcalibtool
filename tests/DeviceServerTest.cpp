#include <QtTest>
#include <QNetworkDatagram>
#include <QNetworkProxy>
#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUdpSocket>

#include "public/network/CmdFrame.h"
#include "public/network/DeviceServer.h"
#include "signal.pb.h"

class DeviceServerTest : public QObject {
  Q_OBJECT

  DeviceServer &m_server = DeviceServer::instance();
  QUdpSocket *m_udp = nullptr;
  QTcpServer *m_tcp = nullptr;
  QList<DeviceServer::DeviceError> m_errors;
  int m_probesRead = 0;

  QByteArray probe(const QString &serial) {
    fluor::Client::UdpProbe message;
    message.set_version(1);
    message.set_device("Desktop");
    message.set_serial_number(serial.toStdString());
    const auto payload = message.SerializeAsString();
    CmdFrame frame;
    if (!frame.setPayload(payload.data(), int(payload.size())))
      return {};
    char bytes[CmdFrame::MAX_FRAME_LEN];
    int size = sizeof(bytes);
    if (!frame.cobsStream(bytes, &size))
      return {};
    return QByteArray(bytes, size);
  }

  bool discover(QUdpSocket &device, const QString &serial) {
    const auto bytes = probe(serial);
    if (bytes.isEmpty())
      return false;
    const int before = m_probesRead;
    if (device.writeDatagram(bytes, QHostAddress::LocalHost,
                             m_udp->localPort()) != bytes.size())
      return false;
    return QTest::qWaitFor([&]() { return m_probesRead > before; }, 1000);
  }

  bool verifyReply(QUdpSocket &device, const QString &serial) {
    if (!QTest::qWaitFor([&]() { return device.hasPendingDatagrams(); }, 1000))
      return false;
    const auto datagram = device.receiveDatagram().data();
    CmdFrame frame;
    int size = datagram.size();
    if (!frame.setCobsStream(datagram.constData(), &size) ||
        size != datagram.size())
      return false;
    char bytes[CmdFrame::MAX_PAYLOAD_LEN];
    size = sizeof(bytes);
    if (!frame.payload(bytes, &size))
      return false;
    fluor::Server::UdpProbe reply;
    return reply.ParseFromArray(bytes, size) && reply.version() == 1 &&
           reply.device() == "PC" &&
           QString::fromStdString(reply.serial_number()) == serial &&
           reply.tcp_port() == 10087u;
  }

  bool connectDevice(QTcpSocket &device, const QHostAddress &address) {
    device.setProxy(QNetworkProxy::NoProxy);
    if (!device.bind(address, 0))
      return false;
    device.connectToHost(QHostAddress::LocalHost, m_tcp->serverPort());
    return QTest::qWaitFor(
        [&]() {
          const auto clients = m_server.clients();
          if (device.state() != QAbstractSocket::ConnectedState)
            return false;
          for (const auto &client : clients)
            if (client.sendPort == device.localPort() && client.ip == address)
              return true;
          return false;
        },
        1000);
  }

  bool sendMessage(QTcpSocket &device, const fluor::Client::Msg &message) {
    const auto payload = message.SerializeAsString();
    CmdFrame frame;
    if (!frame.setPayload(payload.data(), int(payload.size())))
      return false;
    char bytes[CmdFrame::MAX_FRAME_LEN];
    int size = sizeof(bytes);
    return frame.cobsStream(bytes, &size) && device.write(bytes, size) == size;
  }

  bool sendScan(QTcpSocket &device, uint32_t pointCount = 600,
                bool compressed = false) {
    fluor::Client::Msg message;
    message.set_version(1);
    auto *scan = message.mutable_signal_acq();
    scan->set_sample_count(pointCount);
    scan->set_compressed(compressed);
    scan->set_data_le(std::string(pointCount * sizeof(uint16_t), '\0'));
    return sendMessage(device, message);
  }

private slots:
  void initTestCase() {
    qRegisterMetaType<uint32_t>("uint32_t");
    // Loopback tests must not inherit an HTTP/SOCKS proxy from the host.
    QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::NoProxy));
    m_udp = m_server.findChild<QUdpSocket *>();
    m_tcp = m_server.findChild<QTcpServer *>();
    QVERIFY(m_udp && m_tcp);
    connect(
        &m_server, &DeviceServer::deviceError, this,
        [this](DeviceServer::DeviceError error) { m_errors.append(error); });
    connect(m_udp, &QUdpSocket::readyRead, this, [this]() { ++m_probesRead; });
  }

  void init() {
    m_server.stop();
    m_errors.clear();
    m_probesRead = 0;
    // Ephemeral loopback ports keep these tests away from real devices/apps.
    QVERIFY(m_udp->bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(m_tcp->listen(QHostAddress::LocalHost, 0));
  }

  void cleanup() { m_server.stop(); }

  void repeatedDiscoveryReceivesReply() {
    QUdpSocket device;
    QVERIFY(device.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(discover(device, "retry"));
    QVERIFY(verifyReply(device, "retry"));
    QVERIFY(discover(device, "retry"));
    QVERIFY(verifyReply(device, "retry"));
    QVERIFY(m_errors.isEmpty());
  }

  void pendingDeviceCanChangeAddress() {
    QUdpSocket oldAddress, newAddress;
    QVERIFY(oldAddress.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    if (!newAddress.bind(QHostAddress("127.0.0.2"), 0))
      QSKIP("Host does not support a second IPv4 loopback address");
    QVERIFY(discover(oldAddress, "moved"));
    QVERIFY(verifyReply(oldAddress, "moved"));
    QVERIFY(discover(newAddress, "moved"));
    QVERIFY(m_errors.isEmpty());
    QVERIFY(verifyReply(newAddress, "moved"));

    // A late TCP attempt from the superseded address must not acquire identity.
    QTcpSocket stale;
    stale.setProxy(QNetworkProxy::NoProxy);
    QSignalSpy accepted(m_tcp, &QTcpServer::newConnection);
    QVERIFY(stale.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    stale.connectToHost(QHostAddress::LocalHost, m_tcp->serverPort());
    QTRY_COMPARE_WITH_TIMEOUT(accepted.count(), 1, 1000);
    QTRY_COMPARE_WITH_TIMEOUT(stale.state(), QAbstractSocket::UnconnectedState,
                              1000);
    QVERIFY(m_server.clients().isEmpty());

    QTcpSocket current;
    QVERIFY(connectDevice(current, QHostAddress("127.0.0.2")));
    QCOMPARE(m_server.clients().first().serialNumber, QString("moved"));
  }

  void pendingAddressCanChangeSerial() {
    QUdpSocket device;
    QVERIFY(device.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(discover(device, "before"));
    QVERIFY(verifyReply(device, "before"));
    QVERIFY(discover(device, "after"));
    QVERIFY(m_errors.isEmpty());
    QVERIFY(verifyReply(device, "after"));
    QTcpSocket current;
    QVERIFY(connectDevice(current, QHostAddress::LocalHost));
    QCOMPARE(m_server.clients().first().serialNumber, QString("after"));

    QUdpSocket other;
    if (!other.bind(QHostAddress("127.0.0.2"), 0))
      QSKIP("Host does not support a second IPv4 loopback address");
    QVERIFY(discover(other, "before"));
    QVERIFY(m_errors.isEmpty());
    QVERIFY(verifyReply(other, "before"));
  }

  void connectedDeviceRetainsConflictProtection() {
    QUdpSocket device, other;
    QVERIFY(device.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    if (!other.bind(QHostAddress("127.0.0.2"), 0))
      QSKIP("Host does not support a second IPv4 loopback address");
    QVERIFY(discover(device, "online"));
    QVERIFY(verifyReply(device, "online"));
    QTcpSocket connection;
    QVERIFY(connectDevice(connection, QHostAddress::LocalHost));

    // Repeated probes from the same online device are harmless too.
    QVERIFY(discover(device, "online"));
    QVERIFY(verifyReply(device, "online"));
    QVERIFY(m_errors.isEmpty());
    QVERIFY(discover(other, "online"));
    QCOMPARE(m_errors, QList<DeviceServer::DeviceError>{
                           DeviceServer::DeviceError::DuplicateSerialNumber});
    QVERIFY(!other.hasPendingDatagrams());
    QVERIFY(discover(device, "conflicting"));
    QCOMPARE(m_errors.last(), DeviceServer::DeviceError::DuplicateHostAddress);
    QCOMPARE(m_server.clients().first().serialNumber, QString("online"));

    // Rejected probes must not damage the valid online identity.
    QVERIFY(discover(device, "online"));
    QVERIFY(verifyReply(device, "online"));
  }

  void stoppingClearsPendingDiscoveries() {
    QUdpSocket device;
    QVERIFY(device.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(discover(device, "old-session"));
    QVERIFY(verifyReply(device, "old-session"));
    m_server.stop();
    QVERIFY(m_server.clients().isEmpty());
    QVERIFY(m_udp->bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(m_tcp->listen(QHostAddress::LocalHost, 0));
    QVERIFY(discover(device, "new-session"));
    QVERIFY(m_errors.isEmpty());
    QVERIFY(verifyReply(device, "new-session"));
  }

  void replacingConnectionPreservesNewSocket() {
    QUdpSocket device;
    QVERIFY(device.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(discover(device, "reconnect"));
    QVERIFY(verifyReply(device, "reconnect"));
    QTcpSocket first, second;
    QVERIFY(connectDevice(first, QHostAddress::LocalHost));
    QPointer<QTcpSocket> oldSocket;
    for (auto *socket : m_tcp->findChildren<QTcpSocket *>())
      if (socket->peerPort() == first.localPort())
        oldSocket = socket;
    QVERIFY(oldSocket);
    QVERIFY(connectDevice(second, QHostAddress::LocalHost));
    first.abort();
    QTRY_VERIFY_WITH_TIMEOUT(
        !oldSocket || oldSocket->state() == QAbstractSocket::UnconnectedState,
        1000);
    QCOMPARE(m_server.clients().size(), 1);
    QVERIFY(m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 1, 10));
    QTRY_VERIFY(second.bytesAvailable() > 0);
  }

  void unknownTcpConnectionIsRejected() {
    QTcpSocket device;
    QSignalSpy accepted(m_tcp, &QTcpServer::newConnection);
    device.connectToHost(QHostAddress::LocalHost, m_tcp->serverPort());
    QTRY_COMPARE_WITH_TIMEOUT(accepted.count(), 1, 1000);
    QTRY_COMPARE_WITH_TIMEOUT(device.state(), QAbstractSocket::UnconnectedState,
                              1000);
    QVERIFY(m_server.clients().isEmpty());
  }

  void disconnectReleasesSerialForNewAddress() {
    QUdpSocket oldAddress, newAddress;
    QVERIFY(oldAddress.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    if (!newAddress.bind(QHostAddress("127.0.0.2"), 0))
      QSKIP("Host does not support a second IPv4 loopback address");
    QVERIFY(discover(oldAddress, "disconnected"));
    QVERIFY(verifyReply(oldAddress, "disconnected"));
    QTcpSocket first;
    QVERIFY(connectDevice(first, QHostAddress::LocalHost));
    first.abort();
    QTRY_VERIFY_WITH_TIMEOUT(m_server.clients().isEmpty(), 1000);
    QVERIFY(discover(newAddress, "disconnected"));
    QVERIFY(m_errors.isEmpty());
    QVERIFY(verifyReply(newAddress, "disconnected"));
    QTcpSocket second;
    QVERIFY(connectDevice(second, QHostAddress("127.0.0.2")));
    QCOMPARE(m_server.clients().first().serialNumber, QString("disconnected"));
  }

  void stoppingClosesOnlineConnections() {
    QUdpSocket device;
    QVERIFY(device.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(discover(device, "old-online-session"));
    QVERIFY(verifyReply(device, "old-online-session"));
    QTcpSocket first;
    QVERIFY(connectDevice(first, QHostAddress::LocalHost));
    QVERIFY(m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 1, 10));
    m_server.stop();
    QVERIFY(m_server.clients().isEmpty());
    QTRY_COMPARE_WITH_TIMEOUT(first.state(), QAbstractSocket::UnconnectedState,
                              1000);
    QVERIFY(m_udp->bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(m_tcp->listen(QHostAddress::LocalHost, 0));
    QVERIFY(discover(device, "new-online-session"));
    QVERIFY(verifyReply(device, "new-online-session"));
    QTcpSocket second;
    QVERIFY(connectDevice(second, QHostAddress::LocalHost));
    QCOMPARE(m_server.clients().first().serialNumber,
             QString("new-online-session"));
    QVERIFY(m_errors.isEmpty());
  }

  void emptySerialIsIgnored() {
    QUdpSocket device;
    QVERIFY(device.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(discover(device, ""));
    QVERIFY(!device.hasPendingDatagrams());
    QVERIFY(m_errors.isEmpty());
    unknownTcpConnectionIsRejected();
  }

  void repeatedAcquisitionWaitsUntilEveryFrameAndThenCanRestart() {
    QUdpSocket probe;
    QVERIFY(probe.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(discover(probe, "repeat"));
    QTcpSocket device;
    QVERIFY(connectDevice(device, QHostAddress::LocalHost));
    QSignalSpy frames(&m_server, &DeviceServer::signalAcqReceivedFromDevice);
    QSignalSpy states(&m_server, &DeviceServer::acquisitionStateChanged);
    QVERIFY(m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 3, 60000));
    QVERIFY(m_server.isAcquiring());
    // A second command must not overwrite the first command's remaining count.
    QVERIFY(!m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 1, 0));
    for (int frame = 1; frame <= 3; ++frame) {
      QVERIFY(sendScan(device));
      QTRY_COMPARE_WITH_TIMEOUT(frames.count(), frame, 1000);
      QCOMPARE(m_server.isAcquiring(), frame < 3);
    }
    QCOMPARE(states.count(), 2);
    QCOMPARE(states.at(0).at(0).toBool(), true);
    QCOMPARE(states.at(1).at(0).toBool(), false);
    QVERIFY(m_errors.isEmpty());
    QVERIFY(m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 1, 0));
    QVERIFY(sendScan(device));
    QTRY_COMPARE_WITH_TIMEOUT(frames.count(), 4, 1000);
    QVERIFY(!m_server.isAcquiring());
  }

  void acknowledgementAndFirstFrameKeepTheTimeoutActive() {
    QUdpSocket probe;
    QVERIFY(probe.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(discover(probe, "timeout"));
    QTcpSocket device;
    QVERIFY(connectDevice(device, QHostAddress::LocalHost));
    QVERIFY(m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 2, 0));
    fluor::Client::Msg acknowledgement;
    acknowledgement.set_version(1);
    acknowledgement.set_status(fluor::ok);
    QVERIFY(sendMessage(device, acknowledgement));
    QSignalSpy frames(&m_server, &DeviceServer::signalAcqReceivedFromDevice);
    QVERIFY(sendScan(device));
    QTRY_COMPARE_WITH_TIMEOUT(frames.count(), 1, 1000);
    QVERIFY(m_server.isAcquiring());
    QTRY_COMPARE_WITH_TIMEOUT(m_errors.size(), 1, 12000);
    QCOMPARE(m_errors, QList<DeviceServer::DeviceError>{
                           DeviceServer::DeviceError::Timeout});
    QVERIFY(!m_server.isAcquiring());
    // A queued timeout from the old request cannot finish a completed request.
    QVERIFY(QMetaObject::invokeMethod(&m_server, "onRequestTimeout"));
    QCOMPARE(m_errors.size(), 1);
  }

  void disconnectAfterOneFrameEndsTheWholeAcquisition() {
    QUdpSocket probe;
    QVERIFY(probe.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(discover(probe, "disconnect-mid-batch"));
    QTcpSocket device;
    QVERIFY(connectDevice(device, QHostAddress::LocalHost));
    QSignalSpy frames(&m_server, &DeviceServer::signalAcqReceivedFromDevice);
    QSignalSpy states(&m_server, &DeviceServer::acquisitionStateChanged);
    QVERIFY(m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 2, 0));
    QVERIFY(sendScan(device));
    QTRY_COMPARE_WITH_TIMEOUT(frames.count(), 1, 1000);
    device.abort();
    QTRY_VERIFY_WITH_TIMEOUT(!m_server.isAcquiring(), 1000);
    QCOMPARE(m_errors, QList<DeviceServer::DeviceError>{
                           DeviceServer::DeviceError::Other});
    QCOMPARE(states.count(), 2);
  }

  void wrongPointCountEndsRequestWithoutPublishingInvalidData() {
    QUdpSocket probe;
    QVERIFY(probe.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(discover(probe, "invalid-frame"));
    QTcpSocket device;
    QVERIFY(connectDevice(device, QHostAddress::LocalHost));
    QSignalSpy frames(&m_server, &DeviceServer::signalAcqReceivedFromDevice);
    QVERIFY(m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 2, 0));
    QVERIFY(sendScan(device, 601));
    QTRY_COMPARE_WITH_TIMEOUT(m_errors.size(), 1, 1000);
    QCOMPARE(m_errors.first(), DeviceServer::DeviceError::FrameError);
    QCOMPARE(frames.count(), 0);
    QVERIFY(!m_server.isAcquiring());
    QVERIFY(m_server.clients().isEmpty());
    QTRY_COMPARE_WITH_TIMEOUT(device.state(), QAbstractSocket::UnconnectedState,
                              1000);
    QVERIFY(!m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 1, 0));
    QVERIFY(discover(probe, "invalid-frame"));
    QTcpSocket fresh;
    QVERIFY(connectDevice(fresh, QHostAddress::LocalHost));
    QVERIFY(m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 1, 0));
    QVERIFY(sendScan(fresh));
    QTRY_COMPARE_WITH_TIMEOUT(frames.count(), 1, 1000);
    QVERIFY(!m_server.isAcquiring());
  }

  void unsolicitedAndLateFramesCannotEnterAnotherAcquisition() {
    QUdpSocket probe;
    QVERIFY(probe.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(discover(probe, "late-frame"));
    QTcpSocket device;
    QVERIFY(connectDevice(device, QHostAddress::LocalHost));
    QSignalSpy frames(&m_server, &DeviceServer::signalAcqReceivedFromDevice);
    QVERIFY(sendScan(device));
    QTest::qWait(50);
    QCOMPARE(frames.count(), 0);
    QVERIFY(m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 2, 0));
    QVERIFY(sendScan(device));
    QTRY_COMPARE_WITH_TIMEOUT(frames.count(), 1, 1000);
    // Queue the old response, then time out before readyRead processes it.
    QVERIFY(sendScan(device));
    device.flush();
    QVERIFY(QMetaObject::invokeMethod(&m_server, "onRequestTimeout"));
    QVERIFY(!m_server.isAcquiring());
    QVERIFY(m_server.clients().isEmpty());
    QVERIFY(!m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 1, 0));
    QTRY_COMPARE_WITH_TIMEOUT(device.state(), QAbstractSocket::UnconnectedState,
                              1000);
    QCOMPARE(frames.count(), 1);
    QVERIFY(discover(probe, "late-frame"));
    QTcpSocket fresh;
    QVERIFY(connectDevice(fresh, QHostAddress::LocalHost));
    QVERIFY(m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 1, 0));
    QVERIFY(sendScan(fresh));
    QTRY_COMPARE_WITH_TIMEOUT(frames.count(), 2, 1000);
    QVERIFY(!m_server.isAcquiring());
    QVERIFY(sendScan(fresh));
    QTest::qWait(50);
    QCOMPARE(frames.count(), 2);
  }

  void unrelatedInstrumentCannotConsumePendingFrames() {
    QUdpSocket targetProbe, otherProbe;
    QVERIFY(
        targetProbe.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    if (!otherProbe.bind(QHostAddress("127.0.0.2"), 0))
      QSKIP("Host does not support a second IPv4 loopback address");
    QVERIFY(discover(targetProbe, "target"));
    QVERIFY(discover(otherProbe, "other"));
    QTcpSocket target, other;
    QVERIFY(connectDevice(target, QHostAddress::LocalHost));
    QVERIFY(connectDevice(other, QHostAddress("127.0.0.2")));
    QSignalSpy frames(&m_server, &DeviceServer::signalAcqReceivedFromDevice);
    QSignalSpy states(&m_server, &DeviceServer::acquisitionStateChanged);
    QVERIFY(m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 1, 0));
    fluor::Client::Msg acknowledgement;
    acknowledgement.set_version(1);
    acknowledgement.set_status(fluor::ok);
    QVERIFY(sendMessage(other, acknowledgement));
    QVERIFY(sendScan(other));
    QTest::qWait(50);
    QCOMPARE(frames.count(), 0);
    QVERIFY(m_server.isAcquiring());
    QCOMPARE(states.count(), 1);
    m_server.cancelAcquisition("other");
    QVERIFY(m_server.isAcquiring());
    QCOMPARE(states.count(), 1);
    QVERIFY(sendScan(target));
    QTRY_COMPARE_WITH_TIMEOUT(frames.count(), 1, 1000);
    QCOMPARE(frames.last().at(3).toString(), QString("target"));
    QVERIFY(!m_server.isAcquiring());
    QCOMPARE(states.count(), 2);
  }

  void businessRejectionCancelsOnlyItsInstrument() {
    QUdpSocket probe;
    QVERIFY(probe.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(discover(probe, "rejected"));
    QTcpSocket device;
    QVERIFY(connectDevice(device, QHostAddress::LocalHost));
    QSignalSpy states(&m_server, &DeviceServer::acquisitionStateChanged);
    QVERIFY(m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 2, 0));
    m_server.cancelAcquisition("rejected");
    QVERIFY(!m_server.isAcquiring());
    QVERIFY(m_server.clients().isEmpty());
    QCOMPARE(states.count(), 2);
    m_server.cancelAcquisition("rejected");
    QCOMPARE(states.count(), 2);
    QVERIFY(m_errors.isEmpty());
  }

  void completionSignalCanStopTheServerWithoutInvalidatingTheLastFrame() {
    QUdpSocket probe;
    QVERIFY(probe.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(discover(probe, "last-frame"));
    QTcpSocket device;
    QVERIFY(connectDevice(device, QHostAddress::LocalHost));
    QSignalSpy frames(&m_server, &DeviceServer::signalAcqReceivedFromDevice);
    const auto connection =
        connect(&m_server, &DeviceServer::acquisitionStateChanged, this,
                [this](bool active) {
                  if (!active)
                    m_server.stop();
                });
    QVERIFY(m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 1, 0));
    QVERIFY(sendScan(device));
    QTRY_COMPARE_WITH_TIMEOUT(frames.count(), 1, 1000);
    QCOMPARE(frames.first().at(0).toByteArray().size(), 1200);
    QCOMPARE(frames.first().at(3).toString(), QString("last-frame"));
    QVERIFY(m_server.clients().isEmpty());
    disconnect(connection);
  }

  void errorCallbackCanDeleteSocketInsideANestedEventLoop() {
    QUdpSocket probe;
    QVERIFY(probe.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(discover(probe, "nested-error"));
    QTcpSocket device;
    QVERIFY(connectDevice(device, QHostAddress::LocalHost));
    QPointer<QTcpSocket> remote;
    for (auto *socket : m_tcp->findChildren<QTcpSocket *>())
      if (socket->peerPort() == device.localPort())
        remote = socket;
    QVERIFY(remote);
    bool deletedInCallback = false;
    const auto connection =
        connect(&m_server, &DeviceServer::deviceError, this,
                [&](DeviceServer::DeviceError) {
                  device.abort();
                  // A warning dialog runs the same nested event processing:
                  // the disconnected socket is retired before parsing resumes.
                  deletedInCallback = QTest::qWaitFor(
                      [&] {
                        QCoreApplication::sendPostedEvents(
                            nullptr, QEvent::DeferredDelete);
                        return remote.isNull();
                      },
                      1000);
                });
    QVERIFY(m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 2, 0));
    QVERIFY(sendScan(device, 600, true));
    QTRY_VERIFY_WITH_TIMEOUT(deletedInCallback, 1500);
    QCOMPARE(m_errors, QList<DeviceServer::DeviceError>{
                           DeviceServer::DeviceError::FrameError});
    QVERIFY(!m_server.isAcquiring());
    QVERIFY(m_server.clients().isEmpty());
    disconnect(connection);
  }
  void finalFrameIsDeliveredBeforeAnOrderlyDisconnect() {
    QUdpSocket probe;
    QVERIFY(probe.bind(QHostAddress(QHostAddress::LocalHost), quint16(0)));
    QVERIFY(discover(probe, "final-frame"));
    QTcpSocket device;
    QVERIFY(connectDevice(device, QHostAddress::LocalHost));
    QSignalSpy frames(&m_server, &DeviceServer::signalAcqReceivedFromDevice);
    QVERIFY(m_server.sendSignalAcq(QHostAddress::LocalHost, 600, 1, 0));
    QVERIFY(sendScan(device));
    device.disconnectFromHost();
    QTRY_COMPARE_WITH_TIMEOUT(frames.count(), 1, 1000);
    QTRY_VERIFY_WITH_TIMEOUT(m_server.clients().isEmpty(), 1000);
    QVERIFY(!m_server.isAcquiring());
    QVERIFY(m_errors.isEmpty());
  }
};

QTEST_GUILESS_MAIN(DeviceServerTest)
#include "DeviceServerTest.moc"
