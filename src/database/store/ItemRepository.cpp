#include "ItemRepository.h"
#include "database/calibfit/codec/ModelCodec.hpp"
#include "database/calibfit/core/Limits.hpp"
#include "database/item/ItemValidation.h"
#include "database/po/ItemPo.h"
#include <QDataStream>
#include <QDebug>
#include <QSqlQuery>
#include <QSet>
#include <QxOrm_Impl.h>
#include <algorithm>

namespace {
bool fail(QString *error, const QString &text) {
  if (error)
    *error = text;
  return false;
}
bool checked(const QSqlError &error, QString *reason) {
  return !error.isValid() || fail(reason, error.text());
}
bool run(QSqlDatabase &db, const QString &sql, const QVariantList &args,
         QString *error) {
  QSqlQuery query(db);
  if (!query.prepare(sql))
    return fail(error, query.lastError().text());
  for (const auto &arg : args)
    query.addBindValue(arg);
  return query.exec() || fail(error, query.lastError().text());
}
template <class Po>
bool persist(Po &row, bool fresh, QSqlDatabase &db, QString *error) {
  if (fresh)
    row.id = 0;
  return checked(fresh ? qx::dao::insert(row, &db) : qx::dao::update(row, &db),
                 error);
}
// Relation JOINs do not promise child order. V2 documents use insertion order
// (the persisted primary key) for every entity and nested value collection.
template <class Po> void orderById(QVector<Po> &values) {
  std::sort(values.begin(), values.end(),
            [](const Po &a, const Po &b) { return a.id < b.id; });
}
QByteArray encodeCoefficients(const FittingPo &curve) {
  if (!curve.coefficients)
    return {};
  std::uint8_t buffer[calibfit::Limits::max_proto_bytes];
  std::size_t written = 0;
  if (!calibfit::codec::encode(*curve.coefficients, buffer, sizeof(buffer),
                               &written))
    return {};
  return QByteArray(reinterpret_cast<const char *>(buffer), int(written));
}
QByteArray encodeKnots(const QVector<double> &values) {
  QByteArray data;
  QDataStream stream(&data, QIODevice::WriteOnly);
  stream.setVersion(QDataStream::Qt_5_15);
  stream << values;
  return data;
}
QVector<double> decodeKnots(const QByteArray &data) {
  QVector<double> values;
  QDataStream stream(data);
  stream.setVersion(QDataStream::Qt_5_15);
  if (!data.isEmpty())
    stream >> values;
  return values;
}
template <class T> bool contains(const QVector<T> &values, EntityId id) {
  return findEntityById(values, id) != nullptr;
}
template <class T, class Delete>
bool removed(const QVector<T> &before, const QVector<T> &after, Delete remove) {
  for (const auto &entity : before)
    if (entity.id > 0 && !contains(after, entity.id) && !remove(entity.id))
      return false;
  return true;
}
template <class T>
bool checkOwnership(QSqlDatabase &db, const QString &table, EntityId owner,
                    const QVector<T> &before, const QVector<T> &after,
                    QString *error) {
  for (const auto &entity : before) {
    if (entity.id <= 0)
      continue;
    QSqlQuery query(db);
    query.prepare("SELECT 1 FROM " + table + " WHERE id=? AND item_id=?");
    query.addBindValue(entity.id);
    query.addBindValue(owner);
    if (!query.exec())
      return fail(error, query.lastError().text());
    if (!query.next())
      return fail(error, QStringLiteral("原快照实体不属于当前试剂：%1/%2。")
                             .arg(table)
                             .arg(entity.id));
  }
  for (const auto &entity : after)
    if (entity.id > 0 && !contains(before, entity.id))
      return fail(error, QStringLiteral("工作副本不能引入已有实体：%1/%2。")
                             .arg(table)
                             .arg(entity.id));
  return true;
}
EntityId mapped(EntityId id, const IdMap &map) {
  return id < 0 ? map.value(id, 0) : id;
}

// Synchronize rows owned by exactly one parent. Existing row IDs must come from
// the loaded base snapshot and still belong to that parent in SQLite.
// Skip unchanged rows; retain database-generated IDs after insert. The caller
// owns the surrounding transaction and normalizes the parent field via prepare().
template <class Row, class Prepare>
bool syncOwnedRows(QSqlDatabase &db, const QString &table,
                   const QString &ownerColumn, EntityId owner,
                   const QVector<Row> &before, QVector<Row> &after,
                   Prepare prepare, QString *error) {
  QSet<EntityId> seen;
  for (const auto &row : before) {
    // Retained IDs must still resolve to their original parent. Removed rows
    // are deleted below with both their row ID and owner in the predicate.
    if (row.id <= 0 || !findEntityById(after, row.id))
      continue;
    QSqlQuery query(db);
    if (!query.prepare("SELECT 1 FROM " + table + " WHERE id=? AND " +
                       ownerColumn + "=?"))
      return fail(error, query.lastError().text());
    query.addBindValue(row.id);
    query.addBindValue(owner);
    if (!query.exec())
      return fail(error, query.lastError().text());
    if (!query.next())
      return fail(error, QStringLiteral("原快照包含非本对象子记录：%1/%2。")
                             .arg(table)
                             .arg(row.id));
  }
  for (const auto &row : after) {
    if (row.id <= 0)
      continue;
    if (seen.contains(row.id) || !findEntityById(before, row.id))
      return fail(error, QStringLiteral("子记录 ID 重复或不属于原快照：%1/%2。")
                             .arg(table)
                             .arg(row.id));
    seen.insert(row.id);
  }
  for (const auto &row : before) {
    if (row.id > 0 && !seen.contains(row.id) &&
        !run(db,
             "DELETE FROM " + table + " WHERE id=? AND " + ownerColumn + "=?",
             {row.id, owner}, error))
      return false;
  }
  for (auto &row : after) {
    const Row *original = row.id > 0 ? findEntityById(before, row.id) : nullptr;
    prepare(row, owner);
    if (row.id <= 0) {
      if (!persist(row, true, db, error))
        return false;
    } else if (original && !(row == *original)) {
      if (!persist(row, false, db, error))
        return false;
    }
  }
  return true;
}
} // namespace

