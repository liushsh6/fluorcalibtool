#pragma once

#include <QDialog>
#include <QImage>
#include <QStringList>

#include "database/po/ItemPo.h"

namespace Ui {
class QrExportDlg;
}

class QrExportDlg final : public QDialog {
  Q_OBJECT

public:
  QrExportDlg(const ItemPo &item, const QImage &identification,
              const QImage &calibration, const QString &identificationError = {},
              const QString &calibrationError = {}, QWidget *parent = nullptr);
  ~QrExportDlg() override;

  enum class TextStyle { NameBatch, NameBatchTemperature, NameSampleBatch };
  static QString defaultText(
      const ItemPo &item, TextStyle style = TextStyle::NameBatch,
      const QString &temperature = QStringLiteral("22±2°C"));
  static QStringList fileNames(const ItemPo &item);
  static QImage renderLabel(const QImage &qr, const QString &text,
                            bool *textFits = nullptr);
  static bool saveGroup(const QString &directory, const ItemPo &item,
                        const QImage &identification, const QImage &calibration,
                        bool overwrite, QString *error = nullptr);

private:
  enum class ExportType { Identification, Calibration, CalibrationWithInfo };
  void refreshPreview();
  void saveOne(ExportType type);

  Ui::QrExportDlg *ui;
  const ItemPo m_item;
  const QImage m_qr[2];
  const QString m_errors[2];
  QImage m_label;
};
