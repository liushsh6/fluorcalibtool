// EnumMappings.h — Qt 5.15 / C++17
#pragma once
#include <QCoreApplication>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QVector>

// ========== 你的原枚举（这里只 forward 声明，实际以你已有的头为准） ==========
#include "Database/Base/PoDef.h"
#include "Public/Algorithm/Fitting/Interface/FittingEnumDef.h"

// ============================ 映射工具类 ============================
class EnumMappings {
  Q_DECLARE_TR_FUNCTIONS(EnumMappings)  // 允许在静态函数里使用 tr()
 public:
  // --- 单值 → 文本 ---
  static QString toText(DeviceType v) {
    switch (v) {
      case (DeviceType)0:
        return tr("半自动荧光");  // DT_Fluor
      case (DeviceType)1:
        return tr("手持荧光");  // DT_Handle
    }
    return {};
  }

  static QString toText(PeakAlgor v) {
    switch (v) {
      case (PeakAlgor)0:
        return tr("峰值法");  // PCM_Peak
      case (PeakAlgor)1:
        return tr("全面积法");  // PCM_Area
      case (PeakAlgor)2:
        return tr("半高面积法");  // PCM_HalfArea
    }
    return {};
  }

  static QString toText(PeakType v) {
    switch (v) {
      case (PeakType)0:
        return tr("X1");  // PT_X1
      case (PeakType)1:
        return tr("X2");  // PT_X2
      case (PeakType)2:
        return tr("X3");  // PT_X3
      case (PeakType)3:
        return tr("X4");  // PT_X4
    }
    return {};
  }

  static QString toText(SampType v) {
    switch (v) {
      case (SampType)0:
        return tr("全血");  // WholeBlood
      case (SampType)1:
        return tr("血清");  // Serum
      case (SampType)2:
        return tr("血浆");  // Plasma
      case (SampType)3:
        return tr("毛发");  // Hair
      case (SampType)4:
        return tr("尿液");  // Urine
      case (SampType)5:
        return tr("粪便");  // Feces
      case (SampType)6:
        return tr("脑脊液");  // CerebrospinalFluid
      case (SampType)7:
        return tr("关节液");  // JointFluid
      case (SampType)8:
        return tr("泪液");  // Tears
      case (SampType)9:
        return tr("精液");  // Semen
      case (SampType)10:
        return tr("前列腺液");  // ProstateFluid
      case (SampType)11:
        return tr("阴道分泌物");  // VaginalSecretions
      case (SampType)12:
        return tr("痰液");  // Sputum
      case (SampType)13:
        return tr("唾液");  // Saliva
      case (SampType)14:
        return tr("浆膜腔积液");  // SerosalFluid
      case (SampType)15:
        return tr("其他");  // Others
      case (SampType)16:
        return tr("猫");  // Cat
      case (SampType)17:
        return tr("狗");  // Dog
    }
    return {};
  }

  static QString toText(CalculateType v) {
    switch (v) {
      case (CalculateType)0:
        return tr("X1");  // CT_X1
      case (CalculateType)1:
        return tr("X2");  // CT_X2
      case (CalculateType)2:
        return tr("X1/X2");  // CT_X1_X2
      case (CalculateType)3:
        return tr("X2/X1");  // CT_X2_X1
      case (CalculateType)4:
        return tr("X3");  // CT_X3
      case (CalculateType)5:
        return tr("X1/X3");  // CT_X1_X3
      case (CalculateType)6:
        return tr("X2/X3");  // CT_X2_X3
      case (CalculateType)7:
        return tr("X3/X1");  // CT_X3_X1
      case (CalculateType)8:
        return tr("X3/X2");  // CT_X3_X2
      case (CalculateType)9:
        return tr("X4");  // CT_X4
      case (CalculateType)10:
        return tr("X1/X4");  // CT_X1_X4
      case (CalculateType)11:
        return tr("X2/X4");  // CT_X2_X4
      case (CalculateType)12:
        return tr("X3/X4");  // CT_X3_X4
      case (CalculateType)13:
        return tr("X4/X1");  // CT_X4_X1
      case (CalculateType)14:
        return tr("X4/X2");  // CT_X4_X2
      case (CalculateType)15:
        return tr("X4/X3");  // CT_X4_X3
    }
    return {};
  }

  static QString toText(calib::FiitingAlgo v) {
    using calib::FiitingAlgo;
    switch (v) {
      case FiitingAlgo::Linear:
        return tr("直线拟合");
      case FiitingAlgo::Ploynomial:
        return tr("多项式");
      case FiitingAlgo::Spline:
        return tr("三次样条");
      case FiitingAlgo::Logistic4P:
        return tr("逻辑斯蒂4参数");
      case FiitingAlgo::Logistic5P:
        return tr("逻辑斯蒂5参数");
      case FiitingAlgo::Logistic5PExp:
        return tr("逻辑斯蒂5参数（多项式法）");
      case FiitingAlgo::MultiLine:
        return tr("分段线性");
      case FiitingAlgo::Ploynomial5P:
        return tr("多项式5点法");
      case FiitingAlgo::Logistic3P:
        return tr("逻辑斯蒂3参数");
      case FiitingAlgo::MMFModel:
        return tr("四参数增长模型");
      case FiitingAlgo::Logarithm:
        return tr("对数拟合");
      case FiitingAlgo::Power:
        return tr("幂函数拟合");
      case FiitingAlgo::Exponential:
        return tr("指数拟合");
      case FiitingAlgo::Hill:
        return tr("希尔曲线拟合");
    }
    return {};
  }

