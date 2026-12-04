#include "ItemRepository.h"
#include "DatabaseInitializer.hpp"
#include "database/item/ItemValidation.h"
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QUuid>
#include <QStringList>
#include <utility>

namespace {
constexpr int ProjectId = 0x4650524A; // FPRJ
constexpr int BackupId = 0x46424B50;  // FBKP
bool fail(QString *error, const QString &message) {
  if (error) *error = message;
  return false;
}
bool exec(QSqlDatabase db, const QString &sql, QString *error) {
  QSqlQuery query(db);
  return query.exec(sql) || fail(error, query.lastError().text());
}
class ArchiveConnection {
public:
  ArchiveConnection(const QString &path, bool readOnly)
      : name("archive-" + QUuid::createUuid().toString(QUuid::WithoutBraces)),
        db(QSqlDatabase::addDatabase("QSQLITE", name)) {
    if (readOnly) db.setConnectOptions("QSQLITE_OPEN_READONLY");
    db.setDatabaseName(path);
  }
  ~ArchiveConnection() {
    db.close();
    db = QSqlDatabase();
    QSqlDatabase::removeDatabase(name);
  }
  QString name;
  QSqlDatabase db;
};
bool open(ArchiveConnection &c, QString *error) {
  return c.db.open() || fail(error, c.db.lastError().text());
}
bool mark(QSqlDatabase db, int kind, QString *error) {
  return exec(db, "PRAGMA application_id = " + QString::number(kind), error);
}
bool checkKind(QSqlDatabase db, int kind, QString *error) {
  QSqlQuery query(db);
  if (!query.exec("PRAGMA application_id") || !query.next() ||
      query.value(0).toInt() != kind)
    return fail(error, QCoreApplication::translate("ItemArchive", "文件类型不匹配。"));
  return DatabaseInitializer::prepareArchive(db, false, error);
}
bool atomicCopy(const QString &source, const QString &target, QString *error) {
  QFile in(source);
  QSaveFile out(target);
  if (!in.open(QIODevice::ReadOnly)) return fail(error, in.errorString());
  if (!out.open(QIODevice::WriteOnly)) return fail(error, out.errorString());
  while (!in.atEnd()) {
    auto block = in.read(1024 * 1024);
    if (block.isEmpty() || out.write(block) != block.size())
      return fail(error, QCoreApplication::translate("ItemArchive", "文件读写失败。"));
  }
  return out.commit() || fail(error, out.errorString());
}
bool sameFile(const QString &a, const QString &b) {
  const QFileInfo x(a), y(b);
  return x.absoluteFilePath() == y.absoluteFilePath() ||
      (!x.canonicalFilePath().isEmpty() && x.canonicalFilePath() == y.canonicalFilePath());
}
// All foreign references are remapped per entity category, since SQLite IDs
// overlap across tables. Load lazy waveforms before resetting their IDs.
bool detached(const ItemRepository &repo, ItemPo &doc, QString *error) {
  TemporaryIdAllocator ids;
  doc.id = ids.next();
  auto remap = [&](auto &rows) {
    IdMap map;
    for (auto &row : rows) {
      const auto old = row.id;
      row.id = ids.next();
      row.itemId = 0;
      map.insert(old, row.id);
    }
    return map;
  };
  const auto subs = remap(doc.subItems);
  const auto samples = remap(doc.sampleTypes);
  const auto curves = remap(doc.curves);
  const auto profiles = remap(doc.rangeProfiles);
  for (auto &p : doc.peaks) { p.id = 0; p.itemId = 0; }
  for (auto &c : doc.curves)
    for (auto &p : c.points) { p.id = 0; p.curveId = 0; }
  for (auto &r : doc.rangeProfiles)
    for (auto &p : r.ranges) { p.id = 0; p.profileId = 0; }
  for (auto &b : doc.bindings) {
    b.id = 0; b.itemId = 0;
    b.subItemId = subs.value(b.subItemId);
    b.sampleTypeId = samples.value(b.sampleTypeId);
    b.curveId = curves.value(b.curveId);
    b.rangeProfileId = profiles.value(b.rangeProfileId);
  }
  for (auto &m : doc.measurements) {
    if (!repo.readWaveform(m.id, m.newPayload, error)) return false;
    m.id = ids.next(); m.itemId = 0;
    m.sampleTypeId = samples.value(m.sampleTypeId);
  }
  const auto validation = validateItem(doc, ValidationMode::Draft);
  return validation || fail(error, validation.message());
}
const QStringList tables = {"t_item", "t_sub_item", "t_samp_type", "d_peak",
                            "d_fitting", "d_fitt_point", "d_range_profile",
                            "t_range", "d_binding", "d_raw_data"};
} // namespace

