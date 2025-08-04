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
#include "Middle/Control/MainCtrl.h"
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
  ui->lblVersion->setText(QString("版本: %1").arg(cg_cardVersion));

  this->initCardReader();
}

CardPageWgt::~CardPageWgt() { delete ui; }

void CardPageWgt::onEnter(EPageModel) {
  on_tbtnRefreshPort_clicked();

  ItemPtr ptr = DataSrv::instance().itemPtr();
  ui->letName->setText(ptr->m_name);
  ui->letBatch->setText(ptr->m_batchNumber);
  ui->letCode->setText(ptr->m_code);
  ui->sbxSerial->setValue(ptr->m_serialNumber);
  ui->detExpire->setDate(ptr->m_expiration);
}

bool CardPageWgt::onLeave(EPageModel next) {
  Q_UNUSED(next)
  // TODO:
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

    emit readyMessage(tr("串口已经断开"));
  });
  connect(&CardReader::instance(), &CardReader::readCardId, this,
          [=](QByteArray readCardId) {
            LOG_DEBUG << m_cardTimer->isActive();
            // if (readCardId != m_cardUid) {
            // m_cardTimer->stop();
            // }
          });
  connect(&CardReader::instance(), &CardReader::errorStatus, this,
          [=](CardReader::ErrorSta sta) {
            if (sta == CardReader::ES_CheckErr) {
              QString text = tr("卡无效！请更换卡片后重试...");
              ui->textBrowser->append(text);
              QMessageBox::warning(this, tr("提示"), text);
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
    QMessageBox::warning(this, tr("提示"),
                         QString(tr("卡格式版本不匹配\n卡版本:%1, 软件版本:%2"))
                             .arg(version)
                             .arg(cg_cardVersion));
    return;
  }

  ItemPtr ptr;
  // in >> ptr;
  deserializeItemPo(in, ptr);

  ui->letName->setText(ptr->m_name);
  ui->letBatch->setText(ptr->m_batchNumber);
  ui->letCode->setText(ptr->m_code);
  ui->sbxSerial->setValue(ptr->m_serialNumber);
  ui->detExpire->setDate(ptr->m_expiration);
  ui->textBrowser->append(ptr->toJson());
}

void CardPageWgt::onReaderCardSta(HXW523::CardStatus sta) {
  QString text = getStatusMessage(sta);

  if (m_curSta == WriteReady) {
    if (HXW523::ECS_Success == sta) {
      if (m_cardUid != CardReader::instance().cardUid()) {
        m_cardUid = CardReader::instance().cardUid();
        m_cardTimer->stop();

        m_dataBuffer.clear();
        ItemPtr ptr = DataSrv::instance().itemPtr();
        QDataStream out(&m_dataBuffer, QIODevice::WriteOnly);
        out.setVersion(QDataStream::Qt_4_0);
        out.setByteOrder(QDataStream::BigEndian);
        out.setFloatingPointPrecision(QDataStream::SinglePrecision);
        // out << cg_cardVersion << ptr;
        out << cg_cardVersion;
        serializeItemPo(out, ptr);

        LOG_DEBUG << m_dataBuffer.size() << m_dataBuffer.toHex();
        m_dataBuffer = qCompress(m_dataBuffer);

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
      // ptr->m_serialNumber++;
      emit readyMessage(tr("写卡成功"));
      // TODO:
      // m_cardTimer->start(1000);
    } else if (HXW523::ECS_NoCard != sta) {
      QMessageBox::warning(this, tr("提示"), text);
    }
  } else if (m_curSta == ReadReady) {
    if (HXW523::ECS_Success == sta) {
      if (m_cardUid != CardReader::instance().cardUid()) {
        m_cardUid = CardReader::instance().cardUid();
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
      emit readyMessage(tr("读卡成功"));
      // m_cardTimer->start(1000);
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
      text = tr("卡片不存在");
      break;
    case HXW523::ECS_Success:
      // return;
      break;
    case HXW523::ECS_ParmFail:
      text = tr("命令参数错误");
      break;
    case HXW523::ECS_ReadFail:
      text = tr("读扇区失败");
      break;
    case HXW523::ECS_WriteFail:
      text = tr("写扇区失败");
      break;
    case HXW523::ECS_PassedFail:
      text = tr("验证密码失败");
      break;
    case HXW523::ECS_CardNoRegi:
      text = tr("卡片未注册");
      break;
    case HXW523::ECS_Reserved0:
      text = tr("钱包初始化地址错误");
      break;
    case HXW523::ECS_Reserved1:
      text = tr("充值超过上限");
      break;
    case HXW523::ECS_Reserved2:
      text = tr("卡片余额不足");
      break;
    case HXW523::ECS_Reserved3:
      text = tr("充值失败");
      break;
    case HXW523::ECS_Reserved4:
      text = tr("扣费失败");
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
    emit readyMessage(tr("串口打开成功"));
  }

  ui->btnReadCard->setEnabled(true);
  ui->btnWriteCard->setEnabled(true);

  this->setSerialControlsEnabled(false);
  ui->btnOpenSerial->setText(tr("关闭"));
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

  ui->btnReadCard->setText(tr("结束验卡"));
}

void CardPageWgt::readClose() {
  m_cardUid.clear();
  m_cardTimer->stop();
  m_curSta = Idle;
  CardReader::instance().clearUid();

  ui->btnReadCard->setText(tr("开始验卡"));
}

void CardPageWgt::writeOpen() {
  m_dataBuffer.clear();

  m_curSta = WriteReady;
  m_cardTimer->start(1000);

  ui->btnWriteCard->setText(tr("结束写卡"));
}

void CardPageWgt::writeClose() {
  m_cardUid.clear();
  m_cardTimer->stop();
  m_curSta = Idle;
  CardReader::instance().clearUid();

  ui->btnWriteCard->setText(tr("开始写卡"));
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
  } else {
    this->writeClose();
    ui->btnReadCard->setEnabled(true);
  }
  CardReader::instance().buzzer(500);
}

void CardPageWgt::on_btnReadCard_clicked() {
  if (ui->btnReadCard->text() == tr("开始验卡")) {
    this->readOpen();
    // ui->btnSave->setEnabled(false);
    ui->btnWriteCard->setEnabled(false);
  } else {
    this->readClose();
    // ui->btnSave->setEnabled(true);
    ui->btnWriteCard->setEnabled(true);
  }
  CardReader::instance().buzzer(500);
}

void CardPageWgt::on_btnClear_clicked() { ui->textBrowser->clear(); }

void CardPageWgt::on_btnGenerateQRcode_clicked() {
  ItemPtr ptr = DataSrv::instance().itemPtr();

  std::string stdStrBuf;
  if (ui->cbbDevice->currentIndex() == 0) {
    QString strBuf = QString("%1,%2").arg(ptr->m_code).arg(ptr->m_batchNumber);
    ui->textBrowser->append(strBuf);
    stdStrBuf = strBuf.toStdString();
  } else {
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

    ui->textBrowser->append(QByteArray::fromStdString(stdStrBuf));

    if (stdStrBuf.size() >= 1023) {
      QMessageBox::warning(this, tr("警告"), tr("数据太大无法生成二维码！"));
    }
  }

  LOG_INFO << "generate qr code" << stdStrBuf.size();
  std::string filePath = "out.png";
  std::string errStr;
  if (QrCodeSrv::writeQrCode(stdStrBuf, filePath, errStr)) {
    // if (QrCodeSrv::writeQrCode(compData.toStdString(), filePath, errStr)) {
    QMessageBox::warning(this, tr("警告"), QString::fromStdString(errStr));
    return;
  }

  m_qrCode = QPixmap(QString::fromStdString(filePath));
  ui->lblCode->setPixmap(m_qrCode.scaled(300, 300));
}

void CardPageWgt::on_btnSaveQRcode_clicked() {
  auto fileName = QFileDialog::getSaveFileName(this, tr(""), tr(""), "*.png");
  auto qrCode = ui->lblCode->pixmap(Qt::ReturnByValue);
  qrCode.save(fileName);
}
