#ifndef JZGCALIBDATA_H
#define JZGCALIBDATA_H

#include <QObject>

class JzgCalibData {
 public:
  enum SampleType : qint8 {
    None = 0,            // 无
    WholeBlood,          // 全血
    Serum,               // 血清
    Plasma,              // 血浆
    Hair,                // 毛发
    Urine,               // 尿液
    Feces,               // 粪便
    CerebrospinalFluid,  // 脑脊液
    JointFluid,          // 关节液
    Tears,               // 泪液
    Semen,               // 精液
    ProstateFluid,       // 前列腺液
    VaginalSecretions,   // 阴道分泌物
    Sputum,              // 痰液
    Saliva,              // 唾液
    SerosalFluid,        // 浆膜腔积液
    Others,              // 其他
    Cat,                 // 猫
    Dog,                 // 狗
  };
  enum CalAlgType : qint8 {
    UnKnown = -1,
    L4P = 0,
    Logit4P,
    Logit5P,
    Ploy5P,
    Exp5P,
    Spline,
    Multiline,
    Ploy,
  };

 public:
  SampleType m_sampleType;  // 样本类型
  CalAlgType m_calAlgType;  // 算法类型
  quint8 m_isSplite = 0;    // 是否分离
  qint32 m_pointNo = 0;     // 公共点
  qint32 m_polyLen = 1;     // 多项式拟合算法幂数

  /* 此参数没有被序列化 */
  qreal m_resultK;  // 结果校准系数

  QList<double> m_r0;  // 定标参数
  QList<double> m_K;
  QList<double> m_a;
  QList<double> m_b;
  QList<double> m_c;

  QList<double> m_rangeMax;       // 幅度上限分段点
  QList<double> m_densityMax;     // 溶度上限
  QList<double> m_scalerDensity;  // 定标溶度值
  QList<double> m_scalerRange;    // 定标幅度值

  // 在 JzgCalibData 中
  QVariantMap toVariantMap() const {
    QVariantMap m;
    m.insert("m_sampleType", static_cast<qint8>(m_sampleType));
    m.insert("m_calAlgType", static_cast<qint8>(m_calAlgType));
    m.insert("m_isSplite", m_isSplite);
    m.insert("m_pointNo", m_pointNo);
    m.insert("m_polyLen", m_polyLen);
    // 忽略 m_resultK，因为它不序列化

    auto toVarList = [](const QList<double> &lst) {
      QVariantList vl;
      vl.reserve(lst.size());
      for (double v : lst) vl.append(v);
      return vl;
    };

    m.insert("m_r0", toVarList(m_r0));
    m.insert("m_K", toVarList(m_K));
    m.insert("m_a", toVarList(m_a));
    m.insert("m_b", toVarList(m_b));
    m.insert("m_c", toVarList(m_c));

    m.insert("m_rangeMax", toVarList(m_rangeMax));
    m.insert("m_densityMax", toVarList(m_densityMax));
    m.insert("m_scalerDensity", toVarList(m_scalerDensity));
    m.insert("m_scalerRange", toVarList(m_scalerRange));
    return m;
  }

  friend QDataStream &operator<<(QDataStream &out, const JzgCalibData &v) {
    out << v.m_sampleType;
    out << v.m_calAlgType;
    out << v.m_isSplite;
    out << v.m_pointNo;
    out << v.m_polyLen;

    out << v.m_r0;
    out << v.m_K;
    out << v.m_a;
    out << v.m_b;
    out << v.m_c;

    out << v.m_rangeMax;
    out << v.m_densityMax;
    out << v.m_scalerDensity;
    out << v.m_scalerRange;

    return out;
  }
  friend QDataStream &operator>>(QDataStream &in, JzgCalibData &v) {
    in >> v.m_sampleType;
    in >> v.m_calAlgType;
    in >> v.m_isSplite;
    in >> v.m_pointNo;
    in >> v.m_polyLen;

    in >> v.m_r0;
    in >> v.m_K;
    in >> v.m_a;
    in >> v.m_b;
    in >> v.m_c;

    in >> v.m_rangeMax;
    in >> v.m_densityMax;
    in >> v.m_scalerDensity;
    in >> v.m_scalerRange;
    return in;
  }
};

#endif  // JZGCALIBDATA_H
