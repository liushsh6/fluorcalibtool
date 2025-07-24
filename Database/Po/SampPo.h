#ifndef SAMPPO_H
#define SAMPPO_H

#include <QObject>

#include "../Base/APo.h"
#include "SampTypePo.h"
#include "SubItemPo.h"

class APP_DLL_EXPORT SampPo : public APo {
  QX_PERSISTABLE_HPP(SampPo)

 public:
  void setCalibData(const QVector<double> &slobVect,
                    const QVector<double> &reacVect);
  void getCalibData(QVector<double> &slobVect, QVector<double> &reacVect);

  QByteArray m_calibDataBlob; /** {浓度,反应度}列表 **/

 public:
  ECalibrateMethod m_calibMethon; /** 定标方法 **/
  /** @brief: 定标参数，多个double组成的blob **/
  QByteArray m_calParam; /** 定标参数 **/

  SubItemPtr m_itemPtr;      /** 对应的项目 **/
  SampTypePtr m_sampTypePtr; /** 对应的样本 **/

  // CalibDataPtrVect m_calibDataPtrVect; /** 定标数据 1->n **/
};

QX_REGISTER_HPP_PO(SampPo, APo, 0)

typedef QSharedPointer<SampPo> SampPtr;

#endif  // SAMPPO_H
