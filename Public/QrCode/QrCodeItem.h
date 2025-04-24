#ifndef QRCODEITEM_H
#define QRCODEITEM_H

#include "CalibrateParam.h"

class QrCodeItem {
 public:
  constexpr static unsigned int sg_fieldSize = 7;

  QrCodeItem();

  const QString &itemCode() const;
  void setItemCode(QString aItemCode);

  const CalibrateParam &calParam() const;
  void setCalParam(const CalibrateParam &aCalParam);

  void setCalMethod(ECalibrateMethod aCalMethod);
  void setParamVect(std::vector<double> aParamVect);

  double qc1Lower() const;
  void setQc1Lower(double aLower);

  double qc1Upper() const;
  void setQc1Upper(double aUpper);

  double qc2Lower() const;
  void setQc2Lower(double aLower);

  double qc2Upper() const;
  void setQc2Upper(double aUpper);

 private:
  /** @brief:   项目代码 **/
  QString m_itemCode;

  /** @brief:   定标参数，第二级逗号分割 **/
  CalibrateParam m_calParam;

  /** @brief:	水平一靶值 **/
  double m_qc1Lower;
  /** @brief:	水平一标准差 **/
  double m_qc1Upper;

  /** @brief:	水平一靶值 **/
  double m_qc2Lower;
  /** @brief:	水平二标准差 **/
  double m_qc2Upper;
};

#endif  // QRCODEITEM_H
