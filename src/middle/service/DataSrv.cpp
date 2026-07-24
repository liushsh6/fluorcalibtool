#include "DataSrv.h"

#include <QSqlError>
#include <QStringList>
#include <QVector>
#include <algorithm>

#include <QxOrm_Impl.h>

#include "database/po/FittingPo.h"
#include "database/po/RangePo.h"
#include "database/po/RawDataPo.h"
#include "database/po/SampTypePo.h"

// 构造函数保持不变
DataSrv::DataSrv(QObject *parent) : QObject{parent} {
  m_model = new ItemModel(this);
}

namespace {

// ------------------------------
//  公共小工具
// ------------------------------

// （仅用于“从数据库读出来后”按 id 找回真正的 SubItem/SampType）
// 这一段还是要的，因为 DB 那边本来就是按 id 存的
template <typename PtrVector>
auto findById(const PtrVector &vect, qint64 id) ->
    typename PtrVector::value_type {
  for (const auto &ptr : vect) {
    if (ptr && ptr->m_id == id) {
      return ptr;
    }
  }
  return typename PtrVector::value_type();
}

// key = "subIndex-sampIndex"
QString makeIndexKey(int subIndex, int sampIndex) {
  return QStringLiteral("%1-%2").arg(subIndex).arg(sampIndex);
}

// —— 下面这两个是关键：只按“指针在当前 item 里的位置”找 ——
// 不再用 m_id 做兜底，这样外部传进来的 m_id = -1 就不会全撞 0
int findSubItemIndexByPtr(const ItemPtr &item, const SubItemPtr &subItem) {
  if (item.isNull() || subItem.isNull())
    return -1;

  const auto &subs = item->m_subItemPtrVect;
  for (int idx = 0; idx < subs.size(); ++idx) {
    const auto &ptr = subs.at(idx);
    if (ptr.isNull())
      continue;
    if (ptr == subItem)
      return idx;
  }
  return -1;
}

int findSampTypeIndexByPtr(const ItemPtr &item, const SampTypePtr &sampType) {
  if (item.isNull() || sampType.isNull())
    return -1;

  const auto &sampTypes = item->m_sampTypePtrVect;
  for (int idx = 0; idx < sampTypes.size(); ++idx) {
    const auto &ptr = sampTypes.at(idx);
    if (ptr.isNull())
      continue;
    if (ptr == sampType)
      return idx;
  }
  return -1;
}

// 封装一段“把 fitting 按索引塞到 map 里，并把指针对齐到 owner 上”的逻辑
// 这样 itemPtr()、resetItemPtr()、loadFittings(...) 都能复用
bool attachFittingToItemByIndex(
    const ItemPtr &owner, const FittingPtr &fit,
    QMap<QString, FittingPtr> *outMap /*=nullptr*/) {
  if (owner.isNull() || fit.isNull())
    return false;
  if (fit->m_subItemPtr.isNull() || fit->m_sampTypePtr.isNull())
    return false;

  const int subIndex = findSubItemIndexByPtr(owner, fit->m_subItemPtr);
  const int sampIndex = findSampTypeIndexByPtr(owner, fit->m_sampTypePtr);
  if (subIndex < 0 || sampIndex < 0)
    return false;

  // 把 fitting 上挂的指针对齐成 owner 里的那一份，后面所有比较都是统一实例
  fit->m_subItemPtr = owner->m_subItemPtrVect.at(subIndex);
  fit->m_sampTypePtr = owner->m_sampTypePtrVect.at(sampIndex);

  if (outMap) {
    const QString key = makeIndexKey(subIndex, sampIndex);
    outMap->insert(key, fit);
  }

  return true;
}

// ------------------------------
//  从数据库拉定标：这里还是可以用 m_id
// 这是“数据库 → 内存”的那条链，不是你说的“我把 m_id = -1 再塞进来”的那条
// ------------------------------
QVector<FittingPtr> fetchCalibrationsForItem(const ItemPtr &item) {
  QVector<FittingPtr> result;
  if (item.isNull())
    return result;

  // 1. 先把这个 item 下面所有有 id 的子项目 id 列出来
  QList<qint64> subIds;
  subIds.reserve(item->m_subItemPtrVect.size());
  for (const auto &sub : item->m_subItemPtrVect) {
    if (sub && sub->m_id > 0)
      subIds.append(sub->m_id);
  }
  if (subIds.isEmpty())
    return result;

  // 2. 查所有属于这些子项目的定标
  QStringList idStrings;
  for (qint64 id : subIds)
    idStrings << QString::number(id);
  qx_query query(
      QString("WHERE d_fitting.sub_item_id IN (%1)").arg(idStrings.join(',')));

  qx::QxCollection<long, FittingPtr> records;
  QSqlError err = qx::dao::fetch_by_query_with_all_relation(query, records);
  if (err.isValid()) {
    LOG_WARN << "fetch fittings failed:" << err.text();
    return result;
  }

  // 3. 把子项目指针、样本类型指针重新对齐到“当前 item 里的那一份”
  for (auto it = records.begin(); it != records.end(); ++it) {
    const FittingPtr &fit = it->second;
    if (!fit)
      continue;

    LOG_DEBUG << "POINTSIZE" << fit->m_fittingPointVect.size();

    // 数据库里拿到的指针是“按 id”走的，这里还是要用 id 找回真正的对象
    if (fit->m_subItemPtr) {
      fit->m_subItemPtr =
          findById(item->m_subItemPtrVect, fit->m_subItemPtr->m_id);
    }

    if (fit->m_sampTypePtr) {
      fit->m_sampTypePtr =
          findById(item->m_sampTypePtrVect, fit->m_sampTypePtr->m_id);
    }

    result.append(fit);
  }

  // 4. 排一下，给后面的日志、调试一个稳定顺序
  //    这里仍然可以用 m_id，因为这条路径是“DB → 内存”，id 是真实的
  std::sort(
      result.begin(), result.end(),
      [](const FittingPtr &lhs, const FittingPtr &rhs) {
        auto lhsSub = lhs && lhs->m_subItemPtr ? lhs->m_subItemPtr->m_id : 0;
        auto rhsSub = rhs && rhs->m_subItemPtr ? rhs->m_subItemPtr->m_id : 0;
        if (lhsSub != rhsSub)
          return lhsSub < rhsSub;
        auto lhsSamp = lhs && lhs->m_sampTypePtr ? lhs->m_sampTypePtr->m_id : 0;
        auto rhsSamp = rhs && rhs->m_sampTypePtr ? rhs->m_sampTypePtr->m_id : 0;
        if (lhsSamp != rhsSamp)
          return lhsSamp < rhsSamp;
        auto lhsId = lhs ? lhs->m_id : 0;
        auto rhsId = rhs ? rhs->m_id : 0;
        return lhsId < rhsId;
      });

  return result;
}

} // namespace

