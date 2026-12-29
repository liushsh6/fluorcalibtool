#include "ItemProtoMapper.h"
#include "database/calibfit/core/ItemLimits.hpp"
#include "database/calibfit/iface/PcModelAdapter.hpp"
#include "database/item/ItemValidation.h"
#include <QCoreApplication>
#include <QHash>
#include <QSet>
#include <climits>
#include <limits>
namespace {
QString text(const std::string &s) {
  return QString::fromUtf8(s.data(), int(s.size()));
}
std::string utf8(const QString &s) {
  const auto b = s.toUtf8();
  return {b.constData(), size_t(b.size())};
}
bool fail(QString *e, const QString &s) {
  if (e)
    *e = s;
  return false;
}
template <class T> int index(const QVector<T> &v, EntityId id) {
  for (int i = 0; i < v.size(); ++i)
    if (v[i].id == id)
      return i;
  return -1;
}
} // namespace
bool ItemProtoMapper::toProto(const ItemPo &d, fluor::ItemPackage &out,
                              QString *error) {
  const auto validation = validateItem(d, ValidationMode::Export);
  if (!validation)
    return fail(error, validation.userMessage());
  fluor::ItemPackage p;
  auto *m = p.mutable_item();
  m->set_devicetype(int(d.deviceType));
  m->set_name(utf8(d.name));
  m->set_code(utf8(d.code));
  m->set_batchnumber(utf8(d.batchNumber));
  m->set_serialnumber(int32_t(d.serialNumber));
  m->set_expiration(d.expiration.year() * 10000 + d.expiration.month() * 100 +
                    d.expiration.day());
  m->set_isremovebase(d.isRemoveBase);
  m->set_incubationtime(uint32_t(d.incubationTime));
  m->set_peakalgor(int(d.peakAlgor));
  m->set_istotop(d.isToTop);
  m->set_topthreshold(uint32_t(d.topThreshold));
  m->set_toppeaktype(int(d.topPeakType));
  m->set_istobottom(d.isToBottom);
  m->set_bottomthreshold(uint32_t(d.bottomThreshold));
  m->set_bottompeaktype(int(d.bottomPeakType));
  m->set_collectingpoints(uint32_t(d.collectingPoints));
  for (const auto &s : d.sampleTypes)
    m->add_samptypes(int(s.sampleType));
  for (const auto &s : d.subItems) {
    auto *t = m->add_subitems();
    t->set_name(utf8(s.name));
    t->set_unit(utf8(s.unit));
    t->set_decimal(uint32_t(s.decimal));
    t->set_hideconcentration(s.hideConcentration);
    t->set_p1(uint32_t(s.p1));
    t->set_p2(uint32_t(s.p2));
    t->set_p3(uint32_t(s.p3));
    t->set_formulatype(uint32_t(s.formulaType));
  }
  for (const auto &s : d.peaks) {
    auto *t = m->add_peaks();
    t->set_peaktype(int(s.peakType));
    t->set_startpos(uint32_t(s.startPos));
    t->set_endpos(uint32_t(s.endPos));
    t->set_number(uint32_t(s.number));
  }
  QSet<EntityId> usedCurves, usedProfiles;
  for (const auto &b : d.bindings) {
    if (b.empty())
      continue;
    usedCurves.insert(b.curveId);
    usedProfiles.insert(b.rangeProfileId);
  }
  QHash<EntityId, int> curveIndices, profileIndices;
  // Preserve library order while sharing one wire entry per referenced entity.
  for (const auto &c : d.curves) {
    if (!usedCurves.contains(c.id))
      continue;
    curveIndices.insert(c.id, p.fittings_size());
    calibfit::PcModelAdapter model;
    if (!c.coefficients ||
        !model.create(calibfit::FittingAlgo(c.method), *c.coefficients))
      return fail(error, "Invalid calibration coefficients");
    model.setDomain(c.lineMin, c.lineMax);
    if (!model.toProto(*p.add_fittings()))
      return fail(error, "Cannot serialize calibration");
    auto *details = p.mutable_details()->add_curves();
    details->set_name(utf8(c.name));
    for (const auto &point : c.points) {
      auto *row = details->add_points();
      if (point.empty()) {
        row->set_empty(true);
      } else {
        row->set_concentration(point.concentration.toDouble());
        row->set_response(point.response.toDouble());
      }
    }
  }
  for (const auto &r : d.rangeProfiles) {
    if (!usedProfiles.contains(r.id))
      continue;
    profileIndices.insert(r.id, p.rangeprofiles_size());
    p.mutable_details()->add_rangeprofilenames(utf8(r.name));
    auto *t = p.add_rangeprofiles();
    for (const auto &s : r.ranges) {
      auto *u = t->add_ranges();
      u->set_minvalue(float(s.minValue));
      u->set_maxvalue(float(s.maxValue));
      u->set_label(utf8(s.label));
      u->set_tag(utf8(s.tag));
      u->set_isnormal(s.isNormal);
    }
  }
  for (const auto &b : d.bindings) {
    if (b.empty())
      continue;
    auto *t = p.add_bindings();
    t->set_subitemindex(uint32_t(index(d.subItems, b.subItemId)));
    t->set_samptypeindex(uint32_t(index(d.sampleTypes, b.sampleTypeId)));
    t->set_fittingindex(uint32_t(curveIndices.value(b.curveId)));
    t->set_rangeprofileindex(uint32_t(profileIndices.value(b.rangeProfileId)));
    t->set_calibrationfactor(b.calibrationFactor);
  }
  out = std::move(p);
  if (error)
    error->clear();
  return true;
}
bool ItemProtoMapper::fromProto(const fluor::ItemPackage &p, ItemPo &out,
                                QString *error) {
  if (!p.has_item())
    return fail(error, "Missing item");
  using L = calibfit::ItemLimits;
  if (p.item().subitems_size() > int(L::max_sub_items) ||
      p.item().samptypes_size() > int(L::max_sample_types) ||
      p.item().peaks_size() > int(L::max_peaks) ||
      p.fittings_size() > int(L::max_fittings) ||
      p.rangeprofiles_size() > int(L::max_range_profiles) ||
      p.bindings_size() > int(L::max_bindings))
    return fail(error, "ItemPackage exceeds protocol capacities");
  if (p.has_details() &&
      (p.details().curves_size() != p.fittings_size() ||
       p.details().rangeprofilenames_size() != p.rangeprofiles_size()))
    return fail(error, "Calibration details do not match package libraries");
  for (const auto &r : p.rangeprofiles())
    if (r.ranges_size() > int(L::max_ranges))
      return fail(error, "RangeProfilePo exceeds protocol capacity");
  ItemPo d;
  TemporaryIdAllocator ids;
  d.id = ids.next();
  const auto &m = p.item();
  d.deviceType = qint64(DeviceType(m.devicetype()));
  d.name = text(m.name());
  d.code = text(m.code());
  d.batchNumber = text(m.batchnumber());
  d.serialNumber = m.serialnumber();
  const int date = m.expiration();
  d.expiration = QDate(date / 10000, (date / 100) % 100, date % 100);
  d.isRemoveBase = m.isremovebase();
  d.incubationTime = m.incubationtime();
  d.peakAlgor = qint64(PeakAlgor(m.peakalgor()));
  d.isToTop = m.istotop();
  d.topThreshold = m.topthreshold();
  d.topPeakType = qint64(PeakType(m.toppeaktype()));
  d.isToBottom = m.istobottom();
  d.bottomThreshold = m.bottomthreshold();
  d.bottomPeakType = qint64(PeakType(m.bottompeaktype()));
  if (m.collectingpoints() > uint32_t(std::numeric_limits<int>::max()))
    return fail(error, "collectingPoints overflow");
  d.collectingPoints = int(m.collectingpoints());
  for (auto s : m.samptypes())
    d.sampleTypes.append({ids.next(), SampType(s)});
  for (const auto &s : m.subitems()) {
    if (s.formulatype() >= uint32_t(FormulaType::Count))
      return fail(error, "Invalid formula type");
    if (s.decimal() > uint32_t(std::numeric_limits<int>::max()))
      return fail(error, "decimal overflow");
    SubItemPo t;
    t.id = ids.next();
    t.name = text(s.name());
    t.unit = text(s.unit());
    t.decimal = int(s.decimal());
    t.hideConcentration = s.hideconcentration();
    t.p1 = qint64(PeakType(s.p1()));
    t.p2 = qint64(PeakType(s.p2()));
    t.p3 = qint64(PeakType(s.p3()));
    t.formulaType = qint64(FormulaType(s.formulatype()));
    d.subItems.append(t);
  }
  for (const auto &s : m.peaks()) {
    if (s.startpos() > uint32_t(INT_MAX) || s.endpos() > uint32_t(INT_MAX) ||
        s.number() > uint32_t(INT_MAX))
      return fail(error, "peak unsigned overflow");
    d.peaks.append({PeakType(s.peaktype()), int(s.startpos()), int(s.endpos()),
                    int(s.number())});
  }
  for (const auto &s : p.fittings()) {
    calibfit::PcModelAdapter model;
    if (!model.createFromProto(s))
      return fail(error, "Invalid fitting payload");
    FittingPo c;
    c.id = ids.next();
    if (p.has_details()) {
      const auto &details = p.details().curves(d.curves.size());
      if (details.points_size() > int(L::max_points))
        return fail(error, "Too many fitting points");
      c.name = text(details.name());
      for (const auto &row : details.points()) {
        if (row.empty() && (row.concentration() != 0 || row.response() != 0))
          return fail(error, "Unexpected values in empty fitting row");
        c.points.append(row.empty()
                            ? FittPointPo()
                            : FittPointPo(row.concentration(), row.response()));
      }
    } else {
      c.name = QCoreApplication::translate("ItemProtoMapper", "导入曲线 %1")
                   .arg(d.curves.size() + 1);
    }
    c.method = qint64(model.algo());
    model.getDomain(c.lineMin, c.lineMax);
    c.coefficients = model.coefficients();
    if (c.method == qint64(calibfit::FittingAlgo::Poly))
      c.degree = int(model.polynomialDegree());
    for (double v : model.breakpoints())
      c.breakpoints.append(v);
    d.curves.append(c);
  }
  for (const auto &s : p.rangeprofiles()) {
    RangeProfilePo r;
    r.id = ids.next();
    r.name =
        p.has_details()
            ? text(p.details().rangeprofilenames(d.rangeProfiles.size()))
            : QCoreApplication::translate("ItemProtoMapper", "导入范围 %1")
                  .arg(d.rangeProfiles.size() + 1);
    for (const auto &t : s.ranges())
      r.ranges.append(
          {t.minvalue(), t.maxvalue(), text(t.label()), t.isnormal(),
           text(t.tag())});
    d.rangeProfiles.append(r);
  }
  for (const auto &b : p.bindings()) {
    if (b.subitemindex() >= uint32_t(d.subItems.size()) ||
        b.samptypeindex() >= uint32_t(d.sampleTypes.size()) ||
        b.fittingindex() >= uint32_t(d.curves.size()) ||
        b.rangeprofileindex() >= uint32_t(d.rangeProfiles.size()))
      return fail(error, "Invalid binding index");
    d.bindings.append(
        {d.subItems[int(b.subitemindex())].id,
         d.sampleTypes[int(b.samptypeindex())].id,
         d.curves[int(b.fittingindex())].id,
         d.rangeProfiles[int(b.rangeprofileindex())].id,
         b.calibrationfactor()});
  }
  const auto valid = validateItem(d, ValidationMode::Export);
  if (!valid)
    return fail(error, valid.userMessage());
  out = std::move(d);
  if (error)
    error->clear();
  return true;
}
