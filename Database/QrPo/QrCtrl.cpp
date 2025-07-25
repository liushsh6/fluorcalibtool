#include "QrCtrl.h"

#include <cstring>
#include <string>

#include "Database/Po/PeakPo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/FittingPo.h"
#include "Database/Po/SubItemPo.h"
#include "Public/QrCode/CalibrateParam.h"

#if 0

void QrCtrl::convertItemToQrModel(const ItemPtr &src, QrModel &dst) {
  // 1) 机型、批次号、序列号、过期时间
  dst.m_deviceType = static_cast<DeviceType>(src->m_deviceType);
  strncpy(dst.m_batchNumber, src->m_batchNumber.toUtf8().constData(), 20);
  dst.m_serialNumber = src->m_serialNumber;
  dst.m_expiration = src->m_expiration.toJulianDay();  // 假设是 int (YYYYMMDD)
  dst.m_hatchTime = src->m_incubationTime;
  dst.m_collectCount = src->m_collectingPoints;

  // 2) 项目代号 / 名称
  strncpy(dst.m_code, src->m_code.toUtf8().constData(), 20);
  strncpy(dst.m_name, src->m_name.toUtf8().constData(), 20);

  // 3) 是否去底、峰值算法
  dst.m_isRemoveBase = static_cast<uint8_t>(src->m_isToBottom);
  dst.m_peakAlgor = static_cast<PeakAlgor>(src->m_bottomPeakType);

  // 4) 峰值列表
  dst.m_peakLen = 0;
  for (auto ptr : src->m_peakValuePtrVect) {
    if (!ptr->m_isDelete) dst.m_peakLen++;
  }
  for (int i = 0; i < dst.m_peakLen; ++i) {
    const PeakValuePtr &pv = src->m_peakValuePtrVect[i];
    dst.m_peakList[i].m_startPos = pv->m_startPos;
    dst.m_peakList[i].m_endPos = pv->m_endPos;
    dst.m_peakList[i].m_number = pv->m_number;
  }

  // 5) 项目列表
  dst.m_itemLen = 0;
  for (auto ptr : src->m_itemPtrVect) {
    if (!ptr->m_isDelete) dst.m_itemLen++;
  }
  for (int i = 0; i < dst.m_itemLen; ++i) {
    const ItemPtr &ip = src->m_itemPtrVect[i];
    QrItem &it = dst.m_itemList[i];

    // 基本字段
    std::strncpy(it.m_name, ip->m_name.toUtf8().constData(), 20);
    std::strncpy(it.m_unit, ip->m_unit.toUtf8().constData(), 20);
    it.m_decimal = ip->m_decimal;
    it.m_calcType = static_cast<CalculateType>(ip->m_calcType);

    // 范围标准
    it.m_rangeLen = 0;
    for (auto ptr : ip->m_rangePtrVect) {
      if (!ptr->m_isDelete) it.m_rangeLen++;
    }
    for (int j = 0; j < it.m_rangeLen; ++j) {
      const RangePtr &rp = ip->m_rangePtrVect[j];
      it.m_rangList[j].m_minValue = rp->m_minValue;
      it.m_rangList[j].m_maxValue = rp->m_maxValue;
      std::strncpy(it.m_rangList[j].m_label, rp->m_label.toUtf8().constData(),
                   20);
    }

    // 样本数据
    it.m_sampLen = 0;
    for (auto ptr : ip->m_sampPtrVect) {
      if (!ptr->m_sampTypePtr->m_isDelete) it.m_sampLen++;
    }
    for (int j = 0; j < it.m_sampLen; ++j) {
      const SampPtr &sp = ip->m_sampPtrVect[j];
      QrSample &qs = it.m_sampList[j];

      // 样本类别 & 定标方法
      qs.m_sampType = static_cast<SampType>(sp->m_sampTypePtr->m_sampType);
      qs.m_calibMethon = static_cast<ECalibrateMethod>(sp->m_calibMethon);

      // 读取 5 个 double 校准参数
      auto paraDoubleVect = CalibrateParam::cvtBytes2Param(sp->m_calParam);
      if (paraDoubleVect.size() <= 5) {
        qs.m_paraLen = paraDoubleVect.size();
        for (int i = 0; i < paraDoubleVect.size(); i++) {
          qs.m_paraList[i] = paraDoubleVect[i];
        }
      }
    }
  }
}

#endif
