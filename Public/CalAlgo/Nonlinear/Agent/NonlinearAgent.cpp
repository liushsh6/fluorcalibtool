#include "NonlinearAgent.h"

#include "CalAlgo/Alg/CurveFitting.h"
#include "CalAlgo/Alg/Scale.h"
#include "CalAlgo/Detail/CalDetail.h"

class NonlinearAgentData {
 public:
  NonlinearAgentData() {
    initCalInput(calInput);
    initCalOutput(calOutput);
  }

  static void initCalInput(CCalInput& calInput) {
    calInput.cal_mode = CALMODE_ONECURVE;
    calInput.alg_type = ALGTYPE_MAX;

    calInput.main_point.cons = nullptr;
    calInput.main_point.nums = nullptr;
    calInput.main_point.len = 0;

    /** 分段点，两段曲线拟合时使用，表示前面有几个点属于第一段曲线 **/
    calInput.CommanPoint = 0;

    calInput.PolyLen = 0;
  }

  static void initCalOutput(CCalOutput& calOutput) {
    calOutput.OneCurveFeature.Para.para = nullptr;
    calOutput.OneCurveFeature.Para.len = 0;

    calOutput.TwoCurveFeature.Para1.para = nullptr;
    calOutput.TwoCurveFeature.Para1.len = 0;
    calOutput.TwoCurveFeature.Para2.para = nullptr;
    calOutput.TwoCurveFeature.Para2.len = 0;

    calOutput.TwoCurveFeature.mainpoint_part1.cons = nullptr;
    calOutput.TwoCurveFeature.mainpoint_part1.nums = nullptr;
    calOutput.TwoCurveFeature.mainpoint_part1.len = 0;

    calOutput.TwoCurveFeature.mainpoint_part2.cons = nullptr;
    calOutput.TwoCurveFeature.mainpoint_part2.nums = nullptr;
    calOutput.TwoCurveFeature.mainpoint_part2.len = 0;
  }

 public:
  CCalInput calInput;
  CCalOutput calOutput;
};

void setPoint(stPOINT& point,
              const std::vector<std::pair<double, double>>& calibRCVect) {
  if (nullptr != point.cons) {
    delete[] point.cons;
  }
  if (nullptr != point.nums) {
    delete[] point.nums;
  }
  std::size_t rcSize = calibRCVect.size();
  point.len = rcSize;
  point.cons = new double[rcSize];
  point.nums = new double[rcSize];
  for (std::size_t index = 0; index < rcSize; ++index) {
    point.cons[index] = calibRCVect.at(index).second;
    point.nums[index] = calibRCVect.at(index).first;
  }
}

void setPointWithEmpty(stPOINT& point) {
  if (nullptr != point.cons) {
    delete[] point.cons;
  }
  if (nullptr != point.nums) {
    delete[] point.nums;
  }
  point.cons = nullptr;
  point.nums = nullptr;
  point.len = 0;
}

void setParam(PARA& param, std::size_t paramSize) {
  if (nullptr != param.para) {
    delete[] param.para;
  }
  param.para = new double[paramSize];
  param.len = paramSize;
}

ALG_TYPE cvtAlgType(ECalibrateMethod calMethod) {
  const static std::map<ECalibrateMethod, ALG_TYPE> sg_cvtMap{
      {ECalibrateMethod::FourPointLogic, ALGTYPE_LOG4P},
      {ECalibrateMethod::FivePointLogic, ALGTYPE_LOG5P},
      {ECalibrateMethod::FivePointExp, ALGTYPE_EXP5P},
      /** 2024-8-8: mainPoint required at calcR. but singlebio none
      {ECalibrateMethod::FivePointPoly, ALGTYPE_POLY5P}, **/
  };
  if (sg_cvtMap.count(calMethod)) {
    return sg_cvtMap.at(calMethod);
  }
  return ALGTYPE_MAX;
}

NonlinearAgent::NonlinearAgent()
    : m_calMethod{ECalibrateMethod::Unknown},
      m_dataPtr(new NonlinearAgentData()) {}

void NonlinearAgent::setCalMethod(ECalibrateMethod calMethod) {
  m_calMethod = calMethod;
}

