#ifndef HILLMODEL_H
#define HILLMODEL_H

#include <QByteArray>
#include <QDataStream>
#include <QString>
#include <QStringList>
#include <array>
#include <vector>

#include "Interface/FitModel.h"

// Eigen（LM + 数值雅可比）
#include <Eigen/Core>
#include <unsupported/Eigen/NonLinearOptimization>
#include <unsupported/Eigen/NumericalDiff>

namespace calib {

// 14. 希尔曲线  y = a * x^b / (c^b + x^b)
class HillModel : public FitModel {
 public:
  HillModel() = default;
  ~HillModel() override = default;

  bool fit(const std::vector<double>& x, const std::vector<double>& y) override;

  double predict(double x) const override;
  double inverse(double y) const override;

  // 文本/序列化（按 LineModel 风格）
  QByteArray serialise() const override;
  bool deserialise(QByteArray& in) override;
  std::string toString() const override;
  QString params() const override;

 private:
  // 真实参数：a>0, b>0, c>0
  std::array<double, 3> m_para{{1.0, 1.0, 1.0}};  // a,b,c
  bool m_fitted = false;

  // ====== LM 残差 functor（满足 Eigen 概念）======
  struct Functor {
    using Scalar = double;
    enum {
      InputsAtCompileTime = Eigen::Dynamic,
      ValuesAtCompileTime = Eigen::Dynamic
    };
    using InputType =
        Eigen::Matrix<Scalar, InputsAtCompileTime, 1>;  // p=[alpha,beta,gamma]
    using ValueType =
        Eigen::Matrix<Scalar, ValuesAtCompileTime, 1>;  // residuals
    using JacobianType =
        Eigen::Matrix<Scalar, ValuesAtCompileTime, InputsAtCompileTime>;

    Functor(const std::vector<double>& x, const std::vector<double>& y)
        : X(x), Y(y), m_inputs(3), m_values((int)x.size()) {}

    int inputs() const { return m_inputs; }
    int values() const { return m_values; }

    int operator()(const InputType& p, ValueType& fvec) const {
      const double a = std::exp(p[0]);
      const double b = std::exp(p[1]);
      const double c = std::exp(p[2]);

      const int n = (int)X.size();
      for (int i = 0; i < n; ++i) {
        const double xi = std::max(0.0, X[i]);
        double xb = (xi <= 0.0) ? 0.0 : std::exp(b * std::log(xi));  // x^b
        const double cb = std::exp(b * std::log(c));
        const double yi = (a * xb) / (cb + xb);
        fvec[i] = yi - Y[i];
      }
      return 0;
    }

    const std::vector<double>& X;
    const std::vector<double>& Y;
    const int m_inputs;
    const int m_values;
  };

  // 初值估计
  static Eigen::VectorXd guess(const std::vector<double>& x,
                               const std::vector<double>& y);
};

}  // namespace calib

#endif  // HILLMODEL_H
