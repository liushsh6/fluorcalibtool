#pragma once
#include "database/calibfit/core/ItemLimits.hpp"
#include <cstddef>
#include <cstdint>

// 固件试剂模型。
namespace fluor_mcu {
struct ItemPo {
  std::int64_t id = 0;                                      /** 主键 **/
  char code[calibfit::ItemLimits::max_code_bytes + 1] = {}; /** 试剂代号 **/
  char name[calibfit::ItemLimits::max_name_bytes + 1] = {}; /** 名称 **/
  char batch_number[calibfit::ItemLimits::max_batch_number_bytes + 1] =
      {};                                /** 批号 **/
  std::uint32_t device_type = 0;         /** 适用机型 **/
  std::uint32_t serial_number = 0;       /** 试剂序列 **/
  std::int32_t expiration = 0;           /** 过期时间 **/
  std::uint32_t collecting_points = 600; /** 采集点数 **/
  std::uint32_t incubation_time = 0;     /** 孵育时间 **/
  std::uint32_t peak_calc_method = 0;    /** 峰值算法 **/
  bool is_remove_base = false;           /** 是否去除本底 **/
  bool is_to_top = false;                /** 是否判断冲顶 **/
  bool is_to_bottom = false;             /** 是否判断加样 **/
  std::uint32_t top_threshold = 0;       /** 冲顶阈值 **/
  std::uint32_t bottom_threshold = 0;    /** 加样阈值 **/
  std::uint32_t top_peak_type = 0;       /** 冲顶峰值类别 **/
  std::uint32_t bottom_peak_type = 0;    /** 加样峰值类别 **/
};
struct SubItemPo {
  std::int64_t id = 0;      /** 主键 **/
  std::int64_t item_id = 0; /** 所属试剂 **/
  char name[calibfit::ItemLimits::max_sub_item_name_bytes + 1] =
      {};                                                   /** 名称 **/
  char unit[calibfit::ItemLimits::max_unit_bytes + 1] = {}; /** 单位 **/
  std::uint32_t decimal = 2;                                /** 小数位数 **/
  bool hide_concentration = false;                          /** 是否隐藏浓度 **/
  std::uint32_t p1 = 0;                                     /** P1 映射关系 **/
  std::uint32_t p2 = 0;                                     /** P2 映射关系 **/
  std::uint32_t p3 = 0;                                     /** P3 映射关系 **/
  std::uint32_t formula_type = 0;                           /** 幅值计算公式 **/
};
struct SampTypePo {
  std::int64_t id = 0;         /** 主键 **/
  std::int64_t item_id = 0;    /** 所属试剂 **/
  std::uint32_t samp_type = 0; /** 样本类型 **/
};
struct PeakPo {
  std::int64_t id = 0;         /** 主键 **/
  std::int64_t item_id = 0;    /** 所属试剂 **/
  std::uint32_t peak_type = 0; /** 峰值类别 **/
  std::uint32_t start_pos = 0; /** 起始位 **/
  std::uint32_t end_pos = 0;   /** 结束位 **/
  std::uint32_t number = 1;    /** 取值数量 **/
};
struct FittingPo {
  std::int64_t id = 0;            /** 主键 **/
  std::int64_t item_id = 0;       /** 所属试剂 **/
  char name[64] = {};             /** 名称 **/
  std::uint32_t calib_method = 0; /** 定标方法 **/
  float line_min = 0;             /** 线性最小值 **/
  float line_max = 0;             /** 线性最大值 **/
  std::uint8_t calib_para[calibfit::ItemLimits::max_coefficient_bytes] =
      {};                          /** 拟合系数 **/
  std::size_t calib_para_size = 0; /** 拟合系数字节数 **/
};
struct FittPointPo {
  std::int64_t id = 0;         /** 主键 **/
  std::int64_t fitting_id = 0; /** 定标曲线 **/
  double solubility = 0;       /** 浓度 **/
  double reactivity = 0;       /** 反应度 **/
};
struct RangeProfilePo {
  std::int64_t id = 0;      /** 主键 **/
  std::int64_t item_id = 0; /** 所属试剂 **/
  char name[64] = {};       /** 名称 **/
};
struct RangePo {
  std::int64_t id = 0;               /** 主键 **/
  std::int64_t range_profile_id = 0; /** 范围方案 **/
  float min_value = 0;               /** 最小值 **/
  float max_value = 0;               /** 最大值 **/
  char label[calibfit::ItemLimits::max_range_label_bytes + 1] = {}; /** 结论 **/
  bool is_normal = false; /** 是否正常区间 **/
  char tag[calibfit::ItemLimits::max_range_tag_bytes + 1] = {}; /** 标签 **/
};
struct BindingPo {
  std::int64_t id = 0;               /** 主键 **/
  std::int64_t item_id = 0;          /** 所属试剂 **/
  std::int64_t sub_item_id = 0;      /** 子项目 **/
  std::int64_t samp_type_id = 0;     /** 样本类型 **/
  std::int64_t fitting_id = 0;       /** 定标曲线 **/
  std::int64_t range_profile_id = 0; /** 范围方案 **/
  double calibration_factor = 1.0;  /** 校准系数 **/
};
struct RawDataPo {
  std::int64_t id = 0;           /** 主键 **/
  std::int64_t item_id = 0;      /** 所属试剂 **/
  std::int64_t samp_type_id = 0; /** 样本类型 **/
  std::uint32_t solub_idx = 0;   /** 溶液序号 **/
};
} // namespace fluor_mcu
