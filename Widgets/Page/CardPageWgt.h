#ifndef CARDPAGEWGT_H
#define CARDPAGEWGT_H

#include <QTimer>
#include <QWidget>

#include "CardReader/CardReader.h"
#include "Database/Po/ItemGroupPo.h"

namespace Ui {
class CardPageWgt;
}

class CardPageWgt : public QWidget {
  Q_OBJECT

 public:
  explicit CardPageWgt(QWidget *parent = nullptr);
  ~CardPageWgt();

  void showEvent(QShowEvent *e) override;
  void hideEvent(QHideEvent *e) override;

 private slots:
  void testCard();
  void readData(QByteArray buf);
  void onReaderCardSta(HXW523::CardStatus sta);

 private slots:
  void on_tbtnRefreshPort_clicked();

  void on_btnOpenSerial_clicked();

  void on_btnWriteCard_clicked();

  void on_btnReadCard_clicked();

  void on_btnGenerateQRcode_clicked();

  void on_btnSaveQRcode_clicked();

  void on_btnBrowserClear_clicked();

  void on_btnSave_clicked();

  void on_btnReagentQRcode_clicked();

 private:
  void setSerialControlsEnabled(bool enabled);
  void showStatusMessage(const QString &message);
  QString getStatusMessage(HXW523::CardStatus status) const;

 private:
  void serialOpen();
  void serialClose();
  void readOpen();
  void readClose();
  void writeOpen();
  void writeClose();

 private:
  Ui::CardPageWgt *ui;

  ItemGroupPtr m_curIgPtr;

  enum {
    Idle,
    WriteReady,
    Write,
    ReadReady,
    Read,
  } m_curSta = Idle;
  QTimer *m_cardTimer;
  QByteArray m_dataBuffer;
  QByteArray m_cardUid;

  quint16 m_cardTime;
  QPixmap m_qrCode;
};

#endif  // CARDPAGEWGT_H
