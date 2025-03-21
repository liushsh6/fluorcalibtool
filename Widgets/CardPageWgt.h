#ifndef CARDPAGEWGT_H
#define CARDPAGEWGT_H

#include <QWidget>

namespace Ui {
class CardPageWgt;
}

class CardPageWgt : public QWidget
{
    Q_OBJECT

public:
    explicit CardPageWgt(QWidget *parent = nullptr);
    ~CardPageWgt();

private:
    Ui::CardPageWgt *ui;
};

#endif // CARDPAGEWGT_H
