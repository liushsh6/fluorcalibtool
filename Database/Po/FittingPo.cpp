#include "FittingPo.h"

#include <QxOrm_Impl.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <vector>

#include "../Base/precompiled.h"
#include "FittPointPo.h"

QX_REGISTER_CPP_PO(FittingPo)
QX_PERSISTABLE_CPP(FittingPo)

namespace qx {

template <> void register_class(QxClass<FittingPo> &t) {
  t.setName("d_fitting");

  // t.data(&FittingPo::m_sampIndex, "samp_index");
  t.data(&FittingPo::m_calibMethod, "calib_method");

  t.data(&FittingPo::m_lineMin, "line_min");
  t.data(&FittingPo::m_lineMax, "line_max");

  t.data(&FittingPo::m_deviationR, "deviation_r");
  t.data(&FittingPo::m_calibPara, "calib_para");
  t.relationOneToMany(&FittingPo::m_fittingPointVect, "list_fitting_point",
                      "fitting_id");

  t.relationManyToOne(&FittingPo::m_subItemPtr, "sub_item_id");
  t.relationManyToOne(&FittingPo::m_sampTypePtr, "samp_type_id");
}

} // namespace qx

bool FittingPo::fromCalibModel(const calibfit::PcModelAdapter &adapter) {
  calibfit::PcModelAdapter::ProtoFitting proto;
  if (!adapter.toProto(proto))
    return false;
  std::vector<uint8_t> bytes;
  if (!adapter.serialize(bytes))
    return false;
  if (bytes.size() > calibfit::Limits::max_proto_bytes)
    return false;

  m_lineMin = proto.linemin();
  m_lineMax = proto.linemax();
  m_calibMethod = static_cast<calibfit::FittingAlgo>(proto.method());
  m_calibPara = QByteArray(reinterpret_cast<const char *>(bytes.data()),
                           static_cast<int>(bytes.size()));
  m_deviationR = adapter.calculate_deviation_r();

  return true;
}

std::shared_ptr<calibfit::PcModelAdapter> FittingPo::toCalibModel() const {
  if (m_calibPara.isEmpty())
    return {};

  const std::size_t payloadSize = static_cast<std::size_t>(m_calibPara.size());
  if (payloadSize > calibfit::Limits::max_proto_bytes)
    return {};

  auto adapter = std::make_shared<calibfit::PcModelAdapter>();
  std::vector<uint8_t> bytes(payloadSize);
  std::memcpy(bytes.data(), m_calibPara.constData(), payloadSize);
  if (!adapter->create(m_calibMethod, std::move(bytes)))
    return {};

  adapter->setDomain(m_lineMin, m_lineMax);

  return adapter;
}

void FittingPo::setCalibData(const std::vector<double> &xVect,
                             const std::vector<double> &yVect) {
  const auto count = std::min(xVect.size(), yVect.size());
  const int intCount = static_cast<int>(count);
  m_fittingPointVect.resize(intCount);
  for (int i = 0; i < intCount; ++i) {
    auto &point = m_fittingPointVect[i];
    if (point.isNull()) {
      point = QSharedPointer<FittPointPo>::create();
    }
    const auto idx = static_cast<size_t>(i);
    point->m_solubility = xVect[idx];
    point->m_reactivity = yVect[idx];
  }
}

void FittingPo::getCalibData(std::vector<double> &xVect,
                             std::vector<double> &yVect) {
  xVect.clear();
  yVect.clear();
  xVect.reserve(static_cast<size_t>(m_fittingPointVect.size()));
  yVect.reserve(static_cast<size_t>(m_fittingPointVect.size()));
  for (const auto &point : m_fittingPointVect) {
    if (point.isNull())
      continue;
    xVect.push_back(point->m_solubility);
    yVect.push_back(point->m_reactivity);
  }
}
