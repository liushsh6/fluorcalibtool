#include "edition.hpp"
#include "MainWindow.h"

#include <cstdlib>

#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QJsonDocument>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QSaveFile>
#include <QTimer>
#include <QVersionNumber>
#include <QPainter>
#include <QPalette>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QSvgRenderer>
#include <QToolButton>
#include <QUrl>

#include "public/network/DeviceServer.h"
#include "public/settings/AppPaths.h"
#include "public/utils/HelpSupport.h"
#include "ui_MainWindow.h"
#include "version.hpp"
#include "widgets/dialog/AboutDlg.h"
#include "widgets/dialog/NewItemDlg.h"
#include "widgets/guide/GuideController.h"
#include "widgets/dialog/ClientOnlineDlg.h"
#include "widgets/dialog/LoginDlg.h"
#include "widgets/page/CalibPageWgt.h"
#include "widgets/page/CardPageWgt.h"
#include "widgets/page/DebugPageWgt.h"
#include "widgets/page/HomePageWgt.h"
#include "widgets/page/ItemPageWgt.h"
#include "widgets/page/MeasPageWgt.h"
#include "widgets/widget/StripRangeWgt.h"

#include "database/store/DatabaseInitializer.hpp"
#include "database/store/ItemRepository.h"
#include <QDateTime>
#include <QFileInfo>
#include "middle/service/ItemEditSession.h"

namespace {
bool isDocumentPage(int page) {
  return page == EItem || page == EFitting || page == ETest ||
         page == EGenerate;
}
QString saveArchivePath(QWidget *parent, const QString &title,
                        const QString &suggested, const QString &filter,
                        const QString &suffix) {
  QFileDialog dialog(parent, title, suggested, filter);
  dialog.setAcceptMode(QFileDialog::AcceptSave);
  dialog.setFileMode(QFileDialog::AnyFile);
  dialog.setDefaultSuffix(suffix);
  if (dialog.exec() != QDialog::Accepted) return {};
  return dialog.selectedFiles().value(0);
}
} // namespace

Logger *MainWindow::g_log = nullptr;

#ifdef Q_OS_WIN
#include <dwmapi.h>
#include <windows.h>

#pragma comment(lib, "dwmapi.lib")

// 最简单：暗色就开深色标题栏，Win11 会额外吃到颜色
static void applyWindowsTitlebar(QWidget *w, bool dark) {
  if (!w)
    return;
  HWND hwnd = (HWND)w->winId();

  // 1) Win10 能吃到的：开/关沉浸式暗标题栏
  const BOOL useDark = dark ? TRUE : FALSE;
  DwmSetWindowAttribute(hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &useDark,
                        sizeof(useDark));

  // 2) Win11 能吃到的：真正的标题栏颜色 + 字色
  if (dark) {
    // Windows 标题栏颜色使用 BGR 顺序。
    const DWORD caption = 0x0020221C;
    DwmSetWindowAttribute(hwnd, 35 /*DWMWA_CAPTION_COLOR*/, &caption,
                          sizeof(caption));
    const DWORD text = 0x00FFFFFF;
    DwmSetWindowAttribute(hwnd, 36 /*DWMWA_TEXT_COLOR*/, &text, sizeof(text));
  } else {
    const DWORD autoColor = 0xFFFFFFFF;
    DwmSetWindowAttribute(hwnd, 35 /*DWMWA_CAPTION_COLOR*/, &autoColor,
                          sizeof(autoColor));
    DwmSetWindowAttribute(hwnd, 36 /*DWMWA_TEXT_COLOR*/, &autoColor,
                          sizeof(autoColor));
  }
}

// —— 全局事件过滤器：任何新顶层窗口一 show 就给它涂上 ——
class WinTitlebarFilter : public QObject {
public:
  explicit WinTitlebarFilter(QObject *parent = nullptr) : QObject(parent) {}

  void setDark(bool dark) {
    if (m_dark == dark)
      return;
    m_dark = dark;
    // 当前已经存在的所有顶层窗口也刷一遍
    for (QWidget *w : qApp->topLevelWidgets()) {
      if (w && w->isWindow())
        applyWindowsTitlebar(w, m_dark);
    }
  }

protected:
  bool eventFilter(QObject *obj, QEvent *ev) override {
    // 只要有窗口 show 出来/拿到 winId，就给它刷一下
    if (ev->type() == QEvent::Show || ev->type() == QEvent::WinIdChange) {
      QWidget *w = qobject_cast<QWidget *>(obj);
      if (w && w->isWindow())
        applyWindowsTitlebar(w, m_dark);
    }
    return QObject::eventFilter(obj, ev);
  }

private:
  bool m_dark = false;
};

// 全局一个即可
static WinTitlebarFilter *g_titlebarFilter = nullptr;

