#pragma once

#include <QObject>
#include <QString>

class QApplication;
class QEvent;
class QTableView;

// 为应用内所有 QTableView 提供与 Excel 兼容的批量复制、粘贴能力。
class TableViewClipboard : public QObject {
public:
  static void install(QApplication *application);

protected:
  bool eventFilter(QObject *watched, QEvent *event) override;

private:
  explicit TableViewClipboard(QObject *parent = nullptr);

  static QString selectedText(QTableView *view);
  static bool paste(QTableView *view);
};
