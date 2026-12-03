#include "EnumMappings.h"
#include "qserialportglobal.h"

// --- 单值 → 文本 ---

QString EnumMappings::toText(DeviceType v) {
  switch (v) {
  case DeviceType::DT_Fluor:
    return tr("免疫荧光分析仪");
  case DeviceType::DT_Animal:
    return tr("免疫荧光分析仪(宠物)");
  }
  return QString();
}

QString EnumMappings::toText(PeakAlgor v) {
  switch (static_cast<uint32_t>(v)) {
  case 0:
    return tr("0: 荧光平均");
  case 1:
    return tr("1: 荧光求和");
  case 2:
    return tr("2: 荧光面积");
  case 3:
    return tr("3: 胶体金平均");
  case 4:
    return tr("4: 荧光最大值平均");
  case 5:
    return tr("5: 荧光最大值求和");
  case 6:
    return tr("6: 荧光最大值面积");
  case 7:
    return tr("7: 荧光最高峰平均");
  case 8:
    return tr("8: 荧光最高峰求和");
  case 9:
    return tr("9: 荧光最高峰面积");
  case 10:
    return tr("10: 荧光常规面积");
  case 11:
    return tr("11: 峰谷差平均");
  case 12:
    return tr("12: 荧光基准常规面积");
  case 13:
    return tr("13: 荧光最高值求和减本底");
  }
  return {};
}

QString EnumMappings::toText(PeakType v) {
  switch (v) {
  case (PeakType)0:
    return QStringLiteral("C"); // PT_C
  case (PeakType)1:
    return QStringLiteral("T1"); // PT_T1
  case (PeakType)2:
    return QStringLiteral("T2"); // PT_T2
  case (PeakType)3:
    return QStringLiteral("T3"); // PT_T3
  case PeakType::PT_T4:
    return QStringLiteral("T4");
  case PeakType::PT_T5:
    return QStringLiteral("T5");
  }
  return QString();
}

QString EnumMappings::toText(SampType v) {
  switch (v) {
  case SampType::WholeBlood:
    return tr("全血"); // WholeBlood
  case SampType::Serum:
    return tr("血清"); // Serum
  case SampType::Plasma:
    return tr("血浆"); // Plasma
  case SampType::Hair:
    return tr("毛发"); // Hair
  case SampType::Urine:
    return tr("尿液"); // Urine
  case SampType::Feces:
    return tr("粪便"); // Feces
  case SampType::CerebrospinalFluid:
    return tr("脑脊液"); // CerebrospinalFluid
  case SampType::JointFluid:
    return tr("关节液"); // JointFluid
  case SampType::Tears:
    return tr("泪液"); // Tears
  case SampType::Semen:
    return tr("精液"); // Semen
  case SampType::ProstateFluid:
    return tr("前列腺液"); // ProstateFluid
  case SampType::VaginalSecretions:
    return tr("阴道分泌物"); // VaginalSecretions
  case SampType::Sputum:
    return tr("痰液"); // Sputum
  case SampType::Saliva:
    return tr("唾液"); // Saliva
  case SampType::SerosalFluid:
    return tr("浆膜腔积液"); // SerosalFluid
  case SampType::Secretions:
    return tr("分泌物"); // Secretions
  case SampType::PeripheralBlood:
    return tr("末梢血"); // PeripheralBlood
  case SampType::OropharyngealSwab:
    return tr("咽拭子"); // OropharyngealSwab
  case SampType::NasopharyngealSwab:
    return tr("鼻拭子"); // NasopharyngealSwab
  case SampType::EyeNasalOralSecretions:
    return tr("眼鼻口分泌物"); // EyeNasalOralSecretions
  case SampType::AsciticFluid:
    return tr("腹水"); // AsciticFluid
  case SampType::Vomitus:
    return tr("呕吐物"); // Vomitus
  case SampType::TissueEluate:
    return tr("组织洗脱液"); // TissueEluate
  case SampType::ConjunctivalSecretions:
    return tr("结膜分泌物"); // ConjunctivalSecretions
  case SampType::Other:
    return tr("其他"); // Other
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
    break; // 仅作边界，不显示
  }
  return QString();
}

