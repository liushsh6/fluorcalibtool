#include "TcpServer.h"

#include "calibfit/Fluor/cobs_crc_frame.h"

TcpServer::TcpServer(QObject *parent) : QObject(parent) {
  m_server = new QTcpServer(this);
  m_server->setMaxPendingConnections(1);
  connect(m_server, SIGNAL(newConnection()), this, SLOT(onNewConnection()));
}

bool TcpServer::listen() { return m_server->listen(QHostAddress::Any, 10087); }

void TcpServer::close() {
  if (m_server->isListening()) m_server->close();
  if (m_socket) {
    disconnect(m_socket, 0, this, 0);
    m_socket->disconnectFromHost();
    m_socket->deleteLater();
    m_socket = 0;
  }
}

bool TcpServer::sendFrame(Instruction instr, const QByteArray &payload) {
  if (!m_socket) return false;
  if (m_socket->state() != QAbstractSocket::ConnectedState) return false;

  QByteArray buf = payload;

  // 尾部写入 8bit 指令
  buf.append(char(static_cast<quint8>(instr)));

  QByteArray frame;
  if (cobscrc::packFrameQt(buf, frame) != cobscrc::Status::Ok) return false;

  qint64 n = m_socket->write(frame);
  return (n == frame.size());
}

void TcpServer::onNewConnection() {
  while (m_server->hasPendingConnections()) {
    QTcpSocket *s = m_server->nextPendingConnection();

    if (!m_socket) {
      m_socket = s;
      emit newConnection(m_socket->peerAddress().toString());

      connect(m_socket, SIGNAL(readyRead()), this, SLOT(onReadyRead()));
      connect(m_socket, SIGNAL(disconnected()), this, SLOT(onDisconnected()));
      connect(m_socket, SIGNAL(error(QAbstractSocket::SocketError)), this,
              SLOT(onSocketError(QAbstractSocket::SocketError)));
      connect(m_socket, SIGNAL(stateChanged(QAbstractSocket::SocketState)),
              this, SLOT(onSocketStateChanged(QAbstractSocket::SocketState)));
    } else {
      s->disconnectFromHost();
      s->deleteLater();
    }
  }
}

void TcpServer::onReadyRead() {
  if (!m_socket) return;
  m_rxBuf += m_socket->readAll();

  LOG_INFO << m_rxBuf.toHex();

  for (;;) {
    int pos = m_rxBuf.indexOf('\0');
    if (pos < 0) break;

    QByteArray one = m_rxBuf.left(pos);
    m_rxBuf.remove(0, pos + 1);

    QByteArray payload;
    if (cobscrc::unpackFrameQt(one, payload) != cobscrc::Status::Ok) continue;
    if (payload.isEmpty()) continue;

    // --- 只取尾部 1 字节作为指令 ---
    quint8 code = quint8(payload.right(1)[0]);
    Instruction instr = static_cast<Instruction>(code);
    payload.chop(1);

    emit frameReady(instr, payload);
  }
}

void TcpServer::onDisconnected() {
  disconnect(m_socket, 0, this, 0);
  m_socket->deleteLater();
  m_socket = 0;
}

void TcpServer::onSocketError(QAbstractSocket::SocketError err) {
  emit errorOccurred(err);
}

void TcpServer::onSocketStateChanged(QAbstractSocket::SocketState st) {
  emit stateChanged(st);
}
