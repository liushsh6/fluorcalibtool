#pragma once
#include "RoundedItemDelegate.hpp"
#include <QAbstractItemView>
#include <QApplication>
#include <QObject>
#include <QPointer>
#include <QTreeView>

/**
 * 自动为全应用的所有 QAbstractItemView（含 QListView/QTreeView/QTableView
 * 和 QComboBox::view()）安装圆角 Delegate。
 * - 已存在的视图：启动时遍历安装
 * - 动态新增的视图：通过事件过滤器自动安装
 */
class AppWideDelegateInstaller : public QObject {
  Q_OBJECT
public:
  explicit AppWideDelegateInstaller(QObject *parent = nullptr, int radius = 6,
                                    int inset = 2, int minRowHeight = 22)
      : QObject(parent), m_radius(radius), m_inset(inset),
        m_minRowHeight(minRowHeight) {
    qApp->installEventFilter(this);
    installForExisting();
  }

protected:
  bool eventFilter(QObject *obj, QEvent *ev) override {
    // 处理新创建/显示的视图
    if (ev->type() == QEvent::ChildAdded) {
      if (auto ce = static_cast<QChildEvent *>(ev); ce->added()) {
        if (auto *view = qobject_cast<QAbstractItemView *>(ce->child())) {
          apply(view);
        }
      }
    } else if (ev->type() == QEvent::Show) {
      if (auto *view = qobject_cast<QAbstractItemView *>(obj)) {
        apply(view);
      }
    }
    return QObject::eventFilter(obj, ev);
  }

private:
  void installForExisting() {
    for (QObject *w : qApp->allWidgets()) {
      if (auto *view = qobject_cast<QAbstractItemView *>(w)) {
        apply(view);
      }
    }
  }

  void apply(QAbstractItemView *view) {
    if (!view)
      return;
    // 已经装过就不重复
    if (view->property("__rounded_delegate_installed").toBool())
      return;

    // 装 delegate（使用父=视图，随视图销毁自动回收）
    view->setItemDelegate(
        new RoundedItemDelegate(view, m_radius, m_inset, m_minRowHeight));

    // 开启 hover（需要 mouseTracking）
    view->setMouseTracking(true);

    // 兼容 QTreeView 性能（可选）
    if (auto *tv = qobject_cast<QTreeView *>(view)) {
      tv->setUniformRowHeights(true); // 若行高相近可提升性能
    }

    view->setProperty("__rounded_delegate_installed", true);
  }

  int m_radius;
  int m_inset;
  int m_minRowHeight;
};
