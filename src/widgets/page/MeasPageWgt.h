#ifndef MEASPAGEWGT_H
#define MEASPAGEWGT_H

#include <QItemSelection>
#include <QStandardItemModel>
#include <QVector>
#include <QWidget>
#include <cstdint>

#include "database/calibfit/fluor/SignalAnalyzer.h"
#include "database/po/ItemPo.h"
#include "widgets/widget/IPageWidget.h"
#include "widgets/model/MeasurementTableModel.h"

QT_BEGIN_NAMESPACE

namespace Ui {
class MeasPageWgt;
}

class MeasPageWgt : public IPageWidget {
  Q_OBJECT

public:
  explicit MeasPageWgt(QWidget *parent = nullptr);
  ~MeasPageWgt();

  void onEnter(EPageModel) override;
  bool onLeave(EPageModel next) override;

  bool save() override;
  void giveUp() override;
  void applyTheme(ThemeMode theme) override;
  bool exportData(const QString &filePath, QString *errorMessage = nullptr);
  // One entry per solution number (zero-based); absent groups are NaN.
  bool solutionMeanResponses(const QVector<int> &projectRows,
                             QVector<QVector<double>> &out,
                             QString *error = nullptr);
signals:
  void fittingRequested(const QVector<int> &curveRows,
                        const QVector<QVector<double>> &responses);

private slots:
  void onSwitchRawData();
  void updateSelection();

  void onSignalAcqReceived(QByteArray data, uint32_t sampleCount,
                           bool compressed, QString serialNumber);

  void on_btnMeasure_clicked();
  void on_btnClearAll_clicked();
  void on_btnDelRows_clicked();
  void on_btnClearAllData_clicked();
  void on_btnCalcResult_clicked();

  void on_btnExport_clicked();
  void on_commandLinkButton_clicked();

private:
  void initUi();
  void applyEditionUi();
  void initModel();
  void resumeSampling();
  bool finishEditing(bool leaving);

  void appendRawData(QByteArray rawData, EntityId recordId);
  QByteArray waveform(const RawDataPo &record, QString *error = nullptr) const;
  struct ComputedSignalRow {
    SignalAnalysis analysis;
    QVector<FormulaCalculation> formulas;
    QVector<double> resultCells;
  };
  ComputedSignalRow computeRawData(const QByteArray &rawData);

private:
  Ui::MeasPageWgt *ui;

  // 表格模型
  MeasurementTableModel *m_measurementModel = nullptr;
  QStandardItemModel *m_statisModel;

  // 数据处理
  bool m_leaving = true;
  SignalAnalyzer m_signalAnalyzer;
};

#endif // MEASPAGEWGT_H
