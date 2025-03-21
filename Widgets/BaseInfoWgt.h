#ifndef BASEINFOWGT_H
#define BASEINFOWGT_H

#include <QWidget>

namespace Ui {
class BaseInfoWgt;
}

class BaseInfoWgt : public QWidget
{
    Q_OBJECT

public:
    explicit BaseInfoWgt(QWidget *parent = nullptr);
    ~BaseInfoWgt();

private:
    Ui::BaseInfoWgt *ui;
};

#endif // BASEINFOWGT_H
