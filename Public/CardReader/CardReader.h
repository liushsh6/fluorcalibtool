#ifndef CARDREADER_H
#define CARDREADER_H

#include <QObject>
#include <QQueue>
#include <QSerialPort>

#include "HXW523.h"
#include "Utils/Singleton.h"

class CardReader : public QObject, public Singleton<CardReader> {
  Q_OBJECT
  friend class Singleton<CardReader>;
  explicit CardReader(QObject *parent = nullptr);

 public:
  enum ErrorSta {
    ES_CmdExecuteErr,
    ES_CardStatusErr,
    // ES_ExecutingCmd,  // 命令正在执行
  };

 public:
  bool open(QString dev);

  // 读写块
  bool writeData(QByteArray buf);
  bool readData();

  // 读uid
  bool readUid();

  // 操作蜂鸣器
  bool openBuzzer(bool on);

 signals:
  void error(ErrorSta, HXW523::CardStatus);
  void readReady(QByteArray);

 private slots:
  void protocolError(HXW523::ProtocolError err);
  void recvFrame(HXW523::CardCmd cmd, HXW523::CardStatus cardSta,
                 QByteArray data);

 private:
  void executeCmdQueue();

 private:
  HXW523 *m_hxw523;

  struct CmdFrame {
    HXW523::CardCmd m_cmd;
    QByteArray m_data;
  };
  QQueue<CmdFrame> m_cmdQueue;
  CmdFrame m_currCmd;

  int m_readSize = -1;
  bool m_isExec = false;
  QByteArray m_cardData;
  std::vector<quint8> m_canUseBlockVect;
};

#endif  // CARDREADER_H