ItemRepository::ItemRepository() : database(qx::QxSqlDatabase::getDatabase()) {}
ItemRepository::ItemRepository(QSqlDatabase db) : database(std::move(db)) {}
ItemRepository &ItemRepository::instance() {
  static ItemRepository repository;
  return repository;
}

bool ItemRepository::save(const ItemPo &base, const ItemPo &working,
                          SaveResult &out, QString *error) {
  if (error)
    error->clear();
  auto candidate = working;
  normalizeEmptyBindings(candidate);
  const auto valid = validateItem(candidate, ValidationMode::Draft);
  if (!valid)
    return fail(error, valid.message());
  if ((candidate.id > 0 && base.id != candidate.id) ||
      (candidate.id < 0 && base.id > 0))
    return fail(error, QStringLiteral("保存对象与原快照不一致。"));
  qx::QxSession transaction(database, true, false, true);
  auto *connection = transaction.database();
  if (!connection || !transaction.isValid())
    return fail(error, transaction.lastError().text());
  auto &db = *connection;
  IdMap assigned;
  auto execute = [&](const QString &sql, const QVariantList &args) {
    return run(db, sql, args, error);
  };
  auto abort = [&]() {
    transaction.rollback();
    return false;
  };
  // Read all identity and duplicate guards within the transaction, before the
  // first write.
  if (candidate.id > 0) {
    QSqlQuery query(db);
    query.prepare("SELECT 1 FROM t_item WHERE id=?");
    query.addBindValue(candidate.id);
    if (!query.exec() || !query.next()) {
      fail(error, QStringLiteral("原试剂不存在。"));
      return abort();
    }
  }
  if (!checkOwnership(db, "t_sub_item", candidate.id, base.subItems,
                      candidate.subItems, error) ||
      !checkOwnership(db, "t_samp_type", candidate.id, base.sampleTypes,
                      candidate.sampleTypes, error) ||
      !checkOwnership(db, "d_fitting", candidate.id, base.curves,
                      candidate.curves, error) ||
      !checkOwnership(db, "d_range_profile", candidate.id, base.rangeProfiles,
                      candidate.rangeProfiles, error) ||
      !checkOwnership(db, "d_raw_data", candidate.id, base.measurements,
                      candidate.measurements, error))
    return abort();
  QSqlQuery duplicate(db);
  duplicate.prepare(
      "SELECT 1 FROM t_item WHERE COALESCE(batch_number,'')=COALESCE(?,'') AND "
      "(COALESCE(code,'')=COALESCE(?,'') OR COALESCE(name,'')=COALESCE(?,'')) "
      "AND id<>? LIMIT 1");
  duplicate.addBindValue(candidate.batchNumber);
  duplicate.addBindValue(candidate.code);
  duplicate.addBindValue(candidate.name);
  duplicate.addBindValue(candidate.id);
  if (!duplicate.exec()) {
    fail(error, duplicate.lastError().text());
    return abort();
  }
  if (duplicate.next()) {
    fail(error, QStringLiteral("同批号下已存在相同代号或名称的试剂。"));
    return abort();
  }
  ItemPo item =
      candidate; // QxOrm persists scalar columns, not owned relations.
  if (!persist(item, candidate.id < 0, db, error))
    return abort();
  if (candidate.id < 0)
    assigned.insert(candidate.id, item.id);
  candidate.id = item.id;
  const EntityId owner = item.id;
  // Persist the chosen sample order using insertion order. Existing rows can
  // be retained only if their IDs ascend and precede all new rows.
  const bool rebuildSamples = !std::is_sorted(
      candidate.sampleTypes.cbegin(), candidate.sampleTypes.cend(),
      [](const SampTypePo &a, const SampTypePo &b) {
        return a.id > 0 && (b.id < 0 || a.id < b.id);
      });
  // Positive IDs are table-local: do not put them in the shared temporary map.
  IdMap sampleIds;
  // Bindings and measurements are synchronized from the final candidate below.
  // Retained rows may move away from a parent deleted in this save.
  if (!removed(base.subItems, candidate.subItems,
               [&](EntityId id) {
                 return execute(
                     "DELETE FROM t_sub_item WHERE id = ? AND item_id = ?",
                     {id, owner});
               }) ||
      !removed(base.sampleTypes,
                rebuildSamples ? QVector<SampTypePo>{} : candidate.sampleTypes,
               [&](EntityId id) {
                 return execute(
                     "DELETE FROM t_samp_type WHERE id = ? AND item_id = ?",
                     {id, owner});
               }) ||
      !removed(
          base.curves, candidate.curves,
          [&](EntityId id) {
            return execute("DELETE FROM d_fitt_point WHERE fitting_id = ? AND "
                           "fitting_id IN (SELECT id FROM d_fitting WHERE "
                           "item_id = ?)",
                           {id, owner}) &&
                   execute("DELETE FROM d_fitting WHERE id = ? AND item_id = ?",
                           {id, owner});
          }) ||
      !removed(base.rangeProfiles, candidate.rangeProfiles, [&](EntityId id) {
        return execute("DELETE FROM t_range WHERE range_profile_id = ? AND "
                       "range_profile_id IN (SELECT id FROM d_range_profile "
                       "WHERE item_id = ?)",
                       {id, owner}) &&
               execute(
                   "DELETE FROM d_range_profile WHERE id = ? AND item_id = ?",
                   {id, owner});
      }))
    return abort();
  for (auto &sub : candidate.subItems) {
    SubItemPo row = sub;
    row.itemId = owner;
    if (!persist(row, sub.id < 0, db, error))
      return abort();
    if (sub.id < 0)
      assigned.insert(sub.id, row.id);
    sub.id = row.id;
  }
  for (auto &sample : candidate.sampleTypes) {
    SampTypePo row = sample;
    row.itemId = owner;
    if (!persist(row, rebuildSamples || sample.id < 0, db, error))
      return abort();
    sampleIds.insert(sample.id, row.id);
    if (sample.id < 0)
      assigned.insert(sample.id, row.id);
    sample.id = row.id;
  }
  for (auto &curve : candidate.curves) {
    const EntityId previousCurveId = curve.id;
    FittingPo row = curve;
    row.itemId = owner;
    row.coefficientBlob = encodeCoefficients(curve);
    if (curve.coefficients && row.coefficientBlob.isEmpty()) {
      fail(error, QStringLiteral("拟合系数无法编码。"));
      return abort();
    }
    row.breakpointsBlob = encodeKnots(curve.breakpoints);
    row.points.clear(); // Owned rows are saved explicitly below.
    if (!persist(row, curve.id < 0, db, error))
      return abort();
    if (curve.id < 0)
      assigned.insert(curve.id, row.id);
    curve.id = row.id;
    const auto *beforeCurve = findEntityById(base.curves, previousCurveId);
    const QVector<FittPointPo> originalPoints =
        beforeCurve ? beforeCurve->points : QVector<FittPointPo>{};
    if (!syncOwnedRows(
            db, "d_fitt_point", "fitting_id", curve.id, originalPoints,
            curve.points,
            [](FittPointPo &point, EntityId id) { point.curveId = id; }, error))
      return abort();
  }
  for (auto &profile : candidate.rangeProfiles) {
    const EntityId previousProfileId = profile.id;
    RangeProfilePo row = profile;
    row.itemId = owner;
    row.ranges.clear();
    if (!persist(row, profile.id < 0, db, error))
      return abort();
    if (profile.id < 0)
      assigned.insert(profile.id, row.id);
    profile.id = row.id;
    const auto *beforeProfile =
        findEntityById(base.rangeProfiles, previousProfileId);
    const QVector<RangePo> originalRanges =
        beforeProfile ? beforeProfile->ranges : QVector<RangePo>{};
    if (!syncOwnedRows(
            db, "t_range", "range_profile_id", profile.id, originalRanges,
            profile.ranges,
            [](RangePo &range, EntityId id) { range.profileId = id; }, error))
      return abort();
  }
  if (!syncOwnedRows(
          db, "d_peak", "item_id", owner, base.peaks, candidate.peaks,
          [](PeakPo &peak, EntityId id) { peak.itemId = id; }, error))
    return abort();
  for (auto &binding : candidate.bindings) {
    binding.subItemId = mapped(binding.subItemId, assigned);
    binding.sampleTypeId = sampleIds.value(binding.sampleTypeId);
    binding.curveId = mapped(binding.curveId, assigned);
    binding.rangeProfileId = mapped(binding.rangeProfileId, assigned);
  }
  if (!syncOwnedRows(
          db, "d_binding", "item_id", owner, base.bindings, candidate.bindings,
          [](BindingPo &binding, EntityId id) { binding.itemId = id; }, error))
    return abort();
  if (!removed(base.measurements, candidate.measurements, [&](EntityId id) {
        return execute("DELETE FROM d_raw_data WHERE id = ? AND item_id = ?",
                       {id, owner});
      }))
    return abort();
  for (auto &record : candidate.measurements) {
    record.sampleTypeId = sampleIds.value(record.sampleTypeId);
    if (record.id < 0) {
      RawDataPo row = record;
      row.itemId = owner;
      if (!persist(row, true, db, error))
        return abort();
      assigned.insert(record.id, row.id);
      record.id = row.id;
      record.newPayload.clear();
    } else if (!execute("UPDATE d_raw_data SET samp_type_id=?, solub_idx=? "
                        "WHERE id=? AND item_id=?",
                        {record.sampleTypeId, record.solutionIndex, record.id,
                         owner}))
      return abort();
  }
  if (!transaction.commit()) {
    const auto reason = transaction.lastError().text();
    transaction.rollback();
    return fail(error, reason);
  }
  out.document = std::move(candidate);
  out.assignedIds = std::move(assigned);
  qInfo() << "Reagent saved, id:" << out.document.id
          << "new:" << (base.id <= 0);
  return true;
}

