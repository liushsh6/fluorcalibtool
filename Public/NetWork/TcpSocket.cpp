#include "TcpSocket.h"

#include "Database/calibfit/Fluor/cobs_crc_frame.h"

TcpSocket::TcpSocket(QObject *parent) : QObject{parent} {
  m_socket = new QTcpSocket(this);
  connect(m_socket, SIGNAL(readyRead()), this, SLOT(readReady()));
  connect(m_socket, SIGNAL(stateChanged(QAbstractSocket::SocketState)), this,
          SLOT(slotStateChanged(QAbstractSocket::SocketState)));
  connect(m_socket, SIGNAL(errorOccurred(QAbstractSocket::SocketError)), this,
          SIGNAL(errorOccurred(QAbstractSocket::SocketError)));

  m_timer.setInterval(3000);
  m_timer.setSingleShot(true);
  connect(&m_timer, SIGNAL(timeout()), this, SLOT(slotTimeout()));
}

void TcpSocket::connectToHost(const QString &hostName) {
  m_socket->connectToHost(hostName, 10087, QTcpSocket::ReadWrite,
                          QTcpSocket::AnyIPProtocol);
  // auto isOk = m_socket->waitForConnected(3000);
  // LOG_INFO << isOk;
}

bool TcpSocket::sendFrame(Instruction instr, const QByteArray &pb_payload,
                          int timeout) {
  if (!m_socket->isOpen())
    return false;

  QByteArray payload = pb_payload;
  payload.push_back(static_cast<char>(static_cast<uint8_t>(instr)));

  QByteArray frame;
  if (cobscrc::packFrameQt(payload, frame) != cobscrc::Status::Ok) {
    return false;
  }

  qint64 n = m_socket->write(frame);
  if (n != frame.size())
    return false;

  m_timer.start(timeout);

  return true;
}

bool TcpSocket::isConnection() { return m_socket->isOpen() && m_isConnect; }

void TcpSocket::close() {
  int timeoutMs = 3000;
  if (!m_socket)
    return;

  // 可选：告诉服务器我要下线（建议加一个 BYE/Logout 指令）
  // sendByeFrame();  // 自己的协议，没就略过

  m_socket->flush();              // 把缓冲区数据尽量发出去
  m_socket->disconnectFromHost(); // 发起优雅关闭（FIN）

  if (m_socket->state() != QAbstractSocket::UnconnectedState) {
    // 等待对端响应关闭
    // m_socket->waitForDisconnected(timeoutMs);
  }
  if (m_socket->state() != QAbstractSocket::UnconnectedState) {
    // 还没关掉就强制中断（会 RST）
    m_socket->abort();
  }

  m_isConnect = false;
}

void TcpSocket::readReady() {

  m_rxBuf += m_socket->readAll();

  for (;;) {
    int pos = m_rxBuf.indexOf('\0'); // COBS 帧分隔符
    if (pos < 0)
      break; // 不完整，等待更多数据

    QByteArray oneFrame = m_rxBuf.left(pos); // 不含 0x00
    m_rxBuf.remove(0, pos + 1);

    // 解包
    QByteArray payload;
    if (cobscrc::unpackFrameQt(oneFrame, payload) != cobscrc::Status::Ok) {
      // CRC/格式错误 — 丢弃该帧
      continue;
    }
    if (payload.isEmpty())
      continue;
    Instruction instr =
        static_cast<Instruction>(static_cast<uint8_t>(payload.back()));
    payload.chop(1); // 去掉尾部 1 字节指令，留下 pb 数据

    // emit frameReceived(instr, payload);

    m_timer.stop();
    emit frameReady(DE_Received, instr, payload);
  }
}

void TcpSocket::slotTimeout() {
  // m_isConnect = false;

  emit frameReady(DE_Timeout);

  // emit stateChanged(QAbstractSocket::UnconnectedState);
}

void TcpSocket::slotStateChanged(QAbstractSocket::SocketState sta) {
  if (QAbstractSocket::ConnectedState == sta) {
    m_isConnect = true;
  }
  emit stateChanged(sta);
}

