#include "CurveFitting.h"

#include <math.h>

#include <cstring>
#include <string>

#include "AlgUtil.h"
#include "Scale.h"

/*******************************************************************
// 函 数 名： CurveFitting
// 功    能： 单曲线定标
********************************************************************/
bool oneCurveFit(CCalInput *CalInput, CCalOutput *CalOutput) {
  if (CalInput == NULL || CalOutput == NULL ||
      CalInput->cal_mode == CALMODE_TWOCURVE) {
    return false;
  }

  bool flag = false;

  // 0、打印输入量
  // onePrintInput(CalInput, CalOutput);

  // 1、输入检查
  flag = oneCheckData(CalInput, CalOutput);
  if (!flag) {
    return false;
  }

  // 2、初始化
  flag = oneDataInit(CalInput, CalOutput);
  if (!flag) {
    return false;
  }

  // 3、定标（单曲线）
  flag = oneDataProcess(CalInput, CalOutput);
  if (!flag) {
    return false;
  }

  return flag;
}

bool oneCheckData(CCalInput *CalInput, CCalOutput *CalOutput) {
  if (CalInput->alg_type == ALGTYPE_LOG5P ||
      CalInput->alg_type == ALGTYPE_POLY5P ||
      CalInput->alg_type == ALGTYPE_EXP5P) {
    if (CalInput->main_point.len < 5) {
      return false;
    }
  }

  if (CalInput->alg_type == ALGTYPE_L4P ||
      CalInput->alg_type == ALGTYPE_LOG4P ||
      CalInput->alg_type == ALGTYPE_SPLINE) {
    if (CalInput->main_point.len < 4) {
      return false;
    }
  }

  if (CalInput->alg_type == ALGTYPE_MULTILINE) {
    if (CalInput->main_point.len < 2) {
      return false;
    }
  }
  if (CalInput->alg_type == ALGTYPE_POLY) {
    if (CalInput->main_point.len < CalInput->PolyLen) {
      return false;
    }
  }

  return true;
}

bool oneDataInit(CCalInput *CalInput, CCalOutput *CalOutput) {
  //输出数据，内存由算法模块分配
  //软件退出前，用户负责回收内存

  // 1、释放旧内存
  POINTER_FREE(CalOutput->OneCurveFeature.Para.para);
  CalOutput->OneCurveFeature.Para.len = 0;

  // 2、根据拟合算法不同，分配参数数组内存
  if (CalInput->alg_type == ALGTYPE_L4P) {
    CalOutput->OneCurveFeature.Para.para = new double[4];
    CalOutput->OneCurveFeature.Para.len = 4;

    if (CalOutput->OneCurveFeature.Para.para == NULL) {
      return false;
    }
  } else if (CalInput->alg_type == ALGTYPE_LOG4P) {
    CalOutput->OneCurveFeature.Para.para = new double[4];
    CalOutput->OneCurveFeature.Para.len = 4;

    if (CalOutput->OneCurveFeature.Para.para == NULL) {
      return false;
    }
  } else if (CalInput->alg_type == ALGTYPE_LOG5P ||
             CalInput->alg_type == ALGTYPE_POLY5P ||
             CalInput->alg_type == ALGTYPE_EXP5P) {
    CalOutput->OneCurveFeature.Para.para = new double[5];
    CalOutput->OneCurveFeature.Para.len = 5;

    if (CalOutput->OneCurveFeature.Para.para == NULL) {
      return false;
    }
  } else if (CalInput->alg_type == ALGTYPE_SPLINE) {
    int line_num = CalInput->main_point.len - 1;
    CalOutput->OneCurveFeature.Para.para = new double[5 * line_num];
    CalOutput->OneCurveFeature.Para.len = 5 * line_num;

    if (CalOutput->OneCurveFeature.Para.para == NULL) {
      return false;
    }
  } else if (CalInput->alg_type == ALGTYPE_MULTILINE) {
    int line_num = CalInput->main_point.len - 1;
    CalOutput->OneCurveFeature.Para.para = new double[3 * line_num];
    CalOutput->OneCurveFeature.Para.len = 3 * line_num;

    if (CalOutput->OneCurveFeature.Para.para == NULL) {
      return false;
    }
  } else if (CalInput->alg_type == ALGTYPE_POLY) {
    int PolyLen = CalInput->PolyLen;
    CalOutput->OneCurveFeature.Para.para = new double[PolyLen];
    CalOutput->OneCurveFeature.Para.len = PolyLen;

    if (CalOutput->OneCurveFeature.Para.para == NULL) {
      return false;
    }
  }

  return true;
}

