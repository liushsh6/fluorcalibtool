#include "Scale.h"

#include <float.h>
#include <math.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>
#include "../solvers/BoundedNonlinear.hpp"

#include "AlgUtil.h"
#include "Matrix.h"
#include "../solvers/BoundedExponential.hpp"
//************************************************************//
// 算法版本号
//************************************************************//
bool GetAlgVersion(char *version, int versionlen) {
  // 参数检测
  if (0 == version) {
    return false;
  }

  char tempversion[40] = "V01.01.00.008";
  int templen = strlen(tempversion);

  // 赋值
  int datalen = std::min(versionlen, templen);
  memcpy(version, tempversion, datalen);

  return true;
}
//************************************************************//
// 主曲线定标方程(l4p)
//************************************************************//
bool mainlinefit(double *para, double *x, double *y, int n) {
  if (para == NULL || x == NULL || y == NULL || n < 4) {
    return false;
  }

  // 曲线初始值
  intpara2(para, x, y, n);

  // 主曲线拟合
  return nlinfit(l4p, para, 4, x, y, n);
}

bool mainlinefit4p(double *para, double *x, double *y, int n) {
  if (para == NULL || x == NULL || y == NULL || n < 4) {
    return false;
  }

  // 曲线参数赋初值
  intpara4p3(para, x, y, n); //

  // 主曲线拟合
  return nlinfit(log4p, para, 4, x, y, n);
}

bool mainlinefit4pPart2(double *para, double *x, double *y, int n) {
  if (!para || !x || !y || n < 4) return false;
  if (n == 4) return mainlinefit4p(para,x,y,n);
  intpara4p3(para,x+1,y+1,n-1);
  return nlinfit(log4p,para,4,x+1,y+1,n-1);
}

bool mainlinefit5p(double *para, double *x, double *y, int n) {
  if (para == NULL || x == NULL || y == NULL || n < 5) {
    return false;
  }

  // 曲线参数赋初值
  intpara5p(para, x, y, n); //

  // 主曲线拟合
  return nlinfit(log5p, para, 5, x, y, n);
}

bool mainlinefit5pPart2(double *para, double *x, double *y, int n) {
  if (!para || !x || !y || n < 5) return false;
  if (n == 5) return mainlinefit5p(para,x,y,n);
  intpara5p(para,x,y,n);
  return nlinfit(log5p,para,5,x+1,y+1,n-1);
}

//************************************************************//
// 主曲校准方程
//************************************************************//
bool mainlinecal(double *para, double *x1, double *y1, int m, double *x2,
                 double *y2, int n, ALG_TYPE alg_type) {
  if (para == NULL || x1 == NULL || y1 == NULL || x2 == NULL || y2 == NULL) {
    return false;
  }

  // 校准预处理
  peparecal(para, x1, y1, m, x2, y2, n, alg_type);

  // 主曲线拟合
  if (alg_type == ALGTYPE_L4P) {
    mainlinefit(para, x1, y1, m);
  } else if (alg_type == ALGTYPE_LOG4P) {
    mainlinefit4p(para, x1, y1, m);
  } else if (alg_type == ALGTYPE_LOG5P) {
    mainlinefit5p(para, x1, y1, m);
  }

  return true;
}

// 校准预处理
bool peparecal(double *para, double *x1, double *y1, int m, double *x2,
               double *y2, int n, ALG_TYPE alg_type) {
  if (para == NULL || x1 == NULL || y1 == NULL || x2 == NULL || y2 == NULL) {
    return false;
  }

  // 内存申请
  double *yfit = new double[n];
  double *ycor = new double[m];

  memset(yfit, 0, sizeof(double) * n);
  memset(ycor, 0, sizeof(double) * m);

  // 1 yfit计算
  if (alg_type == ALGTYPE_L4P) {
    for (int i = 0; i < n; i++) {
      yfit[i] = l4p(para, 4, x2[i]);
    }
  } else if (alg_type == ALGTYPE_LOG4P) {
    for (int i = 0; i < n; i++) {
      yfit[i] = log4p(para, 4, x2[i]);
    }
  } else if (alg_type == ALGTYPE_LOG5P) {
    for (int i = 0; i < n; i++) {
      yfit[i] = log5p(para, 5, x2[i]);
    }
  }

  // 2 定标点修正
  sort(x2, y2, n);

  if (n == 1) {
    RecMainCurvePointOne(yfit, x2, y2, n, x1, y1, m, ycor);
  } else if (n == 2) {
    RecMainCurvePointTwo(yfit, x2, y2, n, x1, y1, m, ycor);
  } else if (n == 3) {
    RecMainCurvePointMulti(yfit, x2, y2, n, x1, y1, m, ycor);
  }

  // 输出
  memcpy(y1, ycor, sizeof(double) * m);
  memcpy(y2, yfit, sizeof(double) * n);

  POINTER_FREE(yfit);
  POINTER_FREE(ycor);

  return true;
}

// 获取校准点（单曲线）
bool oneGetRecedPoint(PARA Para, ALG_TYPE alg_type, stPOINT *mainPoint,
                      stPOINT *recPoint, stPOINT *recedMainPoint) {
  double *para = Para.para;

  if (para == NULL || mainPoint->cons == NULL || mainPoint->nums == NULL ||
      recPoint->cons == NULL || recPoint->nums == NULL ||
      recedMainPoint->cons == NULL || recedMainPoint->nums == NULL) {
    return false;
  }

  int m = mainPoint->len;
  int n = recPoint->len;

  // 内存申请
  double *yfit = new double[n]; // 校准点在曲线上的位置
  double *ycor = new double[m]; // 校准后的主曲线点

  memset(yfit, 0, sizeof(double) * n);
  memset(ycor, 0, sizeof(double) * m);

  // 1 yfit计算
  if (alg_type == ALGTYPE_L4P) {
    for (int i = 0; i < n; i++) {
      yfit[i] = l4p(para, 4, recPoint->cons[i]);
    }
  } else if (alg_type == ALGTYPE_LOG4P) {
    for (int i = 0; i < n; i++) {
      yfit[i] = log4p(para, 4, recPoint->cons[i]);
    }
  } else if (alg_type == ALGTYPE_LOG5P) {
    for (int i = 0; i < n; i++) {
      yfit[i] = log5p(para, 5, recPoint->cons[i]);
    }
  } else if (alg_type == ALGTYPE_POLY5P) {
    for (int i = 0; i < n; i++) {
      // 利用浓度，反算求幅度
      calNums_poly5p(para, recPoint->cons[i], (yfit + i),
                     mainPoint->nums[mainPoint->len - 1]);
    }
  } else if (alg_type == ALGTYPE_EXP5P) {
    for (int i = 0; i < n; i++) {
      yfit[i] = exp5p(para, 5, recPoint->cons[i]);
    }
  } else if (alg_type == ALGTYPE_SPLINE) {
    for (int i = 0; i < n; i++) {
      calNums_spline(Para, mainPoint->cons, recPoint->cons[i], (yfit + i));
    }
  } else if (alg_type == ALGTYPE_MULTILINE) {
    for (int i = 0; i < n; i++) {
      calNums_multiLine(Para, mainPoint->cons, recPoint->cons[i], (yfit + i));
    }
  } else if (alg_type == ALGTYPE_POLY) {
    for (int i = 0; i < n; i++) {
      calNums_poly(Para, recPoint->cons[i], (yfit + i),
                   mainPoint->nums[mainPoint->len - 1]);
    }
  }

  // 2 定标点修正
  sort(recPoint->cons, recPoint->nums, n);

  if (n == 1) {
    RecMainCurvePointOne(yfit, recPoint->cons, recPoint->nums, recPoint->len,
                         mainPoint->cons, mainPoint->nums, mainPoint->len,
                         ycor);
  } else if (n == 2) {
    RecMainCurvePointTwo(yfit, recPoint->cons, recPoint->nums, recPoint->len,
                         mainPoint->cons, mainPoint->nums, mainPoint->len,
                         ycor);
  } else if (n == 3) {
    RecMainCurvePointMulti(yfit, recPoint->cons, recPoint->nums, recPoint->len,
                           mainPoint->cons, mainPoint->nums, mainPoint->len,
                           ycor);
  }

  // 3、输出
  // 3.1校准后主曲线点
  memcpy(recedMainPoint->cons, mainPoint->cons, sizeof(double) * m);
  memcpy(recedMainPoint->nums, ycor, sizeof(double) * m);
  recedMainPoint->len = m;

  POINTER_FREE(yfit);
  POINTER_FREE(ycor);

  return true;
}

