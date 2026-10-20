#include "MainWindow.h"

#include <QxModelView/QxModel.h>

#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QMessageBox>
#include <QPainter>
#include <QPalette>
#include <QSignalBlocker>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStandardPaths>
#include <QSvgRenderer>
#include <QToolButton>
#include <QUrl>

#include "public/network/DeviceServer.h"
#include "public/settings/AppPaths.h"
#include "ui_MainWindow.h"
#include "version.hpp"
#include "widgets/dialog/ClientOnlineDlg.h"
#include "widgets/dialog/LoginDlg.h"
#include "widgets/page/CalibPageWgt.h"
#include "widgets/page/CardPageWgt.h"
#include "widgets/page/DebugPageWgt.h"
#include "widgets/page/HomePageWgt.h"
#include "widgets/page/ItemPageWgt.h"
#include "widgets/page/MeasPageWgt.h"
#include "widgets/widget/StripRangeWgt.h"

// PO
#include "database/po/FittPointPo.h"
#include "database/po/FittingPo.h"
#include "database/po/ItemPo.h"
#include "database/po/PeakPo.h"
#include "database/po/RangePo.h"
#include "database/po/RawDataPo.h"
#include "database/po/SampTypePo.h"
#include "database/po/SubItemPo.h"

// Comm
#include "middle/service/DataSrv.h"

// Algo
#include "database/calibfit/models/1.LinearModel.hpp"

Logger *MainWindow::g_log = nullptr;

namespace {

bool hasColumn(QSqlDatabase db, const QString &tableName,
               const QString &columnName) {
  if (!db.isValid() || !db.isOpen()) {
    qCritical() << "database invalid or not open when check column:"
                << tableName << columnName;
    return false;
  }

  QSqlQuery query(db);
  if (!query.exec(QString("PRAGMA table_info(%1)").arg(tableName))) {
    qCritical() << "query table info fail:" << tableName
                << query.lastError().text();
    return false;
  }

  while (query.next()) {
    if (query.value("name").toString().compare(columnName,
                                               Qt::CaseInsensitive) == 0) {
      return true;
    }
  }

  return false;
}

void addColumnIfMissing(QSqlDatabase db, const QString &tableName,
                        const QString &columnName, const QString &columnDef) {
  if (!db.tables().contains(tableName)) {
    return;
  }

  if (hasColumn(db, tableName, columnName)) {
    return;
  }

  const QString sql = QString("ALTER TABLE %1 ADD COLUMN %2 %3")
                          .arg(tableName, columnName, columnDef);

  QSqlQuery query(db);
  if (!query.exec(sql)) {
    qCritical() << "alter table add column fail:" << sql
                << query.lastError().text();
    return;
  }

  qInfo() << "add column success:" << tableName << columnName;
}

void upgradeItemTable(QSqlDatabase db) {
  addColumnIfMissing(db, "t_item", "top_peak_type",
                     "INTEGER NOT NULL DEFAULT 0");
  addColumnIfMissing(db, "t_item", "bottom_peak_type",
                     "INTEGER NOT NULL DEFAULT 0");
}

} // namespace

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
    // 你给的颜色 #1C2220 → BGR 顺序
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

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow) {
  ui->setupUi(this);

  this->createTs();
  this->createUi();
  this->createSet();
  this->createDb();
  this->createPages();
  this->initStatusBar();

  return;

  LOG_INFO << "=============";

  // ItemPtr itemPtr(new ItemPo);

  // FittingPtr fittingPtr(new FittingPo);

  // SubItemPtr subItemPtr(new SubItemPo);
  // // subItemPtr->m_itemPtr = itemPtr;
  // itemPtr->m_subItemPtrVect << subItemPtr;

  // SampTypePtr sampTypePtr(new SampTypePo);
  // // sampTypePtr->m_itemPtr= itemPtr;
  // itemPtr->m_sampTypePtrVect << sampTypePtr;

  // // fittingPtr
  // subItemPtr->m_fittingPtrVect << fittingPtr;
  // sampTypePtr->m_fittingPtrVect << fittingPtr;

  calibfit::LinearModel m;
  const double x[5] = {0, 1, 2, 3, 4};
  const double y[5] = {1, 3, 5, 7, 9}; // 2x + 1

  if (!m.fit(x, y, 5)) {
    std::puts("fit failed");
    return;
  }

  std::printf("f(10)=%.3f\n", m.forward(10.0));
  std::printf("f^-1(101)=%.3f\n", m.inverse(101.0));

  uint8_t buf[64];
  size_t n = 0;
  if (!m.serialize(buf, sizeof(buf), &n)) {
    std::puts("ser failed");
    return;
  }

  calibfit::LinearModel m2;
  if (!m2.deserialize(buf, n)) {
    std::puts("de-ser failed");
    return;
  }
  std::printf("after load: f(1.5)=%.3f\n", m2.forward(1.5));
}

