#include "CardPageWgt.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QImage>
#include <QMessageBox>
#include <QPalette>
#include <QSaveFile>
#include <QSerialPortInfo>
#include <QVector>
#include <cstdint>
#include <cstring>
#include <exception>
#include <string>

#include "database/codec/ItemPackageCodec.h"
#include "database/show/ItemInfoHtmlRenderer.h"
#include "database/store/ItemRepository.h"
#include "middle/service/ItemEditSession.h"
#include "qrcode/QrCodeSrv.h"
#include "ui_CardPageWgt.h"

namespace {

const QString kReagentFileName = QStringLiteral("FluorReagent");

ItemInfoHtmlRenderer::HtmlOptions htmlOptionsForTheme(ThemeMode theme) {
  ItemInfoHtmlRenderer::HtmlOptions opt;
  if (theme == ThemeMode::VsDark) {
    opt.sectionBg = QStringLiteral("#2d2d30");
    opt.sectionTextColor = QStringLiteral("#d4d4d4");
    opt.bodyBg = QStringLiteral("#1e1e1e");
    opt.bodyTextColor = QStringLiteral("#d4d4d4");
    opt.tableBorderColor = QStringLiteral("#3f3f46");
    opt.linkColor = QStringLiteral("#3daee9");
  } else {
    opt.sectionBg = QStringLiteral("#eef3ff");
    opt.sectionTextColor = QStringLiteral("#1e1e1e");
    opt.bodyBg = QStringLiteral("#ffffff");
    opt.bodyTextColor = QStringLiteral("#1e1e1e");
    opt.tableBorderColor = QStringLiteral("#d0d0d0");
    opt.linkColor = QStringLiteral("#2677c0");
  }
  return opt;
}

} // namespace

CardPageWgt::CardPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::CardPageWgt) {
  ui->setupUi(this);
  ui->groupBoxCard->setTitle(QString("%1").arg(ui->groupBoxCard->title()));
  ui->groupBoxCode->setTitle(QString("%1").arg(ui->groupBoxCode->title()));

  this->initCardReader();
}

CardPageWgt::~CardPageWgt() { delete ui; }

void CardPageWgt::applyTheme(ThemeMode theme) {
  IPageWidget::applyTheme(theme);
  m_themeMode = theme;
  applyPreviewPalette();
  updateQrDisplay();
  refreshPreviewHtml();
}

void CardPageWgt::setQrCodePixmap(const QPixmap &pixmap) {
  m_qrCode = pixmap;
  updateQrDisplay();
}

