#include "DeviceServer.h"

#include <QNetworkDatagram>
#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUdpSocket>
#include <algorithm>
#include <limits>

#include "CmdFrame.h"
#include "utils/MacrosLog.h"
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
  finishAcquisition();
  m_udp->close();
  if (m_tcpServer->isListening())
    m_tcpServer->close();

  // Clear state before closing sockets: abort() can emit disconnected directly.
  const auto devices = m_deviceByAddr;
  m_deviceByAddr.clear();
  m_addrBySerial.clear();
  m_serialByAddr.clear();
  for (const auto &info : devices) {
    if (info.m_socket) {
      disconnect(info.m_socket, nullptr, this, nullptr);
      info.m_socket->abort();
      info.m_socket->deleteLater();
    }
  }

  emit clientsChanged();
}

bool DeviceServer::hasConnectedDevice(const QHostAddress &address) const {
  const auto it = m_deviceByAddr.constFind(address);
  return it != m_deviceByAddr.cend() && it->m_socket &&
         it->m_socket->state() == QAbstractSocket::ConnectedState;
}

void DeviceServer::removeDevice(const QHostAddress &address) {
  const auto discovery = m_serialByAddr.take(address);
  if (m_addrBySerial.value(discovery.first) == address)
    m_addrBySerial.remove(discovery.first);

  const auto device = m_deviceByAddr.take(address);
  if (device.m_socket) {
    disconnect(device.m_socket, nullptr, this, nullptr);
    device.m_socket->abort();
    device.m_socket->deleteLater();
  }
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
  if (m_acquisition || !pointCount || !repeatCount)
    return false;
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

  const QPointer<QTcpSocket> socket(it->m_socket);
  if (!sendPayload(socket.data(), payload)) {
    // A partial write may have started an acquisition on the instrument.
    const auto current = m_deviceByAddr.constFind(client);
    if (socket && current != m_deviceByAddr.cend() &&
        current->m_socket == socket.data()) {
      removeDevice(client);
      emit clientsChanged();
    }
    return false;
  }

  const auto timeout = int(std::min<quint64>(quint64(intervalMs) + 10 * 1000,
                                             std::numeric_limits<int>::max()));
  m_acquisition =
      Acquisition{it.value().m_socket, it.value().m_client.serialNumber,
                  pointCount, repeatCount, timeout};
  m_requestTimer.start(timeout);
  LOG_INFO << "Device acquisition requested, points:" << pointCount
           << "repeat:" << repeatCount;
  emit acquisitionStateChanged(true);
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

    // 解析完整消息
    fluor::Client::UdpProbe probe;
    if (!probe.ParseFromArray(payloadBuf, payloadLen)) {
      continue;
    }

    if (probe.version() != 1 ||
        (probe.device() != "Desktop" && probe.device() != "Handheld") ||
        probe.serial_number().empty()) {
      continue;
    }

    auto serialStr = QString::fromStdString(probe.serial_number());
    const auto oldAddress = m_addrBySerial.value(serialStr);
    // A discovery without a live TCP connection must not reserve an identity.
    // Check both live conflicts before replacing either discovery index.
    if (!oldAddress.isNull() && oldAddress != senderAddress &&
        hasConnectedDevice(oldAddress)) {
      LOG_WARN << "Duplicate device serial number reported";
      emit deviceError(DeviceError::DuplicateSerialNumber);
      continue;
    }
    if (hasConnectedDevice(senderAddress) &&
        m_deviceByAddr.value(senderAddress).m_client.serialNumber !=
            serialStr) {
      LOG_WARN << "Duplicate device address reported";
      emit deviceError(DeviceError::DuplicateHostAddress);
      continue;
    }

    if (!oldAddress.isNull() && oldAddress != senderAddress)
      removeDevice(oldAddress);
    if (!hasConnectedDevice(senderAddress))
      removeDevice(senderAddress);

    m_addrBySerial.insert(serialStr, senderAddress);
    m_serialByAddr.insert(senderAddress,
                          {serialStr, QString::fromStdString(probe.device())});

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
  }
}

