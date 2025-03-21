#include "MainWindow.h"

#include <QxModelView/QxModel.h>
#include <QxOrm_Impl.h>

#include "Widgets/CalibPageWgt.h"
#include "Widgets/CardPageWgt.h"
#include "Widgets/EditPageWgt.h"
#include "Widgets/HomePageWgt.h"
#include "ui_MainWindow.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow) {
  ui->setupUi(this);

  ui->stackedWidget->addWidget(new HomePageWgt());
  ui->stackedWidget->addWidget(new EditPageWgt());
  ui->stackedWidget->addWidget(new CalibPageWgt());
  ui->stackedWidget->addWidget(new CardPageWgt());

  m_navBtnGroup = new QButtonGroup(this);
  m_navBtnGroup->addButton(ui->tbtnHome, 0);
  m_navBtnGroup->addButton(ui->tbtnEdit, 1);
  m_navBtnGroup->addButton(ui->tbtnCalib, 2);
  m_navBtnGroup->addButton(ui->tbtnCard, 3);
  connect(m_navBtnGroup, &QButtonGroup::idClicked, ui->stackedWidget,
          &QStackedWidget::setCurrentIndex);
}

MainWindow::~MainWindow() { delete ui; }
