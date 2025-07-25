#include "MainWindow.h"

#include <QxModelView/QxModel.h>
#include <QxOrm_Impl.h>

// PAGE
#include "Widgets/Dialog/InstrConnDlg.h"
#include "Widgets/Dialog/LoginDlg.h"
#include "Widgets/Page/CalibPageWgt.h"
#include "Widgets/Page/CardPageWgt.h"
#include "Widgets/Page/DebugPageWgt.h"
#include "Widgets/Page/EditPageWgt.h"
#include "Widgets/Page/HomePageWgt.h"
#include "Widgets/Page/MeasPageWgt.h"
#include "ui_MainWindow.h"

// PO
#include "Database/Po/ItemPo.h"
#include "Database/Po/PeakPo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/FittingPo.h"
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

  ui->stackedWidget->addWidget(new HomePageWgt());
  ui->stackedWidget->addWidget(new EditPageWgt());
  ui->stackedWidget->addWidget(new MeasPageWgt());
  ui->stackedWidget->addWidget(new CalibPageWgt());
  ui->stackedWidget->addWidget(new CardPageWgt());
  ui->stackedWidget->addWidget(new DebugPageWgt());

  m_navBtnGroup = new QButtonGroup(this);
  m_navBtnGroup->addButton(ui->tbtnHome, EHome);
  m_navBtnGroup->addButton(ui->tbtnItem, EItem);
  m_navBtnGroup->addButton(ui->tbtnTest, ETest);
  m_navBtnGroup->addButton(ui->tbtnFitting, EFitting);
  m_navBtnGroup->addButton(ui->tbtnGenerate, EGenerate);
  m_navBtnGroup->addButton(ui->tbtnDebug, EDebug);
  connect(m_navBtnGroup, &QButtonGroup::idClicked, ui->stackedWidget,
          &QStackedWidget::setCurrentIndex);
}

MainWindow::~MainWindow() { delete ui; }
