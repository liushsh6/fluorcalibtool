#include "CardPageWgt.h"

#include <QBuffer>
#include <QMessageBox>
#include <QSerialPortInfo>

#include "Middle/Control/MainCtrl.h"
#include "Middle/Service/ReaCardSrv.h"
#include "ui_CardPageWgt.h"

CardPageWgt::CardPageWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::CardPageWgt) {
  ui->setupUi(this);

  m_cardTimer = new QTimer(this);
  connect(m_cardTimer, &QTimer::timeout, this, &CardPageWgt::testCard);

  connect(&CardReader::instance(), &CardReader::cardStatus, this,
          &CardPageWgt::onReaderCardSta);
  connect(&CardReader::instance(), &CardReader::readReady, this,
          &CardPageWgt::readData);
  connect(&CardReader::instance(), &CardReader::closing, this, [=]() {
    on_tbtnRefreshPort_clicked();
    ui->tbtnRefreshPort->setEnabled(true);
    ui->cbbPort->setEnabled(true);
    ui->btnOpenSerial->setEnabled(true);
    MainCtrl::instance().mainWin()->bar()->showMessage(
        QString::fromLocal8Bit("串口已经断开"), 10000);
  });

  ui->lblCode->setPixmap(QPixmap(":/Res/csszxsw.png").scaled(300, 300));
}

CardPageWgt::~CardPageWgt() { delete ui; }

void CardPageWgt::showEvent(QShowEvent *e) {
  ReaCardSrv::instance().initItemData();

  on_tbtnRefreshPort_clicked();

  QWidget::showEvent(e);
}

void CardPageWgt::testCard() { CardReader::instance().readUid(); }

void CardPageWgt::readData(QByteArray buf) {
  // LOG_INFO << buf.size() << buf.toHex();

  QByteArray byteArr = qUncompress(buf);

  QBuffer buffer1(&byteArr);
  buffer1.open(QIODevice::ReadOnly);
  QDataStream out(&buffer1);
  out.setVersion(QDataStream::Qt_4_6);

  ItemGroupPtr ptr(new ItemGroupPo);
  out >> *ptr;

  ui->textBrowser->append(QString("name:%1, batchNumber:%2, serialNumber:%3")
                              .arg(ptr->m_name)
                              .arg(ptr->m_batchNumber)
                              .arg(ptr->m_serialNumber));
}

void CardPageWgt::onReaderCardSta(HXW523::CardStatus sta) {
  QString text;
  switch (sta) {
    case HXW523::ECS_NoCard:
      text = QString::fromLocal8Bit("卡片不存在");
      break;
    case HXW523::ECS_Success:
      // return;
      break;
    case HXW523::ECS_ParmFail:
      text = QString::fromLocal8Bit("命令参数错误");
      break;
    case HXW523::ECS_ReadFail:
      text = QString::fromLocal8Bit("读扇区失败");
      break;
    case HXW523::ECS_WriteFail:
      text = QString::fromLocal8Bit("写扇区失败");
      break;
    case HXW523::ECS_PassedFail:
      text = QString::fromLocal8Bit("验证密码失败");
      break;
    case HXW523::ECS_CardNoRegi:
      text = QString::fromLocal8Bit("卡片未注册");
      break;
    case HXW523::ECS_Reserved0:
      text = QString::fromLocal8Bit("钱包初始化地址错误");
      break;
    case HXW523::ECS_Reserved1:
      text = QString::fromLocal8Bit("充值超过上限");
      break;
    case HXW523::ECS_Reserved2:
      text = QString::fromLocal8Bit("卡片余额不足");
      break;
    case HXW523::ECS_Reserved3:
      text = QString::fromLocal8Bit("充值失败");
      break;
    case HXW523::ECS_Reserved4:
      text = QString::fromLocal8Bit("扣费失败");
      break;
      break;
  }

  // LOG_INFO << m_curSta << sta;

  //[1]
  if (m_curSta == WriteReady) {
    if (HXW523::ECS_Success == sta) {
      if (m_cardUid != CardReader::instance().cardUid()) {
        m_cardUid = CardReader::instance().cardUid();

        m_curSta = Write;
        CardReader::instance().writeData(m_dataBuffer);
        CardReader::instance().buzzer(200);
      } else {
        MainCtrl::instance().mainWin()->bar()->showMessage(
            QString::fromLocal8Bit("卡重复"), 10000);
      }

    } else {
      // MainCtrl::instance().mainWin()->bar()->showMessage(text, 10000);
    }
  } else if (m_curSta == Write) {
    m_curSta = WriteReady;
    if (HXW523::ECS_Success == sta) {
      MainCtrl::instance().mainWin()->bar()->showMessage(
          QString::fromLocal8Bit("写卡成功"), 10000);
    } else {
      QMessageBox::warning(this, QString::fromLocal8Bit("提示"), text);
    }
  } else if (m_curSta == ReadReady) {
    if (HXW523::ECS_Success == sta) {
      if (m_cardUid != CardReader::instance().cardUid()) {
        m_cardUid = CardReader::instance().cardUid();

        m_curSta = Read;
        CardReader::instance().readData();
        CardReader::instance().buzzer(200);
      } else {
        MainCtrl::instance().mainWin()->bar()->showMessage(
            QString::fromLocal8Bit("卡重复"), 10000);
      }

    } else {
      // MainCtrl::instance().mainWin()->bar()->showMessage(text, 10000);
    }
  } else if (m_curSta == Read) {
    m_curSta = ReadReady;
    if (HXW523::ECS_Success == sta) {
      MainCtrl::instance().mainWin()->bar()->showMessage(
          QString::fromLocal8Bit("读卡成功"), 10000);
    } else {
      QMessageBox::warning(this, QString::fromLocal8Bit("提示"), text);
    }
  }
}

