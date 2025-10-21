#ifndef ALG_SCALE_H
#define ALG_SCALE_H

#include "BaseType.h"

//************************************************************//
// 算法版本号
//************************************************************//
bool GetAlgVersion(char *version, int versionlen);

//************************************************************//
// 主曲线定标
//************************************************************//
bool mainlinefit(double *para, double *x, double *y, int n);

// logit-4P，R0不参与迭代更新版本
bool mainlinefit4p(double *para, double *x, double *y, int n);

// logit-4P，R0参与迭代更新版本
bool mainlinefit4pPart2(double *para, double *x, double *y, int n);

// logit-5P，R0不参与迭代更新版本
bool mainlinefit5p(double *para, double *x, double *y, int n);

// logit-5P，R0参与迭代更新版本
bool mainlinefit5pPart2(double *para, double *x, double *y, int n);

// 曲线初始值
bool intpara(double *para, double *x, double *y, int n);

bool intpara2(double *para, double *x, double *y, int n);

bool intpara4p(double *para, double *x, double *y, int n);

bool intpara4p2(double *para, double *x, double *y, int n);

bool intpara4p3(double *para, double *x, double *y, int n);

bool intpara5p(double *para, double *x, double *y, int n);
//************************************************************//
// 主曲校准
//************************************************************//
bool mainlinecal(double *para, double *x1, double *y1, int m, double *x2,
                 double *y2, int n, ALG_TYPE alg_type);

// 校准预处理
bool peparecal(double *para, double *x1, double *y1, int m, double *x2,
               double *y2, int n, ALG_TYPE alg_type);

// 获取校准点（单曲线）
bool oneGetRecedPoint(PARA Para, ALG_TYPE alg_type, stPOINT *mainPoint,
                      stPOINT *recPoint, stPOINT *recedMainPoint);

// 获取校准点（两段曲线）
bool twoGetRecedPoint(PARA Para1, PARA Para2, ALG_TYPE alg_type,
                      int CommanPoint, stPOINT *mainPoint, stPOINT *recPoint,
                      stPOINT *recedMainPoint);

/************************************************************
 * fit_y:	   校准点x，反算原主曲线y
 * given4Cal_x：校准点x
 * given4Cal_y：校准点y
 * given4Cal_n：校准点数量
 * corIn_x:     原定标点x
 * corIn_y：    原定标点y
 * corIn_n:     原定标点数量
 * corOut_y:	   新定标点y（输出量）
 ************************************************************/
bool RecMainCurvePointOne(double *fit_y, double *given4Cal_x,
                          double *given4Cal_y, int given4Cal_n, double *corIn_x,
                          double *corIn_y, int corIn_n, double *corOut_y);

bool RecMainCurvePointTwo(double *fit_y, double *given4Cal_x,
                          double *given4Cal_y, int given4Cal_n, double *corIn_x,
                          double *corIn_y, int corIn_n, double *corOut_y);

bool RecMainCurvePointMulti(double *fit_y, double *given4Cal_x,
                            double *given4Cal_y, int given4Cal_n,
                            double *corIn_x, double *corIn_y, int corIn_n,
                            double *corOut_y);

//************************************************************//
// 浓度计算
//************************************************************//
// l4p-----------------------------------------------
bool calcons_l4p(double *para, double *x, double y);

bool calcons_l4p_WithLinit(double *para, double *x, double y, double xMin,
                           double xMax);

// 二分法l4p
double calcons_2ft_l4p(double *para, double y);

double calcons_2ft_l4p_WithLinit(double *para, double y, double xMin,
                                 double xMax);

// log4p-----------------------------------------------
bool calcons_log4p(double *para, double *x, double y);

bool calcons_log4p_WithLinit(double *para, double *x, double y, double xMin,
                             double xMax);

// 二分法log4p
double calcons_2ft_log4p(double *para, double y);

double calcons_2ft_log4p_WithLinit(double *para, double y, double xMin,
                                   double xMax);

// log5p-----------------------------------------------
bool calcons_log5p(double *para, double *x, double y);

bool calcons_log5p_WithLinit(double *para, double *x, double y, double xMin,
                             double xMax);

// 二分法log5p
double calcons_2ft_log5p(double *para, double y);

double calcons_2ft_log5p_WithLimit(double *para, double f, double xMin,
                                   double xMax);

// poly5p-----------------------------------------------
bool calcons_poly5p_WithLinit(double *para, double *x, double y, double xMin,
                              double xMax);

// poly-----------------------------------------------
bool calcons_poly_WithLinit(PARA para, double *x, double y, double xMin,
                            double xMax);
double calcons_2ft_poly_WithLimit(PARA para, double f, double xMin,
                                  double xMax);

