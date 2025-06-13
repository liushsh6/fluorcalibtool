#include "HXW523.h"

#include "Utils/MacrosLog.h"

HXW523::HXW523(QObject *parent) : QObject{parent} {
  m_serialPort = new QSerialPort(this);
  connect(m_serialPort, SIGNAL(readyRead()), this, SLOT(receiveInfo()));
  connect(m_serialPort, SIGNAL(errorOccurred(QSerialPort::SerialPortError)),
          this, SLOT(handError(QSerialPort::SerialPortError)));

  m_timer = new QTimer(this);
  m_timer->setSingleShot(true);
  connect(m_timer, SIGNAL(timeout()), this, SLOT(onRecvTimeout()));
}

bool HXW523::open(QString dev) {
  m_serialPort->setPortName(dev);
  if (m_serialPort->isOpen()) {
    m_serialPort->close();
  }

  // 将设置的串口参数写入
  m_serialPort->setBaudRate(QSerialPort::Baud115200);
  m_serialPort->setDataBits(QSerialPort::Data8);
  m_serialPort->setStopBits(QSerialPort::OneStop);
  m_serialPort->setParity(QSerialPort::NoParity);
  m_serialPort->setFlowControl(QSerialPort::NoFlowControl);

  // 打开串口
  if (!m_serialPort->open(QIODevice::ReadWrite)) {
    LOG_WARN << "the serial" << dev << "open error!"
             << m_serialPort->errorString();
    return false;
  } else {
    LOG_WARN << "the serial" << dev << "open success!";
  }

  return true;
}

void HXW523::close() { m_serialPort->close(); }

bool HXW523::isOpen() { return m_serialPort->isOpen(); }

bool HXW523::sendCmd(CardCmd cmd, const QByteArray &data, int timout) {
  QByteArray buffer;
  buffer.clear();

  // 帧长度=数据长度+协议长度
  int frameLen = data.size() + SEND_BASE_LEN;
  if (frameLen >= MAX_FRAME_LEN) {
    LOG_WARN << "error : frameLen > MAX_FRAME_LEN";
    return false;
  }

  buffer.resize(frameLen);

  buffer[0] = FrameFormat::EFF_Head;
  buffer[1] = cmd;
  buffer[2] = data.size();

  for (int i = 0; i < data.size(); i++) {
    buffer[3 + i] = data[i];
  }

  quint8 bcc = 0;
  for (int i = 1; i < frameLen - 2; i++) {
    bcc ^= buffer[i];
  }
  bcc = ~bcc;
  buffer[frameLen - 2] = bcc;
  buffer[frameLen - 1] = FrameFormat::EFF_Tail;

  m_currCmd = cmd;

  // LOG_DEBUG << "serial write:" << buffer.toHex() << "timeOut:" << timout;
  m_timer->start(timout);
  auto writeSize = m_serialPort->write(buffer);
  if (writeSize != buffer.size()) {
    m_timer->stop();
    LOG_WARN << "card serail write fail!" << writeSize << buffer.size();
    return false;
  }
  // LOG_DEBUG << "card serail write success!";

  return true;
}

void HXW523::receiveInfo() {
  QByteArray buf = m_serialPort->readAll();
  LOG_DEBUG << "serial read" << buf.toHex();

  // 帧接收状态机
  enum RecvState {
    E_Head = 0,
    E_Ctrl,
    E_Statu,
    E_Length,
    E_Data,
    E_Check,
    E_Tail,
  };

  RecvState sta = E_Head;

  CardCmd cmd;
  CardStatus cardSta;
  QByteArray data;
  int length;
  int checkSum = 0;
  for (int i = 0; i < buf.size(); i++) {
    char byte = buf.at(i);

    // LOG_DEBUG << i << (int)byte << sta;

    switch (sta) {
      case E_Head:
        if (byte == EFF_Head) {
          checkSum ^= byte;
          sta = E_Ctrl;
        }
        break;
      case E_Ctrl:
        checkSum ^= byte;
        cmd = static_cast<CardCmd>(byte);
        sta = E_Statu;
        break;
      case E_Statu:
        checkSum ^= byte;
        cardSta = static_cast<CardStatus>(byte);
        sta = E_Length;
        break;
      case E_Length:
        checkSum ^= byte;
        length = byte;
        sta = length ? E_Data : E_Check;
        break;
      case E_Data:
        checkSum ^= byte;
        data.append(byte);
        if (data.length() >= length) {
          sta = E_Check;
        }
        break;
      case E_Check:
        // LOG_DEBUG << byte << checkSum;
        sta = E_Tail;
        // if (byte == checkSum) {
        //   sta = E_Tail;
        // } else {
        //   emit protocolError(EPE_CheckSumErr);
        // }
        break;
      case E_Tail:
        if (byte == EFF_Tail) {
          if (m_currCmd == cmd) {
            LOG_DEBUG << "frame parsing success";
            emit recvFrame(cmd, cardSta, data);
          } else {
            emit protocolError(EPE_CmdErr);
          }
        }
        break;
      default:
        break;
    }
  }
}

void HXW523::onRecvTimeout() { emit protocolError(EPE_Timeout); }

void HXW523::handError(QSerialPort::SerialPortError error) {
  LOG_DEBUG << error;
  if (error == QSerialPort::ResourceError || error == QSerialPort::ReadError) {
    m_serialPort->close();

    emit closing();
  }
}