void DeviceServer::onNewConnection() {
  while (m_tcpServer->hasPendingConnections()) {
    QTcpSocket *socket = m_tcpServer->nextPendingConnection();
    if (!socket)
      continue;

    const auto address = socket->peerAddress();
    const auto discovery = m_serialByAddr.constFind(address);
    if (discovery == m_serialByAddr.cend() || discovery->first.isEmpty()) {
      socket->abort();
      socket->deleteLater();
      continue;
    }

    socket->setSocketOption(QAbstractSocket::KeepAliveOption, 1);

    DeviceInfo &dInfo = m_deviceByAddr[address];
    auto *previousSocket = dInfo.m_socket;
    dInfo.m_socket = socket;
    dInfo.m_rxBuffer.clear();
    dInfo.m_client.ip = socket->peerAddress();
    dInfo.m_client.sendPort = socket->peerPort();
    dInfo.m_client.serialNumber = discovery->first;
    dInfo.m_client.deviceType = discovery->second;

    // Parse after Qt finishes its socket notification. A frame's UI handlers
    // may open a dialog and process a disconnect in a nested event loop.
    const QPointer<QTcpSocket> source(socket);
    connect(
        socket, &QTcpSocket::readyRead, this,
        [this, source, address] {
          if (source)
            onReadyRead(address, source.data());
        },
        Qt::QueuedConnection);
    connect(
        socket, &QTcpSocket::disconnected, this,
        [this, source, address] {
          if (source)
            onDisconnected(address, source.data());
        },
        Qt::QueuedConnection);
    connect(
        socket, &QAbstractSocket::errorOccurred, this,
        [this, source](QAbstractSocket::SocketError error) {
          if (source)
            onSocketError(source.data(), error);
        },
        Qt::QueuedConnection);

    // Publish the new socket before retiring the old connection at this IP.
    if (previousSocket) {
      const bool interrupted =
          m_acquisition && m_acquisition->socket == previousSocket;
      if (interrupted)
        finishAcquisition();
      disconnect(previousSocket, nullptr, this, nullptr);
      previousSocket->abort();
      previousSocket->deleteLater();
      if (interrupted)
        emit deviceError(DeviceError::Other);
    }

    LOG_INFO << "Device TCP connected";
    emit clientsChanged();
  }
}

void DeviceServer::onRequestTimeout() {
  if (!m_acquisition)
    return;
  abortAcquisition();
  LOG_WARN << "Device acquisition request timed out";
  emit deviceError(DeviceError::Timeout);
}

void DeviceServer::finishAcquisition() {
  m_requestTimer.stop();
  const bool active = m_acquisition.has_value();
  m_acquisition.reset();
  if (active)
    emit acquisitionStateChanged(false);
}

void DeviceServer::abortAcquisition() {
  if (!m_acquisition)
    return;
  // Protocol v1 has no request ID. Never reuse a failed request's TCP stream:
  // late responses would otherwise be indistinguishable from a new request.
  const auto address = m_acquisition->socket->peerAddress();
  const auto it = m_deviceByAddr.constFind(address);
  const bool retire = it != m_deviceByAddr.cend() &&
                      it->m_socket == m_acquisition->socket;
  if (retire)
    removeDevice(address);
  finishAcquisition();
  if (retire)
    emit clientsChanged();
}

void DeviceServer::cancelAcquisition(const QString &serialNumber) {
  if (m_acquisition && m_acquisition->serialNumber == serialNumber)
    abortAcquisition();
}

void DeviceServer::failAcquisition(QTcpSocket *socket, DeviceError error) {
  if (m_acquisition && m_acquisition->socket == socket)
    abortAcquisition();
  emit deviceError(error);
}

void DeviceServer::onReadyRead(const QHostAddress &address,
                               QTcpSocket *socket) {
  // Frame delivery can enter a dialog's event loop and retire the connection.
  QPointer<QTcpSocket> source(socket);
  while (source && tryParseOneFrame(address, source.data())) {
  }
}

