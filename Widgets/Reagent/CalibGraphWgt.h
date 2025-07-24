#ifndef CALIBGRAPHWGT_H
#define CALIBGRAPHWGT_H

#include <QChartGlobal>
#include <QWidget>

#include "Database/Po/SubItemPo.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

namespace Ui {
class CalibGraphWgt;
}

class CalibGraphWgt : public QWidget {
  Q_OBJECT

 public:
  explicit CalibGraphWgt(QWidget *parent = nullptr);
  ~CalibGraphWgt();

  void setTitle(QString title);
  void setSampPtr(SampPtr sampPtr);
  void saveSamp();

  void setText(ECalibrateMethod method, std::vector<double> paramVect);
  void setGraph(ECalibrateMethod method, QVector<double> slobVect,
                QVector<double> reacVect, std::vector<double> paramVect);

  auto paramsVect() { return m_paramsVect; }

 private:
  QString calParaStr(const std::vector<double> &paraVect,
                     const std::vector<QString> &paramNameVect);

 private:
  Ui::CalibGraphWgt *ui;

  SampPtr m_sampPtr;
  std::vector<double> m_paramsVect;
};

#endif  // CALIBGRAPHWGT_H
