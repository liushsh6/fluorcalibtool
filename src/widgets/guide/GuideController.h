#pragma once
#include <QObject>
#include <QString>
#include <QVector>
#include <functional>

class QWidget;
class QLabel;
class QPushButton;
class QFrame;
class QTimer;
class QShortcut;
class QStackedWidget;
class NewItemDlg;

class GuideController : public QObject {
  Q_OBJECT
public:
  using Navigate = std::function<bool(int)>;
  using HasProject = std::function<bool()>;
  GuideController(QWidget *host, QStackedWidget *pages, Navigate navigate,
                  HasProject hasProject);
  void start();
  void stop();
  void prepareNewItemDialog(NewItemDlg *dialog);
  bool isRunning() const { return m_running; }

signals:
  void manualRequested();

private:
  struct Step {
    int page;
    const char *target;
    QString title;
    QString description;
  };
  void advance(int direction);
  void returnToStep();
  void refresh();
  void updateText();
  QWidget *resolveTarget() const;

  QWidget *m_host;
  QStackedWidget *m_pages;
  Navigate m_navigate;
  HasProject m_hasProject;
  QWidget *m_overlay;
  QFrame *m_card;
  QLabel *m_progress;
  QLabel *m_title;
  QLabel *m_description;
  QLabel *m_notice;
  QPushButton *m_previous;
  QPushButton *m_next;
  QPushButton *m_exit;
  QPushButton *m_return;
  QPushButton *m_manual;
  QTimer *m_timer;
  QShortcut *m_escape;
  QVector<Step> m_steps;
  int m_index = -1;
  bool m_running = false;
  bool m_navigating = false;
};
