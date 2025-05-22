#ifndef JZGTESTPARA_H
#define JZGTESTPARA_H

#include <QList>
#include <QObject>
#include <memory>

struct JzgPeakData {
  int m_start;
  int m_end;
  int m_number;

  QVariantMap toVariantMap() const {
    QVariantMap m;
    m.insert("m_start", m_start);
    m.insert("m_end", m_end);
    m.insert("m_number", m_number);
    return m;
  }

  friend QDataStream &operator<<(QDataStream &out, const JzgPeakData &v) {
    out << v.m_start;
    out << v.m_end;
    out << v.m_number;
    return out;
  }
  friend QDataStream &operator>>(QDataStream &in, JzgPeakData &v) {
    in >> v.m_start;
    in >> v.m_end;
    in >> v.m_number;
    return in;
  }
};

class JzgTestPara {
 public:
  enum PeakAlg : qint32 {
    PA_Mean = 0,
    PA_Area,
  };
  enum PeakType : qint32 {
    PT_X1 = 0,
    PT_X2,
    PT_X3,
    PT_X4,
  };

 public:
  quint8 m_isRmBase;   // 是否去除本底
  qint32 m_hatchTime;  // 孵育时间
  PeakAlg m_peakALg;   // 峰值算法

  quint8 m_isChkMax;      // 是否判断冲顶
  PeakType m_chkMaxType;  // 冲顶判断峰值类别
  qint32 m_chkMaxThr;     // 冲顶判断阈值

  quint8 m_isChkMin;      // 是否加样判断
  PeakType m_chkMinType;  // 加样判断峰值类型
  qint32 m_chkMinThr;     // 加样判断阈值

  QList<std::shared_ptr<JzgPeakData>> m_peakList;  // 峰值数据

  // 在 JzgTestPara 中
  QVariantMap toVariantMap() const {
    QVariantMap m;
    m.insert("m_isRmBase", static_cast<quint8>(m_isRmBase));
    m.insert("m_hatchTime", m_hatchTime);
    m.insert("m_peakALg", static_cast<qint32>(m_peakALg));
    m.insert("m_isChkMax", static_cast<quint8>(m_isChkMax));
    m.insert("m_chkMaxType", static_cast<qint32>(m_chkMaxType));
    m.insert("m_chkMaxThr", m_chkMaxThr);
    m.insert("m_isChkMin", static_cast<quint8>(m_isChkMin));
    m.insert("m_chkMinType", static_cast<qint32>(m_chkMinType));
    m.insert("m_chkMinThr", m_chkMinThr);
    QVariantList peakList;
    for (auto &p : m_peakList) peakList << p->toVariantMap();
    m.insert("m_peakList", peakList);
    return m;
  }

  friend QDataStream &operator<<(QDataStream &out, const JzgTestPara &v) {
    out << v.m_isRmBase;
    out << v.m_hatchTime;
    out << v.m_peakALg;

    out << v.m_isChkMax;
    out << v.m_chkMaxType;
    out << v.m_chkMaxThr;

    out << v.m_isChkMin;
    out << v.m_chkMinType;
    out << v.m_chkMinThr;

    out << v.m_peakList.size();
    for (const auto &ptr : v.m_peakList) {
      out << *ptr;
    }

    return out;
  }
  friend QDataStream &operator>>(QDataStream &in, JzgTestPara &v) {
    in >> v.m_isRmBase;
    in >> v.m_hatchTime;
    in >> v.m_peakALg;

    in >> v.m_isChkMax;
    in >> v.m_chkMaxType;
    in >> v.m_chkMaxThr;

    in >> v.m_isChkMin;
    in >> v.m_chkMinType;
    in >> v.m_chkMinThr;

    quint32 count;
    in >> count;
    v.m_peakList.clear();
    v.m_peakList.reserve(count);
    for (quint32 i = 0; i < count; ++i) {
      auto ptr = std::make_shared<JzgPeakData>();
      in >> *ptr;
      v.m_peakList.append(ptr);
    }

    return in;
  }
};

#endif  // JZGTESTPARA_H
