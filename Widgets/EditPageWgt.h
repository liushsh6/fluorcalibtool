#ifndef EDITPAGEWGT_H
#define EDITPAGEWGT_H

#include <QWidget>

namespace Ui {
class EditPageWgt;
}

class EditPageWgt : public QWidget
{
    Q_OBJECT

public:
    explicit EditPageWgt(QWidget *parent = nullptr);
    ~EditPageWgt();

private:
    Ui::EditPageWgt *ui;
};

#endif // EDITPAGEWGT_H
