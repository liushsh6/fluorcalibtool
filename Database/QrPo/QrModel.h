#ifndef QRMODEL_H
#define QRMODEL_H

#include <stddef.h>
#include <stdint.h>

#include "../Base/PoDef.h"
#include "Algorithm/Fitting/Interface/FittingEnumDef.h"
#include "Common/GlobalEnum.h"

// #ifdef __cplusplus
// extern "C" {
// #endif

struct QrSample {
  SampType m_sampType; /** 样本类别 **/

  calib::FiitingAlgo m_calibMethon; /** 定标方法 **/

  uint8_t m_paraLen;
  double m_paraList[5]; /** 定标参数 **/
};

struct QrRange {
  double m_minValue; /** 最小值 **/
  double m_maxValue; /** 最大值 **/
  char m_label[20];  /** 标签 **/
};

struct QrItem {
  char m_name[20];          /** 项目名称 **/
  char m_unit[20];          /** 单位 **/
  uint32_t m_decimal;       /** 小数位数 **/
  CalculateType m_calcType; /** 幅值计算类型 **/

  uint8_t m_rangeLen;
  QrRange m_rangList[6]; /** 范围标准 1->n **/

  uint8_t m_sampLen;
  QrSample m_sampList[3]; /** 样本数据 1->n **/
};

struct QrPeak {
  uint16_t m_startPos; /** 起始位 **/
  uint16_t m_endPos;   /** 结束位 **/
  uint16_t m_number;   /** 取值数量 **/
};

struct QrModel {
  DeviceType m_deviceType; /** 适用机型 **/

  char m_batchNumber[20];  /** 批次号 **/
  uint32_t m_serialNumber; /** 试剂序列 **/
  int m_expiration;        /** 过期时间 **/

  char m_code[20]; /** 项目代号 **/
  char m_name[20]; /** 项目名称 **/

  uint32_t m_collectCount; /** 采集个数 **/

  uint8_t m_isRemoveBase; /** 是否去除本底 **/
  uint32_t m_hatchTime;   /** 孵育时间 **/
  PeakAlgor m_peakAlgor;  /** 峰值算法 **/

  uint8_t m_peakLen;
  QrPeak m_peakList[4]; /** 峰值列表 1->n **/

  uint8_t m_itemLen;
  QrItem m_itemList[3]; /** 项目数据 1->n **/
};

char* serializeQrModel(const struct QrModel* model);
int deserializeQrModel(const char* str, struct QrModel* model);

// #ifdef __cplusplus
// }
// #endif

#endif  // QRMODEL_H
