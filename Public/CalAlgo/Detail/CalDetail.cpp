#include "CalDetail.h"

CalDetail::CalDetail(ECalibrateMethod aCalMethod, QString aFormula,
                     const std::vector<QString>& aParamNameVect,
                     unsigned int aPointSize, bool aMultiSeg)
    : m_calMethod{aCalMethod},
      m_formula{aFormula},
      m_paramNameVect{aParamNameVect},
      m_pointSize{aPointSize},
      m_multiSeg{aMultiSeg} {}

ECalibrateMethod CalDetail::calMethod() const { return m_calMethod; }

QString CalDetail::formula() const { return m_formula; }

const std::vector<QString>& CalDetail::paramNameVect() const {
  return m_paramNameVect;
}

unsigned int CalDetail::pointSize() const { return m_pointSize; }

bool CalDetail::multiSeg() const { return m_multiSeg; }

void CalDetail::setCalMethod(ECalibrateMethod aCalMethod) {
  m_calMethod = aCalMethod;
}

void CalDetail::setFormula(QString aFormula) { m_formula = aFormula; }

void CalDetail::setParamNameVect(const std::vector<QString>& aParamNameVect) {
  m_paramNameVect = aParamNameVect;
}

void CalDetail::setPointSize(unsigned int aPointSize) {
  m_pointSize = aPointSize;
}

void CalDetail::setMultiSeg(bool aMultiSeg) { m_multiSeg = aMultiSeg; }

const CalDetail& CalDetail::detail(ECalibrateMethod calMethod) {
  const static std::map<ECalibrateMethod, CalDetail> sg_calMethod2DetailMap{
      {ECalibrateMethod::OnePointLinear,
       {ECalibrateMethod::OnePointLinear, "C=K*R", {"K"}, 1, false}},
      {ECalibrateMethod::TwoPointLinear,
       {ECalibrateMethod::TwoPointLinear, "C=K*R+b", {"K", "b"}, 2, false}},
      {ECalibrateMethod::FourPointLogic,
       {ECalibrateMethod::FourPointLogic,
        "R=R0+K/(1+exp(-(a+b*log(C))))",
        {"K", "a", "b", "R0"},
        4,
        false}},
      {ECalibrateMethod::FivePointLogic,
       {ECalibrateMethod::FivePointLogic,
        "R=R0+K/(1+exp(-(a+b*log(C)+c*C)))",
        {"K", "a", "b", "c", "R0"},
        5,
        false}},
      {ECalibrateMethod::FivePointExp,
       {ECalibrateMethod::FivePointExp,
        "R=R0+K*exp(a*log(C)+b*pow(log(C),2)+c*pow(log(C),3))",
        {"K", "a", "b", "c", "R0"},
        5,
        false}},
      /** 2024-8-8: mainPoint required at calcR. but singlebio none
      {ECalibrateMethod::FivePointPoly,
       {ECalibrateMethod::FivePointPoly,
        "R=exp(a*pow((C-R0)/100,3.0) + b*pow((C-R0)/100,2.0) + "
        "c*pow((C-R0)/100,1.0) + d);",
        {"d", "c", "b", "a", "R0"},
        5,
        false}},
      **/
      /**
      {ECalibrateMethod::SplineNonlinear,
       {ECalibrateMethod::SplineNonlinear,
        "R=a*pow(C-R0,3.0) + b*pow(C-R0,2.0) + c*pow(C-R0,1.0) + d",
        {"a", "b", "c", "d", "R0"},
        5,
        false}

        },
        **/
  };
  const static CalDetail sg_emptyDetail;

  if (sg_calMethod2DetailMap.count(calMethod)) {
    return sg_calMethod2DetailMap.at(calMethod);
  }
  return sg_emptyDetail;
}

QString CalDetail::formula(ECalibrateMethod calMethod) {
  return detail(calMethod).formula();
}
const std::vector<QString>& CalDetail::paramNameVect(
    ECalibrateMethod calMethod) {
  return detail(calMethod).paramNameVect();
}

unsigned int CalDetail::pointSize(ECalibrateMethod calMethod) {
  return detail(calMethod).pointSize();
}

unsigned int CalDetail::paramSize(ECalibrateMethod calMethod) {
  return detail(calMethod).paramNameVect().size();
}

bool CalDetail::multiSeg(ECalibrateMethod calMethod) {
  return detail(calMethod).multiSeg();
}
