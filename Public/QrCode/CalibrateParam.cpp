#include "CalibrateParam.h"

#include <QStringList>

#include "Public/Utils/MacrosLog.h"

CalibrateParam::CalibrateParam()
    : m_calMethod(ECalibrateMethod::OnePointLinear) {}

ECalibrateMethod CalibrateParam::calMethod() const { return m_calMethod; }

void CalibrateParam::setCalMethod(ECalibrateMethod aCalMethod) {
  m_calMethod = aCalMethod;
}

const std::vector<double>& CalibrateParam::paramVect() const {
  return m_paramVect;
}

void CalibrateParam::setParamVect(std::vector<double> aParamVect) {
  m_paramVect = aParamVect;
}

QByteArray CalibrateParam::cvtParam2Bytes(
    const std::vector<double>& paramVect) {
  QByteArray bytes;
  for (const double& param : paramVect) {
    bytes.append(QByteArray::fromRawData(reinterpret_cast<const char*>(&param),
                                         sizeof(double)));
  }
  return bytes;
}

std::vector<double> CalibrateParam::cvtBytes2Param(
    const QByteArray& byteArray) {
  std::size_t paramSize = byteArray.size() / sizeof(double);
  std::size_t paramRemain = byteArray.size() % sizeof(double);
  if (paramRemain) {
    LOG_WARN << "calibration byte array remain not zero. size:"
             << byteArray.size();
  }
  std::vector<double> paramVect;
  for (std::size_t index = 0; index < paramSize; ++index) {
    double paramValue;
    memcpy(&paramValue, byteArray.mid(index * sizeof(double)).data(),
           sizeof(double));
    paramVect.emplace_back(paramValue);
  }
  return paramVect;
}

QString CalibrateParam::cvtParam2String(const std::vector<double>& paramVect) {
  QStringList strList;
  for (const double& fValue : paramVect) {
    strList.append(QString::number(fValue));
  }
  return strList.join(", ");
}
