#ifndef INSTRDEF_H
#define INSTRDEF_H

#include <cstdint>
enum class Instruction : uint8_t {
  Unknown = 0x00,             // 未知
  HandShake = 0x01,           // 握手
  ContinuousMeasure = 0x02,   // 连续测量
  CalibrationMeasure = 0x03,  // 标定测量
};

#endif  // INSTRDEF_H
