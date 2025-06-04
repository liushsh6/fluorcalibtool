#include "MainWindow.h"

#include <QxModelView/QxModel.h>
#include <QxOrm_Impl.h>

// PAGE
#include "Widgets/Dialog/InstrConnDlg.h"
#include "Widgets/Dialog/LoginDlg.h"
#include "Widgets/Page/CalibPageWgt.h"
#include "Widgets/Page/CardPageWgt.h"
#include "Widgets/Page/EditPageWgt.h"
#include "Widgets/Page/HomePageWgt.h"
#include "Widgets/Page/MeasPageWgt.h"
#include "ui_MainWindow.h"

// PO
#include "Database/Po/CalibDataPo.h"
#include "Database/Po/ItemGroupPo.h"
#include "Database/Po/ItemPo.h"
#include "Database/Po/PeakValuePo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SampPo.h"
#include "Middle/Control/MainCtrl.h"

// Comm
#include "Middle/Service/DataSrv.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow) {
  ui->setupUi(this);

  setWindowTitle(
      QString("%1(%2)").arg(windowTitle()).arg(MainCtrl::instance().version()));

  resize(1450, 900);

  MainCtrl::instance().setMainWin(this);
  this->enNavButton(false);

  qx::QxSqlDatabase::getSingleton()->setDriverName("QSQLITE");
  qx::QxSqlDatabase::getSingleton()->setDatabaseName("./database.db");
  qx::QxSqlDatabase::getSingleton()->setHostName("localhost");
  qx::QxSqlDatabase::getSingleton()->setUserName("root");
  qx::QxSqlDatabase::getSingleton()->setPassword("");

  qx::dao::create_table<ItemGroupPo>();
  qx::dao::create_table<ItemPo>();
  qx::dao::create_table<SampPo>();
  qx::dao::create_table<SampTypePo>();
  qx::dao::create_table<PeakValuePo>();
  qx::dao::create_table<RangePo>();
  // qx::dao::create_table<CalibDataPo>();

  ui->stackedWidget->addWidget(new HomePageWgt());
  ui->stackedWidget->addWidget(m_editPageWgt = new EditPageWgt());
  ui->stackedWidget->addWidget(new MeasPageWgt());
  ui->stackedWidget->addWidget(m_calibPageWgt = new CalibPageWgt());
  ui->stackedWidget->addWidget(new CardPageWgt());

  m_navBtnGroup = new QButtonGroup(this);
  m_navBtnGroup->addButton(ui->tbtnHome, SB_Home);
  m_navBtnGroup->addButton(ui->tbtnEdit, SB_Edit);
  m_navBtnGroup->addButton(ui->tbtnMeasure, SB_Test);
  m_navBtnGroup->addButton(ui->tbtnCalib, SB_Calib);
  m_navBtnGroup->addButton(ui->tbtnCard, SB_Card);
  connect(m_navBtnGroup, &QButtonGroup::idClicked, ui->stackedWidget,
          &QStackedWidget::setCurrentIndex);

  // ui->tbtnEdit->setVisible(false);
  // ui->tbtnCalib->setVisible(false);
  // ui->tbtnMeasure->setVisible(false);

  connect(&LoginDlg::instance(), &LoginDlg::levelOneLogin, this, [=]() {
    ui->tbtnEdit->setVisible(true);
    ui->tbtnCalib->setVisible(true);
    ui->tbtnMeasure->setVisible(true);
  });
  connect(&LoginDlg::instance(), &LoginDlg::levelTowLogin, this, [=]() {
    ui->tbtnEdit->setVisible(true);
    ui->tbtnCalib->setVisible(true);
    ui->tbtnMeasure->setVisible(false);
  });
  connect(&LoginDlg::instance(), &LoginDlg::loginlogout, this, [=](bool on) {
    if (on == false) {
      ui->tbtnEdit->setVisible(false);
      ui->tbtnCalib->setVisible(false);
      ui->tbtnMeasure->setVisible(false);
    }
  });
}

MainWindow::~MainWindow() { delete ui; }

void MainWindow::setSideBarText(SideBar sideBar, QString text) {
  m_navBtnGroup->button(sideBar)->setText(text);
}

void MainWindow::enNavButton(bool en) {
  ui->tbtnEdit->setEnabled(en);
  ui->tbtnCalib->setEnabled(en);
  ui->tbtnCard->setEnabled(en);
  ui->tbtnMeasure->setEnabled(en);
}

QStatusBar *MainWindow::bar() { return this->statusBar(); }

void MainWindow::on_actionInstr_triggered() { InstrConnDlg::instance().exec(); }

void MainWindow::on_actionLogin_triggered() { LoginDlg::instance().exec(); }

void MainWindow::on_actionLogout_triggered() {
  LoginDlg::instance().onLogout();
  ui->tbtnHome->setChecked(true);
  ui->stackedWidget->setCurrentIndex(0);
}
