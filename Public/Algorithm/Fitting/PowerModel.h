#ifndef POWERMODEL_H
#define POWERMODEL_H
#include "Interface/FitModel.h"

namespace calib {

// 12. 幂函数拟合  y = a * x^b
class PowerModel : public FitModel {
  std::array<double, 2> m_para{{0.0, 1.0}};  // a,b

 public:
  bool fit(const std::vector<double>& x, const std::vector<double>& y) override;

  double predict(double x) const override;
  double inverse(double y) const override;

  QByteArray serialise() const override;
  bool deserialise(QByteArray& in) override;

  std::string toString() const override;
  QString params() const override;
};

}  // namespace calib

#endif  // POWERMODEL_H
