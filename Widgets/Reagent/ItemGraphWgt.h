#ifndef ITEMGRAPHWGT_H
#define ITEMGRAPHWGT_H

#include <QChartGlobal>
#include <QWidget>

#include "Database/Po/ItemPo.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

namespace Ui {
class ItemGraphWgt;
}

class ItemGraphWgt : public QWidget {
  Q_OBJECT

 public:
  explicit ItemGraphWgt(QWidget *parent = nullptr);
  ~ItemGraphWgt();

  void setItemPtr(ItemPtr itemPtr, ECalibrateMethod method);
  void saveItem();

  void setText(ECalibrateMethod method, std::vector<double> paramVect);
  void setGraph(ECalibrateMethod method,
                std::vector<std::pair<double, double>> points,
                std::vector<double> paramVect);

  auto paramsVect() { return m_paramsVect; }

 private:
  QString calParaStr(const std::vector<double> &paraVect,
                     const std::vector<QString> &paramNameVect);

 private:
  Ui::ItemGraphWgt *ui;

  ItemPtr m_itemPtr;
  // ECalibrateMethod m_calibMethod;
  std::vector<double> m_paramsVect;
};

#endif  // ITEMGRAPHWGT_H
