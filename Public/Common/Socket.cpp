#include "Socket.h"

Socket::Socket(QObject *parent) : QObject{parent} {
  m_socket = new QTcpSocket(this);

  connect(m_socket, &QTcpSocket::readyRead, this, &Socket::readReady);
  connect(m_socket, SIGNAL(stateChanged(QAbstractSocket::SocketState)), this,
          SIGNAL(stateChanged(QAbstractSocket::SocketState)));
  connect(m_socket, SIGNAL(errorOccurred(QAbstractSocket::SocketError)), this,
          SIGNAL(errorOccurred(QAbstractSocket::SocketError)));
}

void Socket::connectToHost(const QString &hostName, quint16 port,
                           QIODevice::OpenMode mode,
                           QAbstractSocket::NetworkLayerProtocol protocol) {
  m_socket->connectToHost(hostName, port, mode, protocol);
}

void Socket::write(Instr instr, QByteArray data) {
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
}

void Socket::readReady() {
  QByteArray rBuffer = m_socket->readAll();
  qDebug() << rBuffer;

  for (int i = 0; i < rBuffer.size(); i++) {
    unsigned char byte = rBuffer.at(i);
    // qDebug() << m_curState << byte;

    switch (m_curState) {
      case Sta_Head: {
        if (byte == ':') {
          m_curState = Sta_Instr;
          m_instr = None;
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
        // qDebug() << nibble << QString::number(m_instr, 16);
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
          qDebug() << QString::number(m_instr, 16);
          emit readyFrame(static_cast<Instr>(m_instr), m_data);
          m_curState = Sta_Head;
        }

      } break;
    }
  }
}