#endif

MainWindow::MainWindow(QWidget *parent, const QString &dataDirectory)
    : QMainWindow(parent), ui(new Ui::MainWindow) {
  ui->setupUi(this);

  this->createTs();
  this->createUi();
  this->createSet();
  this->createDb(dataDirectory);
  this->createPages();
  this->applyEditionUi();
  this->initStatusBar();
  m_guide = new GuideController(centralWidget(), ui->stackedWidget,
      [this](int page) {
        switchPage(page);
        return ui->stackedWidget->currentIndex() == page;
      }, [] { return ItemEditSession::instance().hasItem(); });
  connect(m_guide, &GuideController::manualRequested, this,
          &MainWindow::on_actionUserManual_triggered);
  auto *homePage = qobject_cast<HomePageWgt *>(ui->stackedWidget->widget(EHome));
  connect(homePage, &HomePageWgt::newItemDialogPrepared, m_guide,
          &GuideController::prepareNewItemDialog);
}

MainWindow::~MainWindow() { delete ui; }

void MainWindow::on_actionOnboarding_triggered() { m_guide->start(); }

void MainWindow::createUi() {
  // resize(1480, 920);
  setMinimumSize(1480, 850);
  setWindowTitle(QString("%1(%2)").arg(windowTitle()).arg(APP_VERSION_STR));
#if FLUORCALIBTOOL_LITE
  setWindowTitle(windowTitle() + QStringLiteral(" - Lite"));
#endif

#ifdef Q_OS_WIN
  if (!g_titlebarFilter) {
    g_titlebarFilter = new WinTitlebarFilter(qApp);
    qApp->installEventFilter(g_titlebarFilter);
  }
#endif

  setupThemeMenu();
}

void MainWindow::createSet() {
  // Resolve the user log path after main() sets the application identity.
  if (!g_log)
    g_log = new Logger();
  LogCfg cfg;
  cfg::App::instance().read(cfg);

  g_log->setMaxLineSize(cfg.m_maxLineNum);
  g_log->setMaxLogNum(cfg.m_maxFileNum);
  g_log->setMaxStgSize(cfg.m_maxStgSize);
  qInstallMessageHandler(MainWindow::logFunc);
  qInfo() << "Application started, version:" << QCoreApplication::applicationVersion();
}

void MainWindow::createDb(const QString &dataDirectory) {
  QString error;
  const QString path = app::prepareDataFile("database_v2.db", dataDirectory);
  m_databasePath = path;
  if (!DatabaseInitializer::createTables(path, &error)) {
    qCritical("Failed to initialize V2 database");
    QMessageBox dialog(QMessageBox::Critical, tr("数据库初始化失败"),
                       tr("错误原因：%1\n\n"
                          "如果数据库结构不兼容，请备份并删除以下数据库文件，"
                          "然后重新启动软件。\n\n"
                          "%2\n\n"
                          "注意：删除数据库将清除原有项目及测量数据。")
                           .arg(error, QDir::toNativeSeparators(path)),
                       QMessageBox::Ok);
    dialog.setTextFormat(Qt::PlainText);
    dialog.exec();
    std::exit(EXIT_FAILURE);
  }
  qInfo() << "Database initialized";
}

