// Both toolchains use this exact source. Compare the printed complete wire
// messages byte-for-byte; no numerical model or Qt dependency is linked.
#include "database/calibfit/codec/FitResultCodec.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#if defined(PB_PROTO_HEADER_VERSION)
#include "pb_encode.h"
#endif

int main() {
  using namespace calibfit;
  for (int id=1;id<=13;++id) {
    const auto algo=static_cast<FittingAlgo>(id);
    for (int variant=0;variant<8;++variant) {
      core::Parameters p{};
      if(id<=10) {
        p.scalar_count=(id<=4?2:(id==5 || id==6?3:(id==7 || id==10?4:5)));
        for(unsigned i=0;i<p.scalar_count;++i)
          p.scalars[i]=float((i+1)*1.75+0.125*variant+0.03125*id);
      } else {
        p.segment_count=2;
        p.degree=(id==13?unsigned(2+variant%4):0);
        const unsigned count=(id==11?4u:(id==12?2u:p.degree+1u));
        for (unsigned i=0;i<p.segment_count;++i) {
          auto& seg=p.segments[i];
          seg.x0=float(2+20*i+variant);
          seg.coefficient_count=count;
          for(unsigned j=0;j<count;++j)
            seg.coefficients[j]=float((j+1)*0.375+(i+1)*1.25+
                                       0.125*variant+0.03125*id);
        }
      }
      core::FitResult result;
      if(!core::FitResult::from_parameters(
          algo,core::Domain{double(1+variant),double(128+variant)},p,result))
        return 2;
      codec::WireFitting wire{};
      if(!codec::encode_fit_result(result,wire)) return 3;

#if defined(PB_PROTO_HEADER_VERSION)
      std::array<std::uint8_t,1024> bytes{};
      pb_ostream_t stream=pb_ostream_from_buffer(bytes.data(),bytes.size());
      if(!pb_encode(&stream,fluor_Fitting_fields,&wire)) return 4;
      const std::size_t n=stream.bytes_written;
#else
      const std::string bytes=wire.SerializeAsString();
      const std::size_t n=bytes.size();
#endif
      std::printf("%02d/%02d ",id,variant);
      for(std::size_t i=0;i<n;++i)
        std::printf("%02x",static_cast<unsigned>(
                     static_cast<std::uint8_t>(bytes[i])));
      std::printf("\n");
    }
  }
  return 0;
}
