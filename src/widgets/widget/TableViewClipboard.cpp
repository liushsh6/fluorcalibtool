#include "TableViewClipboard.h"

#include <QAbstractItemModel>
#include <QApplication>
#include <QClipboard>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QKeySequence>
#include <QTableView>

#include <algorithm>

TableViewClipboard::TableViewClipboard(QObject *parent) : QObject(parent) {}

void TableViewClipboard::install(QApplication *application) {
  if (application)
    application->installEventFilter(new TableViewClipboard(application));
}

bool TableViewClipboard::eventFilter(QObject *watched, QEvent *event) {
  if (event->type() == QEvent::Show) {
    QTableView *shownView = qobject_cast<QTableView *>(watched);
    if (shownView &&
        shownView->selectionBehavior() == QAbstractItemView::SelectItems)
      shownView->setSelectionMode(QAbstractItemView::ExtendedSelection);
  }
  if (event->type() != QEvent::KeyPress)
    return QObject::eventFilter(watched, event);

  // QTableView 的按键事件可能由自身或 viewport 接收；编辑器中的复制粘贴
  // 仍交给编辑器处理，保证单元格编辑时可以复制部分文本。
  QTableView *view = qobject_cast<QTableView *>(watched);
  if (!view) {
    QWidget *widget = qobject_cast<QWidget *>(watched);
    QWidget *parent = widget ? widget->parentWidget() : nullptr;
    view = qobject_cast<QTableView *>(parent);
    if (!view || watched != view->viewport())
      return QObject::eventFilter(watched, event);
  }

  QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
  if (keyEvent->matches(QKeySequence::Copy)) {
    const QString text = selectedText(view);
    if (!text.isEmpty())
      QApplication::clipboard()->setText(text);
    return !text.isEmpty();
  }
  if (keyEvent->matches(QKeySequence::Paste) &&
      view->editTriggers() != QAbstractItemView::NoEditTriggers) {
    return paste(view);
  }
  return QObject::eventFilter(watched, event);
}

QString TableViewClipboard::selectedText(QTableView *view) {
  QItemSelectionModel *selection = view ? view->selectionModel() : nullptr;
  QAbstractItemModel *model = view ? view->model() : nullptr;
  if (!selection || !model || !selection->hasSelection())
    return {};

  QModelIndexList indexes = selection->selectedIndexes();
  indexes.erase(std::remove_if(indexes.begin(), indexes.end(),
                               [view](const QModelIndex &index) {
                                 return view->isColumnHidden(index.column());
                               }),
                indexes.end());
  if (indexes.isEmpty())
    return {};

  int firstRow = indexes.constFirst().row();
  int lastRow = firstRow;
  int firstColumn = indexes.constFirst().column();
  int lastColumn = firstColumn;
  for (const QModelIndex &index : indexes) {
    firstRow = std::min(firstRow, index.row());
    lastRow = std::max(lastRow, index.row());
    firstColumn = std::min(firstColumn, index.column());
    lastColumn = std::max(lastColumn, index.column());
  }

  QStringList rows;
  for (int row = firstRow; row <= lastRow; ++row) {
    QStringList columns;
    for (int column = firstColumn; column <= lastColumn; ++column) {
      if (view->isColumnHidden(column))
        continue;
      const QModelIndex index = model->index(row, column);
      columns.append(selection->isSelected(index)
                         ? index.data(Qt::DisplayRole).toString()
                         : QString());
    }
    rows.append(columns.join(QChar('\t')));
  }
  return rows.join(QChar('\n'));
}

bool TableViewClipboard::paste(QTableView *view) {
  return pasteText(view, QApplication::clipboard()->text());
}

QList<QStringList> TableViewClipboard::parseText(const QString &clipboardText) {
  if (clipboardText.isEmpty())
    return {};
  QString text = clipboardText;
  text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
  text.replace(QChar('\r'), QChar('\n'));
  if (text.endsWith(QChar('\n')))
    text.chop(1);
  QList<QStringList> rows;
  for (const auto &row : text.split(QChar('\n'), Qt::KeepEmptyParts))
    rows.append(row.split(QChar('\t'), Qt::KeepEmptyParts));
  return rows;
}

bool TableViewClipboard::pasteText(QTableView *view, const QString &text) {
  return pasteCells(view, parseText(text));
}

bool TableViewClipboard::pasteCells(QTableView *view, const QList<QStringList> &rows) {
  QAbstractItemModel *model = view ? view->model() : nullptr;
  if (!model || rows.isEmpty())
    return false;

  QModelIndex anchor = view->currentIndex();
  if (view->selectionModel() && view->selectionModel()->hasSelection()) {
    const QModelIndexList indexes = view->selectionModel()->selectedIndexes();
    if (!indexes.isEmpty()) {
      int firstRow = indexes.constFirst().row();
      int firstColumn = indexes.constFirst().column();
      for (const QModelIndex &index : indexes) {
        firstRow = std::min(firstRow, index.row());
        firstColumn = std::min(firstColumn, index.column());
      }
      anchor = model->index(firstRow, firstColumn);
    }
  }
  if (!anchor.isValid())
    anchor = model->index(0, 0);
  if (!anchor.isValid() || !anchor.flags().testFlag(Qt::ItemIsEditable))
    return false;

  bool changed = false;
  for (int rowOffset = 0; rowOffset < rows.size(); ++rowOffset) {
    const int row = anchor.row() + rowOffset;
    if (row >= model->rowCount())
      break;
    const auto &columns = rows.at(rowOffset);
    for (int columnOffset = 0; columnOffset < columns.size(); ++columnOffset) {
      const int column = anchor.column() + columnOffset;
      if (column >= model->columnCount())
        break;
      const QModelIndex index = model->index(row, column);
      if (index.flags().testFlag(Qt::ItemIsEditable))
        changed =
            model->setData(index, columns.at(columnOffset), Qt::EditRole) ||
            changed;
    }
  }
  return changed;
}