void MainWindow::createPages() {
  HomePageWgt *homePage = new HomePageWgt();
  ItemPageWgt *itemPage = new ItemPageWgt();
  MeasPageWgt *measurePage = new MeasPageWgt();
  CalibPageWgt *calibPage = new CalibPageWgt();
  CardPageWgt *cardPage = new CardPageWgt();
  DebugPageWgt *debugPage = new DebugPageWgt();

  homePage->bindButton(tr("主页"), ui->tbtnHome);
  itemPage->bindButton(tr("项目"), ui->tbtnItem);
  measurePage->bindButton(tr("实验"), ui->tbtnTest);
  calibPage->bindButton(tr("拟合"), ui->tbtnFitting);
  cardPage->bindButton(tr("生成"), ui->tbtnGenerate);
  debugPage->bindButton(tr("调试"), ui->tbtnDebug);

  ui->stackedWidget->addWidget(homePage);
  ui->stackedWidget->addWidget(itemPage);
  ui->stackedWidget->addWidget(measurePage);
  ui->stackedWidget->addWidget(calibPage);
  ui->stackedWidget->addWidget(cardPage);
  ui->stackedWidget->addWidget(debugPage);

  auto refreshItemState = [this] {
    auto &session = ItemEditSession::instance();
    const bool enabled = session.hasItem();
    for (const int pageId : {EItem, ETest, EFitting, EGenerate}) {
      if (auto *page =
              qobject_cast<IPageWidget *>(ui->stackedWidget->widget(pageId)))
        page->setItemDirty(page == ui->stackedWidget->currentWidget() &&
                           session.isDirty());
    }
    ui->tbtnItem->setEnabled(enabled && !FLUORCALIBTOOL_LITE);
    ui->tbtnTest->setEnabled(enabled);
    ui->tbtnFitting->setEnabled(enabled);
    ui->tbtnGenerate->setEnabled(enabled);
    ui->actionExportProject->setEnabled(enabled && !FLUORCALIBTOOL_LITE);
    ui->actionExportReagent->setEnabled(enabled && !FLUORCALIBTOOL_LITE);
    ui->actionExportQr->setEnabled(enabled && !FLUORCALIBTOOL_LITE);
    refreshStrip();
  };
  connect(&ItemEditSession::instance(), &ItemEditSession::itemChanged, this,
          refreshItemState);
  connect(&ItemEditSession::instance(), &ItemEditSession::dirtyChanged, this,
          refreshItemState);
  refreshItemState();
  connect(measurePage, &MeasPageWgt::fittingRequested, this,
          [this, calibPage](const QVector<int> &curveRows,
                            const QVector<QVector<double>> &responses) {
            switchPage(EFitting);
            if (ui->stackedWidget->currentIndex() == EFitting &&
                calibPage->importSolutionResponses(curveRows, responses))
              ui->statusBar->showMessage(tr("反应度已转入拟合，请核对浓度后重新拟合。"), 5000);
          });
  connect(homePage, &HomePageWgt::importProjectRequested, this,
          &MainWindow::on_actionImportProject_triggered);
  connect(homePage, &HomePageWgt::exportProjectRequested, this,
          &MainWindow::on_actionExportProject_triggered);
  connect(homePage, &HomePageWgt::importQrRequested, this,
          &MainWindow::on_actionImportQr_triggered);
  connect(itemPage, &ItemPageWgt::peakRangesChanged, this,
          &MainWindow::refreshStrip);
  connect(debugPage, &DebugPageWgt::peakRangesChanged, this,
          &MainWindow::refreshStrip);
  connect(debugPage, &DebugPageWgt::reagentCreated, this,
          [this, homePage](EntityId id) {
            homePage->selectItem(id);
            switchPage(EItem);
            ui->statusBar->showMessage(tr("新试剂已创建，已带入调试参数"),
                                       5000);
          });
  connect(ui->stripRangeWgt, &StripRangeWgt::rangePreviewed, this,
          [this, debugPage](int index, int start, int end) {
            if (ui->stackedWidget->currentIndex() == EDebug)
              debugPage->previewPeakRange(index, start, end);
          });
  connect(ui->stripRangeWgt, &StripRangeWgt::rangeCommitted, this,
          [this, itemPage, debugPage](int index, int start, int end) {
            const int page = ui->stackedWidget->currentIndex();
            const bool applied =
                page == EItem ? itemPage->setPeakRange(index, start, end)
                              : page == EDebug &&
                                    debugPage->setPeakRange(index, start, end);
            if (!applied)
              refreshStrip();
          });
  connect(&DeviceServer::instance(), &DeviceServer::acquisitionStateChanged,
          this, [this](bool active) { setEnabled(!active); });
  connect(cardPage, &IPageWidget::readyMessage, this,
          [&](QString msg) { ui->statusBar->showMessage(msg); });

  m_navBtnGroup = new QButtonGroup(this);
  m_navBtnGroup->addButton(ui->tbtnHome, EHome);
  m_navBtnGroup->addButton(ui->tbtnItem, EItem);
  m_navBtnGroup->addButton(ui->tbtnTest, ETest);
  m_navBtnGroup->addButton(ui->tbtnFitting, EFitting);
  m_navBtnGroup->addButton(ui->tbtnGenerate, EGenerate);
  m_navBtnGroup->addButton(ui->tbtnDebug, EDebug);
  connect(m_navBtnGroup, &QButtonGroup::idClicked, this,
          [=](int id) { this->switchPage(id); });

  notifyThemeChanged(m_currentTheme);
  refreshStrip();
}

void MainWindow::applyEditionUi() {
#if FLUORCALIBTOOL_LITE
  ui->menuFile->menuAction()->setVisible(false);
  ui->tbtnItem->hide();
  ui->tbtnItem->setEnabled(false);
  ui->tbtnDebug->hide();
  ui->tbtnDebug->setEnabled(false);
  // Keep Ctrl+S available outside the hidden file menu.
  ui->menuFile->removeAction(ui->actionSave);
  addAction(ui->actionSave);
  for (auto *action : {ui->actionImportProject, ui->actionExportProject,
                       ui->actionImportReagent, ui->actionImportQr,
                       ui->actionExportReagent, ui->actionExportQr,
                       ui->actionBackupDatabase, ui->actionRestoreDatabase,
                       ui->actionExit}) {
    action->setVisible(false);
    action->setEnabled(false);
  }
  refreshStrip();
#endif
}

