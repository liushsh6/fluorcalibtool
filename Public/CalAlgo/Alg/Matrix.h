#ifndef ALG_MATRIX_H
#define ALG_MATRIX_H

// 矩阵转置
bool matrix_t(double *mat_r, double *mat_s, int m, int n);

// 矩阵乘法
bool matrix_m(double *mat_r, double *mat_s1, double *mat_s2, int row, int col,
              int mid);

// 矩阵求逆
bool matrix_inv(double *mat_r, double *mat_s, int n);

// 矩阵分解lu分解
bool matrix_lu(double *mat_l, double *mat_u, double *mat_s, int n);

// 下三角矩阵求逆
bool matrix_l_inv(double *mat_l_r, double *mat_l_s, int n);

// 上三角矩阵求逆
bool matrix_u_inv(double *mat_u_r, double *mat_u_s, int n);

#endif