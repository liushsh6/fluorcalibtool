#ifndef CALIBRATEPARAM_H
#define CALIBRATEPARAM_H

#include <QByteArray>

#include "Common/GlobalEnum.h"

class CalibrateParam {
 public:
  CalibrateParam();

  ECalibrateMethod calMethod() const;
  void setCalMethod(ECalibrateMethod newCalMethod);

  const std::vector<double>& paramVect() const;
  void setParamVect(std::vector<double> aParamVect);

  static QByteArray cvtParam2Bytes(const std::vector<double>& paramVect);
  static std::vector<double> cvtBytes2Param(const QByteArray& byteArray);

  static QString cvtParam2String(const std::vector<double>& paramVect);

 private:
  /** @brief: 定标类型 **/
  ECalibrateMethod m_calMethod;

  /** @brief: 定标参数 **/
  std::vector<double> m_paramVect;
};

#endif  // CALIBRATEPARAM_H
