#pragma once
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QxOrm_Impl.h>

#include "../po/BindingPo.h"
#include "../po/FittPointPo.h"
#include "../po/FittingPo.h"
#include "../po/ItemPo.h"
#include "../po/PeakPo.h"
#include "../po/RangePo.h"
#include "../po/RangeProfilePo.h"
#include "../po/RawDataPo.h"
#include "../po/SampTypePo.h"
#include "../po/SubItemPo.h"

// QxOrm remains the single schema author. Firmware runs SQL exported from a
// fresh database created by this initializer, not a second handwritten DDL.
class DatabaseInitializer {
public:
  static bool createTables(const QString &file, QString *reason = nullptr) {
    auto fail = [&](const QString &text) {
      if (reason)
        *reason = text;
      return false;
    };
    const bool existing = QFileInfo::exists(file);
    auto *settings = qx::QxSqlDatabase::getSingleton();
    settings->setDriverName("QSQLITE");
    settings->setDatabaseName(file);
    QSqlDatabase db = settings->getDatabase();
    if (!db.isValid() || (!db.isOpen() && !db.open()))
      return fail(db.lastError().text());
    QSqlQuery query(db);
    if (existing) {
      if (!query.exec("PRAGMA user_version") || !query.next() ||
          query.value(0).toInt() != 4)
        return fail(QStringLiteral("Unsupported database version"));
    } else {
#define CREATE_V2_TABLE(T)                                                     \
  do {                                                                         \
    const QSqlError result = qx::dao::create_table<T>();                       \
    if (result.isValid())                                                      \
      return fail(result.text());                                              \
  } while (false)
      CREATE_V2_TABLE(ItemPo);
      CREATE_V2_TABLE(SubItemPo);
      CREATE_V2_TABLE(SampTypePo);
      CREATE_V2_TABLE(PeakPo);
      CREATE_V2_TABLE(FittingPo);
      CREATE_V2_TABLE(FittPointPo);
      CREATE_V2_TABLE(RangeProfilePo);
      CREATE_V2_TABLE(RangePo);
      CREATE_V2_TABLE(BindingPo);
      CREATE_V2_TABLE(RawDataPo);
#undef CREATE_V2_TABLE
      if (!query.exec("PRAGMA user_version = 4"))
        return fail(query.lastError().text());
    }
    // No database foreign keys, triggers or business uniqueness constraints.
    if (!query.exec("SELECT type, name FROM sqlite_master WHERE "
                    "type IN ('trigger','index') AND name NOT LIKE "
                    "'sqlite_autoindex_%'"))
      return fail(query.lastError().text());
    if (query.next())
      return fail(QStringLiteral("Unexpected database constraint/index: ") +
                  query.value(1).toString());
    const char *tables[] = {"t_item",          "t_sub_item", "t_samp_type",
                            "d_peak",          "d_fitting",  "d_fitt_point",
                            "d_range_profile", "t_range",    "d_binding",
                            "d_raw_data"};
    for (const char *table : tables) {
      if (!query.exec(QStringLiteral("SELECT name FROM sqlite_master "
                                     "WHERE type='table' AND name='%1'")
                          .arg(QString::fromLatin1(table))) ||
          !query.next())
        return fail(QStringLiteral("Missing table: ") +
                    QString::fromLatin1(table));
      if (!query.exec(QStringLiteral("PRAGMA foreign_key_list(%1)")
                          .arg(QString::fromLatin1(table))))
        return fail(query.lastError().text());
      if (query.next())
        return fail(QStringLiteral("Unexpected foreign key in ") +
                    QString::fromLatin1(table));
    }
    if (!query.exec("SELECT name FROM sqlite_master WHERE "
                    "name IN ('d_calibration_binding','trg_item_delete')"))
      return fail(query.lastError().text());
    if (query.next())
      return fail(QStringLiteral("Obsolete V3 database object"));
    if (reason)
      reason->clear();
    return true;
  }
};
