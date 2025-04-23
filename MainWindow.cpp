#include "MainWindow.h"

#include <QxModelView/QxModel.h>
#include <QxOrm_Impl.h>

// PAGE
#include "Widgets/Dialog/InstrConnDlg.h"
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
#include "Middle/Control/MainCtrl.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow) {
  ui->setupUi(this);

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
  qx::dao::create_table<CalibDataPo>();
  qx::dao::create_table<PeakValuePo>();
  qx::dao::create_table<RangePo>();

  ui->stackedWidget->addWidget(new HomePageWgt());
  ui->stackedWidget->addWidget(new EditPageWgt());
  ui->stackedWidget->addWidget(new MeasPageWgt());
  ui->stackedWidget->addWidget(new CalibPageWgt());
  ui->stackedWidget->addWidget(new CardPageWgt());

  m_navBtnGroup = new QButtonGroup(this);
  m_navBtnGroup->addButton(ui->tbtnHome, 0);
  m_navBtnGroup->addButton(ui->tbtnEdit, 1);
  m_navBtnGroup->addButton(ui->tbtnMeasure, 2);
  m_navBtnGroup->addButton(ui->tbtnCalib, 3);
  m_navBtnGroup->addButton(ui->tbtnCard, 4);
  connect(m_navBtnGroup, &QButtonGroup::idClicked, ui->stackedWidget,
          &QStackedWidget::setCurrentIndex);

  // ui->tbtnEdit->setEnabled(false);
  // ui->tbtnCalib->setEnabled(false);
  // ui->tbtnCard->setEnabled(false);

  QByteArray buf = "123456";
  LOG_DEBUG << buf.left(2);
  // LOG_DEBUG << "=========" << buf << buf.mid(0, 5) << buf.mid(4, 5) << buf;
}

MainWindow::~MainWindow() { delete ui; }

void MainWindow::enNavButton(bool en) {
  ui->tbtnEdit->setEnabled(en);
  ui->tbtnCalib->setEnabled(en);
  ui->tbtnCard->setEnabled(en);
  ui->tbtnMeasure->setEnabled(en);
}

QStatusBar *MainWindow::bar() { return this->statusBar(); }

void MainWindow::on_actionInstr_triggered() { InstrConnDlg::instance().exec(); }
