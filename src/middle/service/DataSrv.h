#ifndef DATASRV_H
#define DATASRV_H

#include <QMap>
#include <QObject>
#include <QVector>

#include "database/po/FittingPo.h"
#include "database/po/PeakPo.h"
#include "database/po/RawDataPo.h"
#include "database/po/SubItemPo.h"
#include "middle/model/ItemModel.h"
#include "Singleton.h"

class DataSrv : public QObject, public Singleton<DataSrv> {
  Q_OBJECT
  explicit DataSrv(QObject *parent = nullptr);
  friend class Singleton<DataSrv>;

public:
  ItemModel *model();
  void setSelectRow(int row);
  int selectRow() { return m_selectRow; }

  ItemPtr itemPtr();
  void resetItemPtr();

  QMap<QString, FittingPtr> &fittingMap();
  const QMap<QString, FittingPtr> &fittingMap() const;
  FittingPtr fitting(const QString &key) const;
  QVector<FittingPtr> allFittings() const;
  static QVector<FittingPtr> fetchCalibrations(const ItemPtr &item);
  void clearFittingMap();
  void loadFittings(const QVector<FittingPtr> &fittings,
                    const ItemPtr &referenceItem = ItemPtr());

  QMap<QString, QVector<RawDataPtr>> &rawDataMap();
  const QMap<QString, QVector<RawDataPtr>> &rawDataMap() const;
  QVector<RawDataPtr> rawData(const QString &key) const;
  void clearRawDataMap();

private:
  ItemPtr m_itemPtr;
  ItemModel *m_model;

  int m_selectRow = -1;
  bool m_itemLoaded = false;
  QMap<QString, FittingPtr> m_fittingMap;
  QMap<QString, QVector<RawDataPtr>> m_rawDataMap;
};

#endif // DATASRV_H