void CardPageWgt::on_tbtnRefreshPort_clicked() {
  ui->cbbPort->clear();

  for (auto info : QSerialPortInfo::availablePorts()) {
    ui->cbbPort->addItem(info.portName());
  }
}

void CardPageWgt::on_btnOpenSerial_clicked() {
  auto port = ui->cbbPort->currentText();
  if (CardReader::instance().open(port)) {
    ui->tbtnRefreshPort->setEnabled(false);
    ui->cbbPort->setEnabled(false);
    ui->btnOpenSerial->setEnabled(false);

    CardReader::instance().buzzer(100, 4);

    MainCtrl::instance().mainWin()->bar()->showMessage(
        QString::fromLocal8Bit("串口打开成功"), 10000);
  }
}

void CardPageWgt::on_btnWriteCard_clicked() {
  if (ui->btnWriteCard->text() == QString::fromLocal8Bit("开始写卡")) {
    auto igPtr = ReaCardSrv::instance().itemGroup();

    QMap<ItemPo::ItemType, CalibDataPtrVect> calibDataTemp;
    for (auto itemPtr : igPtr->m_itemPtrVect) {
      calibDataTemp[itemPtr->m_itemType] = itemPtr->m_calibDataPtrVect;
      itemPtr->m_calibDataPtrVect.clear();
    }

    QByteArray byteArr;
    QBuffer buffer1(&byteArr);
    buffer1.open(QIODevice::WriteOnly);
    QDataStream in(&buffer1);
    in.setVersion(QDataStream::Qt_4_6);
    in << *igPtr;
    buffer1.close();

    for (auto itemPtr : igPtr->m_itemPtrVect) {
      if (calibDataTemp.contains(itemPtr->m_itemType)) {
        itemPtr->m_calibDataPtrVect = calibDataTemp[itemPtr->m_itemType];
      }
    }

    m_dataBuffer = qCompress(byteArr, 9);

    m_curSta = WriteReady;
    m_cardTimer->start(1000);

    ui->btnReadCard->setEnabled(false);
    ui->btnWriteCard->setText(QString::fromLocal8Bit("结束写卡"));
  } else {
    m_cardUid.clear();
    m_cardTimer->stop();
    m_curSta = Idle;

    ui->btnReadCard->setEnabled(true);
    ui->btnWriteCard->setText(QString::fromLocal8Bit("开始写卡"));
  }
  CardReader::instance().buzzer(500);
}

void CardPageWgt::on_btnReadCard_clicked() {
  if (ui->btnReadCard->text() == QString::fromLocal8Bit("开始验卡")) {
    m_curSta = ReadReady;
    m_cardTimer->start(1000);

    ui->btnWriteCard->setEnabled(false);
    ui->btnReadCard->setText(QString::fromLocal8Bit("结束验卡"));
  } else {
    m_cardUid.clear();
    m_cardTimer->stop();
    m_curSta = Idle;

    ui->btnWriteCard->setEnabled(true);
    ui->btnReadCard->setText(QString::fromLocal8Bit("开始验卡"));
  }

  CardReader::instance().buzzer(500);
}
