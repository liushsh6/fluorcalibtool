#pragma once
#include "BindingPo.h"
#include "FittingPo.h"
#include "PeakPo.h"
#include "RangeProfilePo.h"
#include "RawDataPo.h"
#include "SampTypePo.h"
#include "SubItemPo.h"
#include "database/calibfit/fluor/PoDef.h"
#include <QDate>
#include <QString>
#include <QVector>
#include <QxOrm.h>

// 试剂项目
struct ItemPo {
  // 基本参数
  qint64 id = 0;                                       /** 主键 **/
  QString code{};                                      /** 项目代号 **/
  QString name{};                                      /** 项目名称 **/
  QString batchNumber{};                               /** 批次号 **/
  QDate expiration = QDate::currentDate().addYears(1); /** 过期时间 **/
  qint64 deviceType = qint64(DeviceType::DT_Fluor);    /** 适用机型 **/
  qint64 serialNumber{};                               /** 试剂序列 **/
  qint64 collectingPoints = 1000;                      /** 采集点数 **/

  // 测试参数
  bool isRemoveBase = true;                       /** 是否去除本底 **/
  qint64 incubationTime = 100;                    /** 孵育时间 **/
  qint64 peakAlgor = qint64(PeakAlgor::PCM_HighestPeakArea); /** 峰值算法 **/
  bool isToTop{};                                 /** 是否判断冲顶 **/
  qint64 topThreshold = 60000;                    /** 冲顶阈值 **/
  qint64 topPeakType{};                           /** 冲顶峰值类别 **/
  bool isToBottom{};                              /** 是否判断加样 **/
  qint64 bottomThreshold = 100;                   /** 加样阈值 **/
  qint64 bottomPeakType{};                        /** 加样峰值类别 **/

  // 关联参数
  QVector<SubItemPo> subItems{};           /** 检测项目列表 **/
  QVector<SampTypePo> sampleTypes{};       /** 样本类型列表 **/
  QVector<PeakPo> peaks{};                 /** 峰值列表 **/
  QVector<FittingPo> curves{};             /** 独立拟合曲线库 **/
  QVector<RangeProfilePo> rangeProfiles{}; /** 共享参考范围配置库 **/
  QVector<BindingPo> bindings{};           /** 项目与样本类型绑定 **/
  QVector<RawDataPo> measurements{};       /** 原始扫描记录 **/
};

QX_REGISTER_PRIMARY_KEY(ItemPo, qint64)
QX_REGISTER_HPP(ItemPo, qx::trait::no_base_class_defined, 0)
// Declare the mapping before another translation unit instantiates QxClass.
QX_REGISTER_CLASS_MAPPING_FCT_HPP(, ItemPo)
QX_REGISTER_SERIALIZE_QDATASTREAM_HPP(, ItemPo)

// 编辑会话共用的实体身份及值操作；不再另设 Document 数据结构。
using EntityId = qint64;
class TemporaryIdAllocator {
public:
  TemporaryIdAllocator() = default;
  explicit TemporaryIdAllocator(const ItemPo &item);
  EntityId next();

private:
  EntityId nextId = -1; /** 下一个临时 ID **/
};
ItemPo makeDefaultItemPo();
void normalizeEmptyBindings(ItemPo &item);

template <typename T> T *findEntityById(QVector<T> &entities, EntityId id) {
  if (!id)
    return nullptr;
  for (auto &entity : entities)
    if (entity.id == id)
      return &entity;
  return nullptr;
}
template <typename T>
const T *findEntityById(const QVector<T> &entities, EntityId id) {
  if (!id)
    return nullptr;
  for (const auto &entity : entities)
    if (entity.id == id)
      return &entity;
  return nullptr;
}
#define ITEM_VALUE_EQUALITY(Type)                                              \
  bool operator==(const Type &a, const Type &b);                               \
  inline bool operator!=(const Type &a, const Type &b) { return !(a == b); }
ITEM_VALUE_EQUALITY(SubItemPo)
ITEM_VALUE_EQUALITY(SampTypePo)
ITEM_VALUE_EQUALITY(PeakPo)
ITEM_VALUE_EQUALITY(FittPointPo)
ITEM_VALUE_EQUALITY(FittingPo)
ITEM_VALUE_EQUALITY(RangePo)
ITEM_VALUE_EQUALITY(RangeProfilePo)
ITEM_VALUE_EQUALITY(BindingPo)
ITEM_VALUE_EQUALITY(RawDataPo)
ITEM_VALUE_EQUALITY(ItemPo)
#undef ITEM_VALUE_EQUALITY
