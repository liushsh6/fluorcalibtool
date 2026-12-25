#include "edition.hpp"
#include "widgets/guide/GuideController.h"
#include "widgets/dialog/NewItemDlg.h"
#include "widgets/widget/IPageWidget.h"
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QTest>
#include <QVBoxLayout>

class GuideControllerTest : public QObject {
  Q_OBJECT
private slots:
  void navigationAndExit() {
    QWidget host;
    host.resize(1000, 600);
    auto *layout = new QVBoxLayout(&host);
    auto *pages = new QStackedWidget(&host);
    layout->addWidget(pages);
    for (int i = EHome; i <= EGenerate; ++i) {
      auto *page = new QWidget;
      auto *target = new QPushButton("Target", page);
      target->setObjectName(i == EHome ? (FLUORCALIBTOOL_LITE ? "btnImportQr" : "btnAdd") : "groupBox");
      target->setGeometry(20, 20, 120, 35);
      pages->addWidget(page);
    }
    bool hasProject = false;
    bool allowNavigation = true;
    GuideController guide(&host, pages, [&](int page) {
      if (!allowNavigation) return false;
      pages->setCurrentIndex(page);
      return true;
    }, [&] { return hasProject; });
    host.show();
    QCoreApplication::processEvents();
    guide.start();
    auto *card = host.findChild<QFrame *>("guideCard");
    auto *next = card->findChild<QPushButton *>("guideNext");
    auto *previous = card->findChild<QPushButton *>("guidePrevious");
    auto *exit = card->findChild<QPushButton *>("guideExit");
    auto *notice = card->findChild<QLabel *>("guideNotice");
    auto *overlay = host.findChild<QWidget *>("guideOverlay");
    QVERIFY(guide.isRunning());
    QVERIFY(overlay->testAttribute(Qt::WA_TransparentForMouseEvents));
    next->click();
    QCOMPARE(pages->currentIndex(), int(EHome));
    // A new project dialog carries the same first step without obscuring its form.
    {
      NewItemDlg dialog(&host);
      auto *hint = dialog.findChild<QLabel *>("lblGuide");
      QVERIFY(hint);
      QVERIFY(hint->isHidden());
      guide.prepareNewItemDialog(&dialog);
      QVERIFY(!hint->isHidden());
      QVERIFY(!hint->text().isEmpty());
      dialog.open();
      QTRY_VERIFY(card->isHidden());
      QVERIFY(guide.isRunning());
      QVERIFY(hint->isVisible());
      dialog.reject();
      QTRY_VERIFY(card->isVisible());
      QVERIFY(guide.isRunning());
      QCOMPARE(pages->currentIndex(), int(EHome));
    }
    next->click();
    QCOMPARE(pages->currentIndex(), int(EHome));
    QVERIFY(!notice->text().isEmpty());
    hasProject = true;
    allowNavigation = false;
    next->click();
    QCOMPARE(pages->currentIndex(), int(EHome));
    allowNavigation = true;
    next->click();
    QCOMPARE(pages->currentIndex(), int(FLUORCALIBTOOL_LITE ? ETest : EItem));
    previous->click();
    QCOMPARE(pages->currentIndex(), int(EHome));
    exit->click();
    QVERIFY(!guide.isRunning());
    QVERIFY(card->isHidden());
    QVERIFY(overlay->isHidden());
    {
      NewItemDlg dialog(&host);
      guide.prepareNewItemDialog(&dialog);
      QVERIFY(dialog.findChild<QLabel *>("lblGuide")->isHidden());
    }
    guide.start();
    QVERIFY(guide.isRunning());
    guide.stop();
  }
};
QTEST_MAIN(GuideControllerTest)
#include "GuideControllerTest.moc"
