#include "PoEnumMappings.h"
#include "qserialportglobal.h"

// --- 单值 → 文本 ---

QString EnumMappings::toText(DeviceType v) {
  switch (v) {
    case (DeviceType)0:
      return tr("半自动荧光");  // DT_Fluor
    case (DeviceType)1:
      return tr("手持荧光");  // DT_Handle
  }
  return QString();
}

QString EnumMappings::toText(PeakAlgor v) {
  switch (v) {
    case (PeakAlgor)0:
      return tr("峰值法");  // PCM_Peak
    case (PeakAlgor)1:
      return tr("全面积法");  // PCM_Area
    case (PeakAlgor)2:
      return tr("半高面积法");  // PCM_HalfArea
  }
  return QString();
}

QString EnumMappings::toText(PeakType v) {
  switch (v) {
    case (PeakType)0:
      return QStringLiteral("X1");  // PT_X1
    case (PeakType)1:
      return QStringLiteral("X2");  // PT_X2
    case (PeakType)2:
      return QStringLiteral("X3");  // PT_X3
    case (PeakType)3:
      return QStringLiteral("X4");  // PT_X4
  }
  return QString();
}

QString EnumMappings::toText(SampType v) {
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
  return QString();
}

QString EnumMappings::toText(FormulaType v) {
  switch (v) {
    case FormulaType::P1OverP2:
      return QStringLiteral("P1 / P2");
    case FormulaType::P1Only:
      return QStringLiteral("P1");
    case FormulaType::P1PlusP2:
      return QStringLiteral("P1 + P2");
    case FormulaType::P1PlusP2PlusP3:
      return QStringLiteral("P1 + P2 + P3");
    case FormulaType::P1PlusP2OverP3:
      return QStringLiteral("(P1 + P2) / P3");
    case FormulaType::P1OverP1PlusP2PlusP3:
      return QStringLiteral("P1 / (P1 + P2 + P3)");
    case FormulaType::P1OverP1PlusP2:
      return QStringLiteral("P1 / (P1 + P2)");
    case FormulaType::P1OverP2PlusP3:
      return QStringLiteral("P1 / (P2 + P3)");
    case FormulaType::P1OverP2OverP3:
      return QStringLiteral("P1 / P2 / P3");
    case FormulaType::Count:
      break;  // 仅作边界，不显示
  }
  return QString();
}

QString EnumMappings::toText(calibfit::FittingAlgo v) {
  using calibfit::FittingAlgo;

  switch (v) {
    case FittingAlgo::Linear:
      return tr("直线拟合");
    case FittingAlgo::Poly:
      return tr("多项式");
    case FittingAlgo::SplineCubic:
      return tr("三次样条");
    case FittingAlgo::Logist4P:
      return tr("逻辑斯蒂4参数");
    case FittingAlgo::Logist5P:
      return tr("逻辑斯蒂5参数");
    case FittingAlgo::Exp5P:
      return tr("指数5参数");
    case FittingAlgo::MultiLine:
      return tr("分段线性");
    case FittingAlgo::Logist3P:
      return tr("逻辑斯蒂3参数");
    case FittingAlgo::MMF:
      return tr("四参数增长模型");
    case FittingAlgo::Log:
      return tr("对数拟合");
    case FittingAlgo::Power:
      return tr("幂函数拟合");
    case FittingAlgo::Exp:
      return tr("指数拟合");
    case FittingAlgo::Hill:
      return tr("希尔曲线拟合");
  }
  return QString();
}

// --- 模型公式（展示在 HTML / 帮助里） ---

QString EnumMappings::modelExpr(calibfit::FittingAlgo v) {
  using calibfit::FittingAlgo;

  switch (v) {
    case FittingAlgo::Linear:
      return QStringLiteral("y = k·x + b");
    case FittingAlgo::Poly:
      return QStringLiteral("y = Σ a_n x^n");
    case FittingAlgo::SplineCubic:
      return QStringLiteral(
          "y = c_i + b_i (x−x_i) + a_i (x−x_i)^2 + R_i (x−x_i)^3");
    case FittingAlgo::Logist4P:
      return QStringLiteral("y = (a - d) / (1 + (x / c)^b) + d");
    case FittingAlgo::Logist5P:
      return QStringLiteral("y = R + K / (1 + exp(-(A + B ln x + C x)))");
    case FittingAlgo::Exp5P:
      return QStringLiteral(
          "y = e + a · exp(b·ln x + c·(ln x)^2 + d·(ln x)^3)");
    case FittingAlgo::MultiLine:
      return QStringLiteral("y = k_i x + b_i   (x_i ≤ x < x_{i+1})");
    case FittingAlgo::Logist3P:
      return QStringLiteral("y = a / (1 + b · exp(-c x))");
    case FittingAlgo::MMF:
      return QStringLiteral("y = (a·b + c·x^d) / (b + x^d)");
    case FittingAlgo::Log:
      return QStringLiteral("y = a + b · ln(x)");
    case FittingAlgo::Power:
      return QStringLiteral("y = a · x^b");
    case FittingAlgo::Exp:
      return QStringLiteral("y = a · exp(b x)");
    case FittingAlgo::Hill:
      return QStringLiteral("y = a · x^b / (c^b + x^b)");
  }
  return QString();
}

