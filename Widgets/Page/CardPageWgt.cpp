#include "CardPageWgt.h"

#include <QBuffer>
#include <QFileDialog>
#include <QMessageBox>
#include <QSerialPortInfo>
#include <cstring>

#include "Database/Po/PeakPo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SubItemPo.h"
#include "Database/QrPo/QrCtrl.h"
#include "Database/jzg/JzgCtrl.h"
#include "Middle/Service/DataSrv.h"
#include "QrCode/QrCodeItem.h"
#include "QrCode/QrCodeSrv.h"
#include "ui_CardPageWgt.h"

// ok
#include "Database/QrPo/ItemPoIO.h"

const quint8 cg_cardVersion = 0x01;

CardPageWgt::CardPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::CardPageWgt) {
  ui->setupUi(this);
  ui->lblVersion->setText(
      QString("0x%1").arg(cg_cardVersion, 2, 16, QChar('0')));

  this->initCardReader();
}

CardPageWgt::~CardPageWgt() { delete ui; }

void CardPageWgt::onEnter(EPageModel) {
  if (ui->btnOpenSerial->text() == tr("打开")) {
    on_tbtnRefreshPort_clicked();
  }

  ItemPtr ptr = DataSrv::instance().itemPtr();
  this->initDevice(ptr->m_deviceType);

  ui->letName->setText(ptr->m_name);
  ui->letBatch->setText(ptr->m_batchNumber);
  ui->letCode->setText(ptr->m_code);
  ui->sbxSerial->setValue(ptr->m_serialNumber);
  ui->detExpire->setDate(ptr->m_expiration);

  // ui->cbbDevice->setCurrentIndex(0);
  // this->on_btnGenerateQRcode_clicked();
  m_qrCode = QPixmap(":/Res/csszxsw.png");
  ui->lblCode->setPixmap(m_qrCode.scaled(300, 300));
}

bool CardPageWgt::onLeave(EPageModel next) {
  Q_UNUSED(next)

  if (ui->btnWriteCard->text() == tr("结束写卡")) {
    this->on_btnWriteCard_clicked();
  } else if (ui->btnReadCard->text() == tr("结束验卡")) {
    this->on_btnReadCard_clicked();
  }

  return true;
}

void CardPageWgt::initCardReader() {
  m_cardTimer = new QTimer(this);
  connect(m_cardTimer, &QTimer::timeout, this, &CardPageWgt::testCard);

  connect(&CardReader::instance(), &CardReader::cardStatus, this,
          &CardPageWgt::onReaderCardSta);
  connect(&CardReader::instance(), &CardReader::readReady, this,
          &CardPageWgt::readData);
  connect(&CardReader::instance(), &CardReader::closing, this, [=]() {
    if (ui->btnOpenSerial->text() == tr("关闭")) this->serialClose();
    if (ui->btnWriteCard->text() == tr("结束写卡")) this->writeClose();
    if (ui->btnReadCard->text() == tr("结束验卡")) this->readClose();

    this->appendMsg(tr("串口已经断开..."));
  });
  connect(&CardReader::instance(), &CardReader::errorStatus, this,
          [=](CardReader::ErrorSta sta) {
            if (sta == CardReader::ES_CheckErr) {
              this->appendMsg(tr("卡无效！请更换卡片后重试..."));
              m_cardTimer->start(1000);
            }
          });

  m_qrCode = QPixmap(":/Res/csszxsw.png");
  ui->lblCode->setPixmap(m_qrCode.scaled(300, 300));
}

void CardPageWgt::testCard() { CardReader::instance().readUid(); }

