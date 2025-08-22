#ifndef MMFMODEL_H
#define MMFMODEL_H

#include "Interface/FitModel.h"

// 需要 Eigen（含 LM）
#include <Eigen/Core>
#include <unsupported/Eigen/NonLinearOptimization>
#include <unsupported/Eigen/NumericalDiff>

namespace calib {

// 10.四参数增长模型 y = (a*b + c*x^d) / (b + x^d)
// 拟合参数存放为实际参数: a, c, b, d（注意 b>0, d>0）
class MMFModel : public FitModel {
 public:
  bool fit(const std::vector<double>& x, const std::vector<double>& y) override;

  double predict(double x) const override;
  double inverse(double y) const override;

  QString params() const override;
  QByteArray serialise() const override;
  bool deserialise(QByteArray& in) override;

  std::string toString() const override {
    std::ostringstream os;
    os << "a=" << theta_.a << "\nb=" << theta_.b << "\nc=" << theta_.c
       << "\nd=" << theta_.d;
    return os.str();
  }

 private:
  // 内部：把“优化变量”转换到“真实参数”
  struct RealParams {
    double a = NAN, c = NAN, b = NAN, d = NAN;
  };

  // 反参数化：输入优化变量 p = [a, c, beta, delta]，返回真实参数
  static RealParams unpack(const Eigen::VectorXd& p) {
    RealParams rp;
    rp.a = p[0];
    rp.c = p[1];
    rp.b = std::exp(p[2]);  // b>0
    rp.d = std::exp(p[3]);  // d>0
    return rp;
  }

  // 计算模型
  static double model_y(double x, const RealParams& p) {
    const double xd = std::pow(x, p.d);
    return (p.a * p.b + p.c * xd) / (p.b + xd);
  }

  // 初值估计
  static Eigen::VectorXd guessParams(const std::vector<double>& xs,
                                     const std::vector<double>& ys);

  // 保存真实参数
  RealParams theta_;
  bool fitted_ = false;

  // —— LM 残差 functor（满足 Eigen 的概念要求）——
  struct Functor {
    using Scalar = double;
    enum {
      InputsAtCompileTime = Eigen::Dynamic,
      ValuesAtCompileTime = Eigen::Dynamic
    };
    using InputType =
        Eigen::Matrix<Scalar, InputsAtCompileTime, 1>;  // p=[a,c,beta,delta]
    using ValueType =
        Eigen::Matrix<Scalar, ValuesAtCompileTime, 1>;  // residuals
    using JacobianType =
        Eigen::Matrix<Scalar, ValuesAtCompileTime, InputsAtCompileTime>;

    Functor(const std::vector<double>& x, const std::vector<double>& y)
        : x_(x), y_(y), m_inputs(4), m_values(static_cast<int>(x.size())) {}

    // 变量/残差的维数（运行时）
    int inputs() const { return m_inputs; }
    int values() const { return m_values; }

    // 计算残差 r_i = y_i - f(x_i; params)
    int operator()(const InputType& p, ValueType& fvec) const {
      // 反参数化：p = [a, c, beta, delta]
      const double a = p[0];
      const double c = p[1];
      const double b = std::exp(p[2]);  // b>0
      const double d = std::exp(p[3]);  // d>0

      const int n = static_cast<int>(x_.size());
      for (int i = 0; i < n; ++i) {
        const double xi = std::max(0.0, x_[i]);
        const double xd = std::pow(xi, d);
        const double yi = (a * b + c * xd) / (b + xd);
        fvec[i] = yi - y_[i];
      }
      return 0;
    }

    const std::vector<double>& x_;
    const std::vector<double>& y_;
    const int m_inputs;
    const int m_values;
  };
};

}  // namespace calib

#endif  // MMFMODEL_H
