#ifndef CALIBPAGEWGT_H
#define CALIBPAGEWGT_H

#include <QWidget>

namespace Ui {
class CalibPageWgt;
}

class CalibPageWgt : public QWidget
{
    Q_OBJECT

public:
    explicit CalibPageWgt(QWidget *parent = nullptr);
    ~CalibPageWgt();

private:
    Ui::CalibPageWgt *ui;
};

#endif // CALIBPAGEWGT_H
