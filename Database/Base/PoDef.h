#ifndef PODEF_H
#define PODEF_H

// 适用机型
enum class DeviceType : uint32_t { DT_Fluor = 0, DT_Handle, DT_Fluor2025 };

// 峰值算法
enum class PeakAlgor : uint32_t {
  PCM_Peak = 0,  // 峰值法
  PCM_Area,      // 全面积法
  PCM_HalfArea   // 半高面积法
};

// 峰值类别
enum class PeakType : uint32_t { PT_X1 = 0, PT_X2, PT_X3, PT_X4 };

// 项目类别
enum class ItemType : uint32_t { IT_X2 = 0, IT_X3, IT_X4 };

// 样本类型
enum class SampType : uint32_t {
  WholeBlood = 0,      // 全血
  Serum,               // 血清
  Plasma,              // 血浆
  Hair,                // 毛发
  Urine,               // 尿液
  Feces,               // 粪便
  CerebrospinalFluid,  // 脑脊液
  JointFluid,          // 关节液
  Tears,               // 泪液
  Semen,               // 精液
  ProstateFluid,       // 前列腺液
  VaginalSecretions,   // 阴道分泌物
  Sputum,              // 痰液
  Saliva,              // 唾液
  SerosalFluid,        // 浆膜腔积液
  Others,              // 其他
  Cat,                 // 猫
  Dog,                 // 狗
};

// 计算类型
enum class CalculateType : uint32_t {
  CT_X1 = 0,

  CT_X2,
  CT_X1_X2,
  CT_X2_X1,

  CT_X3,
  CT_X1_X3,
  CT_X2_X3,
  CT_X3_X1,
  CT_X3_X2,

  CT_X4,
  CT_X1_X4,
  CT_X2_X4,
  CT_X3_X4,
  CT_X4_X1,
  CT_X4_X2,
  CT_X4_X3,

};

#endif  // PODEF_H
