#pragma once

#include "fitting.pb.h"

template <typename PbType> struct GenericPbAdapter {
  using Pb = PbType;
  static size_t byte_size(const Pb &p) {
    return static_cast<size_t>(p.ByteSizeLong());
  }
  static bool serialize(const Pb &p, uint8_t *buf, size_t cap,
                        size_t *out_len) {
    const size_t need = byte_size(p);
    if (need > cap)
      return false;
    if (!p.SerializeToArray(buf, static_cast<int>(need)))
      return false;
    if (out_len)
      *out_len = need;
    return true;
  }
  static bool parse(Pb &out, const uint8_t *buf, size_t len) {
    return out.ParseFromArray(buf, static_cast<int>(len));
  }
};

using LinearPbAdapter = GenericPbAdapter<fluor::ParamsLinear>;
using LogPbAdapter = GenericPbAdapter<fluor::ParamsLog>;
using ExpPbAdapter = GenericPbAdapter<fluor::ParamsExp>;
using PowerPbAdapter = GenericPbAdapter<fluor::ParamsPower>;
using HillPbAdapter = GenericPbAdapter<fluor::ParamsHill>;
using Logist3PPbAdapter = GenericPbAdapter<fluor::ParamsLogist3P>;
using Logist4PPbAdapter = GenericPbAdapter<fluor::ParamsLogist4P>;
using Logist5PPbAdapter = GenericPbAdapter<fluor::ParamsLogist5P>;
using Exp5PPbAdapter = GenericPbAdapter<fluor::ParamsExp5P>;
using MMFPbAdapter = GenericPbAdapter<fluor::ParamsMMF>;
using PolyPbAdapter = GenericPbAdapter<fluor::ParamsPoly>;
using MultiLinePbAdapter = GenericPbAdapter<fluor::ParamsMultiLine>;
using SplinePbAdapter = GenericPbAdapter<fluor::ParamsSplineCubic>;
