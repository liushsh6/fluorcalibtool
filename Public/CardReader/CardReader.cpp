#include "CardReader.h"

#include "Utils/MacrosLog.h"

CardReader::CardReader(QObject *parent) : QObject{parent} {
  m_hxw523 = new HXW523(this);
  connect(m_hxw523, SIGNAL(protocolError(HXW523::ProtocolError)), this,
          SLOT(protocolError(HXW523::ProtocolError)));
  connect(m_hxw523,
          SIGNAL(recvFrame(HXW523::CardCmd, HXW523::CardStatus, QByteArray)),
          this,
          SLOT(recvFrame(HXW523::CardCmd, HXW523::CardStatus, QByteArray)));
  connect(m_hxw523, SIGNAL(closing()), this, SIGNAL(closing()));

  m_timer = new QTimer(this);
  m_timer->setSingleShot(true);
  connect(m_timer, SIGNAL(timeout()), this, SLOT(executeCmdQueue()));

  for (int i = 4; i < 64 * 4; i++) {
    if (i < 0x80) {
      if (i % 4 != 3) {
        m_canUseBlockVect.push_back(i);
      }
    } else {
      if (i % 16 != 15) {
        m_canUseBlockVect.push_back(i);
      }
    }
  }
}

bool CardReader::open(QString dev) { return m_hxw523->open(dev); }

void CardReader::close() { m_hxw523->close(); }

bool CardReader::isOpen() { return m_hxw523->isOpen(); }

bool CardReader::isExecute() { return m_isExec; }

bool CardReader::writeData(QByteArray buf) {
  if (!isOpen()) {
    LOG_WARN << "Serial is do not open...";
    return false;
  }

  if (m_isExec) {
    LOG_WARN << "Command is executing...";
    return false;
  }

  qint8 head = 0x68, tail = 0x16;
  qint16 dataSize = buf.size();

  QByteArray dataBuf;
  // dataBuf.resize(buf.size() + 3);

  QDataStream out(&dataBuf, QIODevice::WriteOnly);
  out.setVersion(QDataStream::Qt_4_8);
  out << head << dataSize /*<< data1 << dataSize*/;  // 写入数据大小
  out.writeRawData(buf.constData(), buf.size());     // 写入实际数据

  quint64 sum = 0;
  for (int i = 3; i < dataBuf.size(); i++) {
    sum += dataBuf[i];
  }
  LOG_DEBUG << "sum:" << sum << sum % 8;
  out << quint8(sum % 8) << tail;

  // return false;

  // out << quint16(0x0016);

  LOG_DEBUG << "write data:" << dataBuf.size() << dataBuf.toHex();

  // 数据块
  int bufSize = dataBuf.size();
  quint32 blockCnt = (bufSize / 16) + ((bufSize % 16) > 0);
  if (blockCnt > m_canUseBlockVect.size()) {
    LOG_WARN << "buf too bigger" << buf.size()
             << "max size:" << m_canUseBlockVect.size() * 16;
    return false;
  }

  QByteArray data;

  // jzg 1\2 数据块
  data.clear();
  m_cmdQueue.enqueue({HXW523::ECC_GetUid, data});

  data.clear();
  data.resize(8);
  data[0] = 1;
  data[1] = 0x00;
  data[2] = 0xff;
  data[3] = 0xff;
  data[4] = 0xff;
  data[5] = 0xff;
  data[6] = 0xff;
  data[7] = 0xff;
  m_cmdQueue.enqueue({HXW523::ECC_Authentication, data});

  mc_jzgBlock1[3] = bufSize / 0x10 + ((bufSize % 0x10) > 0);
  sum = mc_jzgBlock1[3] + mc_jzgBlock1[2];
  mc_jzgBlock1[4] = sum % 8;

  sum = mc_jzgBlock2[2] + mc_jzgBlock2[3] + mc_jzgBlock2[4];
  mc_jzgBlock2[5] = sum % 8;

  data.clear();
  data.append(1);
  data.append(mc_jzgBlock1, 6);
  m_cmdQueue.enqueue({HXW523::ECC_WriteBlock, data});
  data.clear();
  data.append(2);
  data.append(mc_jzgBlock2, 7);
  m_cmdQueue.enqueue({HXW523::ECC_WriteBlock, data});

  // 数据数据块
  int sector = -1;
  for (quint32 i = 0; i < blockCnt; i++) {
    // int secTemp = 0;
    // if (m_canUseBlockVect.at(i) < 0x80) {
    //   secTemp = m_canUseBlockVect.at(i) / 4;
    // } else {
    //   secTemp = m_canUseBlockVect.at(i) / 16;
    // }
    int secTemp = blockToSector(m_canUseBlockVect.at(i));

    if (secTemp != sector) {
      sector = secTemp;

      data.clear();
      m_cmdQueue.enqueue({HXW523::ECC_GetUid, data});

      data.clear();
      data.resize(8);
      data[0] = m_canUseBlockVect.at(i);
      data[1] = 0x00;
      data[2] = 0xff;
      data[3] = 0xff;
      data[4] = 0xff;
      data[5] = 0xff;
      data[6] = 0xff;
      data[7] = 0xff;
      m_cmdQueue.enqueue({HXW523::ECC_Authentication, data});
    }

    data.clear();
    data.append(m_canUseBlockVect.at(i));
    data.append(dataBuf.mid(i * 16, 16));
    m_cmdQueue.enqueue({HXW523::ECC_WriteBlock, data});
  }

  m_isExec = true;
  this->executeCmdQueue();

  return true;
}

