#include "QrExportDlg.h"
#include "ui_QrExportDlg.h"

#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QSaveFile>
#include <QSet>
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
  return {QStringLiteral("Identification-") + suffix,
          QStringLiteral("reagents-") + suffix,
          QStringLiteral("reagents-with-info-") + suffix};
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

// Reconstruct into the exact physical QR footprint, including the four-module
// quiet zone. Round module boundaries, not the overall scale, to whole pixels.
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
  const int totalModules = modules + 8;
  if (available < totalModules)
    return {};
  const auto edge = [available, totalModules](int index) {
    return qRound(double(index) * available / totalModules);
  };
  QImage result(available, available, QImage::Format_RGB32);
  result.fill(Qt::white);
  QPainter painter(&result);
  painter.setPen(Qt::NoPen);
  painter.setBrush(Qt::black);
  for (int y = 0; y < modules; ++y) {
    const auto *row = qr.constScanLine(top + y * module + module / 2);
    for (int x = 0; x < modules; ++x)
      if (row[left + x * module + module / 2] < 128) {
        const int x0 = edge(x + 4), y0 = edge(y + 4);
        painter.drawRect(x0, y0, edge(x + 5) - x0, edge(y + 5) - y0);
      }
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
  QLabel *previews[] = {ui->lblIdentification, ui->lblCalibration};
  QPushButton *buttons[] = {ui->btnSaveIdentification, ui->btnSaveCalibration};
  for (int i = 0; i < 2; ++i) {
    buttons[i]->setEnabled(!m_qr[i].isNull());
    if (m_qr[i].isNull()) {
      previews[i]->setText(m_errors[i].isEmpty() ? tr("二维码生成失败")
                                                 : m_errors[i]);
    } else {
      previews[i]->setPixmap(QPixmap::fromImage(m_qr[i]).scaled(
          QSize(200, 200), Qt::KeepAspectRatio, Qt::FastTransformation));
    }
  }
  const auto updateLabelText = [this] {
    const auto style = static_cast<TextStyle>(ui->cmbTextStyle->currentIndex());
    ui->cmbTemperature->setEnabled(style == TextStyle::NameBatchTemperature);
    ui->editLabelText->setPlainText(
        defaultText(m_item, style, ui->cmbTemperature->currentText()));
  };
  connect(ui->cmbTextStyle, qOverload<int>(&QComboBox::currentIndexChanged),
          this, updateLabelText);
  connect(ui->cmbTemperature, qOverload<int>(&QComboBox::currentIndexChanged),
          this, updateLabelText);
  updateLabelText();
  connect(ui->editLabelText, &QPlainTextEdit::textChanged, this,
          &QrExportDlg::refreshPreview);
  connect(ui->btnSaveIdentification, &QPushButton::clicked, this,
          [this] { saveOne(ExportType::Identification); });
  connect(ui->btnSaveCalibration, &QPushButton::clicked, this,
          [this] { saveOne(ExportType::Calibration); });
  connect(ui->btnSaveCalibrationWithInfo, &QPushButton::clicked, this,
          [this] { saveOne(ExportType::CalibrationWithInfo); });
  connect(ui->btnClose, &QPushButton::clicked, this, &QDialog::reject);
  refreshPreview();
}

QrExportDlg::~QrExportDlg() { delete ui; }

