#include "ClientOnlineDlg.h"

#include "ui_ClientOnlineDlg.h"

#include <QComboBox>
#include <QIcon>
#include <QListWidget>
#include <QListWidgetItem>
#include <QSignalBlocker>

std::optional<ClientInfo> ClientOnlineDlg::s_selectedClient;

namespace {

QString clientComboText(const ClientInfo &client) {
  const QString name = client.serialNumber.isEmpty() ? QObject::tr("未知设备")
                                                     : client.serialNumber;
  return QStringLiteral("%1(%2:%3)")
      .arg(name, client.ip.toString())
      .arg(client.sendPort);
}

QString clientListText(const ClientInfo &client) {
  const QString name = client.serialNumber.isEmpty() ? QObject::tr("未知设备")
                                                     : client.serialNumber;
  return QStringLiteral("%1:%2\n%3")
      .arg(client.ip.toString())
      .arg(client.sendPort)
      .arg(name);
}

} // namespace

ClientOnlineDlg::ClientOnlineDlg(QWidget *parent)
    : QDialog(parent), ui(new Ui::ClientOnlineDlg) {
  ui->setupUi(this);

  connect(&DeviceServer::instance(), &DeviceServer::clientsChanged, this,
          &ClientOnlineDlg::refreshClients);
  connect(ui->comboBox, qOverload<int>(&QComboBox::currentIndexChanged), this,
          &ClientOnlineDlg::onComboCurrentIndexChanged);
  connect(ui->listWidget, &QListWidget::currentItemChanged, this,
          &ClientOnlineDlg::onListCurrentItemChanged);

  refreshClients();
}

ClientOnlineDlg::~ClientOnlineDlg() { delete ui; }

std::optional<ClientInfo> ClientOnlineDlg::selectedClient() {
  const auto clients = DeviceServer::instance().clients();
  normalizeSelection(clients);
  return s_selectedClient;
}

bool ClientOnlineDlg::hasSelectedClient() {
  return selectedClient().has_value();
}

std::optional<ClientInfo>
ClientOnlineDlg::clientBySerialNumber(const QString &serialNumber) {
  const auto clients = DeviceServer::instance().clients();
  for (const auto &client : clients) {
    if (client.serialNumber == serialNumber)
      return client;
  }
  return std::nullopt;
}

void ClientOnlineDlg::showEvent(QShowEvent *e) {
  refreshClients();
  QDialog::showEvent(e);
}

void ClientOnlineDlg::hideEvent(QHideEvent *e) { QDialog::hideEvent(e); }

void ClientOnlineDlg::refreshClients() {
  QSignalBlocker comboBlocker(ui->comboBox);
  QSignalBlocker listBlocker(ui->listWidget);

  ui->comboBox->clear();
  ui->listWidget->clear();

  const auto clients = DeviceServer::instance().clients();
  normalizeSelection(clients);

  for (const auto &client : clients) {
    const QString key = clientKey(client);

    ui->comboBox->addItem(clientComboText(client), key);
    auto *item = new QListWidgetItem(clientListText(client));
    item->setIcon(QIcon(QString(":/Res/icon/%1.svg").arg(client.deviceType)));
    item->setData(Qt::UserRole, key);
    ui->listWidget->addItem(item);
  }

  syncSelectionWidgets();
}

void ClientOnlineDlg::onComboCurrentIndexChanged(int index) {
  if (index < 0)
    return;

  selectByKey(ui->comboBox->itemData(index).toString());
}

void ClientOnlineDlg::onListCurrentItemChanged(QListWidgetItem *current,
                                               QListWidgetItem *previous) {
  Q_UNUSED(previous)
  if (!current)
    return;

  selectByKey(current->data(Qt::UserRole).toString());
}

void ClientOnlineDlg::selectByKey(const QString &key) {
  const auto clients = DeviceServer::instance().clients();
  for (const auto &client : clients) {
    if (clientKey(client) == key) {
      s_selectedClient = client;
      break;
    }
  }

  normalizeSelection(clients);
  syncSelectionWidgets();
}

void ClientOnlineDlg::syncSelectionWidgets() {
  QSignalBlocker comboBlocker(ui->comboBox);
  QSignalBlocker listBlocker(ui->listWidget);

  const QString selectedKey =
      s_selectedClient ? clientKey(*s_selectedClient) : QString();

  ui->comboBox->setCurrentIndex(ui->comboBox->findData(selectedKey));
  for (int row = 0; row < ui->listWidget->count(); ++row) {
    QListWidgetItem *item = ui->listWidget->item(row);
    if (!item)
      continue;
    if (item->data(Qt::UserRole).toString() == selectedKey) {
      ui->listWidget->setCurrentItem(item);
      return;
    }
  }
  ui->listWidget->setCurrentItem(nullptr);
}

QString ClientOnlineDlg::clientKey(const ClientInfo &client) {
  if (!client.serialNumber.isEmpty())
    return QStringLiteral("sn:%1").arg(client.serialNumber);
  return QStringLiteral("ip:%1").arg(client.ip.toString());
}

void ClientOnlineDlg::normalizeSelection(const QList<ClientInfo> &clients) {
  if (s_selectedClient) {
    const QString selectedKey = clientKey(*s_selectedClient);
    for (const auto &client : clients) {
      if (clientKey(client) == selectedKey) {
        s_selectedClient = client;
        return;
      }
    }
  }

  if (clients.isEmpty()) {
    s_selectedClient.reset();
  } else {
    s_selectedClient = clients.first();
  }
}
