#ifndef ITEMGROUPDELEGATE_H
#define ITEMGROUPDELEGATE_H

#include <QObject>

class ItemGroupDelegate : public QObject
{
    Q_OBJECT
public:
    explicit ItemGroupDelegate(QObject *parent = nullptr);

signals:
};

#endif // ITEMGROUPDELEGATE_H
