#ifndef CALIBMEAS_H
#define CALIBMEAS_H

#include "../Frame/ICmdData.h"
#include "Public/Common/GlobalEnum.h"

class CalibMeasRqs : public cdt::ICmdData {
 public:
  ECalibrateMethod m_calibType;
  std::vector<double> m_slobVect;

 public:
  QByteArray toJson() override {
    QVariantMap obj;
    // obj.insert("times", m_times);
    // obj.insert("count", m_count);

    return construct(obj);
  }

  bool jsonFrom(QByteArray buf) override {
    auto obj = construct(buf);

    // if (obj.contains("times")) {
    //   m_times = obj.value("times").toInt();
    // } else
    //   return false;

    // if (obj.contains("count")) {
    //   m_count = obj.value("count").toInt();
    // } else
    //   return false;

    return true;
  }
};

#endif  // CALIBMEAS_H
