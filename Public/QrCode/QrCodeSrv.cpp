#include "QrCodeSrv.h"

#include <QImage>
#include <QObject>
#include <QStringList>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iostream>
#include <type_traits>

#include "MacrosLog.h"

#if defined(_WIN64) || defined(_M_X64) || defined(__x86_64__)
#include "BarcodeFormat.h"
#include "BitMatrix.h"
#include "BitMatrixIO.h"
#include "CharacterSet.h"
#include "DecodeHints.h"
#include "ImageView.h"
#include "MultiFormatWriter.h"
#include "ReadBarcode.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb-src/stb_image_write.h"

using namespace ZXing;

#endif

const QString QrCodeSrv::g_dateFormat = "yyyyMMdd";

/**
 * @brief splitList :
 * @param org
 * @param part1Size
 * @param part1
 * @param part2
 */
void splitList(const QList<QByteArray>& org, std::size_t part1Size,
               QList<QByteArray>& part1, QList<QByteArray>& part2) {
  if (org.size() <= part1Size) {
    part1 = org;
    return;
  }
  int part1Count = part1Size;
  auto it = org.begin();
  for (int part1Count = part1Size; part1Count > 0; --part1Count) {
    part1.append(*(it++));
  }

  for (; it != org.end(); ++it) {
    part2.append(*it);
  }
}

template <typename T>
T convert(const QByteArray& str);

template <>
unsigned long long convert(const QByteArray& str) {
  return str.toULongLong(nullptr, 16);
}

template <>
long long convert(const QByteArray& str) {
  return str.toLongLong(nullptr, 16);
}

template <>
double convert(const QByteArray& str) {
  return str.toDouble();
}

template <>
QString convert(const QByteArray& str) {
  return str;
}

template <>
QDate convert(const QByteArray& str) {
  return QDate::fromString(str, QrCodeSrv::g_dateFormat);
}

template <>
std::vector<double> convert(const QByteArray& str) {
  QList<QByteArray> byteList = str.split(QrCodeSrv::g_secondLevelSpliter);
  std::vector<double> dVect;
  for (QByteArray dValue : byteList) {
    dVect.emplace_back(convert<double>(dValue));
  }
  return dVect;
}

// 辅助函数用于调用成员函数
template <typename T, typename Args>
bool callMemberFunction(T& obj, QList<QByteArray>& list,
                        void (T::*memberFunction)(Args)) {
  if (list.empty()) {
    return false;
  }

  typedef typename std::remove_const<std::remove_reference<Args>> NO_CR_ORG;
  typedef typename std::conditional<std::is_unsigned<Args>::value,
                                    unsigned long long, long long>::type SIGN;
  typedef typename std::conditional<std::is_integral<Args>::value, SIGN,
                                    NO_CR_ORG>::type INTEGR_ORG;
  typedef typename std::conditional<std::is_enum<Args>::value, long long,
                                    INTEGR_ORG>::type ENUM_INTEGR_ORG;

  typedef
      typename std::conditional<std::is_floating_point<Args>::value, double,
                                ENUM_INTEGR_ORG>::type DOUBLE_ENUM_INTEGR_ORG;

  typedef typename std::conditional<std::is_same<Args, QString>::value, QString,
                                    DOUBLE_ENUM_INTEGR_ORG>::type
      STR_DOUBLE_ENUM_INTEGR_ORG;
  typedef typename std::conditional<std::is_same<Args, QDate>::value, QDate,
                                    STR_DOUBLE_ENUM_INTEGR_ORG>::type
      DATE_STR_DOUBLE_ENUM_INTEGR_ORG;

  typedef
      typename std::conditional<std::is_same<Args, std::vector<double>>::value,
                                std::vector<double>,
                                DATE_STR_DOUBLE_ENUM_INTEGR_ORG>::type
          LFVECT_DATE_STR_DOUBLE_ENUM_INTEGR_ORG;

  typedef LFVECT_DATE_STR_DOUBLE_ENUM_INTEGR_ORG CvtType;

  CvtType cvtValue = convert<CvtType>(list.front());
  LOG_INFO << "call field:" << QString(list.front());
  (obj.*memberFunction)(static_cast<Args>(cvtValue));
  list.pop_front();
  return true;
}

template <typename T>
bool Convert(T& obj, QList<QByteArray>& list) {
  return true;
}

