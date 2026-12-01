#pragma once
#include "database/po/ItemPo.h"
#include "widgets/widget/IPageWidget.h"
#include <QStandardItemModel>
namespace Ui {
class ItemPageWgt;
}
class SubItemWgt;
class SpinBoxDelegate;
class ItemPageWgt : public IPageWidget {
  Q_OBJECT
public:
  explicit ItemPageWgt(QWidget *parent = nullptr);
  ~ItemPageWgt();
  void onEnter(EPageModel) override;
  bool onLeave(EPageModel) override;
  bool save() override;
  void giveUp() override;
  bool setPeakRange(int index, int start, int end);
signals:
  void peakRangesChanged();
private slots:
  void onPeakItemChanged(QStandardItem *item);
  void onSampTypeItemChanged(QStandardItem *item);
  void onCollectingPointsChanged(int pointCount);
  void on_cbbSubItemSize_currentIndexChanged(int index);
  void on_cbbPeakSize_currentIndexChanged(int index);
  void on_cbxIsTop_clicked(bool checked);
  void on_cbxIsBootom_clicked(bool checked);
  void on_btnAddSt_clicked();
  void on_btnMoveStUp_clicked();
  void on_btnMoveStDown_clicked();
  void on_btnDelSt_clicked();

private:
  void initUi();
  void initTable();
  void bindUiToItem();
  void reload(bool preservePeakEdits = false);
  void reloadSampleTypes(int selectedRow);
  void updateSampleRowActions();
  void moveSampleType(int offset);
  void refreshProjectTitles();
  bool publish(ItemPo next, bool reloadUi = false);
  bool flushEditors(QString *error, bool includePeaks = true);
  bool finishEditing(bool leaving);
  void focusInvalidInput();
  void removeOrphanReferences(ItemPo &document);
  Ui::ItemPageWgt *ui;
  QVector<SubItemWgt *> m_subItemWgtVect;
  QStandardItemModel *m_peakModel = nullptr;
  QStandardItemModel *m_sampTypeModel = nullptr;
  SpinBoxDelegate *m_peakDelegate = nullptr;
  bool m_loading = false;
  bool m_publishing = false;
  bool m_pendingText = false;
  bool m_pendingPeaks = false;
  bool m_unsavedSignalChanges = false;
  bool m_savedSignalChanges = false;
  QString m_invalidPath;
  const int m_peakMax = static_cast<int>(kMaxPeaks);
  const int m_sampTypeMax = 6;
};
