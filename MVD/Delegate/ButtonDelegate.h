#ifndef BUTTONDELEGATE_H
#define BUTTONDELEGATE_H

#include <QObject>

class ButtonDelegate : public QObject
{
    Q_OBJECT
public:
    explicit ButtonDelegate(QObject *parent = nullptr);

signals:
};

#endif // BUTTONDELEGATE_H
