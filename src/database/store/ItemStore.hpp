#pragma once
#include <QMap>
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
#include "ItemValidator.hpp"

// Centralized SQLite write path; no DB-level foreign keys or delete triggers.
class ItemStore {
public:
  static bool save(const ItemPtr &item, QString *error = nullptr) {
    if (!prepare(item, error)) return false;
    qx::QxSession session;
    session += qx::dao::save_with_relation_recursive(
        item, qx::dao::save_mode::e_check_insert_or_update, session.database());
    return finish(session, error);
  }

  static bool saveProject(const ItemPtr &item,
                          const PeakPtrVect &peaks,
                          const SubItemPtrVect &subs,
                          const SampTypePtrVect &samples,
                          const BindingPtrVect &bindings,
                          QString *error = nullptr) {
    if (!prepare(item, error)) return false;
    qx::QxSession session;
    // Without foreign keys/triggers, deleting a sample or subitem must
    // explicitly remove its persisted wave data and binding rows.
    for (const auto &sub : subs) {
      if (!sub || sub->m_id <= 0) continue;
      if (!deleteRelated(session, "DELETE FROM d_raw_data WHERE sub_item_id = ?",
                         sub->m_id, error) ||
          !deleteRelated(session, "DELETE FROM d_binding WHERE sub_item_id = ?",
                         sub->m_id, error)) {
        session.rollback();
        return false;
      }
    }
    for (const auto &sample : samples) {
      if (!sample || sample->m_id <= 0) continue;
      if (!deleteRelated(session, "DELETE FROM d_raw_data WHERE samp_type_id = ?",
                         sample->m_id, error) ||
          !deleteRelated(session, "DELETE FROM d_binding WHERE samp_type_id = ?",
                         sample->m_id, error)) {
        session.rollback();
        return false;
      }
    }
    BindingPtrVect deletedBindings;
    for (const auto &v : bindings) if (v && v->m_id > 0) deletedBindings.append(v);
    if (!deletedBindings.isEmpty())
      session += qx::dao::destroy_by_id(deletedBindings);
    PeakPtrVect deletedPeaks;
    for (const auto &v : peaks) if (v && v->m_id > 0) deletedPeaks.append(v);
    if (session.isValid() && !deletedPeaks.isEmpty())
      session += qx::dao::destroy_by_id(deletedPeaks);
    SubItemPtrVect deletedSubs;
    for (const auto &v : subs) if (v && v->m_id > 0) deletedSubs.append(v);
    if (session.isValid() && !deletedSubs.isEmpty())
      session += qx::dao::destroy_by_id(deletedSubs);
    SampTypePtrVect deletedSamples;
    for (const auto &v : samples) if (v && v->m_id > 0) deletedSamples.append(v);
    if (session.isValid() && !deletedSamples.isEmpty())
      session += qx::dao::destroy_by_id(deletedSamples);
    if (session.isValid())
      session += qx::dao::save_with_relation_recursive(
          item, qx::dao::save_mode::e_check_insert_or_update, session.database());
    return finish(session, error);
  }

  static bool saveCalibration(const ItemPtr &item,
                              const QMap<QString, FittPointPtrVect> &points,
                              const FittingPtrVect &fittings,
                              const RangePtrVect &ranges,
                              const RangeProfilePtrVect &profiles,
                              const BindingPtrVect &bindings,
                              QString *error = nullptr) {
    if (!prepare(item, error)) return false;
    qx::QxSession session;
    // Replaces the old SQLite delete triggers; changes remain atomic.
    for (const auto &fit : fittings) {
      if (!fit || fit->m_id <= 0) continue;
      if (!deleteRelated(session, "DELETE FROM d_fitt_point WHERE fitting_id = ?",
                         fit->m_id, error) ||
          !deleteRelated(session, "DELETE FROM d_binding WHERE fitting_id = ?",
                         fit->m_id, error)) {
        session.rollback();
        return false;
      }
    }
    for (const auto &profile : profiles) {
      if (!profile || profile->m_id <= 0) continue;
      if (!deleteRelated(session,
                         "DELETE FROM t_range WHERE range_profile_id = ?",
                         profile->m_id, error) ||
          !deleteRelated(session,
                         "DELETE FROM d_binding WHERE range_profile_id = ?",
                         profile->m_id, error)) {
        session.rollback();
        return false;
      }
    }
    FittPointPtrVect deletedPoints;
    for (auto it = points.cbegin(); it != points.cend(); ++it)
      for (const auto &v : it.value())
        if (v && v->m_id > 0) deletedPoints.append(v);
    if (!deletedPoints.isEmpty())
      session += qx::dao::destroy_by_id(deletedPoints);
    BindingPtrVect deletedBindings;
    for (const auto &v : bindings) if (v && v->m_id > 0) deletedBindings.append(v);
    if (session.isValid() && !deletedBindings.isEmpty())
      session += qx::dao::destroy_by_id(deletedBindings);
    RangePtrVect deletedRanges;
    for (const auto &v : ranges) if (v && v->m_id > 0) deletedRanges.append(v);
    if (session.isValid() && !deletedRanges.isEmpty())
      session += qx::dao::destroy_by_id(deletedRanges);
    RangeProfilePtrVect deletedProfiles;
    for (const auto &v : profiles) if (v && v->m_id > 0) deletedProfiles.append(v);
    if (session.isValid() && !deletedProfiles.isEmpty())
      session += qx::dao::destroy_by_id(deletedProfiles);
    FittingPtrVect deletedFittings;
    for (const auto &v : fittings) if (v && v->m_id > 0) deletedFittings.append(v);
    if (session.isValid() && !deletedFittings.isEmpty())
      session += qx::dao::destroy_by_id(deletedFittings);
    if (session.isValid())
      session += qx::dao::save_with_relation_recursive(
          item, qx::dao::save_mode::e_check_insert_or_update, session.database());
    return finish(session, error);
  }