// 获取校准点（两段曲线）
bool twoGetRecedPoint(PARA Para1, PARA Para2, ALG_TYPE alg_type,
                      int CommanPoint, stPOINT *mainPoint, stPOINT *recPoint,
                      stPOINT *recedMainPoint) {
  double *para1 = Para1.para;
  double *para2 = Para2.para;

  if (para1 == NULL || para2 == NULL || mainPoint->cons == NULL ||
      mainPoint->nums == NULL || recPoint->cons == NULL ||
      recPoint->nums == NULL || recedMainPoint->cons == NULL ||
      recedMainPoint->nums == NULL) {
    return false;
  }

  int m = mainPoint->len;
  int n = recPoint->len;

  // 内存申请
  double *yfit = new double[n]; // 校准点在曲线上的位置
  double *ycor = new double[m]; // 校准后的主曲线点

  memset(yfit, 0, sizeof(double) * n);
  memset(ycor, 0, sizeof(double) * m);

  // 1 yfit计算
  if (alg_type == ALGTYPE_L4P) {
    for (int i = 0; i < n; i++) {
      if (recPoint->cons[i] <= mainPoint->cons[CommanPoint - 1]) {
        yfit[i] = l4p(para1, 4, recPoint->cons[i]);
      } else {
        yfit[i] = l4p(para2, 4, recPoint->cons[i]);
      }
    }
  } else if (alg_type == ALGTYPE_LOG4P) {
    for (int i = 0; i < n; i++) {
      if (recPoint->cons[i] <= mainPoint->cons[CommanPoint - 1]) {
        yfit[i] = log4p(para1, 4, recPoint->cons[i]);
      } else {
        yfit[i] = log4p(para2, 4, recPoint->cons[i]);
      }
    }
  } else if (alg_type == ALGTYPE_LOG5P) {
    for (int i = 0; i < n; i++) {
      if (recPoint->cons[i] <= mainPoint->cons[CommanPoint - 1]) {
        yfit[i] = log5p(para1, 5, recPoint->cons[i]);
      } else {
        yfit[i] = log5p(para2, 5, recPoint->cons[i]);
      }
    }
  } else if (alg_type == ALGTYPE_POLY5P) {
    for (int i = 0; i < n; i++) {
      if (recPoint->cons[i] <= mainPoint->cons[CommanPoint - 1]) {
        // 利用浓度，反算求幅度
        calNums_poly5p(para1, recPoint->cons[i], (yfit + i),
                       mainPoint->nums[mainPoint->len - 1]);
      } else {
        // 利用浓度，反算求幅度
        calNums_poly5p(para2, recPoint->cons[i], (yfit + i),
                       mainPoint->nums[mainPoint->len - 1]);
      }
    }
  } else if (alg_type == ALGTYPE_EXP5P) {
    for (int i = 0; i < n; i++) {
      if (recPoint->cons[i] <= mainPoint->cons[CommanPoint - 1]) {
        yfit[i] = exp5p(para1, 5, recPoint->cons[i]);
      } else {
        yfit[i] = exp5p(para2, 5, recPoint->cons[i]);
      }
    }
  } else if (alg_type == ALGTYPE_SPLINE) {
    for (int i = 0; i < n; i++) {
      if (recPoint->cons[i] <= mainPoint->cons[CommanPoint - 1]) {
        calNums_spline(Para1, mainPoint->cons, recPoint->cons[i], (yfit + i));
      } else {
        // 构造第二段曲线浓度，作为输入
        int Part2Num = mainPoint->len - (CommanPoint - 2);
        double *cons_part2 = new double[Part2Num];
        cons_part2[0] = 0;
        for (int k = 1; k < Part2Num; k++) {
          cons_part2[k] = mainPoint->cons[k + (CommanPoint - 2)];
        }

        calNums_spline(Para2, cons_part2, recPoint->cons[i], (yfit + i));

        POINTER_FREE(cons_part2);
      }
    }
  } else if (alg_type == ALGTYPE_MULTILINE) {
    for (int i = 0; i < n; i++) {
      if (recPoint->cons[i] <= mainPoint->cons[CommanPoint - 1]) {
        calNums_multiLine(Para1, mainPoint->cons, recPoint->cons[i],
                          (yfit + i));
      } else {
        // 构造第二段曲线浓度，作为输入
        int Part2Num = mainPoint->len - (CommanPoint - 2);
        double *cons_part2 = new double[Part2Num];
        cons_part2[0] = 0;
        for (int k = 1; k < Part2Num; k++) {
          cons_part2[k] = mainPoint->cons[k + (CommanPoint - 2)];
        }

        calNums_multiLine(Para2, cons_part2, recPoint->cons[i], (yfit + i));

        POINTER_FREE(cons_part2);
      }
    }
  } else if (alg_type == ALGTYPE_POLY) {
    for (int i = 0; i < n; i++) {
      if (recPoint->cons[i] <= mainPoint->cons[CommanPoint - 1]) {
        // 利用浓度，反算求幅度
        calNums_poly(Para1, recPoint->cons[i], (yfit + i),
                     mainPoint->nums[mainPoint->len - 1]);
      } else {
        // 利用浓度，反算求幅度
        calNums_poly(Para2, recPoint->cons[i], (yfit + i),
                     mainPoint->nums[mainPoint->len - 1]);
      }
    }
  }

  // 2 定标点修正
  sort(recPoint->cons, recPoint->nums, n);

  if (n == 1) {
    RecMainCurvePointOne(yfit, recPoint->cons, recPoint->nums, recPoint->len,
                         mainPoint->cons, mainPoint->nums, mainPoint->len,
                         ycor);
  } else if (n == 2) {
    RecMainCurvePointTwo(yfit, recPoint->cons, recPoint->nums, recPoint->len,
                         mainPoint->cons, mainPoint->nums, mainPoint->len,
                         ycor);
  } else if (n == 3) {
    RecMainCurvePointMulti(yfit, recPoint->cons, recPoint->nums, recPoint->len,
                           mainPoint->cons, mainPoint->nums, mainPoint->len,
                           ycor);
  }

  // 3、输出
  // 3.1校准后主曲线点
  memcpy(recedMainPoint->cons, mainPoint->cons, sizeof(double) * m);
  memcpy(recedMainPoint->nums, ycor, sizeof(double) * m);
  recedMainPoint->len = m;

  POINTER_FREE(yfit);
  POINTER_FREE(ycor);

  return true;
}

// 单校准点反算定标点
bool RecMainCurvePointOne(double *fit_y, double *given4Cal_x,
                          double *given4Cal_y, int given4Cal_n, double *corIn_x,
                          double *corIn_y, int corIn_n, double *corOut_y) {
  if (fit_y == NULL || given4Cal_x == NULL || given4Cal_y == NULL ||
      corIn_x == NULL || corIn_y == NULL) {
    return false;
  }
  // 线性参数计算
  double a1 = fabs(fit_y[0]) > DBL_EPSILON ? given4Cal_y[0] / fit_y[0] : 0;

  // 定标点修正
  for (int i = 0; i < corIn_n; i++) {
    corOut_y[i] = a1 * corIn_y[i];
  }

  return true;
}
// 双校准点反算定标点
bool RecMainCurvePointTwo(double *fit_y, double *given4Cal_x,
                          double *given4Cal_y, int given4Cal_n, double *corIn_x,
                          double *corIn_y, int corIn_n, double *corOut_y) {
  if (fit_y == NULL || given4Cal_x == NULL || given4Cal_y == NULL ||
      corIn_x == NULL || corIn_y == NULL) {
    return false;
  }
  // 线性参数计算
  double a1 = fabs(fit_y[1] - fit_y[0]) > DBL_EPSILON
                  ? (given4Cal_y[1] - given4Cal_y[0]) / (fit_y[1] - fit_y[0])
                  : 0;
  double b1 = given4Cal_y[0] - fit_y[0] * a1;

  // 定标点修正
  for (int i = 0; i < corIn_n; i++) {
    corOut_y[i] = a1 * corIn_y[i] + b1;
  }

  return true;
}

// 多校准点反算定标点
bool RecMainCurvePointMulti(double *fit_y, double *given4Cal_x,
                            double *given4Cal_y, int given4Cal_n,
                            double *corIn_x, double *corIn_y, int corIn_n,
                            double *corOut_y) {
  if (fit_y == NULL || given4Cal_x == NULL || given4Cal_y == NULL ||
      corIn_x == NULL || corIn_y == NULL) {
    return false;
  }

  // 线性参数计算
  double a1 = fabs(fit_y[1] - fit_y[0]) > DBL_EPSILON
                  ? (given4Cal_y[1] - given4Cal_y[0]) / (fit_y[1] - fit_y[0])
                  : 0;
  double b1 = given4Cal_y[0] - fit_y[0] * a1;

  double a2 = fabs(fit_y[2] - fit_y[1]) > DBL_EPSILON
                  ? (given4Cal_y[2] - given4Cal_y[1]) / (fit_y[2] - fit_y[1])
                  : 0;
  double b2 = given4Cal_y[1] - fit_y[1] * a2;

  // 定标点修正
  for (int i = 0; i < corIn_n; i++) {
    if (corIn_x[i] < given4Cal_x[1]) {
      corOut_y[i] = a1 * corIn_y[i] + b1;
    } else {
      corOut_y[i] = a2 * corIn_y[i] + b2;
    }
  }

  return true;
}
//************************************************************//
// 浓度计算(l4p)
//************************************************************//
bool calcons_l4p(double *para, double *x, double y) {
  if (para == NULL || x == NULL) {
    *x = 0;
    return false;
  }

  //// 本底结果
  // if ( (para[0]<para[3])&&(y<para[0]) || (para[0]>para[3])&&(y>para[0]))
  //{
  //	*x = 0;
  //	return true;
  //}

  // 无效结果
  if (((para[0] < para[3]) && (y > para[3])) ||
      ((para[0] > para[3]) && (y < para[3]))) {
    *x = 0;
    return true;
  }

  // 求解浓度
  *x = calcons_2ft_l4p(para, y);

  return true;
}

double calcons_2ft_l4p(double *para, double f) {
  if (para == NULL) {
    return 0;
  }

  // 初始值设定
  double x0 = 0.0;
  double x1 = 0.0;
  double x2 = 1000;

  // 增减判定
  int inc = (para[0] < para[3]) ? 1 : -1;

  for (int i = 0; i < 32; i++) {
    x1 = (x0 + x2) / 2;

    if ((l4p(para, 4, x1) - f) * inc > 0) {
      x2 = x1;
    } else {
      x0 = x1;
    }
  }

  return x1;
}

// 带浓度最大值版本2018.09.12
// 分两段拟合情况下，第一段计算浓度一定要调用calcons_l4p_WithLinit版本！！！
bool calcons_l4p_WithLinit(double *para, double *x, double y, double xMin,
                           double xMax) {
  if (para == NULL || x == NULL) {
    *x = 0;
    return false;
  }

  //// 本底结果
  // if ( (para[0]<para[3])&&(y<para[0]) || (para[0]>para[3])&&(y>para[0]))
  //{
  //	*x = 0;
  //	return true;
  //}

  // 无效结果
  // if ( (para[0]<para[3])&&(y>para[3]) || (para[0]>para[3])&&(y<para[3]))
  //{
  //	*x = 0;
  //	return true;
  //}

  // 求解浓度
  *x = calcons_2ft_l4p_WithLinit(para, y, xMin, xMax);

  return true;
}

double calcons_2ft_l4p_WithLinit(double *para, double f, double xMin,
                                 double xMax) {
  if (para == NULL) {
    return 0;
  }

  // 初始值设定
  double x0 = xMin;
  double x1 = 0.0;
  double x2 = xMax;

  // 增减判定
  int inc = (para[0] < para[3]) ? 1 : -1;

  for (int i = 0; i < 32; i++) {
    x1 = (x0 + x2) / 2;

    if ((l4p(para, 4, x1) - f) * inc > 0) {
      x2 = x1;
    } else {
      x0 = x1;
    }
  }

  return x1;
}

//************************************************************//
// 浓度计算(log4p)
//************************************************************//
bool calcons_log4p(double *para, double *x, double y) {
  if (para == NULL || x == NULL) {
    *x = 0;
    return false;
  }

  //// 本底结果
  // if ( y<para[3])
  //{
  //	*x = 0;
  //	return true;
  //}

  // 求解浓度
  *x = calcons_2ft_log4p(para, y);

  return true;
}

