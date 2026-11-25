#include "QrExportDlg.h"
#include "ui_QrExportDlg.h"

#include <QAbstractButton>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QSaveFile>
#include <QTextDocument>
#include <QTextOption>
#include <QtMath>

#include "database/show/EnumMappings.h"
#include "public/utils/MacrosLog.h"

namespace {
constexpr int kDpi = 600;
constexpr double kMmPerInch = 25.4;
int px(double mm) { return qRound(mm * kDpi / kMmPerInch); }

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


// Reconstruct the symbol with integer-sized modules and a four-module quiet
// zone. The original payload and error correction remain unchanged.
QImage labelQr(const QImage &source, int available) {
  if (source.isNull())
    return {};
  const QImage qr = source.convertToFormat(QImage::Format_Grayscale8);
  int left = qr.width(), top = qr.height(), right = -1, bottom = -1;
  for (int y = 0; y < qr.height(); ++y) {
    const auto *row = qr.constScanLine(y);
    for (int x = 0; x < qr.width(); ++x) {
      if (row[x] < 128) {
        left = qMin(left, x);
        right = qMax(right, x);
        top = qMin(top, y);
        bottom = qMax(bottom, y);
      }
    }
  }
  if (right < left || bottom < top)
    return {};
  const auto *first = qr.constScanLine(top);
  int run = 0;
  while (left + run <= right && first[left + run] < 128)
    ++run;
  // The upper-left finder pattern starts with seven black modules.
  const int module = run / 7;
  const int width = right - left + 1;
  const int height = bottom - top + 1;
  if (module <= 0 || run % 7 || width != height || width % module)
    return {};
  const int modules = width / module;
  const int scale = available / (modules + 8);
  if (scale < 1)
    return {};
  QImage result((modules + 8) * scale, (modules + 8) * scale,
                QImage::Format_RGB32);
  result.fill(Qt::white);
  QPainter painter(&result);
  painter.setPen(Qt::NoPen);
  painter.setBrush(Qt::black);
  for (int y = 0; y < modules; ++y) {
    const auto *row = qr.constScanLine(top + y * module + module / 2);
    for (int x = 0; x < modules; ++x)
      if (row[left + x * module + module / 2] < 128)
        painter.drawRect((x + 4) * scale, (y + 4) * scale, scale, scale);
  }
  painter.end();
  return result;
}
} // namespace

QrExportDlg::QrExportDlg(const ItemPo &item, const QImage &identification,
                         const QImage &calibration,
                         const QString &identificationError,
                         const QString &calibrationError, QWidget *parent)
    : QDialog(parent), ui(new Ui::QrExportDlg), m_item(item),
      m_qr{identification, calibration},
      m_errors{identificationError, calibrationError} {
  ui->setupUi(this);
  m_labels[0] = m_qr[0];
  ui->btnSaveIdentification->setEnabled(!m_labels[0].isNull());
  if (m_labels[0].isNull()) {
    ui->lblIdentification->setText(m_errors[0].isEmpty()
                                      ? tr("二维码生成失败")
                                      : m_errors[0]);
  } else {
    ui->lblIdentification->setPixmap(QPixmap::fromImage(m_labels[0]).scaled(
        QSize(200, 200), Qt::KeepAspectRatio, Qt::FastTransformation));
  }
  ui->editLabelText->setPlainText(defaultText(m_item));
  connect(ui->editLabelText, &QPlainTextEdit::textChanged, this,
          &QrExportDlg::refreshPreview);
  connect(ui->btnSaveIdentification, &QPushButton::clicked, this,
          [this] { saveOne(0); });
  connect(ui->btnSaveCalibration, &QPushButton::clicked, this,
          [this] { saveOne(1); });
  connect(ui->btnSaveBoth, &QPushButton::clicked, this,
          &QrExportDlg::saveBoth);
  connect(ui->btnClose, &QPushButton::clicked, this, &QDialog::reject);
  refreshPreview();
}

QrExportDlg::~QrExportDlg() { delete ui; }

QString QrExportDlg::defaultText(const ItemPo &item) {
  QStringList units, samples;
  for (const auto &sub : item.subItems)
    if (!sub.unit.trimmed().isEmpty() && !units.contains(sub.unit))
      units.append(sub.unit);
  for (const auto &sample : item.sampleTypes) {
    const auto name = EnumMappings::toText(static_cast<SampType>(sample.sampleType));
    if (!name.isEmpty() && !samples.contains(name))
      samples.append(name);
  }
  QStringList lines{item.name};
  if (!units.isEmpty())
    lines[0] += QStringLiteral("(%1)").arg(units.join(QStringLiteral("/")));
  if (!samples.isEmpty())
    lines.append(QStringLiteral("-%1").arg(samples.join(QStringLiteral("/"))));
  lines.append(QStringLiteral("Batch No.:%1").arg(item.batchNumber));
  return lines.join(QLatin1Char('\n'));
}

QStringList QrExportDlg::fileNames(const ItemPo &item) {
  if (!validQrNamePart(item.batchNumber) ||
      !validQrNamePart(QString(item.name).replace('/', '_')))
    return {};
  return qrGroupFileNames(item);
}

