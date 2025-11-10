#pragma once

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <limits>

namespace calibfit {

// C++14 版本的 clamp（等价于 C++17 std::clamp）
template <typename T, typename Compare>
inline const T &clamp_value(const T &value, const T &low, const T &high,
                            Compare comp) {
  if (comp(value, low))
    return low;
  if (comp(high, value))
    return high;
  return value;
}

template <typename T>
inline const T &clamp_value(const T &value, const T &low, const T &high) {
  return clamp_value(value, low, high, std::less<T>());
}

namespace detail {

// C++14兼容的SFINAE检测 - 检测是否存在 eval_inverse(double) const
template <class T> class has_eval_inverse {
  template <class U>
  static auto test(int) -> decltype(std::declval<const U>().eval_inverse(0.0),
                                    std::true_type());
  template <class> static auto test(...) -> std::false_type;

public:
  static constexpr bool value =
      std::is_same<decltype(test<T>(0)), std::true_type>::value;
};

// C++14兼容的SFINAE检测 - 检测是否存在 format_params(char*, size_t) const
template <class T> class has_format_params {
  template <class U>
  static auto
  test(int) -> decltype(std::declval<const U>().format_params((char *)nullptr,
                                                              std::size_t{}),
                        std::true_type());
  template <class> static auto test(...) -> std::false_type;

public:
  static constexpr bool value =
      std::is_same<decltype(test<T>(0)), std::true_type>::value;
};

inline bool append_format(char *&out, std::size_t &remain, const char *fmt,
                          ...) {
  if (!out || !remain)
    return false;
  va_list args;
  va_start(args, fmt);
  int n = std::vsnprintf(out, remain, fmt, args);
  va_end(args);
  if (n < 0 || static_cast<std::size_t>(n) >= remain)
    return false;
  out += static_cast<std::size_t>(n);
  remain -= static_cast<std::size_t>(n);
  return true;
}

} // namespace detail

} // namespace calibfit
