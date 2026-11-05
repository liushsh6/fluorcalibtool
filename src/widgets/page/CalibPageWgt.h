#ifndef CALIBPAGEWGT_H
#define CALIBPAGEWGT_H

#include <QChartGlobal>
#include <QChartView>
#include <QMap>
#include <QStandardItemModel>
#include <QString>
#include <QTableView>
#include <QVector>
#include <QWidget>

#include "database/po/FittingPo.h"
#include "database/po/BindingPo.h"
#include "database/po/RangeProfilePo.h"
#include "database/po/SubItemPo.h"
#include "database/calibfit/iface/PcModelAdapter.hpp"
#include "widgets/widget/CurveChartView.h"
#include "widgets/widget/IPageWidget.h"

#include <memory>
QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE
namespace Ui {
class CalibPageWgt;
}

class CalibPageWgt : public IPageWidget {
  Q_OBJECT

public:
  explicit CalibPageWgt(QWidget *parent = nullptr);
  ~CalibPageWgt();

  void onEnter(EPageModel) override;
  void onEnter(EPageModel, QVariant var) override;
  bool onLeave(EPageModel next) override;

  void save() override;
  void giveUp() override;
  void applyTheme(ThemeMode theme) override;

private slots:
  void onSwitchFitting();

  void on_cbbFittingAlgo_currentIndexChanged(int index);

  void on_btnClear_clicked();

  void on_btnClearFP_clicked();

  void on_btnFitting_clicked();
  void on_btnSegmentConfig_clicked();
  void on_btnNewFitting_clicked();
  void on_btnRenameFitting_clicked();
  void on_btnRemoveFitting_clicked();
  void on_btnCalibrationConfig_clicked();

  void on_btnCalcX_clicked();

  void on_btnCalcY_clicked();

  void on_btnAutoSort_clicked();

private:
  void initUi();
  void initModel();
  void initAlgo(DeviceType dev);

  void displayFittingPointData(const FittingPtr &fitPtr);
  void displayFittingResult(const FittingPtr &fitPtr);
  void resetDeviationTables();
  void refreshFittingResultForAlgo(calibfit::FittingAlgo algo);
  void syncCalibTableToFitting(FittingPtr fitPtr, QString fitKey);

  std::shared_ptr<calibfit::PcModelAdapter> currentFitModel();
  FittingPtr currentFittingPtr() const;
  int findAlgoIndex(calibfit::FittingAlgo algo) const;
  void syncLineRangeControls(const FittingPtr &fitPtr);
  void handleLineRangeEdit(bool fromMin);
  void updateSegmentControls();
  bool matchesFittedCalibrators(const FittingPtr &) const;
  QVector<double> storedBreakpoints(const FittingPtr &) const;
  unsigned currentPolynomialDegree(const QString &key) const;
  unsigned storedPolynomialDegree(const FittingPtr &) const;
  std::vector<double> currentSegmentBreakpoints(const QString &, const std::vector<double> &) const;

  // 新增：公共方法减少代码重复
  void populateProfileList(const ItemPtr &ptr, int defaultRow = 0);
  void updateFittingRowActions();
  void updateFormulaPixmap(QString currentFormulaIcon);
  void updateParameterPalette();

private:
  struct AlgoOption {
    calibfit::FittingAlgo algo;
    QString iconName;
  };

  Ui::CalibPageWgt *ui;

  QStandardItemModel *m_calibModel;  // 定标输入
  QStandardItemModel *m_verifyModel; // 验证反算

  QStandardItemModel *m_solubilityModel; // 浓度偏差
  QStandardItemModel *m_reactivityModel; // 反应度偏差

  QVector<AlgoOption> m_algoOptions;
  QMap<QString, FittPointPtrVect> m_removedPoints;
  FittingPtrVect m_deletedFittings;
  BindingPtrVect m_deletedBindings;
  RangeProfilePtrVect m_deletedRangeProfiles;
  RangePtrVect m_deletedRanges;
  struct SegmentFitConfig {
    QVector<double> breakpoints;
    unsigned degree = 2;
  };
  QMap<QString, SegmentFitConfig> m_segmentConfigs;

  ThemeMode m_themeMode{ThemeMode::VsDark};
  bool m_lineRangeGuard = false;
};

#endif // CALIBPAGEWGT_H