QImage QrExportDlg::renderLabel(const QImage &qr, const QString &text,
                                bool *textFits) {
  if (textFits)
    *textFits = false;
  QImage result(px(80), px(40), QImage::Format_RGB32);
  const int dotsPerMeter = qRound(kDpi / 0.0254);
  result.setDotsPerMeterX(dotsPerMeter);
  result.setDotsPerMeterY(dotsPerMeter);
  result.fill(Qt::white);
  const auto code = labelQr(qr, px(38));
  if (code.isNull())
    return {};
  QPainter painter(&result);
  painter.drawImage(QPoint(px(1) + (px(38) - code.width()) / 2,
                           (result.height() - code.height()) / 2), code);

  const QRect textRect(px(40), px(2), px(38), px(36));
  QFont font(QStringLiteral("Arial"));
  font.setPixelSize(qRound(14.0 * kDpi / 72.0));
  QTextDocument document;
  document.setDocumentMargin(0);
  document.setDefaultFont(font);
  QTextOption option;
  option.setAlignment(Qt::AlignHCenter);
  option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
  document.setDefaultTextOption(option);
  document.setPlainText(text);
  document.setTextWidth(textRect.width());
  const qreal height = document.size().height();
  if (textFits)
    *textFits = height <= textRect.height();
  painter.setRenderHint(QPainter::TextAntialiasing);
  painter.setClipRect(textRect);
  painter.translate(textRect.left(),
                    textRect.top() + qMax(qreal(0), (textRect.height() - height) / 2));
  document.drawContents(&painter);
  painter.end();
  return result;
}

void QrExportDlg::refreshPreview() {
  bool fits = false;
  m_labels[1] = renderLabel(m_qr[1], ui->editLabelText->toPlainText(), &fits);
  const bool ready = !m_labels[1].isNull() && fits;
  ui->btnSaveCalibration->setEnabled(ready);
  if (m_labels[1].isNull()) {
    ui->lblCalibration->setText(m_errors[1].isEmpty()
                                    ? tr("二维码生成失败")
                                    : m_errors[1]);
    ui->lblStatus->clear();
  } else {
    ui->lblCalibration->setPixmap(QPixmap::fromImage(m_labels[1]).scaled(
        QSize(400, 200), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    ui->lblStatus->setText(fits ? QString() :
        tr("标签文字超出可打印区域，请缩短文字。"));
  }
  ui->btnSaveBoth->setEnabled(!m_labels[0].isNull() && ready);
}

void QrExportDlg::saveOne(int category) {
  const auto names = fileNames(m_item);
  const QString name = names.isEmpty()
                           ? (category == 0 ? QStringLiteral("identification.png")
                                            : QStringLiteral("calibration.png"))
                           : names[category];
  QFileDialog picker(this, category == 0 ? tr("保存标识码") : tr("保存标曲码"),
                     QDir::homePath(), tr("PNG 图片 (*.png)"));
  picker.setAcceptMode(QFileDialog::AcceptSave);
  picker.setFileMode(QFileDialog::AnyFile);
  picker.setDefaultSuffix(QStringLiteral("png"));
  picker.selectFile(name);
  if (picker.exec() != QDialog::Accepted || picker.selectedFiles().isEmpty())
    return;
  const QString path = picker.selectedFiles().first();
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly) ||
      !m_labels[category].save(&file, "PNG") || !file.commit()) {
    LOG_WARN << "QR label export failed:" << file.errorString();
    QMessageBox::warning(this, tr("保存失败"),
                         tr("无法保存二维码，请检查文件夹权限和剩余空间。"));
    return;
  }
  LOG_INFO << "QR label exported";
  ui->lblStatus->setText(tr("二维码已保存到：%1").arg(QDir::toNativeSeparators(path)));
}

bool QrExportDlg::saveGroup(const QString &directory, const ItemPo &item,
                            const QImage &identification, const QImage &calibration,
                            bool overwrite, QString *error) {
  if (error)
    error->clear();
  if (fileNames(item).isEmpty()) {
    if (error)
      *error = tr("试剂批号或项目名称不能用于文件名，请修改后重试。");
    return false;
  }
  if (identification.isNull() || calibration.isNull()) {
    if (error)
      *error = tr("二维码生成失败");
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

  QSaveFile identificationFile(identificationPath);
  QSaveFile calibrationFile(calibrationPath);
  if (!identificationFile.open(QIODevice::WriteOnly) ||
      !calibrationFile.open(QIODevice::WriteOnly) ||
      !identification.save(&identificationFile, "PNG") ||
      !calibration.save(&calibrationFile, "PNG")) {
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

void QrExportDlg::saveBoth() {
  const auto fileNames = QrExportDlg::fileNames(m_item);
  if (fileNames.isEmpty()) {
    QMessageBox::warning(this, tr("保存失败"),
                         tr("试剂批号或项目名称不能用于文件名，请修改后重试。"));
    return;
  }
  const QString directory = QFileDialog::getExistingDirectory(
      this, tr("选择二维码保存文件夹"), QDir::homePath());
  if (directory.isEmpty())
    return;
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
  if (!saveGroup(directory, m_item, m_labels[0], m_labels[1], overwrite, &error)) {
    LOG_WARN << "QR group export failed:" << error;
    QMessageBox::warning(this, tr("保存失败"), error);
    return;
  }
  LOG_INFO << "QR group exported";
  ui->lblStatus->setText(tr("二维码已保存到：%1").arg(QDir::toNativeSeparators(directory)));
}
