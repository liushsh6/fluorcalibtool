#ifndef PODEF_H
#define PODEF_H

// 适用机型
enum class DeviceType : uint32_t {
  DT_Fluor = 0,
  DT_FluorPet,
  DT_Handle,
  DT_Fluor2025
};

// 峰值算法
enum class PeakAlgor : uint32_t { PCM_Mean = 0, PCM_Area };

// 峰值类别
enum class PeakType : uint32_t { PT_C = 0, PT_T1, PT_T2, PT_T3 };

// 项目类别
enum class ItemType : uint32_t { IT_T1 = 0, IT_T2, IT_T3, IT_Unknow };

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
  CT_C = 0,

  CT_T1,
  CT_C_T1,
  CT_T1_C,

  CT_T2,
  CT_C_T2,
  CT_T1_T2,
  CT_T2_C,
  CT_T2_T1,

  CT_T3,
  CT_C_T3,
  CT_T1_T3,
  CT_T2_T3,
  CT_T3_C,
  CT_T3_T1,
  CT_T3_T2,

};

#endif  // PODEF_H
