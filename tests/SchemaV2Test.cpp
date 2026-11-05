#include "database/store/DatabaseInitializer.hpp"
#include <QCoreApplication>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QString>
#include <QTemporaryDir>
#include <QTextStream>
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
                 q.value(0).toInt() == 4,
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
  if (!check(q.exec("SELECT name FROM sqlite_master WHERE "
                    "name IN ('d_calibration_binding','trg_item_delete')") &&
                 !q.next(),
             "obsolete schema object"))
    return false;
  if (!check(q.exec("PRAGMA table_info(d_binding)"), "binding columns"))
    return false;
  bool hasItem = false, hasRange = false, hasFactor = false;
  while (q.next()) {
    const auto c = q.value(1).toString();
    hasItem |= c == QLatin1String("item_id");
    hasRange |= c == QLatin1String("range_profile_id");
    hasFactor |= c == QLatin1String("dilution_factor");
  }
  if (!check(hasItem && hasRange && !hasFactor, "binding structure"))
    return false;
  return true;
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
  if (!verify(temp.filePath("new-v4.db")))
    return 1;
  std::puts("SchemaV2Test PASS");
  return 0;
}
