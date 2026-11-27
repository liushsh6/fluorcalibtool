#ifndef CALIBPAGEWGT_H
#define CALIBPAGEWGT_H
#include "database/calibfit/iface/PcModelAdapter.hpp"
#include "database/po/ItemPo.h"
#include "widgets/widget/IPageWidget.h"
#include <QStandardItemModel>
#include <QPointer>
#include <QVector>
namespace Ui {
class CalibPageWgt;
}
class QDialog;
class QFormLayout;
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
private slots:
  void onSwitchFitting();
  void on_cbbFittingAlgo_currentIndexChanged(int);
  void on_btnClear_clicked();
  void on_btnClearFP_clicked();
  void on_btnFitting_clicked();
  void on_btnResetSegments_clicked();
  void on_btnEditBreakpoints_clicked();
  void on_btnUndoSegments_clicked();
  void on_btnRedoSegments_clicked();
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
  void rebuildSegmentSelectors();
  void showGuideMenu(int index, double value, QPoint globalPos);
  void addSegmentGuide(double concentration);
  void removeSegmentGuide(int index);
  void rememberSegmentEdit();
  void updateSegmentHistoryActions();
  void closeSegmentEditor();
  struct SegmentEdit { QVector<double> knots; int degree; };
  QVector<SegmentEdit> m_segmentUndo, m_segmentRedo;
  bool m_segmentDragging = false;
  bool m_segmentDragRecorded = false;
  QPointer<QDialog> m_segmentEditor;
  QFormLayout *m_segmentEditorLayout = nullptr;
  void applySegmentHistory(QVector<SegmentEdit> &from, QVector<SegmentEdit> &to);
  void editSegmentCount(int count);
  void moveSegmentGuide(int index, double concentration);
  void segmentParametersChanged();
  void fitCurrentCurve(bool interactive);
  void showPendingSegmentResult(const QString &message);
  void updateSegmentQuality(const FittingPo *curve);
  void refreshVerification();
  void clearVerificationOutputs();
  calibfit::FittingAlgo selectedAlgorithm() const;
  bool isSegmented() const;
  void resetSegmentContext();
  std::vector<double> m_segmentXs;
  QVector<double> m_segmentKnots;
  EntityId m_segmentCurveId = 0;
  calibfit::FittingAlgo m_segmentAlgorithm = calibfit::FittingAlgo::Linear;
  int m_segmentDegree = 2;
  bool m_segmentReady = false;
  bool m_segmentPending = false;
  bool m_segmentUpdating = false;
  int m_verificationDirection = -1; // 0: forward, 1: inverse; -1: not chosen
  QString m_segmentMessage;
  void populateProfileList(EntityId selected = 0);
  void updateFittingRowActions();
  void refreshCoefficientEditor();
  void setCoefficientEditing(bool editing);
  void applyManualCoefficients();
  bool applyCoefficients(calibfit::FittingAlgo,
                         const calibfit::Coefficients &,
                         const QVector<double> &, QString *error);
  bool publish(ItemPo next, QString *error = nullptr);
  bool syncCalibrationPoints(bool showError = false, QString *error = nullptr,
                             QModelIndex *invalidCell = nullptr);
  bool finishEditing(bool leaving);
  void focusValidationError(const QString &path,
                            const QModelIndex &invalidCell = {});
  void refreshItem();
  void calculateVerification(bool inverse, bool interactive = true);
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
  EntityId m_currentCurveId = 0;
  bool m_lineRangeGuard = false;
  bool m_updating = false;
};
#endif
