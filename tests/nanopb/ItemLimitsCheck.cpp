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
int main() {
  std::printf("nanopb maximum package=%u shared decode budget=%u signal=%u\n",
              unsigned(fluor_ItemPackage_size),
              unsigned(calibfit::ItemLimits::max_package_proto_bytes),
              unsigned(calibfit::ItemLimits::signal_data_bytes));
}