bool CardReader::readData(bool onSearch) {
  if (!isOpen()) {
    LOG_WARN << "Serial is do not open...";
    return false;
  }

  if (m_isExec) {
    LOG_WARN << "Command is executing...";
    return false;
  }

  QByteArray data;

  if (onSearch) {
    data.clear();
    m_cmdQueue.enqueue({HXW523::ECC_GetUid, data});
  }

  data.resize(8);
  data[0] = m_canUseBlockVect[0];
  data[1] = 0x00;
  data[2] = 0xff;
  data[3] = 0xff;
  data[4] = 0xff;
  data[5] = 0xff;
  data[6] = 0xff;
  data[7] = 0xff;
  m_cmdQueue.enqueue({HXW523::ECC_Authentication, data});

  data.clear();
  data.append(m_canUseBlockVect[0]);
  m_cmdQueue.enqueue({HXW523::ECC_ReadBlock, data});

  m_isExec = true;
  m_readSize = -1;
  this->executeCmdQueue();
  return true;
}

bool CardReader::readUid() {
  if (!isOpen()) {
    LOG_WARN << "Serial is do not open...";
    return false;
  }

  QByteArray data;
  m_cmdQueue.enqueue({HXW523::ECC_GetUid, data});

  if (!m_isExec) {
    m_isExec = true;
    this->executeCmdQueue();
  }
  return true;
}

bool CardReader::buzzer(quint16 delay, quint16 time) {
  if (!isOpen()) {
    LOG_WARN << "Serial is do not open...";
    return false;
  }

  QByteArray buf;
  for (int i = 0; i < time; i++) {
    buf.clear();
    buf.append(i % 2 == 0);
    m_cmdQueue.enqueue({HXW523::ECC_Buzzer, buf});

    buf.clear();
    buf.append(delay >> 8);
    buf.append(delay);
    m_cmdQueue.enqueue({HXW523::ECC_Delay, buf});
  }
  buf.clear();
  buf.append(static_cast<char>(0));
  m_cmdQueue.enqueue({HXW523::ECC_Buzzer, buf});

  if (!m_isExec) {
    m_isExec = true;
    this->executeCmdQueue();
  }

  return true;
}

bool CardReader::openBuzzer(bool on) {
  if (!isOpen()) {
    LOG_WARN << "Serial is do not open...";
    return false;
  }

  QByteArray buf;
  buf.append(on);
  m_cmdQueue.enqueue({HXW523::ECC_Buzzer, buf});

  if (!m_isExec) {
    m_isExec = true;
    this->executeCmdQueue();
  }

  return true;
}

QByteArray CardReader::cardUid() { return m_cardUid; }

void CardReader::clearUid() { m_cardUid.clear(); }

bool CardReader::delay(quint16 time) {
  QByteArray buf;
  buf.append(time >> 8);
  buf.append(time);
  m_cmdQueue.enqueue({HXW523::ECC_Delay, buf});

  if (!m_isExec) {
    m_isExec = true;
    this->executeCmdQueue();
  }

  return true;
}

void CardReader::protocolError(HXW523::ProtocolError err) {
  m_cmdQueue.clear();
  m_isExec = false;
}

