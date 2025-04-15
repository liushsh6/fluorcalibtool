#include "CardReader.h"

#include "MacrosLog.h"

CardReader::CardReader(QObject *parent) : QObject{parent} {
  m_hxw523 = new HXW523(this);

  connect(m_hxw523, SIGNAL(protocolError(HXW523::ProtocolError)), this,
          SLOT(protocolError(HXW523::ProtocolError)));
  connect(m_hxw523,
          SIGNAL(recvFrame(HXW523::CardCmd, HXW523::CardStatus, QByteArray)),
          this,
          SLOT(recvFrame(HXW523::CardCmd, HXW523::CardStatus, QByteArray)));

  for (int i = 1; i < 64; i++) {
    if (i % 4 != 3) {
      m_canUseBlockVect.push_back(i);
    }
  }
}

bool CardReader::open(QString dev) { return m_hxw523->open(dev); }

bool CardReader::writeData(QByteArray buf) {
  int bufSize = buf.size() + 3;
  quint32 blockCnt = (bufSize / 16) + ((bufSize % 16) > 0);
  if (blockCnt > m_canUseBlockVect.size()) {
    LOG_WARN << "buf too bigger" << buf.size()
             << "max size:" << m_canUseBlockVect.size() * 16;
    return false;
  }

  buf.prepend(QByteArray::number(buf.size()));

  int sector = -1;
  for (quint32 i = 0; i < blockCnt; i++) {
    int secTemp = m_canUseBlockVect.at(i) / 4;
    if (secTemp != sector) {
      sector = secTemp;

      QByteArray data;

      data.clear();
      m_cmdQueue.enqueue({HXW523::ECC_GetUid, data});

      data.append(m_canUseBlockVect.at(i));
      m_cmdQueue.enqueue({HXW523::ECC_Authentication, data});
    }

    m_cmdQueue.enqueue({HXW523::ECC_WriteBlock, buf.mid(i * 16, 16)});
  }

  this->executeCmdQueue();

  return true;
}

void CardReader::readData() {}

void CardReader::readUid() {
  QByteArray buf;
  m_hxw523->sendCmd(HXW523::ECC_GetUid, buf);
}

void CardReader::openBuzzer(bool on) {
  QByteArray buf;
  buf.append(on);
  m_hxw523->sendCmd(HXW523::ECC_Buzzer, buf);
}

void CardReader::protocolError(HXW523::ProtocolError err) {}

void CardReader::recvFrame(HXW523::CardCmd cmd, HXW523::CardStatus cardSta,
                           QByteArray data) {
  if (cmd == m_currCmd.m_cmd) {
    if (cardSta == HXW523::ECS_Success) {
      m_cardData.append(data);
    } else {
      emit error(ES_CardStatusErr, cardSta);
    }
  } else {
    emit error(ES_CmdExecuteErr, cardSta);
  }
}

void CardReader::executeCmdQueue() {
  m_cardData.clear();

  m_currCmd = m_cmdQueue.dequeue();
  m_hxw523->sendCmd(m_currCmd.m_cmd, m_currCmd.m_data);
}
