#include "MainWindow.h"

#include <QxModelView/QxModel.h>
#include <QxOrm_Impl.h>

#include "Database/Po/ItemGroupPo.h"
#include "ui_MainWindow.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow) {
  ui->setupUi(this);

  // qx::IxModel *pModel = new qx::QxModel<ItemGroupPo>();
  // pModel->qxFetchAll();
}

MainWindow::~MainWindow() { delete ui; }
