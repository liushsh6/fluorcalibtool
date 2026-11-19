#include "widgets/widget/StripRangeWgt.h"
#include <QFocusEvent>
#include <QMouseEvent>
#include <QtTest>

class StripRangeWgtTest : public QObject {
  Q_OBJECT

  static void move(StripRangeWgt &strip, QPoint point) {
    QMouseEvent event(QEvent::MouseMove, point, Qt::NoButton, Qt::LeftButton,
                      Qt::NoModifier);
    QApplication::sendEvent(&strip, &event);
  }
  static void prepare(StripRangeWgt &strip) {
    strip.resize(680, 96);
    strip.setData(600, {{20, 100}, {220, 300}});
    strip.setEditable(true);
    strip.show();
    strip.setFocus();
    QTest::qWait(1);
  }

private slots:
  void dragPreviewsAndCommitsOnce() {
    StripRangeWgt strip;
    prepare(strip);
    QSignalSpy previews(&strip, &StripRangeWgt::rangePreviewed);
    QSignalSpy commits(&strip, &StripRangeWgt::rangeCommitted);
    QTest::mousePress(&strip, Qt::LeftButton, {}, {100, 50});
    move(strip, {145, 50});
    move(strip, {190, 50});
    QCOMPARE(previews.count(), 2);
    QVERIFY(commits.isEmpty());
    QCOMPARE(previews.last(), QVariantList({0, 120, 200}));
    QTest::mouseRelease(&strip, Qt::LeftButton, {}, {190, 50});
    QCOMPARE(commits.count(), 1);
    QCOMPARE(commits.first(), previews.last());
  }
  void commitCanRefreshCanonicalData() {
    StripRangeWgt strip;
    prepare(strip);
    QSignalSpy commits(&strip, &StripRangeWgt::rangeCommitted);
    connect(&strip, &StripRangeWgt::rangeCommitted, &strip,
            [&](int, int start, int end) {
              strip.setData(600, {{start, end}, {220, 300}});
            });
    QTest::mousePress(&strip, Qt::LeftButton, {}, {100, 50});
    move(strip, {190, 50});
    QTest::mouseRelease(&strip, Qt::LeftButton, {}, {190, 50});
    QTest::keyClick(&strip, Qt::Key_Right);
    QCOMPARE(commits.count(), 2);
    QCOMPARE(commits.last(), QVariantList({0, 121, 201}));
  }
  void cancelledDragRestoresPreview_data() {
    QTest::addColumn<int>("cancel");
    QTest::newRow("escape") << 0;
    QTest::newRow("focus-out") << 1;
    QTest::newRow("hide") << 2;
    QTest::newRow("disable-editing") << 3;
    QTest::newRow("replace-data") << 4;
  }
  void cancelledDragRestoresPreview() {
    QFETCH(int, cancel);
    StripRangeWgt strip;
    prepare(strip);
    QSignalSpy previews(&strip, &StripRangeWgt::rangePreviewed);
    QSignalSpy commits(&strip, &StripRangeWgt::rangeCommitted);
    QTest::mousePress(&strip, Qt::LeftButton, {}, {100, 50});
    move(strip, {190, 50});
    switch (cancel) {
    case 0:
      QTest::keyClick(&strip, Qt::Key_Escape);
      break;
    case 1: {
      QFocusEvent event(QEvent::FocusOut);
      QApplication::sendEvent(&strip, &event);
      break;
    }
    case 2:
      strip.hide();
      break;
    case 3:
      strip.setEditable(false);
      break;
    case 4:
      strip.setData(600, {{25, 105}, {225, 305}});
      break;
    }
    QCOMPARE(previews.count(), 2);
    QCOMPARE(previews.last(), QVariantList({0, 20, 100}));
    QTest::mouseRelease(&strip, Qt::LeftButton, {}, {190, 50});
    QVERIFY(commits.isEmpty());
  }
  void handlesAndKeyboardRespectBounds() {
    StripRangeWgt strip;
    prepare(strip);
    QSignalSpy commits(&strip, &StripRangeWgt::rangeCommitted);
    // Left handle, then right handle. Search bounds are inclusive of 0..600.
    QTest::mousePress(&strip, Qt::LeftButton, {}, {64, 50});
    move(strip, {0, 50});
    QTest::mouseRelease(&strip, Qt::LeftButton, {}, {0, 50});
    QCOMPARE(commits.last(), QVariantList({0, 0, 100}));
    QTest::mousePress(&strip, Qt::LeftButton, {}, {136, 50});
    move(strip, {680, 50});
    QTest::mouseRelease(&strip, Qt::LeftButton, {}, {680, 50});
    QCOMPARE(commits.last(), QVariantList({0, 0, 600}));
    const int count = commits.count();
    QTest::keyClick(&strip, Qt::Key_Left);
    QCOMPARE(commits.count(), count);
    QTest::keyClick(&strip, Qt::Key_Right, Qt::ControlModifier);
    QCOMPARE(commits.last(), QVariantList({0, 1, 600}));
    QTest::keyClick(&strip, Qt::Key_Left, Qt::AltModifier | Qt::ShiftModifier);
    QCOMPARE(commits.last(), QVariantList({0, 1, 590}));
  }
  void clickAndRoundTripDoNotRecompute() {
    StripRangeWgt strip;
    prepare(strip);
    QSignalSpy commits(&strip, &StripRangeWgt::rangeCommitted);
    QTest::mouseClick(&strip, Qt::LeftButton, {}, {100, 50});
    QTest::mousePress(&strip, Qt::LeftButton, {}, {100, 50});
    move(strip, {190, 50});
    move(strip, {100, 50});
    QTest::mouseRelease(&strip, Qt::LeftButton, {}, {100, 50});
    QVERIFY(commits.isEmpty());
  }
};

QTEST_MAIN(StripRangeWgtTest)
#include "StripRangeWgtTest.moc"
