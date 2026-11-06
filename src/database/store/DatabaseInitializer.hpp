#pragma once
#include <QString>
class DatabaseInitializer {
public:
  static bool createTables(const QString &file, QString *reason = nullptr);
};