// exp5p-----------------------------------------------
bool calcons_exp5p_WithLinit(double *para, double *x, double y, double xMin,
                             double xMax);

double calcons_2ft_exp5p_WithLimit(double *para, double f, double xMin,
                                   double xMax);

// 参数内包含最小浓度信息，不用传xMin
// spline-----------------------------------------------
bool calcons_spline_WithLinit(PARA Para, double *cons, double *nums, double *x,
                              double y, double xMax);

double calcons_2ft_spline_WithLimit(PARA Para, double *cons, double *nums,
                                    double f, double xMax);

// multiLine-----------------------------------------------
bool calcons_MultiLine_WithLinit(PARA Para, double *cons, double *nums,
                                 double *x, double y, double xMax);

double calcons_2ft_multiLine_WithLimit(PARA Para, double *cons, double *nums,
                                       double f, double xMax);
//************************************************************//
// 光子数估算
//************************************************************//
// l4p
bool calNums_l4p(double *para, double x, double *y);

// log4p
bool calNums_log4p(double *para, double x, double *y);

// log5p
bool calNums_log5p(double *para, double x, double *y);

// poly5p
bool calNums_poly5p(double *para, double x, double *y, double yMax);
// 已知浓度，二分法求幅度（poly5P特殊性）
double calnums_2ft_poly5p_WithLimit(double *para, double f, double yMax);

// poly
bool calNums_poly(PARA Para, double x, double *y, double yMax);

// exp5p
bool calNums_exp5p(double *para, double x, double *y);

// spline
bool calNums_spline(PARA Para, double *cons, double x, double *y);

bool calNums_multiLine(PARA Para, double *cons, double x, double *y);

// 批量计算反应幅度
bool calNums_Batch(PARA Para, stPOINT mainPoints, ALG_TYPE alg_type, double *x,
                   double *y, int n);

//************************************************************//
// 定标曲线方程
//************************************************************//
// line
double line(double *a, int m, double x);

// spline
double spline(double *a, int m, double x);

// MultiLine
double multiLine(double *a, int m, double x);

// log4p
double log4p_t(double *a, int m, double x); // 用于拟合R-R0

double log4p(double *a, int m, double x); // 真正log4p函数

// l4p
double l4p(double *a, int m, double x);

// log5P
double log5p_t(double *a, int m, double x); // 用于拟合R-R0

double log5p(double *a, int m, double x); // 真正log5p函数

// poly5P
double poly5p(double *a, int m, double x);

// poly
double poly(double *a, int m, double x);

// exp5P
double exp5p(double *a, int m, double x);

//************************************************************//
// 曲线拟合
//************************************************************//
bool linefit(double *a, const double *x, const double *y, int n);

bool nlinfit(double (*fun)(double *a, int m, double x), double *a, int m,
             double *x, double *y, int n);

// 计算Jacobian矩阵
bool Jacobian(double *jac, double (*fun)(double *a, int m, double x), double *a,
              int m, double *x, int n);

// 计算相对偏差rd
bool Reldev(double *rd, double (*fun)(double *a, int m, double x), double *a,
            int m, double *x, double *y, int n);

// Jacobian矩阵扩展
bool Jacobin_Plus(double *jac_p, double *jac, int m, int n, double l);

// 计算LM算法步长
bool Lmstep(double *step, double *jac, double *rd, int m, int n, double l);

void sort(double *x, double *y, int n);

//************************************************************//
// 多元非线性回归
//************************************************************//
// Exponential5p函数拟合
bool GetReferParasVal_Exponential5p(double *a, int m, double *fArrC,
                                    double *fArrR, int lDataNum);

// Polynomial5p函数拟合
bool GetReferParasVal_Polynomial5p(double *a, int m, double *fArrC,
                                   double *fArrR, int lDataNum);

// 多项式拟合
bool GetReferParasVal_Poly(double *a, int m, double *fArrC, double *fArrR,
                           int lDataNum);

// Spline函数拟合
bool GetReferParasVal_Spline(int lDataNum, double *fArrR, double *fArrC,
                             double *fR, double *fa, double *fb, double *fc);

// 分段线性函数
bool GetReferParasVal_MultiLine(int lDataNum, double *fArrR, double *fArrC,
                                double *fk, double *fb);

// 全主元主高斯消元
bool DoGausEquation(int lRabkNum, double *A, double *B, double *X);

//************************************************************//
// 辅助函数
//************************************************************//
// 求N阶均差
bool GetNDiffer(int lDataNum, double *fArrX, double *fArrY,
                int *fArrParaSuffixs, int lN, double *fRetResult);

bool isIncreOrDecre(int lDataNum, double *fArrData, bool nIncreaseFlag);

bool DoTriangleEquation(int lDataNum, double *fArrA, double *fArrB,
                        double *fArrX);

#endif