#ifndef DEBUGPAGEWGT_H
#define DEBUGPAGEWGT_H

#include <QChartGlobal>
#include <QItemSelection>
#include <QMap>
#include <QStandardItemModel>
#include <QStringList>
#include <QWidget>
#include <cstdint>
#include <vector>

#include "database/calibfit/fluor/SignalAnalyzer.h"
#include "database/po/ItemPo.h"
#include "public/network/DeviceServer.h"
#include "widgets/widget/IPageWidget.h"
#include "widgets/model/MeasurementTableModel.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

namespace Ui {
class DebugPageWgt;
}

class SpinBoxDelegate;

class DebugPageWgt : public IPageWidget {
  Q_OBJECT

public:
  explicit DebugPageWgt(QWidget *parent = nullptr);
  ~DebugPageWgt() override;

  void onEnter(EPageModel) override;
  bool onLeave(EPageModel) override;

  bool save() override;
  void applyTheme(ThemeMode theme) override;
  bool confirmCloseWithCachedData();
  bool exportData(const QString &directory, QString *errorMessage = nullptr);
  int pointCount() const { return m_pointCount; }
  const QVector<PeakPo> &peakRanges() const { return m_peakVect; }
  bool setPeakRange(int index, int start, int end);
  void previewPeakRange(int index, int start, int end);

signals:
  void peakRangesChanged();
  void reagentCreated(EntityId id);

private:
  // —— 生命周期内私有流程 ——
  void loadConfig();
  void saveConfig();

  // —— UI 初始化 ——
  void initPeak();
  void initModel();
  void initFormula();

  // —— 计算/模型同步 ——
  struct FormulaCfg {
    FormulaType type = FormulaType::P1OverP2;
    PeakType p1 = PeakType::PT_T1;
    PeakType p2 = PeakType::PT_C;
    PeakType p3 = PeakType::PT_T2;
  };

  struct ComputedSignalRow {
    SignalAnalysis analysis;
    QVector<FormulaCalculation> formulas;
    QVector<double> resultCells;
  };

  struct RawScan {
    qint64 key = 0;
    std::vector<uint16_t> samples;
  };

  struct DeviceRawData {
    ClientInfo client;
    QVector<RawScan> rawSignals;
  };

  QVector<FormulaCfg> currentFormulaList() const; // 从表格读取当前公式
  QString formulaExpr(FormulaType t) const;       // 简洁标题

  QString peakShortName(PeakType p) const;
  QString formulaExprMapped(const FormulaCfg &fc) const;

  void ensureFormulaRowConstraints(); // 公式表：1~16行
  void updateFormulaRowActions();
  void syncModelsToFormula(); // 结果/统计与公式联动

  // Analyzer <-> UI 峰参数
  void setAnalyzerPeakInfo(); // 用 UI 峰参数刷新 analyzer
  bool decodeRawSignal(const QByteArray &data, uint32_t sampleCount,
                       std::vector<uint16_t> &rawSignal,
                       QString &errorMessage) const;
  bool computeSignalRow(const std::vector<uint16_t> &raw,
                        ComputedSignalRow &row,
                        QString *errorMessage = nullptr);
  void appendComputedRowToView(const ComputedSignalRow &row, qint64 key);
  MeasurementTableModel::Row tableRow(const ComputedSignalRow &row,
                                      qint64 key) const;
  void recomputeStatistics(); // 根据结果表刷新统计

  void applyPeakRangesToRawView();
  bool hasPeakRangeOutsidePointCount(int pointCount) const;
  void refreshDeviceCombo(const QString &preferredSerial = QString());
  void rebuildCurrentDeviceView();
  bool writeDeviceCsv(const QString &filePath, const DeviceRawData &deviceData,
                      QString *errorMessage = nullptr);

private slots:
  void onPeakItemChanged(QStandardItem *item);
  void onPointCountChanged(int pointCount);
  void updateSelection();
  void onSignalAcqReceivedFromDevice(QByteArray data, uint32_t sampleCount,
                                     bool compressed, QString serialNumber);

  // —— 交互 ——
  void on_btnTest_clicked();
  void on_cbbDevice_currentIndexChanged(int index);
  void on_cbbPeak_currentIndexChanged(int index);
  void on_btnCalcResult_clicked();
  void on_btnDelRows_clicked();
  void on_btnClearAll_clicked();
  void on_btnAddFormula_clicked();
  void on_btnEditFormula_clicked();
  void on_btnRmvFormula_clicked();
  void on_btnExport_clicked();
  void on_btnAsNewReagent_clicked();
  void on_cbbCalcType_currentIndexChanged(int index);
  void onFormulaItemChanged(QStandardItem *item);
  void onFormulaRowsChanged();

private:
  Ui::DebugPageWgt *ui = nullptr;

  // 峰值
  QVector<PeakPo> m_peakVect;
  QStandardItemModel *m_peakModel = nullptr;
  bool m_syncingPeakModel = false;
  QStandardItemModel *m_formulaModel = nullptr;
  SpinBoxDelegate *m_peakDelegate = nullptr;
  int m_pointCount = 600;

  // 表格模型
  MeasurementTableModel *m_measurementModel = nullptr;
  QStandardItemModel *m_statisModel = nullptr;

  bool m_loadingFormula = false; // 配置回灌时屏蔽公式联动

  // 数据处理
  SignalAnalyzer m_analyzer;
  QMap<QString, DeviceRawData> m_deviceDataBySerial;
  qint64 m_nextScanKey = 1;
  QString m_displayedSerial;
};

#endif // DEBUGPAGEWGT_H
