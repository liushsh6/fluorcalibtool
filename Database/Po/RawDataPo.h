#ifndef RAWDATAPO_H
#define RAWDATAPO_H

#include "../Base/APo.h"
#include "Database/Po/ItemPo.h"

class APP_DLL_EXPORT RawDataPo : public APo {
  QX_PERSISTABLE_HPP(RawDataPo)

 public:
  ItemPtr m_itemPtr;  // 项目类别

  int m_solubIdx;             // 浓度索引
  SubItemPtr m_subItemPtr;    // 子项目
  SampTypePtr m_sampTypePtr;  // 样本类别

  QByteArray m_rawData;  // 原始数据
};

typedef QSharedPointer<RawDataPo> RawDataPtr;

QX_REGISTER_HPP_PO(RawDataPo, APo, 0)

#endif  // RAWDATAPO_H
