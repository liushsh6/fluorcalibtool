#ifndef ITEMPAGEWGT_H
#define ITEMPAGEWGT_H

#include <QStandardItemModel>
#include <QString>
#include <QWidget>

#include "database/po/ItemPo.h"
#include "database/po/SubItemPo.h"
#include "widgets/widget/IPageWidget.h"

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
  bool onLeave(EPageModel next) override;

  void save() override;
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

  void on_btnDelSt_clicked();
  void on_btnBindings_clicked();

private:
  void initUi();
  void initTable();

  void bindUiToItem();
  void loadItemToUi(const ItemPtr &p);
  void loadPeakModel(const ItemPtr &ptr);
  void loadSpTyModel(const ItemPtr &ptr);

  void adjustPeakCount(int newCount);
  void refreshProjectTitles();
  void adjustSubItemCount(int newCount);

  bool doSave();
  void pruneBindings();
  enum class ValidationResult {
    Valid,
    ContinueEdit,
    DiscardChanges,
  };
  ValidationResult ensureValidOrPrompt();
  QString firstInvalidMessage() const;
  bool hasDuplicateSampType() const;
  bool hasInvalidPeakRange() const;
  bool hasPeakRangeOutsidePointCount(int pointCount) const;
  bool hasSampItemName() const;
  bool hasInvalidItemRange() const;

private:
  Ui::ItemPageWgt *ui;
  QVector<SubItemWgt *> m_subItemWgtVect;

  QStandardItemModel *m_peakModel = nullptr;
  bool m_syncingPeakModel = false;
  QStandardItemModel *m_sampTypeModel = nullptr;
  SpinBoxDelegate *m_peakDelegate = nullptr;

  PeakPtrVect m_delPeakVect;
  SubItemPtrVect m_delSubItemVect;
  SampTypePtrVect m_delSampTypeVect;
  CalibrationBindingPtrVect m_delBindingVect;
  RangePtrVect m_delBindingRangeVect;

  // 删除检测项目&样本类型时，删除内存中的拟合项
  // FittingPtrVect m_delFittingPtrVect;

  const int m_peakMax = static_cast<int>(kMaxPeaks);
  const int m_sampTypeMax = 6;
};

#endif // ITEMPAGEWGT_H
