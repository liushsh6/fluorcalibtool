#ifndef PODEF_H
#define PODEF_H

#include <cstddef>
#include <cstdint>

// 适用机型
enum class DeviceType : uint32_t {
  DT_Fluor = 0, // 免疫荧光
  DT_Animal = 1 // 免疫荧光宠物
};

// 峰值算法
enum class PeakAlgor : uint32_t {
  PCM_FluorAverage = 0,
  PCM_FluorSum = 1,
  PCM_FluorArea = 2,
  PCM_GoldAverage = 3,
  PCM_MaxAverage = 4,
  PCM_MaxSum = 5,
  PCM_MaxArea = 6,
  PCM_HighestPeakAverage = 7,
  PCM_HighestPeakSum = 8,
  PCM_HighestPeakArea = 9,
  PCM_RegularArea = 10,
  PCM_PeakValleyAverage = 11,
  PCM_ReferenceRegularArea = 12,
  PCM_HighestSumMinusBaseline = 13
};

constexpr uint32_t kPeakAlgorithmCount = 14;
constexpr bool validPeakAlgorithm(uint32_t id) { return id < kPeakAlgorithmCount; }

// 峰值类别
enum class PeakType : uint32_t {
  PT_C = 0,  // C
  PT_T1 = 1, // T1
  PT_T2 = 2, // T2
  PT_T3 = 3, // T3
  PT_T4 = 4, // T4
  PT_T5 = 5  // T5
};

constexpr std::size_t kMaxPeaks = 6;
constexpr int kMaxSubItems = 5;

// 样本类型
enum class SampType : uint32_t {
  WholeBlood = 0,              // 全血
  Serum = 1,                   // 血清
  Plasma = 2,                  // 血浆
  Hair = 3,                    // 毛发
  Urine = 4,                   // 尿液
  Feces = 5,                   // 粪便
  CerebrospinalFluid = 6,      // 脑脊液
  JointFluid = 7,              // 关节液
  Tears = 8,                   // 泪液
  Semen = 9,                   // 精液
  ProstateFluid = 10,          // 前列腺液
  VaginalSecretions = 11,      // 阴道分泌物
  Sputum = 12,                 // 痰液
  Saliva = 13,                 // 唾液
  SerosalFluid = 14,           // 浆膜腔积液
  Secretions = 15,             // 分泌物
  PeripheralBlood = 16,        // 末梢血
  OropharyngealSwab = 17,      // 咽拭子
  NasopharyngealSwab = 18,     // 鼻拭子
  EyeNasalOralSecretions = 19, // 眼鼻口分泌物
  AsciticFluid = 20,           // 腹水
  Vomitus = 21,                // 呕吐物
  TissueEluate = 22,           // 组织洗脱液
  ConjunctivalSecretions = 23, // 结膜分泌物

  Other = 100, // 其他
};

enum class FormulaType : uint8_t {
  P1OverP2 = 0,             // P1 / P2          （列表第一项）
  P1Only = 1,               // P1
  P1PlusP2 = 2,             // P1 + P2
  P1PlusP2PlusP3 = 3,       // P1 + P2 + P3
  P1PlusP2OverP3 = 4,       // (P1 + P2) / P3
  P1OverP1PlusP2PlusP3 = 5, // P1 / (P1 + P2 + P3)
  P1OverP1PlusP2 = 6,       // P1 / (P1 + P2)
  P1OverP2PlusP3 = 7,       // P1 / (P2 + P3)
  P1OverP2OverP3 = 8,       // P1 / P2 / P3
  Count = 9                 // 计数/边界用，不对应具体公式
};

#endif // PODEF_H
