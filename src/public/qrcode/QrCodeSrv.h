#pragma once
#include <QImage>
#include <QString>
#include <functional>
#include <optional>
#include <string>

class QrCodeSrv {
public:
  static QImage generateQrCode(const std::string &input, std::string &error);
  static int writeQrCode(std::string input, std::string filePath,
                         std::string &error);
  static std::optional<std::string>
  decodeQrImageFile(const QString &filePath, QString *error = nullptr,
                    std::function<void(const QImage &)> rawImageCallback = {});
};
