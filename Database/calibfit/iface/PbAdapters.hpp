#pragma once

#include "fitting.pb.h"

#if defined(PB_PROTO_HEADER_VERSION)
extern "C" {
#include "pb.h"
#include "pb_decode.h"
#include "pb_encode.h"
}
#endif

#if defined(PB_PROTO_HEADER_VERSION)

template <typename PbStruct, const pb_field_t *Fields>
struct GenericPbAdapter {
  using Pb = PbStruct;

  static size_t byte_size(const Pb &p) {
    pb_ostream_t stream = PB_OSTREAM_SIZING;
    if (!pb_encode(&stream, Fields, &p))
      return 0;
    return stream.bytes_written;
  }

  static bool serialize(const Pb &p, uint8_t *buf, size_t cap,
                        size_t *out_len) {
    pb_ostream_t stream = pb_ostream_from_buffer(buf, cap);
    if (!pb_encode(&stream, Fields, &p))
      return false;
    if (out_len)
      *out_len = stream.bytes_written;
    return true;
  }

  static bool parse(Pb &out, const uint8_t *buf, size_t len) {
    out = {};
    pb_istream_t stream = pb_istream_from_buffer(buf, len);
    return pb_decode(&stream, Fields, &out);
  }
};

using LinearPbAdapter =
    GenericPbAdapter<fluor_ParamsLinear, fluor_ParamsLinear_fields>;
using LogPbAdapter =
    GenericPbAdapter<fluor_ParamsLog, fluor_ParamsLog_fields>;
using ExpPbAdapter =
    GenericPbAdapter<fluor_ParamsExp, fluor_ParamsExp_fields>;
using PowerPbAdapter =
    GenericPbAdapter<fluor_ParamsPower, fluor_ParamsPower_fields>;
using HillPbAdapter =
    GenericPbAdapter<fluor_ParamsHill, fluor_ParamsHill_fields>;
using Logist3PPbAdapter =
    GenericPbAdapter<fluor_ParamsLogist3P, fluor_ParamsLogist3P_fields>;
using Logist4PPbAdapter =
    GenericPbAdapter<fluor_ParamsLogist4P, fluor_ParamsLogist4P_fields>;
using Logist5PPbAdapter =
    GenericPbAdapter<fluor_ParamsLogist5P, fluor_ParamsLogist5P_fields>;
using Exp5PPbAdapter =
    GenericPbAdapter<fluor_ParamsExp5P, fluor_ParamsExp5P_fields>;
using MMFPbAdapter =
    GenericPbAdapter<fluor_ParamsMMF, fluor_ParamsMMF_fields>;
using PolyPbAdapter =
    GenericPbAdapter<fluor_ParamsPoly, fluor_ParamsPoly_fields>;
using MultiLinePbAdapter =
    GenericPbAdapter<fluor_ParamsMultiLine, fluor_ParamsMultiLine_fields>;
using SplinePbAdapter =
    GenericPbAdapter<fluor_ParamsSplineCubic, fluor_ParamsSplineCubic_fields>;

#else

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

#endif
