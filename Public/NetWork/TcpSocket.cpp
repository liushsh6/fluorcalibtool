#include "TcpSocket.h"

#include "Public/NetWork/Protocol/HandShake.h"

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

bool TcpSocket::sendFrame(Instruction instr, QByteArray data, int timeout) {
  if (!m_socket->isOpen()) return false;

  QByteArray buf;
  buf.append(':');

  // 2. 命令码：4字节ASCII十六进制（大写，不足4位补前导0）
  QString instrStr = QString("%1")
                         .arg(static_cast<uint>(instr), 4, 16, QLatin1Char('0'))
                         .toUpper();
  buf.append(instrStr.toLocal8Bit());  // 占第2~5字节（4字节）

  // 3. 数据长度：4字节ASCII十六进制（大写，不足4位补前导0）
  QString sizeStr =
      QString("%1").arg(data.size(), 4, 16, QLatin1Char('0')).toUpper();
  buf.append(sizeStr.toLocal8Bit());  // 占第6~9字节（4字节）

  buf.append(data);

  m_socket->write(buf);

  m_timer.start(timeout);

  return true;
}

bool TcpSocket::isConnection() { return m_socket->isOpen() && m_isConnect; }

void TcpSocket::close() {
  int timeoutMs = 3000;
  if (!m_socket) return;

  // 可选：告诉服务器我要下线（建议加一个 BYE/Logout 指令）
  // sendByeFrame();  // 自己的协议，没就略过

  m_socket->flush();               // 把缓冲区数据尽量发出去
  m_socket->disconnectFromHost();  // 发起优雅关闭（FIN）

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
  QByteArray rBuffer = m_socket->readAll();
  LOG_DEBUG << rBuffer;

  for (int i = 0; i < rBuffer.size(); i++) {
    unsigned char byte = rBuffer.at(i);
    // LOG_DEBUG << m_curState << byte;

    switch (m_curState) {
      case Sta_Head: {
        if (byte == ':') {
          m_curState = Sta_Instr;
          m_instr = static_cast<uint>(Instruction::Unknown);
          m_data.clear();

          m_index = 1;
          m_instr = 0;
          m_lenght = 0;
        }
      } break;
      case Sta_Instr: {
        quint8 nibble = (byte >= 'A') ? (byte - 'A' + 10) : (byte - '0');

        if (m_index == 4) {
          m_instr |= nibble;

          m_curState = Sta_Length;
          m_index = 1;
        } else {
          m_instr |= (nibble << (4 - m_index) * 4);
          m_index++;
        }
        // LOG_DEBUG << nibble << QString::number(m_instr, 16);
      } break;
      case Sta_Length: {
        quint8 nibble = (byte >= 'A') ? (byte - 'A' + 10) : (byte - '0');
        if (m_index == 4) {
          m_lenght |= nibble;

          m_data.resize(m_lenght);
          m_curState = Sta_Data;
          m_index = 0;
        } else {
          m_lenght |= (nibble << (4 - m_index) * 4);
          m_index++;
        }
      } break;
      case Sta_Data: {
        m_data[m_index++] = byte;
        if (m_index >= m_lenght) {
          LOG_DEBUG << QString::number(m_instr, 16);
          handFrame(static_cast<Instruction>(m_instr), m_data);
          m_curState = Sta_Head;
        }

      } break;
    }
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

void TcpSocket::handFrame(Instruction instr, QByteArray data) {
  if (instr == Instruction::HandShake) {
    HandShakeRpy rpy;
    if (rpy.jsonFrom(data)) {
      if (rpy.m_reply == "ok") {
        m_isConnect = true;
        m_timer.stop();
        return;
      }
    }
  }
  m_timer.stop();

  // m_cmdData = cdt::CDFactory::instance().create(instr);
  // if (m_cmdData != nullptr) {
  //   QJsonDocument doc = QJsonDocument::fromJson(data);
  //   m_cmdData->jsonFrom(doc.object());
  // }
  emit frameReady(DE_Sent, instr, data);
}
