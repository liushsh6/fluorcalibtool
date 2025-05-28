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
          ptr3->m_calAlgType = JzgCalibData::UnKnown;
          break;
      }

      auto paraVect = CalibrateParam::cvtBytes2Param(sampPtr->m_calParam);
      for (auto i = 0; i < paraVect.size(); i++) {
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
          default:
            break;
        }
      }

      QVector<double> slobVect, reacVect;
      sampPtr->getCalibData(slobVect, reacVect);
      ptr3->m_scalerDensity = slobVect.toList();
      ptr3->m_scalerRange = reacVect.toList();

      if (!slobVect.isEmpty() && !reacVect.isEmpty()) {
        auto slobMax = *std::max_element(slobVect.begin(), slobVect.end());
        auto reacMax = *std::max_element(reacVect.begin(), reacVect.end());

        ptr3->m_rangeMax.append(reacMax);
        ptr3->m_densityMax.append(slobMax);
      }

      ptr->m_calList.append(ptr3);
    }

    cardData.m_itemList.append(ptr);
  }

  return cardData;
}

ItemGroupPtr JzgCtrl::fromJzgCardData(JzgCardData &cardData) {
  ItemGroupPtr igPtr(new ItemGroupPo);

  // JzgBaseInfo
  igPtr->m_deviceType =
      (ItemGroupPo::DeviceType)cardData.m_baseInfo.m_machineType;
  igPtr->m_batchNumber = cardData.m_baseInfo.m_reagentLot;
  igPtr->m_serialNumber = cardData.m_baseInfo.m_reagentNo;
  igPtr->m_expiration = cardData.m_baseInfo.m_validDate;
  igPtr->m_code = cardData.m_baseInfo.m_itemId;
  igPtr->m_name = cardData.m_baseInfo.m_itemName;

  // JzgTestPara
  igPtr->m_isRemoveBase = cardData.m_testPara.m_isRmBase;
  igPtr->m_incubationTime = cardData.m_testPara.m_hatchTime;
  igPtr->m_peakAlgor = (ItemGroupPo::PeakAlgor)cardData.m_testPara.m_peakALg;
  igPtr->m_isToTop = cardData.m_testPara.m_isChkMax;
  igPtr->m_topPeakType =
      (ItemGroupPo::PeakType)cardData.m_testPara.m_chkMaxType;
  igPtr->m_topThreshold = cardData.m_testPara.m_chkMaxThr;
  igPtr->m_isToBottom = cardData.m_testPara.m_isChkMin;
  igPtr->m_bottomPeakType =
      (ItemGroupPo::PeakType)cardData.m_testPara.m_chkMinType;
  igPtr->m_bottomThreshold = cardData.m_testPara.m_chkMinThr;

  for (int i = 0; i < 3; i++) {
    SampTypePtr sampTypePtr(new SampTypePo);
    sampTypePtr->m_sampType = SampTypePo::SampType(i);
    sampTypePtr->m_itemGroupPtr = igPtr;
    sampTypePtr->m_isDelete = true;
    igPtr->m_sampTypePtrVect << sampTypePtr;
  }

  for (int i = 0; i < 4; i++) {
    PeakValuePtr ptr(new PeakValuePo);
    ptr->m_peakType = (PeakValuePo::PeakType)i;
    bool isExist = (i < cardData.m_testPara.m_peakList.size());
    if (isExist) {
      const auto &jzgPeak = cardData.m_testPara.m_peakList[i];
      ptr->m_startPos = jzgPeak->m_start;
      ptr->m_endPos = jzgPeak->m_end;
      ptr->m_number = jzgPeak->m_number;
    } else {
      ptr->m_startPos = 0;
      ptr->m_endPos = 0;
      ptr->m_number = 0;
    }

    ptr->m_isDelete = !isExist;
    ptr->m_itemGroupPtr = igPtr;
    igPtr->m_peakValuePtrVect << ptr;
  }

  // JzgItemInfo
  for (int i = 0; i < 3; i++) {
    ItemPtr ptr(new ItemPo);
    ptr->m_itemType = (ItemPo::ItemType)i;
    bool isExist = (i < cardData.m_itemList.size());
    if (isExist) {
      const auto &jzgItem = cardData.m_itemList[i];
      ptr->m_name = jzgItem->m_name;
      ptr->m_unit = jzgItem->m_unit;
      ptr->m_decimal = jzgItem->m_decimal;
      ptr->m_lineMin = jzgItem->m_lineMin;
      ptr->m_lineMax = jzgItem->m_lineMax;
      ptr->m_calcType = (ItemPo::CalculateType)jzgItem->m_rangeAlg;

      for (int j = 0; j < 6; j++) {
        RangePtr ptr2(new RangePo);
        bool isExist2 = (j < cardData.m_itemList[i]->m_refList.size());
        if (isExist2) {
          const auto &jzgRef = cardData.m_itemList[i]->m_refList[j];
          ptr2->m_minValue = jzgRef->m_rangeMin;
          ptr2->m_maxValue = jzgRef->m_rangeMax;
          ptr2->m_label = jzgRef->m_label;
        } else {
          ptr2->m_minValue = 0;
          ptr2->m_maxValue = 10;
          ptr2->m_label = QString();
        }

        ptr2->m_itemPtr = ptr;
        ptr2->m_isDelete = !isExist2;
        ptr->m_rangePtrVect << ptr2;
      }

      for (int j = 0; j < cardData.m_itemList[i]->m_calList.size(); j++) {
        const auto &jzgCalib = cardData.m_itemList[i]->m_calList[j];

        SampPtr sampPtr(new SampPo);

        // ——— 一次遍历：寻找“匹配”或“首个可复用” ———
        {
          SampTypePtr matchPtr;
          SampTypePtr delPtr;
          auto targetType =
              static_cast<SampTypePo::SampType>(jzgCalib->m_sampleType);

          for (auto &st : igPtr->m_sampTypePtrVect) {
            if (!st->m_isDelete && st->m_sampType == targetType) {
              matchPtr = st;
              break;
            }
            if (st->m_isDelete && !delPtr) {
              delPtr = st;
            }
          }

          if (matchPtr) {
            matchPtr->m_sampPtrVect.append(sampPtr);
            sampPtr->m_sampTypePtr = matchPtr;
          } else if (delPtr) {
            delPtr->m_isDelete = false;
            delPtr->m_sampType = targetType;
            delPtr->m_sampPtrVect.clear();
            delPtr->m_sampPtrVect.append(sampPtr);
            sampPtr->m_sampTypePtr = delPtr;
          }
        }

        // 校准算法类型映射
        switch (jzgCalib->m_calAlgType) {
          case JzgCalibData::Logit5P:
            sampPtr->m_calibMethon = ECalibrateMethod::FivePointLogic;
            break;
          case JzgCalibData::Logit4P:
            sampPtr->m_calibMethon = ECalibrateMethod::FourPointLogic;
            break;
          case JzgCalibData::Exp5P:
            sampPtr->m_calibMethon = ECalibrateMethod::FivePointExp;
            break;
          case JzgCalibData::Ploy5P:
            sampPtr->m_calibMethon = ECalibrateMethod::FivePointPoly;
            break;
          default:
            sampPtr->m_calibMethon = ECalibrateMethod::Unknown;
            break;
        }

        // 校准参数序列化
        std::vector<double> paramVect;
        if (!jzgCalib->m_K.isEmpty())
          paramVect.emplace_back(jzgCalib->m_K.first());
        if (!jzgCalib->m_a.isEmpty())
          paramVect.emplace_back(jzgCalib->m_a.first());
        if (!jzgCalib->m_b.isEmpty())
          paramVect.emplace_back(jzgCalib->m_b.first());
        if (!jzgCalib->m_c.isEmpty())
          paramVect.emplace_back(jzgCalib->m_c.first());
        if (!jzgCalib->m_r0.isEmpty())
          paramVect.emplace_back(jzgCalib->m_r0.first());
        sampPtr->m_calParam = CalibrateParam::cvtParam2Bytes(paramVect);

        // 校准数据设置
        QVector<double> slobVect = jzgCalib->m_scalerDensity.toVector();
        QVector<double> reacVect = jzgCalib->m_scalerRange.toVector();
        sampPtr->setCalibData(slobVect, reacVect);

        sampPtr->m_itemPtr = ptr;
        ptr->m_sampPtrVect << sampPtr;
      }

    } else {
      ptr->m_name = QString("T%1").arg(i + 1);
      ptr->m_unit = QString();
      ptr->m_lineMin = 0;
      ptr->m_lineMax = 100;
      ptr->m_decimal = 2;
      ptr->m_calcType = ItemPo::CT_C;

      for (int j = 0; j < 6; j++) {
        RangePtr ptr2(new RangePo);
        ptr2->m_minValue = 0;
        ptr2->m_maxValue = 10;
        ptr2->m_itemPtr = ptr;
        ptr2->m_isDelete = (j != 0);
        ptr->m_rangePtrVect << ptr2;
      }

      for (int j = 0; j < 3; j++) {
        auto sampTypePtr = igPtr->m_sampTypePtrVect[j];

        SampPtr sampPtr(new SampPo);
        sampPtr->m_sampTypePtr = sampTypePtr;
        sampPtr->m_calibMethon = ECalibrateMethod::FivePointLogic;
        sampPtr->m_itemPtr = ptr;
        sampPtr->setCalibData({0, 0, 0, 0, 0}, {0, 0, 0, 0, 0});

        sampTypePtr->m_sampPtrVect << sampPtr;
        sampPtr->m_sampTypePtr = sampTypePtr;

        sampPtr->m_itemPtr = ptr;
        ptr->m_sampPtrVect << sampPtr;
      }
    }

    ptr->m_isDelete = !isExist;
    ptr->m_itemGroupPtr = igPtr;
    igPtr->m_itemPtrVect << ptr;
  }

  return igPtr;
}