MainWindow::~MainWindow() { delete ui; }

void MainWindow::createUi() {
  // resize(1480, 920);
  setMinimumSize(1480, 900);
  setWindowTitle(QString("%1(%2)").arg(windowTitle()).arg(APP_VERSION_STR));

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
  if (!g_log) g_log = new Logger();
  LogCfg cfg;
  cfg::App::instance().read(cfg);

  g_log->setMaxLineSize(cfg.m_maxLineNum);
  g_log->setMaxLogNum(cfg.m_maxFileNum);
  g_log->setMaxStgSize(cfg.m_maxStgSize);
#if defined(Q_OS_WIN)
  qInstallMessageHandler(MainWindow::logFunc);
#endif
  LOG_I << "/************************************************************";
  LOG_I << " * Application Running";
  LOG_I << "************************************************************/";
}

void MainWindow::createDb() {
  qx::QxSqlDatabase::getSingleton()->setDriverName("QSQLITE");
  qx::QxSqlDatabase::getSingleton()->setDatabaseName(
      app::prepareDataFile("database.db"));

  qx::dao::create_table<ItemPo>();
  qx::dao::create_table<SubItemPo>();
  qx::dao::create_table<SampTypePo>();
  qx::dao::create_table<PeakPo>();
  qx::dao::create_table<RangePo>();
  qx::dao::create_table<FittingPo>();
  qx::dao::create_table<RawDataPo>();
  qx::dao::create_table<FittPointPo>();

  QSqlDatabase db = qx::QxSqlDatabase::getSingleton()->getDatabase();
  upgradeItemTable(db);
  QSqlQuery query(db);
  // 1) 创建 trg_item_delete ⇒ 连锁删除 t_sub_item t_samp_type d_peak
  if (!query.exec("CREATE TRIGGER IF NOT EXISTS trg_item_delete "
                  "AFTER DELETE ON t_item "
                  "FOR EACH ROW "
                  "BEGIN "
                  "  DELETE FROM t_sub_item WHERE item_id = OLD.id; "
                  "  DELETE FROM t_samp_type WHERE item_id = OLD.id; "
                  "  DELETE FROM d_peak WHERE item_id = OLD.id; "
                  "END")) {
    qCritical() << "create trg_item_delete fail:" << query.lastError().text();
  }

  // 2) 创建 trg_sub_item_delete ⇒ 连锁删除 t_range d_fitting
  if (!query.exec("CREATE TRIGGER IF NOT EXISTS trg_sub_item_delete "
                  "AFTER DELETE ON t_sub_item "
                  "FOR EACH ROW "
                  "BEGIN "
                  "  DELETE FROM t_range WHERE sub_item_id = OLD.id; "
                  "  DELETE FROM d_fitting WHERE sub_item_id = OLD.id; "
                  "END")) {
    qCritical() << "create trg_sub_item_delete fail:"
                << query.lastError().text();
  }

  // 3) 创建 trg_samp_type_delete ⇒ 连锁删除 d_fitting
  if (!query.exec("CREATE TRIGGER IF NOT EXISTS trg_samp_type_delete "
                  "AFTER DELETE ON t_samp_type "
                  "FOR EACH ROW "
                  "BEGIN "
                  "  DELETE FROM d_fitting WHERE samp_type_id = OLD.id; "
                  "END;")) // 记得加分号
  {
    qCritical() << "create trg_samp_type_delete fail:"
                << query.lastError().text();
  }

  // 4) 创建 trg_fitting_delete ⇒ 连锁删除 d_fitt_point
  if (!query.exec("CREATE TRIGGER IF NOT EXISTS trg_fitting_delete "
                  "AFTER DELETE ON d_fitting "
                  "FOR EACH ROW "
                  "BEGIN "
                  "  DELETE FROM d_fitt_point WHERE fitting_id = OLD.id; "
                  "END;")) // 记得加分号
  {
    qCritical() << "create trg_fitting_delete fail:"
                << query.lastError().text();
  }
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

  connect(homePage, &HomePageWgt::hasSelectRow, this, [=](int row) {
    refreshStrip();
    bool isOK = (row != -1);
    ui->tbtnItem->setEnabled(isOK);
    ui->tbtnTest->setEnabled(isOK);
    ui->tbtnFitting->setEnabled(isOK);
    ui->tbtnGenerate->setEnabled(isOK);
  });
  connect(itemPage, &ItemPageWgt::peakRangesChanged,
          this, &MainWindow::refreshStrip);
  connect(debugPage, &DebugPageWgt::peakRangesChanged,
          this, &MainWindow::refreshStrip);
  connect(debugPage, &DebugPageWgt::reagentCreated, this,
          [this, homePage](int row) {
            homePage->selectRow(row);
            switchPage(EItem);
            ui->statusBar->showMessage(tr("新试剂已创建，已带入调试参数"), 5000);
          });
  connect(ui->stripRangeWgt, &StripRangeWgt::rangeEdited, this,
          [this, itemPage, debugPage](int index, int start, int end) {
            const int page = ui->stackedWidget->currentIndex();
            const bool applied = page == EItem
                ? itemPage->setPeakRange(index, start, end)
                : page == EDebug && debugPage->setPeakRange(index, start, end);
            if (!applied)
              refreshStrip();
          });
  connect(measurePage, &IPageWidget::changeEnable, this,
          [&](bool on) { this->setEnabled(on); });
  connect(measurePage, &IPageWidget::switchPage, this, &MainWindow::switchPage);
  connect(debugPage, &IPageWidget::changeEnable, this,
          [&](bool on) { this->setEnabled(on); });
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
  bool isSwitch = true;
  if (auto exitPage =
          dynamic_cast<IPageWidget *>(ui->stackedWidget->currentWidget())) {
    if (auto debugPage = qobject_cast<DebugPageWgt *>(exitPage)) {
      if (!debugPage->confirmCloseWithCachedData()) {
        e->ignore();
        return;
      }
    }
    if (4 != ui->stackedWidget->currentIndex())
      isSwitch = exitPage->onLeave(EPageModel::EHome);
    else
      isSwitch = true;
  }

  if (isSwitch) {
    e->accept(); // 正常退出
  } else {
    e->ignore(); // 取消关闭
  }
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
  auto installTranslatorFor = [this](Language lang) {
    QString qmPath;
    switch (lang) {
    case Language::English:
      qmPath = QString(":/Res/lan/en_US.qm");
      break;
    default:
      break;
    }
    if (qmPath.isEmpty())
      return;
    if (!m_translator.load(qmPath)) {
      LOG_WARN << "Failed to load translator: " << qmPath;
      return;
    }
    if (auto *app = qApp) {
      app->installTranslator(&m_translator);
      ui->retranslateUi(this);
    }
  };

  installTranslatorFor(lan);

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

  if (debugEdit) {
    auto *debug = qobject_cast<DebugPageWgt *>(ui->stackedWidget->widget(EDebug));
    if (debug) {
      points = debug->pointCount();
      for (const PeakPtr &peak : debug->peakRanges())
        if (peak)
          ranges.append({static_cast<int>(peak->m_startPos),
                         static_cast<int>(peak->m_endPos)});
    }
  } else {
    const ItemPtr item = DataSrv::instance().itemPtr();
    if (item) {
      points = static_cast<int>(item->m_collectingPoints);
      for (const PeakPtr &peak : item->m_peakPtrVect)
        if (peak)
          ranges.append({static_cast<int>(peak->m_startPos),
                         static_cast<int>(peak->m_endPos)});
    }
  }
  ui->stripRangeWgt->setData(points, ranges);
  ui->stripRangeWgt->setEditable(projectEdit || debugEdit);
}

