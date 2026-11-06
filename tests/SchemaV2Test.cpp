#include "database/store/DatabaseInitializer.hpp"
#include <QCoreApplication>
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
  bool options = false;
  while (query.next()) {
    if (query.value(1).toString() == "sort_order")
      return 5;
    options |= query.value(1).toString() == "breakpoints";
  }
  if (!options)
    return 6;
  QTextStream(stdout) << "Current V2 schema created and validated\n";
  return 0;
}
