#include "QrModel.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define strtok_r(str, delim, saveptr) strtok_s((str), (delim), (saveptr))
#endif

// 序列化函数
char *serializeQrModel(const struct QrModel *model) {
  // 计算所需缓冲区大小
  size_t size = 1024;  // 基础大小
  char *buffer = (char *)malloc(size);
  if (!buffer) return NULL;

  // 主结构序列化
  int pos = snprintf(buffer, size, "%X|%s|%X|%X|%s|%s|%X|%X|%X|%X",
                     model->m_deviceType, model->m_batchNumber,
                     model->m_serialNumber, model->m_expiration, model->m_code,
                     model->m_name, model->m_isRemoveBase, model->m_peakAlgor,
                     model->m_hatchTime, model->m_collectCount);

  // 峰值列表序列化
  pos += snprintf(buffer + pos, size - pos, "|");
  for (int i = 0; i < model->m_peakLen; i++) {
    pos += snprintf(
        buffer + pos, size - pos, "%X;%X;%X,", model->m_peakList[i].m_startPos,
        model->m_peakList[i].m_endPos, model->m_peakList[i].m_number);
  }
  if (model->m_peakLen > 0) pos--;  // 移除末尾逗号

  // 项目列表序列化
  pos += snprintf(buffer + pos, size - pos, "|");
  for (int i = 0; i < model->m_itemLen; i++) {
    const struct QrItem *item = &model->m_itemList[i];
    pos += snprintf(buffer + pos, size - pos, "%s;%s;%X;%X;", item->m_name,
                    item->m_unit, item->m_decimal, item->m_calcType);

    // 区间范围序列化
    for (int j = 0; j < item->m_rangeLen; j++) {
      pos += snprintf(buffer + pos, size - pos, "%.*f^%.*f^%s&",
                      item->m_decimal,                 // 小数点位数
                      item->m_rangList[j].m_minValue,  // 最小值
                      item->m_decimal,                 // 小数点位数
                      item->m_rangList[j].m_maxValue,  // 最大值
                      item->m_rangList[j].m_label);    // 标签
    }
    if (item->m_rangeLen > 0) pos--;  // 移除末尾&
    pos += snprintf(buffer + pos, size - pos, ";");

    // 样本列表序列化
    for (int j = 0; j < item->m_sampLen; j++) {
      const struct QrSample *samp = &item->m_sampList[j];
      pos += snprintf(buffer + pos, size - pos, "%X^%X^", samp->m_sampType,
                      samp->m_calibMethon);
      for (int k = 0; k < samp->m_paraLen; k++) {
        pos += snprintf(buffer + pos, size - pos, "%.6f#", samp->m_paraList[k]);
      }
      pos--;  // 移除末尾#
      pos += snprintf(buffer + pos, size - pos, "&");
    }
    if (item->m_sampLen > 0) pos--;  // 移除末尾&
    pos += snprintf(buffer + pos, size - pos, ",");
  }
  // if (model->m_itemLen > 0) pos--;  // 移除末尾逗号
  buffer[pos - 1] = '\0';

  return buffer;
}