  // --- 模型公式（展示在 HTML / 帮助里） ---
  static QString modelExpr(calib::FiitingAlgo v) {
    using calib::FiitingAlgo;
    switch (v) {
      case FiitingAlgo::Linear:
        return QStringLiteral("y = k·x + b");
      case FiitingAlgo::Ploynomial:
        return QStringLiteral("y = Σ a_i x^i");
      case FiitingAlgo::Spline:
        return QStringLiteral(
            "y = c_i + b_i (x−x_i) + a_i (x−x_i)^2 + R_i (x−x_i)^3");
      case FiitingAlgo::Logistic4P:
        return QStringLiteral("y = (a - d) / (1 + (x / c)^b) + d");
      case FiitingAlgo::Logistic5P:
        return QStringLiteral("y = R + K / (1 + exp(-(A + B ln x + C x)))");
      case FiitingAlgo::Logistic5PExp:
        return QStringLiteral(
            "y = e + a · exp(b·ln x + c·(ln x)^2 + d·(ln x)^3)");
      case FiitingAlgo::MultiLine:
        return QStringLiteral("y = k_i x + b_i   (x_i ≤ x < x_{i+1})");
      case FiitingAlgo::Ploynomial5P:
        return QStringLiteral(
            "y = c_i + b_i (x−x_i) + a_i (x−x_i)^2 + R_i (x−x_i)^3");
      case FiitingAlgo::Logistic3P:
        return QStringLiteral("y = a / (1 + b · exp(-c x))");
      case FiitingAlgo::MMFModel:
        return QStringLiteral("y = (a·b + c·x^d) / (b + x^d)");
      case FiitingAlgo::Logarithm:
        return QStringLiteral("y = a + b · ln(x)");
      case FiitingAlgo::Power:
        return QStringLiteral("y = a · x^b");
      case FiitingAlgo::Exponential:
        return QStringLiteral("y = a · exp(b x)");
      case FiitingAlgo::Hill:
        return QStringLiteral("y = a · x^b / (c^b + x^b)");
    }
    return {};
  }

  // --- 列表（用于下拉框等；pair<int, name>：int 是枚举的整数值） ---
  static QVector<QPair<int, QString>> allDeviceType() {
    return {{0, toText((DeviceType)0)}, {1, toText((DeviceType)1)}};
  }
  static QVector<QPair<int, QString>> allPeakAlgor() {
    return {{0, toText((PeakAlgor)0)},
            {1, toText((PeakAlgor)1)},
            {2, toText((PeakAlgor)2)}};
  }
  static QVector<QPair<int, QString>> allPeakType() {
    return {{0, toText((PeakType)0)},
            {1, toText((PeakType)1)},
            {2, toText((PeakType)2)},
            {3, toText((PeakType)3)}};
  }
  static QVector<QPair<int, QString>> allSampType() {
    return {{0, toText((SampType)0)},   {1, toText((SampType)1)},
            {2, toText((SampType)2)},   {3, toText((SampType)3)},
            {4, toText((SampType)4)},   {5, toText((SampType)5)},
            {6, toText((SampType)6)},   {7, toText((SampType)7)},
            {8, toText((SampType)8)},   {9, toText((SampType)9)},
            {10, toText((SampType)10)}, {11, toText((SampType)11)},
            {12, toText((SampType)12)}, {13, toText((SampType)13)},
            {14, toText((SampType)14)}, {15, toText((SampType)15)},
            {16, toText((SampType)16)}, {17, toText((SampType)17)}};
  }
  static QVector<QPair<int, QString>> allCalculateType() {
    return {{0, toText((CalculateType)0)},   {1, toText((CalculateType)1)},
            {2, toText((CalculateType)2)},   {3, toText((CalculateType)3)},
            {4, toText((CalculateType)4)},   {5, toText((CalculateType)5)},
            {6, toText((CalculateType)6)},   {7, toText((CalculateType)7)},
            {8, toText((CalculateType)8)},   {9, toText((CalculateType)9)},
            {10, toText((CalculateType)10)}, {11, toText((CalculateType)11)},
            {12, toText((CalculateType)12)}, {13, toText((CalculateType)13)},
            {14, toText((CalculateType)14)}, {15, toText((CalculateType)15)}};
  }
  static QVector<QPair<int, QString>> allFiitingAlgo() {
    using calib::FiitingAlgo;
    return {
        {(int)FiitingAlgo::Linear, toText(FiitingAlgo::Linear)},
        {(int)FiitingAlgo::Ploynomial, toText(FiitingAlgo::Ploynomial)},
        {(int)FiitingAlgo::Spline, toText(FiitingAlgo::Spline)},
        {(int)FiitingAlgo::Logistic4P, toText(FiitingAlgo::Logistic4P)},
        {(int)FiitingAlgo::Logistic5P, toText(FiitingAlgo::Logistic5P)},
        {(int)FiitingAlgo::Logistic5PExp, toText(FiitingAlgo::Logistic5PExp)},
        {(int)FiitingAlgo::MultiLine, toText(FiitingAlgo::MultiLine)},
        {(int)FiitingAlgo::Ploynomial5P, toText(FiitingAlgo::Ploynomial5P)},
        {(int)FiitingAlgo::Logistic3P, toText(FiitingAlgo::Logistic3P)},
        {(int)FiitingAlgo::MMFModel, toText(FiitingAlgo::MMFModel)},
        {(int)FiitingAlgo::Logarithm, toText(FiitingAlgo::Logarithm)},
        {(int)FiitingAlgo::Power, toText(FiitingAlgo::Power)},
        {(int)FiitingAlgo::Exponential, toText(FiitingAlgo::Exponential)},
        {(int)FiitingAlgo::Hill, toText(FiitingAlgo::Hill)}};
  }
};
