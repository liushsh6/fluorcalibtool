#ifndef FITTINGENUMDEF_H
#define FITTINGENUMDEF_H

namespace calib {

enum class FiitingAlgo {
  // 1. 直线拟合  y = k x + b
  Linear = 0,

  // 2. 多项式 y = Σ a_i x^i
  Ploynomial = 1,

  // 3. 三次样条
  // y = c_i + b_i (x−x_i) + a_i (x−x_i)^2 + R_i (x−x_i)^3
  Spline = 2,

  // 4. 逻辑斯蒂4参数
  // y = (a-d)/(1+(x/c)^b)+d
  Logistic4P = 3,

  // 5. 逻辑斯蒂5参数
  // y = R + K / (1 +exp( -(A + Bln x + Cx))
  Logistic5P = 4,

  // 6. 逻辑斯蒂5参数（多项式法）
  // y = e + a · exp( b·ln x + c·(ln x)² + d·(ln x)³ )
  Logistic5PExp = 5,

  // 7. 分段线性
  // y = k_i x + b_i   (x_i ≤ x < x_{i+1})
  MultiLine = 6,

  // 8. 多项式5点法
  // y = c_i + b_i (x−x_i) + a_i (x−x_i)^2 + R_i (x−x_i)^3
  Ploynomial5P = 7,

  // 9. 逻辑斯蒂3参数
  // y = a / (1 + b * exp(-c x))
  Logistic3P = 8,

  // 10.四参数增长模型
  // y = (a * b + c * x^d) / (b + x^d)
  MMFModel = 9,

  // 11.对数拟合 y = a + b * ln(x)
  Logarithm = 10,

  // 12.幂函数拟合 y = a * x^b
  Power = 11,

  // 13.指数拟合
  // y = a * exp(b * x)
  Exponential = 12,

  // 14.希尔曲线拟合
  // y = a * x^b / (c^b + x^b)
  Hill = 13
};

}

#endif  // FITTINGENUMDEF_H