bool oneDataProcess(CCalInput *CalInput, CCalOutput *CalOutput) {
  bool flag = false;

  flag = oneGetParaWithPoints(CalInput, CalOutput);
  if (!flag) {
    return false;
  }

  // 定标结果检查
  flag = oneCheckRst(CalInput, CalOutput);
  if (!flag) {
    return false;
  }

  return flag;
}

bool oneCheckRst(CCalInput *CalInput, CCalOutput *CalOutput) {
  if (CalInput->alg_type == ALGTYPE_MULTILINE ||
      CalInput->alg_type == ALGTYPE_POLY) {
    return true;
  }

  if (CalInput->alg_type == ALGTYPE_LOG4P) {
    //第一段
    double *para = CalOutput->OneCurveFeature.Para.para;
    int m = CalOutput->OneCurveFeature.Para.len;
    double *cons = CalInput->main_point.cons;
    double *nums = CalInput->main_point.nums;
    int n = CalInput->main_point.len;

    double *x, *y;
    int len_new;

    AddPoints(nums, cons, len_new, n, x, y);

    double *rd = new double[n];
    memset(rd, 0, sizeof(double) * n);

    Reldev(rd, log4p, para, m, x, y, n);

    int count_n = 0;
    bool is_OverHalf = false;
    for (int i = 0; i < n; i++) {
      double maxVal = y[n - 1] > y[0] ? y[n - 1] : y[0];
      if (fabs(rd[i]) > 0.1 * maxVal) {
        count_n++;
        if (fabs(rd[i]) > 0.5 * maxVal) {
          is_OverHalf = true;
        }
      }
    }

    //发散，重新拟合
    if (isnan(rd[0]) || count_n > 0.3 * n || is_OverHalf) {
      if (n + 1 > 4) {
        // 曲线参数赋初值
        intpara4p2(para, x, y, len_new);

        // 主曲线拟合
        nlinfit(log4p, para, 4, x, y, len_new);
      }
    }

    // 第二次
    Reldev(rd, log4p, para, m, x, y, n);

    count_n = 0;
    is_OverHalf = false;
    for (int i = 0; i < n; i++) {
      double maxVal = y[n - 1] > y[0] ? y[n - 1] : y[0];
      if (fabs(rd[i]) > 0.1 * maxVal) {
        count_n++;
        if (fabs(rd[i]) > 0.5 * maxVal) {
          is_OverHalf = true;
        }
      }
    }

    //发散，重新拟合
    if (isnan(rd[0]) || count_n > 0.3 * n || is_OverHalf) {
      if (n + 1 > 4) {
        // 曲线参数赋初值
        intpara4p(para, x, y, len_new);

        // 主曲线拟合
        nlinfit(log4p, para, 4, x, y, len_new);
      }
    }

    POINTER_FREE(rd);
    POINTER_FREE(x);
    POINTER_FREE(y);
  }

  double R0_Right_Delta_x = CalInput->main_point.cons[0] + 0.0001;
  double secPoint_y = CalInput->main_point.nums[1];
  double R0_Right_Delta_y;

  if (CalInput->alg_type == ALGTYPE_L4P) {
    calNums_l4p(CalOutput->OneCurveFeature.Para.para, R0_Right_Delta_x,
                &R0_Right_Delta_y);
  } else if (CalInput->alg_type == ALGTYPE_LOG4P) {
    calNums_log4p(CalOutput->OneCurveFeature.Para.para, R0_Right_Delta_x,
                  &R0_Right_Delta_y);
  } else if (CalInput->alg_type == ALGTYPE_LOG5P) {
    calNums_log5p(CalOutput->OneCurveFeature.Para.para, R0_Right_Delta_x,
                  &R0_Right_Delta_y);
  } else if (CalInput->alg_type == ALGTYPE_POLY5P) {
    calNums_poly5p(CalOutput->OneCurveFeature.Para.para, R0_Right_Delta_x,
                   &R0_Right_Delta_y,
                   CalInput->main_point.nums[CalInput->main_point.len - 1]);
  } else if (CalInput->alg_type == ALGTYPE_EXP5P) {
    calNums_exp5p(CalOutput->OneCurveFeature.Para.para, R0_Right_Delta_x,
                  &R0_Right_Delta_y);
  } else if (CalInput->alg_type == ALGTYPE_SPLINE) {
    calNums_spline(CalOutput->OneCurveFeature.Para, CalInput->main_point.cons,
                   R0_Right_Delta_x, &R0_Right_Delta_y);
  }

  int inc = (CalInput->main_point.nums[1] - CalInput->main_point.nums[0]) *
                        (CalInput->main_point.cons[1] -
                         CalInput->main_point.cons[0]) >
                    0
                ? 1
                : -1;
  if ((secPoint_y - R0_Right_Delta_y) * inc > 0.000001) {
    return true;
  }

  // 人为增加定标点（virtual_Point_x，virtual_Point_y）
  double virtual_Point_x = R0_Right_Delta_x;
  double slop_k =
      (CalInput->main_point.nums[1] - CalInput->main_point.nums[0]) /
      CalInput->main_point.cons[1];
  double virtual_Point_y =
      CalInput->main_point.nums[0] + slop_k * R0_Right_Delta_x;

  // 开辟临时内存，不涉及外围已分配内存的清理，仅修改CalOutPut的para值
  double *xcon = new double[CalInput->main_point.len + 1];
  double *ynum = new double[CalInput->main_point.len + 1];
  double *xconTmp, *ynumTmp;

  if (xcon == NULL || ynum == NULL) {
    return false;
  }

  // 构造新的定标点
  xcon[0] = CalInput->main_point.cons[0];
  ynum[0] = CalInput->main_point.nums[0];

  xcon[1] = virtual_Point_x;
  ynum[1] = virtual_Point_y;

  for (int i = 2; i < CalInput->main_point.len + 1; i++) {
    xcon[i] = CalInput->main_point.cons[i - 1];
    ynum[i] = CalInput->main_point.nums[i - 1];
  }

  // 暂存CalInput的定标点
  xconTmp = CalInput->main_point.cons;
  ynumTmp = CalInput->main_point.nums;

  // 替换CalInput的定标点
  CalInput->main_point.cons = xcon;
  CalInput->main_point.nums = ynum;
  CalInput->main_point.len = CalInput->main_point.len + 1;

  //利用新定标点，重新计算参数
  bool flag = oneGetParaWithPoints(CalInput, CalOutput);
  if (!flag) {
    return false;
  }

  // 获取原定标点
  CalInput->main_point.cons = xconTmp;
  CalInput->main_point.nums = ynumTmp;
  CalInput->main_point.len = CalInput->main_point.len - 1;

  // 释放临时内存
  POINTER_FREE(xcon);
  POINTER_FREE(ynum);

  return true;
}

