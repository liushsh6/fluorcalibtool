#ifndef POENUMMAPPINGS_H
#define POENUMMAPPINGS_H

#include <QCoreApplication>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QVector>

// 原来的枚举定义头文件
#include "../calibfit/Fluor/PoDef.h"
#include "../calibfit/iface/FittingEnumDef.hpp"

class EnumMappings {
  Q_DECLARE_TR_FUNCTIONS(EnumMappings) // 允许在静态函数里使用 tr()

public:
  // --- 单值 → 文本 ---
  static QString toText(DeviceType v);
  static QString toText(PeakAlgor v);
  static QString toText(PeakType v);
  static QString toText(SampType v);
  static QString toText(FormulaType v);
  static QString toText(calibfit::FittingAlgo v);

  // --- 模型公式（展示在 HTML / 帮助里） ---
  static QString modelExpr(calibfit::FittingAlgo v);

  static QString peakMappingStr(PeakType p1, PeakType p2, PeakType p3);

  // --- 列表（用于下拉框等；pair<int, name>：int 是枚举的整数值） ---
  static QVector<QPair<int, QString>> allDeviceType();
  static QVector<QPair<int, QString>> allPeakAlgor();
  static QVector<QPair<int, QString>> allPeakType();
  static QVector<QPair<int, QString>> allSampType();
  // static QVector<QPair<int, QString>> allCalculateType();
  static QVector<QPair<int, QString>> allFittingAlgo();
};

#endif // POENUMMAPPINGS_H
