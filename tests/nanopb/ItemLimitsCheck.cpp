#include "database/calibfit/core/ItemLimits.hpp"
#include "package.pb.h"
#include "signal.pb.h"
#include <cstdio>

static_assert(sizeof(pb_size_t) == 4,
              "all nanopb translation units require PB_FIELD_32BIT");
static_assert(sizeof(fluor_ItemPackage) > 65535,
              "the current bounded package needs 32-bit field descriptors");
static_assert(
    fluor_ItemPackage_size <= calibfit::ItemLimits::max_package_proto_bytes,
    "the package decode budget must cover the bounded nanopb message");
static_assert(sizeof(fluor_Client_SignalAcq().data_le.bytes) ==
                  calibfit::ItemLimits::signal_data_bytes,
              "signal options must bind the actual Client.SignalAcq field");
static_assert(sizeof(fluor_Item().name) ==
                  calibfit::ItemLimits::max_name_bytes + 1,
              "nanopb string capacity includes its terminator");
static_assert(sizeof(fluor_SubItem().name) ==
                  calibfit::ItemLimits::max_sub_item_name_bytes + 1,
              "nanopb sub-item names share the generated UTF-8 backing");
static_assert(calibfit::ItemLimits::max_name_bytes ==
                  4 * calibfit::ItemLimits::max_name_chars &&
                  calibfit::ItemLimits::max_sub_item_name_bytes ==
                      4 * calibfit::ItemLimits::max_sub_item_name_chars,
              "all thirty Unicode scalars fit without truncation");
static_assert(calibfit::ItemLimits::max_unit_chars == 10 &&
                  sizeof(fluor_SubItem().unit) ==
                      4 * calibfit::ItemLimits::max_unit_chars + 1,
              "nanopb units hold ten four-byte Unicode scalars");
static_assert(calibfit::ItemLimits::max_range_label_chars == 120 &&
                  sizeof(fluor_Range().label) ==
                      4 * calibfit::ItemLimits::max_range_label_chars + 1,
              "nanopb labels hold 120 four-byte Unicode scalars");
static_assert(sizeof(fluor_Range().tag) == calibfit::ItemLimits::max_range_tag_bytes + 1,
              "nanopb tag capacity");
int main() {
  std::printf("nanopb object=%zu B maximum package=%u shared decode budget=%u signal=%u\n",
              sizeof(fluor_ItemPackage), unsigned(fluor_ItemPackage_size),
              unsigned(calibfit::ItemLimits::max_package_proto_bytes),
              unsigned(calibfit::ItemLimits::signal_data_bytes));
}
