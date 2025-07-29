#include "CalibPageWgt.h"

#include <QBuffer>
#include <QDataStream>
#include <QLegendMarker>
#include <QLineSeries>
#include <QMessageBox>
#include <QValueAxis>

#include "magic_enum.hpp"
#include "ui_CalibPageWgt.h"

CalibPageWgt::CalibPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::CalibPageWgt) {
  ui->setupUi(this);
}

CalibPageWgt::~CalibPageWgt() { delete ui; }
