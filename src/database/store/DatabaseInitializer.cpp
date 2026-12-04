#include "DatabaseInitializer.hpp"
#include "database/po/ItemPo.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QSqlQuery>
#include <QUuid>
#include <QxOrm_Impl.h>

namespace {
bool fail(QString *error, const QString &message) {
  if (error)
    *error = message;
  return false;
}
bool createTablesOnConnection(QSqlDatabase &database, QString *error) {
#define CREATE_PO(Type)                                                        \
  do {                                                                         \
    const auto e = qx::dao::create_table<Type>(&database);                     \
    if (e.isValid())                                                           \
      return fail(error, e.text());                                            \
  } while (false)
  CREATE_PO(ItemPo);
  CREATE_PO(SubItemPo);
  CREATE_PO(SampTypePo);
  CREATE_PO(PeakPo);
  CREATE_PO(FittingPo);
  CREATE_PO(FittPointPo);
  CREATE_PO(RangeProfilePo);
  CREATE_PO(RangePo);
  CREATE_PO(BindingPo);
  CREATE_PO(RawDataPo);
#undef CREATE_PO
  QSqlQuery version(database);
  return version.exec("PRAGMA user_version = 2") ||
         fail(error, version.lastError().text());
}
bool schema(QSqlDatabase &database, QStringList &out, QString *error) {
  QSqlQuery query(database);
  // sqlite_master retains defaults, CHECK/UNIQUE clauses, autoindexes and all
  // other schema objects. sqlite_sequence holds data, not application schema.
  if (!query.exec("SELECT type,name,tbl_name,sql FROM sqlite_master WHERE "
                  "name<>'sqlite_sequence' ORDER BY type,name"))
    return fail(error, query.lastError().text());
  while (query.next()) {
    out.append(query.value(0).toString() + ':' + query.value(1).toString() +
               ':' + query.value(2).toString() + ':' +
               query.value(3).toString().trimmed());
  }
  return true;
}
bool sameSchema(QSqlDatabase &database, QSqlDatabase &reference,
                QString *error) {
  QSqlQuery query(database);
  if (!query.exec("PRAGMA user_version") || !query.next() ||
      query.value(0).toInt() != 2)
    return fail(error, QCoreApplication::translate(
                           "DatabaseInitializer",
                           "当前数据库不是 V2，请使用重新创建的内部数据库。"));
  QStringList actual, expected;
  if (!schema(database, actual, error) || !schema(reference, expected, error))
    return false;
  // Only upgrade the exact previous V2 schema; reject unrelated differences.
  if (actual != expected) {
    QStringList legacy = expected;
    for (auto &entry : legacy) {
      if (entry.startsWith("table:t_range:t_range:") &&
          entry.endsWith(", tag TEXT)")) {
        entry.chop(QStringLiteral(", tag TEXT)").size());
        entry += ')';
      }
    }
    if (actual == legacy) {
      query.finish();
      if (!database.transaction())
        return fail(error, database.lastError().text());
      QStringList upgraded;
      if (!query.exec("ALTER TABLE t_range ADD COLUMN tag TEXT") ||
          !schema(database, upgraded, error) || upgraded != expected ||
          !database.commit()) {
        const QString reason = query.lastError().isValid()
                                   ? query.lastError().text()
                                   : database.lastError().text();
        database.rollback();
        return fail(error, reason.isEmpty()
                               ? QStringLiteral("Reference range schema upgrade failed")
                               : reason);
      }
      return true;
    }
  }
  if (actual != expected) {
    QStringList differences;
    for (const auto &entry : actual)
      if (!expected.contains(entry))
        differences.append(entry.section(':', 1, 1));
    for (const auto &entry : expected)
      if (!actual.contains(entry))
        differences.append(entry.section(':', 1, 1));
    differences.removeDuplicates();
    return fail(error,
                QCoreApplication::translate(
                    "DatabaseInitializer",
                    "V2 数据库结构不符：%1；请另行重建内部数据库。")
                    .arg(differences.join(", ")));
  }
  return true;
}
} // namespace
bool DatabaseInitializer::prepareArchive(QSqlDatabase &database, bool create,
                                         QString *error) {
  if (error) error->clear();
  if (create) {
    if (!database.transaction())
      return fail(error, database.lastError().text());
    if (!createTablesOnConnection(database, error)) {
      database.rollback();
      return false;
    }
    if (!database.commit()) {
      const auto reason = database.lastError().text();
      database.rollback();
      return fail(error, reason);
    }
    return true;
  }
  const QString name = "archive-reference-" + QUuid::createUuid().toString(QUuid::WithoutBraces);
  bool valid = false;
  {
    auto reference = QSqlDatabase::addDatabase("QSQLITE", name);
    reference.setDatabaseName(":memory:");
    if (reference.open() && createTablesOnConnection(reference, error))
      valid = sameSchema(database, reference, error);
    else if (!reference.isOpen())
      fail(error, reference.lastError().text());
    reference.close();
  }
  QSqlDatabase::removeDatabase(name);
  if (!valid) return false;
  QSqlQuery check(database);
  return (check.exec("PRAGMA integrity_check") && check.next() &&
          check.value(0).toString() == "ok" && !check.next()) ||
         fail(error, QCoreApplication::translate("DatabaseInitializer", "数据库完整性检查失败。"));
}
bool DatabaseInitializer::createTables(const QString &file, QString *error) {
  if (error)
    error->clear();
  const bool existing = QFileInfo::exists(file);
  const QString referenceConnection =
      "v2-reference-" + QUuid::createUuid().toString(QUuid::WithoutBraces);
  const QString inspectionConnection =
      "v2-inspect-" + QUuid::createUuid().toString(QUuid::WithoutBraces);
  bool valid = false;
  {
    auto reference = QSqlDatabase::addDatabase("QSQLITE", referenceConnection);
    reference.setDatabaseName(":memory:");
    if (reference.open() && createTablesOnConnection(reference, error)) {
      if (existing) {
        auto inspection =
            QSqlDatabase::addDatabase("QSQLITE", inspectionConnection);
        inspection.setDatabaseName(file);
        valid = inspection.open() ? sameSchema(inspection, reference, error)
                                  : fail(error, inspection.lastError().text());
        inspection.close();
      } else
        valid = true;
    }
    reference.close();
  }
  QSqlDatabase::removeDatabase(inspectionConnection);
  QSqlDatabase::removeDatabase(referenceConnection);
  if (!valid)
    return false;
  auto *settings = qx::QxSqlDatabase::getSingleton();
  settings->setDriverName("QSQLITE");
  settings->setDatabaseName(file);
  QSqlDatabase database = settings->getDatabase();
  if (!database.isOpen() && !database.open())
    return fail(error, database.lastError().text());
  if (existing)
    return true;
  if (!database.transaction())
    return fail(error, database.lastError().text());
  if (!createTablesOnConnection(database, error)) {
    database.rollback();
    return false;
  }
  if (!database.commit())
    return fail(error, database.lastError().text());
  return true;
}