double calcons_2ft_log4p(double *para, double f) {
  if (para == NULL) {
    return 0;
  }

  // 初始值设定
  double x0 = 0.0;
  double x1 = 0.0;
  double x2 = 1000;

  // 增减判定

  for (int i = 0; i < 32; i++) {
    x1 = (x0 + x2) / 2;

    if (log4p(para, 5, x1) - f > 0) {
      x2 = x1;
    } else {
      x0 = x1;
    }
  }

  return x1;
}

// 带浓度最大值版本2018.09.12
// 分两段拟合情况下，第一段计算浓度一定要调用calcons_log4p_WithLinit版本！！！
bool calcons_log4p_WithLinit(double *para, double *x, double y, double xMin,
                             double xMax) {
  if (para == NULL || x == NULL) {
    *x = 0;
    return false;
  }

  //// 本底结果
  // if ( y<para[3])
  //{
  //	*x = 0;
  //	return true;
  //}

  // 求解浓度
  *x = calcons_2ft_log4p_WithLinit(para, y, xMin, xMax);

  return true;
}

double calcons_2ft_log4p_WithLinit(double *para, double f, double xMin,
                                   double xMax) {
  if (para == NULL) {
    return 0;
  }

  // 初始值设定
  double x0 = xMin;
  double x1 = 0.0;
  double x2 = xMax;

  // 增减判定
  int inc =
      ((log4p(para, 4, xMax / 2) - log4p(para, 4, xMax / 4)) > 0) ? 1 : -1;

  for (int i = 0; i < 32; i++) {
    x1 = (x0 + x2) / 2;

    if ((log4p(para, 5, x1) - f) * inc > 0) {
      x2 = x1;
    } else {
      x0 = x1;
    }
  }

  return x1;
}
//************************************************************//
// 浓度计算(log5p)
//************************************************************//
bool calcons_log5p(double *para, double *x, double y) {
  if (para == NULL || x == NULL) {
    *x = 0;
    return false;
  }

  //// 本底结果
  // if ( y<para[4])
  //{
  //	*x = 0;
  //	return true;
  //}

  // 求解浓度
  *x = calcons_2ft_log5p(para, y);

  return true;
}

double calcons_2ft_log5p(double *para, double f) {
  if (para == NULL) {
    return 0;
  }

  // 初始值设定
  double x0 = 0.0;
  double x1 = 0.0;
  double x2 = 1000;
  // double x2 = 16;

  // 增减判定

  for (int i = 0; i < 32; i++) {
    x1 = (x0 + x2) / 2;

    if (log5p(para, 5, x1) - f > 0) {
      x2 = x1;
    } else {
      x0 = x1;
    }
  }

  return x1;
}

// 带浓度最大值版本2018.09.12
// 分两段拟合情况下，第一段计算浓度一定要调用calcons_log5p_WithLinit版本！！！
bool calcons_log5p_WithLinit(double *para, double *x, double y, double xMin,
                             double xMax) {
  if (para == NULL || x == NULL) {
    *x = 0;
    return false;
  }

  //// 本底结果
  // if ( y<para[4])
  //{
  //	*x = 0;
  //	return true;
  //}

  // 求解浓度
  *x = calcons_2ft_log5p_WithLimit(para, y, xMin, xMax);

  return true;
}

double calcons_2ft_log5p_WithLimit(double *para, double f, double xMin,
                                   double xMax) {
  if (para == NULL) {
    return 0;
  }

  // 初始值设定
  double x0 = xMin;
  double x1 = 0.0;
  double x2 = xMax;

  // 增减判定
  int inc =
      ((log5p(para, 5, xMax / 2) - log5p(para, 5, xMax / 4)) > 0) ? 1 : -1;

  for (int i = 0; i < 32; i++) {
    x1 = (x0 + x2) / 2;

    if ((log5p(para, 5, x1) - f) * inc > 0) {
      x2 = x1;
    } else {
      x0 = x1;
    }
  }

  return x1;
}

bool calcons_poly5p_WithLinit(double *para, double *x, double y, double xMin,
                              double xMax) {
  if (para == NULL || x == NULL) {
    *x = 0;
    return false;
  }

  //// 本底结果
  // if ( y<para[4])
  //{
  //	*x = 0;
  //	return true;
  //}

  // 求解浓度
  *x = poly5p(para, 5, y);

  return true;
}

bool calcons_poly_WithLinit(PARA Para, double *x, double y, double xMin,
                            double xMax) {
  if (Para.para == NULL || x == NULL) {
    *x = 0;
    return false;
  }

  // 求解浓度
  *x = calcons_2ft_poly_WithLimit(Para, y, xMin, xMax);

  return true;
}

double calcons_2ft_poly_WithLimit(PARA Para, double f, double xMin,
                                  double xMax) {
  if (Para.para == NULL) {
    return 0;
  }

  // 初始值设定
  double x0 = xMin;
  double x1 = 0.0;
  double x2 = xMax;

  // 增减判定
  int inc = (poly(Para.para, Para.len, xMax / 2) -
             poly(Para.para, Para.len, xMax / 4)) > 0
                ? 1
                : -1;
  for (int i = 0; i < 32; i++) {
    x1 = (x0 + x2) / 2;

    if ((poly(Para.para, Para.len, x1) - f) * inc > 0) {
      x2 = x1;
    } else {
      x0 = x1;
    }
  }

  return x1;
}

bool calcons_exp5p_WithLinit(double *para, double *x, double y, double xMin,
                             double xMax) {
  if (para == NULL || x == NULL) {
    *x = 0;
    return false;
  }

  //// 本底结果
  // if ( y<para[4])
  //{
  //	*x = 0;
  //	return true;
  //}

  // 求解浓度
  *x = calcons_2ft_exp5p_WithLimit(para, y, xMin, xMax);

  return true;
}

double calcons_2ft_exp5p_WithLimit(double *para, double f, double xMin,
                                   double xMax) {
  if (para == NULL) {
    return 0;
  }

  // 初始值设定
  double x0 = xMin;
  double x1 = 0.0;
  double x2 = xMax;

  // 增减判定
  int inc = (exp5p(para, 5, xMax / 2) - exp5p(para, 5, xMax / 4)) > 0 ? 1 : -1;
  for (int i = 0; i < 32; i++) {
    x1 = (x0 + x2) / 2;

    if ((exp5p(para, 5, x1) - f) * inc > 0) {
      x2 = x1;
    } else {
      x0 = x1;
    }
  }

  return x1;
}

bool calcons_spline_WithLinit(PARA Para, double *cons, double *nums, double *x,
                              double y, double xMax) {
  double *para = Para.para;

  if (para == NULL || x == NULL || cons == NULL || nums == NULL) {
    *x = 0;
    return false;
  }

  // 求解浓度
  *x = calcons_2ft_spline_WithLimit(Para, cons, nums, y, xMax);

  return true;
}

double calcons_2ft_spline_WithLimit(PARA Para, double *cons, double *nums,
                                    double f, double xMax) {
  double *para = Para.para;

  if (para == NULL) {
    return 0;
  }

  int inc = (para[9] - para[4]) * (spline((para + 5), 5, para[9]) -
                                   spline((para), 5, para[4])) >
                    0
                ? 1
                : -1;

  // 选择段参数
  int line_num = Para.len / 5;
  int para_index = -1;
  double nums_0 = spline(para, 5, para[4]); // 第一个点幅度
  double nums_n = spline(para + 5 * (line_num - 1), 5, xMax); // 最后一个点幅度
  for (int i = 0; i < line_num; i++) {
    double nums_i =
        spline((para + 5 * i), 5, para[4 + 5 * i]); // 当前段，左边点幅度
    double nums_i1 = spline((para + 5 * (i + 1)), 5,
                            para[4 + 5 * (i + 1)]); // 当前段，右边点幅度
    if (i == (line_num - 1)) {
      nums_i1 = spline((para + 5 * i), 5, xMax); // 当前段，右边点幅度
    }

    if (inc > 0) {
      if (f >= nums_i && f <= nums_i1) {
        para_index = i;
        break;
      }
    } else {
      if (f <= nums_i && f >= nums_i1) {
        para_index = i;
        break;
      }
    }
  }

  // 超范围处理
  bool lowLimit = false;
  bool upLimit = false;
  if (para_index < 0) {
    if (inc > 0) {
      if (f < nums_0) {
        para_index = 0;
        lowLimit = true;
      } else if (f > nums_n) {
        para_index = line_num - 1;
        upLimit = true;
      }
    } else {
      if (f > nums_0) {
        para_index = 0;
        lowLimit = true;
      } else if (f < nums_n) {
        para_index = line_num - 1;
        upLimit = true;
      }
    }
  }

  // 初始值设定
  double x0, x2;
  double x1 = 0.0;
  if (para_index == (line_num - 1)) {
    x0 = para[5 * (para_index) + 4];
    x2 = xMax;
  } else {
    x0 = para[5 * (para_index) + 4];
    x2 = para[5 * (para_index + 1) + 4];
  }

  if (lowLimit) {
    x0 = 0;
    x2 = para[5 * (para_index) + 4];
  }
  if (upLimit) {
    x0 = xMax;
    x2 = 1.5 * xMax;
  }

  for (int i = 0; i < 20; i++) {
    x1 = (x0 + x2) / 2;

    if ((spline((para + 5 * para_index), 5, x1) - f) * inc > 0) {
      x2 = x1;
    } else {
      x0 = x1;
    }
  }

  return x1;
}

bool calcons_MultiLine_WithLinit(PARA Para, double *cons, double *nums,
                                 double *x, double y, double xMax) {
  double *para = Para.para;

  if (para == NULL || x == NULL || cons == NULL || nums == NULL) {
    *x = 0;
    return false;
  }

  // 求解浓度
  *x = calcons_2ft_multiLine_WithLimit(Para, cons, nums, y, xMax);

  return true;
}

