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
#include <optional>

#include "utils/Singleton.h"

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
    DuplicateHostAddress,
    DuplicateSerialNumber,

    Other,
  };

public:
  bool start();
  void stop();

  bool sendSignalAcq(QHostAddress client, uint32_t pointCount,
                     uint32_t repeatCount, uint32_t intervalMs);
  bool isAcquiring() const { return m_acquisition.has_value(); }
  void cancelAcquisition(const QString &serialNumber);

  QList<ClientInfo> clients() const;

signals:
  void clientsChanged();
  void acquisitionStateChanged(bool active);

  void deviceError(DeviceError err);
  void signalAcqReceivedFromDevice(QByteArray data, uint32_t sampleCount,
                                   bool compressed, QString serialNumber);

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

  void onReadyRead(const QHostAddress &address, QTcpSocket *socket);
  void onDisconnected(const QHostAddress &address, QTcpSocket *socket);
  void onSocketError(QTcpSocket *socket, QAbstractSocket::SocketError error);
  bool hasConnectedDevice(const QHostAddress &address) const;
  void removeDevice(const QHostAddress &address);

  bool tryParseOneFrame(const QHostAddress &address, QTcpSocket *socket);
  bool sendPayload(QTcpSocket *socket, const QByteArray &payload);
  void finishAcquisition();
  void abortAcquisition();
  void failAcquisition(QTcpSocket *socket, DeviceError error);
  void sendUdpPayload(const QByteArray &payload, const QHostAddress &address,
                      quint16 port);

private:
  QUdpSocket *m_udp = nullptr;
  QTcpServer *m_tcpServer = nullptr;
  QTimer m_requestTimer;
  struct Acquisition {
    QTcpSocket *socket;
    QString serialNumber;
    uint32_t pointCount;
    uint32_t remaining;
    int nextFrameTimeoutMs;
  };
  std::optional<Acquisition> m_acquisition;

  QHash<QString, QHostAddress> m_addrBySerial;
  QHash<QHostAddress, QPair<QString, QString>> m_serialByAddr;
  QHash<QHostAddress, DeviceInfo> m_deviceByAddr;
};

#endif // DEVICESERVER_H