void CardPageWgt::readData(QByteArray buf) {
  buf.remove(0, 3);
  buf.remove(buf.size() - 2, 2);
  LOG_DEBUG << buf.size() << buf.toHex();

  m_dataBuffer = qUncompress(buf);
  LOG_DEBUG << m_dataBuffer.size() << m_dataBuffer.toHex();

  QBuffer buffer1(&m_dataBuffer);
  buffer1.open(QIODevice::ReadOnly);
  QDataStream in(&buffer1);
  in.setVersion(QDataStream::Qt_4_0);
  in.setByteOrder(QDataStream::BigEndian);
  in.setFloatingPointPrecision(QDataStream::SinglePrecision);

  quint8 version;
  in >> version;

  if (version != cg_cardVersion) {
    QString msg = tr("卡格式版本不匹配\n卡版本:%1, 软件版本:%2");

    this->appendMsg(msg);
    QMessageBox::warning(this, tr("提示"),
                         msg.arg(version).arg(cg_cardVersion));
    return;
  }

  ItemPtr ptr;
  item_io::deserializeItemPo(in, ptr);

  ui->letName->setText(ptr->m_name);
  ui->letBatch->setText(ptr->m_batchNumber);
  ui->letCode->setText(ptr->m_code);
  ui->sbxSerial->setValue(ptr->m_serialNumber);
  ui->detExpire->setDate(ptr->m_expiration);
  this->appendMsg(
      QString(tr("读到数据(%1byte)：%2")).arg(buf.size()).arg(ptr->toJson()));
}

void CardPageWgt::onReaderCardSta(HXW523::CardStatus sta) {
  QString text = getStatusMessage(sta);

  if (m_curSta == WriteReady) {
    if (HXW523::ECS_Success == sta) {
      if (m_cardUid != CardReader::instance().cardUid()) {
        m_cardUid = CardReader::instance().cardUid();
        this->appendMsg(QString(tr("卡ID：")) + m_cardUid.toHex());

        m_cardTimer->stop();
        m_dataBuffer.clear();

        ItemPtr ptr = DataSrv::instance().itemPtr();

        QDataStream out(&m_dataBuffer, QIODevice::WriteOnly);
        out.setVersion(QDataStream::Qt_4_0);
        out.setByteOrder(QDataStream::BigEndian);
        out.setFloatingPointPrecision(QDataStream::SinglePrecision);
        out << cg_cardVersion;
        item_io::serializeItemPo(out, ptr);

        LOG_DEBUG << m_dataBuffer.size() << m_dataBuffer.toHex();
        m_dataBuffer = qCompress(m_dataBuffer);

        // 判断卡型号
        // if (CardReader::cardType(m_cardUid) == 0x00) {
        //   // S50
        //   this->appendMsg("S50");
        // } else if (CardReader::cardType(m_cardUid) == 0x01) {
        //   // S70
        //   this->appendMsg("S70");
        // } else {
        //   this->appendMsg("--");
        // }

        this->appendMsg(
            QString(tr("准备写入(%1byte)数据")).arg(m_dataBuffer.size()));

        m_curSta = Write;
        CardReader::instance().writeData(m_dataBuffer);
        CardReader::instance().buzzer(200);
      } else {
        emit readyMessage(tr("卡重复"));
      }
    }
  } else if (m_curSta == Write) {
    m_curSta = WriteReady;
    if (HXW523::ECS_Success == sta) {
      ui->sbxSerial->setValue(ui->sbxSerial->value() + 1);
      ItemPtr ptr = DataSrv::instance().itemPtr();
      ptr->m_serialNumber++;

      this->appendMsg(tr("写卡成功"));
      // emit readyMessage(tr("写卡成功"));
      m_cardTimer->start(1000);
    } else if (HXW523::ECS_NoCard != sta) {
      QMessageBox::warning(this, tr("提示"), text);
    }
  } else if (m_curSta == ReadReady) {
    if (HXW523::ECS_Success == sta) {
      if (m_cardUid != CardReader::instance().cardUid()) {
        m_cardUid = CardReader::instance().cardUid();
        this->appendMsg(QString(tr("卡ID：")) + m_cardUid.toHex());

        m_cardTimer->stop();

        m_curSta = Read;
        CardReader::instance().readData();
        CardReader::instance().buzzer(200);
      } else {
        emit readyMessage(tr("卡重复"));
      }
    }
  } else if (m_curSta == Read) {
    m_curSta = ReadReady;
    if (HXW523::ECS_Success == sta) {
      this->appendMsg(tr("读卡成功"));
      // emit readyMessage(tr("读卡成功"));
      m_cardTimer->start(1000);
    } else if (HXW523::ECS_NoCard != sta) {
      m_cardUid.clear();
      QMessageBox::warning(this, tr("提示"), text);
    }
  }
}

