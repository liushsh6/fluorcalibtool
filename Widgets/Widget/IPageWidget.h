#ifndef IPAGEWIDGET_H
#define IPAGEWIDGET_H

#include <QWidget>

enum EPageModel {
  EHome = 0,
  EItem,
  ETest,
  EFitting,
  EGenerate,
  EDebug,
};

class IPageWidget : public QWidget {
  Q_OBJECT
 public:
  IPageWidget(QWidget* parent = nullptr) : QWidget(parent) {}

  virtual void onEnter(EPageModel) {}
  virtual void onLeave(EPageModel) {}
  virtual void save() {}

 signals:
  void valueChange();
};

#endif  // IPAGEWIDGET_H
