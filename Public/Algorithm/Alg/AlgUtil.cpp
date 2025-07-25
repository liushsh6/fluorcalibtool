#include "AlgUtil.h"

#include <cfloat>
#include <cmath>

void AddPoints(double* nums, double* cons, int& len_new, int len, double*& x,
               double*& y) {
  if ((nums[1] - nums[0]) * (cons[1] - cons[0]) < 0) {
    // 1、长度计算
    len_new = len + 1.0 * len / 5 + 1;

    x = new double[len_new];
    y = new double[len_new];

    // 2、扩增
    // 2.1 直线参数计算
    double k =
        fabs(cons[len - 1] - cons[len - 2]) > DBL_EPSILON
            ? (nums[len - 1] - nums[len - 2]) / (cons[len - 1] - cons[len - 2])
            : -1;
    double b = nums[len - 1] - k * cons[len - 1];

    // 2.2 点扩增
    double delx = 0.01;
    for (int i = 0; i < len_new; i++) {
      if (i < len) {
        x[i] = cons[i];
        y[i] = nums[i];
      } else {
        x[i] = x[len - 1] * (1 + delx);
        y[i] = k * x[i] + b;
        delx = delx + 0.01;
      }
    }
  } else {
    len_new = len;

    x = new double[len_new];
    y = new double[len_new];

    for (int i = 0; i < len_new; i++) {
      x[i] = cons[i];
      y[i] = nums[i];
    }
  }
}