bool oneGetParaWithPoints(CCalInput *CalInput, CCalOutput *CalOutput) {
  bool flag = false;

  if (CalInput->alg_type == ALGTYPE_L4P ||
      CalInput->alg_type == ALGTYPE_LOG4P ||
      CalInput->alg_type == ALGTYPE_LOG5P) {
    double *cons = CalInput->main_point.cons;
    double *nums = CalInput->main_point.nums;
    int len = CalInput->main_point.len;

    double *x, *y;
    int len_new;

    AddPoints(nums, cons, len_new, len, x, y);

    if (CalInput->alg_type == ALGTYPE_L4P) {
      flag = mainlinefit(CalOutput->OneCurveFeature.Para.para, x, y, len_new);

      if (!flag) {
        return false;
      }
    } else if (CalInput->alg_type == ALGTYPE_LOG4P) {
      flag = mainlinefit4p(CalOutput->OneCurveFeature.Para.para, x, y, len_new);

      if (!flag) {
        return false;
      }
    } else if (CalInput->alg_type == ALGTYPE_LOG5P) {
      flag = mainlinefit5p(CalOutput->OneCurveFeature.Para.para, x, y, len_new);

      if (!flag) {
        return false;
      }
    }

    POINTER_FREE(x);
    POINTER_FREE(y);
  }

  if (CalInput->alg_type == ALGTYPE_POLY5P) {
    // 1 创建临时参数内存
    double *para = new double[5];
    if (para == NULL) {
      return false;
    }

    // 2 计算参数
    flag = GetReferParasVal_Polynomial5p(para, 4, CalInput->main_point.cons,
                                         CalInput->main_point.nums,
                                         CalInput->main_point.len);

    if (!flag) {
      return false;
    }

    // 3 参数赋值、临时内存释放
    // exp( a[0]*pow(x-a[4],3.0) + a[1]*pow(x-a[4],2.0) + a[2]*pow(x-a[4],1.0) +
    // a[3] )
    CalOutput->OneCurveFeature.Para.para[0] = para[3];  // 三次项
    CalOutput->OneCurveFeature.Para.para[1] = para[2];  // 二次项
    CalOutput->OneCurveFeature.Para.para[2] = para[1];  // 一次项
    CalOutput->OneCurveFeature.Para.para[3] = para[0];  // 常数项
    CalOutput->OneCurveFeature.Para.para[4] = para[4];  // 参考幅度

    POINTER_FREE(para);
  } else if (CalInput->alg_type == ALGTYPE_EXP5P) {
    // 1 创建临时参数内存
    double *para = new double[5];
    if (para == NULL) {
      return false;
    }

    // 2 计算参数
    flag = GetReferParasVal_Exponential5p(para, 4, CalInput->main_point.cons,
                                          CalInput->main_point.nums,
                                          CalInput->main_point.len);

    if (!flag) {
      return false;
    }

    // 3 参数赋值、临时内存释放
    // a[4] + a[0]*exp(a[1]*pow(log(x),1.0) + a[2]*pow(log(x),2.0) +
    // a[3]*pow(log(x),3.0))
    CalOutput->OneCurveFeature.Para.para[0] = para[0];  // K值
    CalOutput->OneCurveFeature.Para.para[1] = para[1];  // 一次项
    CalOutput->OneCurveFeature.Para.para[2] = para[2];  // 二次项
    CalOutput->OneCurveFeature.Para.para[3] = para[3];  // 三次项
    CalOutput->OneCurveFeature.Para.para[4] = para[4];  // 参考幅度

    POINTER_FREE(para);
  } else if (CalInput->alg_type == ALGTYPE_SPLINE) {
    // 1 创建临时参数内存
    int line_num = CalInput->main_point.len - 1;
    double *fR = new double[line_num];
    double *fa = new double[line_num];
    double *fb = new double[line_num];
    double *fc = new double[line_num];

    if (fR == NULL || fa == NULL || fb == NULL || fc == NULL) {
      return false;
    }

    // 2 计算参数
    flag = GetReferParasVal_Spline(CalInput->main_point.len,
                                   CalInput->main_point.nums,
                                   CalInput->main_point.cons, fR, fa, fb, fc);

    if (!flag) {
      return false;
    }

    // 3 参数赋值、临时内存释放
    // a[0]*pow(x-a[4],3.0) + a[1]*pow(x-a[4],2.0) + a[2]*pow(x-a[4],1.0) + a[3]

    for (int i = 0; i < CalInput->main_point.len - 1; i++) {
      CalOutput->OneCurveFeature.Para.para[5 * i + 0] = fc[i];  // 三次项
      CalOutput->OneCurveFeature.Para.para[5 * i + 1] = fb[i];  // 二次项
      CalOutput->OneCurveFeature.Para.para[5 * i + 2] = fa[i];  // 一次项
      CalOutput->OneCurveFeature.Para.para[5 * i + 3] = fR[i];  // 常数项
      CalOutput->OneCurveFeature.Para.para[5 * i + 4] =
          CalInput->main_point.cons[i];  // 段浓度下限
    }

    POINTER_FREE(fR);
    POINTER_FREE(fa);
    POINTER_FREE(fb);
    POINTER_FREE(fc);
  } else if (CalInput->alg_type == ALGTYPE_MULTILINE) {
    // 1 创建临时参数内存
    int line_num = CalInput->main_point.len - 1;
    double *fk = new double[line_num];
    double *fb = new double[line_num];

    if (fk == NULL || fb == NULL) {
      return false;
    }

    // 2 计算参数
    flag = GetReferParasVal_MultiLine(CalInput->main_point.len,
                                      CalInput->main_point.nums,
                                      CalInput->main_point.cons, fk, fb);

    if (!flag) {
      return false;
    }

    // 3 参数赋值、临时内存释放
    for (int i = 0; i < CalInput->main_point.len - 1; i++) {
      CalOutput->OneCurveFeature.Para.para[3 * i + 0] = fk[i];  // 一次项
      CalOutput->OneCurveFeature.Para.para[3 * i + 1] = fb[i];  // 常数次项
      CalOutput->OneCurveFeature.Para.para[3 * i + 2] =
          CalInput->main_point.cons[i];  // 段浓度下限
    }

    POINTER_FREE(fk);
    POINTER_FREE(fb);
  } else if (CalInput->alg_type == ALGTYPE_POLY) {
    // 1 创建临时参数内存
    int paraLen = CalInput->PolyLen;
    double *para = new double[paraLen];
    if (para == NULL) {
      return false;
    }

    // 2 计算参数
    flag = GetReferParasVal_Poly(para, paraLen, CalInput->main_point.cons,
                                 CalInput->main_point.nums,
                                 CalInput->main_point.len);

    if (!flag) {
      return false;
    }

    // 3 参数赋值、临时内存释放
    for (int i = 0; i < paraLen; i++) {
      CalOutput->OneCurveFeature.Para.para[i] = para[i];
    }

    POINTER_FREE(para);
  }

  return flag;
}

