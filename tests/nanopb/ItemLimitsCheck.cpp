#include "database/calibfit/core/ItemLimits.hpp"
#include "package.pb.h"
#include "signal.pb.h"
#include <cstdio>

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
static_assert(calibfit::ItemLimits::max_range_label_chars == 30 &&
                  sizeof(fluor_Range().label) ==
                      4 * calibfit::ItemLimits::max_range_label_chars + 1,
              "nanopb labels hold thirty four-byte Unicode scalars");
int main() {
  std::printf("nanopb maximum package=%u shared decode budget=%u signal=%u\n",
              unsigned(fluor_ItemPackage_size),
              unsigned(calibfit::ItemLimits::max_package_proto_bytes),
              unsigned(calibfit::ItemLimits::signal_data_bytes));
}
