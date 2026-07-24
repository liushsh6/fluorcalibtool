#ifndef QRCODECOMBO_H
#define QRCODECOMBO_H

#include <QDate>

/************************************************************
 * 二维码使用ASCII编码，数据分两级
 * 第一级：使用分号分隔
 * 第二级：使用逗号间隔。
 * 整数字段：使用十六进制字符串（0-9a-f）
 * 文本字段：ASCII编码的英文。
 *
 * 有关多语言：
 *       有项目使用了GBK编码，GBK使用双字节编码方案，编码范围从8140至FEFE（剔除xx7F），共23940个码位。
 *       原有的ASCII码（即0x00到0x7F之间的字符）保持不变。
 *       **由于GBK编码主要是支持中文字符集，支持部分欧洲语言，但不支持葡萄牙语等。**
 *       **因此试剂二维码中尽量只使用ASCII码表示数字，与软件数据做映射来表示多语言。**
 ************************************************************/
class QrCodeCombo {
 public:
  constexpr static unsigned int sg_fieldSize = 6;
  QrCodeCombo();
  QrCodeCombo(unsigned char aVersionNum, QString aCombCode,
              unsigned char aBatchNum);
  QrCodeCombo(unsigned char aVersionNum, QString aCombCode,
              unsigned char aBatchNum, QDate aProdDate,
              unsigned char aValidMonth);

  unsigned short headVersion() const;
  void setHeadVersion(unsigned short aHeadVersion);

  unsigned char head() const;
  void setHead(unsigned char aHead);

  unsigned char versionNum() const;
  void setVersionNum(unsigned char aVersionNum);

  const QString& combCode() const;
  void setCombCode(QString aCombCode);

  unsigned char batchNum() const;
  void setBatchNum(unsigned char aBatchNum);

  const QDate& prodDate() const;
  void setProdDate(QDate aProdDate);

  unsigned int prodBatch() const;

  unsigned char validMonth() const;
  void setValidMonth(unsigned char aValidMonth);

  const QDate& qcBatch() const;
  void setQcBatch(QDate aQcBatch);

  static unsigned int prodBatch(QDate date, unsigned int batchNum);

 private:
  /** @brief:   固定头部和版本信息 **/
  union {
    unsigned short m_headVersion;
    struct {
      /** @brief:   头 **/
      unsigned char m_head;
      /** @brief:   二维码版本编号 **/
      unsigned char m_versionNum;
    };
  };
  /** @brief:   试剂代号。例：ALB/AST/ALT/TB **/
  QString m_combCode;
  /** @brief:   产品批号。例：20230901 **/
  unsigned char m_batchNum;
  /** @brief:   生产日期。例：20230919 **/
  QDate m_prodDate;
  /** @brier:   有效月数。例：12 **/
  unsigned char m_validMonth;
  /** @brief:   质控批号。例：20230910 **/
  QDate m_qcBatch;
};

#endif  // QRCODECOMBO_H
