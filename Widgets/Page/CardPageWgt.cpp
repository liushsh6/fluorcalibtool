#include "CardPageWgt.h"

#include <QBuffer>
#include <QFileDialog>
#include <QMessageBox>
#include <QSerialPortInfo>
#include <cstring>

#include "Database/Po/ItemPo.h"
#include "Database/Po/PeakValuePo.h"
#include "Database/Po/RangePo.h"
#include "Database/QrPo/QrCtrl.h"
#include "Database/jzg/JzgCtrl.h"
#include "Middle/Control/MainCtrl.h"
#include "Middle/Service/DataSrv.h"
#include "QrCode/QrCodeItem.h"
#include "QrCode/QrCodeSrv.h"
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
    if (ui->btnOpenSerial->text() == tr("关闭")) this->serialClose();
    if (ui->btnWriteCard->text() == tr("结束写卡")) this->writeClose();
    if (ui->btnReadCard->text() == tr("结束验卡")) this->readClose();
    MainCtrl::instance().mainWin()->bar()->showMessage(tr("串口已经断开"),
                                                       10000);
  });
  connect(&CardReader::instance(), &CardReader::readCardId, this,
          [=](QByteArray readCardId) {
            if (readCardId != m_cardUid) {
              m_cardTimer->stop();
            }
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

CardPageWgt::~CardPageWgt() { delete ui; }

void CardPageWgt::showEvent(QShowEvent *e) {
  DataSrv::instance().initItemData();

  on_tbtnRefreshPort_clicked();

  m_curIgPtr = DataSrv::instance().itemGroup();
  ui->sbxWriterNum->setValue(m_curIgPtr->m_serialNumber);

  // on_btnGenerateQRcode_clicked();

  m_dataBuffer.clear();
  auto jzgModel = JzgCtrl::fromItemGroupPtr(m_curIgPtr);
  QDataStream out(&m_dataBuffer, QIODevice::WriteOnly);
  out.setVersion(QDataStream::Qt_4_8);
  out << jzgModel;
  LOG_DEBUG << m_dataBuffer.toHex();

  QWidget::showEvent(e);
}

void CardPageWgt::hideEvent(QHideEvent *e) {
  DataSrv::instance().setItemGroup(m_curIgPtr);

  QWidget::hideEvent(e);
}

void CardPageWgt::testCard() { CardReader::instance().readUid(); }

void CardPageWgt::readData(QByteArray buf) {
  LOG_DEBUG << buf.size() << buf.toHex();

  // QString logBuf;
  // for (int i = 0; i < buf.size(); i += 16) {
  //   logBuf += buf.mid(i, 16).toHex() + "\n";
  // }
  buf.remove(0, 3);

  QBuffer buffer1(&buf);
  buffer1.open(QIODevice::ReadOnly);
  QDataStream out(&buffer1);
  out.setVersion(QDataStream::Qt_4_8);

  quint8 checkSum;
  JzgCardData jzgDat;
  out >> jzgDat;

  ui->textBrowser->append(QString(R"(
%1 read =========================================
%2========================================= read %1
)")
                              .arg(QTime::currentTime().toString())
                              .arg(jzgDat.toJson()));

  m_curIgPtr = JzgCtrl::fromJzgCardData(jzgDat);
  ui->sbxVerifyNum->setValue(m_curIgPtr->m_serialNumber);

  auto mainWgt = MainCtrl::instance().mainWin();
  mainWgt->setSideBarText(MainWindow::SB_Card, tr(" 制卡*"));

  ui->btnSave->setEnabled(true);
}

void CardPageWgt::onReaderCardSta(HXW523::CardStatus sta) {
  QString text = getStatusMessage(sta);

  if (m_curSta == WriteReady) {
    if (HXW523::ECS_Success == sta) {
      // LOG_DEBUG << "WHY" << m_cardUid << CardReader::instance().cardUid();
      if (m_cardUid != CardReader::instance().cardUid()) {
        m_cardUid = CardReader::instance().cardUid();

        m_dataBuffer.clear();
        auto jzgModel = JzgCtrl::fromItemGroupPtr(m_curIgPtr);
        QDataStream out(&m_dataBuffer, QIODevice::WriteOnly);
        out.setVersion(QDataStream::Qt_4_8);
        out << jzgModel;

        m_curSta = Write;
        CardReader::instance().writeData(m_dataBuffer);
        CardReader::instance().buzzer(200);
      } else {
        showStatusMessage(tr("卡重复"));
      }
    }
  } else if (m_curSta == Write) {
    m_curSta = WriteReady;
    if (HXW523::ECS_Success == sta) {
      ui->sbxWriterNum->setValue(ui->sbxWriterNum->value() + 1);
      m_curIgPtr->m_serialNumber++;
      showStatusMessage(tr("写卡成功"));
      m_cardTimer->start(1000);
    } else if (HXW523::ECS_NoCard != sta) {
      QMessageBox::warning(this, tr("提示"), text);
    }
  } else if (m_curSta == ReadReady) {
    if (HXW523::ECS_Success == sta) {
      if (m_cardUid != CardReader::instance().cardUid()) {
        m_cardUid = CardReader::instance().cardUid();

        m_curSta = Read;
        CardReader::instance().readData();
        CardReader::instance().buzzer(200);
      } else {
        showStatusMessage(tr("卡重复"));
      }
    }
  } else if (m_curSta == Read) {
    m_curSta = ReadReady;
    if (HXW523::ECS_Success == sta) {
      // ui->sbxVerifyNum->setValue(ui->sbxVerifyNum->value() + 1);
      showStatusMessage(tr("读卡成功"));
      m_cardTimer->start(1000);
    } else if (HXW523::ECS_NoCard != sta) {
      m_cardUid.clear();
      QMessageBox::warning(this, tr("提示"), text);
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
    ui->btnSave->setEnabled(false);
    ui->btnWriteCard->setEnabled(false);
  } else {
    this->readClose();
    ui->btnSave->setEnabled(true);
    ui->btnWriteCard->setEnabled(true);
  }
  CardReader::instance().buzzer(500);
}

void CardPageWgt::setSerialControlsEnabled(bool enabled) {
  ui->tbtnRefreshPort->setEnabled(enabled);
  ui->cbbPort->setEnabled(enabled);
  // ui->btnOpenSerial->setEnabled(enabled);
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
    showStatusMessage(tr("串口打开成功"));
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

void CardPageWgt::showStatusMessage(const QString &message) {
  MainCtrl::instance().mainWin()->bar()->showMessage(message, 10000);
}

void CardPageWgt::on_btnGenerateQRcode_clicked() {
  auto igPtr = DataSrv::instance().itemGroup();

  QrModel model;
  QrCtrl::convertItemGroupToQrModel(igPtr, model);

  char *buf = serializeQrModel(&model);

  QrModel model2;
  int isOk = deserializeQrModel(buf, &model2);

  std::string stdStrBuf = buf;

  ui->textBrowser->append(QByteArray::fromStdString(stdStrBuf));

  if (stdStrBuf.size() >= 1023) {
    QMessageBox::warning(this, tr("警告"), tr("数据太大无法生成二维码！"));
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

#if 0
  QString content;
  QStringList contentList;

  auto igPtr = DataSrv::instance().itemGroup();
  contentList << igPtr->m_batchNumber << QString::number(igPtr->m_serialNumber)
              << igPtr->m_expiration.toString("yyMMdd") << igPtr->m_code
              << igPtr->m_name << QString::number(igPtr->m_isRemoveBase)
              << QString::number(igPtr->m_incubationTime)
              << QString::number(igPtr->m_peakAlgor)
              << QString::number(igPtr->m_isToTop)
              << QString::number(igPtr->m_topThreshold)
              << QString::number(igPtr->m_topPeakType)
              << QString::number(igPtr->m_isToBottom)
              << QString::number(igPtr->m_bottomThreshold)
              << QString::number(igPtr->m_collectingPoints)
              << QString::number((int)igPtr->m_calibMethon);

  for (auto peak : igPtr->m_peakValuePtrVect) {
    QStringList peakList;
    peakList << QString::number(peak->m_peakType)
             << QString::number(peak->m_startPos)
             << QString::number(peak->m_endPos)
             << QString::number(peak->m_number)
             << QString::number(peak->m_defauPos)
             << QString::number(peak->m_isDelete);
    contentList << peakList;
  }

  for (auto item : igPtr->m_itemPtrVect) {
    auto paramsVect = CalibrateParam::cvtBytes2Param(item->m_calParam);
    QStringList paramList;
    for (auto value : paramsVect) {
      paramList << QString::number(value);
    }

    QStringList rangeList;
    for (auto range : item->m_rangePtrVect) {
      QStringList rangeItemList;
      rangeItemList << QString::number(range->m_minValue)
                    << QString::number(range->m_maxValue) << range->m_label
                    << QString::number(range->m_isDelete);

      rangeList << rangeItemList.join(";");
    }

    QStringList itemList;
    itemList << QString::number(item->m_itemType) << item->m_name
             << item->m_unit << QString::number(item->m_decimal)
             << QString::number(item->m_calcType)
             << QString::number(item->m_lineMin)
             << QString::number(item->m_lineMax) << rangeList.join(",")
             << paramList.join(",") << QString::number(item->m_isDelete);
    contentList << itemList;
  }

  content = contentList.join("|");

  LOG_INFO << "generate qr code" << content.size();
  std::string filePath = "out.png";
  std::string errStr;
  if (QrCodeSrv::writeQrCode(content.toStdString(), filePath, errStr)) {
    // if (QrCodeSrv::writeQrCode(compData.toStdString(), filePath, errStr)) {
    QMessageBox::warning(this, tr(""), QString::fromStdString(errStr));
    return;
  }

  m_qrCode = QPixmap(QString::fromStdString(filePath));
  ui->lblCode->setPixmap(m_qrCode.scaled(300, 300));
#endif
}

void CardPageWgt::on_btnSaveQRcode_clicked() {
  auto fileName = QFileDialog::getSaveFileName(this, tr(""), tr(""), "*.png");
  m_qrCode.save(fileName);
}

void CardPageWgt::on_btnBrowserClear_clicked() { ui->textBrowser->clear(); }

void CardPageWgt::on_btnSave_clicked() {
  if (m_curIgPtr == DataSrv::instance().itemGroup()) {
    return;
  }

  // if (!DataSrv::instance().isSave()) {
  //   QMessageBox::warning(this, tr("提示"), tr("你刚编辑的内容还未保存"));
  //   return;
  // }

  DataSrv::instance().model()->pushBack(m_curIgPtr);
  DataSrv::instance().setSelectRow(0);

  auto mainWgt = MainCtrl::instance().mainWin();
  mainWgt->setSideBarText(MainWindow::SB_Card, tr("制卡"));
}

void CardPageWgt::on_btnReagentQRcode_clicked() {
  auto igPtr = DataSrv::instance().itemGroup();
  QString stdStrBuf =
      QString("%1 %2").arg(igPtr->m_code).arg(igPtr->m_batchNumber);

  ui->textBrowser->append(stdStrBuf);

  LOG_INFO << "generate qr code" << stdStrBuf.size();
  std::string filePath = "out2.png";
  std::string errStr;
  if (QrCodeSrv::writeQrCode(stdStrBuf.toStdString(), filePath, errStr)) {
    // if (QrCodeSrv::writeQrCode(compData.toStdString(), filePath, errStr)) {
    QMessageBox::warning(this, tr("警告"), QString::fromStdString(errStr));
    return;
  }

  m_qrCode = QPixmap(QString::fromStdString(filePath));
  ui->lblCode->setPixmap(m_qrCode.scaled(300, 300));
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

  ui->btnReadCard->setText(tr("开始验卡"));
}

void CardPageWgt::writeOpen() {
  m_dataBuffer.clear();

  m_curSta = WriteReady;
  // CardReader::instance().readUid();
  m_cardTimer->start(1000);
  // CardReader::instance().writeData(m_dataBuffer);

  ui->btnWriteCard->setText(tr("结束写卡"));
}

void CardPageWgt::writeClose() {
  m_cardUid.clear();
  m_cardTimer->stop();
  m_curSta = Idle;

  ui->btnWriteCard->setText(tr("开始写卡"));
}
