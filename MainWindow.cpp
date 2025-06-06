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

  // ─── 打开 SQLite 连接 ─────────────────────────────────────────────
  qx::QxSqlDatabase::getSingleton()->setDriverName("QSQLITE");
  qx::QxSqlDatabase::getSingleton()->setDatabaseName("./database.db");
  qx::QxSqlDatabase::getSingleton()->setHostName("localhost");
  qx::QxSqlDatabase::getSingleton()->setUserName("root");
  qx::QxSqlDatabase::getSingleton()->setPassword("");

  // ─── 用 QxOrm 建表 ───────────────────────────────────────────────────
  qx::dao::create_table<ItemGroupPo>();
  qx::dao::create_table<ItemPo>();
  qx::dao::create_table<SampPo>();
  qx::dao::create_table<SampTypePo>();
  qx::dao::create_table<PeakValuePo>();
  qx::dao::create_table<RangePo>();

  // ─── 读取触发器脚本并逐条执行 ─────────────────────────────────────────
  QSqlDatabase db = qx::QxSqlDatabase::getSingleton()->getDatabase();
  QSqlQuery query(db);

  // 1) 关闭外键约束
  if (!query.exec("PRAGMA foreign_keys = OFF")) {
    qCritical() << "执行 PRAGMA foreign_keys = OFF 失败："
                << query.lastError().text();
  }

  // 2) 创建 trg_item_group_delete
  if (!query.exec("CREATE TRIGGER IF NOT EXISTS trg_item_group_delete "
                  "AFTER DELETE ON t_item_group "
                  "FOR EACH ROW "
                  "BEGIN "
                  "  DELETE FROM t_item WHERE item_group_id = OLD.id; "
                  "  DELETE FROM t_samp_type WHERE item_group_id = OLD.id; "
                  "  DELETE FROM d_peak_value WHERE item_group_id = OLD.id; "
                  "END")) {
    qCritical() << "创建 trg_item_group_delete 失败："
                << query.lastError().text();
  }

  // 3) 创建 trg_item_delete
  if (!query.exec("CREATE TRIGGER IF NOT EXISTS trg_item_delete "
                  "AFTER DELETE ON t_item "
                  "FOR EACH ROW "
                  "BEGIN "
                  "  DELETE FROM t_range WHERE item_id = OLD.id; "
                  "  DELETE FROM d_samp WHERE item_id = OLD.id; "
                  "END")) {
    qCritical() << "创建 trg_item_delete 失败：" << query.lastError().text();
  }

  // 4) 创建 trg_samp_delete
  // if (!query.exec("CREATE TRIGGER IF NOT EXISTS trg_samp_delete "
  //                 "AFTER DELETE ON d_samp "
  //                 "FOR EACH ROW "
  //                 "BEGIN "
  //                 "  DELETE FROM d_peak_value WHERE samp_id = OLD.id; "
  //                 "END")) {
  //   qCritical() << "创建 trg_samp_delete 失败：" << query.lastError().text();
  // }

  // 5) 重新启用外键约束
  if (!query.exec("PRAGMA foreign_keys = ON")) {
    qCritical() << "执行 PRAGMA foreign_keys = ON 失败："
                << query.lastError().text();
  } else {
    qInfo() << "触发器创建成功并启用了外键约束。";
  }

  // ─── 其余 UI 初始化 ─────────────────────────────────────────────────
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