void CardPageWgt::updateQrDisplay() {
  if (!ui)
    return;
  if (m_qrCode.isNull()) {
    ui->lblCode->clear();
    return;
  }

  ui->lblCode->setPixmap(
      m_qrCode.scaled(300, 300, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void CardPageWgt::applyPreviewPalette() {
  if (!ui || !ui->textBrowser_2)
    return;

  QPalette pal = ui->textBrowser_2->palette();
  if (m_themeMode == ThemeMode::VsDark) {
    pal.setColor(QPalette::Base, QColor("#1e1e1e"));
    pal.setColor(QPalette::Text, QColor("#d4d4d4"));
    pal.setColor(QPalette::Link, QColor("#3daee9"));
    pal.setColor(QPalette::Highlight, QColor("#007acc"));
    pal.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    ui->textBrowser_2->setStyleSheet(
        "QTextBrowser { background-color: #1e1e1e; color: #d4d4d4; "
        "border: 1px solid #3f3f46; }");
  } else {
    pal.setColor(QPalette::Base, QColor("#ffffff"));
    pal.setColor(QPalette::Text, QColor("#1e1e1e"));
    pal.setColor(QPalette::Link, QColor("#2677c0"));
    pal.setColor(QPalette::Highlight, QColor("#3399ff"));
    pal.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    ui->textBrowser_2->setStyleSheet(
        "QTextBrowser { background-color: #ffffff; color: #1e1e1e; "
        "border: 1px solid #d0d0d0; }");
  }
  ui->textBrowser_2->setPalette(pal);
  ui->textBrowser_2->viewport()->setPalette(pal);
}

void CardPageWgt::refreshPreviewHtml() {
  if (!ui || !ui->textBrowser_2)
    return;

  ui->textBrowser_2->setOpenExternalLinks(true);

  const auto options = htmlOptionsForTheme(m_themeMode);
  switch (m_previewSource) {
  case PreviewSource::CurrentItem: {
    if (ItemEditSession::instance().hasItem())
      ui->textBrowser_2->setHtml(ItemInfoHtmlRenderer::buildHtml(
          ItemEditSession::instance().current(), options));
    else
      ui->textBrowser_2->clear();
    break;
  }
  case PreviewSource::LastRead:
    if (m_imported.has_value()) {
      ui->textBrowser_2->setHtml(
          ItemInfoHtmlRenderer::buildHtml(*m_imported, options));
    } else {
      ui->textBrowser_2->clear();
    }
    break;
  case PreviewSource::None:
  default:
    ui->textBrowser_2->clear();
    break;
  }

  applyPreviewPalette();
}

void CardPageWgt::applyLoadedItem(ItemPo item) {
  ui->letName->setText(item.name);
  ui->letBatch->setText(item.batchNumber);
  ui->letCode->setText(item.code);
  ui->sbxSerial->setValue(int(item.serialNumber));
  ui->detExpire->setDate(item.expiration);
  m_imported = std::move(item);
  m_previewSource = PreviewSource::LastRead;
  refreshPreviewHtml();
  ui->btnReview_2->setEnabled(true);
  ui->btnSaveReagent->setEnabled(true);
}

void CardPageWgt::onEnter(EPageModel) {
  if (ui->btnOpenSerial->text() == tr("打开")) {
    on_tbtnRefreshPort_clicked();
  }

  const auto *ptr = ItemEditSession::instance().hasItem()
                        ? &ItemEditSession::instance().current()
                        : nullptr;
  if (!ptr) {
    setEnabled(false);
    return;
  }
  setEnabled(true);
  this->initDevice(static_cast<DeviceType>(ptr->deviceType));

  ui->letName->setText(ptr->name);
  ui->letBatch->setText(ptr->batchNumber);
  ui->letCode->setText(ptr->code);
  ui->sbxSerial->setValue(ptr->serialNumber);
  ui->detExpire->setDate(ptr->expiration);

  // ui->cbbDevice->setCurrentIndex(0);
  // this->on_btnGenerateQRcode_clicked();
  setQrCodePixmap(QPixmap(":/Res/csszxsw.png"));

  this->on_btnReview_clicked();
}

bool CardPageWgt::onLeave(EPageModel next) {
  Q_UNUSED(next)

  if (ui->btnWriteCard->text() == tr("结束连续写卡")) {
    this->on_btnWriteCard_clicked();
  } else if (ui->btnReadCard->text() == tr("结束连续验卡")) {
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
    if (ui->btnOpenSerial->text() == tr("关闭"))
      this->serialClose();
    if (ui->btnWriteCard->text() == tr("结束写卡"))
      this->writeClose();
    if (ui->btnReadCard->text() == tr("结束验卡"))
      this->readClose();

    this->appendMsg(tr("串口已经断开..."));
  });
  connect(&CardReader::instance(), &CardReader::errorStatus, this,
          [=](CardReader::ErrorSta sta) {
            if (sta == CardReader::ES_CheckErr) {
              this->appendMsg(tr("卡无效！请更换卡片后重试..."));
              m_cardTimer->start(1000);
            }
          });

  setQrCodePixmap(QPixmap(":/Res/csszxsw.png"));
}

void CardPageWgt::testCard() { CardReader::instance().readUid(); }

void CardPageWgt::readData(QByteArray buf) {
  m_dataBuffer = buf;

  ItemPo imported;
  try {
    QString error;
    if (!ItemPackageCodec::decodeCard(m_dataBuffer, imported, &error))
      throw std::runtime_error(error.toStdString());
  } catch (const std::exception &ex) {
    const QString err =
        tr("解析卡数据失败: %1").arg(QString::fromUtf8(ex.what()));
    this->appendMsg(err);
    QMessageBox::warning(this, tr("提示"), err);
    m_curSta = ReadReady;
    m_cardTimer->start(1000);
    return;
  }

  QString strBuf =
      QString("%1 %2").arg(imported.code).arg(imported.batchNumber);
  this->appendMsg(QString(tr("读到卡项目数据：%1byte | %2"))
                      .arg(m_dataBuffer.size())
                      .arg(strBuf));

  applyLoadedItem(std::move(imported));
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

        const auto *ptr = ItemEditSession::instance().hasItem()
                              ? &ItemEditSession::instance().current()
                              : nullptr;
        if (!ptr) {
          const QString err = tr("序列化卡数据失败: 空指针");
          this->appendMsg(err);
          QMessageBox::warning(this, tr("提示"), err);
          m_curSta = WriteReady;
          m_cardTimer->start(1000);
          return;
        }

        try {
          QByteArray cardBytes;
          QString error;
          // Layout uses data blocks plus seven writable bytes in every trailer.
          const bool s70 = CardReader::cardType(m_cardUid) == 0x01;
          const qsizetype capacity =
              s70 ? (215 * 16 + 40 * 7) : (47 * 16 + 16 * 7);
          if (!ItemPackageCodec::encodeCard(*ptr, capacity, cardBytes, &error))
            throw std::runtime_error(error.toStdString());
          m_dataBuffer = cardBytes;
        } catch (const std::exception &ex) {
          const QString err =
              tr("序列化卡数据失败: %1").arg(QString::fromUtf8(ex.what()));
          this->appendMsg(err);
          QMessageBox::warning(this, tr("提示"), err);
          m_curSta = WriteReady;
          m_cardTimer->start(1000);
          return;
        }

        LOG_DEBUG << m_dataBuffer.size() << m_dataBuffer.toHex();

        QString strBuf = QString("%1 %2").arg(ptr->code).arg(ptr->batchNumber);
        this->appendMsg(QString(tr("生成写卡项目数据：%1byte | %2"))
                            .arg(m_dataBuffer.size())
                            .arg(strBuf));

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
      const auto *ptr = ItemEditSession::instance().hasItem()
                            ? &ItemEditSession::instance().current()
                            : nullptr;
      if (ptr) {
        auto next = *ptr;
        ++next.serialNumber;
        QString error;
        if (!ItemEditSession::instance().replaceWorking(std::move(next),
                                                        &error))
          QMessageBox::warning(this, tr("提示"), error);
      }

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
  ui->btnReadCard->setText(tr("结束连续验卡"));
}

void CardPageWgt::readClose() {
  m_cardUid.clear();
  m_cardTimer->stop();
  m_curSta = Idle;
  CardReader::instance().clearUid();

  this->appendMsg(tr("结束连续验卡..."));
  ui->btnReadCard->setText(tr("开始连续验卡"));
}

void CardPageWgt::writeOpen() {
  m_dataBuffer.clear();

  m_curSta = WriteReady;
  m_cardTimer->start(1000);

  this->appendMsg(tr("开始连续写卡..."));
  ui->btnWriteCard->setText(tr("结束连续写卡"));
}

void CardPageWgt::writeClose() {
  m_cardUid.clear();
  m_cardTimer->stop();
  m_curSta = Idle;
  CardReader::instance().clearUid();

  this->appendMsg(tr("结束连续写卡..."));
  ui->btnWriteCard->setText(tr("开始连续写卡"));
}

void CardPageWgt::initDevice(DeviceType dev) {
  Q_UNUSED(dev)

  ui->cbbDevice->clear();
  // if (dev == DeviceType::DT_Fluor) {
  ui->cbbDevice->addItem(tr("荧光信息"), 0);
  ui->cbbDevice->addItem(tr("荧光项目"), 1);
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
  if (ui->btnWriteCard->text() == tr("开始连续写卡")) {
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
  if (ui->btnReadCard->text() == tr("开始连续验卡")) {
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
  const auto *ptr = ItemEditSession::instance().hasItem()
                        ? &ItemEditSession::instance().current()
                        : nullptr;
  if (!ptr)
    return;

  std::string stdStrBuf;
  // 项目信息
  if (ui->cbbDevice->currentData().toInt() == 0) {
    QString strBuf = QString("%1 %2").arg(ptr->code).arg(ptr->batchNumber);
    stdStrBuf = strBuf.toStdString();
    this->appendMsg(QString(tr("生成信息二维码：%1byte | %2"))
                        .arg(stdStrBuf.size())
                        .arg(strBuf));
  }
  // 全信息
  else if (ui->cbbDevice->currentData().toInt() == 1) {
    try {
      QByteArray payloadBytes;
      QString error;
      if (!ItemPackageCodec::encodeQr(*ptr, payloadBytes, &error))
        throw std::runtime_error(error.toStdString());
      stdStrBuf = payloadBytes.toStdString();

    } catch (const std::exception &ex) {
      LOG_WARN << "encodeItemToBase45 failed:" << ex.what();
      QMessageBox::warning(
          this, tr("警告"),
          tr("二维码打包失败：%1").arg(QString::fromUtf8(ex.what())));
      return;
    }

    if (stdStrBuf.size() > 2048) {
      QMessageBox::warning(this, tr("警告"),
                           tr("生成二维码不允许超过2048个字符！"));
      return;
    }

    QString strBuf = QString("%1 %2").arg(ptr->code).arg(ptr->batchNumber);
    this->appendMsg(QString(tr("生成项目二维码：%1byte | %2"))
                        .arg(stdStrBuf.size())
                        .arg(strBuf));

    LOG_DEBUG << "QR Payload:" << QString::fromStdString(stdStrBuf);
  } else
    return;

  ui->lblByteShow->setText(QString::number(stdStrBuf.size()) + " byte");

  std::string errStr;
  const QImage image = QrCodeSrv::generateQrCode(stdStrBuf, errStr);
  if (image.isNull()) {
    QString msg = errStr.empty() ? tr("无法生成二维码！")
                                 : QString::fromStdString(errStr);
    QMessageBox::warning(this, tr("警告"), msg);
    return;
  }

  setQrCodePixmap(QPixmap::fromImage(image));
}

void CardPageWgt::on_btnSaveQRcode_clicked() {
  const QString fileName = QFileDialog::getSaveFileName(
      this, tr("另存二维码"), QDir::homePath(), tr("PNG 图片 (*.png)"));
  if (fileName.isEmpty())
    return;

  QSaveFile file(fileName);
  if (!file.open(QIODevice::WriteOnly) || !m_qrCode.save(&file, "PNG") ||
      !file.commit()) {
    const QString error =
        tr("保存二维码失败：%1\n%2")
            .arg(QDir::toNativeSeparators(fileName), file.errorString());
    QMessageBox::warning(this, tr("警告"), error);
    appendMsg(error);
  }
}

void CardPageWgt::on_btnLoadQRcode_clicked() {
  const QString fileName =
      QFileDialog::getOpenFileName(this, tr("选择二维码"), QDir::homePath(),
                                   tr("Images (*.png *.jpg *.jpeg *.bmp)"));
  if (fileName.isEmpty())
    return;

  QImage decodedImage;
  QString error;
  auto payloadOpt = QrCodeSrv::decodeQrImageFile(
      fileName, &error,
      [&decodedImage](const QImage &img) { decodedImage = img; });
  if (!payloadOpt) {
    QMessageBox::warning(this, tr("提示"),
                         error.isEmpty() ? tr("二维码识别失败") : error);
    return;
  }
  const std::string &payload = *payloadOpt;

  ItemPo imported;
  QByteArray payloadBytes;
  try {
    payloadBytes = QByteArray::fromStdString(payload);
    QString error;
    if (!ItemPackageCodec::decodeQr(payloadBytes, imported, &error))
      throw std::runtime_error(error.toStdString());
  } catch (const std::exception &ex) {
    const QString err =
        tr("解析二维码失败: %1").arg(QString::fromUtf8(ex.what()));
    QMessageBox::warning(this, tr("提示"), err);
    appendMsg(err);
    return;
  }

  ui->lblByteShow->setText(QString::number(payloadBytes.size()) + " byte");

  setQrCodePixmap(QPixmap::fromImage(decodedImage));
  // appendMsg(tr("读到二维码(%1): %2").arg(payloadBytes.size()).arg(fileName));

  QString strBuf =
      QString("%1 %2").arg(imported.code).arg(imported.batchNumber);
  this->appendMsg(QString(tr("读到二维码数据：%1byte | %2"))
                      .arg(payloadBytes.size())
                      .arg(strBuf));

  applyLoadedItem(std::move(imported));
}

void CardPageWgt::on_btnExportReagent_clicked() {
  const auto *ptr = ItemEditSession::instance().hasItem()
                        ? &ItemEditSession::instance().current()
                        : nullptr;
  if (!ptr) {
    QMessageBox::warning(this, tr("提示"), tr("当前没有可生成的试剂数据！"));
    return;
  }

  QByteArray payloadBytes;
  try {
    QString error;
    if (!ItemPackageCodec::encodeQr(*ptr, payloadBytes, &error))
      throw std::runtime_error(error.toStdString());
  } catch (const std::exception &ex) {
    const QString error =
        tr("试剂文件打包失败：%1").arg(QString::fromUtf8(ex.what()));
    QMessageBox::warning(this, tr("提示"), error);
    appendMsg(error);
    return;
  }

  const QString dirPath = QFileDialog::getExistingDirectory(
      this, tr("选择试剂文件保存目录"), QDir::homePath());
  if (dirPath.isEmpty())
    return;

  const QString filePath = QDir(dirPath).filePath(kReagentFileName);
  if (QFileInfo::exists(filePath) &&
      QMessageBox::question(
          this, tr("提示"),
          tr("%1 已存在，是否覆盖？").arg(kReagentFileName)) !=
          QMessageBox::Yes) {
    return;
  }

  QSaveFile file(filePath);
  if (!file.open(QIODevice::WriteOnly) ||
      file.write(payloadBytes) != payloadBytes.size() || !file.commit()) {
    const QString error = tr("生成试剂文件失败：%1").arg(file.errorString());
    QMessageBox::warning(this, tr("提示"), error);
    appendMsg(error);
    return;
  }

  ui->lblByteShow->setText(QString::number(payloadBytes.size()) + " byte");
  const QString itemName =
      QString("%1 %2").arg(ptr->code).arg(ptr->batchNumber);
  appendMsg(tr("生成试剂文件成功：%1byte | %2 | %3")
                .arg(payloadBytes.size())
                .arg(itemName, QDir::toNativeSeparators(filePath)));
}

void CardPageWgt::on_btnImportReagent_clicked() {
  const QString fileName =
      QFileDialog::getOpenFileName(this, tr("选择试剂文件"), QDir::homePath(),
                                   tr("试剂文件 (FluorReagent);;所有文件 (*)"));
  if (fileName.isEmpty())
    return;

  QFile file(fileName);
  if (!file.open(QIODevice::ReadOnly)) {
    const QString error = tr("无法读取试剂文件：%1").arg(file.errorString());
    QMessageBox::warning(this, tr("提示"), error);
    appendMsg(error);
    return;
  }

  const QByteArray payloadBytes = file.readAll();
  if (file.error() != QFile::NoError) {
    const QString error = tr("读取试剂文件失败：%1").arg(file.errorString());
    QMessageBox::warning(this, tr("提示"), error);
    appendMsg(error);
    return;
  }
  if (payloadBytes.isEmpty()) {
    const QString error = tr("试剂文件内容为空！");
    QMessageBox::warning(this, tr("提示"), error);
    appendMsg(error);
    return;
  }

  ItemPo imported;
  try {
    QString error;
    if (!ItemPackageCodec::decodeQr(payloadBytes, imported, &error))
      throw std::runtime_error(error.toStdString());
  } catch (const std::exception &ex) {
    const QString error =
        tr("解析试剂文件失败：%1").arg(QString::fromUtf8(ex.what()));
    QMessageBox::warning(this, tr("提示"), error);
    appendMsg(error);
    return;
  }

  ui->lblByteShow->setText(QString::number(payloadBytes.size()) + " byte");
  const QString itemName =
      QString("%1 %2").arg(imported.code).arg(imported.batchNumber);
  appendMsg(tr("导入试剂文件成功：%1byte | %2 | %3")
                .arg(payloadBytes.size())
                .arg(itemName, QDir::toNativeSeparators(fileName)));
  applyLoadedItem(std::move(imported));
}

void CardPageWgt::on_btnReview_clicked() {
  const auto *ptr = ItemEditSession::instance().hasItem()
                        ? &ItemEditSession::instance().current()
                        : nullptr;
  if (!ptr)
    m_previewSource = PreviewSource::None;
  else
    m_previewSource = PreviewSource::CurrentItem;
  refreshPreviewHtml();
}

void CardPageWgt::on_btnSaveReagent_clicked() {
  if (!m_imported) {
    appendMsg(tr("当前没有读入任何数据！"));
    return;
  }
  auto &repository = ItemRepository::instance();
  QString error;
  if (repository.exists(m_imported->code, m_imported->name,
                        m_imported->batchNumber, 0, &error)) {
    QMessageBox::warning(this, tr("提示"), tr("试剂已存在！"));
    return;
  }
  if (!error.isEmpty()) {
    QMessageBox::warning(this, tr("保存失败"), error);
    return;
  }
  SaveResult saved;
  if (!repository.save({}, *m_imported, saved, &error)) {
    QMessageBox::warning(this, tr("保存失败"), error);
    return;
  }
  appendMsg(tr("已经写入数据库"));
  m_imported.reset();
  ui->btnReview_2->setEnabled(false);
  ui->btnSaveReagent->setEnabled(false);
  m_previewSource = PreviewSource::CurrentItem;
  refreshPreviewHtml();
}

void CardPageWgt::on_btnReview_2_clicked() {
  if (!m_imported) {
    this->appendMsg(tr("当前没有读入任何数据！"));
    return;
  }

  m_previewSource = PreviewSource::LastRead;
  refreshPreviewHtml();
}
