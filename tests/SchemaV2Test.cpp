#include "database/store/DatabaseInitializer.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTextStream>
#include <QxOrm.h>
int main(int argc, char **argv) {
  QCoreApplication app(argc, argv);
  QTemporaryDir dir;
  const auto args = app.arguments();
  QString error;
  const QString path = args.size() == 3 && args[1] == "--create"
                           ? args[2]
                           : dir.filePath("schema.db");
  if (!DatabaseInitializer::createTables(path, &error)) {
    qCritical() << error;
    return 1;
  }
  auto db = qx::QxSqlDatabase::getDatabase();
  QSqlQuery query(db);
  if (!query.exec("SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND "
                  "name NOT LIKE 'sqlite_%'") ||
      !query.next() || query.value(0).toInt() != 10)
    return 2;
  if (!query.exec("PRAGMA user_version") || !query.next() ||
      query.value(0).toInt() != 2)
    return 3;
  if (!query.exec("PRAGMA table_info(d_fitting)"))
    return 4;
  QStringList fittingColumns;
  while (query.next())
    fittingColumns.append(query.value(1).toString());
  const QStringList expectedFittingColumns{
      "id", "item_id", "name", "calib_method", "line_min", "line_max",
      "calib_para", "breakpoints", "degree"};
  if (fittingColumns != expectedFittingColumns)
    return 5;
  if (args.size() != 3) {
    // Reopening an existing V2 database must preserve its project values.
    if (!query.exec("INSERT INTO t_item (id, peak_calc_method) VALUES (1, 4)") ||
        !DatabaseInitializer::createTables(path, &error) ||
        !query.exec("SELECT peak_calc_method FROM t_item WHERE id = 1") ||
        !query.next() || query.value(0).toInt() != 4)
      return 6;

    // A different schema version is rejected without rewriting the file.
    if (!query.exec("PRAGMA user_version = 3"))
      return 7;
    if (DatabaseInitializer::createTables(path, &error) ||
        !error.contains("V2") || !QFile::exists(path))
      return 8;
    if (!query.exec("PRAGMA user_version") || !query.next() ||
        query.value(0).toInt() != 3)
      return 9;
  }
  QTextStream(stdout) << "Current V2 schema created and validated\n";
  return 0;
}
