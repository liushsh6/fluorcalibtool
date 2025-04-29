#ifndef MACROSLOG_H
#define MACROSLOG_H

#include <QDebug>

/********************************************************************************
 * Using for log [Attetion: Call FATA will coredump]
 * [LOG_DEBUG:0][LOG_INFO:1][LOG_WARN:2][LOG_FATA:3]
 *
 * Make parameter: -DLOG_LEVEL=0
 ********************************************************************************/
// clang-format off
// #define __FILENAME__ (__builtin_strrchr(__FILE__, '/') ? __builtin_strrchr(__FILE__, '/') + 1 : __FILE__)

#if defined(_WIN32)
// Windows 路径分隔符可能是 '/' 或 '\', 需处理两种情况
#define __FILENAME__ \
    (std::max( \
        std::strrchr(__FILE__, '/'), \
        std::strrchr(__FILE__, '\\') \
    ) ? std::max( \
        std::strrchr(__FILE__, '/'), \
        std::strrchr(__FILE__, '\\') \
    ) + 1 : __FILE__)
#else
// Linux/macOS 保持原实现
#define __FILENAME__ \
    (__builtin_strrchr(__FILE__, '/') ? __builtin_strrchr(__FILE__, '/') + 1 : __FILE__)
#endif

#ifdef LOG_LEVEL
#if LOG_LEVEL == 0
#define LOG_I          (QDebug(QtWarningMsg))
#define SHOW_DEBUG(x)  (QDebug(QtDebugMsg) << qPrintable(QString("D[%1:%2]").arg(__FILENAME__).arg(__LINE__)) << (x))
#define LOG_DEBUG      (QDebug(QtDebugMsg) << qPrintable(QString("D[%1:%2]").arg(__FILENAME__).arg(__LINE__)))
#define LOG_INFO       (QDebug(QtWarningMsg) << qPrintable(QString("I[%1:%2]").arg(__FILENAME__).arg(__LINE__)))
#define LOG_WARN       (QDebug(QtCriticalMsg) << qPrintable(QString("W[%1:%2]").arg(__FILENAME__).arg(__LINE__)))
#define LOG_FATA       (QDebug(QtFatalMsg) << qPrintable(QString("F[%1:%2]").arg(__FILENAME__).arg(__LINE__)))
#elif LOG_LEVEL == 1
#define SHOW_DEBUG(x)
#define LOG_I      (QDebug(QtWarningMsg))
#define LOG_DEBUG  (QNoDebug())
#define LOG_INFO   (QDebug(QtWarningMsg) << qPrintable(QString("I[%1:%2]").arg(__FILENAME__).arg(__LINE__)))
#define LOG_WARN   (QDebug(QtCriticalMsg) << qPrintable(QString("W[%1:%2]").arg(__FILENAME__).arg(__LINE__)))
#define LOG_FATA   (QDebug(QtFatalMsg) << qPrintable(QString("F[%1:%2]").arg(__FILENAME__).arg(__LINE__)))
#elif LOG_LEVEL == 2
#define SHOW_DEBUG(x)
#define LOG_DEBUG (QNoDebug())
#define LOG_INFO  (QNoDebug())
#define LOG_WARN  (QDebug(QtCriticalMsg) << qPrintable(QString("W[%1:%2]").arg(__FILE__).arg(__LINE__)))
#define LOG_FATA  (QDebug(QtFatalMsg) << qPrintable(QString("F[%1:%2]").arg(__FILE__).arg(__LINE__)))
#elif LOG_LEVEL == 3
#define SHOW_DEBUG(x)
#define LOG_DEBUG (QNoDebug())
#define LOG_INFO  (QNoDebug())
#define LOG_WARN  (QNoDebug())
#define LOG_FATA  (QDebug(QtFatalMsg) << qPrintable(QString("F[%1:%2]").arg(__FILE__).arg(__LINE__)))
#else
#define SHOW_DEBUG(x) (QDebug(QtDebugMsg) << qPrintable(QString("D[%1:%2]").arg(__FILE__).arg(__LINE__)) << (x))
#define LOG_DEBUG     (QDebug(QtDebugMsg) << qPrintable(QString("D[%1:%2]").arg(__FILE__).arg(__LINE__)))
#define LOG_INFO      (QDebug(QtWarningMsg) << qPrintable(QString("I[%1:%2]").arg(__FILE__).arg(__LINE__)))
#define LOG_WARN      (QDebug(QtCriticalMsg) << qPrintable(QString("W[%1:%2]").arg(__FILE__).arg(__LINE__)))
#define LOG_FATA      (QDebug(QtFatalMsg) << qPrintable(QString("F[%1:%2]").arg(__FILE__).arg(__LINE__)))
#endif
#else
#define SHOW_DEBUG(x) (QDebug(QtDebugMsg) << qPrintable(QString("D[%1:%2]").arg(__FILE__).arg(__LINE__)) << (x))
#define LOG_DEBUG     (QDebug(QtDebugMsg) << qPrintable(QString("D[%1:%2]").arg(__FILE__).arg(__LINE__)))
#define LOG_INFO      (QDebug(QtWarningMsg) << qPrintable(QString("D[%1:%2]").arg(__FILE__).arg(__LINE__)))
#define LOG_WARN      (QDebug(QtCriticalMsg) << qPrintable(QString("W[%1:%2]").arg(__FILE__).arg(__LINE__)))
#define LOG_FATA      (QDebug(QtFatalMsg) << qPrintable(QString("F[%1:%2]").arg(__FILE__).arg(__LINE__)))
#endif

#endif  // MACROSLOG_H
