#include "JzgCtrl.h"

#include "Database/Po/ItemPo.h"
#include "Database/Po/PeakValuePo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SampPo.h"
#include "Database/Po/SampTypePo.h"
#include "QrCode/CalibrateParam.h"

JzgCtrl::JzgCtrl() {}

JzgCardData JzgCtrl::fromItemGroupPtr(ItemGroupPtr igPtr) {
  JzgCardData cardData;

  // JzgBaseInfo
  cardData.m_baseInfo.m_machineType =
      (JzgBaseInfo::MachineType)igPtr->m_deviceType;
  cardData.m_baseInfo.m_reagentLot = igPtr->m_batchNumber;
  cardData.m_baseInfo.m_reagentNo = igPtr->m_serialNumber;
  cardData.m_baseInfo.m_validDate = igPtr->m_expiration;
  cardData.m_baseInfo.m_itemId = igPtr->m_code;
  cardData.m_baseInfo.m_itemName = igPtr->m_name;

  // JzgTestPara
  cardData.m_testPara.m_isRmBase = igPtr->m_isRemoveBase;
  cardData.m_testPara.m_hatchTime = igPtr->m_incubationTime;
  cardData.m_testPara.m_peakALg = (JzgTestPara::PeakAlg)igPtr->m_peakAlgor;
  cardData.m_testPara.m_isChkMax = igPtr->m_isToTop;
  cardData.m_testPara.m_chkMaxType =
      (JzgTestPara::PeakType)igPtr->m_topPeakType;
  cardData.m_testPara.m_chkMaxThr = igPtr->m_topThreshold;
  cardData.m_testPara.m_isChkMin = igPtr->m_isToBottom;
  cardData.m_testPara.m_chkMinType =
      (JzgTestPara::PeakType)igPtr->m_bottomPeakType;
  cardData.m_testPara.m_chkMinThr = igPtr->m_bottomThreshold;
  for (auto peakPtr : igPtr->m_peakValuePtrVect) {
    if (peakPtr->m_isDelete) continue;

    auto ptr = std::make_shared<JzgPeakData>();
    ptr->m_start = peakPtr->m_startPos;
    ptr->m_end = peakPtr->m_endPos;
    ptr->m_number = peakPtr->m_number;
    cardData.m_testPara.m_peakList.append(ptr);
  }

  // JzgItemInfo
  for (auto itemPtr : igPtr->m_itemPtrVect) {
    if (itemPtr->m_isDelete) continue;

    auto ptr = std::make_shared<JzgItemInfo>();
    ptr->m_name = itemPtr->m_name;
    ptr->m_unit = itemPtr->m_unit;
    ptr->m_decimal = itemPtr->m_decimal;
    ptr->m_lineMin = itemPtr->m_lineMin;
    ptr->m_lineMax = itemPtr->m_lineMax;
    ptr->m_rangeAlg = (JzgItemInfo::RangeAlg)itemPtr->m_calcType;

    // JzgRefRange
    for (auto rangePtr : itemPtr->m_rangePtrVect) {
      if (rangePtr->m_isDelete) continue;

      auto ptr2 = std::make_shared<JzgRefRange>();
      ptr2->m_rangeMin = rangePtr->m_minValue;
      ptr2->m_rangeMax = rangePtr->m_maxValue;
      ptr2->m_label = rangePtr->m_label;
      ptr->m_refList.append(ptr2);
    }

    // JzgCalibData
    std::sort(itemPtr->m_sampPtrVect.begin(), itemPtr->m_sampPtrVect.end(),
              [](SampPtr s1, SampPtr s2) -> bool {
                return s1->m_sampTypePtr->m_id < s2->m_sampTypePtr->m_id;
              });
    for (auto sampPtr : itemPtr->m_sampPtrVect) {
      if (sampPtr->m_sampTypePtr->m_isDelete) continue;

      auto ptr3 = std::make_shared<JzgCalibData>();
      ptr3->m_sampleType =
          (JzgCalibData::SampleType)sampPtr->m_sampTypePtr->m_sampType;

      switch (sampPtr->m_calibMethon) {
        case ECalibrateMethod::FivePointLogic:
          ptr3->m_calAlgType = JzgCalibData::Logit5P;
          break;
        case ECalibrateMethod::FourPointLogic:
          ptr3->m_calAlgType = JzgCalibData::Logit4P;
          break;
        case ECalibrateMethod::FivePointExp:
          ptr3->m_calAlgType = JzgCalibData::Exp5P;
          break;
        case ECalibrateMethod::FivePointPoly:
          ptr3->m_calAlgType = JzgCalibData::Ploy5P;
          break;
        default:
          break;
      }

      auto paraVect = CalibrateParam::cvtBytes2Param(sampPtr->m_calibDataBlob);
      for (int i = 0; i < paraVect.size(); i++) {
        switch (i) {
          case 0:
            ptr3->m_K.append(paraVect[i]);
            break;
          case 1:
            ptr3->m_a.append(paraVect[i]);
            break;
          case 2:
            ptr3->m_b.append(paraVect[i]);
            break;
          case 3:
            ptr3->m_c.append(paraVect[i]);
            break;
          case 4:
            ptr3->m_r0.append(paraVect[i]);
            break;
        }
      }

      QVector<double> slobVect, reacVect;
      sampPtr->getCalibData(slobVect, reacVect);
      ptr3->m_scalerDensity = slobVect.toList();
      ptr3->m_scalerRange = reacVect.toList();

      auto slobMax = *std::max_element(slobVect.begin(), slobVect.end());
      auto reacMax = *std::max_element(reacVect.begin(), reacVect.end());

      ptr3->m_rangeMax.append(reacMax);
      ptr3->m_densityMax.append(slobMax);

      ptr->m_calList.append(ptr3);
    }

    cardData.m_itemList.append(ptr);
  }

  return cardData;
}
