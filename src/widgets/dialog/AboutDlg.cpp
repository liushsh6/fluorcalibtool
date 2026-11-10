#include "AboutDlg.h"

#include "ui_AboutDlg.h"
#include "version.hpp"
#include <QApplication>
#include <QClipboard>
#include <QIcon>

AboutDlg::AboutDlg(QWidget *parent)
    : QDialog(parent), ui(new Ui::AboutDlg) {
  ui->setupUi(this);
  ui->iconLabel->setPixmap(QIcon(QStringLiteral(":/Res/app_icon.png"))
                               .pixmap(64, 64));
  ui->versionLabel->setText(tr("版本 %1").arg(APP_VERSION_STR));
  connect(ui->copyVersionButton, &QPushButton::clicked, this, [this] {
    QApplication::clipboard()->setText(QString::fromLatin1(APP_VERSION_STR));
  });
  connect(ui->closeButton, &QPushButton::clicked, this, &QDialog::accept);
}

AboutDlg::~AboutDlg() { delete ui; }
