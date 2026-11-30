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

  // Generate or apply TSV text without accessing the OS clipboard.
  static QString selectedText(QTableView *view);
  static bool pasteText(QTableView *view, const QString &text);

protected:
  bool eventFilter(QObject *watched, QEvent *event) override;

private:
  explicit TableViewClipboard(QObject *parent = nullptr);

  static bool paste(QTableView *view);
};