// ==============================
//  DataSrv 成员函数
// ==============================

ItemModel *DataSrv::model() { return m_model; }

void DataSrv::setSelectRow(int row) {
  m_selectRow = row;
  m_fittingMap.clear();
  m_rawDataMap.clear();
  if (m_selectRow == -1) {
    m_itemPtr = nullptr;
    m_itemLoaded = false;
    return;
  }

  m_itemPtr = m_model->atRow(m_selectRow);
  m_itemLoaded = false;
}

ItemPtr DataSrv::itemPtr() {
  if (!m_itemPtr)
    return m_itemPtr;

  if (m_itemLoaded)
    return m_itemPtr;

  qx::QxSession session;

  /*
    试剂：
      峰值列表
      子项目列表
        区间列表
      样本类型列表
      定标数据列表
        点列表
  */

  // 先把子项目的区间补全
  for (auto subItem : m_itemPtr->m_subItemPtrVect) {
    if (subItem->m_rangePtrVect.size() == 0) {
      session += qx::dao::fetch_by_id_with_all_relation(subItem);
    }
  }

  if (session.isValid()) {
    session.commit();
  } else {
    session.rollback();
    LOG_DEBUG << session.lastError().text();
  }

  // 清掉旧的 fitting
  m_fittingMap.clear();

  // 从 DB 拉所有 fitting
  const auto fittings = fetchCalibrationsForItem(m_itemPtr);
  for (const auto &fit : fittings) {
    if (!attachFittingToItemByIndex(m_itemPtr, fit, &m_fittingMap)) {
      // 这里一般不会进来，除非 DB 里有脏数据或者 item 的子项目结构被改了
      LOG_WARN << "itemPtr(): cannot attach fitting to item by index";
    } else {
      // 日志里还是打印 key，方便你看是第几个
      // key 已经在 attachFittingToItemByIndex 里插了，这里不用再插
    }
  }

  m_itemLoaded = true;
  return m_itemPtr;
}

