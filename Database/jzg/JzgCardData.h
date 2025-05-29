#ifndef JZGCARDDATA_H
#define JZGCARDDATA_H

#include <QList>
#include <memory>

#include "JzgBaseInfo.h"
#include "JzgItemInfo.h"
#include "JzgTestPara.h"

class JzgCardData {
 public:
  JzgBaseInfo m_baseInfo;                          // 基本信息
  JzgTestPara m_testPara;                          // 测试参数
  QList<std::shared_ptr<JzgItemInfo>> m_itemList;  // 子项目信息

  QString toJson() {
    QVariantMap root;
    root.insert("m_baseInfo", m_baseInfo.toVariantMap());
    root.insert("m_testPara", m_testPara.toVariantMap());

    QVariantList items;
    for (auto &it : m_itemList) items << it->toVariantMap();
    root.insert("m_itemList", items);

    QJsonDocument doc(QJsonObject::fromVariantMap(root));
    return doc.toJson(QJsonDocument::Compact);
  }

  friend QDataStream &operator<<(QDataStream &out, const JzgCardData &v) {
    out << v.m_baseInfo;
    out << v.m_testPara;

    out << v.m_itemList.size();
    for (const auto &ptr : v.m_itemList) {
      out << *ptr;
    }

    return out;
  }
  friend QDataStream &operator>>(QDataStream &in, JzgCardData &v) {
    in >> v.m_baseInfo;
    in >> v.m_testPara;

    quint32 count;
    in >> count;
    v.m_itemList.clear();
    v.m_itemList.reserve(count);
    for (quint32 i = 0; i < count; ++i) {
      auto ptr = std::make_shared<JzgItemInfo>();
      in >> *ptr;
      v.m_itemList.append(ptr);
    }

    return in;
  }
};

#endif  // JZGCARDDATA_H