QString EnumMappings::toText(calibfit::FittingAlgo v) {
  using calibfit::FittingAlgo;

  switch (v) {
  case FittingAlgo::Linear:
    return tr("直线拟合");
  case FittingAlgo::Poly:
    return tr("分段多项式");
  case FittingAlgo::SplineCubic:
    return tr("分段三次样条");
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
    return QStringLiteral("y_i = a_i + b_i·(x−x_i) + c_i·(x−x_i)²");
  case FittingAlgo::SplineCubic:
    return QStringLiteral(
        "y_i = c_i + b_i·(x−x_i) + a_i·(x−x_i)² + d_i·(x−x_i)³");
  case FittingAlgo::Logist4P:
    return QStringLiteral("y = (a - d) / (1 + (x / c)^b) + d");
  case FittingAlgo::Logist5P:
    return QStringLiteral("y = d + (a - d) / (1 + (x / c)^b)^e");
  case FittingAlgo::Exp5P:
    return QStringLiteral("y = e + a · exp(b·ln x + c·(ln x)^2 + d·(ln x)^3)");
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
  v << qMakePair(static_cast<int>(DeviceType::DT_Fluor),
                 toText(DeviceType::DT_Fluor))
    << qMakePair(static_cast<int>(DeviceType::DT_Animal),
                 toText(DeviceType::DT_Animal));
  return v;
}

QVector<QPair<int, QString>> EnumMappings::allPeakAlgor() {
  QVector<QPair<int, QString>> values;
  for (uint32_t id = 0; id < kPeakAlgorithmCount; ++id)
    values.append(qMakePair(int(id), toText(PeakAlgor(id))));
  return values;
}

QVector<QPair<int, QString>> EnumMappings::allPeakType() {
  QVector<QPair<int, QString>> v;
  v.reserve(static_cast<int>(kMaxPeaks));
  for (int i = 0; i < static_cast<int>(kMaxPeaks); ++i)
    v << qMakePair(i, toText(static_cast<PeakType>(i)));
  return v;
}

QVector<QPair<int, QString>> EnumMappings::allSampType() {
  QVector<QPair<int, QString>> v;
  v << qMakePair((int)SampType::WholeBlood, toText(SampType::WholeBlood))
    << qMakePair((int)SampType::Serum, toText(SampType::Serum))
    << qMakePair((int)SampType::Plasma, toText(SampType::Plasma))
    << qMakePair((int)SampType::Hair, toText(SampType::Hair))
    << qMakePair((int)SampType::Urine, toText(SampType::Urine))
    << qMakePair((int)SampType::Feces, toText(SampType::Feces))
    << qMakePair((int)SampType::CerebrospinalFluid,
                 toText(SampType::CerebrospinalFluid))
    << qMakePair((int)SampType::JointFluid, toText(SampType::JointFluid))
    << qMakePair((int)SampType::Tears, toText(SampType::Tears))
    << qMakePair((int)SampType::Semen, toText(SampType::Semen))
    << qMakePair((int)SampType::ProstateFluid, toText(SampType::ProstateFluid))
    << qMakePair((int)SampType::VaginalSecretions,
                 toText(SampType::VaginalSecretions))
    << qMakePair((int)SampType::Sputum, toText(SampType::Sputum))
    << qMakePair((int)SampType::Saliva, toText(SampType::Saliva))
    << qMakePair((int)SampType::SerosalFluid, toText(SampType::SerosalFluid))
    << qMakePair((int)SampType::Secretions, toText(SampType::Secretions))
    << qMakePair((int)SampType::PeripheralBlood,
                 toText(SampType::PeripheralBlood))
    << qMakePair((int)SampType::OropharyngealSwab,
                 toText(SampType::OropharyngealSwab))
    << qMakePair((int)SampType::NasopharyngealSwab,
                 toText(SampType::NasopharyngealSwab))
    << qMakePair((int)SampType::EyeNasalOralSecretions,
                 toText(SampType::EyeNasalOralSecretions))
    << qMakePair((int)SampType::AsciticFluid, toText(SampType::AsciticFluid))
    << qMakePair((int)SampType::Vomitus, toText(SampType::Vomitus))
    << qMakePair((int)SampType::TissueEluate, toText(SampType::TissueEluate))
    << qMakePair((int)SampType::ConjunctivalSecretions,
                 toText(SampType::ConjunctivalSecretions))
    << qMakePair((int)SampType::Other, toText(SampType::Other));
  return v;
}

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

QString EnumMappings::toEnglishText(SampType v) {
  switch (v) {
  case SampType::WholeBlood:
    return QStringLiteral("Whole blood");
  case SampType::Serum:
    return QStringLiteral("Serum");
  case SampType::Plasma:
    return QStringLiteral("Plasma");
  case SampType::Hair:
    return QStringLiteral("Hair");
  case SampType::Urine:
    return QStringLiteral("Urine");
  case SampType::Feces:
    return QStringLiteral("Stool");
  case SampType::CerebrospinalFluid:
    return QStringLiteral("Cerebrospinal fluid");
  case SampType::JointFluid:
    return QStringLiteral("Synovial fluid");
  case SampType::Tears:
    return QStringLiteral("Tear fluid");
  case SampType::Semen:
    return QStringLiteral("Semen");
  case SampType::ProstateFluid:
    return QStringLiteral("Prostatic fluid");
  case SampType::VaginalSecretions:
    return QStringLiteral("Vaginal discharge");
  case SampType::Sputum:
    return QStringLiteral("Sputum");
  case SampType::Saliva:
    return QStringLiteral("Saliva");
  case SampType::SerosalFluid:
    return QStringLiteral("Serous effusion");
  case SampType::Secretions:
    return QStringLiteral("Secretions");
  case SampType::PeripheralBlood:
    return QStringLiteral("Peripheral blood");
  case SampType::OropharyngealSwab:
    return QStringLiteral("Oropharyngeal swab");
  case SampType::NasopharyngealSwab:
    return QStringLiteral("Nasal swab");
  case SampType::EyeNasalOralSecretions:
    return QStringLiteral("Eye, nasal and oral secretions");
  case SampType::AsciticFluid:
    return QStringLiteral("Ascitic fluid");
  case SampType::Vomitus:
    return QStringLiteral("Vomitus");
  case SampType::TissueEluate:
    return QStringLiteral("Tissue eluate");
  case SampType::ConjunctivalSecretions:
    return QStringLiteral("Conjunctival secretions");
  case SampType::Other:
    return QStringLiteral("Other");
  }
  return QString();
}