  // Explicit software cascade. Reagent removal is atomic and removes PC
  // debug waves/fit points as well as the runtime configuration records.
  static bool removeItem(long id, QString *error = nullptr) {
    if (id <= 0) return report(error, QStringLiteral("Invalid item ID"));
    qx::QxSession session;
    if (!session.isValid())
      return report(error, session.lastError().text());
    QSqlDatabase *database = session.database();
    if (!database) {
      session.rollback();
      return report(error, QStringLiteral("No transaction database"));
    }
    const char *statements[] = {
      "DELETE FROM d_raw_data WHERE item_id = ?",
      "DELETE FROM d_binding WHERE item_id = ?",
      "DELETE FROM t_range WHERE range_profile_id IN ("
        "SELECT id FROM d_range_profile WHERE item_id = ?)",
      "DELETE FROM d_fitt_point WHERE fitting_id IN ("
        "SELECT id FROM d_fitting WHERE item_id = ?)",
      "DELETE FROM d_fitting WHERE item_id = ?",
      "DELETE FROM d_range_profile WHERE item_id = ?",
      "DELETE FROM d_peak WHERE item_id = ?",
      "DELETE FROM t_sub_item WHERE item_id = ?",
      "DELETE FROM t_samp_type WHERE item_id = ?",
      "DELETE FROM t_item WHERE id = ?",
    };
    for (const char *sql : statements) {
      QSqlQuery query(*database);
      if (!query.prepare(QString::fromLatin1(sql))) {
        const auto reason = query.lastError().text();
        session.rollback();
        return report(error, reason);
      }
      query.addBindValue(static_cast<qlonglong>(id));
      if (!query.exec()) {
        const auto reason = query.lastError().text();
        session.rollback();
        return report(error, reason);
      }
    }
    return finish(session, error);
  }

private:
  static bool deleteRelated(qx::QxSession &session, const char *sql,
                            long id, QString *error) {
    QSqlDatabase *database = session.database();
    if (!database) return report(error, QStringLiteral("Missing transaction database"));
    QSqlQuery query(*database);
    if (!query.prepare(QString::fromLatin1(sql)))
      return report(error, query.lastError().text());
    query.addBindValue(static_cast<qlonglong>(id));
    if (!query.exec())
      return report(error, query.lastError().text());
    return true;
  }
  static bool report(QString *error, const QString &message) {
    if (error) *error = message;
    return false;
  }
  static bool prepare(const ItemPtr &item, QString *error) {
    const auto validation = ItemValidator::check(item);
    if (!validation.isEmpty()) return report(error, validation);
    for (int i = 0; i < item->m_subItemPtrVect.size(); ++i) {
      const auto &sub = item->m_subItemPtrVect[i];
      if (sub) {
        sub->m_sortOrder = static_cast<quint32>(i);
        sub->m_itemPtr = item;
      }
    }
    for (const auto &fit : item->m_fittingPtrVect) {
      if (!fit) continue;
      fit->m_itemPtr = item;
      for (int i = 0; i < fit->m_fittingPointVect.size(); ++i) {
        const auto &point = fit->m_fittingPointVect[i];
        if (point) {
          point->m_sortOrder = static_cast<quint32>(i);
          point->m_fittingPtr = fit;
        }
      }
    }
    for (const auto &profile : item->m_rangeProfilePtrVect) {
      if (!profile) continue;
      profile->m_itemPtr = item;
      for (int i = 0; i < profile->m_rangePtrVect.size(); ++i) {
        const auto &range = profile->m_rangePtrVect[i];
        if (range) {
          range->m_sortOrder = static_cast<quint32>(i);
          range->m_rangeProfilePtr = profile;
        }
      }
    }
    if (error) error->clear();
    return true;
  }
  static bool finish(qx::QxSession &session, QString *error) {
    if (!session.isValid() || !session.commit()) {
      const auto reason = session.lastError().text();
      session.rollback();
      return report(error, reason.isEmpty() ? QStringLiteral("SQLite transaction failed") : reason);
    }
    if (error) error->clear();
    return true;
  }
};
