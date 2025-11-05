#include "FittingPo.h"

#include <QxOrm_Impl.h>

#include <array>
#include <algorithm>

#include "../Base/precompiled.h"
#include "FittPointPo.h"

QX_REGISTER_CPP_PO(FittingPo)
QX_PERSISTABLE_CPP(FittingPo)

namespace qx {

template <> void register_class(QxClass<FittingPo> &t) {
  t.setName("d_fitting");

  // t.data(&FittingPo::m_sampIndex, "samp_index");
  t.data(&FittingPo::m_calibMethon, "calib_methon");

  t.data(&FittingPo::m_deviationR, "deviation_r");
  t.data(&FittingPo::m_calibPara, "calib_para");
  t.relationOneToMany(&FittingPo::m_fittingPointVect, "list_fitting_point",
                      "fitting_id");

  t.relationManyToOne(&FittingPo::m_subItemPtr, "sub_item_id");
  t.relationManyToOne(&FittingPo::m_sampTypePtr, "samp_type_id");
}

} // namespace qx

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

bool FittingPo::saveModelHolder(const calibfit::ModelHolder &holder) {
  std::array<uint8_t, calibfit::Limits::max_proto_bytes> buffer{};
  const size_t written = holder.serialize(buffer.data(), buffer.size());
  if (written == 0)
    return false;
  m_calibMethon = holder.algo();
  m_calibPara = QByteArray(reinterpret_cast<const char *>(buffer.data()),
                           static_cast<int>(written));
  return true;
}

bool FittingPo::loadModelHolder(calibfit::ModelHolder &holder) const {
  if (!holder.set_algo_type(m_calibMethon))
    return false;
  if (m_calibPara.isEmpty())
    return false;
  const size_t payloadSize = static_cast<size_t>(m_calibPara.size());
  if (payloadSize > calibfit::Limits::max_proto_bytes)
    return false;
  return holder.deserialize(
      reinterpret_cast<const uint8_t *>(m_calibPara.constData()), payloadSize);
}

bool FittingPo::saveModelParams(const calibfit::FitModel &model) {
  calibfit::ProtoBuffer buf;
  if (!model.serialize(buf))
    return false;
  calibfit::ModelHolder holder;
  if (!holder.set_algo_type(model.algo()))
    return false;
  if (!holder.deserialize(buf.data.data(), buf.size))
    return false;
  return saveModelHolder(holder);
}

FitModelPtr FittingPo::loadModelParams() const {
  calibfit::ModelHolder holder;
  if (!loadModelHolder(holder))
    return nullptr;

  auto fm = calibfit::create(holder.algo());
  if (!fm)
    return nullptr;

  calibfit::ProtoBuffer buf;
  const size_t written = holder.serialize(buf.data.data(), buf.data.size());
  if (written == 0)
    return nullptr;
  buf.size = written;
  if (!fm->deserialise(buf))
    return nullptr;
  return fm;
}

std::string FittingPo::modelDebugString() const {
  auto fm = loadModelParams();
  return fm ? fm->toString() : std::string{};
}