double calcons_2ft_multiLine_WithLimit(PARA Para, double *cons, double *nums,
                                       double f, double xMax) {
  double *para = Para.para;

  if (para == NULL) {
    return 0;
  }

  int inc = (para[5] - para[2]) * (multiLine((para + 3), 3, para[5]) -
                                   multiLine((para), 3, para[2])) >
                    0
                ? 1
                : -1;

  // 选择段参数
  int line_num = Para.len / 3;
  int para_index = -1;
  double nums_0 = multiLine(para, 3, para[2]); // 第一个点幅度
  double nums_n =
      multiLine(para + 3 * (line_num - 1), 3, xMax); // 最后一个点幅度
  for (int i = 0; i < line_num; i++) {
    double nums_i =
        multiLine((para + 3 * i), 3, para[2 + 3 * i]); // 当前段，左边点幅度
    double nums_i1 = multiLine((para + 3 * (i + 1)), 3,
                               para[2 + 3 * (i + 1)]); // 当前段，右边点幅度
    if (i == (line_num - 1)) {
      nums_i1 = multiLine((para + 3 * i), 3, xMax); // 当前段，右边点幅度
    }

    if (inc > 0) {
      if (f >= nums_i && f <= nums_i1) {
        para_index = i;
        break;
      }
    } else {
      if (f <= nums_i && f >= nums_i1) {
        para_index = i;
        break;
      }
    }
  }

  // 超范围处理
  bool lowLimit = false;
  bool upLimit = false;
  if (para_index < 0) {
    if (inc > 0) {
      if (f < nums_0) {
        para_index = 0;
        lowLimit = true;
      } else if (f > nums_n) {
        para_index = line_num - 1;
        upLimit = true;
      }
    } else {
      if (f > nums_0) {
        para_index = 0;
        lowLimit = true;
      } else if (f < nums_n) {
        para_index = line_num - 1;
        upLimit = true;
      }
    }
  }

  // 初始值设定
  double x0, x2;
  double x1 = 0.0;
  if (para_index == (line_num - 1)) {
    x0 = para[3 * (para_index) + 2];
    x2 = xMax;
  } else {
    x0 = para[3 * (para_index) + 2];
    x2 = para[3 * (para_index + 1) + 2];
  }

  if (lowLimit) {
    x0 = 0;
    x2 = para[3 * (para_index) + 2];
  }
  if (upLimit) {
    x0 = xMax;
    x2 = 1.5 * xMax;
  }

  for (int i = 0; i < 20; i++) {
    x1 = (x0 + x2) / 2;

    if ((multiLine((para + 3 * para_index), 3, x1) - f) * inc > 0) {
      x2 = x1;
    } else {
      x0 = x1;
    }
  }

  return x1;
}

//************************************************************//
// 光子数估算(l4p)
//************************************************************//
bool calNums_l4p(double *para, double x, double *y) {
  if (para == NULL || y == NULL) {
    *y = 0; // 无效参数标志，暂定输出0
    return false;
  }

  *y = l4p(para, 4, x);

  return true;
}

//************************************************************//
// 光子数估算(log4p)
//************************************************************//
bool calNums_log4p(double *para, double x, double *y) {
  if (para == NULL || y == NULL) {
    *y = 0; // 无效参数标志，暂定输出0
    return false;
  }

  *y = log4p(para, 4, x);

  return true;
}

//************************************************************//
// 光子数估算(log5p)
//************************************************************//
bool calNums_log5p(double *para, double x, double *y) {
  if (para == NULL || y == NULL) {
    *y = 0;
    return false;
  }

  *y = log5p(para, 5, x);

  return true;
}

//************************************************************//
// 光子数估算(poly5p)
//************************************************************//
bool calNums_poly5p(double *para, double x, double *y, double yMax) {
  if (para == NULL || y == NULL) {
    *y = 0;
    return false;
  }

  // 已知浓度，二分法求光子数
  //*y = poly5p(para, 5, x);

  *y = calnums_2ft_poly5p_WithLimit(para, x, yMax);

  return true;
}

// 已知浓度，二分法求光子数
double calnums_2ft_poly5p_WithLimit(double *para, double f, double yMax) {
  if (para == NULL) {
    return 0;
  }

  // 初始值设定
  double y0 = 0.0;
  double y1 = 0.0;
  double y2 = yMax;

  // 增减判定

  for (int i = 0; i < 32; i++) {
    y1 = (y0 + y2) / 2;

    if (poly5p(para, 5, y1) - f > 0) {
      y2 = y1;
    } else {
      y0 = y1;
    }
  }

  return y1;
}

//************************************************************//
// 光子数估算(poly)
//************************************************************//
bool calNums_poly(PARA Para, double x, double *y, double yMax) {
  if (Para.para == NULL || y == NULL) {
    *y = 0;
    return false;
  }

  *y = poly(Para.para, Para.len, x);

  return true;
}

//************************************************************//
// 光子数估算(exp5p)
//************************************************************//
bool calNums_exp5p(double *para, double x, double *y) {
  if (para == NULL || y == NULL) {
    *y = 0;
    return false;
  }

  *y = exp5p(para, 5, x);

  return true;
}

//************************************************************//
// 光子数估算(spline)
//************************************************************//
bool calNums_spline(PARA Para, double *cons, double x, double *y) {
  double *para = Para.para;

  if (para == NULL || y == NULL) {
    *y = 0;
    return false;
  }

  // 选择段参数
  int line_num = Para.len / 5;
  int para_index = -1;
  for (int i = 0; i < line_num; i++) {
    if (x >= cons[i] && x <= cons[i + 1]) {
      para_index = i;
      break;
    }
  }

  // 超范围处理
  if (para_index < 0) {
    if (x < cons[0]) {
      para_index = 0;
    } else if (x > cons[line_num]) {
      para_index = line_num - 1;
    }
  }

  *y = spline(para + para_index * 5, 5, x);

  return true;
}

//************************************************************//
// 光子数估算(MultiLine)
//************************************************************//
bool calNums_multiLine(PARA Para, double *cons, double x, double *y) {
  double *para = Para.para;

  if (para == NULL || y == NULL) {
    *y = 0;
    return false;
  }

  // 选择段参数
  int line_num = Para.len / 3; // 0一次项，1常数项，2段浓度下限
  int para_index = -1;
  for (int i = 0; i < line_num; i++) {
    if (x >= cons[i] && x <= cons[i + 1]) {
      para_index = i;
      break;
    }
  }

  // 超范围处理
  if (para_index < 0) {
    if (x < cons[0]) {
      para_index = 0;
    } else if (x > cons[line_num]) {
      para_index = line_num - 1;
    }
  }

  *y = multiLine(para + para_index * 3, 3, x);

  return true;
}

// 批量计算反应幅度
bool calNums_Batch(PARA Para, stPOINT mainPoints, ALG_TYPE alg_type, double *x,
                   double *y, int n) {
  double *para = Para.para;
  int paramLen = Para.len;

  if (para == NULL || paramLen <= 1 || x == NULL || y == NULL) {
    return false;
  }

  double Num_Tmp;

  if (alg_type == ALGTYPE_L4P) {
    if (paramLen < 4) {
      return false;
    }
    for (int i = 0; i < n; i++) {
      calNums_l4p(para, x[i], &Num_Tmp);
      y[i] = Num_Tmp;
    }
  } else if (alg_type == ALGTYPE_LOG4P) {
    if (paramLen < 4) {
      return false;
    }
    for (int i = 0; i < n; i++) {
      calNums_log4p(para, x[i], &Num_Tmp);
      y[i] = Num_Tmp;
    }
  } else if (alg_type == ALGTYPE_LOG5P) {
    if (paramLen < 5) {
      return false;
    }
    for (int i = 0; i < n; i++) {
      calNums_log5p(para, x[i], &Num_Tmp);
      y[i] = Num_Tmp;
    }
  } else if (alg_type == ALGTYPE_POLY5P) {
    /************************************************************
     * 2024-08-08:
     * A single biochemical analyzer transmits calibration data by scanning a QR
     * code. Resulting in limited data transmission length, unable to transmit
     * main point data.
     ************************************************************/
    if (mainPoints.len <= 0) {
      for (int i = 0; i < n; i++) {
        calNums_poly5p(para, x[i], &Num_Tmp, 1000.0);
        y[i] = Num_Tmp;
      }
    } else {
      for (int i = 0; i < n; i++) {
        calNums_poly5p(para, x[i], &Num_Tmp,
                       mainPoints.nums[mainPoints.len - 1]);
        y[i] = Num_Tmp;
      }
    }
  } else if (alg_type == ALGTYPE_EXP5P) {
    if (paramLen < 5) {
      return false;
    }
    for (int i = 0; i < n; i++) {
      calNums_exp5p(para, x[i], &Num_Tmp);
      y[i] = Num_Tmp;
    }
  } else if (alg_type == ALGTYPE_SPLINE) {
    for (int i = 0; i < n; i++) {
      calNums_spline(Para, mainPoints.cons, x[i], &Num_Tmp);
      y[i] = Num_Tmp;
    }
  } else if (alg_type == ALGTYPE_MULTILINE) {
    for (int i = 0; i < n; i++) {
      calNums_multiLine(Para, mainPoints.cons, x[i], &Num_Tmp);
      y[i] = Num_Tmp;
    }
  } else if (alg_type == ALGTYPE_POLY) {
    for (int i = 0; i < n; i++) {
      calNums_poly(Para, x[i], &Num_Tmp, mainPoints.nums[mainPoints.len - 1]);
      y[i] = Num_Tmp;
    }
  }

  return true;
}

// 曲线初始值
bool intpara(double *para, double *x, double *y, int n) {
  if (para == NULL || x == NULL || y == NULL) {
    return false;
  }

  int i = 0;

  double tpara[2] = {0, 0};

  double *tempx = new double[n];
  double *tempy = new double[n];

  memset(tempx, 0, sizeof(double) * n);
  memset(tempy, 0, sizeof(double) * n);

  para[1] = 1;
  para[2] = 1;

  // 1、线性拟合
  for (i = 0; i < n; i++) {
    tempx[i] = 1.0 / (1.0 + pow(x[i] / para[1], para[2]));
    tempy[i] = y[i];
  }

  linefit(tpara, tempx, tempy, n);

  para[0] = tpara[0] + tpara[1];
  para[3] = tpara[1];

  POINTER_FREE(tempx);
  POINTER_FREE(tempy);

  return true;
}

bool intpara2(double *para, double *x, double *y, int n) {
  if (para == NULL || x == NULL || y == NULL) {
    return false;
  }

  if (x[0] >= 0.00001) {
    para[0] = y[0] - (y[1] - y[0]) * 0.5;
  } else {
    para[0] = y[0];
  }

  para[1] = x[n - 1];
  para[2] = 1.0;
  para[3] = 2 * y[n - 1] - para[0];

  return true;
}

bool intpara4p(double *para, double *x, double *y, int n) {
  if (para == NULL || x == NULL || y == NULL) {
    return false;
  }

  para[0] = 2 * y[n - 1] - y[0];
  para[1] = 0;
  para[2] = 0;
  para[3] = y[0];

  return true;
}