QString QrExportDlg::defaultText(const ItemPo &item, TextStyle style,
                                 const QString &temperature) {
  QStringList lines{item.name};
  if (style == TextStyle::NameSampleBatch) {
    QStringList units;
    for (const auto &subItem : item.subItems) {
      const QString unit = subItem.unit.trimmed();
      if (!unit.isEmpty() && !units.contains(unit))
        units.append(unit);
    }
    if (!units.isEmpty())
      lines[0] += QStringLiteral("(%1)").arg(units.join(QLatin1Char('/')));
    QStringList samples;
    for (const auto &sample : item.sampleTypes) {
      const auto name =
          EnumMappings::toEnglishText(static_cast<SampType>(sample.sampleType));
      if (!name.isEmpty() && !samples.contains(name))
        samples.append(name);
    }
    if (!samples.isEmpty())
      lines.append(
          QStringLiteral("-%1").arg(samples.join(QStringLiteral("/"))));
    // Only reference ranges exported with the reagent contribute labels.
    QSet<EntityId> usedProfiles;
    for (const auto &binding : item.bindings)
      if (binding.rangeProfileId != 0)
        usedProfiles.insert(binding.rangeProfileId);
    QStringList tags;
    for (const auto &profile : item.rangeProfiles) {
      if (!usedProfiles.contains(profile.id))
        continue;
      for (const auto &range : profile.ranges) {
        const auto tag = range.tag.trimmed();
        if (!tag.isEmpty() && !tags.contains(tag))
          tags.append(tag);
      }
    }
    if (!tags.isEmpty())
      lines.append(tags.join(QStringLiteral(" / ")));
    lines.append(QStringLiteral("Batch No.:%1").arg(item.batchNumber));
  } else {
    if (style == TextStyle::NameBatch)
      lines.append(QString());
    lines.append(item.batchNumber);
    if (style == TextStyle::NameBatchTemperature)
      lines.append(temperature);
  }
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
  const auto code = labelQr(qr, px(35));
  if (code.isNull())
    return {};
  QPainter painter(&result);
  painter.drawImage(QPoint(px(2.5), px(2.5)), code);

  const QRect textRect(px(42.5), px(2.5), px(35), px(35));
  QFont font(QStringLiteral("Arial"));
  font.setPixelSize(qRound(11.0 * kDpi / 72.0));
  font.setBold(true);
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
                    textRect.top() +
                        qMax(qreal(0), (textRect.height() - height) / 2));
  // The label has a white background even when the application palette is dark.
  QAbstractTextDocumentLayout::PaintContext context;
  context.palette.setColor(QPalette::Text, Qt::black);
  document.documentLayout()->draw(&painter, context);
  painter.end();
  return result;
}

void QrExportDlg::refreshPreview() {
  bool fits = false;
  m_label = renderLabel(m_qr[1], ui->editLabelText->toPlainText(), &fits);
  ui->btnSaveCalibrationWithInfo->setEnabled(!m_label.isNull() && fits);
  if (m_label.isNull()) {
    ui->lblCalibrationWithInfo->setText(
        m_errors[1].isEmpty() ? tr("二维码生成失败") : m_errors[1]);
    ui->lblStatus->clear();
  } else {
    ui->lblCalibrationWithInfo->setPixmap(QPixmap::fromImage(m_label).scaled(
        QSize(400, 200), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    ui->lblStatus->setText(fits ? QString()
                                : tr("标签文字超出可打印区域，请缩短文字。"));
  }
}

void QrExportDlg::saveOne(ExportType type) {
  const int index = static_cast<int>(type);
  const QImage &image =
      type == ExportType::CalibrationWithInfo ? m_label : m_qr[index];
  const auto names = fileNames(m_item);
  const QStringList fallbackNames{QStringLiteral("Identification.png"),
                                  QStringLiteral("reagents.png"),
                                  QStringLiteral("reagents-with-info.png")};
  const QStringList titles{tr("保存标识码"), tr("保存标曲码"),
                           tr("保存带信息标曲码")};
  QFileDialog picker(this, titles[index], QDir::homePath(),
                     tr("PNG 图片 (*.png)"));
  picker.setAcceptMode(QFileDialog::AcceptSave);
  picker.setFileMode(QFileDialog::AnyFile);
  picker.setDefaultSuffix(QStringLiteral("png"));
  picker.selectFile(names.isEmpty() ? fallbackNames[index] : names[index]);
  if (picker.exec() != QDialog::Accepted || picker.selectedFiles().isEmpty())
    return;
  const QString path = picker.selectedFiles().first();
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly) || !image.save(&file, "PNG") ||
      !file.commit()) {
    LOG_WARN << "QR export failed:" << file.errorString();
    QMessageBox::warning(this, tr("保存失败"),
                         tr("无法保存二维码，请检查文件夹权限和剩余空间。"));
    return;
  }
  LOG_INFO << "QR exported";
  ui->lblStatus->setText(
      tr("二维码已保存到：%1").arg(QDir::toNativeSeparators(path)));
}

bool QrExportDlg::saveGroup(const QString &directory, const ItemPo &item,
                            const QImage &identification,
                            const QImage &calibration, bool overwrite,
                            QString *error) {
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
  const QString calibrationPath = folder.filePath(names[2]);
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
