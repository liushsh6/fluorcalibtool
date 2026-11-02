// Compile-only Cortex-M7 smoke entry points for the real nanopb MCU adapter.
// Exported functions keep each important adapter path reachable in -fstack-usage
// reports. This is not a stand-in mathematical model or a runtime benchmark.
#include "database/calibfit/iface/ModelAdapters.hpp"
#include <cstddef>
#include <cstdint>

extern "C" bool calibfit_arm_mcu_fit(
    calibfit::McuModelAdapter* adapter, calibfit::FittingAlgo algo,
    const uint8_t* x, const uint8_t* y, std::size_t n) {
  return adapter && adapter->fit(algo,x,y,n);
}

extern "C" bool calibfit_arm_mcu_create_raw(
    calibfit::McuModelAdapter* adapter, calibfit::FittingAlgo algo,
    const uint8_t* raw, std::size_t n) {
  return adapter && adapter->create(algo,raw,n);
}

extern "C" bool calibfit_arm_mcu_create_proto(
    calibfit::McuModelAdapter* adapter, const fluor_Fitting* wire) {
  return adapter && wire && adapter->createFromProto(*wire);
}

extern "C" bool calibfit_arm_mcu_decode_existing(
    calibfit::McuModelAdapter* adapter, const uint8_t* raw, std::size_t n) {
  return adapter && adapter->deserialize(raw,n);
}