bool intpara4p2(double *para, double *x, double *y, int n) {
  if (para == NULL || x == NULL || y == NULL) {
    return false;
  }

  double tpara[2] = {0, 0};

  double *tempx = new double[n];
  double *tempy = new double[n];

  memset(tempx, 0, sizeof(double) * n);
  memset(tempy, 0, sizeof(double) * n);

  para[1] = 0;
  para[2] = -1;

  // 1、线性拟合
  for (int i = 0; i < n; i++) {
    tempx[i] = 1.0 / (1.0 + x[i]);
    tempy[i] = y[i];
  }

  linefit(tpara, tempx, tempy, n);

  para[0] = tpara[0];
  para[3] = tpara[1];

  POINTER_FREE(tempx);
  POINTER_FREE(tempy);

  return true;
}

bool intpara4p3(double *para, double *x, double *y, int n) {
  if (y[n - 1] > y[0]) {
    double b = 1.0;
    double R = y[0];
    double a = 0.0;
    double K = 0.0;
    int idx = 1;

    if (x[0] >= 0.00001) {
      R = y[0] - (y[1] - y[0]) * 0.5;
      idx = 0;
    }

    for (int k = 0; k < 3; ++k) {
      K = (y[n - 1] - y[0]) * (1 + exp(-a - b * log(x[n - 1])));
      double ksum = 0.0;
      for (int i = idx; i < n; ++i) {
        if (fabs(y[i] - R) > DBL_EPSILON) {
          ksum += 1.0 / (exp(-b * log(x[i])) * (y[i] - R));
        }
      }
      a = -log(ksum / (n - idx - 1) * K);
    }

    K = (y[n - 1] - R) * (1 + exp(-a - b * log(x[n - 1])));

    para[0] = K;
    para[1] = a;
    para[2] = b;
    para[3] = R;
  } else {
    int idx = 1;
    if (x[0] >= 0.00001) {
      idx = 0;
    }
    double b = -1.0;
    double R = y[n - 1] - (y[0] - y[n - 1]) * 0.4;
    double a = 0.0;
    double K = y[0] - R;
    double ksum = 0.0;
    for (int i = idx; i < n - 1; ++i) {
      ksum += -log(1.0 / (exp(-b * log(x[i])) * (y[i] - R)) * K);
    }
    a = ksum / (n - idx - 1);
    para[0] = K;
    para[1] = a;
    para[2] = b;
    para[3] = R;
  }

  return true;
}

bool intpara5p(double *para, double *x, double *y, int n) {
  if (para == NULL || x == NULL || y == NULL) {
    return false;
  }

  para[0] = 2 * y[n - 1] - y[0];
  para[1] = 0;
  para[2] = 0;
  para[3] = 0;
  para[4] = y[0];

  return true;
}

//************************************************************//
// 定标曲线方程
//************************************************************//
// line--------------------------------------------------------
double line(double *a, int m, double x) {
  if (m < 2) {
    return 0;
  }

  return a[0] * x + a[1];
}

// spline------------------------------------------------------
double spline(double *a, int m, double x) {
  if (m < 5) {
    return 0;
  }

  return a[0] * pow(x - a[4], 3.0) + a[1] * pow(x - a[4], 2.0) +
         a[2] * pow(x - a[4], 1.0) + a[3];
}

// multiLine------------------------------------------------------
double multiLine(double *a, int m, double x) {
  if (m < 3) {
    return 0;
  }

  return a[0] * x + a[1];
}

// l4p---------------------------------------------------------
double l4p(double *a, int m, double x) {
  if (m < 4) {
    return 0;
  }

  if (a[1] < DBL_EPSILON) {
    return 0;
  }

  return ((a[0] - a[3]) / (1.0 + pow(x / a[1], a[2])) + a[3]);
}

// log4p（用于拟合）--------------------------------------------
double log4p_t(double *a, int m, double x) {
  if (m < 3 || x < DBL_EPSILON) {
    return 0;
  }

  return a[0] / (1.0 + exp(-(a[1] + a[2] * log(x))));
}

// log4p（最终结果）--------------------------------------------
double log4p(double *a, int m, double x) {
  if (m < 3) {
    return 0;
  }

  double tmp = log4p_t(a, m, x) + a[3];
  return tmp;
}

// log5p（用于拟合）--------------------------------------------
double log5p_t(double *a, int m, double x) {
  if (m < 4 || x < DBL_EPSILON) {
    return 0;
  }

  return a[0] / (1.0 + exp(-(a[1] + a[2] * log(x) + a[3] * x)));
}

// log5p（最终结果）--------------------------------------------
double log5p(double *a, int m, double x) {
  if (m < 4) {
    return 0;
  }

  double tmp = log5p_t(a, m, x) + a[4];
  return tmp;
}

// Polynomial5p----------------------------------------------------
//(lnC=a+b*((R-R0)/100)+c*((R-R0)/100)*((R-R0)/100)+d*((R-R0)/100)*((R-R0)/100)*((R-R0)/100))
double poly5p(double *a, int m, double x) {
  if (m < 5) {
    return 0;
  }

  return exp(a[0] * pow((x - a[4]) / 100, 3.0) +
             a[1] * pow((x - a[4]) / 100, 2.0) +
             a[2] * pow((x - a[4]) / 100, 1.0) + a[3]);
}

// Poly----------------------------------------------------
// y= a[0] + a[1] * x + pow(a[2],2) * x ......
double poly(double *a, int m, double x) {
  double sum = 0.0;
  for (int i = 0; i < m; i++) {
    sum += a[i] * pow(x, i);
  }
  return sum;
}

// Exponential5p----------------------------------------------------
double exp5p(double *a, int m, double x) {
  if (m < 5 || x < DBL_EPSILON) {
    return 0;
  }

  return a[4] + a[0] * exp(a[1] * pow(log(x), 1.0) + a[2] * pow(log(x), 2.0) +
                           a[3] * pow(log(x), 3.0));
}

//************************************************************//
// 曲线拟合
//************************************************************//
// 线性曲线拟合------------------------------------------------
bool linefit(double *a, const double *x, const double *y, int n) {
  if (!a || !x || !y || n < 2) return false;

  // Mean-centred least squares avoids cancellation in sum(x*x)-n*mean(x)^2.
  double meanX = 0.0, meanY = 0.0;
  for (int i = 0; i < n; ++i) {
    if (!std::isfinite(x[i]) || !std::isfinite(y[i])) return false;
    meanX += (x[i] - meanX) / (i + 1);
    meanY += (y[i] - meanY) / (i + 1);
  }
  double xx = 0.0, xy = 0.0, maxDx = 0.0;
  for (int i = 0; i < n; ++i) {
    const double dx = x[i] - meanX;
    xx += dx * dx;
    xy += dx * (y[i] - meanY);
    maxDx = std::max(maxDx, std::abs(dx));
  }
  // Constant or numerically indistinguishable x cannot define a slope.
  if (!std::isfinite(xx) || !std::isfinite(xy) ||
      !(maxDx > 0.0) || !(xx > 0.0)) return false;
  const double slope = xy / xx;
  const double intercept = meanY - slope * meanX;
  if (!std::isfinite(slope) || !std::isfinite(intercept)) return false;
  a[0] = slope; a[1] = intercept;
  return true;
}

// 非线性曲线拟合----------------------------------------------
// Trust-region damped Gauss-Newton (LM) for the legacy four/five-parameter
// models. Unlike the previous version, nonconvergence and nonfinite trial
// functions are errors, and parameters are committed only on success.
bool nlinfit(double (*fun)(double *a, int m, double x), double *a, int m,
             double *x, double *y, int n) {
  if (!fun || !a || !x || !y || m < 1 || n < m || m > 16)
    return false;
  for (int i = 0; i < n; ++i)
    if (!std::isfinite(x[i]) || !std::isfinite(y[i])) return false;

  // The calibration tool and MCU fit at most 16 points with 4/5 parameters.
  // Preserve the original general-size solver for unrelated legacy callers.
  if(n<=16 && m<=5)
    return calibfit::bounded::nlinfit(fun,a,m,x,y,n);

  std::vector<double> current(a, a + m);
  for (double v : current) if (!std::isfinite(v)) return false;

  auto evaluate = [&](std::vector<double> &params,
                      std::vector<double> *residual) -> double {
    double cost = 0.0;
    if (residual) residual->assign(n, 0.0);
    for (int i = 0; i < n; ++i) {
      const double f = fun(params.data(), m, x[i]);
      if (!std::isfinite(f)) return std::numeric_limits<double>::infinity();
      const double r = y[i] - f;
      cost += r * r;
      if (residual) (*residual)[i] = r;
    }
    return cost;
  };

  auto solve = [&](std::vector<double> matrix,
                   std::vector<double> rhs,
                   std::vector<double> &delta) -> bool {
    for (int k = 0; k < m; ++k) {
      int pivot = k;
      for (int row = k + 1; row < m; ++row)
        if (std::abs(matrix[row*m+k]) >
            std::abs(matrix[pivot*m+k])) pivot = row;
      if (!(std::abs(matrix[pivot*m+k]) > 1e-24) ||
          !std::isfinite(matrix[pivot*m+k])) return false;
      for (int col = k; col < m; ++col)
        std::swap(matrix[k*m+col], matrix[pivot*m+col]);
      std::swap(rhs[k], rhs[pivot]);
      const double inv = 1.0 / matrix[k*m+k];
      for (int row = k + 1; row < m; ++row) {
        const double factor = matrix[row*m+k]*inv;
        for (int col = k + 1; col < m; ++col)
          matrix[row*m+col] -= factor*matrix[k*m+col];
        rhs[row] -= factor*rhs[k];
      }
    }
    delta.assign(m, 0.0);
    for (int k = m-1; k >= 0; --k) {
      double v = rhs[k];
      for (int col = k+1; col < m; ++col) v -= matrix[k*m+col]*delta[col];
      delta[k] = v / matrix[k*m+k];
      if (!std::isfinite(delta[k])) return false;
    }
    return true;
  };

  std::vector<double> residual, trial = current, delta;
  double cost = evaluate(current, &residual);
  if (!std::isfinite(cost)) return false;
  if (cost <= 1e-24) return true;
  double lambda = 1e-3;
  bool converged = false;

  for (int iter = 0; iter < 200; ++iter) {
    std::vector<double> jac(n*m, 0.0);
    for (int j = 0; j < m; ++j) {
      const double step = 1e-6 * std::max(1.0, std::abs(current[j]));
      auto plus = current, minus = current;
      plus[j] += step;
      minus[j] -= step;
      for (int i = 0; i < n; ++i) {
        const double fPlus = fun(plus.data(), m, x[i]);
        const double fMinus = fun(minus.data(), m, x[i]);
        const double f0 = y[i] - residual[i];
        if (std::isfinite(fPlus) && std::isfinite(fMinus))
          jac[i*m+j] = (fPlus-fMinus)/(2*step);
        else if (std::isfinite(fPlus))
          jac[i*m+j] = (fPlus-f0)/step;
        else if (std::isfinite(fMinus))
          jac[i*m+j] = (f0-fMinus)/step;
        else return false;
      }
    }
    std::vector<double> normal(m*m, 0.0), gradient(m, 0.0);
    for (int row = 0; row < n; ++row)
      for (int i = 0; i < m; ++i) {
        gradient[i] += jac[row*m+i]*residual[row];
        for (int j = 0; j < m; ++j)
          normal[i*m+j] += jac[row*m+i]*jac[row*m+j];
      }
    double gInfinity = 0.0, normP = 0.0;
    for (int i = 0; i < m; ++i) {
      gInfinity = std::max(gInfinity, std::abs(gradient[i]));
      normP = std::max(normP, std::abs(current[i]));
    }
    if (!std::isfinite(gInfinity)) return false;
    if (gInfinity <= 1e-10*(1.0 + std::sqrt(cost))) {
      converged = true;
      break;
    }

    bool accepted = false;
    for (int tries = 0; tries < 20; ++tries) {
      auto damped = normal;
      for (int i = 0; i < m; ++i)
        damped[i*m+i] += lambda*std::max(1.0, normal[i*m+i]);
      if (!solve(damped, gradient, delta)) return false;
      trial = current;
      double stepNorm = 0.0;
      for (int i = 0; i < m; ++i) {
        trial[i] += delta[i];
        stepNorm = std::max(stepNorm, std::abs(delta[i]));
      }
      const double trialCost = evaluate(trial, nullptr);
      if (std::isfinite(trialCost) && trialCost < cost) {
        const double relativeGain = (cost-trialCost) / std::max(1.0, cost);
        current.swap(trial);
        cost = evaluate(current, &residual);
        lambda = std::max(1e-12, lambda * 0.3);
        accepted = true;
        if (relativeGain < 1e-11 ||
            stepNorm < 1e-9*(1.0+normP)) converged = true;
        break;
      }
      lambda *= 10.0;
      if (lambda > 1e16) break;
    }
    if (converged) break;
    if (!accepted) break;
  }
  if (!converged || !std::isfinite(cost)) return false;
  for (int i = 0; i < m; ++i) a[i] = current[i];
  return true;
}

