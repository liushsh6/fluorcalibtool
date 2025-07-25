#ifndef FITTINGENUMDEF_H
#define FITTINGENUMDEF_H

namespace calib {

enum class FiitingAlgo {
  Linear = 0,     // 1. 直线拟合
  Ploynomial,     // 2. 多项式
  Spline,         // 3. 三次样条
  Logistic4P,     // 4. 逻辑斯蒂4参数
  Logistic5P,     // 5. 逻辑斯蒂5参数
  Logistic5PExp,  // 6. 逻辑斯蒂5参数（多项式法）
  MultiLine,      // 7. 分段线性
};

}

#endif  // FITTINGENUMDEF_H
