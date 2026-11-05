#ifndef SUBITEMPO_H
#define SUBITEMPO_H

#include <QObject>

#include "../base/APo.h"
#include "ItemPo.h"

class APP_DLL_EXPORT SubItemPo : public APo {
  QX_PERSISTABLE_HPP(SubItemPo)

public:
  ~SubItemPo() { LOG_DEBUG << "~SubItemPo()"; }

public:
  QString m_name = "Item"; /** 项目名称 **/
  QString m_unit;          /** 单位 **/
  quint32 m_decimal = 2;   /** 小数位数 **/
  quint32 m_flags = 0;     /** 标志位：bit0 为检测类型（0 定性，1 定量） **/
  quint32 m_sortOrder = 0; /** 子项目的显示顺序 **/

  PeakType m_p1 = PeakType::PT_C; /** P1映射关系 **/
  PeakType m_p2 = PeakType::PT_T1; /** P2映射关系 **/
  PeakType m_p3 = PeakType::PT_T2; /** P3映射关系 **/
  FormulaType m_formulaType = FormulaType::P1OverP2; /** 幅值计算公式 **/

  ItemPtr m_itemPtr;           /** 所属项目组 **/
};

QX_REGISTER_HPP_PO(SubItemPo, APo, 0)

typedef QSharedPointer<SubItemPo> SubItemPoPtr;

#endif // SUBITEMPO_H