/** @brief:	定标记录初始化：间接初始化 **/
bool NonlinearAgent::init(const std::vector<RCPair>& calibRCVect) {
  if (calibRCVect.size() < CalDetail::pointSize(m_calMethod)) {
    m_calMethod = ECalibrateMethod::Unknown;
    m_paramVect.clear();
    m_inited = false;
    return false;
  }

  m_dataPtr->calInput.cal_mode = CALMODE_ONECURVE;
  m_dataPtr->calInput.alg_type = cvtAlgType(m_calMethod);
  setPoint(m_dataPtr->calInput.main_point, calibRCVect);
  setParam(m_dataPtr->calOutput.OneCurveFeature.Para,
           CalDetail::paramSize(m_calMethod));

  m_inited = true;
  if (!oneCurveFit(&m_dataPtr->calInput, &m_dataPtr->calOutput)) {
    return false;
  }

  m_paramVect.clear();
  PARA param = m_dataPtr->calOutput.OneCurveFeature.Para;
  for (std::size_t index = 0; index < param.len; ++index) {
    m_paramVect.emplace_back(param.para[index]);
  }
  return true;
}

/** @brief:	定标参数初始化：直接初始化 **/
bool NonlinearAgent::init(const std::vector<double>& paramVect) {
  if (paramVect.size() < CalDetail::paramSize(m_calMethod)) {
    m_calMethod = ECalibrateMethod::Unknown;
    m_paramVect.clear();
    m_inited = false;
    return false;
  }
  m_paramVect = paramVect;
  m_dataPtr->calInput.cal_mode = CALMODE_ONECURVE;
  m_dataPtr->calInput.alg_type = cvtAlgType(m_calMethod);
  setPointWithEmpty(m_dataPtr->calInput.main_point);
  setParam(m_dataPtr->calOutput.OneCurveFeature.Para,
           CalDetail::paramSize(m_calMethod));
  for (std::size_t index = 0; (index < CalDetail::paramSize(m_calMethod) &&
                               index < m_paramVect.size());
       ++index) {
    m_dataPtr->calOutput.OneCurveFeature.Para.para[index] = m_paramVect[index];
  }
  m_inited = true;
  return true;
}

/** @brief:	获取定标类型 **/
ECalibrateMethod NonlinearAgent::calMethod() const { return m_calMethod; }

/** @brief:	由 浓度 计算 反应度 **/
bool NonlinearAgent::calcR(double C, double& R) const {
  CCalInput input = m_dataPtr->calInput;
  PARA param = m_dataPtr->calOutput.OneCurveFeature.Para;
  return calNums_Batch(param, input.main_point, input.alg_type, &C, &R, 1);
}

/** @brief:	由 反应度(Y) 计算 浓度(X) **/
bool NonlinearAgent::calcC(double R, double& CValue, double min,
                           double max) const {
  if (isZero(max - min)) {
    min = sg_lineRangeMin;
    max = sg_lineRangeMax;
  } else {
    max = std::max(min, max) * sg_lineMaxRate;
    min = 0.0f;
  }
  LOG_INFO << "min:" << min << ", max:" << max;

  PARA param = m_dataPtr->calOutput.OneCurveFeature.Para;
  stPOINT mainPoint = m_dataPtr->calInput.main_point;

  // double cMin = mainPoint.cons[0];
  // double cMax = mainPoint.cons[mainPoint.len - 1];

  //  double cMin = 0.0f;
  //  double cMax = 100000;

  switch (m_dataPtr->calInput.alg_type) {
    // case ALGTYPE_L4P: {
    //  calcons_l4p(param.para, &CValue, R);
    //  break;
    //}
    case ALGTYPE_LOG4P: {
      calcons_log4p_WithLinit(param.para, &CValue, R, min, max);
      break;
    }
    case ALGTYPE_LOG5P: {
      calcons_log5p_WithLinit(param.para, &CValue, R, min, max);
      break;
    }
    case ALGTYPE_POLY5P: {
      calcons_poly5p_WithLinit(param.para, &CValue, R, min, max);
      break;
    }
    case ALGTYPE_EXP5P: {
      calcons_exp5p_WithLinit(param.para, &CValue, R, min, max);
      break;
    }
    // case ALGTYPE_SPLINE: {
    //  calcons_spline_WithLinit(param, mainPoint.cons, mainPoint.nums, &CValue,
    //                           R, cMax);
    //  break;
    //}
    default: {
      return false;
    }
  }
  return true;
}