void MainWindow::setupThemeMenu() {
  if (!m_themeGroup) {
    m_themeGroup = new QActionGroup(this);
    m_themeGroup->setExclusive(true);
    ui->actionThemeDark->setCheckable(true);
    ui->actionThemeLight->setCheckable(true);
    m_themeGroup->addAction(ui->actionThemeDark);
    m_themeGroup->addAction(ui->actionThemeLight);
    connect(m_themeGroup, &QActionGroup::triggered, this,
            [this](QAction *action) {
              applyTheme(action == ui->actionThemeLight ? ThemeMode::VsLight
                                                        : ThemeMode::VsDark);
            });
  }

  ThemeMode savedMode = ThemeMode::VsDark;
  {
    const SysCfg &cfg = cfg::App::instance().read<SysCfg>();
    savedMode = cfg.m_theme;
  }
  applyTheme(savedMode, true);
}

void MainWindow::applyTheme(ThemeMode theme, bool initial) {
  if (m_currentTheme == theme && !initial)
    return;

  m_currentTheme = theme;
  QString themeStylesheetPath;
  QString iconStylesheetBase;
  if (theme == ThemeMode::VsLight) {
    themeStylesheetPath = QStringLiteral(":/Res/theme/vs2017_light.qss");
    iconStylesheetBase = QStringLiteral(":/Res/theme/light/");
  } else {
    themeStylesheetPath = QStringLiteral(":/Res/theme/vs2017_dark.qss");
    iconStylesheetBase = QStringLiteral(":/Res/theme/dark/");
  }

  qApp->setProperty("app.themeMode", theme == ThemeMode::VsDark
                                         ? QStringLiteral("dark")
                                         : QStringLiteral("light"));

  // 1.设置样式
  QFile file(themeStylesheetPath);
  if (file.open(QIODevice::ReadOnly)) {
    const QString css = QString::fromUtf8(file.readAll());
    qApp->setStyleSheet(css);
  }

#ifdef Q_OS_WIN
  if (g_titlebarFilter) {
    const bool dark = (theme == ThemeMode::VsDark);
    g_titlebarFilter->setDark(dark);
  }
#endif

  // 2.设置选择
  if (m_themeGroup) {
    QSignalBlocker blocker(m_themeGroup);
    if (theme == ThemeMode::VsLight)
      ui->actionThemeLight->setChecked(true);
    else
      ui->actionThemeDark->setChecked(true);
  }

  // 3.设置图标
  auto navIcon = [&](const QString &name) -> QIcon {
    QIcon ico(iconStylesheetBase + "nav/" + name + ".svg");
    const QString disabledPath =
        iconStylesheetBase + "nav/" + name + "_disabled.svg";
    if (QFile::exists(disabledPath)) {
      ico.addFile(disabledPath, QSize(), QIcon::Disabled, QIcon::Off);
    } else {
      ico.addFile(iconStylesheetBase + "nav/" + name + ".svg", QSize(),
                  QIcon::Disabled, QIcon::Off);
    }
    return ico;
  };
  if (ui->tbtnHome)
    ui->tbtnHome->setIcon(navIcon("home"));
  if (ui->tbtnItem)
    ui->tbtnItem->setIcon(navIcon("edit"));
  if (ui->tbtnTest)
    ui->tbtnTest->setIcon(navIcon("measure"));
  if (ui->tbtnFitting)
    ui->tbtnFitting->setIcon(navIcon("test"));
  if (ui->tbtnGenerate)
    ui->tbtnGenerate->setIcon(navIcon("card"));
  if (ui->tbtnDebug)
    ui->tbtnDebug->setIcon(navIcon("debug"));

  notifyThemeChanged(theme);
  ui->stripRangeWgt->update();

  // 4.保存
  if (!initial) {
    SysCfg cfg = cfg::App::instance().read<SysCfg>();
    if (cfg.m_theme != theme) {
      cfg.m_theme = theme;
      cfg::App::instance().write(cfg);
    }
  }
}

void MainWindow::notifyThemeChanged(ThemeMode theme) {
  if (!ui || !ui->stackedWidget)
    return;
  for (int i = 0; i < ui->stackedWidget->count(); ++i) {
    if (auto page = qobject_cast<IPageWidget *>(ui->stackedWidget->widget(i))) {
      page->applyTheme(theme);
    }
  }
}

