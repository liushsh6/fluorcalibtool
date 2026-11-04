#ifndef POCLEANUP_H
#define POCLEANUP_H
// PoCleanup.hpp
// #pragma once
#include <QSharedPointer>

// 前置声明（用你工程里的真实类型名）
#include "FittPointPo.h"
#include "FittingPo.h"
#include "CalibrationBindingPo.h"
#include "ItemPo.h"
#include "PeakPo.h"
#include "RangePo.h"
#include "RangeProfilePo.h"
#include "SampTypePo.h"
#include "SubItemPo.h"

// 你项目里的别名（如果不一致，请替换为你自己的）
using ItemPtr = QSharedPointer<ItemPo>;
using SubItemPtr = QSharedPointer<SubItemPo>;
using SampTypePtr = QSharedPointer<SampTypePo>;
using RangePtr = QSharedPointer<RangePo>;
using PeakPtr = QSharedPointer<PeakPo>;
using FittingPtr = QSharedPointer<FittingPo>;
using FittPointPtr = QSharedPointer<FittPointPo>;

struct PoCleanup {
  // 断开所有强引用关系并释放整棵对象树
  // 注意：参数是 “ItemPtr&”，最后会把 iPtr.clear()
  static inline void detachAndFree(ItemPtr &iPtr) noexcept {
    if (!iPtr)
      return;

    // 1) 断 SampType 侧
    for (const auto &stPtr : iPtr->m_sampTypePtrVect) {
      if (stPtr)
        stPtr->m_itemPtr.clear();
    }

    // 2) Sub-items do not own reference ranges in V3.
    for (auto &siPtr : iPtr->m_subItemPtrVect)
      if (siPtr) siPtr->m_itemPtr.clear();

    // 3) 断 Item 其他孩子（例如 Peak）
    for (auto &pkPtr : iPtr->m_peakPtrVect) {
      pkPtr->m_itemPtr.clear();
    }
    iPtr->m_peakPtrVect.clear();

    // Disconnect calibration profiles and their shared binding references.
    for (auto &binding : iPtr->m_bindingPtrVect) {
      if (!binding) continue;
      binding->m_rangeProfilePtr.clear();
      binding->m_itemPtr.clear();
      binding->m_subItemPtr.clear();
      binding->m_sampTypePtr.clear();
      binding->m_fittingPtr.clear();
    }
    iPtr->m_bindingPtrVect.clear();
    for (auto &profile : iPtr->m_rangeProfilePtrVect) {
      if (!profile) continue;
      for (auto &range : profile->m_rangePtrVect)
        if (range) range->m_rangeProfilePtr.clear();
      profile->m_rangePtrVect.clear();
      profile->m_itemPtr.clear();
    }
    iPtr->m_rangeProfilePtrVect.clear();
    for (auto &fit : iPtr->m_fittingPtrVect) {
      if (!fit) continue;
      for (auto &point : fit->m_fittingPointVect)
        if (point) point->m_fittingPtr.clear();
      fit->m_fittingPointVect.clear();
      fit->m_itemPtr.clear();
    }
    iPtr->m_fittingPtrVect.clear();

    // 4) 清空 Item 的两个大集合（释放最后的强引用）
    iPtr->m_subItemPtrVect.clear();
    iPtr->m_sampTypePtrVect.clear();

    // 5) 顶层置空，确保没有最后一份强引用残留
    iPtr.clear();
  }

  // 新增：处理FittingPo循环引用的方法
  static inline void detachAndFree(FittingPtr &fPtr) noexcept {
    if (!fPtr)
      return;

    // 断开FittPointPo的循环引用
    for (auto &ptPtr : fPtr->m_fittingPointVect) {
      if (ptPtr)
        ptPtr->m_fittingPtr.clear();
    }
    fPtr->m_fittingPointVect.clear();

    fPtr->m_itemPtr.clear();

    // 顶层置空
    fPtr.clear();
  }
};

#endif // POCLEANUP_H
