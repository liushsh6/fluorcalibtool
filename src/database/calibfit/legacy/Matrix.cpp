#include "Matrix.h"

#include <float.h>
#include <math.h>

#include <cstring>

#include "AlgUtil.h"

// 矩阵转置-----------------------------------------
// row/col为mat_s行列
bool matrix_t(double *mat_r, double *mat_s, int row, int col) {
  if (mat_r == NULL || mat_s == NULL) {
    return false;
  }

  for (int i = 0; i < row; i++) {
    for (int j = 0; j < col; j++) {
      mat_r[j * row + i] = mat_s[i * col + j];
    }
  }

  return true;
}

// 矩阵加减法-----------------------------------------
void matrix_a(double *mat_r, const double *mat_s1, const double *mat_s2,
              int row, int col, int flag) {
  // int m = 0;
  // int n = 0;

  // for (m=0; m<row; m++)
  //{
  //	for(n=0; n<col; n++)
  //	{
  //		matrix_r[m][n] = matrix_s1[m][n] + (flag > 0) ? matrix_s2[m][n]
  //: -matrix_s2[m][n];
  //	}
  //}
}

// 矩阵乘法------------------------------------------
bool matrix_m(double *mat_r, double *mat_s1, double *mat_s2, int row, int col,
              int mid) {
  if (mat_r == NULL || mat_s1 == NULL || mat_s2 == NULL) {
    return false;
  }

  int m = 0;
  int n = 0;
  int k = 0;

  double stmp = 0.0;

  for (m = 0; m < row; m++) {
    for (n = 0; n < col; n++) {
      stmp = 0.0;

      for (k = 0; k < mid; k++) {
        stmp += mat_s1[m * mid + k] * mat_s2[k * col + n];
      }

      mat_r[m * col + n] = stmp;
    }
  }

  return true;
}

// 矩阵求逆------------------------------------------
bool matrix_inv(double *mat_r, double *mat_s, int n) {
  if (mat_r == NULL || mat_s == NULL) {
    return false;
  }

  bool flag = false;

  // lu分解
  double *mat_l = new double[n * n];
  double *mat_u = new double[n * n];

  memset(mat_l, 0, sizeof(double) * n * n);
  memset(mat_u, 0, sizeof(double) * n * n);

  flag = matrix_lu(mat_l, mat_u, mat_s, n);

  if (flag == false) {
    POINTER_FREE(mat_l);
    POINTER_FREE(mat_u);
    return false;
  }

  // l矩阵求逆
  double *mat_li = new double[n * n];
  memset(mat_li, 0, sizeof(double) * n * n);

  flag = matrix_l_inv(mat_li, mat_l, n);

  if (flag == false) {
    POINTER_FREE(mat_l);
    POINTER_FREE(mat_u);
    POINTER_FREE(mat_li);
    return false;
  }

  // u矩阵求逆
  double *mat_ui = new double[n * n];
  memset(mat_ui, 0, sizeof(double) * n * n);

  flag = matrix_u_inv(mat_ui, mat_u, n);

  if (flag == false) {
    POINTER_FREE(mat_l);
    POINTER_FREE(mat_u);
    POINTER_FREE(mat_li);
    POINTER_FREE(mat_ui);
    return false;
  }

  // s矩阵求逆
  flag = matrix_m(mat_r, mat_ui, mat_li, n, n, n);

  POINTER_FREE(mat_l);
  POINTER_FREE(mat_u);
  POINTER_FREE(mat_li);
  POINTER_FREE(mat_ui);

  return true;
}

// 矩阵分解lu分解-----------------------------------
bool matrix_lu(double *mat_l, double *mat_u, double *mat_s, int n) {
  if (mat_l == NULL || mat_u == NULL || mat_s == NULL) {
    return false;
  }

  int i = 0;
  int j = 0;
  int k = 0;
  double s = 0;
  double t = 0;

  //计算U矩阵的第一行
  for (j = 0; j < n; j++) {
    mat_s[j] = mat_s[j];
  }

  //计算L矩阵的第1列
  for (i = 1; i < n; i++) {
    mat_s[i * n] = mat_s[i * n] / mat_s[0];
  }

  for (k = 1; k < n; k++) {
    for (j = k; j < n; j++) {
      s = 0;
      for (i = 0; i < k; i++) {
        s = s + mat_s[k * n + i] * mat_s[i * n + j];
      }

      mat_s[k * n + j] = mat_s[k * n + j] - s;
    }

    //计算L矩阵的其他元素
    for (i = k + 1; i < n; i++) {
      t = 0;

      for (j = 0; j < k; j++) {
        t = t + mat_s[i * n + j] * mat_s[j * n + k];
      }

      mat_s[i * n + k] = (mat_s[i * n + k] - t) / mat_s[k * n + k];
    }
  }

  for (i = 0; i < n; i++) {
    for (j = 0; j < n; j++) {
      if (i > j) {
        mat_l[i * n + j] = mat_s[i * n + j];
        mat_u[i * n + j] = 0;
      } else if (i < j) {
        mat_u[i * n + j] = mat_s[i * n + j];
        mat_l[i * n + j] = 0;
      } else if (i == j) {
        mat_u[i * n + j] = mat_s[i * n + j];
        mat_l[i * n + j] = 1;
      }
    }
  }

  return true;
}

// 下三角矩阵求逆-----------------------------------
bool matrix_l_inv(double *mat_l_r, double *mat_l_s, int n) {
  if (mat_l_r == NULL || mat_l_s == NULL) {
    return false;
  }

  int i = 0;
  int k = 0;
  int j = 0;

  for (i = 0; i < n; i++) {
    mat_l_r[i * n + i] = 1;

    for (k = i + 1; k < n; k++) {
      for (j = i; j <= k - 1; j++) {
        mat_l_r[k * n + i] =
            mat_l_r[k * n + i] - mat_l_s[k * n + j] * mat_l_r[j * n + i];
      }
    }
  }

  return true;
}

// 上三角矩阵求逆-----------------------------------
bool matrix_u_inv(double *mat_u_r, double *mat_u_s, int n) {
  if (mat_u_r == NULL || mat_u_s == NULL) {
    return false;
  }

  int i = 0;
  int j = 0;
  int k = 0;
  double s = 0;

  for (i = 0; i < n; i++) {
    if (fabs(mat_u_s[i * n + i]) < DBL_EPSILON) {
      return false;
    }
  }

  for (i = 0; i < n; i++) {
    mat_u_r[i * n + i] = 1.0 / mat_u_s[i * n + i];

    for (k = i - 1; k >= 0; k--) {
      s = 0;

      for (j = k + 1; j <= i; j++) {
        s = s + mat_u_s[k * n + j] * mat_u_r[j * n + i];
      }

      mat_u_r[k * n + i] = -s / mat_u_s[k * n + k];
    }
  }

  return true;
}
