#ifndef DEBUGPAGEWGT_H
#define DEBUGPAGEWGT_H

#include <QChartGlobal>
#include <QWidget>

#include "Widgets/Widget/IPageWidget.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

namespace Ui {
class DebugPageWgt;
}

class DebugPageWgt : public IPageWidget {
  Q_OBJECT

 public:
  explicit DebugPageWgt(QWidget *parent = nullptr);
  ~DebugPageWgt();

 private:
  Ui::DebugPageWgt *ui;
};

#endif  // DEBUGPAGEWGT_H
