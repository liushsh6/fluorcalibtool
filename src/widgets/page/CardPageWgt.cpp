#include "CardPageWgt.h"

#include <QSignalBlocker>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QImage>
#include <QMessageBox>
#include <QAbstractButton>
#include <QPalette>
#include <QSaveFile>
#include <QScopedValueRollback>
#include <QStringList>
#include <QSerialPortInfo>
#include <cstdint>
#include <exception>
#include <string>

#include "database/codec/ItemPackageCodec.h"
#include "database/item/ItemValidation.h"
#include "database/show/ItemInfoHtmlRenderer.h"
#include "middle/service/ItemEditSession.h"
#include "qrcode/QrCodeSrv.h"
#include "ui_CardPageWgt.h"
#include "widgets/widget/ModuleEditGuard.h"

namespace {

const QString kReagentFileName = QStringLiteral("FluorReagent");

// One pair of filenames for both the folder picker and file writing.
QStringList qrGroupFileNames(const ItemPo &item) {
  const QString name = QString(item.name).replace('/', '_');
  const QString suffix = item.batchNumber + "-" + name + ".png";
  return {QStringLiteral("标识-") + suffix, QStringLiteral("标曲--") + suffix};
}

bool validQrNamePart(const QString &value) {
  if (value.trimmed().isEmpty() || value.endsWith(' ') || value.endsWith('.'))
    return false;
  const QString forbidden = QStringLiteral("\\/:*?\"<>|");
  for (QChar ch : value)
    if (ch.unicode() < 32 || forbidden.contains(ch))
      return false;
  return true;
}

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
  initCardReader();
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
  if (ItemEditSession::instance().hasItem()) {
    ui->textBrowser_2->setHtml(
        ItemInfoHtmlRenderer::buildHtml(ItemEditSession::instance().current(),
                                        htmlOptionsForTheme(m_themeMode)));
  } else {
    ui->textBrowser_2->clear();
  }
  applyPreviewPalette();
}

void CardPageWgt::onEnter(EPageModel) {
  if (ui->btnOpenSerial->text() == tr("打开"))
    on_tbtnRefreshPort_clicked();

  const auto *item = ItemEditSession::instance().hasItem()
                         ? &ItemEditSession::instance().current()
                         : nullptr;
  if (!item) {
    setQrCodePixmap({});
    refreshPreviewHtml();
    setEnabled(false);
    return;
  }

  setEnabled(true);
  ui->letName->setText(item->name);
  ui->letBatch->setText(item->batchNumber);
  ui->letCode->setText(item->code);
  ui->sbxSerial->setValue(int(item->serialNumber));
  ui->detExpire->setDate(item->expiration);
  refreshPreviewHtml();

  // Default to the information QR. One generation on entry, then on changes.
  {
    const QSignalBlocker blocker(ui->cbbQrType);
    ui->cbbQrType->setCurrentIndex(0);
  }
  on_btnGenerateQRcode_clicked();
}

bool CardPageWgt::onLeave(EPageModel) {
  stopContinuousIo();
  const QScopedValueRollback<bool> leaving(m_finishingLeave, true);
  return finishEditing(true);
}
bool CardPageWgt::save() { return finishEditing(false); }
bool CardPageWgt::finishEditing(bool leaving) {
  finishActiveEditor(this);
  const auto &session = ItemEditSession::instance();
  if (!session.hasItem())
    return true;
  return finishModuleEditing(
      this,
      validateModuleInputs(session.current(), ValidationModule::Card)
          .userMessage(),
      session.isDirty(), leaving);
}

void CardPageWgt::giveUp() {
  ItemEditSession::instance().discard();
  IPageWidget::giveUp();
  if (!m_finishingLeave)
    onEnter(EGenerate);
}