void DataSrv::resetItemPtr() {
  m_itemLoaded = false;
  ItemPtr itemPtr(new ItemPo);
  itemPtr->m_id = m_itemPtr->m_id;

  qx::QxSession session;
  session += qx::dao::fetch_by_id_with_all_relation(itemPtr);
  for (auto subItem : itemPtr->m_subItemPtrVect) {
    session += qx::dao::fetch_by_id_with_all_relation(subItem);
  }

  if (session.isValid()) {
    m_itemPtr = itemPtr;
    session.commit();
    LOG_DEBUG << "RESET OK";
  } else {
    session.rollback();
    LOG_DEBUG << session.lastError().text();
  }

  // 重新构建 fittingMap，同样按“内存索引”走
  m_fittingMap.clear();
  const auto fittings = fetchCalibrationsForItem(m_itemPtr);
  for (const auto &fit : fittings) {
    if (!attachFittingToItemByIndex(m_itemPtr, fit, &m_fittingMap)) {
      LOG_WARN << "resetItemPtr(): cannot attach fitting to item by index";
    }
  }
  m_rawDataMap.clear();

  m_itemLoaded = true;
  m_model->setRowItem(m_selectRow, m_itemPtr);
}

QMap<QString, FittingPtr> &DataSrv::fittingMap() { return m_fittingMap; }

const QMap<QString, FittingPtr> &DataSrv::fittingMap() const {
  return m_fittingMap;
}

FittingPtr DataSrv::fitting(const QString &key) const {
  return m_fittingMap.value(key);
}

QVector<FittingPtr> DataSrv::allFittings() const {
  QVector<FittingPtr> list;
  list.reserve(m_fittingMap.size());
  for (auto it = m_fittingMap.cbegin(); it != m_fittingMap.cend(); ++it)
    list.append(it.value());
  return list;
}

QVector<FittingPtr> DataSrv::fetchCalibrations(const ItemPtr &item) {
  return fetchCalibrationsForItem(item);
}

void DataSrv::clearFittingMap() { m_fittingMap.clear(); }

void DataSrv::loadFittings(const QVector<FittingPtr> &fittings,
                           const ItemPtr &referenceItem) {
  // 这里就是你说的“我把 m_id = -1，再按照索引位置创建”的那条路径
  // 所以我们只认 referenceItem / 当前 item 的内存顺序，不看 m_id
  ItemPtr owner = referenceItem.isNull() ? itemPtr() : referenceItem;
  if (owner.isNull()) {
    LOG_WARN << "loadFittings: owner item is null, abort";
    return;
  }

  m_fittingMap.clear();

  for (const auto &fit : fittings) {
    if (fit.isNull() || fit->m_subItemPtr.isNull() ||
        fit->m_sampTypePtr.isNull())
      continue;

    if (!attachFittingToItemByIndex(owner, fit, &m_fittingMap)) {
      // 这里不再打印 m_id，因为你已经把它统一成 -1 了，打印也没意义
      LOG_WARN << "loadFittings: cannot map fitting by pointer index, "
               << "subPtr="
               << static_cast<const void *>(fit->m_subItemPtr.data())
               << " sampPtr="
               << static_cast<const void *>(fit->m_sampTypePtr.data());
      continue;
    }

    // attachFittingToItemByIndex 已经插入了 key
    LOG_DEBUG << "LOAD FITTING (ownerPtr="
              << static_cast<const void *>(owner.data())
              << ") map size=" << m_fittingMap.size();
  }
}

QMap<QString, QVector<RawDataPtr>> &DataSrv::rawDataMap() {
  return m_rawDataMap;
}

const QMap<QString, QVector<RawDataPtr>> &DataSrv::rawDataMap() const {
  return m_rawDataMap;
}

QVector<RawDataPtr> DataSrv::rawData(const QString &key) const {
  return m_rawDataMap.value(key);
}

void DataSrv::clearRawDataMap() { m_rawDataMap.clear(); }