// 反序列化函数
int deserializeQrModel(const char *str, QrModel *model) {
  if (!str || !model) return -1;

  char *buf = strdup(str);
  if (!buf) return -2;

  char *saveptr1, *saveptr2;
  char *token;
  int idx;

  // 1. 拆分为三部分：基础字段 8 段 + 峰值串 + 项目串
  char *parts[10] = {0};
  idx = 0;
  token = strtok_r(buf, "|", &saveptr1);
  while (token && idx < 10) {
    parts[idx++] = token;
    token = strtok_r(NULL, "|", &saveptr1);
  }
  if (idx < 10) {
    free(buf);
    return -3;
  }

  // 2. 解析前 8 段基础字段
  model->m_deviceType = (DeviceType)strtoul(parts[0], NULL, 16);
  strncpy(model->m_batchNumber, parts[1], sizeof(model->m_batchNumber) - 1);
  model->m_batchNumber[sizeof(model->m_batchNumber) - 1] = '\0';
  model->m_serialNumber = (uint32_t)strtoul(parts[2], NULL, 16);
  model->m_expiration = (int)strtoul(parts[3], NULL, 16);
  strncpy(model->m_code, parts[4], sizeof(model->m_code) - 1);
  model->m_code[sizeof(model->m_code) - 1] = '\0';
  strncpy(model->m_name, parts[5], sizeof(model->m_name) - 1);
  model->m_name[sizeof(model->m_name) - 1] = '\0';
  model->m_isRemoveBase = (uint8_t)strtoul(parts[6], NULL, 16);
  model->m_peakAlgor = (PeakAlgor)strtoul(parts[7], NULL, 16);

  // 3. 解析峰值列表 parts[8]
  model->m_peakLen = 0;
  if (*parts[8]) {
    char *p = strtok_r(parts[8], ",", &saveptr1);
    while (p && model->m_peakLen < 4) {
      char *s_str = strtok_r(p, ";", &saveptr2);
      char *e_str = strtok_r(NULL, ";", &saveptr2);
      char *n_str = strtok_r(NULL, ";", &saveptr2);
      if (s_str && e_str && n_str) {  // Check all parts exist
        uint16_t s = (uint16_t)strtoul(s_str, NULL, 16);
        uint16_t e = (uint16_t)strtoul(e_str, NULL, 16);
        uint16_t n = (uint16_t)strtoul(n_str, NULL, 16);

        struct QrPeak peak = {s, e, n};
        model->m_peakList[model->m_peakLen++] = peak;
      }
      p = strtok_r(NULL, ",", &saveptr1);
    }
  }

  // 4. 解析项目列表 parts[9]
  model->m_itemLen = 0;
  if (*parts[9]) {
    char *itemStr = strtok_r(parts[9], ",", &saveptr1);
    while (itemStr && model->m_itemLen < 3) {
      struct QrItem *it = &model->m_itemList[model->m_itemLen];
      char *fld[6] = {0};
      int j = 0;
      char *q = strtok_r(itemStr, ";", &saveptr2);
      while (q && j < 6) {
        fld[j++] = q;
        q = strtok_r(NULL, ";", &saveptr2);
      }
      if (j < 6) {
        free(buf);
        return -4;
      }

      // 基本属性
      strncpy(it->m_name, fld[0], sizeof(it->m_name) - 1);
      it->m_name[sizeof(it->m_name) - 1] = '\0';
      strncpy(it->m_unit, fld[1], sizeof(it->m_unit) - 1);
      it->m_unit[sizeof(it->m_unit) - 1] = '\0';
      it->m_decimal = (quint32)strtoul(fld[2], NULL, 16);
      it->m_calcType = (CalculateType)strtoul(fld[3], NULL, 16);

      // 解析范围列表
      it->m_rangeLen = 0;
      it->m_rangeLen = 0;
      if (*fld[4]) {
        char *range_saveptr;
        char *range_token = strtok_r(fld[4], "&", &range_saveptr);
        while (range_token && it->m_rangeLen < 6) {
          char *inner_saveptr;
          char *r0 = strtok_r(range_token, "^", &inner_saveptr);
          char *r1 = strtok_r(NULL, "^", &inner_saveptr);
          char *r2 = strtok_r(NULL, "^", &inner_saveptr);

          if (r0 && r1 && r2) {
            it->m_rangList[it->m_rangeLen].m_minValue = atof(r0);
            it->m_rangList[it->m_rangeLen].m_maxValue = atof(r1);
            strncpy(it->m_rangList[it->m_rangeLen].m_label, r2,
                    sizeof(it->m_rangList[0].m_label) - 1);
            it->m_rangList[it->m_rangeLen]
                .m_label[sizeof(it->m_rangList[0].m_label) - 1] = '\0';
            it->m_rangeLen++;
          }
          range_token = strtok_r(NULL, "&", &range_saveptr);
        }
      }

      // 解析样本列表
      it->m_sampLen = 0;
      if (*fld[5]) {
        char *samp_saveptr;
        char *samp_token = strtok_r(fld[5], "&", &samp_saveptr);
        while (samp_token && it->m_sampLen < 3) {
          char *inner_saveptr;
          char *s0 = strtok_r(samp_token, "^", &inner_saveptr);
          char *s1 = strtok_r(NULL, "^", &inner_saveptr);
          char *s2 = strtok_r(NULL, "^", &inner_saveptr);

          if (s0 && s1 && s2) {
            struct QrSample samp;
            samp.m_sampType = (SampType)strtoul(s0, NULL, 16);
            samp.m_calibMethon = (calib::FiitingAlgo)strtoul(s1, NULL, 16);
            samp.m_paraLen = 0;

            // 单独解析参数列表
            char *param_saveptr;
            char *param_token = strtok_r(s2, "#", &param_saveptr);
            while (param_token && samp.m_paraLen < 5) {
              samp.m_paraList[samp.m_paraLen++] = atof(param_token);
              param_token = strtok_r(NULL, "#", &param_saveptr);
            }

            it->m_sampList[it->m_sampLen++] = samp;
          }
          samp_token = strtok_r(NULL, "&", &samp_saveptr);
        }
      }

      model->m_itemLen++;
      itemStr = strtok_r(NULL, ",", &saveptr1);
    }
  }

  free(buf);

  return 0;
}
