#include "QrCodeSrv.h"
#include "public/utils/MacrosLog.h"
#include <QImage>
#include <ZXing/BarcodeFormat.h>
#include <ZXing/BitMatrix.h>
#include <ZXing/BitMatrixIO.h>
#include <ZXing/CharacterSet.h>
#include <ZXing/DecodeHints.h>
#include <ZXing/ImageView.h>
#include <ZXing/MultiFormatWriter.h>
#include <ZXing/ReadBarcode.h>
using namespace ZXing;

QImage QrCodeSrv::generateQrCode(const std::string &input,
                                 std::string &errStr) {
  errStr.clear();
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

    QImage image(bitmap.data(), bitmap.width(), bitmap.height(), bitmap.width(),
                 QImage::Format_Grayscale8);
    QImage ownedImage = image.copy();
    if (ownedImage.isNull()) {
      errStr = "Failed to generate QR image";
      LOG_WARN << QString::fromStdString(errStr);
    }
    return ownedImage;
  } catch (const std::exception &e) {
    errStr = "Exception:" + std::string(e.what());
    LOG_WARN << QString::fromStdString(errStr);
    return {};
  }
}

int QrCodeSrv::writeQrCode(std::string input, std::string filePath,
                           std::string &errStr) {
  const QImage image = generateQrCode(input, errStr);
  if (image.isNull())
    return -1;
  if (!image.save(QString::fromStdString(filePath), "PNG")) {
    errStr = "Failed to write image:" + filePath;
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
