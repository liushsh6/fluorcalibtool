#pragma once

#include "middle/service/ItemEditSession.h"
#include "widgets/widget/IPageWidget.h"
#include <QApplication>
#include <QCoreApplication>
#include <QMessageBox>
#include <QPushButton>

enum class ModuleLeaveAction { Leave, Save, Discard, ContinueEditing };

// Committing the focused delegate before validation also covers toolbar saves
// and programmatic navigation, which do not necessarily move keyboard focus.
inline void finishActiveEditor(QWidget *page) {
  auto *editor = QApplication::focusWidget();
  if (editor && (editor == page || page->isAncestorOf(editor)))
    editor->clearFocus();
}

inline ModuleLeaveAction promptModuleLeave(QWidget *parent,
                                           const QString &error, bool dirty,
                                           const QString &continueText = {}) {
  if (error.isEmpty() && !dirty)
    return ModuleLeaveAction::Leave;
  const bool valid = error.isEmpty();
  QMessageBox box(
      valid ? QMessageBox::Question : QMessageBox::Warning,
      QCoreApplication::translate("ModuleEditGuard", "提示"),
      valid ? QCoreApplication::translate("ModuleEditGuard", "是否保存更改？")
            : error,
      QMessageBox::Discard | QMessageBox::Cancel, parent);
  if (valid) {
    box.addButton(QMessageBox::Save);
    box.button(QMessageBox::Save)
        ->setText(QCoreApplication::translate("ModuleEditGuard", "保存更改"));
  }
  box.button(QMessageBox::Discard)
      ->setText(QCoreApplication::translate("ModuleEditGuard", "放弃更改"));
  box.button(QMessageBox::Cancel)
      ->setText(continueText.isEmpty()
                    ? QCoreApplication::translate("ModuleEditGuard", "继续编辑")
                    : continueText);
  box.setDefaultButton(valid ? QMessageBox::Save : QMessageBox::Cancel);
  box.setEscapeButton(QMessageBox::Cancel);
  for (auto *button : box.buttons())
    button->setMinimumWidth(button->sizeHint().width());
  switch (box.exec()) {
  case QMessageBox::Save:
    return ModuleLeaveAction::Save;
  case QMessageBox::Discard:
    return ModuleLeaveAction::Discard;
  default:
    return ModuleLeaveAction::ContinueEditing;
  }
}

inline bool commitModuleDocument(QWidget *parent) {
  auto &session = ItemEditSession::instance();
  if (!session.hasItem())
    return true;
  QString error;
  if (session.commit(&error))
    return true;
  QMessageBox::warning(
      parent, QCoreApplication::translate("ModuleEditGuard", "保存失败"),
      error);
  return false;
}

// Each page validates once; the save/discard decision is shared by all modules.
inline bool finishModuleEditing(IPageWidget *page, const QString &error,
                                bool dirty, bool leaving,
                                const QString &continueText = {}) {
  const auto action = !leaving && error.isEmpty()
                          ? ModuleLeaveAction::Save
                          : promptModuleLeave(page, error, dirty, continueText);
  switch (action) {
  case ModuleLeaveAction::Leave:
    return true;
  case ModuleLeaveAction::Save:
    if (!commitModuleDocument(page))
      return false;
    page->setItemDirty(false);
    return true;
  case ModuleLeaveAction::Discard:
    page->giveUp();
    return leaving;
  case ModuleLeaveAction::ContinueEditing:
    return false;
  }
  return false;
}
