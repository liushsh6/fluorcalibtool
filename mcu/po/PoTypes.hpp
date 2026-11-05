#pragma once
#include <cstddef>
#include <cstdint>

// Lightweight firmware row types. Field semantics and SQLite names follow
// the QxOrm PO registrations. Pointers and Qt types are deliberately absent.
// Strings are UTF-8; storage adapters must validate/copy bounded data.
namespace fluor_mcu {
struct ItemPo {
  std::int64_t id = 0;
  char code[11] = {};
  char name[11] = {};
  char batch_number[21] = {};
  std::uint32_t device_type = 0, serial_number = 0;
  std::int32_t expiration = 0; // YYYYMMDD on wire; adapter handles SQLite date
  std::uint32_t collecting_points = 600, incubation_time = 0;
  std::uint32_t peak_calc_method = 0;
  bool is_remove_base = false;
  bool is_to_top = false, is_to_bottom = false;
  std::uint32_t top_threshold = 0, bottom_threshold = 0;
  std::uint32_t top_peak_type = 0, bottom_peak_type = 0;
};
struct SubItemPo {
  std::int64_t id = 0, item_id = 0;
  char name[11] = {}, unit[11] = {};
  std::uint32_t decimal = 2, sort_order = 0;
  bool hide_concentration = false;
  std::uint32_t p1 = 0, p2 = 0, p3 = 0, formula_type = 0;
};
struct SampTypePo {
  std::int64_t id = 0, item_id = 0;
  std::uint32_t samp_type = 0;
};
struct PeakPo {
  std::int64_t id = 0, item_id = 0;
  std::uint32_t peak_type = 0, start_pos = 0, end_pos = 0, number = 1;
};
struct FittingPo {
  std::int64_t id = 0, item_id = 0;
  char name[64] = {}; // Not present in the runtime QR payload
  std::uint32_t calib_method = 0;
  float line_min = 0, line_max = 0;
  std::uint8_t calib_para[512] = {};
  std::size_t calib_para_size = 0;
};
struct FittPointPo {
  std::int64_t id = 0, fitting_id = 0;
  double solubility = 0, reactivity = 0;
  std::uint32_t sort_order = 0;
};
struct RangeProfilePo {
  std::int64_t id = 0, item_id = 0;
  char name[64] = {}; // PC-only descriptive name
};
struct RangePo {
  std::int64_t id = 0, range_profile_id = 0;
  float min_value = 0, max_value = 0;
  char label[11] = {};
  bool is_normal = false;
  std::uint32_t sort_order = 0;
};
struct BindingPo {
  std::int64_t id = 0, item_id = 0, sub_item_id = 0, samp_type_id = 0;
  std::int64_t fitting_id = 0, range_profile_id = 0;
};
struct RawDataPo {
  std::int64_t id = 0, item_id = 0, sub_item_id = 0, samp_type_id = 0;
  std::uint32_t solub_idx = 0;
  // raw_data BLOB is PC-only; stream from SQLite on demand.
};
} // namespace fluor_mcu