bool ItemRepository::exportProject(EntityId id, const QString &path, QString *error) const {
  if (error) error->clear();
  if (sameFile(path, database.databaseName()))
    return fail(error, QCoreApplication::translate("ItemArchive", "不能覆盖正在使用的数据库。"));
  ItemPo doc;
  if (!load(id, doc, error) || !detached(*this, doc, error)) return false;
  QTemporaryDir temp;
  if (!temp.isValid()) return fail(error, temp.errorString());
  const auto file = temp.filePath("project.sqlite");
  {
    ArchiveConnection archive(file, false);
    if (!open(archive, error) ||
        !DatabaseInitializer::prepareArchive(archive.db, true, error) ||
        !mark(archive.db, ProjectId, error)) return false;
    ItemRepository target(archive.db);
    SaveResult saved;
    if (!target.save({}, doc, saved, error)) return false;
  }
  return atomicCopy(file, path, error);
}

bool ItemRepository::importProject(const QString &path, ItemPo &out, QString *error) {
  if (error) error->clear();
  QTemporaryDir temp;
  if (!temp.isValid()) return fail(error, temp.errorString());
  const auto file = temp.filePath("import.sqlite");
  if (!atomicCopy(path, file, error)) return false;
  ArchiveConnection archive(file, false);
  if (!open(archive, error) || !checkKind(archive.db, ProjectId, error)) return false;
  ItemRepository source(archive.db);
  if (source.count(error) != 1)
    return fail(error, QCoreApplication::translate("ItemArchive", "项目包必须包含一个试剂项目。"));
  const auto rows = source.summaries(0, 1, error);
  ItemPo doc;
  if (rows.size() != 1)
    return fail(error, QCoreApplication::translate("ItemArchive", "项目包必须包含一个试剂项目。"));
  if (!source.load(rows.first().id, doc, error) ||
      !detached(source, doc, error)) return false;
  out = std::move(doc);
  return true;
}

bool ItemRepository::backupDatabase(const QString &path, QString *error) const {
  if (error) error->clear();
  if (sameFile(path, database.databaseName()))
    return fail(error, QCoreApplication::translate("ItemArchive", "不能覆盖正在使用的数据库。"));
  QTemporaryDir temp;
  if (!temp.isValid()) return fail(error, temp.errorString());
  const auto file = temp.filePath("backup.sqlite");
  {
    QSqlQuery query(database);
    if (!query.prepare("VACUUM INTO ?")) return fail(error, query.lastError().text());
    query.addBindValue(file);
    if (!query.exec()) return fail(error, query.lastError().text());
  }
  {
    ArchiveConnection archive(file, false);
    if (!open(archive, error) ||
        !DatabaseInitializer::prepareArchive(archive.db, false, error) ||
        !mark(archive.db, BackupId, error)) return false;
  }
  return atomicCopy(file, path, error);
}

bool ItemRepository::restoreDatabase(const QString &path, QString *error) {
  if (error) error->clear();
  if (sameFile(path, database.databaseName()))
    return fail(error, QCoreApplication::translate("ItemArchive", "不能覆盖正在使用的数据库。"));
  QTemporaryDir temp;
  if (!temp.isValid()) return fail(error, temp.errorString());
  const auto file = temp.filePath("restore.sqlite");
  if (!atomicCopy(path, file, error)) return false;
  {
    ArchiveConnection archive(file, false);
    if (!open(archive, error) || !checkKind(archive.db, BackupId, error)) return false;
    ItemRepository source(archive.db);
    const auto count = source.count(error);
    if (count < 0) return false;
    for (qint64 offset = 0; offset < count; offset += 100) {
      const auto rows = source.summaries(int(offset), 100, error);
      if (rows.size() != qMin<qint64>(100, count - offset))
        return fail(error, QCoreApplication::translate("ItemArchive", "数据库完整性检查失败。"));
      for (const auto &row : rows) {
        ItemPo item;
        if (!source.load(row.id, item, error)) return false;
      }
    }
  }
  {
    QSqlQuery attach(database);
    if (!attach.prepare("ATTACH DATABASE ? AS restore_data"))
      return fail(error, attach.lastError().text());
    attach.addBindValue(file);
    if (!attach.exec()) return fail(error, attach.lastError().text());
  }
  const bool begun = database.transaction();
  bool ok = begun;
  if (!ok) fail(error, database.lastError().text());
  for (auto it = tables.crbegin(); ok && it != tables.crend(); ++it)
    ok = exec(database, "DELETE FROM main." + *it, error);
  for (const auto &table : tables)
    if (ok) ok = exec(database, "INSERT INTO main." + table +
                              " SELECT * FROM restore_data." + table, error);
  if (ok) {
    ok = database.commit();
    if (!ok) fail(error, database.lastError().text());
  }
  if (begun && !ok) database.rollback();
  // A successful commit is authoritative; never report a rollback after it.
  QSqlQuery detach(database);
  detach.exec("DETACH DATABASE restore_data");
  return ok;
}
