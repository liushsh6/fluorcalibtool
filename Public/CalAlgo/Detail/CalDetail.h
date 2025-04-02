#ifndef PUB_CALALGO_DETAIL_CALDETAIL_H
#define PUB_CALALGO_DETAIL_CALDETAIL_H

#include <QString>
#include <vector>

#include "Common/GlobalEnum.h"

class CalDetail {
 public:
  CalDetail(ECalibrateMethod aCalMethod = ECalibrateMethod::Unknown,
            QString aFormula = "",
            const std::vector<QString>& aParamNameVect = std::vector<QString>(),
            unsigned int aPointSize = 0, bool aMultiSeg = false);

  ECalibrateMethod calMethod() const;
  QString formula() const;
  const std::vector<QString>& paramNameVect() const;
  unsigned int pointSize() const;
  bool multiSeg() const;

  void setCalMethod(ECalibrateMethod aCalMethod);
  void setFormula(QString aFormula);
  void setParamNameVect(const std::vector<QString>& aParamNameVect);
  void setPointSize(unsigned int aPointSize);
  void setMultiSeg(bool aMultiSeg);

  /** @brief:   定标方法相关详情 **/
  static const CalDetail& detail(ECalibrateMethod calMethod);
  static QString formula(ECalibrateMethod calMethod);
  static const std::vector<QString>& paramNameVect(ECalibrateMethod calMethod);
  static unsigned int pointSize(ECalibrateMethod calMethod);
  static unsigned int paramSize(ECalibrateMethod calMethod);
  static bool multiSeg(ECalibrateMethod calMethod);

 private:
  /** @brief:	定标方法 **/
  ECalibrateMethod m_calMethod;
  /** @brief:	公式 **/
  QString m_formula;

  /** @brief:	参数名称列表 **/
  std::vector<QString> m_paramNameVect;

  /** @brief:	定标点个数 **/
  unsigned int m_pointSize;

  /** @brief:	是否支持多段定标 **/
  bool m_multiSeg;
};

#endif  // PUB_CALALGO_DETAIL_CALDETAIL_H
