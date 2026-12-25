#ifndef CARDPAGEWGT_H
#define CARDPAGEWGT_H

#include <QImage>
#include <QTimer>
#include <QVector>

#include "cardreader/CardReader.h"
#include "database/po/ItemPo.h"
#include "widgets/widget/IPageWidget.h"

namespace Ui {
class CardPageWgt;
}

class CardPageWgt : public IPageWidget {
  Q_OBJECT

public:
  explicit CardPageWgt(QWidget *parent = nullptr);
  ~CardPageWgt();

  void onEnter(EPageModel) override;
  bool onLeave(EPageModel next) override;
  bool save() override;
  void giveUp() override;
  void applyTheme(ThemeMode theme) override;
  bool exportQrGroup(const QString &directory, bool overwrite = false,
                     QString *error = nullptr);

public slots:
  void on_btnSaveQRGroup_clicked();
  void on_btnExportReagent_clicked();

private slots:
  void on_tbtnRefreshPort_clicked();

  void on_btnOpenSerial_clicked();

  void on_btnWriteCard_clicked();

  void on_btnReadCard_clicked();

private slots:
  void testCard();
  void readData(QByteArray buf);
  void onReaderCardSta(HXW523::CardStatus sta);

  void on_btnClear_clicked();
  void on_btnGenerateQRcode_clicked();
  void on_cbbQrType_currentIndexChanged(int index);

private:
  void initCardReader();
  void applyEditionUi();
  bool finishEditing(bool leaving);

  void serialOpen();
  void serialClose();
  void readOpen();
  void readClose();
  void writeOpen();
  void writeClose();
  void stopContinuousIo();

  void appendMsg(QString msg);

  void setSerialControlsEnabled(bool enabled);
  QString getStatusMessage(HXW523::CardStatus status) const;
  void setQrCodePixmap(const QPixmap &pixmap);
  void updateQrDisplay();
  void applyPreviewPalette();
  void refreshPreviewHtml();
  bool generateQrImage(int category, QImage &out, QString &error);

private:
  Ui::CardPageWgt *ui;

  enum {
    Idle,
    WriteReady,
    Write,
    ReadReady,
    Read,
  } m_curSta = Idle;
  QTimer *m_cardTimer;
  QByteArray m_cardUid;
  QByteArray m_dataBuffer;

  quint16 m_cardTime;
  QPixmap m_qrCode;
  bool m_finishingLeave = false;

  ThemeMode m_themeMode{ThemeMode::VsDark};
};

#endif // CARDPAGEWGT_H