// 计算Jacobian--------------------------------------------
bool Jacobian(double *jac, double (*fun)(double *a, int m, double x), double *a,
              int m, double *x, int n) {
  if (jac == NULL || a == NULL || x == NULL) {
    return false;
  }

  // d变量
  double diffs = 1.0e-6;
  double diffa = 0;
  double diffy = 0;

  double *tempa = new double[m];
  memset(tempa, 0, sizeof(double) * m);

  // 计算jac
  for (int i = 0; i < m; i++) {
    memcpy(tempa, a, sizeof(double) * m);

    diffa = (a[i] < DBL_EPSILON) ? diffs : diffs * a[i];

    tempa[i] += diffa;

    if (diffa > DBL_EPSILON) {
      for (int j = 0; j < n; j++) {
        diffy = fun(tempa, m, x[j]) - fun(a, m, x[j]);

        jac[j * m + i] = diffy / diffa;
      }
    }
  }

  // 释放资源
  POINTER_FREE(tempa);

  return true;
}

// 计算相对偏差rd----------------------------------------------
bool Reldev(double *rd, double (*fun)(double *a, int m, double x), double *a,
            int m, double *x, double *y, int n) {
  if (rd == NULL || a == NULL || x == NULL || y == NULL) {
    return false;
  }

  for (int i = 0; i < n; i++) {
    rd[i] = y[i] - fun(a, m, x[i]);
  }

  return true;
}

// 计算LM算法步长----------------------------------------------
bool Lmstep(double *step, double *jac, double *rd_p, int m, int n, double l) {
  if (step == NULL || jac == NULL) {
    return false;
  }

  int i = 0;
  int j = 0;
  int k = 0;

  // 1  矩阵Plus处理
  double *jac_p = new double[(m + n) * n];
  Jacobin_Plus(jac_p, jac, m, n, l);

  // 2  线性矩阵
  double *temp1 = new double[m * m];
  memset(temp1, 0, sizeof(double) * m * m);

  for (i = 0; i < m; i++) {
    for (j = 0; j < m; j++) {
      for (k = 0; k < m + n; k++) {
        temp1[i * m + j] += jac_p[k * m + j] * jac_p[k * m + i];
      }
    }
  }

  double *temp2 = new double[m];
  memset(temp2, 0, sizeof(double) * m);

  for (i = 0; i < m; i++) {
    for (k = 0; k < m + n; k++) {
      temp2[i] += jac_p[k * m + i] * rd_p[k];
    }
  }

  // 3 求逆矩阵
  double *mat_h = new double[m * m];
  memset(mat_h, 0, m * m * sizeof(double));
  matrix_inv(mat_h, temp1, m);

  // 2 计算步长
  matrix_m(step, mat_h, temp2, m, 1, m);

  // 释放资源
  POINTER_FREE(jac_p);
  POINTER_FREE(temp1);
  POINTER_FREE(temp2);
  POINTER_FREE(mat_h);

  return true;
}

// 扩展矩阵----------------------------------------------
bool Jacobin_Plus(double *jac_p, double *jac, int m, int n, double l) {
  if (jac_p == NULL || jac == NULL) {
    return false;
  }

  // 初始化
  memset(jac_p, 0, sizeof(double) * (m + n) * n);

  int i = 0;
  int j = 0;

  // 临时内存
  double *temp = new double[m];
  memset(temp, 0, sizeof(double) * m);

  // 1.1.2 赋值
  memcpy(jac_p, jac, sizeof(double) * m * n);

  for (i = 0; i < m; i++) {
    for (j = 0; j < n; j++) {
      temp[i] += pow(jac[j * m + i], 2.0);
    }
  }

  for (i = n; i < m + n; i++) {
    jac_p[i * m + i - n] = sqrt(l * temp[i - n]);
  }

  POINTER_FREE(temp);

  return true;
}

// 升序排列
void sort(double *x, double *y, int n) {
  if (x == NULL || y == NULL) {
    return;
  }

  double tempx = 0;
  double tempy = 0;

  for (int k = 0; k < n - 1; k++) {
    for (int i = 0; i < n - 1; i++) {
      if (x[i] > x[i + 1]) {
        tempx = x[i];
        tempy = y[i];

        x[i] = x[i + 1];
        y[i] = y[i + 1];

        x[i + 1] = tempx;
        y[i + 1] = tempy;
      }
    }
  }
}

bool GetReferParasVal_Exponential5p(double *a, int m, double *fArrC,
                                    double *fArrR, int lDataNum) {
  if (!a || !fArrC || !fArrR || m!=4 || lDataNum<5) return false;
  if(lDataNum<=16)
    return calibfit::bounded::exponential5p(a,m,fArrC,fArrR,lDataNum);
  double fTemp; // 记录（R-R0)
  int i;
  double *A, *At, *B;
  double *AtA, *Atb;
  double *fx; // 方程结果向量数组

  double *fValidC, *fValidR;
  int lValidDataNum;

  int inc = (fArrR[1] - fArrR[0]) * (fArrC[1] - fArrC[0]) > 0 ? 1 : -1;

  lValidDataNum = lDataNum - 1;
  fValidC = new double[lValidDataNum];
  fValidR = new double[lValidDataNum];

  a[4] = inc > 0 ? fArrR[0] : 0.5 * fArrR[lDataNum - 1];

  for (i = 0; i < lValidDataNum; i++) {
    fValidC[i] = fArrC[i + 1];
    fValidR[i] = fArrR[i + 1];
  }

  // 定义中间计算矩阵
  A = new double[lValidDataNum * 4];
  B = new double[lValidDataNum * 1];

  At = new double[4 * lValidDataNum];
  AtA = new double[4 * 4];
  Atb = new double[4 * 1];
  fx = new double[4 * 1];

  // 构造矩阵A和b
  // 把lnK看一个整体d
  for (i = 0; i < lValidDataNum; i++) {
    fTemp = log(fValidC[i]);
    A[4 * i + 0] = 1;
    A[4 * i + 1] = fTemp;
    A[4 * i + 2] = fTemp * fTemp;
    A[4 * i + 3] = fTemp * fTemp * fTemp;

    if ((fValidR[i] - a[4]) <= 0 || !std::isfinite(fTemp)) {
      POINTER_FREE(fValidC); POINTER_FREE(fValidR);
      POINTER_FREE(A); POINTER_FREE(B); POINTER_FREE(At);
      POINTER_FREE(AtA); POINTER_FREE(Atb); POINTER_FREE(fx);
      return false;
    }

    B[i] = log(fValidR[i] - a[4]);
  }

  // 计算矩阵At
  matrix_t(At, A, lValidDataNum, 4);

  // 计算矩阵At*A
  matrix_m(AtA, At, A, 4, 4, lValidDataNum);

  // 计算矩阵At*b
  matrix_m(Atb, At, B, 4, 1, lValidDataNum);

  // 方法一：LU分解求逆矩阵
  double *mat_h = new double[m * m];
  memset(mat_h, 0, m * m * sizeof(double));
  if (!matrix_inv(mat_h, AtA, m)) {
    POINTER_FREE(fValidC); POINTER_FREE(fValidR);
    POINTER_FREE(A); POINTER_FREE(B); POINTER_FREE(At);
    POINTER_FREE(AtA); POINTER_FREE(Atb); POINTER_FREE(fx);
    POINTER_FREE(mat_h);
    return false;
  }

  // X = (AtA)'*AtB
  matrix_m(fx, mat_h, Atb, 4, 1, 4);

  a[0] = exp(fx[0]);
  a[1] = fx[1];
  a[2] = fx[2];
  a[3] = fx[3];

  POINTER_FREE(fValidC);
  POINTER_FREE(fValidR);
  POINTER_FREE(A);
  POINTER_FREE(B);
  POINTER_FREE(At);
  POINTER_FREE(AtA);
  POINTER_FREE(Atb);
  POINTER_FREE(fx);
  POINTER_FREE(mat_h);

  return std::isfinite(a[0]) && std::isfinite(a[1]) &&
         std::isfinite(a[2]) && std::isfinite(a[3]) &&
         std::isfinite(a[4]);
}

