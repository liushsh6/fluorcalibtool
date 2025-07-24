#include "EditPageWgt.h"

#include <QChartView>
#include <QGraphicsPixmapItem>
#include <QGraphicsProxyWidget>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QMessageBox>
#include <QSplineSeries>
#include <QStandardItemModel>
#include <QTableWidget>

#include "Widgets/Reagent/ItemEditWgt.h"
#include "ui_EditPageWgt.h"

EditPageWgt::EditPageWgt(QWidget *parent)
    : QWidget(parent), ui(new Ui::EditPageWgt) {
  ui->setupUi(this);

  ui->tabWidget->addTab(new ItemEditWgt, tr("T1"));
  ui->tabWidget->addTab(new ItemEditWgt, tr("T2"));
  ui->tabWidget->addTab(new ItemEditWgt, tr("T3"));
}

EditPageWgt::~EditPageWgt() { delete ui; }
