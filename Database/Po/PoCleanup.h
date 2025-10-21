#ifndef POCLEANUP_H
#define POCLEANUP_H
// PoCleanup.hpp
// #pragma once
#include <QSharedPointer>

// 前置声明（用你工程里的真实类型名）
#include "FittingPo.h"
#include "ItemPo.h"
#include "PeakPo.h"
#include "RangePo.h"
#include "SampTypePo.h"
#include "SubItemPo.h"

// 你项目里的别名（如果不一致，请替换为你自己的）
using ItemPtr = QSharedPointer<ItemPo>;
using SubItemPtr = QSharedPointer<SubItemPo>;
using SampTypePtr = QSharedPointer<SampTypePo>;
using FittingPtr = QSharedPointer<FittingPo>;
using RangePtr = QSharedPointer<RangePo>;
using PeakPtr = QSharedPointer<PeakPo>;

struct PoCleanup {
  // 断开所有强引用关系并释放整棵对象树
  // 注意：参数是 “ItemPtr&”，最后会把 iPtr.clear()
  static inline void detachAndFree(ItemPtr &iPtr) noexcept {
    if (!iPtr) return;

    // 1) 清理定标集合
    for (auto &ftPtr : iPtr->m_calibrationPtrVect) {
      if (!ftPtr) continue;
      ftPtr->m_sampTypePtr.clear();
      ftPtr->m_subItemPtr.clear();
    }
    iPtr->m_calibrationPtrVect.clear();

    // 2) 断 SampType 侧
    const auto &sampTypeVect = iPtr->sampTypePtrs();
    for (const auto &stPtr : sampTypeVect) {
      if (stPtr) stPtr->m_itemPtr.clear();
    }

    // 3) 再断 SubItem 侧
    for (auto &siPtr : iPtr->m_subItemPtrVect) {
      // SubItem 其他孩子（例如 Range）
      for (auto &rgPtr : siPtr->m_rangePtrVect) {
        rgPtr->m_subItemPtr.clear();
      }
      siPtr->m_rangePtrVect.clear();

      // SubItem -> Item（如有）
      siPtr->m_itemPtr.clear();
    }

    // 4) 断 Item 其他孩子（例如 Peak）
    for (auto &pkPtr : iPtr->m_peakPtrVect) {
      pkPtr->m_itemPtr.clear();
    }
    iPtr->m_peakPtrVect.clear();

    // 5) 清空 Item 的两个大集合（释放最后的强引用）
    iPtr->clearSampTypes();
    iPtr->m_subItemPtrVect.clear();

    // 6) 顶层置空，确保没有最后一份强引用残留
    iPtr.clear();
  }
};

#endif  // POCLEANUP_H
