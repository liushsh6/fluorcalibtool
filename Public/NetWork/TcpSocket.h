#ifndef TCPSOCKET_H
#define TCPSOCKET_H

#include <QObject>
#include <QTcpSocket>
#include <QTimer>

#include "InstrDef.h"
#include "Utils/Singleton.h"

class TcpSocket : public QObject, public Singleton<TcpSocket> {
  Q_OBJECT
  friend class Singleton<TcpSocket>;
  explicit TcpSocket(QObject *parent = nullptr);

 public:
  enum EventType {
    DE_Sent = 0,  // 发送完成
    DE_Timeout,   // 接收超时
    DE_Received,  // 成功接收并解包
  };

 public:
  void connectToHost(const QString &hostName);
  bool sendFrame(Instruction instr, const QByteArray &pb_payload,
                 int timeout_ms = 5000);
  bool isConnection();
  void close();

 signals:
  void errorOccurred(QAbstractSocket::SocketError sta);
  void stateChanged(QAbstractSocket::SocketState sta);

  void frameReady(TcpSocket::EventType event,
                  Instruction instr = Instruction::Unknown,
                  QByteArray data = QByteArray());

 private slots:
  void readReady();
  void slotTimeout();
  void slotStateChanged(QAbstractSocket::SocketState sta);

 private:
  QTcpSocket *m_socket;

  QTimer m_timer;
  bool m_isConnect = false;

  QByteArray m_rxBuf;  // 粘包/拆包缓存
};

#endif  // TCPSOCKET_H
