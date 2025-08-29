#ifndef TCPSOCKET_H
#define TCPSOCKET_H

#include <QObject>
#include <QTcpSocket>
#include <QTimer>

#include "Frame/InstrDef.h"
#include "Public/NetWork/Frame/ICmdData.h"
#include "Public/Utils/Singleton.h"

class TcpSocket : public QObject, public Singleton<TcpSocket> {
  Q_OBJECT
  friend class Singleton<TcpSocket>;
  explicit TcpSocket(QObject *parent = nullptr);

 public:
  enum EventType {
    DE_Sent = 0,  // 发送完成
    DE_Timeout,   // 接收超时
  };

 public:
  void connectToHost(const QString &hostName);
  bool sendFrame(Instruction instr, QByteArray data, int timeout = 5000);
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
  void handFrame(Instruction instr, QByteArray data);

 private:
  QTcpSocket *m_socket;

  QTimer m_timer;
  bool m_isConnect = false;

  // 接收状态机
  uint m_index;
  uint m_instr;
  uint m_lenght;
  QByteArray m_data;

  std::unique_ptr<cdt::ICmdData> m_cmdData;

  enum { Sta_Head, Sta_Instr, Sta_Length, Sta_Data } m_curState = Sta_Head;
};

#endif  // TCPSOCKET_H
