#ifndef ITEMWGT_H
#define ITEMWGT_H

#include <QWidget>

namespace Ui {
class ItemWgt;
}

class ItemWgt : public QWidget
{
    Q_OBJECT

public:
    explicit ItemWgt(QWidget *parent = nullptr);
    ~ItemWgt();

private:
    Ui::ItemWgt *ui;
};

#endif // ITEMWGT_H