// 递归调用模板函数，处理成员函数指针
template <typename T, typename Head, typename... Tail>
bool Convert(T& obj, QList<QByteArray>& list, Head head, Tail... tail) {
  LOG_WARN << "Convert";
  if (callMemberFunction(obj, list, head)) {  // 调用成员函数
    return Convert(obj, list, tail...);  // 递归处理剩余的成员函数指针
  }
  return false;
}

bool QrCodeSrv::unpkgHead(const QByteArray& bytes, QrCodeCombo& head,
                          QList<QByteArray>& bodyList) {
  QList<QByteArray> fieldList = bytes.split(g_firstLevelSpliter);
  QList<QByteArray> headList;
  splitList(fieldList, QrCodeCombo::sg_fieldSize, headList, bodyList);

  return Convert(head, headList, &QrCodeCombo::setHeadVersion,
                 &QrCodeCombo::setCombCode, &QrCodeCombo::setBatchNum,
                 &QrCodeCombo::setProdDate, &QrCodeCombo::setValidMonth,
                 &QrCodeCombo::setQcBatch);
}

bool QrCodeSrv::unpkgHead(const QByteArray& byteArray, QrCodeCombo& head) {
  QList<QByteArray> bodyList;
  return unpkgHead(byteArray, head, bodyList);
}

bool convert(const QByteArray& str, CalibrateParam& calParam) {
  QList<QByteArray> paramList = str.split(QrCodeSrv::g_secondLevelSpliter);
  return Convert(calParam, paramList, &CalibrateParam::setCalMethod,
                 &CalibrateParam::setParamVect);
}

bool QrCodeSrv::unpkgBody(const QList<QByteArray>& bodyList,
                          QList<QrCodeItem>& samp) {
  std::size_t itemSize = bodyList.size() / QrCodeItem::sg_fieldSize;

  LOG_DEBUG << "bodyList.size() " << bodyList.size() << "sg_itemSize"
            << QrCodeItem::sg_fieldSize;
  std::size_t bodyRemain = bodyList.size() % QrCodeItem::sg_fieldSize;
  if (bodyRemain) {
    LOG_WARN << "body remain size not zero";
    return false;
  }

  QList<QByteArray> body = bodyList;
  bool isParamOk = true;
  for (std::size_t index = 0; index < itemSize; ++index) {
    QrCodeItem item;
    if (!Convert(item, body, &QrCodeItem::setItemCode,
                 &QrCodeItem::setCalMethod, &QrCodeItem::setParamVect,
                 &QrCodeItem::setQc1Lower, &QrCodeItem::setQc1Upper,
                 &QrCodeItem::setQc2Lower, &QrCodeItem::setQc2Upper)) {
      LOG_WARN << "unpkg samp calibrate param failed";
      isParamOk = false;
      break;
    }
    samp.append(item);
  }
  return isParamOk;
}

bool QrCodeSrv::unpkg(const QByteArray& byteArray, QrCodeCombo& head,
                      QList<QrCodeItem>& samp) {
  QList<QByteArray> bodyList;
  return unpkgHead(byteArray, head, bodyList) && unpkgBody(bodyList, samp);
}

bool QrCodeSrv::pkgHead(const QrCodeCombo& head, QString& bodyBytes) {
  QStringList strList{
      QString::number(head.headVersion(), 16),
      head.combCode(),
      QString::number(head.batchNum(), 16),
      head.prodDate().toString(g_dateFormat),
      QString::number(head.validMonth(), 16),
      head.qcBatch().toString(g_dateFormat),
  };
  bodyBytes = strList.join(QString(g_firstLevelSpliter));
  return true;
}

QStringList cvt2StringList(const std::vector<double>& paramVect) {
  QStringList strList;
  for (const double& dValue : paramVect) {
    strList.append(QString::number(dValue));
  }
  return strList;
}

bool QrCodeSrv::pkgBody(const QList<QrCodeItem>& samp, QString& bodyBytes) {
  QStringList bodyList;
  for (const QrCodeItem& item : samp) {
    QStringList calParamList = cvt2StringList(item.calParam().paramVect());
    QStringList itemList{
        item.itemCode(),
        QString::number(static_cast<int>(item.calParam().calMethod()), 16),
        calParamList.join(QString(g_secondLevelSpliter)),
        QString::number(item.qc1Lower(), 'f', 2),
        QString::number(item.qc1Upper(), 'f', 2),
        QString::number(item.qc2Lower(), 'f', 2),
        QString::number(item.qc2Upper(), 'f', 2)};
    bodyList.append(itemList.join(QString(g_firstLevelSpliter)));
  }

  bodyBytes = bodyList.join(QString(g_firstLevelSpliter));
  return true;
}