void MainWindow::initStatusBar() {
  m_netLed = new ClickableLabel;
  connect(m_netLed, &ClickableLabel::clicked, this,
          &MainWindow::on_actionNet_triggered);

  auto refreshNetLed = [this]() {
    m_netLed->setStatus(ClientOnlineDlg::hasSelectedClient());
  };
  connect(&DeviceServer::instance(), &DeviceServer::clientsChanged, this,
          refreshNetLed);
  DeviceServer::instance().start();
  refreshNetLed();

  ui->statusBar->addPermanentWidget(new QLabel(tr("附近设备:")));
  ui->statusBar->addPermanentWidget(m_netLed);

  connect(&DeviceServer::instance(), &DeviceServer::deviceError, this,
          &MainWindow::onDeviceError);
}

void MainWindow::closeEvent(QCloseEvent *e) {
  auto *page = qobject_cast<IPageWidget *>(ui->stackedWidget->currentWidget());
  if (auto *debug = qobject_cast<DebugPageWgt *>(page)) {
    if (!debug->confirmCloseWithCachedData()) {
      e->ignore();
      return;
    }
  }
  if (page && !page->onLeave(EHome)) {
    e->ignore();
    return;
  }
  e->accept();
}

void MainWindow::logFunc(QtMsgType type, const QMessageLogContext &context,
                         const QString &msg) {
  Q_UNUSED(context)
  (*g_log)(type, msg.toStdString().c_str());
}

void MainWindow::createTs() {
  // 放进互斥组
  m_langGroup = new QActionGroup(this);
  m_langGroup->addAction(ui->actionCn);
  m_langGroup->addAction(ui->actionEn);
  m_langGroup->setExclusive(true);

  ui->actionCn->setData(QStringLiteral("zh_CN"));
  ui->actionEn->setData(QStringLiteral("en_US"));

  auto lan = cfg::App::instance().read<SysCfg>().m_language;
  if (lan == Language::Chinese) {
    ui->actionCn->setChecked(true);
  } else if (lan == Language::English) {
    ui->actionEn->setChecked(true);
  }
  // else if (lan == Language::Spanish) {
  //   ui->actionSp->setChecked(true);
  // }

  connect(m_langGroup, &QActionGroup::triggered, this, [this](QAction *act) {
    auto cfg = cfg::App::instance().read<SysCfg>();
    if (act == ui->actionCn) {
      cfg.m_language = Language::Chinese;
    } else if (act == ui->actionEn) {
      cfg.m_language = Language::English;
    }
    cfg::App::instance().write(cfg);

    QMessageBox::warning(this, tr("提示"), tr("重启软件后语言修改生效"));
  });
}

void MainWindow::refreshStrip() {
  QVector<StripRangeWgt::Range> ranges;
  int points = 0;
  const int page = ui->stackedWidget->currentIndex();
  const bool projectEdit = page == EItem;
  const bool debugEdit = page == EDebug;
#if FLUORCALIBTOOL_LITE
  // Neither project editing nor debug is accessible in the lite edition.
  ui->stripBar->hide();
#endif

  if (debugEdit) {
    auto *debug =
        qobject_cast<DebugPageWgt *>(ui->stackedWidget->widget(EDebug));
    if (debug) {
      points = debug->pointCount();
      for (const auto &peak : debug->peakRanges())
        ranges.append({peak.startPos, peak.endPos});
    }
  } else {
    const auto &session = ItemEditSession::instance();
    if (session.hasItem()) {
      const auto &document = session.current();
      points = document.collectingPoints;
      for (const auto &peak : document.peaks)
        ranges.append({peak.startPos, peak.endPos});
    }
  }
  ui->stripRangeWgt->setData(points, ranges);
  ui->stripRangeWgt->setEditable(projectEdit || debugEdit);
}

void MainWindow::switchPage(int pageId) {
  if (pageId < EHome || pageId > EDebug)
    return;
#if FLUORCALIBTOOL_LITE
  if (pageId == EItem || pageId == EDebug)
    return;
#endif
  if (isDocumentPage(pageId) && !ItemEditSession::instance().hasItem())
    return;
  auto next = static_cast<EPageModel>(pageId);
  auto last = static_cast<EPageModel>(ui->stackedWidget->currentIndex());
  if (next == last)
    return;

  auto *exitPage =
      qobject_cast<IPageWidget *>(ui->stackedWidget->currentWidget());
  bool isSwitch = !exitPage || exitPage->onLeave(next);
  if (isSwitch) {
    if (isDocumentPage(last) && !ItemEditSession::instance().hasItem()) {
      next = EHome;
      pageId = EHome;
    }
    ui->stackedWidget->setCurrentIndex(pageId);
    if (auto enterPage =
            dynamic_cast<IPageWidget *>(ui->stackedWidget->currentWidget())) {
      enterPage->onEnter(last);
      if (isDocumentPage(next))
        enterPage->setItemDirty(ItemEditSession::instance().isDirty());

      m_navBtnGroup->button(next)->setChecked(true);
    }
  } else {
    m_navBtnGroup->button(last)->setChecked(true);
  }

  if (isSwitch)
    refreshStrip();
  // LOG_INFO << "switch:" << last << "-->" << next << isSwitch;
}

