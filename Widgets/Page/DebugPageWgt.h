#ifndef DEBUGPAGEWGT_H
#define DEBUGPAGEWGT_H

#include <QChartGlobal>
#include <QWidget>

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

namespace Ui {
class DebugPageWgt;
}

class DebugPageWgt : public QWidget {
  Q_OBJECT

 public:
  explicit DebugPageWgt(QWidget *parent = nullptr);
  ~DebugPageWgt();

 private:
  Ui::DebugPageWgt *ui;
};

#endif  // DEBUGPAGEWGT_H