void CardReader::recvFrame(HXW523::CardCmd cmd, HXW523::CardStatus cardSta,
                           QByteArray data) {
  LOG_DEBUG << m_currCmd.m_cmd << cmd << cardSta << data.toHex();

  if (cmd == m_currCmd.m_cmd) {
    if (cardSta == HXW523::ECS_Success) {
      // read cmd
      if (cmd == HXW523::ECC_ReadBlock) {
        // parsed data len
        if (m_readSize == -1) {
          QByteArray lenBuf = data.left(3);
          QDataStream stream(&lenBuf, QIODevice::ReadOnly);

          qint8 a;
          qint16 b;
          stream >> a >> b;

          m_readSize = 2 + b + 3;
          // data.remove(0, 3);

          LOG_DEBUG << "readSize:" << m_readSize;
          // m_cmdQueue.clear();

          int sector = -1;
          quint32 blockCnt = (m_readSize / 16) + ((m_readSize % 16) > 0);
          for (quint32 i = 1; i < blockCnt; i++) {
            // int secTemp = m_canUseBlockVect.at(i) / 4;
            int secTemp = blockToSector(m_canUseBlockVect.at(i));  // 待验证...

            QByteArray data;
            /* 只有后面一定还会再读块时才鉴权 */
            if (secTemp != sector /*&& i < blockCnt - 1*/) {
              sector = secTemp;

              // data.clear();
              // m_cmdQueue.enqueue({HXW523::ECC_GetUid, data});

              data.clear();
              data.resize(8);
              data[0] = m_canUseBlockVect.at(i);
              data[1] = 0x00;
              data[2] = 0xff;
              data[3] = 0xff;
              data[4] = 0xff;
              data[5] = 0xff;
              data[6] = 0xff;
              data[7] = 0xff;
              m_cmdQueue.enqueue({HXW523::ECC_Authentication, data});
            }

            data.clear();
            data.append(m_canUseBlockVect.at(i));
            m_cmdQueue.enqueue({HXW523::ECC_ReadBlock, data});
          }

          m_cardData.clear();
        }

        // recv data
        m_cardData.append(data.left(m_readSize - m_cardData.size()));

        LOG_DEBUG << "========" << m_cmdQueue.size();
        if (m_cmdQueue.size() == 1) {
          LOG_DEBUG << "okk";
        }
        if (m_cmdQueue.isEmpty()) {
          LOG_DEBUG << "WHY1";
          if (m_cardData.size() < 6) {
            emit errorStatus(CardReader::ES_CheckErr);
          } else {
            LOG_DEBUG << "WHY2";
            quint64 sum = 0;
            for (int i = 3; i < m_cardData.size() - 2; i++) {
              sum += m_cardData[i];
            }
            LOG_DEBUG << "WHY2" << quint8(sum % 8)
                      << quint8(m_cardData[m_cardData.size() - 2]);
            if (quint8(sum % 8) != m_cardData[m_cardData.size() - 2]) {
              emit errorStatus(CardReader::ES_CheckErr);
            } else {
              LOG_DEBUG << "WHY3";
              emit readReady(m_cardData);
            }
          }
        }
      }

      // other cmd
      else if (cmd == HXW523::ECC_GetUid) {
        m_cardUid = data;
        emit readCardId(m_cardUid);
      }

      if (m_cmdQueue.isEmpty()) {
        m_isExec = false;
        emit cardStatus(cardSta);
      } else {
        this->executeCmdQueue();
      }

    } else {
      m_isExec = false;
      m_cmdQueue.clear();
      emit cardStatus(cardSta);
    }
  } else {
    m_isExec = false;
    m_cmdQueue.clear();
    emit cardStatus(cardSta);
  }
}

void CardReader::executeCmdQueue() {
  m_currCmd = m_cmdQueue.dequeue();
  if (m_currCmd.m_cmd == HXW523::ECC_Delay) {
    auto &arr = m_currCmd.m_data;
    auto time = quint16((quint8(arr[0]) << 8) + quint8(arr[1]));
    // LOG_DEBUG << time;
    m_timer->start(time);
  } else {
    m_hxw523->sendCmd(m_currCmd.m_cmd, m_currCmd.m_data);
  }
  // LOG_DEBUG << "===>" << QString::number(m_currCmd.m_cmd, 16)
  //           << m_currCmd.m_data.toHex() << m_cmdQueue.size();
}

int CardReader::blockToSector(int block) {
  // 0x80 (128) 以前仍按 4 块/扇区；之后按 16 块/扇区。
  return (block < 0x80) ? block / 4 : block / 16;
}

uchar CardReader::cardType(QByteArray cardUid) {
  uchar type = 0xff;
  if (cardUid.size() == 7) {
    switch ((cardUid[4] | (cardUid[5] << 8)) | cardUid[6]) {
      case 0x0C:      // atqa ：0x0004 sak 0x08
        type = 0x00;  // S50
        break;
      case 0x1A:      // atqa ：0x0002 sak 0x18
        type = 0x01;  // s70
        break;
      case 0x44:
        type = 0x02;
        break;
      default:
        type = 0xff;
        break;
    }
  }

  return type;
}