// a[0]常数项，a[1]一次项，a[2]二次项
bool GetReferParasVal_Poly(double *a, int m, double *fArrC, double *fArrR,
                           int lDataNum) {
  double *A, *At, *B;
  double *AtA, *Atb;
  double *fx;

  A = new double[lDataNum * m];
  B = new double[lDataNum * 1];

  At = new double[m * lDataNum];
  AtA = new double[m * m];
  Atb = new double[m * 1];
  fx = new double[m * 1];

  for (int i = 0; i < lDataNum; i++) {
    double fTemp = fArrC[i];
    for (int j = 0; j < m; j++) {
      A[m * i + j] = pow(fTemp, j);
    }

    B[i] = fArrR[i];
  }

  matrix_t(At, A, lDataNum, m);
  matrix_m(AtA, At, A, m, m, lDataNum);
  matrix_m(Atb, At, B, m, 1, lDataNum);

  double *mat_h = new double[m * m];
  memset(mat_h, 0, m * m * sizeof(double));

  matrix_inv(mat_h, AtA, m);
  matrix_m(fx, mat_h, Atb, m, 1, m);

  for (int i = 0; i < m; i++) {
    a[i] = fx[i];
  }

  POINTER_FREE(A);
  POINTER_FREE(B);
  POINTER_FREE(At);
  POINTER_FREE(AtA);
  POINTER_FREE(Atb);
  POINTER_FREE(fx);

  return true;
}

bool GetReferParasVal_Polynomial5p(double *a, int m, double *fArrC,
                                   double *fArrR, int lDataNum) {
  //(lnC=a+b*((R-R0)/100)+c*((R-R0)/100)*((R-R0)/100)+d*((R-R0)/100)*((R-R0)/100)*((R-R0)/100))

  double fTemp; // 记录（R-R0)
  int i;
  double *A, *At, *B;
  double *AtA, *Atb;
  double *fx; // 方程结果向量数组

  double *fValidC, *fValidR;
  int lValidDataNum;

  // 确定参考点浓度为0的点
  a[4] = fArrR[0];
  lValidDataNum = lDataNum - 1;
  fValidC = new double[lValidDataNum];
  fValidR = new double[lValidDataNum];

  for (i = 0; i < lValidDataNum; i++) {
    fValidC[i] = fArrC[i + 1];
    fValidR[i] = fArrR[i + 1];
  }

  // 定义中间计算矩阵
  A = new double[lValidDataNum * 4];
  B = new double[lValidDataNum * 1];

  At = new double[4 * lValidDataNum];
  AtA = new double[4 * 4];
  Atb = new double[4 * 1];
  fx = new double[4 * 1];

  // 构造矩阵A和b
  for (i = 0; i < lValidDataNum; i++) {
    fTemp = (fValidR[i] - fArrR[0]) / 100;
    A[4 * i + 0] = 1;
    A[4 * i + 1] = fTemp;
    A[4 * i + 2] = fTemp * fTemp;
    A[4 * i + 3] = fTemp * fTemp * fTemp;

    if (fValidC[i] == 0) {
      B[i] = log(0.00001);
    } else {
      B[i] = log(fValidC[i]);
    }
  }

  // 计算矩阵At
  matrix_t(At, A, lValidDataNum, 4);

  // 计算矩阵At*A
  matrix_m(AtA, At, A, 4, 4, lValidDataNum);

  // 计算矩阵At*b
  matrix_m(Atb, At, B, 4, 1, lValidDataNum);

  // 方法一：LU分解求逆矩阵
  double *mat_h = new double[m * m];
  memset(mat_h, 0, m * m * sizeof(double));
  matrix_inv(mat_h, AtA, m);

  // X = (AtA)'*AtB
  matrix_m(fx, mat_h, Atb, 4, 1, 4);

  a[0] = fx[0];
  a[1] = fx[1];
  a[2] = fx[2];
  a[3] = fx[3];

  POINTER_FREE(fValidC);
  POINTER_FREE(fValidR);
  POINTER_FREE(A);
  POINTER_FREE(B);
  POINTER_FREE(At);
  POINTER_FREE(AtA);
  POINTER_FREE(Atb);
  POINTER_FREE(fx);

  return true;
}

//	功能：用全主元高斯消元法解方程组AX=B
//	参数：
//	lRabkNum：方阵A的阶数
//	A：系数方阵A
//	B：方程组右侧向量B
//	X：返回解向量X
//	sRetErrStr：本函数发生错误时，返回错误描述内容
//	返回：能正确解方程：true；否则：false
bool DoGausEquation(int lRabkNum, double *A, double *B, double *X) {
  int *js;
  int l, i, j, k, lIs, p, q;
  double d, t;

  js = new int[lRabkNum];

  // 首先将右侧向量赋给结果向量
  for (i = 0; i < lRabkNum; i++) {
    X[i] = B[i];
  }

  l = 1;

  for (k = 0; k < lRabkNum - 1; k++) {
    d = 0;
    lIs = k;
    for (i = k; i < lRabkNum; i++) {
      for (j = k; j < lRabkNum; j++) {
        t = abs(A[i * lRabkNum + j]);
        if (t > d) {
          d = t;
          js[k] = j;
          lIs = i;
        }
      }
    }

    // 最大元素接近0
    if (abs(d) < DBL_EPSILON) {
      l = 0;
    } else {
      // 将最大元素换到对角线上，列变换
      if (js[k] != k) {
        for (i = 0; i < lRabkNum; i++) {
          p = i * lRabkNum + k;
          q = i * lRabkNum + js[k];
          t = A[p];
          A[p] = A[q];
          A[q] = t;
        }
      }

      // 将最大元素换到对角线上，行变换
      if (lIs != k) {
        for (j = k; j < lRabkNum; j++) {
          p = k * lRabkNum + j;
          q = lIs * lRabkNum + j;
          t = A[p];
          A[p] = A[q];
          A[q] = t;
        }
        t = X[k];
        X[k] = X[lIs];
        X[lIs] = t;
      }
    }

    if (l == 0) {
      // 列主接近0，退出
      return false;
    }

    d = A[k * lRabkNum + k];

    for (j = k + 1; j < lRabkNum; j++) {
      p = k * lRabkNum + j;
      A[p] = A[p] / d;
    }

    X[k] = X[k] / d;

    for (i = k + 1; i < lRabkNum; i++) {
      for (j = k + 1; j < lRabkNum; j++) {
        p = i * lRabkNum + j;
        A[p] = A[p] - A[i * lRabkNum + k] * A[k * lRabkNum + j];
      }

      X[i] = X[i] - A[i * lRabkNum + k] * X[k];
    }
  }

  d = A[(lRabkNum - 1) * lRabkNum + lRabkNum - 1];

  if (abs(d) < DBL_EPSILON) {
    // 除数为0，退出
    return false;
  }

  // 开始消元
  X[lRabkNum - 1] = X[lRabkNum - 1] / d;

  for (i = lRabkNum - 1; i >= 0; i--) {
    t = 0;
    for (j = i + 1; j < lRabkNum - 1; j++) {
      t = t + A[i * lRabkNum + j] * X[j];
    }

    X[i] = X[i] - t;
  }

  js[lRabkNum - 1] = lRabkNum - 1;

  // 消除对应列变换的影响
  for (k = lRabkNum - 1; k >= 0; k--) {
    if (js[k] != k) {
      t = X[k];
      X[k] = X[js[k]];
      X[js[k]] = t;
    }
  }

  return true;
}

