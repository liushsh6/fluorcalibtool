#include "Util.h"

#include <stdlib.h>
#include <time.h>

#include <QFile>
#include <QTextCodec>
#include <iomanip>
#include <sstream>

#include "MacrosLog.h"


#ifdef Q_WS_WIN
#include <windows.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#include <utime.h>
#endif

namespace util {

const QDateTime MIN_DATE_TIME = QDateTime(QDate(1900, 1, 1), QTime(0, 0, 0));
const QDateTime MAX_DATE_TIME =
    QDateTime(QDate(2036, 12, 31), QTime(23, 59, 59));
const QString TIME_FORMAT = "hh:mm";
const QString OUT_LIMIT_SHOW = "+++++";

bool oldHwFlag = false;

bool isHex(char ascii) {
  if (ascii >= '0' && ascii <= '9')
    return true;
  else if (ascii >= 'a' && ascii <= 'f')
    return true;
  else if (ascii >= 'A' && ascii <= 'F')
    return true;
  return false;
}

int toInt(char ascii) {
  if (ascii >= '0' && ascii <= '9')
    return (ascii - '0');
  else if (ascii >= 'a' && ascii <= 'f')
    return (ascii - 'a') + 10;
  else if (ascii >= 'A' && ascii <= 'F')
    return (ascii - 'A') + 10;
  return 0;
}

int fromAscii(const QByteArray &array) {
  int result = 0;
  int c;
  int pos = 0;
  int size = array.count();
  while (size > 0) {
    c = toInt(array[pos]);
    result = result * 16 + c;
    pos++;
    size--;
  }
  return result;
}

int toIntBigEndian(const QByteArray &array) {
  int result = 0;
  int pos = 0;
  int size = array.count();
  while (size > 0) {
    size--;
    result = result * 16 + array[pos];
  }
  return result;
}

int toInt16BigEndian(const char *byte) {
  int data = (byte[1] + (((int)byte[0]) << 8));
  if (data > 32767) data = data - 65536;
  return data;
}

int toUInt16BigEndian(const char *byte) {
  int data = (byte[1] + (((int)byte[0]) << 8));
  return data;
}

int toInt16LittleEndian(char *byte) {
  int data = (byte[0] + (((int)byte[1]) << 8));
  if (data > 32767) data = data - 65536;
  return data;
}

int toInt32BigEndian(char *byte) {
  int data = (byte[3] + (((int)byte[2]) << 8) + (((int)byte[1]) << 16) +
              (((int)byte[0]) << 24));
  return data;
}

int toInt32LittleEndian(char *byte) {
  int data = byte[0] + (((int)byte[1]) << 8) + (((int)byte[2]) << 16) +
             (((int)byte[3]) << 24);
  return data;
}

void toInt16BufferBigEndian(char *byte, int *buffer, int count) {
  for (int i = 0; i < count; i++) {
    buffer[i] = toInt16BigEndian(&byte[i * 2]);
  }
}

void toInt16BufferLittleEndian(char *byte, int *buffer, int count) {
  for (int i = 0; i < count; i++) {
    buffer[i] = toInt16LittleEndian(&byte[i * 2]);
  }
}

char checksum(char *data, int size) {
  int sum = 0;
  for (int i = 0; i < size; i++) {
    sum += data[i];
  }
  return (sum % 8);
}

void toByteArrayBigEndian(int value, char *data, int count) {
  while (count-- > 0) {
    *data++ = (char)((value >> (count << 8)) & 0x0ff);
  }
}

int extractInt32(const QString &str, bool *ok) {
  int number = 0;
  if (ok != 0) *ok = false;

  QRegExp rx("\\d+");
  int pos = 0;
  while ((pos = rx.indexIn(str, pos)) != -1) {
    number = rx.cap(0).toInt();
    if (ok != 0) *ok = true;
    break;
  }
  return number;
}

void delayms(int ms) {
  QMutex mutex;
  QWaitCondition sleep;
  mutex.lock();
  sleep.wait(&mutex, ms);
  mutex.unlock();
}

// 产生伪随机数
double getTestRand(double refValue, double devation) {
  double randValue;

  randValue = refValue - devation + (2.0 * devation * rand() / RAND_MAX);

  return randValue;
}

void computeTableView(int tableHeight, int referralRowHeight,
                      int referralHeadHeight, int undulating, int &rowHeight,
                      int &showRow, int &headHeigt) {
  // 求行数，行高，表头高度，
  if (tableHeight < referralRowHeight + referralHeadHeight) {
    return;
  }

  std::map<int, std::vector<std::pair<int, int>>> map;
  for (int head = referralHeadHeight; head <= referralHeadHeight + undulating;
       head++) {
    for (int height = referralRowHeight;
         height <= referralRowHeight + undulating; height++) {
      for (int row = (tableHeight - head) / height; row > 0; row--) {
        if (row * height + head == tableHeight) {
          if (map.find(row) == map.end()) {
            map.insert(std::make_pair(
                row, std::vector<std::pair<int, int>>{{head, height}}));
          } else {
            map.at(row).push_back({head, height});
          }
        }
      }
    }
  }
  if (map.size() == 0) return;
  int sRow = 0;
  for (auto var : map) {
    if (var.first > sRow) {
      sRow = var.first;
    }
  }
  int sHeadHeigt = 0;
  int sRowHeigt = 0;
  for (auto var : map.at(sRow)) {
    if (var.first > sHeadHeigt) {
      sHeadHeigt = var.first;
      sRowHeigt = var.second;
    }
  }
  showRow = sRow;
  headHeigt = sHeadHeigt;
  rowHeight = sRowHeigt;
  LOG_DEBUG << "tableHeight" << tableHeight << "showRow" << showRow
            << "headHeigt" << headHeigt << "rowHeight" << rowHeight;
  return;
}

int u_max(int *src, int size) {
  int maxValue = src[0];
  for (int i = 1; i < size; i++) {
    if (src[i] > maxValue) maxValue = src[i];
  }
  return maxValue;
}

QString u_number(double v, int prec) {
  double res = 0.5;
  for (int i = 0; i < prec; i++) {
    res *= 0.1;
  }
  res = 0;
  return QString::number(v + res, 'f', prec);
}

QString u_number(float v, int prec) {
  double res = 0.5;
  for (int i = 0; i < prec; i++) {
    res *= 0.1;
  }
  res = 0;
  return QString::number(v + res, 'f', prec);
}

uint hex2Uint(const QByteArray &bytes) {
  uint value = 0;
  for (int index = 0; index < bytes.size(); ++index) {
    value = value * 0x100 + bytes.at(index);
  }
  return value;
}

/************************************************************
 *  @brief  :string functions
 ************************************************************/
QString qVariant2String(const QVariant &var) {
  if (var.isNull()) {
    return QString("");
  } else {
    QString str = var.toString();
    if ("null" == str) {
      return QString("");
    } else {
      return str;
    }
  }
}

/**
 * @brief qVariantHash2String QVariantHash To QString
 * @param hash QVariantHash Object
 * @return QString [key:value]...
 */
QString qVariantHash2String(const QVariantHash &hash) {
  QString str;
  for (QVariantHash::const_iterator itr = hash.begin(); itr != hash.end();
       ++itr) {
    str = str + "[" + itr.key() + ":" + itr.value().toString() + "]";
  }
  return str;
}

/*****************************************
 *字符串省略号处理函数，功能将字体为font的字符串
 * 处理为当长度大于maxwidth时，大于部分显示为...
 *****************************************/
// 调用函数，参数一为label的字体，参数二为要进行省略号处理的字符串，参数三为宽度,
// 参数四为显示左省略号还是右省略号
QString getElidedText(QFont font, QString str, int MaxWidth, bool isElideLeft) {
  QFontMetrics fontWidth(font);
  // int width = fontWidth.width(str);  // 计算字符串宽度
  int width = fontWidth.horizontalAdvance(str);  // 计算字符串宽度
  if (width >= MaxWidth)  // 当字符串宽度大于最大宽度时进行转换
  {
    if (isElideLeft)
      str =
          fontWidth.elidedText(str, Qt::ElideLeft, MaxWidth);  // 左部显示省略号
    else
      str = fontWidth.elidedText(str, Qt::ElideRight,
                                 MaxWidth);  // 右部显示省略号
  }
  return str;  // 返回处理后的字符串
}

/** @brief:   将字符串转换为十六进制字符串 **/
std::string toHex(const std::string &data) {
  std::stringstream ss;
  ss << std::hex << std::setfill('0');
  for (unsigned char c : data) {
    ss << std::setw(2) << static_cast<int>(c);
  }
  return ss.str();
}

/** @brief:   将十六进制字符串转换为字符串 **/
std::string fromHex(const std::string &hex) {
  std::stringstream ss;
  ss << std::hex << std::setfill('0');
  for (unsigned char c : hex) {
    ss << std::setw(2) << static_cast<int>(c);
  }
  return ss.str();
}

/************************************************************
 *  @brief  :datatime functions
 ************************************************************/
bool isValidDate(const QDate &date) {
  if ((date.isNull()) || (!date.isValid())) {
    return false;
  } else if (MIN_DATE_TIME.date() >= date) {
    return false;
  } else if (MAX_DATE_TIME.date() < date) {
    return false;
  }
  return true;
}

bool isValidDateTime(const QDateTime &dateTime) {
  if ((dateTime.isNull()) || (!dateTime.isValid())) {
    return false;
  } else if (MIN_DATE_TIME >= dateTime) {
    return false;
  } else if (MAX_DATE_TIME < dateTime) {
    return false;
  }
  return true;
}

/****************************************
 *  temprature calibration
 *  it is for temp formula cal
 *  new hardware 温度计算公式：T=0.00628AD-84.28826
 ****************************************/
double tempratureCovertFormula(double ad) {
  // LOG_DEBUG << "[Utility]: newHwFlag? :" << newHwFlag;
  double result = 0.0;
  if (oldHwFlag == true) {
    result = (3.80293 * ad - 2800) * 0.001;
  } else {
    result = 0.00628 * ad - 84.28826;
  }

  return result;
}

/****************************************
 * liquid pressure calibration
 * it is for liquild pressure formula cal
 * new hardware 液压公式为：P=0.0261AD-350.1453
 ****************************************/
double liquidPressureCovertFormula(double ad) {
  // LOG_DEBUG << "[Utility]: newHwFlag? :" << newHwFlag;
  double result = 0.0;
  if (oldHwFlag == true) {
    result = ad / 38.337 - 427.35;
  } else {
    result = 0.0261 * ad - 350.1453;
  }

  return result;
}

/****************************************
 *  vacuum pressure calibration
 *  it is for vacuum pressure formula cal
 * new hardware 气压公式为：P=(AD-19448)/152.5=0.006557AD-127.52787
 ****************************************/
double vacuumPressureCovertFormula(double ad) {
  // LOG_DEBUG << "[Utility]: newHwFlag? :" << newHwFlag;
  double result = 0.0;
  if (oldHwFlag == true) {
    result = 0.00458 * ad - 70.48;
  } else {
    result = 0.006557 * ad - 127.52787;
  }

  return result;
}

std::size_t fileByteSize(const char *fileName) {
  if (fileName == nullptr) {
    return 0;
  }

  struct stat fStat;
  if (stat(fileName, &fStat)) {
    return 0;
  }
  return fStat.st_size;
}

void oldHwFormulaSetting(bool oldHw) { oldHwFlag = oldHw; }

bool getOldHwFormulaSetting() { return oldHwFlag; }

bool changeFileModifyTime(QDateTime sNewTime, QString filePath) {
  if (filePath.isEmpty() || !sNewTime.isValid() || sNewTime.isNull())
    return false;

  int aYear = sNewTime.date().year() - 1900;
  int aMonth = sNewTime.date().month() - 1;
  int aDay = sNewTime.date().day();
  int aHour = sNewTime.time().hour();
  int aMinute = sNewTime.time().minute();
  int aSec = sNewTime.time().second();
  LOG_DEBUG << "时间1：" << aYear << aMonth << aDay << aHour << aMinute << aSec;
  struct tm tma = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  tma.tm_year = aYear;
  tma.tm_mon = aMonth;
  tma.tm_mday = aDay;
  tma.tm_hour = aHour;
  tma.tm_min = aMinute;
  tma.tm_sec = aSec;
  tma.tm_isdst = 0;
#ifdef Q_WS_WIN
  struct _utimbuf ut;
#else
  struct utimbuf ut;
#endif
  ut.modtime = mktime(&tma);
  QTextCodec *pCodec = QTextCodec::codecForName("UTF-8");
  QString str = pCodec->toUnicode(filePath.toLatin1());
  QByteArray ary;
  ary.append(str.toLatin1());
  char *fileName = ary.data();
  LOG_DEBUG << ary << fileName;  //
#ifdef Q_WS_WIN
  if (_utime(fileName, &ut) == -1)
#else
  if (utime(fileName, &ut) == -1)
#endif
  {
    LOG_DEBUG << " failed";
    return false;
  } else {
    LOG_DEBUG << "File time modified\n";
    return true;
  }
}

void DelayMsecTime(int msecTime) {
  int sleepMsec = (msecTime + 7) / 8;
  struct timeval startTv, currTv;
  gettimeofday(&startTv, NULL);
  do {
    if (sleepMsec > 0) {
      struct timespec sleepInterval = {0, sleepMsec * 1000 * 1000};
      nanosleep(&sleepInterval, NULL);
    }
    gettimeofday(&currTv, NULL);
  } while (((currTv.tv_sec - startTv.tv_sec) * 1000000 +
            (currTv.tv_usec - startTv.tv_usec)) <= msecTime * 1000);
}

void DelayMsecTimeWithEvent(int msecTime) {
  // 1/8
  int quarterDelayMsec = (msecTime + 7) / 8;
  struct timeval startTv, currTv;
  gettimeofday(&startTv, NULL);
  do {
    if (quarterDelayMsec > 0) {
      struct timespec sleepInterval = {0, quarterDelayMsec * 1000 * 1000};
      nanosleep(&sleepInterval, NULL);
      QCoreApplication::processEvents(QEventLoop::AllEvents);
    }
    gettimeofday(&currTv, NULL);
  } while (((currTv.tv_sec - startTv.tv_sec) * 1000000 +
            (currTv.tv_usec - startTv.tv_usec)) <= msecTime * 1000);
}

QString getScatterPathFromInfPath(const QString &infPath) {
  if (infPath.isEmpty()) {
    return "";
  }

  QString path = infPath;
  int index = path.indexOf("Map");
  if (index == -1) {
    return "";
  }

  path.replace(index, 3, "ScatterMap");

  index = path.indexOf(".inf");
  if (index == -1) {
    return "";
  }

  path.replace(index, 4, "_scatter.dat");

  return path;
}

QString objectName(QObject *obj) {
  QString str;
  if (!obj) {
    return str;
  }

  const QObjectList &objList = obj->children();
  if (objList.empty()) {
    return str;
  }

  QObject *subObj = objList.front();
  str = "{" + subObj->objectName() + ":" + objectName(subObj);
  for (int index = 1; index < objList.size(); ++index) {
    QObject *subObject = objList.at(index);
    if (subObject) {
      str = str + "," + subObject->objectName() + ":" + objectName(subObject);
    }
  }
  return str + "}";
}

}  // namespace util
