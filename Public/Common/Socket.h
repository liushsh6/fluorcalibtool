#ifndef SOCKET_H
#define SOCKET_H

#include <QTcpServer>
#include <QTcpSocket>

#include "Public/Utils/Singleton.h"

enum Instr : uint {
  None = 0x0000,
  Test = 0x0001,
  Continuous_Measurement = 0x1001,
  Calibration_Measurement = 0x1002,
};

// Instr m_instruction;
// QByteArray m_data;

class Socket : public QObject, public Singleton<Socket> {
  Q_OBJECT
  friend class Singleton<Socket>;

 private:
  explicit Socket(QObject *parent = nullptr);

 public:
  void connectToHost(
      const QString &hostName, quint16 port,
      QTcpSocket::OpenMode mode = QTcpSocket::ReadWrite,
      QTcpSocket::NetworkLayerProtocol protocol = QTcpSocket::AnyIPProtocol);

  void write(Instr instr, QByteArray data);

 signals:
  void errorOccurred(QAbstractSocket::SocketError sta);
  void stateChanged(QAbstractSocket::SocketState sta);
  void readyFrame(Instr instruction, QByteArray data);

 private slots:
  void readReady();

 private:
  enum State { Sta_Head, Sta_Instr, Sta_Length, Sta_Data };

  QTcpSocket *m_socket;
  State m_curState = Sta_Head;

  uint m_index;
  uint m_instr;
  uint m_lenght;
  QByteArray m_data;
};

#endif  // SOCKET_H