// 功能：spline插值计算定标参数计算(R=R0i+ai*(C-Ci)+bi*(C-Ci)*(C-Ci)+ci*(C-Ci)*(C-Ci)*(C-Ci))
// 参数：
//	lDataNum：数据个数
//	fArrR：反应幅度数据数组
//	fArrC：浓度数据数组
//	fR：返回各个区间定标参数R
//	fA：返回各个区间定标参数A
//	fB：返回各个区间定标参数B
//	fC：返回各个区间定标参数C
// 返回：能正常计算：true；否则：false
bool GetReferParasVal_Spline(int lDataNum, double *fArrR, double *fArrC,
                             double *fR, double *fa, double *fb, double *fc) {
  double fTemp0, fTemp1;
  int i, j;
  double *fArrH; // 每个浓度区间的长度（上限值-下限值）数组
  double *fArrTriangleA; // 三对角矩阵
  double *fArrM;         // 未知参数矩阵
  double *fArrD;         // 均差差数组
  int lArrParaSuffix[5] = {0};

  bool flag = false;
  if (lDataNum < 2 || fArrR == NULL || fArrC == NULL || fR == NULL ||
      fa == NULL || fb == NULL || fc == NULL) {
    return false;
  }
  for (i = 0; i < lDataNum; i++) {
    if (fArrC[i] < 0) {
      // return false;	//浓度不可小于0
    }

    for (j = 0; j < lDataNum; j++) {
      if (i != j && fArrC[i] == fArrC[j]) {
        return false; // 不可有任意两个浓度相等
      }
    }
  }

  // 要求第一个数据的浓度值一定是0
  // if (fArrC[0] != 0)
  //{
  //	return false;
  //}

  // 计算浓度插值区间的长度数组
  fArrH = new double[lDataNum];
  memset(fArrH, 0, sizeof(double) * lDataNum);

  for (i = 0; i < lDataNum - 1; i++) {
    fArrH[i] = fArrC[i + 1] - fArrC[i];
  }

  // 1、 定义均差差矩阵D
  fArrD = new double[lDataNum];
  memset(fArrD, 0, sizeof(double) * lDataNum);

  lArrParaSuffix[0] = 0;
  lArrParaSuffix[1] = 1;
  lArrParaSuffix[3] = 2;
  lArrParaSuffix[4] = 3;

  flag = GetNDiffer(lDataNum, fArrC, fArrR, lArrParaSuffix, 3, &fTemp0);
  if (!flag) {
    return false;
  }

  lArrParaSuffix[0] = 0;
  lArrParaSuffix[1] = 1;
  lArrParaSuffix[3] = 2;

  flag = GetNDiffer(lDataNum, fArrC, fArrR, lArrParaSuffix, 2, &fTemp1);
  if (!flag) {
    return false;
  }

  fArrD[0] = -1 * ((fArrH[0] + fArrH[1]) * fTemp0 - fTemp1);

  for (i = 1; i < lDataNum - 1; i++) {
    lArrParaSuffix[0] = i;
    lArrParaSuffix[1] = i + 1;

    flag = GetNDiffer(lDataNum, fArrC, fArrR, lArrParaSuffix, 1, &fTemp0);
    if (!flag) {
      return false;
    }

    lArrParaSuffix[0] = i - 1;
    lArrParaSuffix[1] = i;

    flag = GetNDiffer(lDataNum, fArrC, fArrR, lArrParaSuffix, 1, &fTemp1);
    if (!flag) {
      return false;
    }

    fArrD[i - 1] = 6 * (fTemp0 - fTemp1);
  }

  lArrParaSuffix[0] = lDataNum - 4;
  lArrParaSuffix[1] = lDataNum - 3;
  lArrParaSuffix[3] = lDataNum - 2;
  lArrParaSuffix[4] = lDataNum - 1;

  flag = GetNDiffer(lDataNum, fArrC, fArrR, lArrParaSuffix, 3, &fTemp0);
  if (!flag) {
    return false;
  }

  lArrParaSuffix[0] = lDataNum - 3;
  lArrParaSuffix[1] = lDataNum - 2;
  lArrParaSuffix[3] = lDataNum - 1;

  flag = GetNDiffer(lDataNum, fArrC, fArrR, lArrParaSuffix, 2, &fTemp1);
  if (!flag) {
    return false;
  }

  fArrD[lDataNum - 1] =
      (fArrH[lDataNum - 1] + fArrH[lDataNum - 2]) * fTemp0 - fTemp1;

  double tmp = 0;
  for (i = 0; i < lDataNum - 1; i++) {
    if (i == 0) {
      tmp = fArrD[i];
      fArrD[i] = 0;
    } else {
      fArrD[i] = tmp;
      tmp = fArrD[i + 1];
      fArrD[i + 1] = fArrD[i];
    }
  }

  fArrD[lDataNum - 1] = 0;

  for (i = lDataNum - 1; i > 2; i--) {
    fArrD[i] = fArrD[i - 1];
  }

  fArrD[2] = 6 * ((fArrR[i + 1] - fArrR[i]) / fArrH[i] -
                  (fArrR[i] - fArrR[i - 1]) / fArrH[i - 1]);

  // 2、开始定义三角矩阵
  fArrTriangleA = new double[lDataNum * lDataNum];
  memset(fArrTriangleA, 0, sizeof(double) * lDataNum * lDataNum);

  i = 0;
  fArrTriangleA[i * (lDataNum) + i] = 2;
  fArrTriangleA[i * (lDataNum) + i + 1] = 1;

  for (i = 1; i < lDataNum - 1; i++) {
    fArrTriangleA[i * (lDataNum) + i - 1] = fArrH[i - 1];
    fArrTriangleA[i * (lDataNum) + i] = 2 * (fArrH[i - 1] + fArrH[i]);
    fArrTriangleA[i * (lDataNum) + i + 1] = fArrH[i];
  }

  i = lDataNum - 1;
  fArrTriangleA[i * (lDataNum) + i - 1] = 1;
  fArrTriangleA[i * (lDataNum) + i] = 2;

  fArrTriangleA[0] = fArrTriangleA[0] - 1;
  fArrTriangleA[1] = fArrTriangleA[1] - 1;
  fArrTriangleA[lDataNum * lDataNum - 1] = fArrTriangleA[0];
  fArrTriangleA[lDataNum * lDataNum - 2] = fArrTriangleA[1];
  // 3、定义未知矩阵
  fArrM = new double[lDataNum];
  memset(fArrM, 0, sizeof(double) * lDataNum);

  // 3.1用追赶法解线性方程组
  flag = DoTriangleEquation(lDataNum, fArrTriangleA, fArrD, fArrM);
  if (!flag) {
    return false;
  }

  // 4、根据方程的结果，求解各个参数值
  // 4.1常数项
  for (i = 0; i < lDataNum - 1; i++) {
    fR[i] = fArrR[i]; // 区间参数R(i)=区间[i,i+1]下限点处的反应幅度值fArrR(i)
  }

  // 4.2一次项
  for (i = 0; i < lDataNum - 1; i++) {
    lArrParaSuffix[0] = i;
    lArrParaSuffix[1] = i + 1;

    flag = GetNDiffer(lDataNum, fArrC, fArrR, lArrParaSuffix, 1, &fTemp0);
    if (!flag) {
      return false;
    }

    fa[i] = fTemp0 - fArrH[i] * (fArrM[i + 1] + 2 * fArrM[i]) / 6;
  }

  // 4.3二次项
  for (i = 0; i < lDataNum - 1; i++) {
    fb[i] = fArrM[i] / 2;
  }

  // 4.4三次项
  for (i = 0; i < lDataNum - 1; i++) {
    fc[i] = (fArrM[i + 1] - fArrM[i]) / (6 * fArrH[i]);
  }

  POINTER_FREE(fArrM);
  POINTER_FREE(fArrTriangleA);
  POINTER_FREE(fArrD);
  POINTER_FREE(fArrH);

  return true;
}

bool GetNDiffer(int lDataNum, double *fArrX, double *fArrY,
                int *fArrParaSuffixs, int lN, double *fRetResult) {
  int i, j;
  double fTemp0, fTemp1;

  *fRetResult = fArrY[fArrParaSuffixs[0]];
  fTemp0 = 0;

  // 1、输入判断：均差阶数小于1，返回
  if (lN < 1) {
    return false;
  }

  // 2、利用均差性质一,求N阶均差
  for (i = 0; i <= lN; i++) {
    fTemp1 = 1;

    // 循环求分母的乘积
    for (j = 0; j <= lN; j++) {
      if (i != j) {
        fTemp1 = fTemp1 * (fArrX[fArrParaSuffixs[i]] -
                           fArrX[fArrParaSuffixs[j]]); // x[i]-x[j]
      }
    }

    if (fTemp1 != 0) {
      fTemp0 = fTemp0 + fArrY[fArrParaSuffixs[i]] / fTemp1; // 累加求和
    } else {
      fTemp0 = fTemp0;
    }
  }

  *fRetResult = fTemp0;

  return true;
}

bool isIncreOrDecre(int lDataNum, double *fArrData, bool nIncreaseFlag) {
  // 输入数少于3，返回
  if (lDataNum < 3 || fArrData == NULL) {
    return false;
  }

  double fDelta;

  for (int i = 1; i < lDataNum; i++) {
    fDelta = fArrData[i] - fArrData[i - 1];

    if (nIncreaseFlag == true && fDelta <= 0) {
      return false; // 非严格单调递增
    } else if (nIncreaseFlag == false && fDelta >= 0) {
      return false; // 非严格单调递减
    }
  }

  return true;
}

// 功能：追赶法解三对角矩阵方程(fArrA*fArrX=fArrB)
// 参数：
//    lDataNum：数据数组元素个数
//    fArrA：三对角矩阵数据数组
//    fArrB：传递方程组右侧数组
//    fArrX：解方程结果矩阵
// 返回：能正确解方程：true；否则：false
bool DoTriangleEquation(int lDataNum, double *fArrA, double *fArrB,
                        double *fArrX) {
  int k;
  double *a, *b, *c, *alfa, *beta, *Y;

  // 方程个数小于2
  if (lDataNum < 2 || fArrA == NULL || fArrB == NULL || fArrX == NULL) {
    return false;
  }

  a = new double[lDataNum];    // 三角矩阵的下次对角元素
  b = new double[lDataNum];    // 三角矩阵的主对角元素
  c = new double[lDataNum];    // 三角矩阵的上次对角元素
  alfa = new double[lDataNum]; // 中间结果矩阵
  beta = new double[lDataNum]; // 中间结果矩阵
  Y = new double[lDataNum];    // 中间结果矩阵

  for (k = 0; k < lDataNum; k++) {
    // 下对角元素
    if (k == 0) {
      a[k] = 0; // 在首行没有下次对角元素，可以赋0
    } else {
      a[k] = fArrA[k * lDataNum + k - 1]; // 下对角元素ri = ai
    }

    // 主对角元素
    b[k] = fArrA[k * lDataNum + k]; // 主对角元素

    // 上对角元素
    if (k == lDataNum - 1) {
      c[k] = 0; // 在末尾行没有上次对角元素，可以赋0
    } else {
      c[k] = fArrA[k * lDataNum + k + 1]; // 上对角元素
    }
  }

  if (b[0] == 0) {
    return false; // 除数为0溢出
  }

  alfa[0] = b[0];
  beta[0] = c[0] / b[0];
  for (k = 1; k < lDataNum - 1; k++) {
    alfa[k] = b[k] - a[k] * beta[k - 1];

    if (alfa[k] == 0) {
      return false; // 除数为0溢出
    }

    beta[k] = c[k] / alfa[k];
  }

  alfa[lDataNum - 1] = b[lDataNum - 1] - a[lDataNum - 1] * beta[lDataNum - 2];

  if (alfa[lDataNum - 1] == 0) {
    return false; // 解不出结果
  }

  // 方程Ly = f解y
  Y[0] = fArrB[0] / alfa[0];

  for (k = 1; k < lDataNum; k++) {
    Y[k] = (fArrB[k] - a[k] * Y[k - 1]) / alfa[k];
  }

  // 方程Ux = y解x
  fArrX[lDataNum - 1] = Y[lDataNum - 1];
  for (k = lDataNum - 2; k >= 0; k--) {
    fArrX[k] = Y[k] - beta[k] * fArrX[k + 1];
  }

  POINTER_FREE(a);
  POINTER_FREE(b);
  POINTER_FREE(c);
  POINTER_FREE(alfa);
  POINTER_FREE(beta);
  POINTER_FREE(Y);

  return true;
}

// 参数：
//	lDataNum：数据个数
//	fArrR：反应幅度数据数组
//	fArrC：浓度数据数组
//	fk：返回各个区间定标参数R
//	fb：返回各个区间定标参数A
// 返回：能正常计算：true；否则：false
bool GetReferParasVal_MultiLine(int lDataNum, double *fArrR, double *fArrC,
                                double *fk, double *fb) {
  if (lDataNum < 2 || fArrR == NULL || fArrC == NULL || fk == NULL ||
      fb == NULL) {
    return false;
  }

  for (int i = 0; i < lDataNum - 1; i++) {
    fk[i] = fabs(fArrC[i] - fArrC[i + 1]) > DBL_EPSILON
                ? (fArrR[i] - fArrR[i + 1]) / (fArrC[i] - fArrC[i + 1])
                : 0;
    fb[i] = fArrR[i] - fk[i] * fArrC[i];
  }

  return true;
}