void CardPageWgt::setSerialControlsEnabled(bool enabled) {
  ui->tbtnRefreshPort->setEnabled(enabled);
  ui->cbbPort->setEnabled(enabled);
}

QString CardPageWgt::getStatusMessage(HXW523::CardStatus status) const {
  QString text;
  switch (status) {
    case HXW523::ECS_NoCard:
      text = tr("卡片不存在！");
      break;
    case HXW523::ECS_Success:
      // return;
      break;
    case HXW523::ECS_ParmFail:
      text = tr("命令参数错误！");
      break;
    case HXW523::ECS_ReadFail:
      text = tr("读扇区失败！");
      break;
    case HXW523::ECS_WriteFail:
      text = tr("写扇区失败！");
      break;
    case HXW523::ECS_PassedFail:
      text = tr("验证密码失败，请检查卡大小！");
      break;
    case HXW523::ECS_CardNoRegi:
      text = tr("卡片未注册！");
      break;
    case HXW523::ECS_Reserved0:
      text = tr("钱包初始化地址错误！");
      break;
    case HXW523::ECS_Reserved1:
      text = tr("充值超过上限！");
      break;
    case HXW523::ECS_Reserved2:
      text = tr("卡片余额不足！");
      break;
    case HXW523::ECS_Reserved3:
      text = tr("充值失败！");
      break;
    case HXW523::ECS_Reserved4:
      text = tr("扣费失败！");
      break;
      break;
  }
  return text;
}

void CardPageWgt::serialOpen() {
  auto port = ui->cbbPort->currentText();
  if (CardReader::instance().open(port)) {
    this->setSerialControlsEnabled(false);
    CardReader::instance().buzzer(100, 4);

    this->appendMsg(tr("串口打开成功..."));

    ui->btnReadCard->setEnabled(true);
    ui->btnWriteCard->setEnabled(true);

    this->setSerialControlsEnabled(false);
    ui->btnOpenSerial->setText(tr("关闭"));
  }
}

void CardPageWgt::serialClose() {
  CardReader::instance().close();

  ui->btnReadCard->setEnabled(false);
  ui->btnWriteCard->setEnabled(false);

  this->setSerialControlsEnabled(true);
  ui->btnOpenSerial->setText(tr("打开"));
}

void CardPageWgt::readOpen() {
  m_curSta = ReadReady;
  m_cardTimer->start(1000);
  // CardReader::instance().readUid();

  this->appendMsg(tr("开始连续验卡..."));
  ui->btnReadCard->setText(tr("结束验卡"));
}

void CardPageWgt::readClose() {
  m_cardUid.clear();
  m_cardTimer->stop();
  m_curSta = Idle;
  CardReader::instance().clearUid();

  this->appendMsg(tr("接受连续验卡..."));
  ui->btnReadCard->setText(tr("开始验卡"));
}

void CardPageWgt::writeOpen() {
  m_dataBuffer.clear();

  m_curSta = WriteReady;
  m_cardTimer->start(1000);

  this->appendMsg(tr("开始连续写卡..."));
  ui->btnWriteCard->setText(tr("结束写卡"));
}

void CardPageWgt::writeClose() {
  m_cardUid.clear();
  m_cardTimer->stop();
  m_curSta = Idle;
  CardReader::instance().clearUid();

  this->appendMsg(tr("结束连续写卡..."));
  ui->btnWriteCard->setText(tr("开始写卡"));
}

void CardPageWgt::initDevice(DeviceType dev) {
  ui->cbbDevice->clear();
  if (dev == DeviceType::DT_Fluor) {
    ui->cbbDevice->addItem(tr("荧光项目"), 0);
    ui->cbbDevice->addItem(tr("荧光信息"), 1);
  } else {
    ui->cbbDevice->addItem(tr("荧光信息"), 2);
  }
}

