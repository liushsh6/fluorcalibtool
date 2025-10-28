#include "FittingPo.h"

#include <QxOrm_Impl.h>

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

inline bool serializeToBytes(const calibfit::FitModel &model, QByteArray &out) {
  calibfit::ProtoBuffer buf;
  if (!model.serialize(buf))
    return false;
  out = QByteArray(reinterpret_cast<const char *>(buf.data.data()),
                   static_cast<int>(buf.size));
  return true;
}

inline bool deserializeFromBytes(calibfit::FitModel &model,
                                 const QByteArray &in) {
  if (in.isEmpty())
    return false;
  calibfit::ProtoBuffer buf;
  if (static_cast<std::size_t>(in.size()) > buf.data.size())
    return false;
  std::memcpy(buf.data.data(), in.constData(), in.size());
  buf.size = static_cast<std::size_t>(in.size());
  return model.deserialise(buf);
}

bool FittingPo::saveModelParams(const calibfit::FitModel &model) {
  QByteArray payload;
  if (!serializeToBytes(model, payload))
    return false;
  m_calibPara = payload;
  return true;
}

FitModelPtr FittingPo::loadModelParams(int powerOnlyForPoly) const {
  // 依据当前记录的算法类型创建对应模型
  auto fm = calibfit::create(m_calibMethon, powerOnlyForPoly);
  if (!fm)
    return nullptr;
  if (!deserializeFromBytes(*fm, m_calibPara))
    return nullptr;
  return fm;
}

std::string FittingPo::modelDebugString(int powerOnlyForPoly) const {
  auto fm = loadModelParams(powerOnlyForPoly);
  return fm ? fm->toString() : std::string{};
}
