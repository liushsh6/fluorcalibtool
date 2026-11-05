#ifndef FITTPOINTPO_H
#define FITTPOINTPO_H

#include "FittingPo.h"

class APP_DLL_EXPORT FittPointPo : public APo {
  QX_PERSISTABLE_HPP(FittPointPo)

 public:
  ~FittPointPo() { LOG_DEBUG << "~FittPointPo()"; }

 public:
  double m_solubility; /** 浓度 **/
  double m_reactivity; /** 反应度 **/
  quint32 m_sortOrder = 0; /** 原始拟合点顺序 **/

  FittingPtr m_fittingPtr; /** 对应的项目 **/
};

QX_REGISTER_HPP_PO(FittPointPo, APo, 0)

typedef QSharedPointer<FittPointPo> FittPointPtr;

#endif  // FITTPOINTPO_H

// reactivity
