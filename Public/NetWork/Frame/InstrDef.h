#ifndef INSTRDEF_H
#define INSTRDEF_H

enum class Instruction : uint {
  Unknown = 0x0000,             // 未知
  HandShake = 0x0001,           // 握手
  ContinuousMeasure = 0x1001,   // 连续测量
  CalibrationMeasure = 0x1002,  // 标定测量
};

#endif  // INSTRDEF_H
