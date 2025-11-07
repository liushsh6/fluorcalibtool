#ifndef CALIBPAGEWGT_H
#define CALIBPAGEWGT_H

#include <QChartGlobal>
#include <QChartView>
#include <QMap>
#include <QStandardItemModel>
#include <QString>
#include <QTableView>
#include <QTcpSocket>
#include <QVector>
#include <QWidget>

#include "Database/Po/FittingPo.h"
#include "Database/Po/SubItemPo.h"
#include "Database/calibfit/iface/ModelAdapters.hpp"
#include "NetWork/Frame/InstrDef.h"
#include "Widgets/Widget/CurveChartView.h"
#include "Widgets/Widget/IPageWidget.h"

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
  FittingPtr currentFittingPtr();
  int findAlgoIndex(calibfit::FittingAlgo algo) const;
  void syncLineRangeControls(const FittingPtr &fitPtr);
  void handleLineRangeEdit(bool fromMin);

  // 新增：公共方法减少代码重复
  void populateSubItemList(const ItemPtr &ptr, int defaultRow = 0);
  void populateSampTypeList(const ItemPtr &ptr, int defaultRow = 0);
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

  ThemeMode m_themeMode{ThemeMode::VsDark};
  bool m_lineRangeGuard = false;
};

#endif // CALIBPAGEWGT_H
