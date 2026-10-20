#ifndef MEASPAGEWGT_H
#define MEASPAGEWGT_H

#include <QItemSelection>
#include <QStandardItemModel>
#include <QWidget>
#include <cstdint>

#include "database/calibfit/fluor/SignalAnalyzer.h"
#include "database/po/RawDataPo.h"
#include "widgets/widget/IPageWidget.h"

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

  void save() override;
  void giveUp() override;
  void applyTheme(ThemeMode theme) override;
  bool exportData(const QString &filePath, QString *errorMessage = nullptr);

private slots:
  void onSwitchRawData();
  void onSelectModel(const QItemSelection &selected,
                     const QItemSelection &deselected);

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
  void initModel();

  void appendRawData(QByteArray rawData, int row);
  struct ComputedSignalRow {
    SignalAnalysis analysis;
    QVector<FormulaCalculation> formulas;
    QVector<double> resultCells;
  };
  ComputedSignalRow computeRawData(const QByteArray &rawData);

private:
  Ui::MeasPageWgt *ui;

  // 表格模型
  QStandardItemModel *m_dataModel;
  QStandardItemModel *m_resultModel;
  QStandardItemModel *m_statisModel;

  // 数据处理
  int m_runTimes = 0;
  SignalAnalyzer m_signalAnalyzer;

  // 删除缓存
  QVector<RawDataPtr> m_delRawDataVect;
};

#endif // MEASPAGEWGT_H
