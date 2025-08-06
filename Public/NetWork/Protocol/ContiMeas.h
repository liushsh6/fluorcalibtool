#ifndef CONTIMEAS_H
#define CONTIMEAS_H

#include "../Frame/ICmdData.h"

class ContiMeasRqs : public cdt::ICmdData {
 public:
  int m_times;     // 测量次数
  int m_count;     // 测量数量
  int m_interval;  // 间隔时间

 public:
  QByteArray toJson() override {
    QVariantMap obj;
    obj.insert("times", m_times);
    obj.insert("count", m_count);  // Interval
    obj.insert("interval", m_interval);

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

    if (obj.contains("interval")) {
      m_interval = obj.value("interval").toInt();
    } else
      return false;

    return true;
  }
};

class ContiMeasRpy : public cdt::ICmdData {
 public:
  QByteArray m_data;

 public:
  QByteArray toJson() override {
    QVariantMap obj;
    obj.insert("data", QString(m_data.toHex()));

    return construct(obj);
  }

  bool jsonFrom(QByteArray buf) override {
    auto obj = construct(buf);

    if (obj.contains("data")) {
      m_data = QByteArray::fromHex(obj.value("data").toString().toLocal8Bit());
    } else
      return false;

    return true;
  }
};

#endif  // CONTIMEAS_H
