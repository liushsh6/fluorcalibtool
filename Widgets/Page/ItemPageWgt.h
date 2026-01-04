#ifndef ITEMPAGEWGT_H
#define ITEMPAGEWGT_H

#include <QStandardItemModel>
#include <QString>
#include <QWidget>

#include "Database/Po/ItemPo.h"
#include "Widgets/Widget/IPageWidget.h"

namespace Ui {
class ItemPageWgt;
}

class SubItemWgt;
class ItemPageWgt : public IPageWidget {
  Q_OBJECT

public:
  explicit ItemPageWgt(QWidget *parent = nullptr);
  ~ItemPageWgt();

  void onEnter(EPageModel) override;
  bool onLeave(EPageModel next) override;

  void save() override;
  void giveUp() override;

private slots:
  void onPeakItemChanged(QStandardItem *item);
  void onSampTypeItemChanged(QStandardItem *item);

  void on_cbbSubItemSize_currentIndexChanged(int index);

  void on_cbbPeakSize_currentIndexChanged(int index);

  void on_cbxIsTop_clicked(bool checked);

  void on_cbxIsBootom_clicked(bool checked);

  void on_btnAddSt_clicked();

  void on_btnDelSt_clicked();

private:
  void initUi();
  void initTable();

  void bindUiToItem();
  void loadItemToUi(const ItemPtr &p);
  void loadPeakModel(const ItemPtr &ptr);
  void loadSpTyModel(const ItemPtr &ptr);

  void adjustPeakCount(int newCount);
  void adjustSubItemCount(int newCount);

  void doSave();
  enum class ValidationResult {
    Valid,
    ContinueEdit,
    DiscardChanges,
  };
  ValidationResult ensureValidOrPrompt();
  QString firstInvalidMessage() const;
  bool hasDuplicateSampType() const;
  bool hasInvalidPeakRange() const;
  bool hasSampItemName() const;
  bool hasInvalidItemRange() const;

private:
  Ui::ItemPageWgt *ui;
  QVector<SubItemWgt *> m_subItemWgtVect;

  QStandardItemModel *m_peakModel = nullptr;
  QStandardItemModel *m_sampTypeModel = nullptr;

  PeakPtrVect m_delPeakVect;
  SubItemPtrVect m_delSubItemVect;
  SampTypePtrVect m_delSampTypeVect;

  // 删除子项目&样本类型时，删除内存中的拟合项
  // FittingPtrVect m_delFittingPtrVect;

  const int m_peakMax = 6;
  const int m_sampTypeMax = 6;
};

#endif // ITEMPAGEWGT_H