void DeviceServer::onDisconnected(const QHostAddress &address,
                                  QTcpSocket *socket) {
  const auto it = m_deviceByAddr.constFind(address);
  if (it != m_deviceByAddr.cend() && it->m_socket == socket) {
    const bool interrupted = m_acquisition && m_acquisition->socket == socket;
    if (interrupted)
      finishAcquisition();
    LOG_INFO << "Device TCP disconnected";
    removeDevice(address);
    emit clientsChanged();
    if (interrupted)
      emit deviceError(DeviceError::Other);
  } else {
    socket->deleteLater();
  }
}

void DeviceServer::onSocketError(QTcpSocket *socket,
                                 QAbstractSocket::SocketError error) {
  if (error != QAbstractSocket::RemoteHostClosedError)
    LOG_WARN << "Device TCP socket error:" << int(error)
             << socket->errorString();
  if (error != QAbstractSocket::RemoteHostClosedError && m_acquisition &&
      m_acquisition->socket == socket)
    failAcquisition(socket, DeviceError::Other);
}

bool DeviceServer::tryParseOneFrame(const QHostAddress &address,
                                    QTcpSocket *socket) {
  const auto it = m_deviceByAddr.find(address);
  if (it == m_deviceByAddr.end() || it->m_socket != socket)
    return false;
  DeviceInfo &info = it.value();
  QByteArray &rxBuf = info.m_rxBuffer;
  rxBuf.append(socket->readAll());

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
  if (!msg.ParseFromArray(payloadBuf, payloadLen) || msg.version() != 1) {
    failAcquisition(socket, DeviceError::ResponseError);
    return true;
  }

  switch (msg.body_case()) {
  case fluor::Client::Msg::kSignalAcq: {
    // Only the active request may deliver samples to the calibration pages.
    if (!m_acquisition || m_acquisition->socket != socket ||
        m_acquisition->remaining == 0)
      return true;
    const fluor::Client::SignalAcq &acq = msg.signal_acq();
    if (acq.compressed()) {
      failAcquisition(socket, DeviceError::FrameError);
      return true;
    }

    const std::string &raw = acq.data_le();
    if (raw.size() != quint64(acq.sample_count()) * sizeof(uint16_t) ||
        acq.sample_count() != m_acquisition->pointCount) {
      failAcquisition(socket, DeviceError::FrameError);
      return true;
    }
    const QByteArray rawData(raw.data(), static_cast<int>(raw.size()));
    const auto serialNumber = info.m_client.serialNumber;
    const QPointer<QTcpSocket> source(socket);
    const bool last = --m_acquisition->remaining == 0;
    if (last)
      m_requestTimer.stop();
    else
      m_requestTimer.start(m_acquisition->nextFrameTimeoutMs);
    // Keep the main window locked until the final sample is stored.
    emit signalAcqReceivedFromDevice(rawData, acq.sample_count(),
                                     acq.compressed(), serialNumber);
    if (last && source && m_acquisition &&
        m_acquisition->socket == source.data() &&
        m_acquisition->remaining == 0)
      finishAcquisition();
    break;
  }
  case fluor::Client::Msg::kStatus: {
    if (msg.status() == fluor::busy)
      failAcquisition(socket, DeviceError::Busy);
    else if (msg.status() == fluor::error)
      failAcquisition(socket, DeviceError::ResponseError);
    break;
  }
  case fluor::Client::Msg::BODY_NOT_SET:
  default:
    failAcquisition(socket, DeviceError::ResponseError);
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
  if (n != len)
    LOG_WARN << "Device TCP send failed:" << socket->errorString();
  return n == len;
}

void DeviceServer::sendUdpPayload(const QByteArray &payload,
                                  const QHostAddress &address, quint16 port) {
  CmdFrame frame;
  if (!frame.setPayload(payload.constData(), payload.size())) {
    LOG_WARN << "UDP response payload encoding failed, bytes:"
             << payload.size();
    return;
  }

  char buf[CmdFrame::MAX_FRAME_LEN];
  int len = CmdFrame::MAX_FRAME_LEN;
  if (!frame.cobsStream(buf, &len)) {
    LOG_WARN << "UDP response frame encoding failed";
    return;
  }

  if (m_udp->writeDatagram(buf, len, address, port) != len)
    LOG_WARN << "UDP response send failed:" << m_udp->errorString();
}
