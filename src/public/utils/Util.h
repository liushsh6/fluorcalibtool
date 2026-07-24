#ifndef UTIL_H
#define UTIL_H

#include <math.h>

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDebug>
#include <QElapsedTimer>
#include <QFont>
#include <QFontMetrics>
#include <QMutex>
#include <QRegExp>  // 若你用的是 Qt6，可改成 QRegularExpression
#include <QTime>
#include <QVariant>
#include <QWaitCondition>
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace util {

extern const QDateTime MIN_DATE_TIME;
extern const QDateTime MAX_DATE_TIME;
extern const QString TIME_FORMAT;
extern const QString OUT_LIMIT_SHOW;

/************************************************************
 *  @brief  :number functions
 ************************************************************/
extern int toInt(char ascii);
extern bool isHex(char ascii);
extern int fromAscii(const QByteArray &array);
extern int toIntBigEndian(const QByteArray &array);
extern int toInt16LittleEndian(char *byte);
extern int toInt16BigEndian(const char *byte);
extern int toUInt16BigEndian(const char *byte);
extern int toInt32LittleEndian(char *byte);
extern int toInt32BigEndian(char *byte);
extern void toInt16BufferLittleEndian(char *byte, int *buffer, int count);
extern void toInt16BufferBigEndian(char *byte, int *buffer, int count);
extern char checksum(char *data, int size);
extern void toByteArrayBigEndian(int value, char *data, int count);
extern int extractInt32(const QString &str, bool *ok);
extern void delayms(int ms);
extern double getTestRand(double refValue, double devation);

extern void computeTableView(int tableHeight, int referralRowHeight,
                             int referralHeadHeight, int undulating,
                             int &rowHeight, int &showRow, int &headHeigt);

extern int u_max(int *src, int size);
extern QString u_number(double v, int prec);
extern QString u_number(float v, int prec);

extern uint hex2Uint(const QByteArray &bytes);

/************************************************************
 *  @brief  :string functions
 ************************************************************/
extern QString qVariant2String(const QVariant &var);
extern QString getElidedText(QFont font, QString str, int MaxWidth,
                             bool isElideLeft = true);

/** @brief:   将字符串转换为十六进制字符串 **/
extern std::string toHex(const std::string &data);

/** @brief:   将十六进制字符串转换为字符串 **/
extern std::string fromHex(const std::string &hex);

/************************************************************
 *  @brief  :datetime & file functions
 ************************************************************/
extern bool isValidDate(const QDate &date);
extern QString qVariantHash2String(const QVariantHash &hash);
extern bool isValidDateTime(const QDateTime &dateTime);

extern void oldHwFormulaSetting(bool newHw);
extern bool getOldHwFormulaSetting();
extern double tempratureCovertFormula(double ad);
extern double liquidPressureCovertFormula(double ad);
extern double vacuumPressureCovertFormula(double ad);

extern std::size_t fileByteSize(const char *fileName);

extern bool changeFileModifyTime(QDateTime sNewTime, QString filePath);

extern void DelayMsecTime(int msecTime);

extern void DelayMsecTimeWithEvent(int msecTime);

/* @brief:将inf文件路径转换为对应的散点图路径 */
extern QString getScatterPathFromInfPath(const QString &infPath);

extern QString objectName(QObject *object);
}  // namespace util

#endif  // UTIL_H
