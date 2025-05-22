#ifndef JZGITEMINFO_H
#define JZGITEMINFO_H

#include <QDataStream>
#include <QList>
#include <QString>
#include <memory>

#include "JzgCalibData.h"

class JzgRefRange {
 public:
  qreal m_rangeMin;
  qreal m_rangeMax;
  QString m_label;

  QVariantMap toVariantMap() const {
    QVariantMap m;
    m.insert("m_rangeMin", m_rangeMin);
    m.insert("m_rangeMax", m_rangeMax);
    m.insert("m_label", m_label);
    return m;
  }

  friend QDataStream &operator<<(QDataStream &out, const JzgRefRange &v) {
    out << v.m_rangeMin;
    out << v.m_rangeMax;
    out << v.m_label;
    return out;
  }
  friend QDataStream &operator>>(QDataStream &in, JzgRefRange &v) {
    in >> v.m_rangeMin;
    in >> v.m_rangeMax;
    in >> v.m_label;
    return in;
  }
};

class JzgItemInfo {
 public:
  enum RangeAlg : qint32 {
    RA_X1 = 0,

    RA_X2,
    RA_X1_X2,
    RA_X2_X1,

    RA_X3,
    RA_X1_X3,
    RA_X2_X3,
    RA_X3_X1,
    RA_X3_X2,

    RA_X4,
    RA_X1_X4,
    RA_X2_X4,
    RA_X3_X4,
    RA_X4_X1,
    RA_X4_X2,
    RA_X4_X3,
  };

 public:
  QString m_name;       // 项目简称
  QString m_unit;       // 单位
  qint32 m_decimal;     // 小数位（0-4）
  qreal m_lineMin;      // 线性范围最小值
  qreal m_lineMax;      // 线性范围最大值
  RangeAlg m_rangeAlg;  // 幅值算法

  QList<std::shared_ptr<JzgRefRange>> m_refList;   // 参考范围
  QList<std::shared_ptr<JzgCalibData>> m_calList;  // 定标数据

  QVariantMap toVariantMap() const {
    QVariantMap m;
    m.insert("m_name", m_name);
    m.insert("m_unit", m_unit);
    m.insert("m_decimal", m_decimal);
    m.insert("m_lineMin", m_lineMin);
    m.insert("m_lineMax", m_lineMax);
    m.insert("m_rangeAlg", static_cast<qint32>(m_rangeAlg));

    QVariantList refList;
    for (auto &r : m_refList) refList << r->toVariantMap();
    m.insert("m_refList", refList);

    QVariantList calList;
    for (auto &c : m_calList) calList << c->toVariantMap();
    m.insert("m_calList", calList);

    return m;
  }

  friend QDataStream &operator<<(QDataStream &out, const JzgItemInfo &v) {
    out << v.m_name;
    out << v.m_unit;
    out << v.m_decimal;

    out << v.m_lineMin;
    out << v.m_lineMax;
    out << v.m_rangeAlg;

    out << v.m_refList.size();
    for (const auto &ptr : v.m_refList) {
      out << *ptr;
    }

    out << v.m_calList.size();
    for (const auto &ptr : v.m_calList) {
      out << *ptr;
    }

    return out;
  }
  friend QDataStream &operator>>(QDataStream &in, JzgItemInfo &v) {
    in >> v.m_name;
    in >> v.m_unit;
    in >> v.m_decimal;

    in >> v.m_lineMin;
    in >> v.m_lineMax;
    in >> v.m_rangeAlg;

    quint32 count;
    in >> count;
    v.m_refList.clear();
    v.m_refList.reserve(count);
    for (quint32 i = 0; i < count; ++i) {
      auto ptr = std::make_shared<JzgRefRange>();
      in >> *ptr;
      v.m_refList.append(ptr);
    }

    in >> count;
    v.m_calList.clear();
    v.m_calList.reserve(count);
    for (quint32 i = 0; i < count; ++i) {
      auto ptr = std::make_shared<JzgCalibData>();
      in >> *ptr;
      v.m_calList.append(ptr);
    }

    return in;
  }
};

#endif  // JZGITEMINFO_H
