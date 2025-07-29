#include "MainWindow.h"

#include <QxModelView/QxModel.h>
#include <QxOrm_Impl.h>

// PAGE
#include "Public/NetWork/TcpSocket.h"
#include "Widgets/Dialog/InstrConnDlg.h"
#include "Widgets/Dialog/LoginDlg.h"
#include "Widgets/Page/CalibPageWgt.h"
#include "Widgets/Page/CardPageWgt.h"
#include "Widgets/Page/DebugPageWgt.h"
#include "Widgets/Page/HomePageWgt.h"
#include "Widgets/Page/ItemPageWgt.h"
#include "Widgets/Page/MeasPageWgt.h"
#include "ui_MainWindow.h"

// PO
#include "Database/Po/FittingPo.h"
#include "Database/Po/ItemPo.h"
#include "Database/Po/PeakPo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SubItemPo.h"
#include "Middle/Control/MainCtrl.h"

// Comm
#include "Middle/Service/DataSrv.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow) {
  ui->setupUi(this);

  resize(1480, 870);
  setWindowTitle(
      QString("%1(%2)").arg(windowTitle()).arg(MainCtrl::instance().version()));

  this->createDb();
  this->createPages();
  this->initStatusBar();
}

MainWindow::~MainWindow() { delete ui; }

void MainWindow::createDb() {
  qx::QxSqlDatabase::getSingleton()->setDriverName("QSQLITE");
  qx::QxSqlDatabase::getSingleton()->setDatabaseName("database.db");

  qx::dao::create_table<ItemPo>();
  qx::dao::create_table<SubItemPo>();
  qx::dao::create_table<SampTypePo>();
  qx::dao::create_table<PeakPo>();
  qx::dao::create_table<RangePo>();
  qx::dao::create_table<FittingPo>();

  QSqlDatabase db = qx::QxSqlDatabase::getSingleton()->getDatabase();
  QSqlQuery query(db);

  // 1) 创建 trg_item_delete
  if (!query.exec("CREATE TRIGGER IF NOT EXISTS trg_item_delete "
                  "AFTER DELETE ON t_item "
                  "FOR EACH ROW "
                  "BEGIN "
                  "  DELETE FROM t_sub_item WHERE item_id = OLD.id; "
                  "  DELETE FROM t_samp_type WHERE item_id = OLD.id; "
                  "  DELETE FROM d_peak WHERE item_id = OLD.id; "
                  "END")) {
    qCritical() << "create trg_item_delete fail:" << query.lastError().text();
  }

  // 2) 创建 trg_sub_item_delete
  if (!query.exec("CREATE TRIGGER IF NOT EXISTS trg_sub_item_delete "
                  "AFTER DELETE ON t_sub_item "
                  "FOR EACH ROW "
                  "BEGIN "
                  "  DELETE FROM t_range WHERE sub_item_id = OLD.id; "
                  "  DELETE FROM d_fitting WHERE sub_item_id = OLD.id; "
                  "END")) {
    qCritical() << "create trg_sub_item_delete fail:"
                << query.lastError().text();
  }

  // 3) 创建 trg_samp_type_delete
  if (!query.exec("CREATE TRIGGER IF NOT EXISTS trg_samp_type_delete "
                  "AFTER DELETE ON t_samp_type "
                  "FOR EACH ROW "
                  "BEGIN "
                  "  DELETE FROM d_fitting WHERE samp_type_id = OLD.id; "
                  "END;"))  // 记得加分号
  {
    qCritical() << "create trg_samp_type_delete fail:"
                << query.lastError().text();
  }
}

