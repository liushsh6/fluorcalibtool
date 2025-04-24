#include "QrCodeCombo.h"

QrCodeCombo::QrCodeCombo() : QrCodeCombo{0, "", 0} {}

QrCodeCombo::QrCodeCombo(unsigned char aVersionNum, QString aCombCode,
                         unsigned char aBatchNum)
    : m_versionNum{aVersionNum}, m_combCode{aCombCode}, m_batchNum{aBatchNum} {}

QrCodeCombo::QrCodeCombo(unsigned char aVersionNum, QString aCombCode,
                         unsigned char aBatchNum, QDate aProdDate,
                         unsigned char aValidMonth)
    : m_versionNum{aVersionNum},
      m_combCode{aCombCode},
      m_batchNum{aBatchNum},
      m_prodDate{aProdDate},
      m_validMonth{aValidMonth} {}

unsigned short QrCodeCombo::headVersion() const { return m_headVersion; }

void QrCodeCombo::setHeadVersion(unsigned short aHeadVersion) {
  m_headVersion = aHeadVersion;
}

unsigned char QrCodeCombo::head() const { return m_head; }

void QrCodeCombo::setHead(unsigned char aHead) { m_head = aHead; }

unsigned char QrCodeCombo::versionNum() const { return m_versionNum; }

void QrCodeCombo::setVersionNum(unsigned char aVersionNum) {
  m_versionNum = aVersionNum;
}

const QString& QrCodeCombo::combCode() const { return m_combCode; }

void QrCodeCombo::setCombCode(QString aCombCode) { m_combCode = aCombCode; }

unsigned char QrCodeCombo::batchNum() const { return m_batchNum; }
void QrCodeCombo::setBatchNum(unsigned char aBatchNum) {
  m_batchNum = aBatchNum;
}

const QDate& QrCodeCombo::prodDate() const { return m_prodDate; }
void QrCodeCombo::setProdDate(QDate aProdDate) { m_prodDate = aProdDate; }

unsigned int QrCodeCombo::prodBatch() const {
  return prodBatch(prodDate(), batchNum());
}

unsigned char QrCodeCombo::validMonth() const { return m_validMonth; }
void QrCodeCombo::setValidMonth(unsigned char aValidMonth) {
  m_validMonth = aValidMonth;
}

const QDate& QrCodeCombo::qcBatch() const { return m_qcBatch; }
void QrCodeCombo::setQcBatch(QDate aQcBatch) { m_qcBatch = aQcBatch; }

unsigned int QrCodeCombo::prodBatch(QDate date, unsigned int batchNum) {
  return date.year() * 10000 + date.month() * 100 + batchNum;
}