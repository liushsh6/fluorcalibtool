#ifndef CALIBPAGEWGT_H
#define CALIBPAGEWGT_H
#include "database/calibfit/iface/PcModelAdapter.hpp"
#include "database/po/ItemPo.h"
#include "widgets/widget/IPageWidget.h"
#include <QStandardItemModel>
#include <QVector>
namespace Ui {
class CalibPageWgt;
}
class CalibPageWgt : public IPageWidget {
  Q_OBJECT
public:
  explicit CalibPageWgt(QWidget *parent = nullptr);
  ~CalibPageWgt();
  void onEnter(EPageModel) override;
  bool onLeave(EPageModel) override;
  bool save() override;
  void giveUp() override;
  void applyTheme(ThemeMode) override;
  bool importSolutionResponses(int curveRow, const QVector<double> &responses);
protected:
  bool eventFilter(QObject *, QEvent *) override;

private slots:
  void onSwitchFitting();
  void on_cbbFittingAlgo_currentIndexChanged(int);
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
  void initAlgo(DeviceType);
  void displayFittingPointData(const FittingPo *);
  void displayFittingResult(const FittingPo *);
  void resetDeviationTables();
  void refreshFittingResultForAlgo(calibfit::FittingAlgo);
  std::shared_ptr<calibfit::PcModelAdapter> currentFitModel();
  const FittingPo *currentCurve() const;
  int findAlgoIndex(calibfit::FittingAlgo) const;
  void syncLineRangeControls(const FittingPo *);
  void handleLineRangeEdit(bool);
  void updateSegmentControls();
  std::vector<double>
  currentSegmentBreakpoints(const std::vector<double> &) const;
  void populateProfileList(EntityId selected = 0);
  void updateFittingRowActions();
  void updateFormulaPixmap(QString);
  void updateParameterPalette();
  bool publish(ItemPo next, QString *error = nullptr);
  bool syncCalibrationPoints(bool showError = false, QString *error = nullptr,
                             QModelIndex *invalidCell = nullptr);
  bool finishEditing(bool leaving);
  void focusValidationError(const QString &path,
                            const QModelIndex &invalidCell = {});
  void refreshItem();
  void calculateVerification(bool inverse);
  void resetVerificationFactor();
  EntityId m_verificationItemId = 0;
  struct AlgoOption {
    calibfit::FittingAlgo algo;
    QString iconName;
  };
  Ui::CalibPageWgt *ui;
  QStandardItemModel *m_calibModel = nullptr;
  QStandardItemModel *m_verifyModel = nullptr;
  QStandardItemModel *m_solubilityModel = nullptr;
  QStandardItemModel *m_reactivityModel = nullptr;
  QVector<AlgoOption> m_algoOptions;
  QString m_formulaIcon;
  EntityId m_currentCurveId = 0;
  ThemeMode m_themeMode{ThemeMode::VsDark};
  bool m_lineRangeGuard = false;
  bool m_updating = false;
};
#endif
