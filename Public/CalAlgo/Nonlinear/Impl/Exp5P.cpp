#include "Exp5P.h"

#include <cmath>
#include <iostream>

#include "CalAlgo/Alg/AlgUtil.h"
#include "CalAlgo/Alg/Scale.h"
#include "CalAlgo/Detail/CalDetail.h"
#include "Utils/MacrosLog.h"

/************************************************************
 * 继承自 ICalAlgo 的方法
 ************************************************************/
/** @brief: 定标计算 **/
bool Exp5P::init(const std::vector<RCPair> &calibVect) {
  if (calibVect.size() < CalDetail::pointSize(calMethod())) {
    LOG_INFO << "calbration data size less than"
             << CalDetail::pointSize(calMethod());
    return false;
  }

  size_t n = 5;  // 数据点数量
  double para_data[] = {0.0, 0.0, 0.0, 0.0, 0.0};
  double *x_data = new double[n];
  double *y_data = new double[n];

  for (std::size_t index = 0; index < n; ++index) {
    x_data[index] = calibVect.at(index).second;
    y_data[index] = calibVect.at(index).first;
  }

  // 主曲线拟合
  if (!GetReferParasVal_Exponential5p(para_data, 4, x_data, y_data, 5)) {
    LOG_WARN << "exp five point fitting failed!";
    return false;
  }

  double R0_Right_Delta_x = x_data[0] + 0.0001;
  double secPoint_y = y_data[1];
  double R0_Right_Delta_y;

  calNums_exp5p(para_data, R0_Right_Delta_x, &R0_Right_Delta_y);

  int inc = (y_data[1] - y_data[0]) * (x_data[1] - x_data[0]) > 0 ? 1 : -1;
  if ((secPoint_y - R0_Right_Delta_y) * inc <= 0.000001) {
    // 人为增加定标点（virtual_Point_x，virtual_Point_y）
    double virtual_Point_x = R0_Right_Delta_x;
    double slop_k = (y_data[1] - y_data[0]) / x_data[1];
    double virtual_Point_y = y_data[0] + slop_k * R0_Right_Delta_x;

    // 开辟临时内存，不涉及外围已分配内存的清理，仅修改CalOutPut的para值
    double *xcon = new double[n + 1];
    double *ynum = new double[n + 1];
    double *xconTmp, *ynumTmp;

    if (xcon == NULL || ynum == NULL) {
      return false;
    }

    // 构造新的定标点
    xcon[0] = x_data[0];
    ynum[0] = y_data[0];

    xcon[1] = virtual_Point_x;
    ynum[1] = virtual_Point_y;

    for (int i = 2; i < n + 1; i++) {
      xcon[i] = x_data[i - 1];
      ynum[i] = y_data[i - 1];
    }

    // 暂存CalInput的定标点
    xconTmp = x_data;
    ynumTmp = y_data;

    // 替换CalInput的定标点
    x_data = xcon;
    y_data = ynum;
    n = n + 1;

    // 利用新定标点，重新计算参数
    bool flag = GetReferParasVal_Exponential5p(para_data, 4, x_data, y_data, n);
    if (!flag) {
      // 释放临时内存
      POINTER_FREE(xcon);
      POINTER_FREE(ynum);
      POINTER_FREE(xconTmp);
      POINTER_FREE(ynumTmp);
      return false;
    }
    // 获取原定标点
    x_data = xconTmp;
    y_data = ynumTmp;
    n = n - 1;

    // 释放临时内存
    POINTER_FREE(xcon);
    POINTER_FREE(ynum);
    POINTER_FREE(x_data);
    POINTER_FREE(y_data);
  }

  double K_result = para_data[0];
  double a_result = para_data[1];
  double b_result = para_data[2];
  double c_result = para_data[3];
  double R0_result = para_data[4];

  setKabcR0(K_result, a_result, b_result, c_result, R0_result);
  m_inited = true;

  return true;
}

/** @brief:	由 浓度 计算 反应度 **/
bool Exp5P::calcR(double CValue, double &R) const {
  if (!isInited()) {
    return false;
  }

  double paramArr[]{K(), A(), B(), C(), R0()};
  R = exp5p(paramArr, 5, CValue);
  return true;
}

/** @brief:	由 反应度 计算 浓度 **/
bool Exp5P::calcC(double R, double &CValue, double min, double max) const {
  if (!isInited()) {
    return false;
  }
  /** K,a,b,c,R0 **/
  double para_data[]{K(), A(), B(), C(), R0()};
  if (isZero(max - min)) {
    min = sg_lineRangeMin;
    max = sg_lineRangeMax;
  } else {
    max = std::max(min, max) * sg_lineMaxRate;
    min = 0.0f;
  }
  return calcons_exp5p_WithLinit(para_data, &CValue, R, min, max);
}

/** @brief:	获取定标类型 **/
ECalibrateMethod Exp5P::calMethod() const {
  return ECalibrateMethod::FivePointExp;
}

void Exp5P::setKabcR0(double k, double a, double b, double c, double r0) {
  m_paramVect.clear();
  m_paramVect.emplace_back(k);
  m_paramVect.emplace_back(a);
  m_paramVect.emplace_back(b);
  m_paramVect.emplace_back(c);
  m_paramVect.emplace_back(r0);
}

double Exp5P::K() const { return param(0); }
double Exp5P::A() const { return param(1); }
double Exp5P::B() const { return param(2); }
double Exp5P::C() const { return param(3); }
double Exp5P::R0() const { return param(4); }
