#include "CalibrateParam.h"

#include <QBuffer>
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
  QByteArray byteArr;
  QBuffer buffer1(&byteArr);
  buffer1.open(QIODevice::WriteOnly);
  QDataStream in(&buffer1);
  in.setVersion(QDataStream::Qt_4_6);
  in << paramVect;

  return byteArr;
}

std::vector<double> CalibrateParam::cvtBytes2Param(QByteArray& byteArray) {
  std::vector<double> paramVect;

  QBuffer buffer(&byteArray);
  buffer.open(QIODevice::ReadOnly);
  QDataStream out(&buffer);
  out.setVersion(QDataStream::Qt_4_6);
  out >> paramVect;

  return paramVect;
}

QString CalibrateParam::cvtParam2String(const std::vector<double>& paramVect) {
  QStringList strList;
  for (const double& fValue : paramVect) {
    strList.append(QString::number(fValue));
  }
  return strList.join(", ");
}