void CardPageWgt::stopContinuousIo() {
  if (ui->btnWriteCard->text() == tr("结束连续写卡"))
    writeClose();
  else if (ui->btnReadCard->text() == tr("结束连续验卡"))
    readClose();
  m_curSta = Idle;
  m_cardTimer->stop();
  ui->btnOpenSerial->setEnabled(true);
  const bool serialOpen = ui->btnOpenSerial->text() == tr("关闭");
  ui->btnReadCard->setEnabled(serialOpen);
  ui->btnWriteCard->setEnabled(serialOpen);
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
            if (m_curSta != Idle && sta == CardReader::ES_CheckErr) {
              this->appendMsg(tr("卡无效！请更换卡片后重试..."));
              m_cardTimer->start(1000);
            }
          });
}

void CardPageWgt::testCard() {
  if (m_curSta == WriteReady || m_curSta == ReadReady)
    CardReader::instance().readUid();
}

void CardPageWgt::readData(QByteArray buf) {
  if (m_curSta != Read && m_curSta != ReadReady)
    return;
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

  // Card reading is verification only; it does not change the selected reagent.
}

void CardPageWgt::onReaderCardSta(HXW523::CardStatus sta) {
  if (m_curSta == Idle)
    return;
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

      LOG_INFO << "Card write completed";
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
      LOG_INFO << "Card read completed";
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

void CardPageWgt::on_cbbQrType_currentIndexChanged(int index) {
  if (index >= 0)
    on_btnGenerateQRcode_clicked();
}

bool CardPageWgt::generateQrImage(int category, QImage &out,
                                  QString &error) const {
  const auto &session = ItemEditSession::instance();
  if (!session.hasItem()) {
    error = tr("请先选择试剂。");
    return false;
  }
  const auto &item = session.current();
  QByteArray payload;
  if (category == 0) {
    payload = QString("%1 %2").arg(item.code, item.batchNumber).toUtf8();
  } else if (category == 1) {
    QString detail;
    if (!ItemPackageCodec::encodeQr(item, payload, &detail)) {
      LOG_WARN << "Generate calibration QR failed:" << detail;
      error = detail;
      return false;
    }
  } else {
    error = tr("请选择二维码类别。");
    return false;
  }
  if (payload.isEmpty()) {
    error = tr("二维码内容为空。");
    return false;
  }
  std::string detail;
  out = QrCodeSrv::generateQrCode(
      std::string(payload.constData(), size_t(payload.size())), detail);
  if (out.isNull()) {
    LOG_WARN << "Generate QR failed:" << QString::fromStdString(detail);
    error = tr("二维码生成失败，请检查试剂内容。");
    return false;
  }
  error.clear();
  return true;
}

void CardPageWgt::on_btnGenerateQRcode_clicked() {
  setQrCodePixmap({});
  QImage qr;
  QString error;
  if (!generateQrImage(ui->cbbQrType->currentIndex(), qr, error)) {
    QMessageBox::warning(this, tr("生成失败"), error);
    return;
  }
  setQrCodePixmap(QPixmap::fromImage(qr));
}

bool CardPageWgt::exportQrGroup(const QString &directory, bool overwrite,
                                QString *error) const {
  if (error)
    error->clear();
  const auto &session = ItemEditSession::instance();
  if (!session.hasItem()) {
    if (error)
      *error = tr("请先选择试剂。");
    return false;
  }
  const auto &item = session.current();
  if (!validQrNamePart(item.batchNumber) ||
      !validQrNamePart(QString(item.name).replace('/', '_'))) {
    if (error)
      *error = tr("试剂批号或项目名称不能用于文件名，请修改后重试。");
    return false;
  }
  QDir folder(directory);
  if (!folder.exists()) {
    if (error)
      *error = tr("所选文件夹不存在。");
    return false;
  }
  const auto names = qrGroupFileNames(item);
  const QString identificationPath = folder.filePath(names[0]);
  const QString calibrationPath = folder.filePath(names[1]);
  for (const auto &path : {identificationPath, calibrationPath}) {
    if (QFileInfo(path).isDir()) {
      if (error)
        *error = tr("文件夹内有同名目录，无法保存二维码。");
      return false;
    }
    if (!overwrite && QFileInfo::exists(path)) {
      if (error)
        *error = tr("二维码文件已存在，请选择其他文件夹。");
      return false;
    }
  }

  QImage images[2];
  QString generationError;
  for (int category = 0; category < 2; ++category) {
    if (!generateQrImage(category, images[category], generationError)) {
      if (error)
        *error = generationError;
      return false;
    }
  }

  QSaveFile identificationFile(identificationPath);
  QSaveFile calibrationFile(calibrationPath);
  if (!identificationFile.open(QIODevice::WriteOnly) ||
      !calibrationFile.open(QIODevice::WriteOnly) ||
      !images[0].save(&identificationFile, "PNG") ||
      !images[1].save(&calibrationFile, "PNG")) {
    identificationFile.cancelWriting();
    calibrationFile.cancelWriting();
    if (error)
      *error = tr("无法保存二维码，请检查文件夹权限和剩余空间。");
    return false;
  }
  if (!identificationFile.commit()) {
    calibrationFile.cancelWriting();
    if (error)
      *error = tr("无法保存二维码，请检查文件夹权限和剩余空间。");
    return false;
  }
  if (!calibrationFile.commit()) {
    if (error)
      *error = tr("标识码已保存，但标曲码保存失败，请检查文件夹。");
    return false;
  }
  return true;
}

void CardPageWgt::on_btnSaveQRGroup_clicked() {
  const auto &session = ItemEditSession::instance();
  if (!session.hasItem()) {
    QMessageBox::warning(this, tr("提示"), tr("请先选择试剂。"));
    return;
  }
  const QString directory = QFileDialog::getExistingDirectory(
      this, tr("选择二维码保存文件夹"), QDir::homePath());
  if (directory.isEmpty())
    return;
  const auto &item = session.current();
  const auto fileNames = qrGroupFileNames(item);
  const QDir folder(directory);
  const bool overwrite = QFileInfo::exists(folder.filePath(fileNames[0])) ||
                         QFileInfo::exists(folder.filePath(fileNames[1]));
  if (overwrite) {
    QMessageBox confirmation(QMessageBox::Question, tr("文件已存在"),
                             tr("文件夹内已有同名二维码，是否覆盖？"),
                             QMessageBox::Yes | QMessageBox::No, this);
    confirmation.button(QMessageBox::Yes)->setText(tr("覆盖"));
    confirmation.button(QMessageBox::No)->setText(tr("不覆盖"));
    confirmation.setDefaultButton(QMessageBox::No);
    confirmation.setEscapeButton(QMessageBox::No);
    if (confirmation.exec() != QMessageBox::Yes)
      return;
  }
  QString error;
  if (!exportQrGroup(directory, overwrite, &error)) {
    LOG_WARN << "QR group export failed:" << error;
    QMessageBox::warning(this, tr("保存失败"), error);
    return;
  }
  LOG_INFO << "QR group exported";
  appendMsg(tr("二维码已保存到：%1").arg(QDir::toNativeSeparators(directory)));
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
  if (QFileInfo::exists(filePath)) {
    QMessageBox confirmation(QMessageBox::Question, tr("提示"),
                             tr("%1 已存在，是否覆盖？").arg(kReagentFileName),
                             QMessageBox::Yes | QMessageBox::No, this);
    confirmation.button(QMessageBox::Yes)->setText(tr("覆盖"));
    confirmation.button(QMessageBox::No)->setText(tr("不覆盖"));
    confirmation.setDefaultButton(QMessageBox::No);
    confirmation.setEscapeButton(QMessageBox::No);
    if (confirmation.exec() != QMessageBox::Yes)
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

  const QString itemName =
      QString("%1 %2").arg(ptr->code).arg(ptr->batchNumber);
  LOG_INFO << "Reagent package exported, bytes:" << payloadBytes.size();
  appendMsg(tr("生成试剂文件成功：%1byte | %2 | %3")
                .arg(payloadBytes.size())
                .arg(itemName, QDir::toNativeSeparators(filePath)));
}