void CardPageWgt::appendMsg(QString msg) {
  ui->textBrowser->append(QString("[%1] %2")
                              .arg(QTime::currentTime().toString("hh:mm:ss"))
                              .arg(msg));
}

void CardPageWgt::on_tbtnRefreshPort_clicked() {
  ui->cbbPort->clear();
  for (auto info : QSerialPortInfo::availablePorts()) {
    ui->cbbPort->addItem(info.portName());
  }
}

void CardPageWgt::on_btnOpenSerial_clicked() {
  if (ui->btnOpenSerial->text() == tr("关闭")) {
    this->serialClose();
  } else {
    this->serialOpen();
  }
}

void CardPageWgt::on_btnWriteCard_clicked() {
  if (ui->btnWriteCard->text() == tr("开始写卡")) {
    this->writeOpen();
    ui->btnReadCard->setEnabled(false);
    ui->btnOpenSerial->setEnabled(false);
  } else {
    this->writeClose();
    ui->btnReadCard->setEnabled(true);
    ui->btnOpenSerial->setEnabled(true);
  }
  CardReader::instance().buzzer(500);
}

void CardPageWgt::on_btnReadCard_clicked() {
  if (ui->btnReadCard->text() == tr("开始验卡")) {
    this->readOpen();
    // ui->btnSave->setEnabled(false);
    ui->btnWriteCard->setEnabled(false);
    ui->btnOpenSerial->setEnabled(false);
  } else {
    this->readClose();
    // ui->btnSave->setEnabled(true);
    ui->btnWriteCard->setEnabled(true);
    ui->btnOpenSerial->setEnabled(true);
  }
  CardReader::instance().buzzer(500);
}

void CardPageWgt::on_btnClear_clicked() { ui->textBrowser->clear(); }

