#ifndef TCPSERVER_H
#define TCPSERVER_H

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>

#include "InstrDef.h"
#include "Utils/Singleton.h"

class TcpServer : public QObject, public Singleton<TcpServer> {
  Q_OBJECT
  friend class Singleton<TcpServer>;
  explicit TcpServer(QObject *parent = nullptr);

 public:
  bool listen();
  void close();

  bool sendFrame(Instruction instr, const QByteArray &payload);

 signals:
  void newConnection(QString ip);
  void frameReady(Instruction instr, QByteArray data);
  void errorOccurred(QAbstractSocket::SocketError sta);
  void stateChanged(QAbstractSocket::SocketState sta);

 private slots:
  void onNewConnection();
  void onReadyRead();
  void onDisconnected();
  void onSocketError(QAbstractSocket::SocketError err);
  void onSocketStateChanged(QAbstractSocket::SocketState st);

 private:
  QTcpServer *m_server = nullptr;
  QTcpSocket *m_socket = nullptr;

  QByteArray m_rxBuf;  // 粘包缓冲
};

#endif  // TCPSERVER_H
