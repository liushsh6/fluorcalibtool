#ifndef DEBUGPAGEWGT_H
#define DEBUGPAGEWGT_H

#include <QChartGlobal>
#include <QItemSelection>
#include <QStandardItemModel>
#include <QWidget>
#include <cstdint>

#include "Database/Po/PeakPo.h"
#include "Database/calibfit/Fluor/SignalAnalyzer.h"
#include "Public/NetWork/DeviceServer.h"
#include "Widgets/Widget/IPageWidget.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

namespace Ui {
class DebugPageWgt;
}

class DebugPageWgt : public IPageWidget {
  Q_OBJECT

public:
  explicit DebugPageWgt(QWidget *parent = nullptr);
  ~DebugPageWgt() override;

  void onEnter(EPageModel) override;
  bool onLeave(EPageModel) override;

  void save() override;
  void applyTheme(ThemeMode theme) override;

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
    PeakType p1 = PeakType::PT_X1;
    PeakType p2 = PeakType::PT_X2;
    PeakType p3 = PeakType::PT_X3;
  };

  QVector<FormulaCfg> currentFormulaList() const; // 从表格读取当前公式
  QString formulaExpr(FormulaType t) const;       // 简洁标题

  QString peakShortName(PeakType p) const;
  QString formulaExprMapped(const FormulaCfg &fc) const;

  void ensureFormulaRowConstraints(); // 公式表：1~16行
  void syncModelsToFormula();         // 结果/统计与公式联动

  // Analyzer <-> UI 峰参数
  void setAnalyzerPeakInfo(); // 用 UI 峰参数刷新 analyzer
  QList<QStandardItem *> computeOneRow(const std::vector<uint16_t> &raw);
  void recomputeAllResults(); // 用缓存的原始信号整体重算
  void recomputeStatistics(); // 根据结果表刷新统计

  void applyPeakRangesToRawView();
  void updateResultHeaderLabel(int row, const QString &label,
                               bool adjustColumnWidth = false);

private slots:
  // —— 交互 ——
  void onPeakItemChanged(QStandardItem *item);
  void onSelectModel(const QItemSelection &selected,
                     const QItemSelection &deselected);
  void onSignalAcqReceived(QByteArray data, uint32_t sampleCount,
                           bool compressed);
  void onDeviceError(DeviceServer::DeviceError err);

  void on_btnTest_clicked();
  void on_cbbPeak_currentIndexChanged(int index);
  void on_btnCalcResult_clicked();
  void on_btnDelRows_clicked();
  void on_btnClearAll_clicked();
  void on_btnAddFormula_clicked();
  void on_btnRmvFormula_clicked();
  void on_btnExport_clicked();
  void on_cbbCalcType_currentIndexChanged(int index);
  void on_cbxIsRemove_stateChanged(int);
  void onFormulaItemChanged(QStandardItem *item);
  void onFormulaRowsChanged();

private:
  void rebuildRawViewAndChartByRemoveBL(bool removeBL);

private:
  Ui::DebugPageWgt *ui = nullptr;

  // 峰值
  PeakPtrVect m_peakVect;
  PeakPtrVect m_delPeakVect;
  QStandardItemModel *m_peakModel = nullptr;
  QStandardItemModel *m_formulaModel = nullptr;

  // 表格模型
  QStandardItemModel *m_dataModel = nullptr;
  QStandardItemModel *m_resultModel = nullptr;
  QStandardItemModel *m_statisModel = nullptr;

  bool m_loadingFormula = false; // 配置回灌时屏蔽公式联动

  // 数据处理
  int m_runTimes = 0;
  SignalAnalyzer m_analyzer;
  QVector<std::vector<uint16_t>> m_allRawSignals; // 原始信号缓存，用于重算
  QVector<QPair<std::vector<uint16_t>, std::vector<double>>>
      m_rawDataVect; // 兼容原有导出
};

#endif // DEBUGPAGEWGT_H
