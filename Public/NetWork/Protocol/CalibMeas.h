#ifndef CALIBMEAS_H
#define CALIBMEAS_H

#include "../Frame/ICmdData.h"
#include "Public/Common/GlobalEnum.h"

class CalibMeasRqs : public cdt::ICmdData {
 public:
  int m_times;  // 测量次数
  int m_count;  // 测量数量

 public:
  QByteArray toJson() override {
    QVariantMap obj;
    obj.insert("times", m_times);
    obj.insert("count", m_count);

    return construct(obj);
  }

  bool jsonFrom(QByteArray buf) override {
    auto obj = construct(buf);

    if (obj.contains("times")) {
      m_times = obj.value("times").toInt();
    } else
      return false;

    if (obj.contains("count")) {
      m_count = obj.value("count").toInt();
    } else
      return false;

    return true;
  }
};

class CalibMeasRpy : public cdt::ICmdData {
 public:
  double m_solb;
  QByteArray m_data;

 public:
  QByteArray toJson() override {
    QVariantMap obj;
    obj.insert("solb", m_solb);
    obj.insert("data", QString(m_data.toHex()));

    return construct(obj);
  }

  bool jsonFrom(QByteArray buf) override {
    auto obj = construct(buf);

    if (obj.contains("solb")) {
      m_solb = obj.value("solb").toDouble();
    } else
      return false;

    if (obj.contains("data")) {
      m_data = QByteArray::fromHex(obj.value("data").toString().toLocal8Bit());
    } else
      return false;

    return true;
  }
};

#endif  // CALIBMEAS_H