void CardPageWgt::on_btnGenerateQRcode_clicked() {
  ItemPtr ptr = DataSrv::instance().itemPtr();

  std::string stdStrBuf;
  if (ui->cbbDevice->currentData().toInt() == 0) {
    QString strBuf = QString("%1 %2").arg(ptr->m_code).arg(ptr->m_batchNumber);
    stdStrBuf = strBuf.toStdString();
    this->appendMsg(
        QString("生成二维码(%1byte)：%2").arg(stdStrBuf.size()).arg(strBuf));
  } else if (ui->cbbDevice->currentData().toInt() == 1) {
    ItemPtr ptr = DataSrv::instance().itemPtr();

    QDataStream out(&m_dataBuffer, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_4_0);
    out.setByteOrder(QDataStream::BigEndian);
    out.setFloatingPointPrecision(QDataStream::SinglePrecision);
    out << cg_cardVersion;
    item_io::serializeItemPo(out, ptr);

    LOG_DEBUG << m_dataBuffer.size() << m_dataBuffer.toHex();
    m_dataBuffer = qCompress(m_dataBuffer, 9);
    stdStrBuf = m_dataBuffer.toBase64().toStdString();

    this->appendMsg(QString(tr("准备二维码(%1byte)：%2"))
                        .arg(stdStrBuf.size())
                        .arg(QString(m_dataBuffer.toBase64())));
  } else if (ui->cbbDevice->currentData().toInt() == 2) {
    QrModel model;
    QrCtrl::convertItemToQrModel(ptr, model);
    char *buf = serializeQrModel(&model);

    QrModel model2;
    int isOk = deserializeQrModel(buf, &model2);
    if (!isOk) {
      // 二维码生成失败
      return;
    }

    stdStrBuf = buf;

    this->appendMsg(QString("生成二维码(%1byte)：%2")
                        .arg(stdStrBuf.size())
                        .arg(QString::fromStdString(stdStrBuf)));

    if (stdStrBuf.size() >= 1023) {
      QMessageBox::warning(this, tr("警告"), tr("数据太大无法生成二维码！"));
    }
  } else
    return;

  // QString text =
  //     "Y8pQ4wXm1zRt6nH0jKvB2gCd5uFsL9oNh3qJeV7aPkT1rUyW6xMzOi4bSfG2lDc8vEnA5yQ9"
  //     "pWh0tX7kRu3mJ6zV2oNb4qFgY1sP9dC8eL0hUwK3jTi7xZ2aRnM5oQ9vG4pSyD6uL1tX8cJ3"
  //     "fZ7wK2hN9qO0eM4rVi5yB6jW3nT8kX1zP9dC7uF0gH4aQ6mL2oV5pS8yN9bR7tU3xJ0iK4vE"
  //     "6cM1qO8dP9zF7hG2wY5nL3jR0aT8oK6uB9xV7pS4mQ2iN1fZ0yC5dW8rE6tX3kJ7vP9oG4lH"
  //     "2aY1nM0qU5sC8zB7xR6wV3tJ9dN4oL2mF0gP5hS8yQ7iK3nT1uZ9cX6aR4vE2oM0dG7jP9yN"
  //     "5tW8lB6qU3kH1sF0xV7rC9zO8aT5nM2oJ6yK3pL0uD7wX9vS4cZ1rQ8hN5jG2tF0mU6oV3dB"
  //     "9aP4sY7kE1xL8zJ5nC2qR0gT9oH7uK3mN6vX4pW8yD5jS1fB0cL7zQ9aV6tR2kU8nE3wO5oM"
  //     "1xP4hG7yC9dJ2qN6lF0rT8vW3sK1aX9oL4mB7pZ5uC2jQ0dN8yV6hR3kT7fG1oM9nW4xJ2sL"
  //     "5aC0vU8yQ6pR7bN3kF1dX9mH4wT5oP2uV0jZ8rS6cN9yK3nM5lO7aB1xG4tW2qF0hJ8vU6pR"
  //     "9mN5oC7sL2dX0jK8wY4aP9nV5tR3kO6uF1hM7cG0yJ8vQ9zX4bT2rL5oN7aK1mS3dP6uH8wV"
  //     "0jC9qF5nX4oT2kR7vU1yM3lN8hS0dW9pJ5aO4uG2cK7xV6rT8yQ1mN9oL3hF5jP7wS2kX0dU"
  //     "8aM6nR4vO9tB5yC1qG7pJ3lN6oV2uT8mH9dR0xK4sF5aW7zN3yO6vP1jL9cQ8tX2rM0nU5kH"
  //     "7pJ4oG6wT2aF9lS1dN7vR8uC3yM0mQ5kX4hO2nV7tJ9aL1sW8rP0dF5oK6yC3nN4qM8vU2xJ"
  //     "7pH9tB5aR1oL6kG4uW0jV8yS3nQ9dX7cM2pT5hK1aN4vR8oU6lF0wP7jY2sL9xQ3mN5tB8oV"
  //     "1dH7uG4kR0aP6nX9cS2jM5yW8rT1oL7v";
  // stdStrBuf = text.toStdString();

  LOG_INFO << "generate qr code" << stdStrBuf.size();
  std::string filePath = "out.png";
  std::string errStr;
  if (QrCodeSrv::writeQrCode(stdStrBuf, filePath, errStr)) {
    // if (QrCodeSrv::writeQrCode(compData.toStdString(), filePath, errStr)) {
    // QMessageBox::warning(this, tr("警告"), QString::fromStdString(errStr));
    QMessageBox::warning(this, tr("警告"), tr("无法生成带中文的二维码！"));
    return;
  }

  m_qrCode = QPixmap(QString::fromStdString(filePath));
  // m_qrCode.save("a.png");
  ui->lblCode->setPixmap(m_qrCode.scaled(300, 300));
}

void CardPageWgt::on_btnSaveQRcode_clicked() {
  auto fileName = QFileDialog::getSaveFileName(this, tr(""), tr(""), "*.png");
  // auto qrCode = ui->lblCode->pixmap(Qt::ReturnByValue);
  m_qrCode.save(fileName);
}
