#include "database/store/DatabaseInitializer.hpp"
#include <QCoreApplication>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QString>
#include <QTemporaryDir>
#include <cstdio>

namespace {
bool check(bool ok, const char *what) {
  if (!ok)
    std::fprintf(stderr, "SchemaV2Test FAILED: %s\n", what);
  return ok;
}
bool verify(const QString &path) {
  QString error;
  if (!check(DatabaseInitializer::createTables(path, &error),
             "QxOrm createTables"))
    return false;
  const auto db = qx::QxSqlDatabase::getSingleton()->getDatabase();
  QSqlQuery q(db);
  if (!check(q.exec("PRAGMA user_version") && q.next() &&
                 q.value(0).toInt() == 2,
             "user_version"))
    return false;
  if (!check(q.exec("SELECT type, name FROM sqlite_master WHERE "
                    "type='trigger' OR (type='index' AND "
                    "name NOT LIKE 'sqlite_autoindex_%')") &&
                 !q.next(),
             "no business triggers or indexes"))
    return false;
  const char *names[] = {"t_item",          "t_sub_item", "t_samp_type",
                         "d_peak",          "d_fitting",  "d_fitt_point",
                         "d_range_profile", "t_range",    "d_binding",
                         "d_raw_data"};
  for (const char *table : names) {
    const QString name = QString::fromLatin1(table);
    if (!check(q.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE "
                                     "type='table' AND name='%1'")
                          .arg(name)) &&
                   q.next(),
               "missing required table"))
      return false;
    if (!check(
            q.exec(QStringLiteral("PRAGMA foreign_key_list(%1)").arg(name)) &&
                !q.next(),
            "foreign key found"))
      return false;
  }
  if (!check(q.exec("PRAGMA table_info(d_binding)"), "binding columns"))
    return false;
  bool hasItem = false, hasRange = false;
  while (q.next()) {
    const auto c = q.value(1).toString();
    hasItem |= c == QLatin1String("item_id");
    hasRange |= c == QLatin1String("range_profile_id");
  }
  if (!check(hasItem && hasRange, "binding structure"))
    return false;
  if (!check(q.exec("PRAGMA table_info(t_sub_item)"), "sub-item columns"))
    return false;
  bool hasHideConcentration = false;
  while (q.next()) {
    hasHideConcentration |= q.value(1).toString() == QLatin1String("hide_concentration");
  }
  if (!check(hasHideConcentration, "concentration visibility column"))
    return false;
  // The unpublished V2 schema must not retain legacy ordering columns.
  const char *sortedTables[] = {"t_sub_item", "t_range", "d_fitt_point"};
  for (const char *table : sortedTables) {
    if (!check(q.exec(QStringLiteral("PRAGMA table_info(%1)")
                          .arg(QString::fromLatin1(table))),
               "read table columns"))
      return false;
    while (q.next()) {
      if (!check(q.value(1).toString() != QLatin1String("sort_order"),
                 "legacy sort_order column"))
        return false;
    }
  }
  return true;
}

bool verifyReopen(const QString &path) {
  {
    QSqlQuery q(qx::QxSqlDatabase::getDatabase());
    if (!check(q.exec("INSERT INTO t_item(id,name) VALUES(41,'Group')"),
               "insert item") ||
        !check(q.exec("INSERT INTO t_sub_item"
                      "(id,item_id,name,unit,decimal,hide_concentration) "
                      "VALUES(101,41,'Target','ng/mL',3,1)"),
               "insert sub-item"))
      return false;
  }
  qx::QxSqlDatabase::clearAllDatabases();
  if (!verify(path))
    return false;
  QSqlQuery q(qx::QxSqlDatabase::getDatabase());
  return check(q.exec("SELECT s.item_id,s.name,s.unit,s.decimal,"
                      "s.hide_concentration,i.name FROM t_sub_item s "
                      "JOIN t_item i ON i.id=s.item_id WHERE s.id=101") &&
                   q.next() && q.value(0).toInt() == 41 &&
                   q.value(1).toString() == "Target" &&
                   q.value(2).toString() == "ng/mL" &&
                   q.value(3).toInt() == 3 && q.value(4).toInt() == 1 &&
                   q.value(5).toString() == "Group",
               "reopening V2 preserves data");
}

} // namespace

int main(int argc, char **argv) {
  QCoreApplication app(argc, argv);
  if (argc == 3 &&
      QString::fromLocal8Bit(argv[1]) == QLatin1String("--create")) {
    const bool ok = verify(QString::fromLocal8Bit(argv[2]));
    return ok ? 0 : 1;
  }
  QTemporaryDir temp;
  if (!check(temp.isValid(), "temp directory"))
    return 1;
  const auto path = temp.filePath("database_v2.db");
  if (!verify(path) || !verifyReopen(path))
    return 1;
  qx::QxSqlDatabase::clearAllDatabases();
  std::puts("SchemaV2Test PASS");
  return 0;
}
