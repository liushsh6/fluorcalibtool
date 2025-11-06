#pragma once

#include "fitting.pb.h"

#if defined(PB_PROTO_HEADER_VERSION)
extern "C" {
#include "pb.h"
#include "pb_decode.h"
#include "pb_encode.h"
}
#endif

namespace calibfit {

#if defined(PB_PROTO_HEADER_VERSION)

template <typename PbStruct, const pb_field_t *Fields>
struct NanoPbAdapterBase {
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

#define CALIBFIT_DEFINE_ADAPTER(NAME, STRUCT, FIELDS)                         \
  struct NAME : NanoPbAdapterBase<STRUCT, FIELDS> {}

CALIBFIT_DEFINE_ADAPTER(LinearAdapter, fluor_ParamsLinear,
                        fluor_ParamsLinear_fields);
CALIBFIT_DEFINE_ADAPTER(LogAdapter, fluor_ParamsLog, fluor_ParamsLog_fields);
CALIBFIT_DEFINE_ADAPTER(ExpAdapter, fluor_ParamsExp, fluor_ParamsExp_fields);
CALIBFIT_DEFINE_ADAPTER(PowerAdapter, fluor_ParamsPower,
                        fluor_ParamsPower_fields);
CALIBFIT_DEFINE_ADAPTER(HillAdapter, fluor_ParamsHill,
                        fluor_ParamsHill_fields);
CALIBFIT_DEFINE_ADAPTER(Logist3PAdapter, fluor_ParamsLogist3P,
                        fluor_ParamsLogist3P_fields);
CALIBFIT_DEFINE_ADAPTER(Logist4PAdapter, fluor_ParamsLogist4P,
                        fluor_ParamsLogist4P_fields);
CALIBFIT_DEFINE_ADAPTER(Logist5PAdapter, fluor_ParamsLogist5P,
                        fluor_ParamsLogist5P_fields);
CALIBFIT_DEFINE_ADAPTER(Exp5PAdapter, fluor_ParamsExp5P,
                        fluor_ParamsExp5P_fields);
CALIBFIT_DEFINE_ADAPTER(MMFAdapter, fluor_ParamsMMF, fluor_ParamsMMF_fields);
CALIBFIT_DEFINE_ADAPTER(PolyAdapter, fluor_ParamsPoly,
                        fluor_ParamsPoly_fields);
CALIBFIT_DEFINE_ADAPTER(MultiLineAdapter, fluor_ParamsMultiLine,
                        fluor_ParamsMultiLine_fields);
CALIBFIT_DEFINE_ADAPTER(SplineAdapter, fluor_ParamsSplineCubic,
                        fluor_ParamsSplineCubic_fields);

#undef CALIBFIT_DEFINE_ADAPTER

#else

template <typename PbType> struct ProtoAdapterBase {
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

#define CALIBFIT_DEFINE_ADAPTER(NAME, TYPE) struct NAME : ProtoAdapterBase<TYPE> {}

CALIBFIT_DEFINE_ADAPTER(LinearAdapter, fluor::ParamsLinear);
CALIBFIT_DEFINE_ADAPTER(LogAdapter, fluor::ParamsLog);
CALIBFIT_DEFINE_ADAPTER(ExpAdapter, fluor::ParamsExp);
CALIBFIT_DEFINE_ADAPTER(PowerAdapter, fluor::ParamsPower);
CALIBFIT_DEFINE_ADAPTER(HillAdapter, fluor::ParamsHill);
CALIBFIT_DEFINE_ADAPTER(Logist3PAdapter, fluor::ParamsLogist3P);
CALIBFIT_DEFINE_ADAPTER(Logist4PAdapter, fluor::ParamsLogist4P);
CALIBFIT_DEFINE_ADAPTER(Logist5PAdapter, fluor::ParamsLogist5P);
CALIBFIT_DEFINE_ADAPTER(Exp5PAdapter, fluor::ParamsExp5P);
CALIBFIT_DEFINE_ADAPTER(MMFAdapter, fluor::ParamsMMF);
CALIBFIT_DEFINE_ADAPTER(PolyAdapter, fluor::ParamsPoly);
CALIBFIT_DEFINE_ADAPTER(MultiLineAdapter, fluor::ParamsMultiLine);
CALIBFIT_DEFINE_ADAPTER(SplineAdapter, fluor::ParamsSplineCubic);

#undef CALIBFIT_DEFINE_ADAPTER

#endif

} // namespace calibfit
