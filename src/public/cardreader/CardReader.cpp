#include "CardReader.h"

#include "utils/MacrosLog.h"
#include <cstring>

namespace {
quint16 crc16_ccitt(const QByteArray &buf, quint16 init = 0xFFFF) {
  quint16 crc = init;
  for (int i = 0; i < buf.size(); ++i) {
    crc ^= quint16(quint8(buf[i])) << 8;
    for (int b = 0; b < 8; ++b) {
      if (crc & 0x8000)
        crc = (crc << 1) ^ 0x1021;
      else
        crc <<= 1;
    }
  }
  return crc;
}

inline bool isTrailerBlock(int block) {
  // 1K 部分：每 4 块第 3 块为扇区尾块；4K 扩展区：每 16 块第 15 块为尾块
  return (block < 0x80) ? (block % 4 == 3) : (block % 16 == 15);
}

} // namespace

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

  // 默认先按 1K 卡构建块表，保证不会访问 1K 卡不存在的块
  m_cardType = 0x00; // S50 1K
  rebuildBlockLayout();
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

  static const quint8 kHead = 0x68;
  static const quint8 kTail = 0x16;

  if (buf.size() > 0xFFFF) {
    LOG_WARN << "buf too bigger:" << buf.size();
    return false;
  }

  const quint16 payloadLen = static_cast<quint16>(buf.size());

  // 帧格式：[68][len_H][len_L][payload...][CRC16_H][CRC16_L][16]
  QByteArray frame;
  frame.reserve(3 + buf.size() + 2 + 1);
  frame.append(char(kHead));
  frame.append(char((payloadLen >> 8) & 0xFF));
  frame.append(char(payloadLen & 0xFF));
  frame.append(buf);

  const quint16 crc = crc16_ccitt(frame);
  frame.append(char((crc >> 8) & 0xFF));
  frame.append(char(crc & 0xFF));
  frame.append(char(kTail));

  const int totalSize = frame.size();

  const int dataCapacity = (int)m_canUseBlockVect.size() * 16;
  const int trailerCapacity = (int)m_trailerBlockVect.size() * 7;
  const int totalCapacity = dataCapacity + trailerCapacity;

  if (totalSize > totalCapacity) {
    LOG_WARN << "buf too big, size:" << totalSize
             << " capacity:" << totalCapacity;
    return false;
  }

  // 本次使用多少数据块、多少尾块
  const int bytesInDataBlocks = std::min(totalSize, dataCapacity);
  const int bytesInTrailer = totalSize - bytesInDataBlocks;

  const int dataBlockCnt = (bytesInDataBlocks + 15) / 16; // 需要写多少个数据块
  const int trailerBlockCnt = (bytesInTrailer + 7 - 1) / 7; // 每个尾块 7 字节

  QByteArray data;
  int sector = -1;
  int srcOff = 0;

  auto queueAuthForBlock = [&](quint8 blockNo) {
    int sec = blockToSector(blockNo);
    if (sec == sector)
      return;
    sector = sec;

    // 每个新扇区：先 GetUid 再鉴权
    QByteArray d;
    m_cmdQueue.enqueue({HXW523::ECC_GetUid, d});

    d.resize(8);
    d[0] = blockNo;
    d[1] = 0x00; // Key A
    d[2] = 0xff;
    d[3] = 0xff;
    d[4] = 0xff;
    d[5] = 0xff;
    d[6] = 0xff;
    d[7] = 0xff;
    m_cmdQueue.enqueue({HXW523::ECC_Authentication, d});
  };

  // ---------- 先写完整数据块（16B） ----------
  for (int i = 0; i < dataBlockCnt; ++i) {
    const quint8 blockNo = m_canUseBlockVect.at(i);
    queueAuthForBlock(blockNo);

    QByteArray blockBuf(16, char(0x00));
    const int remain = totalSize - srcOff;
    const int len = std::min(16, remain);
    std::memcpy(blockBuf.data(), frame.constData() + srcOff, len);
    srcOff += len;

    data.clear();
    data.append(char(blockNo));
    data.append(blockBuf);
    m_cmdQueue.enqueue({HXW523::ECC_WriteBlock, data});
  }

  // ---------- 再用扇区尾块 9~15 字节（共 7B） ----------
  for (int t = 0; t < trailerBlockCnt; ++t) {
    const quint8 blockNo = m_trailerBlockVect.at(t);
    queueAuthForBlock(blockNo);

    QByteArray blockBuf(16, char(0x00));

    // Key A 固定为 FF FF FF FF FF FF
    for (int k = 0; k < 6; ++k)
      blockBuf[k] = char(0xFF);

    // 访问位使用出厂传输配置 FF 07 80（全可读写）
    blockBuf[6] = char(0xFF);
    blockBuf[7] = char(0x07);
    blockBuf[8] = char(0x80);

    // byte 9~15 写用户数据
    const int remain = totalSize - srcOff;
    const int len = std::min(7, remain);
    for (int j = 0; j < len; ++j) {
      blockBuf[9 + j] = frame[srcOff + j];
    }
    srcOff += len;

    data.clear();
    data.append(char(blockNo));
    data.append(blockBuf);
    m_cmdQueue.enqueue({HXW523::ECC_WriteBlock, data});
  }

  Q_ASSERT(srcOff == totalSize);

  m_isExec = true;
  m_readSize = -1;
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

  if (cmd != m_currCmd.m_cmd) {
    m_isExec = false;
    m_cmdQueue.clear();
    emit cardStatus(cardSta);
    return;
  }

  if (cardSta != HXW523::ECS_Success) {
    m_isExec = false;
    m_cmdQueue.clear();
    emit cardStatus(cardSta);
    return;
  }

  // -------------------- 读块命令：解析线性数据 --------------------
  if (cmd == HXW523::ECC_ReadBlock) {
    quint8 blockNo = 0;
    if (!m_currCmd.m_data.isEmpty())
      blockNo = quint8(m_currCmd.m_data[0]);
    const bool trailer = isTrailerBlock(blockNo);

    // 第一次读：解析头部 [68][len_H][len_L]
    if (m_readSize == -1) {
      if (data.size() < 3) {
        emit errorStatus(CardReader::ES_CheckErr);
        m_cmdQueue.clear();
        m_isExec = false;
        emit cardStatus(HXW523::ECS_ReadFail);
        return;
      }

      const quint8 head = quint8(data[0]);
      if (head != 0x68) {
        LOG_WARN << "head error:" << head;
        emit errorStatus(CardReader::ES_CheckErr);
        m_cmdQueue.clear();
        m_isExec = false;
        emit cardStatus(HXW523::ECS_ReadFail);
        return;
      }

      const quint16 payloadLen =
          (quint16(quint8(data[1])) << 8) | quint16(quint8(data[2]));
      const int totalSize = 3 + payloadLen + 2 + 1;

      const int dataCapacity = static_cast<int>(m_canUseBlockVect.size()) * 16;
      const int trailerCapacity =
          static_cast<int>(m_trailerBlockVect.size()) * 7;
      const int totalCapacity = dataCapacity + trailerCapacity;

      if (totalSize <= 0 || totalSize > totalCapacity) {
        LOG_WARN << "invalid totalSize:" << totalSize
                 << " capacity:" << totalCapacity;
        emit errorStatus(CardReader::ES_CheckErr);
        m_cmdQueue.clear();
        m_isExec = false;
        emit cardStatus(HXW523::ECS_ReadFail);
        return;
      }

      m_readSize = totalSize;
      LOG_DEBUG << "payloadLen:" << payloadLen
                << " total frame size:" << m_readSize;

      // 第一块直接当普通数据块用（写入时就是从数据块 0 开始）
      m_cardData.clear();
      const int take0 = std::min(16, m_readSize);
      m_cardData.append(data.left(take0));

      // 计算本次需要多少数据块、多少尾块
      const int bytesInDataBlocks = std::min(m_readSize, dataCapacity);
      const int bytesInTrailer = m_readSize - bytesInDataBlocks;

      const int dataBlockCnt =
          (bytesInDataBlocks + 15) / 16; // 本次需要的数据块数
      const int trailerBlockCnt =
          (bytesInTrailer + 7 - 1) / 7; // 本次需要的尾块数

      // 排队后续要读的 block：先剩余数据块，再尾块
      std::vector<quint8> blocksToRead;
      blocksToRead.reserve(std::max(0, dataBlockCnt - 1) + trailerBlockCnt);

      for (int i = 1; i < dataBlockCnt; ++i)
        blocksToRead.push_back(m_canUseBlockVect.at(i));
      for (int t = 0; t < trailerBlockCnt; ++t)
        blocksToRead.push_back(m_trailerBlockVect.at(t));

      int sector = -1;
      QByteArray cmdData;

      for (quint8 blk : blocksToRead) {
        const int secTemp = blockToSector(blk);

        // 新扇区：先 GetUid 再鉴权
        if (secTemp != sector) {
          sector = secTemp;

          cmdData.clear();
          m_cmdQueue.enqueue({HXW523::ECC_GetUid, cmdData});

          cmdData.resize(8);
          cmdData[0] = blk;
          cmdData[1] = 0x00;
          cmdData[2] = 0xff;
          cmdData[3] = 0xff;
          cmdData[4] = 0xff;
          cmdData[5] = 0xff;
          cmdData[6] = 0xff;
          cmdData[7] = 0xff;
          m_cmdQueue.enqueue({HXW523::ECC_Authentication, cmdData});
        }

        cmdData.clear();
        cmdData.append(char(blk));
        m_cmdQueue.enqueue({HXW523::ECC_ReadBlock, cmdData});
      }
    }
    // 后续读块：从数据块或尾块中抽取对应区段
    else {
      const int need = m_readSize - m_cardData.size();
      if (need > 0) {
        QByteArray part;
        if (trailer) {
          if (data.size() < 10) {
            emit errorStatus(CardReader::ES_CheckErr);
            m_cmdQueue.clear();
            m_isExec = false;
            emit cardStatus(HXW523::ECS_ReadFail);
            return;
          }
          // 尾块只取 byte 9~15
          part = data.mid(9, 7);
        } else {
          // 普通数据块取整块
          part = data;
        }

        if (part.size() > need)
          part.truncate(need);
        m_cardData.append(part);
      }
    }

    // 所有排队命令执行完，开始验证 CRC 并回调
    if (m_cmdQueue.isEmpty()) {
      if (m_cardData.size() < 6) {
        emit errorStatus(CardReader::ES_CheckErr);
      } else {
        const quint8 head = quint8(m_cardData[0]);
        const quint8 tail = quint8(m_cardData[m_cardData.size() - 1]);
        if (head != 0x68 || tail != 0x16) {
          LOG_WARN << "head/tail error:" << head << tail;
          emit errorStatus(CardReader::ES_CheckErr);
        } else {
          const quint16 payloadLen = (quint16(quint8(m_cardData[1])) << 8) |
                                     quint16(quint8(m_cardData[2]));
          const int expectedSize = 3 + payloadLen + 2 + 1;

          if (expectedSize != m_cardData.size()) {
            LOG_WARN << "size mismatch, expected:" << expectedSize
                     << " actual:" << m_cardData.size();
            emit errorStatus(CardReader::ES_CheckErr);
          } else {
            const int crcPos = 3 + payloadLen;
            const quint16 crcRead = (quint16(quint8(m_cardData[crcPos])) << 8) |
                                    quint16(quint8(m_cardData[crcPos + 1]));

            QByteArray crcBuf = m_cardData.left(crcPos);
            const quint16 crcCalc = crc16_ccitt(crcBuf);

            LOG_DEBUG << "crc calc/read:" << QString::number(crcCalc, 16)
                      << QString::number(crcRead, 16);

            if (crcCalc != crcRead) {
              emit errorStatus(CardReader::ES_CheckErr);
            } else {
              // 一切正常，只把业务 payload 丢给上层
              QByteArray payload = m_cardData.mid(3, payloadLen);
              emit readReady(payload);
            }
          }
        }
      }

      m_readSize = -1; // 读操作结束，复位状态
    }
  }

  // ------------------ 其它命令 ------------------
  else if (cmd == HXW523::ECC_GetUid) {
    // data = [CardType, UID...]
    uchar type = 0xff;
    if (!data.isEmpty())
      type = quint8(data[0]);

    // 根据 CardType 直接区分 S50 / S70
    uchar newType = 0x00; // 默认按 1K
    if (type == 0x00) {
      newType = 0x00; // S50 1K
    } else if (type == 0x01) {
      newType = 0x01; // S70 4K
    } else {
      newType = 0x00; // 其它或 0xFF，保守按 1K
    }

    if (newType != m_cardType) {
      m_cardType = newType;
      rebuildBlockLayout(); // 这里会在 64 / 256 块之间切换
    }

    // 真正的 UID 建议把 CardType 剥掉，只保留 UID 部分
    if (data.size() > 1)
      m_cardUid = data.mid(1);
    else
      m_cardUid.clear();

    emit readCardId(m_cardUid);
  }

  // ------------------ 驱动状态收尾 ------------------
  if (m_cmdQueue.isEmpty()) {
    m_isExec = false;
    emit cardStatus(cardSta);
  } else {
    this->executeCmdQueue();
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
    case 0x0C:
      type = 0x00;
      break; // S50
    case 0x1A:
      type = 0x01;
      break; // S70
    case 0x44:
      type = 0x02;
      break; // UL AES (这里先不支持)
    default:
      type = 0xff;
      break;
    }
  }
  return type;
}

void CardReader::rebuildBlockLayout() {
  m_canUseBlockVect.clear();
  m_trailerBlockVect.clear();

  int maxBlock = 0;
  switch (m_cardType) {
  case 0x00: // S50 1K：0~63
    maxBlock = 64;
    break;
  case 0x01: // S70 4K：0~255
    maxBlock = 256;
    break;
  default:
    // 未识别的类型，先保守按 1K 处理，避免访问不存在的块
    maxBlock = 64;
    break;
  }

  for (int i = 0; i < maxBlock; ++i) {
    if (i == 0)
      continue; // 厂家块不用

    if (isTrailerBlock(i)) {
      m_trailerBlockVect.push_back(static_cast<quint8>(i));
    } else {
      m_canUseBlockVect.push_back(static_cast<quint8>(i));
    }
  }

  LOG_DEBUG << "rebuildBlockLayout, type:" << m_cardType
            << " data blocks:" << m_canUseBlockVect.size()
            << " trailer blocks:" << m_trailerBlockVect.size();
}