bool onePrintInput(CCalInput *CalInput, CCalOutput *CalOutput) {
  alg_printf(
      "**********************	Print OneFit Input	Start	"
      "********************\n");
  std::string str;
  // 1、拟合函数类型
  if (CalInput->alg_type == ALGTYPE_L4P) {
    str = "ALGTYPE_L4P";
  } else if (CalInput->alg_type == ALGTYPE_LOG4P) {
    str = "ALGTYPE_LOG4P";
  } else if (CalInput->alg_type == ALGTYPE_LOG5P) {
    str = "ALGTYPE_LOG5P";
  } else if (CalInput->alg_type == ALGTYPE_POLY5P) {
    str = "ALGTYPE_POLY5P";
  } else if (CalInput->alg_type == ALGTYPE_EXP5P) {
    str = "ALGTYPE_EXP5P";
  } else if (CalInput->alg_type == ALGTYPE_SPLINE) {
    str = "ALGTYPE_SPLINE";
  } else if (CalInput->alg_type == ALGTYPE_MULTILINE) {
    str = "ALGTYPE_MULTILINE";
  } else if (CalInput->alg_type == ALGTYPE_POLY) {
    str = "ALGTYPE_POLY";
  }
  alg_printf("alg_type = %s\n", str.c_str());

  // 2、是否分段
  if (CalInput->cal_mode == CALMODE_ONECURVE) {
    str = "CALMODE_ONECURVE";
  } else if (CalInput->cal_mode == CALMODE_TWOCURVE) {
    str = "CALMODE_TWOCURVE";
  } else if (CalInput->cal_mode == CALMODE_ONE_TWO) {
    str = "CALMODE_ONE_TWO";
  }
  alg_printf("cal_mode = %s\n", str.c_str());

  // 分段点
  alg_printf("CommanPoint = %d PolyLen =%d\n", CalInput->CommanPoint,
             CalInput->PolyLen);

  alg_printf("main_Points:\n");
  for (int i = 0; i < CalInput->main_point.len; i++) {
    alg_printf("%f	%f\n", CalInput->main_point.cons[i],
               CalInput->main_point.nums[i]);
  }
  alg_printf(
      "**********************	Print OneFit Input	End	"
      "********************\n");

  return true;
}