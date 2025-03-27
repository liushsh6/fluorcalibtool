#ifndef EDITPAGEWGT_H
#define EDITPAGEWGT_H

#include <QButtonGroup>
#include <QChartGlobal>
#include <QGraphicsScene>
#include <QMap>
#include <QStandardItemModel>
#include <QWidget>

#include "Database/Po/PeakValuePo.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

namespace Ui {
class EditPageWgt;
}

class EditPageWgt : public QWidget {
  Q_OBJECT

 public:
  explicit EditPageWgt(QWidget *parent = nullptr);
  ~EditPageWgt();

  void showEvent(QShowEvent *e) override;

 private slots:
  void onCardTypeBtnClicked(QAbstractButton *btn, bool checked);

  void on_cbxIsTop_toggled(bool checked);

  void on_cbxIsBootom_toggled(bool checked);

  void on_cbbPeakType_currentIndexChanged(int index);

  void on_btnSave_clicked();

 private:
  Ui::EditPageWgt *ui;
  QGraphicsScene *m_scene;

  QButtonGroup *m_cardTypeBtns;
  QStandardItemModel *m_peakModel;

  QMap<PeakValuePo::PeakType, QString> m_peakTypeToStr;
};

#endif  // EDITPAGEWGT_H
