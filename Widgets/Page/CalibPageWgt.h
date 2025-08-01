#ifndef CALIBPAGEWGT_H
#define CALIBPAGEWGT_H

#include <QChartGlobal>
#include <QChartView>
#include <QStandardItemModel>
#include <QTableView>
#include <QTcpSocket>
#include <QWidget>

#include "Database/Po/FittingPo.h"
#include "Database/Po/SubItemPo.h"
#include "NetWork/Frame/InstrDef.h"
#include "Public/Algorithm/Fitting/Interface/FitModel.h"
#include "Widgets/Widget/CurveChartView.h"
#include "Widgets/Widget/IPageWidget.h"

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
  bool onLeave(EPageModel next) override;

  void save() override;
  void giveUp() override;

 private slots:
  void onSwitchFitting();

  void on_cbbFittingAlgo_currentIndexChanged(int index);

  void on_btnClear_clicked();

  void on_btnClearFP_clicked();

  void on_btnFitting_clicked();

  void on_btnCalcX_clicked();

  void on_btnCalcY_clicked();

 private:
  void initUi();
  void initModel();

  QSharedPointer<calib::FitModel> currentFitModel();
  QString fittingIndex(int si = -1, int st = -1);

 private:
  Ui::CalibPageWgt *ui;

  QStandardItemModel *m_calibModel;
  QStandardItemModel *m_verifyModel;

  QMap<QString, FittingPtr> m_fittingMap;
};

#endif  // CALIBPAGEWGT_H