void MainWindow::on_actionSave_triggered() {
  auto *page = qobject_cast<IPageWidget *>(ui->stackedWidget->currentWidget());
  if (!page)
    return;
  ui->statusBar->clearMessage();
  if (page->save())
    ui->statusBar->showMessage(tr("保存成功"), 5000);
  refreshStrip();
}

bool MainWindow::goHomeForData() {
  if (auto *debug = qobject_cast<DebugPageWgt *>(ui->stackedWidget->currentWidget()))
    if (!debug->confirmCloseWithCachedData()) return false;
  switchPage(EHome);
  return ui->stackedWidget->currentIndex() == EHome &&
         !ItemEditSession::instance().isDirty();
}
bool MainWindow::saveForExport() {
  if (!ItemEditSession::instance().hasItem()) return false;
  if (isDocumentPage(ui->stackedWidget->currentIndex())) {
    auto *page = qobject_cast<IPageWidget *>(ui->stackedWidget->currentWidget());
    if (page && !page->save()) return false;
  }
  return !ItemEditSession::instance().isDirty();
}
void MainWindow::on_actionImportProject_triggered() {
#if FLUORCALIBTOOL_LITE
  return;
#endif
  if (!goHomeForData()) return;
  const auto path = QFileDialog::getOpenFileName(this, tr("导入试剂项目"), QDir::homePath(),
                                                tr("试剂项目包 (*.fprj)"));
  if (path.isEmpty()) return;
  ItemPo item;
  QString error;
  if (!ItemRepository::importProject(path, item, &error)) {
    QMessageBox::warning(this, tr("导入失败"), error);
    return;
  }
  auto *home = qobject_cast<HomePageWgt *>(ui->stackedWidget->widget(EHome));
  if (home->importItem(std::move(item)))
    ui->statusBar->showMessage(tr("试剂项目已导入"), 5000);
}
void MainWindow::on_actionExportProject_triggered() {
#if FLUORCALIBTOOL_LITE
  return;
#endif
  if (!saveForExport()) return;
  const auto &item = ItemEditSession::instance().current();
  const auto path = saveArchivePath(this, tr("导出试剂项目"),
      QDir::home().filePath(item.code + "-" + item.batchNumber + ".fprj"),
      tr("试剂项目包 (*.fprj)"), "fprj");
  if (path.isEmpty()) return;
  QString error;
  if (!ItemRepository::instance().exportProject(item.id, path, &error)) {
    QMessageBox::warning(this, tr("导出失败"), error);
    return;
  }
  ui->statusBar->showMessage(tr("试剂项目已导出"), 5000);
}
void MainWindow::on_actionImportReagent_triggered() {
#if FLUORCALIBTOOL_LITE
  return;
#endif
  if (goHomeForData())
    qobject_cast<HomePageWgt *>(ui->stackedWidget->widget(EHome))->importInstrumentReagentFile();
}
void MainWindow::on_actionImportQr_triggered() {
  if (goHomeForData())
    qobject_cast<HomePageWgt *>(ui->stackedWidget->widget(EHome))->importInstrumentReagentQr();
}
void MainWindow::on_actionExportReagent_triggered() {
#if FLUORCALIBTOOL_LITE
  return;
#endif
  if (!saveForExport()) return;
  switchPage(EGenerate);
  if (ui->stackedWidget->currentIndex() == EGenerate)
    qobject_cast<CardPageWgt *>(ui->stackedWidget->widget(EGenerate))->on_btnExportReagent_clicked();
}
void MainWindow::on_actionExportQr_triggered() {
#if FLUORCALIBTOOL_LITE
  return;
#endif
  if (!saveForExport()) return;
  switchPage(EGenerate);
  if (ui->stackedWidget->currentIndex() == EGenerate)
    qobject_cast<CardPageWgt *>(ui->stackedWidget->widget(EGenerate))->on_btnSaveQRGroup_clicked();
}
void MainWindow::on_actionBackupDatabase_triggered() {
#if FLUORCALIBTOOL_LITE
  return;
#endif
  if (!goHomeForData()) return;
  const auto path = saveArchivePath(this, tr("备份数据库"),
      QDir::home().filePath("Fluor-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".fbak"),
      tr("数据库备份 (*.fbak)"), "fbak");
  if (path.isEmpty()) return;
  QString error;
  if (!ItemRepository::instance().backupDatabase(path, &error)) {
    QMessageBox::warning(this, tr("备份失败"), error);
    return;
  }
  ui->statusBar->showMessage(tr("数据库备份成功"), 5000);
}
void MainWindow::on_actionRestoreDatabase_triggered() {
#if FLUORCALIBTOOL_LITE
  return;
#endif
  if (!goHomeForData()) return;
  const auto path = QFileDialog::getOpenFileName(this, tr("恢复数据库"),
      QDir::homePath(), tr("数据库备份 (*.fbak)"));
  if (path.isEmpty()) return;
  if (QMessageBox::question(this, tr("恢复数据库"),
      tr("恢复将替换当前数据库中的所有试剂项目和实验记录。请确认已备份当前数据。是否继续？"),
      QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes) return;
  // Keep a recovery snapshot before replacing any data.
  auto &repo = ItemRepository::instance();
  const auto folder = QFileInfo(m_databasePath).absoluteDir().filePath("recovery");
  const auto safety = QDir(folder).filePath("Fluor-" +
      QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz") + ".fbak");
  QString error;
  if (!QDir().mkpath(folder) || !repo.backupDatabase(safety, &error) ||
      !repo.restoreDatabase(path, &error)) {
    QMessageBox::warning(this, tr("恢复失败"), error.isEmpty() ? tr("无法创建恢复备份。") : error);
    return;
  }
  ItemEditSession::instance().clear();
  qobject_cast<HomePageWgt *>(ui->stackedWidget->widget(EHome))->refreshAfterRestore();
  QMessageBox::information(this, tr("恢复数据库"),
      tr("数据库恢复成功。恢复前备份：\n%1").arg(QDir::toNativeSeparators(safety)));
}
void MainWindow::on_actionExit_triggered() { close(); }

void MainWindow::on_actionNet_triggered() {
  ClientOnlineDlg dlg(this);
  dlg.exec();
}

void MainWindow::onDeviceError(DeviceServer::DeviceError err) {
  static QSet<int> m_deviceErrorQueuedKeys;
  if (m_deviceErrorQueuedKeys.contains((int)err))
    return;
  m_deviceErrorQueuedKeys.insert((int)err);

  QString message;
  switch (err) {
  case DeviceServer::DeviceError::Timeout:
    message = tr("请求超时，请重试！");
    break;
  case DeviceServer::DeviceError::Busy:
    message = tr("仪器忙，请稍后再试！");
    break;
  case DeviceServer::DeviceError::FrameError:
    message = tr("帧错误");
    break;
  case DeviceServer::DeviceError::ResponseError:
    message = tr("仪器回复错误！");
    break;
  case DeviceServer::DeviceError::Other:
    message = tr("仪器通信错误！");
    break;
  case DeviceServer::DeviceError::DuplicateHostAddress:
    message = tr("发现重复的设备地址，请检查网络中是否有多个相同地址的设备！");
    break;
  case DeviceServer::DeviceError::DuplicateSerialNumber:
    message =
        tr("发现重复的设备序列号，请检查网络中是否有多个相同序列号的设备！");
    break;
  case DeviceServer::DeviceError::None:
    break;
  }

  if (!message.isEmpty()) {
    qWarning() << "Device communication error code:" << int(err);
    QMessageBox::warning(this, tr("警告"), message);
  }

  m_deviceErrorQueuedKeys.remove((int)err);

  setEnabled(!DeviceServer::instance().isAcquiring());
}

void MainWindow::openHelpDocument(const QString &section) {
  const auto language = cfg::App::instance().read<SysCfg>().m_language;
  const QString locale = language == Language::English
                             ? QStringLiteral("en_US")
                             : QStringLiteral("zh_CN");
  const QString sourcePath =
      QStringLiteral(":/Res/help/") + locale + QStringLiteral("/index.html");
  QFile source(sourcePath);
  if (!source.open(QIODevice::ReadOnly)) {
    QMessageBox::warning(this, tr("帮助"), tr("无法读取内置用户手册。"));
    return;
  }

  // A single self-contained HTML file keeps links and embedded content
  // working in the default browser without requiring Qt WebEngine.
  const QString folder = QDir(app::dataDirectory())
                             .filePath(QStringLiteral("help/") +
                                       QString::fromLatin1(APP_VERSION_STR) +
                                       QStringLiteral("/") + locale);
  if (!QDir().mkpath(folder)) {
    QMessageBox::warning(this, tr("帮助"), tr("无法创建帮助文档目录。"));
    return;
  }
  const QString targetPath =
      QDir(folder).filePath(QStringLiteral("index.html"));
  QSaveFile file(targetPath);
  const QByteArray html = source.readAll();
  if (!file.open(QIODevice::WriteOnly) || file.write(html) != html.size() ||
      !file.commit()) {
    QMessageBox::warning(this, tr("帮助"), tr("无法写入帮助文档。"));
    return;
  }
  QUrl url = QUrl::fromLocalFile(targetPath);
  if (!section.isEmpty())
    url.setFragment(section);
  if (!QDesktopServices::openUrl(url))
    QMessageBox::warning(this, tr("帮助"), tr("无法打开默认浏览器。"));
}

void MainWindow::on_actionUserManual_triggered() { openHelpDocument(); }

void MainWindow::on_actionGettingStarted_triggered() {
  openHelpDocument(QStringLiteral("quickstart"));
}

void MainWindow::on_actionFAQ_triggered() {
  openHelpDocument(QStringLiteral("faq"));
}

void MainWindow::on_actionAbout_triggered() {
  AboutDlg dlg(this);
  dlg.exec();
}

void MainWindow::on_actionExportDiagnostics_triggered() {
  const QString suggested =
      QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
          .filePath(QStringLiteral("FluorCalibTool-diagnostics.zip"));
  const QString destination = QFileDialog::getSaveFileName(
      this, tr("保存诊断文件"), suggested, tr("ZIP 压缩包 (*.zip)"));
  if (destination.isEmpty())
    return;

  QString error;
  if (!help::createDiagnosticZip(destination, &error)) {
    qWarning() << "Diagnostic export failed:" << error;
    QMessageBox::warning(this, tr("导出诊断信息"),
                         tr("导出失败：%1").arg(error));
    return;
  }
  qInfo() << "Diagnostic archive exported";
  QMessageBox::information(
      this, tr("导出诊断信息"),
      tr("诊断包已保存：\n%1\n\n诊断包包含运行日志，发送给技术支持前请检查内容。")
          .arg(QDir::toNativeSeparators(destination)));
}

void MainWindow::on_actionCheckUpdates_triggered() {
  const QString manifestText = QString::fromUtf8(APP_UPDATE_FEED_URL).trimmed();
  if (manifestText.isEmpty()) {
    QMessageBox::information(
        this, tr("检查更新"),
        tr("当前安装包尚未配置更新服务。请联系软件发行方获取新版本。"));
    return;
  }
  const QUrl manifestUrl(manifestText);
  if (!manifestUrl.isValid() ||
      manifestUrl.scheme() != QStringLiteral("https") ||
      manifestUrl.host().isEmpty() || !manifestUrl.userInfo().isEmpty()) {
    QMessageBox::warning(this, tr("检查更新"), tr("更新服务地址无效。"));
    return;
  }

  auto *manager = new QNetworkAccessManager(this);
  QNetworkRequest request(manifestUrl);
  request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                       QNetworkRequest::NoLessSafeRedirectPolicy);
  request.setRawHeader("Accept", "application/json");
  QNetworkReply *reply = manager->get(request);
  ui->actionCheckUpdates->setEnabled(false);
  QTimer::singleShot(10000, reply, [reply] {
    if (reply->isRunning())
      reply->abort();
  });
  connect(reply, &QNetworkReply::finished, this, [this, manager, reply] {
    ui->actionCheckUpdates->setEnabled(true);
    manager->deleteLater();
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError) {
      QMessageBox::warning(
          this, tr("检查更新"),
          tr("无法获取更新信息：%1").arg(reply->errorString()));
      return;
    }
    if (reply->url().scheme() != QStringLiteral("https")) {
      QMessageBox::warning(this, tr("检查更新"), tr("更新服务地址无效。"));
      return;
    }

#if defined(Q_OS_WIN)
    const QString platform = QStringLiteral("windows");
#elif defined(Q_OS_MACOS)
    const QString platform = QStringLiteral("macos");
#else
    const QString platform = QStringLiteral("linux");
#endif

    help::UpdateInfo available;
    QString error;
    if (!help::parseUpdateManifest(reply->readAll(), platform, &available,
                                   &error)) {
      QMessageBox::warning(this, tr("检查更新"),
                           tr("更新清单无效：%1").arg(error));
      return;
    }
    const auto current =
        QVersionNumber::fromString(QString::fromLatin1(APP_VERSION_STR));
    if (QVersionNumber::compare(available.version, current) <= 0) {
      QMessageBox::information(
          this, tr("检查更新"),
          tr("当前已经是最新版本（%1）。").arg(APP_VERSION_STR));
      return;
    }

    QMessageBox message(this);
    message.setIcon(QMessageBox::Information);
    message.setWindowTitle(tr("发现新版本"));
    message.setText(tr("当前版本：%1\n最新版本：%2")
                        .arg(APP_VERSION_STR, available.version.toString()));
    message.setInformativeText(available.notes);
    auto *download = message.addButton(tr("前往下载"), QMessageBox::AcceptRole);
    message.addButton(QMessageBox::Cancel);
    message.exec();
    if (message.clickedButton() == download &&
        !QDesktopServices::openUrl(available.downloadUrl))
      QMessageBox::warning(this, tr("检查更新"), tr("无法打开下载地址。"));
  });
}