QString EnumMappings::peakMappingStr(PeakType p1, PeakType p2, PeakType p3) {
  const QString s1 = toText(p1);
  const QString s2 = toText(p2);
  const QString s3 = toText(p3);
  // 有的公式可能用不到 P2/P3，但映射信息保留，便于核对
  return QString::fromUtf8("P1→%1, P2→%2, P3→%3").arg(s1, s2, s3);
}

// --- 列表（用于下拉框等；pair<int, name>：int 是枚举的整数值） ---

QVector<QPair<int, QString>> EnumMappings::allDeviceType() {
  QVector<QPair<int, QString>> v;
  v << qMakePair(0, toText((DeviceType)0))
    << qMakePair(1, toText((DeviceType)1));
  return v;
}

QVector<QPair<int, QString>> EnumMappings::allPeakAlgor() {
  QVector<QPair<int, QString>> v;
  v << qMakePair(0, toText((PeakAlgor)0)) << qMakePair(1, toText((PeakAlgor)1))
    << qMakePair(2, toText((PeakAlgor)2));
  return v;
}

QVector<QPair<int, QString>> EnumMappings::allPeakType() {
  QVector<QPair<int, QString>> v;
  v << qMakePair(0, toText((PeakType)0)) << qMakePair(1, toText((PeakType)1))
    << qMakePair(2, toText((PeakType)2)) << qMakePair(3, toText((PeakType)3));
  return v;
}

QVector<QPair<int, QString>> EnumMappings::allSampType() {
  QVector<QPair<int, QString>> v;
  v << qMakePair(0, toText((SampType)0)) << qMakePair(1, toText((SampType)1))
    << qMakePair(2, toText((SampType)2)) << qMakePair(3, toText((SampType)3))
    << qMakePair(4, toText((SampType)4)) << qMakePair(5, toText((SampType)5))
    << qMakePair(6, toText((SampType)6)) << qMakePair(7, toText((SampType)7))
    << qMakePair(8, toText((SampType)8)) << qMakePair(9, toText((SampType)9))
    << qMakePair(10, toText((SampType)10))
    << qMakePair(11, toText((SampType)11))
    << qMakePair(12, toText((SampType)12))
    << qMakePair(13, toText((SampType)13))
    << qMakePair(14, toText((SampType)14))
    << qMakePair(15, toText((SampType)15))
    << qMakePair(16, toText((SampType)16))
    << qMakePair(17, toText((SampType)17));
  return v;
}

// 如果以后要打开 CalculateType，这里照旧实现即可
// QVector<QPair<int, QString>> EnumMappings::allCalculateType()
// {
//     ...
// }

QVector<QPair<int, QString>> EnumMappings::allFittingAlgo() {
  using calibfit::FittingAlgo;

  QVector<QPair<int, QString>> v;
  v << qMakePair((int)FittingAlgo::Linear, toText(FittingAlgo::Linear))
    << qMakePair((int)FittingAlgo::Poly, toText(FittingAlgo::Poly))
    << qMakePair((int)FittingAlgo::SplineCubic,
                 toText(FittingAlgo::SplineCubic))
    << qMakePair((int)FittingAlgo::Logist4P, toText(FittingAlgo::Logist4P))
    << qMakePair((int)FittingAlgo::Logist5P, toText(FittingAlgo::Logist5P))
    << qMakePair((int)FittingAlgo::Exp5P, toText(FittingAlgo::Exp5P))
    << qMakePair((int)FittingAlgo::MultiLine, toText(FittingAlgo::MultiLine))
    << qMakePair((int)FittingAlgo::Logist3P, toText(FittingAlgo::Logist3P))
    << qMakePair((int)FittingAlgo::MMF, toText(FittingAlgo::MMF))
    << qMakePair((int)FittingAlgo::Log, toText(FittingAlgo::Log))
    << qMakePair((int)FittingAlgo::Power, toText(FittingAlgo::Power))
    << qMakePair((int)FittingAlgo::Exp, toText(FittingAlgo::Exp))
    << qMakePair((int)FittingAlgo::Hill, toText(FittingAlgo::Hill));
  return v;
}
