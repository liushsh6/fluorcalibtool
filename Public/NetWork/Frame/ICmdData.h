#ifndef ICMDDATA_H
#define ICMDDATA_H

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QVariantMap>

#include "CDFactory.h"
#include "InstrDef.h"

namespace cdt {
class ICmdData {
 public:
  virtual QByteArray toJson() = 0;
  virtual bool jsonFrom(QByteArray) = 0;

 protected:
  QByteArray construct(const QVariantMap &obj) {
    QJsonDocument doc(QJsonObject::fromVariantMap(obj));
    return doc.toJson(QJsonDocument::Compact);
  }

  QVariantMap construct(QByteArray buf) {
    QJsonDocument doc = QJsonDocument::fromJson(buf);
    return doc.object().toVariantMap();
  }
};
}  // namespace cdt

#endif  // ICMDDATA_H
