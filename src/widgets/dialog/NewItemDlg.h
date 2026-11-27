#ifndef NEWITEMDLG_H
#define NEWITEMDLG_H

#include <QDialog>
#include <QWindow>
#include <optional>

#include "database/po/ItemPo.h"

namespace Ui {
class NewItemDlg;
}

class NewItemDlg : public QDialog {
  Q_OBJECT

public:
  explicit NewItemDlg(QWidget *parent = nullptr);
  ~NewItemDlg();

  ItemPo document(int subItemCount = 1) const;
  void setFixedCollectingPoints(int pointCount);
  void setImportedItem(const ItemPo &item);
  void setGuideText(const QString &text);

private slots:
  void on_btnOk_clicked();

  void on_btnCancel_clicked();

private:
  Ui::NewItemDlg *ui;
  std::optional<ItemPo> m_imported;
};

#endif // NEWITEMDLG_H