bool QrCodeSrv::pkg(const QrCodeCombo& head, const QList<QrCodeItem>& samp,
                    QString& bytes) {
  if (!pkgHead(head, bytes)) {
    return false;
  }

  QString bodyBytes;
  if (!pkgBody(samp, bodyBytes)) {
    return false;
  }
  bytes += QString(g_firstLevelSpliter);
  bytes += bodyBytes;
  return true;
}

#if defined(_WIN64) || defined(_M_X64) || defined(__x86_64__)
static bool ParseSize(std::string str, int* width, int* height) {
  std::transform(str.begin(), str.end(), str.begin(),
                 [](char c) { return (char)std::tolower(c); });
  auto xPos = str.find('x');
  if (xPos != std::string::npos) {
    *width = std::stoi(str.substr(0, xPos));
    *height = std::stoi(str.substr(xPos + 1));
    return true;
  }
  return false;
}

static std::string GetExtension(const std::string& path) {
  auto fileNameStart = path.find_last_of("/\\");
  auto fileName = fileNameStart == std::string::npos
                      ? path
                      : path.substr(fileNameStart + 1);
  auto extStart = fileName.find_last_of('.');
  auto ext = extStart == std::string::npos ? "" : fileName.substr(extStart + 1);
  std::transform(ext.begin(), ext.end(), ext.begin(),
                 [](char c) { return std::tolower(c); });
  return ext;
}

static std::string ReadFile(const std::string& fn) {
  std::ifstream ifs(fn, std::ios::binary);
  return ifs ? std::string(std::istreambuf_iterator<char>(ifs),
                           std::istreambuf_iterator<char>())
             : std::string();
};

int QrCodeSrv::writeQrCode(std::string input, std::string filePath,
                           std::string& errStr) {
  // 最大为2952
  int width = 2000, height = 2000;
  int margin = 50;
  int eccLevel = -1;
  CharacterSet encoding = CharacterSet::ASCII;
  BarcodeFormat format = BarcodeFormat::QRCode;
  // BarcodeFormat format = BarcodeFormat::DataMatrix;

  try {
    auto writer = MultiFormatWriter(format)
                      .setMargin(margin)
                      .setEncoding(encoding)
                      .setEccLevel(eccLevel);

    BitMatrix matrix = writer.encode(input, width, height);
    auto bitmap = ToMatrix<uint8_t>(matrix);

    auto ext = GetExtension(filePath);
    int success = stbi_write_png(filePath.c_str(), bitmap.width(),
                                 bitmap.height(), 1, bitmap.data(), 0);

    if (!success) {
      errStr = "Failed to write image:" + filePath;
      LOG_WARN << QString::fromStdString(errStr);
      return -1;
    }
  } catch (const std::exception& e) {
    errStr = "Exception:" + std::string(e.what());
    LOG_WARN << QString::fromStdString(errStr);
    return -1;
  }

  return 0;
}

std::optional<std::string> QrCodeSrv::decodeQrImageFile(
    const QString &filePath, QString *error,
    std::function<void(const QImage &)> rawImageCallback) {
  if (filePath.isEmpty()) {
    if (error)
      *error = QObject::tr("未选择文件");
    return std::nullopt;
  }

  QImage image(filePath);
  if (image.isNull()) {
    if (error)
      *error = QObject::tr("无法加载所选图片");
    return std::nullopt;
  }

  if (rawImageCallback)
    rawImageCallback(image);

  QImage converted = image.convertToFormat(QImage::Format_RGBA8888);
  ZXing::ImageView view(converted.bits(), converted.width(), converted.height(),
                        ZXing::ImageFormat::RGBX, converted.bytesPerLine());
  ZXing::DecodeHints hints;
  hints.setTryHarder(true);
  hints.setFormats(ZXing::BarcodeFormat::QRCode);
  ZXing::Result result = ZXing::ReadBarcode(view, hints);
  if (!result.isValid()) {
    if (error)
      *error = QObject::tr("未识别到有效二维码");
    return std::nullopt;
  }

  const std::string payload = result.text();
  if (payload.empty()) {
    if (error)
      *error = QObject::tr("二维码内容为空");
    return std::nullopt;
  }

  return payload;
}

#endif
