#include "QrCodeItem.h"

QrCodeItem::QrCodeItem() {}

const QString &QrCodeItem::itemCode() const { return m_itemCode; }

void QrCodeItem::setItemCode(QString aItemCode) { m_itemCode = aItemCode; }

const CalibrateParam &QrCodeItem::calParam() const { return m_calParam; }

void QrCodeItem::setCalParam(const CalibrateParam &aCalParam) {
  m_calParam = aCalParam;
}

void QrCodeItem::setCalMethod(ECalibrateMethod aCalMethod) {
  m_calParam.setCalMethod(aCalMethod);
}
void QrCodeItem::setParamVect(std::vector<double> aParamVect) {
  m_calParam.setParamVect(aParamVect);
}

double QrCodeItem::qc1Lower() const { return m_qc1Lower; }
void QrCodeItem::setQc1Lower(double aLower) { m_qc1Lower = aLower; }

double QrCodeItem::qc1Upper() const { return m_qc1Upper; }
void QrCodeItem::setQc1Upper(double aUpper) { m_qc1Upper = aUpper; }

double QrCodeItem::qc2Lower() const { return m_qc2Lower; }
void QrCodeItem::setQc2Lower(double aLower) { m_qc2Lower = aLower; }

double QrCodeItem::qc2Upper() const { return m_qc2Upper; }
void QrCodeItem::setQc2Upper(double aUpper) { m_qc2Upper = aUpper; }
