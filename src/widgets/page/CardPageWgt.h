#ifndef CARDPAGEWGT_H
#define CARDPAGEWGT_H

#include <QTimer>
#include <QVector>

#include "cardreader/CardReader.h"
#include "database/po/FittingPo.h"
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
  void applyTheme(ThemeMode theme) override;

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
  void on_btnSaveQRcode_clicked();
  void on_btnLoadQRcode_clicked();
  void on_btnExportReagent_clicked();
  void on_btnImportReagent_clicked();

  void on_btnSaveReagent_clicked();

  void on_btnReview_clicked();
  void on_btnReview_2_clicked();

private:
  void initCardReader();

  void serialOpen();
  void serialClose();
  void readOpen();
  void readClose();
  void writeOpen();
  void writeClose();

  void initDevice(DeviceType dev);
  void appendMsg(QString msg);

  void setSerialControlsEnabled(bool enabled);
  QString getStatusMessage(HXW523::CardStatus status) const;
  void setQrCodePixmap(const QPixmap &pixmap);
  void updateQrDisplay();
  void applyPreviewPalette();
  void refreshPreviewHtml();
  void applyLoadedItem(const ItemPtr &item,
                       const QVector<FittingPtr> &fittings);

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

  ItemPtr m_tempItemPtr;
  QVector<FittingPtr> m_tempFittings;

  enum class PreviewSource { None, CurrentItem, LastRead };
  PreviewSource m_previewSource{PreviewSource::None};
  ThemeMode m_themeMode{ThemeMode::VsDark};
};

#endif // CARDPAGEWGT_H
