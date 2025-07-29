#ifndef DATASRV_H
#define DATASRV_H

#include <QObject>

#include "Database/Po/PeakPo.h"
#include "Database/Po/SubItemPo.h"
#include "Middle/Model/ItemModel.h"
#include "Singleton.h"

class DataSrv : public QObject, public Singleton<DataSrv> {
  Q_OBJECT
  explicit DataSrv(QObject* parent = nullptr);
  friend class Singleton<DataSrv>;

 public:
  ItemModel* model();
  void setSelectRow(int row);
  int selectRow() { return m_selectRow; }

  ItemPtr itemPtr();
  void resetItemPtr();

 private:
  ItemPtr m_itemPtr;
  ItemModel* m_model;

  int m_selectRow = -1;
};

#endif  // DATASRV_H
