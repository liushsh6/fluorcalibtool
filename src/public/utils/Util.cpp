#include "Util.h"

#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QTextCodec>
#include <QThread>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <sstream>

#include "MacrosLog.h"

namespace util {

const QDateTime MIN_DATE_TIME = QDateTime(QDate(1900, 1, 1), QTime(0, 0, 0));
const QDateTime MAX_DATE_TIME =
    QDateTime(QDate(2036, 12, 31), QTime(23, 59, 59));
const QString TIME_FORMAT = "hh:mm";
const QString OUT_LIMIT_SHOW = "+++++";

static bool oldHwFlag = false;

bool isHex(char ascii) {
  if (ascii >= '0' && ascii <= '9') return true;
  if (ascii >= 'a' && ascii <= 'f') return true;
  if (ascii >= 'A' && ascii <= 'F') return true;
  return false;
}

int toInt(char ascii) {
  if (ascii >= '0' && ascii <= '9') return (ascii - '0');
  if (ascii >= 'a' && ascii <= 'f') return (ascii - 'a') + 10;
  if (ascii >= 'A' && ascii <= 'F') return (ascii - 'A') + 10;
  return 0;
}

int fromAscii(const QByteArray &array) {
  int result = 0;
  int pos = 0;
  int size = array.count();
  while (size > 0) {
    const int c = toInt(array[pos]);
    result = result * 16 + c;
    ++pos;
    --size;
  }
  return result;
}

int toIntBigEndian(const QByteArray &array) {
  int result = 0;
  int pos = 0;
  int size = array.count();
  while (size > 0) {
    --size;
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
  for (int i = 0; i < count; i++) buffer[i] = toInt16BigEndian(&byte[i * 2]);
}

void toInt16BufferLittleEndian(char *byte, int *buffer, int count) {
  for (int i = 0; i < count; i++) buffer[i] = toInt16LittleEndian(&byte[i * 2]);
}

char checksum(char *data, int size) {
  int sum = 0;
  for (int i = 0; i < size; i++) sum += data[i];
  return (sum % 8);
}

void toByteArrayBigEndian(int value, char *data, int count) {
  // 按原有写法保留（如需修正位移算法，可另开 PR）
  while (count-- > 0) {
    *data++ = (char)((value >> (count << 8)) & 0x0ff);
  }
}

int extractInt32(const QString &str, bool *ok) {
  int number = 0;
  if (ok) *ok = false;

  QRegExp rx("\\d+");
  int pos = 0;
  while ((pos = rx.indexIn(str, pos)) != -1) {
    number = rx.cap(0).toInt();
    if (ok) *ok = true;
    break;
  }
  return number;
}

void delayms(int ms) {
  // 与原实现一致：阻塞当前线程一段时间（不处理事件）
  if (ms <= 0) return;
  QElapsedTimer timer;
  timer.start();
  // 使用分片睡眠避免长时间 sleep 的精度问题
  while (timer.elapsed() < ms) {
    int remain = ms - static_cast<int>(timer.elapsed());
    // 每次最多 sleep 20ms，兼顾精度与 CPU 占用
    QThread::msleep(static_cast<unsigned long>(remain > 20 ? 20 : remain));
  }
}

// 产生伪随机数
double getTestRand(double refValue, double devation) {
  return refValue - devation + (2.0 * devation * std::rand() / RAND_MAX);
}

void computeTableView(int tableHeight, int referralRowHeight,
                      int referralHeadHeight, int undulating, int &rowHeight,
                      int &showRow, int &headHeigt) {
  if (tableHeight < referralRowHeight + referralHeadHeight) return;

  std::map<int, std::vector<std::pair<int, int>>> map;
  for (int head = referralHeadHeight; head <= referralHeadHeight + undulating;
       ++head) {
    for (int height = referralRowHeight;
         height <= referralRowHeight + undulating; ++height) {
      for (int row = (tableHeight - head) / height; row > 0; --row) {
        if (row * height + head == tableHeight) {
          map[row].push_back({head, height});
        }
      }
    }
  }
  if (map.empty()) return;

  int sRow = map.rbegin()->first;  // 最大行数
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
}

int u_max(int *src, int size) {
  int maxValue = src[0];
  for (int i = 1; i < size; i++)
    if (src[i] > maxValue) maxValue = src[i];
  return maxValue;
}

QString u_number(double v, int prec) {
  double res = 0.5;
  for (int i = 0; i < prec; i++) res *= 0.1;
  res = 0;  // 保留原有逻辑
  return QString::number(v + res, 'f', prec);
}

QString u_number(float v, int prec) {
  double res = 0.5;
  for (int i = 0; i < prec; i++) res *= 0.1;
  res = 0;  // 保留原有逻辑
  return QString::number(v + res, 'f', prec);
}

uint hex2Uint(const QByteArray &bytes) {
  uint value = 0;
  for (int index = 0; index < bytes.size(); ++index) {
    value = value * 0x100 + static_cast<unsigned char>(bytes.at(index));
  }
  return value;
}

/************************************************************
 *  @brief  :string functions
 ************************************************************/
QString qVariant2String(const QVariant &var) {
  if (var.isNull()) return QString();
  const QString str = var.toString();
  return (str == "null") ? QString() : str;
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

QString getElidedText(QFont font, QString str, int MaxWidth, bool isElideLeft) {
  QFontMetrics fm(font);
  const int width = fm.horizontalAdvance(str);
  if (width >= MaxWidth) {
    str = fm.elidedText(str, isElideLeft ? Qt::ElideLeft : Qt::ElideRight,
                        MaxWidth);
  }
  return str;
}

/** @brief:   将字符串转换为十六进制字符串 **/
std::string toHex(const std::string &data) {
  std::stringstream ss;
  ss << std::hex << std::setfill('0');
  for (unsigned char c : data) ss << std::setw(2) << static_cast<int>(c);
  return ss.str();
}

/** @brief:   将十六进制字符串转换为字符串 **/
std::string fromHex(const std::string &hex) {
  // 保留原逻辑（注意：这不是标准的 fromHex 实现，若要修复可单独处理）
  std::stringstream ss;
  ss << std::hex << std::setfill('0');
  for (unsigned char c : hex) ss << std::setw(2) << static_cast<int>(c);
  return ss.str();
}

/************************************************************
 *  @brief  :datetime & file functions
 ************************************************************/
bool isValidDate(const QDate &date) {
  if (date.isNull() || !date.isValid()) return false;
  if (MIN_DATE_TIME.date() >= date) return false;
  if (MAX_DATE_TIME.date() < date) return false;
  return true;
}

bool isValidDateTime(const QDateTime &dateTime) {
  if (dateTime.isNull() || !dateTime.isValid()) return false;
  if (MIN_DATE_TIME >= dateTime) return false;
  if (MAX_DATE_TIME < dateTime) return false;
  return true;
}

double tempratureCovertFormula(double ad) {
  return oldHwFlag ? (3.80293 * ad - 2800) * 0.001 : 0.00628 * ad - 84.28826;
}

double liquidPressureCovertFormula(double ad) {
  return oldHwFlag ? ad / 38.337 - 427.35 : 0.0261 * ad - 350.1453;
}

double vacuumPressureCovertFormula(double ad) {
  return oldHwFlag ? 0.00458 * ad - 70.48 : 0.006557 * ad - 127.52787;
}

std::size_t fileByteSize(const char *fileName) {
  if (!fileName) return 0;
  QFileInfo info(QString::fromUtf8(fileName));
  if (!info.exists() || !info.isFile()) return 0;
  const qint64 sz = info.size();
  return sz < 0 ? 0 : static_cast<std::size_t>(sz);
}

void oldHwFormulaSetting(bool oldHw) { oldHwFlag = oldHw; }
bool getOldHwFormulaSetting() { return oldHwFlag; }

bool changeFileModifyTime(QDateTime sNewTime, QString filePath) {
  if (filePath.isEmpty() || !sNewTime.isValid() || sNewTime.isNull())
    return false;

  QFile file(filePath);
  if (!file.exists()) return false;
  // 读写打开以便某些平台能成功设置时间戳
  if (!file.open(QIODevice::ReadWrite)) return false;

  // 使用 Qt 跨平台 API 设置修改时间
  const bool ok = file.setFileTime(sNewTime, QFileDevice::FileModificationTime);
  file.close();
  return ok;
}

void DelayMsecTime(int msecTime) {
  if (msecTime <= 0) return;
  QElapsedTimer timer;
  timer.start();
  while (timer.elapsed() < msecTime) {
    int remain = msecTime - static_cast<int>(timer.elapsed());
    QThread::msleep(static_cast<unsigned long>(remain > 20 ? 20 : remain));
  }
}

void DelayMsecTimeWithEvent(int msecTime) {
  if (msecTime <= 0) {
    QCoreApplication::processEvents(QEventLoop::AllEvents);
    return;
  }
  const int slice = (msecTime + 7) / 8;  // 原逻辑：1/8 分片
  QElapsedTimer timer;
  timer.start();
  while (timer.elapsed() < msecTime) {
    int remain = msecTime - static_cast<int>(timer.elapsed());
    int step = remain > slice ? slice : remain;
    if (step > 0) QThread::msleep(static_cast<unsigned long>(step));
    QCoreApplication::processEvents(QEventLoop::AllEvents);
  }
}

QString getScatterPathFromInfPath(const QString &infPath) {
  if (infPath.isEmpty()) return "";

  QString path = infPath;
  int index = path.indexOf("Map");
  if (index == -1) return "";

  path.replace(index, 3, "ScatterMap");

  index = path.indexOf(".inf");
  if (index == -1) return "";

  path.replace(index, 4, "_scatter.dat");
  return path;
}

QString objectName(QObject *obj) {
  QString str;
  if (!obj) return str;

  const QObjectList &objList = obj->children();
  if (objList.empty()) return str;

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
