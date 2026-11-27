#pragma once
#include <QString>
#include <QSqlDatabase>
class DatabaseInitializer {
public:
  // Independent archive connections must never change the application's QxOrm settings.
  static bool prepareArchive(QSqlDatabase &database, bool create, QString *reason = nullptr);
  static bool createTables(const QString &file, QString *reason = nullptr);
};
