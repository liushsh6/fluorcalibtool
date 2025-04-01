#ifndef HANDSHAKE_H
#define HANDSHAKE_H

#include "../Frame/ICmdData.h"

class HandShakeRqs : public cdt::ICmdData {
 public:
 public:
  QByteArray toJson() override { return QByteArray(); }

  bool jsonFrom(QByteArray) override { return true; }
};

class HandShakeRpy : public cdt::ICmdData {
 public:
  QString m_reply;

 public:
  QByteArray toJson() override {
    QVariantMap obj;
    obj.insert("reply", m_reply);

    return construct(obj);
  }

  bool jsonFrom(QByteArray buf) override {
    auto obj = construct(buf);

    if (obj.contains("data")) {
      m_reply = obj.value("data").toString();
    } else
      return false;

    return true;
  }
};

#endif  // HANDSHAKE_H
