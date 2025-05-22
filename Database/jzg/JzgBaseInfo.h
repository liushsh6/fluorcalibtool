#ifndef JZGBASEINFO_H
#define JZGBASEINFO_H

#include <QDate>
#include <QString>

class JzgBaseInfo {
 public:
  enum MachineType : qint32 {
    MachineType1 = 0,
    MachineType2,
  };

 public:
  MachineType m_machineType;  // 适用机型
  QString m_reagentLot;       // 试剂卡批号
  qint32 m_reagentNo;         // 试剂卡序号
  QDate m_validDate;          // 试剂有效期
  QString m_itemId;           // 项目ID
  QString m_itemName;         // 项目名称

  QVariantMap toVariantMap() const {
    QVariantMap m;
    m.insert("m_machineType", static_cast<qint32>(m_machineType));
    m.insert("m_reagentLot", m_reagentLot);
    m.insert("m_reagentNo", m_reagentNo);
    m.insert("m_validDate", m_validDate.toString(Qt::ISODate));
    m.insert("m_itemId", m_itemId);
    m.insert("m_itemName", m_itemName);
    return m;
  }

  friend QDataStream &operator<<(QDataStream &out, const JzgBaseInfo &v) {
    out << v.m_machineType;
    out << v.m_reagentLot;
    out << v.m_reagentNo;
    out << v.m_validDate;
    out << v.m_itemId;
    out << v.m_itemName;
    return out;
  }
  friend QDataStream &operator>>(QDataStream &in, JzgBaseInfo &v) {
    in >> v.m_machineType;
    in >> v.m_reagentLot;
    in >> v.m_reagentNo;
    in >> v.m_validDate;
    in >> v.m_itemId;
    in >> v.m_itemName;
    return in;
  }
};

#endif  // JZGBASEINFO_H
