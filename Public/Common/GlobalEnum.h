#ifndef GLOBALENUM_H
#define GLOBALENUM_H

/** @brief: 定标类型 **/
/** @brief:  **/
enum class ECalibrateMethod : char {
  OnePointLinear = 1,  // 1点线性法
  TwoPointLinear = 2,  // 2点线性法
  FivePointLogic = 3,  // 5点非线性逻辑法

  FourPointLogic = 4,  // 4点非线性逻辑法
  FivePointExp = 5,    // 5点非线性指数法
  FivePointPoly = 6,   // 5点非线性多项式法
  Unknown = -1
};

Q_DECLARE_METATYPE(ECalibrateMethod)

#endif  // GLOBALENUM_H
