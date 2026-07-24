#ifndef ALG_UTIL_H
#define ALG_UTIL_H

#define POINTER_FREE(p) \
  if (p != NULL) {      \
    delete[] p;         \
    p = NULL;           \
  }

// 调试打印
#ifdef WIN32
#define alg_printf(fmt, ...)    \
  do {                          \
    printf(fmt, ##__VA_ARGS__); \
  } while (0)
#else
#define alg_printf(fmt, ...)    \
  do {                          \
    printf(fmt, ##__VA_ARGS__); \
  } while (0)
// #include <QDebug>
// #define alg_printf(f,a...)        qDebug(f,##a)
#endif

extern void AddPoints(double* nums, double* cons, int& len_new, int len,
                      double*& x, double*& y);

#endif