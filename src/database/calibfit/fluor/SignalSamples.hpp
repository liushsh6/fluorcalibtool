#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace fluor_signal {
inline bool decodeLittleEndian(const uint8_t *bytes, std::size_t byteCount,
                               std::size_t declaredCount,
                               std::size_t maximumCount,
                               std::vector<uint16_t> &out) {
  out.clear();
  if (!bytes || !declaredCount || declaredCount > maximumCount ||
      byteCount % 2 || byteCount / 2 != declaredCount)
    return false;
  out.reserve(declaredCount);
  for (std::size_t i = 0; i < declaredCount; ++i)
    out.push_back(uint16_t(bytes[2 * i]) |
                  uint16_t(uint16_t(bytes[2 * i + 1]) << 8));
  return true;
}
} // namespace fluor_signal
