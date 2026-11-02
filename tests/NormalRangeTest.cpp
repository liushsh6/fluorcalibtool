#include <QtTest>
#include <QMessageBox>
#include <QPushButton>
#include <QTableView>
#include <QTimer>

#include "database/codec/Package.hpp"
#include "database/po/NormalRange.h"
#include "widgets/widget/SubItemWgt.h"

class NormalRangeTest : public QObject {
  Q_OBJECT

  static SubItemPtr makeSubItem(int count = 3) {
    auto sub = QSharedPointer<SubItemPo>::create();
    sub->m_id = -1;
    for (int i = 0; i < count; ++i) {
      auto range = QSharedPointer<RangePo>::create();
      range->m_id = -1;
      range->m_minValue = i * 10;
      range->m_maxValue = (i + 1) * 10;
      range->m_label = QString::number(i);
      range->m_subItemPtr = sub;
      sub->m_rangePtrVect.append(range);
    }
    return sub;
  }

private slots:
  void checkboxIsExclusiveAndRequired() {
    auto sub = makeSubItem();
    SubItemWgt widget;
    widget.setSubItemPtr(sub);
    auto *table = widget.findChild<QTableView *>("tableVRange");
    QVERIFY(table);
    auto *model = table->model();
    QCOMPARE(model->columnCount(), 4);
    QVERIFY(widget.normalRangeIsInvalid());

    QVERIFY(model->setData(model->index(1, 3), Qt::Checked, Qt::CheckStateRole));
    QCOMPARE(normal_range::count(sub->m_rangePtrVect), 1);
    QVERIFY(sub->m_rangePtrVect[1]->m_isNormal);
    QVERIFY(!widget.normalRangeIsInvalid());

    QVERIFY(model->setData(model->index(2, 3), Qt::Checked, Qt::CheckStateRole));
    QCOMPARE(normal_range::count(sub->m_rangePtrVect), 1);
    QVERIFY(!sub->m_rangePtrVect[1]->m_isNormal);
    QVERIFY(sub->m_rangePtrVect[2]->m_isNormal);
    QCOMPARE(model->data(model->index(1, 3), Qt::CheckStateRole).toInt(),
             int(Qt::Unchecked));

    QVERIFY(model->setData(model->index(2, 3), Qt::Unchecked, Qt::CheckStateRole));
    QCOMPARE(model->data(model->index(2, 3), Qt::CheckStateRole).toInt(),
             int(Qt::Checked));
    QCOMPARE(normal_range::count(sub->m_rangePtrVect), 1);
  }

  void deletionAndRestorationPreserveSelection() {
    auto sub = makeSubItem();
    QVERIFY(normal_range::select(sub->m_rangePtrVect, 1));
    SubItemWgt widget;
    widget.setSubItemPtr(sub);
    auto *table = widget.findChild<QTableView *>("tableVRange");
    auto *add = widget.findChild<QPushButton *>("btnAdd");
    auto *del = widget.findChild<QPushButton *>("btnMinus");
    QVERIFY(table && add && del);

    del->click();
    QCOMPARE(sub->m_rangePtrVect.size(), 2);
    QCOMPARE(normal_range::count(sub->m_rangePtrVect), 1);
    add->click();
    QCOMPARE(sub->m_rangePtrVect.size(), 3);
    QVERIFY(!sub->m_rangePtrVect[2]->m_isNormal);

    table->model()->setData(table->model()->index(2, 3), Qt::Checked,
                            Qt::CheckStateRole);
    QTimer::singleShot(0, [] {
      if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
        box->accept();
    });
    del->click();
    QCOMPARE(sub->m_rangePtrVect.size(), 3);
    QCOMPARE(normal_range::count(sub->m_rangePtrVect), 1);
    QVERIFY(sub->m_rangePtrVect[2]->m_isNormal);
  }

  void protobufRoundTripAndInvalidInputs() {
    auto item = QSharedPointer<ItemPo>::create();
    item->m_id = -1;
    item->m_serialNumber = 1;
    item->m_collectingPoints = 600;
    auto sub = makeSubItem();
    sub->m_itemPtr = item;
    item->m_subItemPtrVect.append(sub);

    item_io::QtPackage codec;
    item_io::ProtoMessage proto;
    QVERIFY(!codec.toProto(item, {}, proto));
    QVERIFY(normal_range::select(sub->m_rangePtrVect, 1));
    QVERIFY(codec.toProto(item, {}, proto));
    QCOMPARE(proto.item().subitems(0).ranges(1).isnormal(), true);

    ItemPtr decoded;
    QVector<FittingPtr> fits;
    QVERIFY(codec.fromProto(proto, decoded, fits));
    QVERIFY(decoded);
    QCOMPARE(normal_range::count(decoded->m_subItemPtrVect[0]->m_rangePtrVect), 1);
    QVERIFY(decoded->m_subItemPtrVect[0]->m_rangePtrVect[1]->m_isNormal);

    sub->m_rangePtrVect[0]->m_isNormal = true;
    QVERIFY(!codec.toProto(item, {}, proto));
    sub->m_rangePtrVect[0]->m_isNormal = false;
    sub->m_rangePtrVect[1]->m_isNormal = false;
    QVERIFY(!codec.toProto(item, {}, proto));
  }
};

QTEST_MAIN(NormalRangeTest)
#include "NormalRangeTest.moc"
