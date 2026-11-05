#include <QtTest>

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QListWidget>
#include <QTabWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>

#include "database/po/BindingPo.h"
#include "database/po/FittingPo.h"
#include "database/po/PeakPo.h"
#include "database/po/RangeProfilePo.h"
#include "database/po/SampTypePo.h"
#include "database/po/SubItemPo.h"
#include "database/store/ItemValidator.hpp"
#include "widgets/dialog/CalibrationConfigDlg.hpp"
#include "widgets/dialog/NewItemDlg.h"

class CalibrationConfigDlgTest : public QObject {
  Q_OBJECT
  static ItemPtr makeItem() {
    auto item = QSharedPointer<ItemPo>::create();
    item->m_id = -1;
    auto sub = QSharedPointer<SubItemPo>::create();
    sub->m_id = -1;
    sub->m_name = QStringLiteral("Target");
    sub->m_itemPtr = item;
    item->m_subItemPtrVect.append(sub);
    auto sample = QSharedPointer<SampTypePo>::create();
    sample->m_id = -1;
    sample->m_itemPtr = item;
    sample->m_sampType = SampType::WholeBlood;
    item->m_sampTypePtrVect.append(sample);
    auto curve = QSharedPointer<FittingPo>::create();
    curve->m_id = -1;
    curve->m_name = QStringLiteral("Curve");
    curve->m_itemPtr = item;
    item->m_fittingPtrVect.append(curve);
    auto profile = QSharedPointer<RangeProfilePo>::create();
    profile->m_id = -1;
    profile->m_name = QStringLiteral("Normal");
    profile->m_itemPtr = item;
    auto range = QSharedPointer<RangePo>::create();
    range->m_id = -1;
    range->m_rangeProfilePtr = profile;
    range->m_minValue = 0;
    range->m_maxValue = 100;
    range->m_isNormal = true;
    profile->m_rangePtrVect.append(range);
    item->m_rangeProfilePtrVect.append(profile);
    return item;
  }

private slots:
  void newItemDefaultsToOneSubItemAndPeakIntervals() {
    NewItemDlg dialog;
    auto *points = dialog.findChild<QSpinBox *>("sbxColle");
    QVERIFY(points);
    QCOMPARE(points->minimum(), 600);
    QCOMPARE(points->maximum(), 1000);
    points->setValue(1000);
    const auto item = dialog.getData();
    QVERIFY(item);
    QCOMPARE(item->m_collectingPoints, 1000u);
    QCOMPARE(item->m_subItemPtrVect.size(), 1);
    QCOMPARE(item->m_peakPtrVect.size(), 2);
    QCOMPARE(item->m_peakPtrVect.at(0)->m_startPos, 0u);
    QCOMPARE(item->m_peakPtrVect.at(0)->m_endPos, 100u);
    QCOMPARE(item->m_peakPtrVect.at(1)->m_startPos, 100u);
    QCOMPARE(item->m_peakPtrVect.at(1)->m_endPos, 200u);
  }

