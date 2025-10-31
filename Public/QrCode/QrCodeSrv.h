#ifndef QRCODESRV_H
#define QRCODESRV_H

#include <QImage>
#include <QString>
#include <functional>
#include <optional>

#include "QrCodeCombo.h"
#include "QrCodeItem.h"

class QrCodeSrv {
 public:
  constexpr static char g_firstLevelSpliter = ';';
  constexpr static char g_secondLevelSpliter = ',';
  const static QString g_dateFormat;

  /** unpackage **/
  static bool unpkgHead(const QByteArray& byteArray, QrCodeCombo& head,
                        QList<QByteArray>& body);
  static bool unpkgHead(const QByteArray& byteArray, QrCodeCombo& head);

  static bool unpkgBody(const QList<QByteArray>& bodyList,
                        QList<QrCodeItem>& samp);

  static bool unpkg(const QByteArray& byteArray, QrCodeCombo& head,
                    QList<QrCodeItem>& samp);

  /** package **/
  static bool pkgHead(const QrCodeCombo& head, QString& bodyBytes);

  static bool pkgBody(const QList<QrCodeItem>& samp, QString& bodyBytes);

  static bool pkg(const QrCodeCombo& head, const QList<QrCodeItem>& samp,
                  QString& bytes);

#if defined(_WIN64) || defined(_M_X64) || defined(__x86_64__)
  /** writeQrCode **/
  static int writeQrCode(std::string text, std::string filePath,
                         std::string& errStr);

  static std::optional<std::string> decodeQrImageFile(
      const QString &filePath, QString *error = nullptr,
      std::function<void(const QImage &)> rawImageCallback = {});
#endif
};

#endif  // QRCODESRV_H
