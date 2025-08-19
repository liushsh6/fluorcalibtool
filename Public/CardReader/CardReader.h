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
    ES_Unknown,
    ES_CheckErr,

    // ES_CmdExecuteErr,
    // ES_CardStatusErr,
    // ES_ExecutingCmd,  // 命令正在执行
  };

  enum CardStatus { CS_GetId, CS_Read, CS_Write };

 public:
  bool open(QString dev);
  void close();
  bool isOpen();
  bool isExecute();

  // 读写块
  bool writeData(QByteArray buf);
  bool readData(bool onSearch = true);

  // 读uid
  bool readUid();

  // 操作蜂鸣器
  bool buzzer(quint16 delay, quint16 time = 1);
  bool openBuzzer(bool on);

  QByteArray cardUid();
  void clearUid();

  static uchar cardType(QByteArray cardUid);

 signals:
  void cardStatus(HXW523::CardStatus);
  void readReady(QByteArray);
  void closing();
  void readCardId(QByteArray);
  void errorStatus(CardReader::ErrorSta);

 private slots:
  void protocolError(HXW523::ProtocolError err);
  void recvFrame(HXW523::CardCmd cmd, HXW523::CardStatus cardSta,
                 QByteArray data);
  void executeCmdQueue();

 private:
  /** 把绝对块号映射成扇区号
   *  MIFARE 1 K：0-127 块，每 4 块一扇区；
   *  MIFARE 4 K：128-255 块，每 16 块一扇区。 */
  static inline int blockToSector(int block);

 private:
  //
  bool delay(quint16 time);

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
  QByteArray m_cardUid;
  std::vector<quint8> m_canUseBlockVect;

  QTimer *m_timer;

  char mc_jzgBlock1[16] = {0x68, 0x00, 0x01, 0x00, 0x00, 0x16};
  char mc_jzgBlock2[16] = {0x68, 0x00, 0x02, 0x54, 0x48, 0x06, 0x16};
};

#endif  // CARDREADER_H
