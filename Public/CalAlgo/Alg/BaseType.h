#ifndef ALG_BASETYPE_H
#define ALG_BASETYPE_H

/********************************************************************/
// 算法信息定义
/********************************************************************/

//为保证算法模块结构，输入量由用户分配管理
//输出量由算法模块分配，由用户进行回收。

// 算法类型
enum ALG_TYPE {
  ALGTYPE_L4P = 0,        // l4p函数拟合算法
  ALGTYPE_LOG4P = 1,      // log4p函数拟合算法
  ALGTYPE_LOG5P = 2,      // log5p函数拟合算法
  ALGTYPE_POLY5P = 3,     // poly5p函数拟合算法
  ALGTYPE_EXP5P = 4,      // exp5p函数拟合算法
  ALGTYPE_SPLINE = 5,     // spline函数拟合算法
  ALGTYPE_MULTILINE = 6,  //分段线性函数拟合算法
  ALGTYPE_POLY = 7,       //多项式拟合算法
  ALGTYPE_MAX = 8,
};

enum MODE_CAL {
  CALMODE_ONECURVE = 0,  //单条曲线定标
  CALMODE_TWOCURVE = 1,  //两条曲线定标
  CALMODE_ONE_TWO = 2,   //两种定标方式
};

enum MODE_REC {
  RECMODE_ONECURVE = 0,  //单条曲线校准
  RECMODE_TWOCURVE = 1,  //两条曲线校准
  RECMODE_ONE_TWO = 2,   //两种校准方式
};

struct stPOINT {
  double *cons;  // 浓度
  double *nums;  // 反应幅度
  int len;       // 点个数
};

struct PARA {
  double *para;
  int len;
};

class CCalInput {
 public:
  MODE_CAL cal_mode;  // 定标模式，单曲线，两曲线
  ALG_TYPE alg_type;  // 算法类型
  stPOINT
      main_point;  // 提供的主曲线点（对于log5P单曲线至少为5个点，分段曲线至少为CommanPoint+4个点）
  int CommanPoint;  // 设定的公共点位置（从1开始算，不是从0开始；对于log5P最小值为5，保证第一段曲线至少有5个拟合点）
  int PolyLen;  // 多项式式拟合的参数长度。线性拟合PolyLen为2，二次拟合PolyLen为3，三次拟合PolyLen为4；（非多项式拟合算法，可以忽略）
};

struct stOneCurveFeature {
  PARA Para;  // 单曲线定标输出：曲线拟合参数
};

struct stTwoCurveFeature {
  PARA Para1;  // 两曲线定标输出：第一段曲线拟合参数
  PARA Para2;  // 两曲线定标输出：第二段曲线拟合参数
  stPOINT mainpoint_part1;  // 第一段曲线的主曲线点
  stPOINT mainpoint_part2;  // 第一段曲线的主曲线点
};

class CCalOutput {
 public:
  stOneCurveFeature OneCurveFeature;
  stTwoCurveFeature TwoCurveFeature;
};

struct stOneCurveRecFeature {
  PARA Para_Reced;  // 校准后的拟合参数（单曲线）

  stPOINT rec_fit;          // 校准点在曲线上的拟合值
  stPOINT reced_mainpoint;  // 校准之后的主曲线点
};

struct stTwoCurveRecFeature {
  PARA Para_Reced_Part1;  // 校准后的拟合参数1（两曲线）
  PARA Para_Reced_Part2;  // 校准后的拟合参数2（两曲线）

  stPOINT rec_fit;          // 校准点在曲线上的拟合值
  stPOINT reced_mainpoint;  // 校准之后的主曲线点

  stPOINT mainpoint_reced_part1;  // 第一段校准曲线的主曲线点
  stPOINT mainpoint_reced_part2;  // 第二段校准曲线的主曲线点
};

class CRecInput {
 public:
  MODE_REC rec_mode;      // 校准模式，单曲线，两曲线
  ALG_TYPE alg_type;      // 算法类型（拟合函数）
  int CommanPoint;        // 公共点位置
  stPOINT mainpoint_org;  // 校准前，主曲线点
  stPOINT rec_point;      // 提供的校准点（可以是1、2、3个点)
  PARA para_org;          // 校准前，主曲线参数（单曲线）
  PARA para_org_part1;    // 校准前，主曲线参数1（两曲线）
  PARA para_org_part2;    // 校准前，主曲线参数2（两曲线）
  int PolyLen;  // 多项式式拟合的参数长度。线性拟合PolyLen为2，二次拟合PolyLen为3，三次拟合PolyLen为4；（非多项式拟合算法，可以忽略）
};

class CRecOutput {
 public:
  stOneCurveRecFeature OneRecCurveFeature;
  stTwoCurveRecFeature TwoRecCurveFeature;
};

#endif