#ifndef CLIENTONLINEDLG_H
#define CLIENTONLINEDLG_H

#include <QDialog>
#include <optional>

#include "public/network/DeviceServer.h"

namespace Ui {
class ClientOnlineDlg;
}

class QListWidgetItem;
class ClientOnlineDlg : public QDialog {
  Q_OBJECT
public:
  explicit ClientOnlineDlg(QWidget *parent = nullptr);
  ~ClientOnlineDlg();

  static std::optional<ClientInfo> selectedClient();
  static bool hasSelectedClient();
  static std::optional<ClientInfo>
  clientBySerialNumber(const QString &serialNumber);

  void showEvent(QShowEvent *e) override;
  void hideEvent(QHideEvent *e) override;

private slots:
  void refreshClients();
  void onComboCurrentIndexChanged(int index);
  void onListCurrentItemChanged(QListWidgetItem *current,
                                QListWidgetItem *previous);

private:
  void selectByKey(const QString &key);
  void syncSelectionWidgets();

  static QString clientKey(const ClientInfo &client);
  static void normalizeSelection(const QList<ClientInfo> &clients);

private:
  Ui::ClientOnlineDlg *ui;
  static std::optional<ClientInfo> s_selectedClient;
};

#endif // CLIENTONLINEDLG_H
