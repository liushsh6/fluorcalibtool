#ifndef IPAGEWIDGET_H
#define IPAGEWIDGET_H

#include <QToolButton>
#include <QWidget>

#include "Settings/SysCfg.h"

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
  IPageWidget(QWidget* parent = nullptr) : QWidget(parent) {
    connect(this, &IPageWidget::valueChange, this,
            [=]() { m_bindBtn->setText("*" + m_text); });
  }

  void bindButton(QString text, QToolButton* btn) {
    m_text = text;
    m_bindBtn = btn;
  }
  void setValueChange() { emit valueChange(); }
  bool isChangeData() { return m_bindBtn->text().contains("*"); }

  virtual void onEnter(EPageModel) {}
  virtual void onEnter(EPageModel, QVariant) {}
  virtual bool onLeave(EPageModel) { return true; }
  virtual void save() { m_bindBtn->setText(m_text); }
  virtual void giveUp() { m_bindBtn->setText(m_text); }
  virtual void applyTheme(ThemeMode) {}

 signals:
  void valueChange();
  void changeEnable(bool on);
  void readyMessage(QString msg);

  void switchPage(int pageId, QVariant var);

 private:
  QString m_text;
  QToolButton* m_bindBtn = nullptr;
};

#endif  // IPAGEWIDGET_H
