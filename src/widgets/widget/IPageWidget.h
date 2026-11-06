#ifndef IPAGEWIDGET_H
#define IPAGEWIDGET_H

#include <QToolButton>
#include <QWidget>

#include "settings/SysCfg.h"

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
  IPageWidget(QWidget *parent = nullptr) : QWidget(parent) {
    connect(this, &IPageWidget::valueChange, this,
            [this]() { setItemDirty(true); });
  }

  void bindButton(QString text, QToolButton *btn) {
    m_text = text;
    m_bindBtn = btn;
    updateCaption();
  }
  void setValueChange() { emit valueChange(); }
  bool isChangeData() const { return m_changed; }
  void setItemDirty(bool dirty) {
    m_changed = dirty;
    updateCaption();
  }

  virtual void onEnter(EPageModel) {}
  virtual bool onLeave(EPageModel) { return true; }
  virtual void onLeaveCancelled() {}
  virtual void save() { setItemDirty(false); }
  virtual void giveUp() { setItemDirty(false); }
  virtual void applyTheme(ThemeMode) {}

signals:
  void valueChange();
  void changeEnable(bool on);
  void readyMessage(QString msg);

private:
  void updateCaption() {
    if (m_bindBtn)
      m_bindBtn->setText((m_changed ? "*" : "") + m_text);
  }
  bool m_changed = false;
  QString m_text;
  QToolButton *m_bindBtn = nullptr;
};

#endif // IPAGEWIDGET_H
