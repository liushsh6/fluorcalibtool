#ifndef PODEF_H
#define PODEF_H

// 适用机型
enum class DeviceType : uint32_t {
  DT_Fluor = 0,  // 半自动荧光
  DT_Handle = 1  // 手持荧光
};

// 峰值算法
enum class PeakAlgor : uint32_t {
  PCM_Peak = 0,     // 峰值法
  PCM_Area = 1,     // 全面积法
  PCM_HalfArea = 2  // 半高面积法
};

// 峰值类别
enum class PeakType : uint32_t {
  PT_X1 = 0,  // X1
  PT_X2 = 1,  // X2
  PT_X3 = 2,  // X3
  PT_X4 = 3   // X4
};

// 样本类型
enum class SampType : uint32_t {
  WholeBlood = 0,          // 全血
  Serum = 1,               // 血清
  Plasma = 2,              // 血浆
  Hair = 3,                // 毛发
  Urine = 4,               // 尿液
  Feces = 5,               // 粪便
  CerebrospinalFluid = 6,  // 脑脊液
  JointFluid = 7,          // 关节液
  Tears = 8,               // 泪液
  Semen = 9,               // 精液
  ProstateFluid = 10,      // 前列腺液
  VaginalSecretions = 11,  // 阴道分泌物
  Sputum = 12,             // 痰液
  Saliva = 13,             // 唾液
  SerosalFluid = 14,       // 浆膜腔积液
  Others = 15,             // 其他
  Cat = 16,                // 猫
  Dog = 17,                // 狗
};

// 计算类型
enum class CalculateType : uint32_t {
  CT_X1 = 0,  // X1

  CT_X2 = 1,     // X2
  CT_X1_X2 = 2,  // X1/X2
  CT_X2_X1 = 3,  // X2/X1

  CT_X3 = 4,     // X3
  CT_X1_X3 = 5,  // X1/X3
  CT_X2_X3 = 6,  // X2/X3
  CT_X3_X1 = 7,  // X3/X1
  CT_X3_X2 = 8,  // X3/X2

  CT_X4 = 9,      // X4
  CT_X1_X4 = 10,  // X1/X4
  CT_X2_X4 = 11,  // X2/X4
  CT_X3_X4 = 12,  // X3/X4
  CT_X4_X1 = 13,  // X4/X1
  CT_X4_X2 = 14,  // X4/X2
  CT_X4_X3 = 15,  // X4/X3

};

#endif  // PODEF_H
