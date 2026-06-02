#ifndef DEVICESERVER_H
#define DEVICESERVER_H

#include <QAbstractSocket>
#include <QHash>
#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>

#include <cstdint>

#include "Utils/Singleton.h"

class QTcpServer;
class QTcpSocket;
class QUdpSocket;

struct ClientInfo {
  quint16 sendPort = 0;
  QHostAddress ip;
  QString deviceType;
  QString serialNumber;

  bool operator==(const ClientInfo &other) const { return ip == other.ip; }
};

class DeviceServer : public QObject, public Singleton<DeviceServer> {
  Q_OBJECT
  friend class Singleton<DeviceServer>;

public:
  enum class DeviceError {
    None = 0,
    Timeout,
    Busy,
    FrameError,
    ResponseError,

    Other,
  };

public:
  bool start();
  void stop();

  bool sendSignalAcq(QHostAddress client, uint32_t pointCount,
                     uint32_t repeatCount, uint32_t intervalMs);

  QList<ClientInfo> clients() const;

signals:
  void clientsChanged();

  void deviceError(DeviceError err);
  void signalAcqReceived(QByteArray data, uint32_t sampleCount,
                         bool compressed);

private slots:
  void onUdpReadyRead();
  void onNewConnection();
  void onRequestTimeout();

private:
  explicit DeviceServer(QObject *parent = nullptr);

  struct DeviceInfo {
    QTcpSocket *m_socket = nullptr;
    QByteArray m_rxBuffer;
    ClientInfo m_client;
  };

  void onReadyRead(QTcpSocket *socket);
  void onDisconnected(QTcpSocket *socket);
  void onSocketError(QTcpSocket *socket, QAbstractSocket::SocketError error);
  void onSocketStateChanged(QTcpSocket *socket,
                            QAbstractSocket::SocketState state);

  bool tryParseOneFrame(QTcpSocket *socket);
  bool sendPayload(QTcpSocket *socket, const QByteArray &payload);
  void sendUdpPayload(const QByteArray &payload, const QHostAddress &address,
                      quint16 port);

private:
  QUdpSocket *m_udp = nullptr;
  QTcpServer *m_tcpServer = nullptr;
  QTimer m_requestTimer;

  QHash<QHostAddress, QPair<QString, QString>> m_serialByAddr;
  QHash<QHostAddress, DeviceInfo> m_deviceByAddr;
};

#endif // DEVICESERVER_H
