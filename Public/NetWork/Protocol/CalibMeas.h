#ifndef CALIBMEAS_H
#define CALIBMEAS_H

#include "../Frame/ICmdData.h"
#include "Public/Common/GlobalEnum.h"

class CalibMeasRqs : public cdt::ICmdData {
 public:
  ECalibrateMethod m_calibType;
  QVector<double> m_solbVect;

 public:
  QByteArray toJson() override {
    QVariantList solbList;
    for (auto value : m_solbVect) {
      solbList.append(value);
    }
    LOG_DEBUG << solbList;

    QVariantMap obj;
    obj.insert("calibType", (int)m_calibType);
    obj.insert("solbVect", solbList);

    return construct(obj);
  }

  bool jsonFrom(QByteArray buf) override {
    auto obj = construct(buf);

    if (obj.contains("calibType")) {
      m_calibType =
          static_cast<ECalibrateMethod>(obj.value("calibType").toInt());
    } else
      return false;

    if (obj.contains("solbVect")) {
      m_solbVect.clear();
      const auto& jsArr = obj.value("solbVect").toJsonArray();
      for (const auto& val : jsArr) {
        m_solbVect.push_back(val.toDouble());
      }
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