  void referenceEditorStopsAtSixRows() {
    NewItemDlg creator;
    auto item = creator.getData();
    BindingPtrVect removedBindings;
    RangeProfilePtrVect removedProfiles;
    RangePtrVect removedRanges;
    bool verified = false;
    QTimer::singleShot(0, [&] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto *table = dialog->findChild<QTableWidget *>("rangeRows");
      auto *add = dialog->findChild<QPushButton *>("btnAddRow");
      if (table && add) {
        verified = table->rowCount() == 6 && !add->isEnabled();
        add->click();
        verified = verified && table->rowCount() == 6;
      }
      dialog->reject();
    });
    QVERIFY(!calibration_ui::editConfiguration(
        item, removedBindings, removedProfiles, removedRanges, nullptr));
    QVERIFY(verified);
  }

  void referenceEditorDeletesOnlyLastRow() {
    NewItemDlg creator;
    auto item = creator.getData();
    BindingPtrVect removedBindings;
    RangeProfilePtrVect removedProfiles;
    RangePtrVect removedRanges;
    bool verified = false;
    QTimer::singleShot(0, [&] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto *table = dialog->findChild<QTableWidget *>("rangeRows");
      auto *add = dialog->findChild<QPushButton *>("btnAddRow");
      auto *remove = dialog->findChild<QPushButton *>("btnRemoveRow");
      if (!table || !add || !remove) { dialog->reject(); return; }
      verified = add->text() == QStringLiteral("添加参考范围") &&
                 remove->text() == QStringLiteral("删除尾行") &&
                 table->rowCount() == 6 && remove->isEnabled();
      if (!verified) { dialog->reject(); return; }
      // Selecting the first row must not change which row gets deleted.
      table->setCurrentCell(0, 0);
      remove->click();
      verified = table->rowCount() == 5 &&
                 table->item(0, 0)->text() == QStringLiteral("0") &&
                 table->item(4, 0)->text() == QStringLiteral("40") &&
                 add->isEnabled();
      // Deletion stops at one row, independently of any selection.
      while (table->rowCount() > 1) remove->click();
      verified = verified && table->rowCount() == 1 &&
                 !remove->isEnabled();
      remove->click();
      verified = verified && table->rowCount() == 1;
      add->click();
      verified = verified && table->rowCount() == 2 &&
                 remove->isEnabled();
      dialog->reject();
    });
    QVERIFY(!calibration_ui::editConfiguration(
        item, removedBindings, removedProfiles, removedRanges, nullptr));
    QVERIFY(verified);
  }

  void newItemHasHistoricalSixReferenceRanges() {
    NewItemDlg dialog;
    const auto item = dialog.getData(1);
    QVERIFY(item);
    QCOMPARE(item->m_rangeProfilePtrVect.size(), 1);
    const auto &ranges = item->m_rangeProfilePtrVect.first()->m_rangePtrVect;
    QCOMPARE(ranges.size(), 6);
    for (int i = 0; i < ranges.size(); ++i) {
      QVERIFY(ranges.at(i));
      QCOMPARE(ranges.at(i)->m_minValue, static_cast<float>(i * 10));
      QCOMPARE(ranges.at(i)->m_maxValue, static_cast<float>((i + 1) * 10));
      QCOMPARE(ranges.at(i)->m_isNormal, i == 0);
    }
  }

  void selectionCreatesSharedBinding() {
    auto item = makeItem();
    BindingPtrVect deletedBindings;
    RangeProfilePtrVect deletedProfiles;
    RangePtrVect deletedRanges;
    bool performed = false;
    QTimer::singleShot(0, [&] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto *tabs = dialog->findChild<QTabWidget *>("tabs");
      if (!tabs || tabs->currentIndex() != 0 ||
          tabs->tabText(0) != QStringLiteral("组合绑定")) {
        dialog->reject();
        return;
      }
      auto *table = dialog->findChild<QTableWidget *>("bindingMatrix");
      if (!table || table->rowCount() != 1) { dialog->reject(); return; }
      auto *fit = qobject_cast<QComboBox *>(table->cellWidget(0, 2));
      auto *range = qobject_cast<QComboBox *>(table->cellWidget(0, 3));
      if (!fit || !range) { dialog->reject(); return; }
      fit->setCurrentIndex(1);
      range->setCurrentIndex(1);
      performed = true;
      auto *buttons = dialog->findChild<QDialogButtonBox *>();
      if (buttons) buttons->button(QDialogButtonBox::Save)->click();
      else dialog->reject();
    });
    const bool saved = calibration_ui::editConfiguration(
        item, deletedBindings, deletedProfiles, deletedRanges, nullptr);
    QVERIFY(performed);
    QVERIFY(saved);
    QCOMPARE(item->m_bindingPtrVect.size(), 1);
    QVERIFY(item->m_bindingPtrVect.first()->m_fittingPtr ==
            item->m_fittingPtrVect.first());
    QVERIFY(item->m_bindingPtrVect.first()->m_rangeProfilePtr ==
            item->m_rangeProfilePtrVect.first());
    QVERIFY(deletedBindings.isEmpty() && deletedProfiles.isEmpty() &&
            deletedRanges.isEmpty());
  }

  void savePartiallyConfiguredBindings() {
    for (int side = 0; side < 2; ++side) {
      auto item = makeItem();
      BindingPtrVect deletedBindings;
      RangeProfilePtrVect deletedProfiles;
      RangePtrVect deletedRanges;
      bool selected = false;
      QTimer::singleShot(0, [&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog) return;
        auto *table = dialog->findChild<QTableWidget *>("bindingMatrix");
        auto *buttons = dialog->findChild<QDialogButtonBox *>();
        if (!table || !buttons || table->rowCount() != 1) {
          dialog->reject(); return;
        }
        auto *fit = qobject_cast<QComboBox *>(table->cellWidget(0, 2));
        auto *range = qobject_cast<QComboBox *>(table->cellWidget(0, 3));
        if (!fit || !range) { dialog->reject(); return; }
        fit->setCurrentIndex(side == 0 ? 1 : 0);
        range->setCurrentIndex(side == 1 ? 1 : 0);
        selected = true;
        buttons->button(QDialogButtonBox::Save)->click();
      });
      QVERIFY(calibration_ui::editConfiguration(
          item, deletedBindings, deletedProfiles, deletedRanges, nullptr));
      QVERIFY(selected);
      QCOMPARE(item->m_bindingPtrVect.size(), 1);
      const auto binding = item->m_bindingPtrVect.first();
      QCOMPARE(bool(binding->m_fittingPtr), side == 0);
      QCOMPARE(bool(binding->m_rangeProfilePtr), side == 1);
      QVERIFY(ItemValidator::check(item).isEmpty());
      QVERIFY(deletedBindings.isEmpty());
    }
  }

  void clearingOneSideKeepsTheOther() {
    auto item = makeItem();
    auto existing = QSharedPointer<BindingPo>::create();
    existing->m_id = 31;
    existing->m_itemPtr = item;
    existing->m_subItemPtr = item->m_subItemPtrVect.first();
    existing->m_sampTypePtr = item->m_sampTypePtrVect.first();
    existing->m_fittingPtr = item->m_fittingPtrVect.first();
    existing->m_rangeProfilePtr = item->m_rangeProfilePtrVect.first();
    item->m_bindingPtrVect.append(existing);
    BindingPtrVect deletedBindings;
    RangeProfilePtrVect deletedProfiles;
    RangePtrVect deletedRanges;
    QTimer::singleShot(0, [&] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto *table = dialog->findChild<QTableWidget *>("bindingMatrix");
      auto *buttons = dialog->findChild<QDialogButtonBox *>();
      if (!table || !buttons) { dialog->reject(); return; }
      auto *fit = qobject_cast<QComboBox *>(table->cellWidget(0, 2));
      if (!fit) { dialog->reject(); return; }
      fit->setCurrentIndex(0);
      buttons->button(QDialogButtonBox::Save)->click();
    });
    QVERIFY(calibration_ui::editConfiguration(
        item, deletedBindings, deletedProfiles, deletedRanges, nullptr));
    QCOMPARE(item->m_bindingPtrVect.size(), 1);
    QVERIFY(item->m_bindingPtrVect.first() == existing);
    QCOMPARE(existing->m_id, 31L);
    QVERIFY(!existing->m_fittingPtr);
    QVERIFY(existing->m_rangeProfilePtr == item->m_rangeProfilePtrVect.first());
    QVERIFY(ItemValidator::check(item).isEmpty());
    QVERIFY(deletedBindings.isEmpty());
  }

  void clearingBothSelectionsDeletesBinding() {
    auto item = makeItem();
    auto existing = QSharedPointer<BindingPo>::create();
    existing->m_id = 37;
    existing->m_itemPtr = item;
    existing->m_subItemPtr = item->m_subItemPtrVect.first();
    existing->m_sampTypePtr = item->m_sampTypePtrVect.first();
    existing->m_fittingPtr = item->m_fittingPtrVect.first();
    existing->m_rangeProfilePtr = item->m_rangeProfilePtrVect.first();
    item->m_bindingPtrVect.append(existing);
    BindingPtrVect deletedBindings;
    RangeProfilePtrVect deletedProfiles;
    RangePtrVect deletedRanges;
    QTimer::singleShot(0, [&] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto *table = dialog->findChild<QTableWidget *>("bindingMatrix");
      auto *buttons = dialog->findChild<QDialogButtonBox *>();
      if (!table || !buttons) { dialog->reject(); return; }
      auto *fit = qobject_cast<QComboBox *>(table->cellWidget(0, 2));
      auto *range = qobject_cast<QComboBox *>(table->cellWidget(0, 3));
      if (!fit || !range) { dialog->reject(); return; }
      fit->setCurrentIndex(0);
      range->setCurrentIndex(0);
      buttons->button(QDialogButtonBox::Save)->click();
    });
    QVERIFY(calibration_ui::editConfiguration(
        item, deletedBindings, deletedProfiles, deletedRanges, nullptr));
    QVERIFY(item->m_bindingPtrVect.isEmpty());
    QCOMPARE(deletedBindings.size(), 1);
    QVERIFY(deletedBindings.first() == existing);
    QVERIFY(ItemValidator::check(item).isEmpty());
  }

  void rangeEditorAllowsMultipleNormalRows() {
    auto item = makeItem();
    BindingPtrVect deletedBindings;
    RangeProfilePtrVect deletedProfiles;
    RangePtrVect deletedRanges;
    bool edited = false;
    QTimer::singleShot(0, [&] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto *tabs = dialog->findChild<QTabWidget *>("tabs");
      auto *index = dialog->findChild<QListWidget *>("referenceRangeLibrary");
      auto *table = dialog->findChild<QTableWidget *>("rangeRows");
      auto *add = dialog->findChild<QPushButton *>("btnAddRow");
      auto *buttons = dialog->findChild<QDialogButtonBox *>();
      if (!tabs || !index || !table || !add || !buttons ||
          index->count() != 1) {
        dialog->reject(); return;
      }
      tabs->setCurrentIndex(1);
      if (table->rowCount() != 1) { dialog->reject(); return; }
      add->click();
      if (table->rowCount() != 2) { dialog->reject(); return; }
      table->item(1, 0)->setText(QStringLiteral("100"));
      table->item(1, 1)->setText(QStringLiteral("200"));
      table->item(1, 2)->setText(QStringLiteral("High"));
      table->item(1, 3)->setCheckState(Qt::Checked);
      edited = true;
      buttons->button(QDialogButtonBox::Save)->click();
    });
    QVERIFY(calibration_ui::editConfiguration(
        item, deletedBindings, deletedProfiles, deletedRanges, nullptr));
    QVERIFY(edited);
    const auto &rows = item->m_rangeProfilePtrVect.first()->m_rangePtrVect;
    QCOMPARE(rows.size(), 2);
    QVERIFY(rows.at(0)->m_isNormal);
    QVERIFY(rows.at(1)->m_isNormal);
    QCOMPARE(rows.at(1)->m_minValue, 100.0f);
    QCOMPARE(rows.at(1)->m_maxValue, 200.0f);
  }

  void freshItemUsesHistoricalSixRanges() {
    auto item = makeItem();
    item->m_rangeProfilePtrVect.clear();
    BindingPtrVect deletedBindings;
    RangeProfilePtrVect deletedProfiles;
    RangePtrVect deletedRanges;
    bool verified = false;
    QTimer::singleShot(0, [&] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto *tabs = dialog->findChild<QTabWidget *>("tabs");
      auto *table = dialog->findChild<QTableWidget *>("rangeRows");
      auto *buttons = dialog->findChild<QDialogButtonBox *>();
      if (!tabs || !table || !buttons) { dialog->reject(); return; }
      tabs->setCurrentIndex(1);
      verified = table->rowCount() == 6 &&
                 table->item(0, 3)->checkState() == Qt::Checked;
      for (int i = 1; i < 6; ++i)
        verified = verified && table->item(i, 3)->checkState() == Qt::Unchecked;
      buttons->button(QDialogButtonBox::Save)->click();
    });
    QVERIFY(calibration_ui::editConfiguration(
        item, deletedBindings, deletedProfiles, deletedRanges, nullptr));
    QVERIFY(verified);
    QCOMPARE(item->m_rangeProfilePtrVect.size(), 1);
    const auto &rows = item->m_rangeProfilePtrVect.first()->m_rangePtrVect;
    QCOMPARE(rows.size(), 6);
    for (int i = 0; i < 6; ++i) {
      QCOMPARE(rows.at(i)->m_minValue, static_cast<float>(i * 10));
      QCOMPARE(rows.at(i)->m_maxValue, static_cast<float>((i + 1) * 10));
      QCOMPARE(rows.at(i)->m_isNormal, i == 0);
    }
  }

  void cancelLeavesDataUntouched() {
    auto item = makeItem();
    BindingPtrVect deletedBindings;
    RangeProfilePtrVect deletedProfiles;
    RangePtrVect deletedRanges;
    QTimer::singleShot(0, [] {
      if (auto *dialog =
              qobject_cast<QDialog *>(QApplication::activeModalWidget()))
        dialog->reject();
    });
    QVERIFY(!calibration_ui::editConfiguration(
        item, deletedBindings, deletedProfiles, deletedRanges, nullptr));
    QVERIFY(item->m_bindingPtrVect.isEmpty());
    QCOMPARE(item->m_rangeProfilePtrVect.size(), 1);
  }
};
QTEST_MAIN(CalibrationConfigDlgTest)
#include "CalibrationConfigDlgTest.moc"