void MainWindow::switchPage(int pageId, QVariant var) {
  // 页面切换接口逻辑
  auto next = static_cast<EPageModel>(pageId);
  auto last = static_cast<EPageModel>(ui->stackedWidget->currentIndex());

  bool isSwitch = true;
  if (auto exitPage =
          dynamic_cast<IPageWidget *>(ui->stackedWidget->currentWidget())) {
    isSwitch = exitPage->onLeave(next);
  }

  if (isSwitch) {
    ui->stackedWidget->setCurrentIndex(pageId);
    if (auto enterPage =
            dynamic_cast<IPageWidget *>(ui->stackedWidget->currentWidget())) {
      if (var.isNull())
        enterPage->onEnter(last);
      else
        enterPage->onEnter(last, var);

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
  if (auto page =
          dynamic_cast<IPageWidget *>(ui->stackedWidget->currentWidget())) {
    LOG_INFO << "save:" << ui->stackedWidget->currentIndex();
    page->save();
    refreshStrip();
    ui->statusBar->showMessage(tr("保存成功"), 5000);
  }
}

void MainWindow::on_actionNet_triggered() {
  ClientOnlineDlg dlg(this);
  dlg.exec();
}

void MainWindow::on_actionItemInfoDoc_triggered() {
  const auto lang = cfg::App::instance().read<SysCfg>().m_language;
  const QString resourcePath =
      (lang == Language::English)
          ? QStringLiteral(":/Res/html/itemInfo_en.html")
          : QStringLiteral(":/Res/html/itemInfo.html");

  QFile source(resourcePath);
  if (!source.open(QIODevice::ReadOnly)) {
    QMessageBox::warning(
        this, tr("提示"),
        tr("无法打开内置页面：%1").arg(QDir::toNativeSeparators(resourcePath)));
    return;
  }

  const QString tempDir =
      QStandardPaths::writableLocation(QStandardPaths::TempLocation);
  if (tempDir.isEmpty()) {
    QMessageBox::warning(this, tr("提示"), tr("未找到临时目录，无法打开页面"));
    return;
  }

  QDir dir(tempDir);
  if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
    QMessageBox::warning(
        this, tr("提示"),
        tr("无法创建临时目录：%1").arg(QDir::toNativeSeparators(tempDir)));
    return;
  }

  const QString targetPath =
      dir.filePath(QStringLiteral("itemInfo_preview.html"));
  QFile target(targetPath);
  if (!target.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    QMessageBox::warning(
        this, tr("提示"),
        tr("无法创建页面文件：%1").arg(QDir::toNativeSeparators(targetPath)));
    return;
  }

  target.write(source.readAll());
  target.close();
  source.close();

  if (!QDesktopServices::openUrl(QUrl::fromLocalFile(targetPath))) {
    QMessageBox::warning(this, tr("提示"),
                         tr("无法在默认浏览器中打开：%1")
                             .arg(QDir::toNativeSeparators(targetPath)));
  }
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

  if (!message.isEmpty())
    QMessageBox::warning(this, tr("警告"), message);

  m_deviceErrorQueuedKeys.remove((int)err);

  this->setEnabled(true);
}
