#ifndef PUB_CALALGO_ABS_ACALALGO_H
#define PUB_CALALGO_ABS_ACALALGO_H

#include "ICalAlgo.h"

class ACalAlgo : public ICalAlgo {
 public:
  ACalAlgo();
  ~ACalAlgo();

  static bool isZero(double value);

  /** @brief:	设置定标参数向量 **/
  virtual bool init(const std::vector<double>& paramVect) override;

  /** @brief:	设置定标参数向量 **/
  virtual bool isInited() const override;

  /** @brief:	定标参数向量 **/
  virtual const std::vector<double>& paramVect() const override;

 protected:
  double param(std::size_t pos) const;

 protected:
  bool m_inited;
  std::vector<double> m_paramVect;
};

#endif  // PUB_CALALGO_ABS_ACALALGO_H
