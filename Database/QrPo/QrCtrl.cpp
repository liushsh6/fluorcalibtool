#include "QrCtrl.h"

#include <cstring>
#include <string>

#include <algorithm>

#include "Algorithm/Fitting/AlgoAgent.h"
#include "Algorithm/Fitting/Interface/FitModel.h"
#include "Database/Po/FittingPo.h"
#include "Database/Po/PeakPo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SubItemPo.h"

#if 1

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
  for (auto ptr : src->m_peakPtrVect) {
    dst.m_peakLen++;
  }
  for (int i = 0; i < dst.m_peakLen; ++i) {
    const PeakPtr &pv = src->m_peakPtrVect[i];
    dst.m_peakList[i].m_startPos = pv->m_startPos;
    dst.m_peakList[i].m_endPos = pv->m_endPos;
    dst.m_peakList[i].m_number = pv->m_number;
  }

  // 5) 项目列表
  dst.m_itemLen = 0;
  for (auto ptr : src->m_subItemPtrVect) {
    dst.m_itemLen++;
  }
  for (int i = 0; i < dst.m_itemLen; ++i) {
    const SubItemPtr &siPtr = src->m_subItemPtrVect[i];
    QrItem &it = dst.m_itemList[i];

    // 基本字段
    std::strncpy(it.m_name, siPtr->m_name.toUtf8().constData(), 20);
    std::strncpy(it.m_unit, siPtr->m_unit.toUtf8().constData(), 20);
    it.m_decimal = siPtr->m_decimal;
    it.m_calcType = static_cast<CalculateType>(siPtr->m_calcType);

    // 范围标准
    it.m_rangeLen = 0;
    for (auto ptr : siPtr->m_rangePtrVect) {
      it.m_rangeLen++;
    }
    for (int j = 0; j < it.m_rangeLen; ++j) {
      const RangePtr &rp = siPtr->m_rangePtrVect[j];
      it.m_rangList[j].m_minValue = rp->m_minValue;
      it.m_rangList[j].m_maxValue = rp->m_maxValue;
      std::strncpy(it.m_rangList[j].m_label, rp->m_label.toUtf8().constData(),
                   20);
    }

    // 样本数据
    auto fits = src->calibrationsForSubItem(siPtr->m_id);
    it.m_sampLen = std::min<int>(fits.size(), 3);
    for (int j = 0; j < it.m_sampLen; ++j) {
      const FittingPtr &sp = fits[j];
      QrSample &qs = it.m_sampList[j];

      // 样本类别 & 定标方法
      qs.m_sampType = static_cast<SampType>(sp->m_sampTypePtr->m_sampType);
      qs.m_calibMethon = sp->m_calibMethon;

      // 定标参数
      auto fitModel = calib::create(qs.m_calibMethon);
      if (fitModel->deserialise(sp->m_calibPara)) {
        // TODO:这里要改成支持全部算法
        qs.m_paraLen = 0;
        for (int i = 0; i < 5; i++) {
          qs.m_paraList[i] = i;
        }

      } else {
        qs.m_paraLen = 0;
        for (int i = 0; i < 5; i++) {
          qs.m_paraList[i] = 0;
        }
      }

      //  读取 5 个 double 校准参数
      // sp->m_calibPara;
      auto fitPtr = calib::create(sp->m_calibMethon);
      if (fitPtr->deserialise(sp->m_calibPara)) {
        auto paramStr = fitPtr->params();
        auto paramList = paramStr.split(",");
        qs.m_paraLen = paramList.length() < 50 ? paramList.length() : 50;
        for (int i = 0; i < paramList.length(); i++) {
          qs.m_paraList[i] = paramList[i].toDouble();
        }
      }

      // auto paraDoubleVect = CalibrateParam::cvtBytes2Param(sp->m_calibPara);
      // if (paraDoubleVect.size() <= 5) {
      // qs.m_paraLen = paraDoubleVect.size();
      // for (int i = 0; i < paraDoubleVect.size(); i++) {
      //   qs.m_paraList[i] = paraDoubleVect[i];
      // }
      // }
    }
  }
}

#endif