void MainWindow::createPages() {
  HomePageWgt *homePage = new HomePageWgt();
  ItemPageWgt *itemPage = new ItemPageWgt();
  MeasPageWgt *measurePage = new MeasPageWgt();
  CalibPageWgt *calibPage = new CalibPageWgt();
  CardPageWgt *cardPage = new CardPageWgt();
  DebugPageWgt *debugPage = new DebugPageWgt();

  ui->stackedWidget->addWidget(homePage);
  ui->stackedWidget->addWidget(itemPage);
  ui->stackedWidget->addWidget(measurePage);
  ui->stackedWidget->addWidget(calibPage);
  ui->stackedWidget->addWidget(cardPage);
  ui->stackedWidget->addWidget(debugPage);

  connect(homePage, &HomePageWgt::hasSelectRow, this, [=](int row) {
    bool isOK = (row != -1);
    ui->tbtnItem->setEnabled(isOK);
    ui->tbtnTest->setEnabled(isOK);
    ui->tbtnFitting->setEnabled(isOK);
    ui->tbtnGenerate->setEnabled(isOK);
  });
  connect(itemPage, &ItemPageWgt::valueChange, this,
          [=]() { ui->tbtnItem->setText(tr("*项目 ")); });
  connect(measurePage, &MeasPageWgt::valueChange, this,
          [=]() { ui->tbtnTest->setText(tr("*实验 ")); });
  connect(calibPage, &CalibPageWgt::valueChange, this,
          [=]() { ui->tbtnFitting->setText(tr("*拟合 ")); });

  m_navBtnGroup = new QButtonGroup(this);
  m_navBtnGroup->addButton(ui->tbtnHome, EHome);
  m_navBtnGroup->addButton(ui->tbtnItem, EItem);
  m_navBtnGroup->addButton(ui->tbtnTest, ETest);
  m_navBtnGroup->addButton(ui->tbtnFitting, EFitting);
  m_navBtnGroup->addButton(ui->tbtnGenerate, EGenerate);
  m_navBtnGroup->addButton(ui->tbtnDebug, EDebug);
  connect(m_navBtnGroup, &QButtonGroup::idClicked, this, [&](int idx) {
    auto next = static_cast<EPageModel>(idx);
    auto last = static_cast<EPageModel>(ui->stackedWidget->currentIndex());

    if (auto exitPage =
            dynamic_cast<IPageWidget *>(ui->stackedWidget->currentWidget())) {
      exitPage->onLeave(next);
    }
    ui->stackedWidget->setCurrentIndex(idx);
    if (auto enterPage =
            dynamic_cast<IPageWidget *>(ui->stackedWidget->currentWidget())) {
      enterPage->onEnter(last);
    }
  });
}

void MainWindow::initStatusBar() {
  m_netLed = new ClickableLabel;
  connect(m_netLed, &ClickableLabel::clicked, this,
          &MainWindow::on_actionNet_triggered);

  connect(&TcpSocket::instance(), &TcpSocket::stateChanged, this,
          [&](QAbstractSocket::SocketState sta) {
            if (QAbstractSocket::ConnectedState == sta) {
              m_netLed->setStatus(true);
            } else if (QAbstractSocket::UnconnectedState == sta) {
              m_netLed->setStatus(false);
            }
          });

  ui->statusBar->addPermanentWidget(new QLabel(tr("服务器:")));
  ui->statusBar->addPermanentWidget(m_netLed);
}

void MainWindow::on_actionSave_triggered() {
  auto itemPage =
      dynamic_cast<ItemPageWgt *>(ui->stackedWidget->currentWidget());
  if (itemPage) {
    itemPage->save();
    ui->tbtnItem->setText(tr("项目"));
    return;
  }

  auto measPage =
      dynamic_cast<MeasPageWgt *>(ui->stackedWidget->currentWidget());
  if (measPage) {
    measPage->save();
    ui->tbtnItem->setText(tr("实验"));
    return;
  }

  auto calibPage =
      dynamic_cast<CalibPageWgt *>(ui->stackedWidget->currentWidget());
  if (calibPage) {
    calibPage->save();
    ui->tbtnItem->setText(tr("拟合"));
    return;
  }
}

void MainWindow::on_actionNet_triggered() { InstrConnDlg::instance().exec(); }
