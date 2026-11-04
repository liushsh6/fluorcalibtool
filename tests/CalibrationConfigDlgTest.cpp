#include <QtTest>

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>

#include "database/po/CalibrationBindingPo.h"
#include "database/po/FittingPo.h"
#include "database/po/RangeProfilePo.h"
#include "database/po/SampTypePo.h"
#include "database/po/SubItemPo.h"
#include "widgets/dialog/CalibrationConfigDlg.hpp"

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
  void selectionCreatesSharedBinding() {
    auto item = makeItem();
    CalibrationBindingPtrVect deletedBindings;
    RangeProfilePtrVect deletedProfiles;
    RangePtrVect deletedRanges;
    bool performed = false;
    QTimer::singleShot(0, [&] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto *table = dialog->findChild<QTableWidget *>("calibrationBindingMatrix");
      if (!table || table->rowCount() != 1) { dialog->reject(); return; }
      auto *fit = qobject_cast<QComboBox *>(table->cellWidget(0, 2));
      auto *range = qobject_cast<QComboBox *>(table->cellWidget(0, 3));
      auto *factor = qobject_cast<QDoubleSpinBox *>(table->cellWidget(0, 4));
      if (!fit || !range || !factor) { dialog->reject(); return; }
      fit->setCurrentIndex(1);
      range->setCurrentIndex(1);
      factor->setValue(3.0);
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
    QCOMPARE(item->m_bindingPtrVect.first()->m_dilutionFactor, 3.0);
    QVERIFY(deletedBindings.isEmpty() && deletedProfiles.isEmpty() &&
            deletedRanges.isEmpty());
  }

  void cancelLeavesDataUntouched() {
    auto item = makeItem();
    CalibrationBindingPtrVect deletedBindings;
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
