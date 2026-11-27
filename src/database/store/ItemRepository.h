#pragma once
#include "database/po/ItemPo.h"
#include <QHash>
#include <QSqlDatabase>
using IdMap = QHash<EntityId, EntityId>;
struct SaveResult {
  ItemPo
      document; // 成功提交后的完整试剂值图，包含回填的持久 ID 和重映射后的引用。
  // 本次保存分配的临时负 ID -> 持久正 ID，仅包含试剂、子项目、样本配置、曲线、范围方案和测量记录。
  // 峰、曲线内定标点、方案内区间和绑定记录的 ID 直接回填 document，不单独加入此映射。
  IdMap assignedIds;
};
struct ItemSummary {
  EntityId id = 0; // 试剂主键，对应 t_item.id，用于加载、删除及列表定位。
  DeviceType deviceType =
      DeviceType::DT_Fluor; // 适用机型：0 免疫荧光，1 免疫荧光宠物。
  QString batchNumber;      // 试剂批号，对应 t_item.batch_number。
  QString name;             // 试剂名称，对应 t_item.name。
  QString code;             // 试剂代号，对应 t_item.code。
  QDate expiration;         // 试剂有效期，对应 SQLite expiration 日期列。
  int collectingPoints =
      0; // 每次采集的波形采样点数，对应 t_item.collecting_points，单位为点。
};
class ItemRepository {
public:
  ItemRepository();
  explicit ItemRepository(QSqlDatabase database);
  static ItemRepository &instance();
  bool exportProject(EntityId id, const QString &path, QString *error = nullptr) const;
  static bool importProject(const QString &path, ItemPo &out, QString *error = nullptr);
  bool backupDatabase(const QString &path, QString *error = nullptr) const;
  bool restoreDatabase(const QString &path, QString *error = nullptr);
  bool load(EntityId itemId, ItemPo &out, QString *error = nullptr) const;
  bool save(const ItemPo &base, const ItemPo &working, SaveResult &out,
            QString *error = nullptr);
  bool remove(EntityId itemId, QString *error = nullptr);
  bool readWaveform(EntityId recordId, QByteArray &out,
                    QString *error = nullptr) const;
  QVector<ItemSummary> summaries(int offset, int limit,
                                 QString *error = nullptr) const;
  qint64 count(QString *error = nullptr) const;
  bool exists(const QString &code, const QString &name, const QString &batch,
              EntityId except = 0, QString *error = nullptr) const;
  bool findDuplicate(const QString &code, const QString &name,
                     const QString &batch, EntityId &itemId,
                     QString *error = nullptr) const;

private:
  QSqlDatabase database; // 仓储读写和事务使用的数据库连接句柄。
};
