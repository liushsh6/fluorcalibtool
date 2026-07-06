#include "DeviceServer.h"

#include <QNetworkDatagram>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUdpSocket>

#include "CmdFrame.h"
#include "Utils/MacrosLog.h"
#include "signal.pb.h"

namespace {

constexpr quint16 kFindPort = 10089;
constexpr quint16 kConnectPort = 10087;
constexpr int kProtocolVersion = 1;

} // namespace

DeviceServer::DeviceServer(QObject *parent)
    : QObject(parent), m_udp(new QUdpSocket(this)),
      m_tcpServer(new QTcpServer(this)) {
  connect(m_udp, &QUdpSocket::readyRead, this, &DeviceServer::onUdpReadyRead);
  connect(m_tcpServer, &QTcpServer::newConnection, this,
          &DeviceServer::onNewConnection);

  m_requestTimer.setSingleShot(true);
  connect(&m_requestTimer, &QTimer::timeout, this,
          &DeviceServer::onRequestTimeout);
}

bool DeviceServer::start() {
  bool isOK = false;
  if (!m_udp->bind(QHostAddress::AnyIPv4, kFindPort,
                   QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
    LOG_WARN << "DeviceServer UDP bind failed:" << m_udp->errorString();
  } else
    isOK = true;

  if (!m_tcpServer->isListening()) {
    if (!m_tcpServer->listen(QHostAddress::AnyIPv4, kConnectPort)) {
      LOG_WARN << "DeviceServer TCP listen failed:"
               << m_tcpServer->errorString();
      isOK = false;
    }
  } else
    isOK = true;

  return isOK;
}

void DeviceServer::stop() {
  m_udp->close();
  if (m_tcpServer->isListening())
    m_tcpServer->close();

  for (auto &info : m_deviceByAddr) {
    if (info.m_socket) {
      info.m_socket->disconnectFromHost();
    }
  }

  emit clientsChanged();
}

QList<ClientInfo> DeviceServer::clients() const {
  QList<ClientInfo> result;
  for (auto it = m_deviceByAddr.cbegin(); it != m_deviceByAddr.cend(); ++it) {
    const DeviceInfo &info = it.value();
    if (!info.m_socket ||
        info.m_socket->state() != QAbstractSocket::ConnectedState) {
      continue;
    }

    ClientInfo client = info.m_client;
    if (client.ip.isNull())
      client.ip = it.key();
    result.append(client);
  }
  return result;
}

bool DeviceServer::sendSignalAcq(QHostAddress client, uint32_t pointCount,
                                 uint32_t repeatCount, uint32_t intervalMs) {
  auto it = m_deviceByAddr.find(client);
  if (it == m_deviceByAddr.end() || !it.value().m_socket ||
      it.value().m_socket->state() != QAbstractSocket::ConnectedState) {
    return false;
  }

  fluor::Server::Msg msg;
  msg.set_version(kProtocolVersion);
  fluor::Server::SignalAcq *acq = msg.mutable_signal_acq();
  acq->set_point_count(pointCount);
  acq->set_repeat_count(repeatCount);
  acq->set_interval_ms(intervalMs);

  QByteArray payload;
  payload.resize(static_cast<int>(msg.ByteSizeLong()));
  if (!msg.SerializeToArray(payload.data(), payload.size())) {
    deviceError(DeviceError::FrameError);
    return false;
  }

  if (!sendPayload(it.value().m_socket, payload))
    return false;

  m_requestTimer.start(10 * 1000);
  return true;
}

void DeviceServer::onUdpReadyRead() {
  while (m_udp->hasPendingDatagrams()) {
    QHostAddress senderAddress;
    quint16 senderPort = 0;
    QByteArray datagram;
    datagram.resize(static_cast<int>(m_udp->pendingDatagramSize()));
    m_udp->readDatagram(datagram.data(), datagram.size(), &senderAddress,
                        &senderPort);

    // 解析完整帧
    CmdFrame frame;
    int consumedLen = datagram.size();
    if (!frame.setCobsStream(datagram.constData(), &consumedLen) ||
        consumedLen != datagram.size()) {
      continue;
    }

    char payloadBuf[CmdFrame::MAX_PAYLOAD_LEN];
    int payloadLen = CmdFrame::MAX_PAYLOAD_LEN;
    if (!frame.payload(payloadBuf, &payloadLen)) {
      continue;
    }

    LOG_DEBUG << "upd recv:" << QByteArray(payloadBuf, payloadLen).toHex();

    // 解析完整消息
    fluor::Client::UdpProbe probe;
    if (!probe.ParseFromArray(payloadBuf, payloadLen)) {
      LOG_INFO << "parse udp probe reply failed";
      continue;
    }

    if (probe.version() != 1 ||
        (probe.device() != "Desktop" && probe.device() != "Handheld")) {
      continue;
    }

    auto serialStr = QString::fromStdString(probe.serial_number());
    LOG_INFO << senderAddress.toString() << senderPort
             << QString::fromStdString(probe.serial_number());

    if (m_addrBySerial.contains(serialStr)) {
      LOG_WARN << "Duplicate serial number:"
               << QString::fromStdString(probe.serial_number());
      if (m_addrBySerial.value(serialStr) != senderAddress)
        emit deviceError(DeviceError::DuplicateSerialNumber);
      continue;
    }
    if (m_serialByAddr.contains(senderAddress)) {
      LOG_WARN << "Duplicate host address:" << senderAddress.toString();
      if (m_serialByAddr.value(senderAddress).first != serialStr)
        emit deviceError(DeviceError::DuplicateHostAddress);
      continue;
    }

    m_addrBySerial.insert(QString::fromStdString(probe.serial_number()),
                          senderAddress);
    m_serialByAddr.insert(senderAddress,
                          {QString::fromStdString(probe.serial_number()),
                           QString::fromStdString(probe.device())});

    fluor::Server::UdpProbe probeReply;
    probeReply.set_version(1);
    probeReply.set_device("PC");
    probeReply.set_serial_number(probe.serial_number());
    probeReply.set_tcp_port(kConnectPort);

    QByteArray payload;
    payload.resize(probeReply.ByteSizeLong());
    if (!probeReply.SerializeToArray(payload.data(), payload.size())) {
      return;
    }

    sendUdpPayload(payload, senderAddress, senderPort);
    LOG_DEBUG << "UDP send:" << payload.toHex();
  }
}

void DeviceServer::onNewConnection() {
  while (m_tcpServer->hasPendingConnections()) {
    QTcpSocket *socket = m_tcpServer->nextPendingConnection();
    if (!socket)
      continue;

    socket->setSocketOption(QAbstractSocket::KeepAliveOption, 1);

    QString serial = m_serialByAddr.value(socket->peerAddress()).first;
    QString deviceType = m_serialByAddr.value(socket->peerAddress()).second;
    DeviceInfo &dInfo = m_deviceByAddr[socket->peerAddress()];
    dInfo.m_socket = socket;
    dInfo.m_rxBuffer.clear();
    dInfo.m_client.ip = socket->peerAddress();
    dInfo.m_client.sendPort = socket->peerPort();
    dInfo.m_client.serialNumber = serial;
    dInfo.m_client.deviceType = deviceType;

    connect(socket, &QTcpSocket::readyRead, this,
            [this, socket]() { onReadyRead(socket); });
    connect(socket, &QTcpSocket::disconnected, this,
            [this, socket]() { onDisconnected(socket); });
    connect(socket, &QTcpSocket::stateChanged, this,
            [this, socket](QAbstractSocket::SocketState state) {
              onSocketStateChanged(socket, state);
            });
    connect(socket, &QAbstractSocket::errorOccurred, this,
            [this, socket](QAbstractSocket::SocketError error) {
              onSocketError(socket, error);
            });

    emit clientsChanged();
  }
}

void DeviceServer::onRequestTimeout() {
  emit deviceError(DeviceError::Timeout);
}

void DeviceServer::onReadyRead(QTcpSocket *socket) {
  while (tryParseOneFrame(socket)) {
  }
}

void DeviceServer::onDisconnected(QTcpSocket *socket) {
  m_addrBySerial.remove(m_serialByAddr.value(socket->peerAddress()).first);
  m_deviceByAddr.remove(socket->peerAddress());
  m_serialByAddr.remove(socket->peerAddress());
  emit clientsChanged();
}

void DeviceServer::onSocketError(QTcpSocket *socket,
                                 QAbstractSocket::SocketError error) {
  Q_UNUSED(error)
  // emit deviceError(DeviceError::Other);
}

void DeviceServer::onSocketStateChanged(QTcpSocket *socket,
                                        QAbstractSocket::SocketState state) {

  emit clientsChanged();
}

bool DeviceServer::tryParseOneFrame(QTcpSocket *socket) {
  DeviceInfo &info = m_deviceByAddr[socket->peerAddress()];
  QByteArray &rxBuf = info.m_rxBuffer;
  rxBuf.append(socket->readAll());

  LOG_DEBUG << "tcp recv:" << rxBuf.toHex();

  const int frameEnd = rxBuf.indexOf('\0');

  if (frameEnd < 0) {
    if (rxBuf.size() > CmdFrame::MAX_FRAME_LEN) {
      LOG_WARN << "DeviceServer rx buffer too large, clear:" << rxBuf.size();
      rxBuf.clear();
    }
    return false;
  }

  if (frameEnd == 0) {
    rxBuf.remove(0, 1);
    return true;
  }

  if (frameEnd + 1 > CmdFrame::MAX_FRAME_LEN) {
    LOG_WARN << "DeviceServer frame too large:" << frameEnd + 1;
    rxBuf.remove(0, frameEnd + 1);
    return true;
  }

  CmdFrame frame;
  int consumedLen = frameEnd + 1;
  if (!frame.setCobsStream(rxBuf.constData(), &consumedLen)) {
    LOG_WARN << "DeviceServer setCobsStream failed";
    rxBuf.remove(0, frameEnd + 1);
    return true;
  }

  char payloadBuf[CmdFrame::MAX_PAYLOAD_LEN];
  int payloadLen = CmdFrame::MAX_PAYLOAD_LEN;
  if (!frame.payload(payloadBuf, &payloadLen)) {
    LOG_WARN << "DeviceServer payload failed";
    rxBuf.remove(0, consumedLen);
    return true;
  }

  rxBuf.remove(0, consumedLen);

  // 处理具体的payload
  fluor::Client::Msg msg;
  if (!msg.ParseFromArray(payloadBuf, payloadLen)) {
    emit deviceError(DeviceError::ResponseError);
    return true;
  }

  m_requestTimer.stop();

  switch (msg.body_case()) {
  case fluor::Client::Msg::kSignalAcq: {
    const fluor::Client::SignalAcq &acq = msg.signal_acq();
    if (acq.compressed()) {
      emit deviceError(DeviceError::FrameError);
      // emit deviceError(tr("暂不支持压缩采样数据"));
      return true;
    }

    const std::string &raw = acq.data_le();
    const QByteArray rawData(raw.data(), static_cast<int>(raw.size()));
    emit signalAcqReceivedFromDevice(rawData, acq.sample_count(),
                                     acq.compressed(),
                                     info.m_client.serialNumber);
    break;
  }
  case fluor::Client::Msg::kStatus: {
    if (msg.status() == fluor::busy)
      emit deviceError(DeviceError::Busy);
    else if (msg.status() == fluor::error)
      emit deviceError(DeviceError::ResponseError);
    break;
  }
  case fluor::Client::Msg::BODY_NOT_SET:
  default:
    emit deviceError(DeviceError::ResponseError);
    break;
  }

  return true;
}

bool DeviceServer::sendPayload(QTcpSocket *socket, const QByteArray &payload) {
  CmdFrame frame;
  if (!frame.setPayload(payload.constData(), payload.size())) {
    emit deviceError(DeviceError::FrameError);
    return false;
  }

  char buf[CmdFrame::MAX_FRAME_LEN];
  int len = CmdFrame::MAX_FRAME_LEN;
  if (!frame.cobsStream(buf, &len)) {
    emit deviceError(DeviceError::FrameError);
    return false;
  }

  const qint64 n = socket->write(buf, len);
  return n == len;
}

void DeviceServer::sendUdpPayload(const QByteArray &payload,
                                  const QHostAddress &address, quint16 port) {
  CmdFrame frame;
  if (!frame.setPayload(payload.constData(), payload.size())) {
    LOG_INFO << "setPayload failed, payload size:" << payload.size();
    return;
  }

  char buf[CmdFrame::MAX_FRAME_LEN];
  int len = CmdFrame::MAX_FRAME_LEN;
  if (!frame.cobsStream(buf, &len)) {
    LOG_INFO << "cobsStream failed!";
    return;
  }

  m_udp->writeDatagram(buf, len, address, port);
}