bool ItemRepository::load(EntityId id, ItemPo &out, QString *error) const {
  if (error)
    error->clear();
  if (id <= 0)
    return fail(error, QStringLiteral("无效试剂 ID。"));
  qx::QxSession transaction(database, true, false, true);
  auto *connection = transaction.database();
  if (!connection || !transaction.isValid())
    return fail(error, transaction.lastError().text());
  auto &db = *connection;
  ItemPo row;
  row.id = id;
  // Read each top-level collection separately: combining large independent
  // collections multiplies rows. Only the owned points/ranges are nested.
  const QStringList paths{"subItems",
                          "sampleTypes",
                          "peaks",
                          "curves->points",
                          "rangeProfiles->ranges",
                          "bindings",
                          "measurements { samp_type_id, solub_idx }"};
  for (const auto &path : paths)
    if (!checked(qx::dao::fetch_by_id_with_relation(path, row, &db), error)) {
      transaction.rollback();
      return false;
    }
  orderById(row.subItems);
  orderById(row.sampleTypes);
  orderById(row.peaks);
  orderById(row.curves);
  orderById(row.rangeProfiles);
  orderById(row.bindings);
  orderById(row.measurements);
  ItemPo doc = std::move(row);
  // Data access never creates another graph. Strip DB-only relation identities,
  // keeping editor snapshots independent from row ids that are rebuilt on save.
  for (auto &sub : doc.subItems)
    sub.itemId = 0;
  for (auto &sample : doc.sampleTypes)
    sample.itemId = 0;
  for (auto &peak : doc.peaks)
    peak.itemId = 0;
  std::sort(
      doc.peaks.begin(), doc.peaks.end(),
      [](const PeakPo &a, const PeakPo &b) { return a.peakType < b.peakType; });
  for (auto &curve : doc.curves) {
    curve.itemId = 0;
    curve.breakpoints = decodeKnots(curve.breakpointsBlob);
    if (!curve.coefficientBlob.isEmpty()) {
      calibfit::Coefficients coefficients{};
      if (!calibfit::codec::decode(reinterpret_cast<const std::uint8_t *>(
                                       curve.coefficientBlob.constData()),
                                   size_t(curve.coefficientBlob.size()),
                                   coefficients)) {
        transaction.rollback();
        return fail(error, QStringLiteral("损坏的拟合系数。"));
      }
      curve.coefficients = coefficients;
    }
    curve.coefficientBlob.clear();
    curve.breakpointsBlob.clear();
    orderById(curve.points);
    for (auto &point : curve.points)
      point.curveId = 0;
  }
  for (auto &profile : doc.rangeProfiles) {
    profile.itemId = 0;
    orderById(profile.ranges);
    for (auto &range : profile.ranges)
      range.profileId = 0;
  }
  for (auto &binding : doc.bindings)
    binding.itemId = 0;
  for (auto &record : doc.measurements) {
    record.itemId = 0;
    record.newPayload.clear();
  }
  const auto validation = validateItem(doc, ValidationMode::Draft);
  if (!validation)
    return fail(error, validation.message());
  if (!transaction.commit())
    return fail(error, transaction.lastError().text());
  out = std::move(doc);
  return true;
}
bool ItemRepository::remove(EntityId id, QString *error) {
  if (error)
    error->clear();
  if (id <= 0)
    return fail(error, QStringLiteral("无效试剂 ID。"));
  qx::QxSession transaction(database, true, false, true);
  auto *db = transaction.database();
  if (!db)
    return fail(error, transaction.lastError().text());
  const QStringList queries{"DELETE FROM d_raw_data WHERE item_id=?",
                            "DELETE FROM d_binding WHERE item_id=?",
                            "DELETE FROM t_range WHERE range_profile_id IN "
                            "(SELECT id FROM d_range_profile WHERE item_id=?)",
                            "DELETE FROM d_fitt_point WHERE fitting_id IN "
                            "(SELECT id FROM d_fitting WHERE item_id=?)",
                            "DELETE FROM d_fitting WHERE item_id=?",
                            "DELETE FROM d_range_profile WHERE item_id=?",
                            "DELETE FROM d_peak WHERE item_id=?",
                            "DELETE FROM t_sub_item WHERE item_id=?",
                            "DELETE FROM t_samp_type WHERE item_id=?",
                            "DELETE FROM t_item WHERE id=?"};
  for (const auto &sql : queries)
    if (!run(*db, sql, {id}, error)) {
      transaction.rollback();
      return false;
    }
  if (!transaction.commit())
    return fail(error, transaction.lastError().text());
  qInfo() << "Reagent deleted, id:" << id;
  return true;
}
bool ItemRepository::readWaveform(EntityId id, QByteArray &out,
                                  QString *error) const {
  qx::QxSession session(database, false);
  auto *connection = session.database();
  if (!connection || !session.isValid()) {
    fail(error, session.lastError().text());
    return false;
  }
  QSqlQuery query(*connection);
  query.prepare("SELECT raw_data FROM d_raw_data WHERE id=?");
  query.addBindValue(id);
  if (!query.exec())
    return fail(error, query.lastError().text());
  if (!query.next())
    return fail(error, QStringLiteral("测量记录不存在。"));
  out = query.value(0).toByteArray();
  return true;
}
QVector<ItemSummary> ItemRepository::summaries(int offset, int limit,
                                               QString *error) const {
  qx::QxSession session(database, false);
  auto *connection = session.database();
  if (!connection || !session.isValid()) {
    fail(error, session.lastError().text());
    return {};
  }
  QSqlQuery query(*connection);
  query.prepare("SELECT "
                "id,device_type,batch_number,name,code,expiration,collecting_"
                "points FROM t_item ORDER BY id DESC LIMIT ? OFFSET ?");
  query.addBindValue(limit);
  query.addBindValue(offset);
  QVector<ItemSummary> out;
  if (!query.exec()) {
    fail(error, query.lastError().text());
    return out;
  }
  while (query.next())
    out.append({query.value(0).toLongLong(), DeviceType(query.value(1).toInt()),
                query.value(2).toString(), query.value(3).toString(),
                query.value(4).toString(), query.value(5).toDate(),
                query.value(6).toInt()});
  return out;
}
qint64 ItemRepository::count(QString *error) const {
  qx::QxSession session(database, false);
  auto *connection = session.database();
  if (!connection || !session.isValid()) {
    fail(error, session.lastError().text());
    return 0;
  }
  QSqlQuery query(*connection);
  if (!query.exec("SELECT COUNT(*) FROM t_item") || !query.next()) {
    fail(error, query.lastError().text());
    return 0;
  }
  return query.value(0).toLongLong();
}
bool ItemRepository::exists(const QString &code, const QString &name,
                            const QString &batch, EntityId except,
                            QString *error) const {
  qx::QxSession session(database, false);
  auto *connection = session.database();
  if (!connection || !session.isValid()) {
    fail(error, session.lastError().text());
    return false;
  }
  QSqlQuery query(*connection);
  query.prepare("SELECT COUNT(*) FROM t_item WHERE "
                "COALESCE(batch_number,'')=COALESCE(?,'') AND "
                "(COALESCE(code,'')=COALESCE(?,'') OR "
                "COALESCE(name,'')=COALESCE(?,'')) AND id<>?");
  query.addBindValue(batch);
  query.addBindValue(code);
  query.addBindValue(name);
  query.addBindValue(except);
  if (!query.exec() || !query.next()) {
    fail(error, query.lastError().text());
    return false;
  }
  return query.value(0).toLongLong() > 0;
}

bool ItemRepository::findDuplicate(const QString &code, const QString &name,
                                   const QString &batch, EntityId &itemId,
                                   QString *error) const {
  if (error)
    error->clear();
  itemId = 0;
  qx::QxSession session(database, false);
  auto *connection = session.database();
  if (!connection || !session.isValid())
    return fail(error, session.lastError().text());

  // Same duplicate key as save(): batch plus matching code or name.
  QSqlQuery query(*connection);
  if (!query.prepare(
          "SELECT id FROM t_item WHERE "
          "COALESCE(batch_number,'')=COALESCE(?,'') AND "
          "(COALESCE(code,'')=COALESCE(?,'') OR "
          "COALESCE(name,'')=COALESCE(?,'')) ORDER BY id LIMIT 2"))
    return fail(error, query.lastError().text());
  query.addBindValue(batch);
  query.addBindValue(code);
  query.addBindValue(name);
  if (!query.exec())
    return fail(error, query.lastError().text());
  if (!query.next())
    return true;
  itemId = query.value(0).toLongLong();
  if (query.next()) {
    itemId = 0;
    return fail(error, QStringLiteral("匹配到多条试剂，请先处理重复项目。"));
  }
  return true;
}
