#include "CalibPageWgt.h"

#include <QBuffer>
#include <QDataStream>
#include <QLegendMarker>
#include <QLineSeries>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QValueAxis>
#include <algorithm>
#include <array>
#include <cstring>

#include "Database/Algo/Iface/FitModelAdapter.hpp"
#include "Database/Po/FittPointPo.h"
#include "Database/Po/PoCleanup.h"
#include "Middle/Delegate/DoubleSpinBoxDelegate.h"
#include "Middle/Service/DataSrv.h"
#include "ui_CalibPageWgt.h"

namespace {
struct AlgoMeta {
  const char *label;
  const char *icon;
  calib::FiitingAlgo algo;
  bool enablePower;
  bool requireFluor;
};

static const AlgoMeta kAlgoMeta[] = {
    {QT_TR_NOOP("1.直线拟合"), "1.line.svg", calib::FiitingAlgo::Linear, false,
     false},
    {QT_TR_NOOP("2.对数拟合"), "11.logarithm.svg", calib::FiitingAlgo::Log,
     false, true},
    {QT_TR_NOOP("3.指数拟合"), "13.exponentail.svg", calib::FiitingAlgo::Exp,
     false, true},
    {QT_TR_NOOP("4.幂函数拟合"), "12.power.svg", calib::FiitingAlgo::Power,
     false, true},
    {QT_TR_NOOP("5.希尔曲线拟合"), "14.hill.svg", calib::FiitingAlgo::Hill,
     false, true},
    {QT_TR_NOOP("6.逻辑斯蒂3参数"), "9.logistic.svg",
     calib::FiitingAlgo::Logist3P, false, true},
    {QT_TR_NOOP("7.逻辑斯蒂4参数"), "4.log4p.svg", calib::FiitingAlgo::Logist4P,
     false, false},
    {QT_TR_NOOP("8.逻辑斯蒂5参数"), "5.log5p.svg", calib::FiitingAlgo::Logist5P,
     false, false},
    {QT_TR_NOOP("9.指数5参数"), "6.exp5p.svg", calib::FiitingAlgo::Exp5P, false,
     false},
    {QT_TR_NOOP("10.四参数增长模型"), "10.MMFModel.svg",
     calib::FiitingAlgo::MMF, false, true},
    {QT_TR_NOOP("11.多项式"), "2.poly.svg", calib::FiitingAlgo::Poly, true,
     false},
    {QT_TR_NOOP("12.分段线性"), "7.multiline.svg",
     calib::FiitingAlgo::MultiLine, false, false},
    {QT_TR_NOOP("13.三次样条"), "3.spline.svg", calib::FiitingAlgo::SplineCubic,
     false, false},
};

bool loadModel(calib::FitModel &model, const QByteArray &payload) {
  calib::ProtoBuffer buf;
  if (payload.isEmpty())
    return false;
  if (static_cast<std::size_t>(payload.size()) > buf.data.size())
    return false;
  std::memcpy(buf.data.data(), payload.constData(), payload.size());
  buf.size = static_cast<std::size_t>(payload.size());
  return model.deserialise(buf);
}

QByteArray dumpModel(const calib::FitModel &model) {
  calib::ProtoBuffer buf;
  if (!model.serialize(buf))
    return {};
  return QByteArray(reinterpret_cast<const char *>(buf.data.data()),
                    static_cast<int>(buf.size));
}

void bindPointsToFitting(const FittingPtr &fitting) {
  if (!fitting)
    return;
  for (auto &point : fitting->m_fittingPointVect) {
    if (!point)
      continue;
    point->m_fittingPtr = fitting;
  }
}

void ensureFittingCache(const ItemPtr &item) {
  auto &srv = DataSrv::instance();
  auto &cache = srv.fittingMap();
  if (!cache.isEmpty())
    return;

  const auto fits = DataSrv::fetchCalibrations(item);
  for (const auto &fit : fits) {
    if (!fit || fit->m_subItemPtr.isNull() || fit->m_sampTypePtr.isNull())
      continue;
    bindPointsToFitting(fit);
    const QString key = QStringLiteral("%1-%2")
                            .arg(fit->m_subItemPtr->m_id)
                            .arg(fit->m_sampTypePtr->m_id);
    cache.insert(key, fit);
  }
}
} // namespace

CalibPageWgt::CalibPageWgt(QWidget *parent)
    : IPageWidget(parent), ui(new Ui::CalibPageWgt) {
  ui->setupUi(this);

  this->initUi();
  this->initModel();
}

CalibPageWgt::~CalibPageWgt() { delete ui; }

void CalibPageWgt::onEnter(EPageModel) {
  m_activeFittingKey.clear();
  m_removedPoints.clear();
  auto &srv = DataSrv::instance();
  // 1.初始化界面选择
  ItemPtr ptr = srv.itemPtr();
  this->initAlgo(ptr->m_deviceType);
  ensureFittingCache(ptr);
  auto &fittingMap = srv.fittingMap();

  this->populateSubItemList(ptr, 0);
  this->populateSampTypeList(ptr, 0);

  this->onSwitchFitting();
}

void CalibPageWgt::onEnter(EPageModel epm, QVariant var) {
  Q_UNUSED(epm)
  // this->onEnter(e);
  // return;

  QVariantList varList = var.toList();
  if (varList.size() < 2) {
    QMessageBox::warning(this, tr("错误"), tr("数据格式错误！"));
    return;
  }
  int siRow = varList.takeLast().toInt();
  int stRow = varList.takeLast().toInt();

  // 选中实验中选中的项目和样本
  m_activeFittingKey.clear();
  m_removedPoints.clear();
  auto &srv = DataSrv::instance();
  ItemPtr ptr = srv.itemPtr();
  this->initAlgo(ptr->m_deviceType);
  ensureFittingCache(ptr);
  auto &fittingMap = srv.fittingMap();

  this->populateSubItemList(ptr, stRow);
  this->populateSampTypeList(ptr, siRow);

  // 更新表格数据
  auto fitIdx = fittingIndex();
  if (fittingMap.contains(fitIdx)) {
    fittingMap[fitIdx]->m_calibPara.clear();
    fittingMap[fitIdx]->m_fittingPointVect.clear();
  }
  this->onSwitchFitting();

  LOG_INFO << "fitting data:" << varList;
  LOG_INFO << "siRow,stRow:" << siRow << stRow;

  for (int i = 0; i < varList.size(); i++) {
    m_calibModel->setData(m_calibModel->index(i, 1), varList[i]);
  }
}

bool CalibPageWgt::onLeave(EPageModel next) {
  Q_UNUSED(next)
  syncCurrentCalibTable();
  auto &fittingMap = DataSrv::instance().fittingMap();
  if (!isChangeData()) {
    // 使用PoCleanup正确处理循环引用
    for (auto it = fittingMap.begin(); it != fittingMap.end(); ++it) {
      PoCleanup::detachAndFree(it.value());
    }
    fittingMap.clear();
    return true;
  }

  QMessageBox msgBox(this);
  msgBox.setIcon(QMessageBox::Question);
  msgBox.setWindowTitle(tr("提示"));
  msgBox.setText(tr("是否保存更改？"));
  QPushButton *btnEdit =
      msgBox.addButton(tr("继续拟合"), QMessageBox::DestructiveRole);
  QPushButton *btnExit =
      msgBox.addButton(tr("放弃更改"), QMessageBox::RejectRole);
  QPushButton *btnSave =
      msgBox.addButton(tr("保存更改"), QMessageBox::AcceptRole);

  msgBox.setDefaultButton(btnSave);
  msgBox.exec();

  if (msgBox.clickedButton() == btnSave) {
    this->save(); // 执行保存逻辑
  } else if (msgBox.clickedButton() == btnExit) {
    this->giveUp(); // 退出而不保存
  } else if (msgBox.clickedButton() == btnEdit) {
    return false; // 不退出
  }

  // 使用PoCleanup正确处理循环引用
  for (auto it = fittingMap.begin(); it != fittingMap.end(); ++it) {
    PoCleanup::detachAndFree(it.value());
  }
  fittingMap.clear();

  return true;
}

void CalibPageWgt::save() {
  syncCurrentCalibTable();
  qx::QxSession session;

  FittPointPtrVect delPoints;
  for (auto it = m_removedPoints.begin(); it != m_removedPoints.end(); ++it) {
    for (const auto &pt : it.value()) {
      if (!pt.isNull() && pt->m_id != -1) {
        delPoints.append(pt);
      }
    }
  }
  if (!delPoints.isEmpty())
    session += qx::dao::destroy_by_id(delPoints);

  auto &fittingMap = DataSrv::instance().fittingMap();
  for (auto it = fittingMap.begin(); it != fittingMap.end(); ++it) {
    FittingPtr fitting = it.value();
    if (!fitting)
      continue;
    bindPointsToFitting(fitting);
    session += qx::dao::save_with_relation(QStringLiteral("list_fitting_point"),
                                           *fitting);
  }

  if (session.isValid()) {
    session.commit();
    LOG_DEBUG << "CALIB SAVE OK";
  } else {
    LOG_DEBUG << session.lastError().text();
    session.rollback();
  }

  m_removedPoints.clear();

  IPageWidget::save();
}

void CalibPageWgt::giveUp() {
  m_removedPoints.clear();
  IPageWidget::giveUp();
}

void CalibPageWgt::onSwitchFitting() {
  syncCurrentCalibTable();
  ItemPtr ptr = DataSrv::instance().itemPtr();
  auto &fittingMap = DataSrv::instance().fittingMap();

  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();
  if (subItemRow == -1 || sampTypeRow == -1) {
    QMessageBox::critical(this, tr("错误"), "数据库错误！");
    this->setEnabled(false);
    return;
  }

  // 验证索引有效性
  if (subItemRow >= ptr->m_subItemPtrVect.size() ||
      sampTypeRow >= ptr->sampTypeCount()) {
    QMessageBox::critical(this, tr("错误"), "索引超出范围！");
    this->setEnabled(false);
    return;
  }

  this->setEnabled(true);

  auto subItem = ptr->m_subItemPtrVect[subItemRow];
  auto sampType = ptr->sampTypeAt(sampTypeRow);
  auto idx = fittingIndex(subItem->m_id, sampType->m_id);
  FittingPtr fitting;
  // LOG_DEBUG << fittingMap.size() << idx << fittingMap.contains(idx)
  //           << fittingMap.keys();
  if (fittingMap.contains(idx)) {
    fitting = fittingMap[idx];
    bindPointsToFitting(fitting);

    ui->wgtGraphics->setFitting(fitting);
    std::vector<double> xVect, yVect;
    fitting->getCalibData(xVect, yVect);

    std::size_t k = std::min({xVect.size(), yVect.size(), std::size_t(16)});
    for (int i = 0; i < k; i++) {
      m_calibModel->setData(m_calibModel->index(i, 0), xVect[i]);
      m_calibModel->setData(m_calibModel->index(i, 1), yVect[i]);
    }
    for (int i = k; i < m_calibModel->rowCount(); i++) {
      m_calibModel->setData(m_calibModel->index(i, 0), 0);
      m_calibModel->setData(m_calibModel->index(i, 1), 0);
    }

    auto fitModel =
        calib::create(fitting->m_calibMethon, ui->sbxPower->value());
    if (fitModel && loadModel(*fitModel, fitting->m_calibPara)) {
      fitModel->setSearchRange(subItem->m_lineMin, subItem->m_lineMax);

      ui->textBrowser->setPlainText(
          QString::fromStdString(fitModel->toString()));
      this->calcDeviation(fitModel);
    }
  } else {
    calib::FiitingAlgo algo = calib::FiitingAlgo::Linear;
    int algoIdx = ui->cbbFittingAlgo->currentIndex();
    if (algoIdx >= 0 && algoIdx < m_algoOptions.size())
      algo = m_algoOptions[algoIdx].algo;
    // 创建一个新拟合数据
    fitting.reset(new FittingPo);
    fitting->m_id = -1;
    fitting->m_calibMethon = algo;
    fitting->m_subItemPtr = subItem;
    fitting->m_sampTypePtr = sampType;
    fittingMap[idx] = fitting;
    bindPointsToFitting(fitting);
    // emit valueChange();

    ui->wgtGraphics->clearAll();
    ui->textBrowser->clear();
    this->on_btnClearFP_clicked();
  }

  int targetIndex = findAlgoIndex(fitting->m_calibMethon);
  if (targetIndex >= 0) {
    {
      QSignalBlocker blocker(ui->cbbFittingAlgo);
      ui->cbbFittingAlgo->setCurrentIndex(targetIndex);
    }
    on_cbbFittingAlgo_currentIndexChanged(targetIndex);
  }
  m_activeFittingKey = idx;
}

void CalibPageWgt::on_cbbFittingAlgo_currentIndexChanged(int index) {
  if (index < 0 || index >= m_algoOptions.size())
    return;

  const auto &opt = m_algoOptions[index];
  const auto algo = opt.algo;

  ui->sbxPower->setEnabled(opt.enablePower);

  auto fitIdx = fittingIndex();
  auto &fittingMap = DataSrv::instance().fittingMap();
  if (!fittingMap.contains(fitIdx)) {
    LOG_DEBUG << "Dont contains " << fitIdx;
    return;
  }

  auto fitting = fittingMap[fitIdx];
  if (fitting->m_calibMethon == algo) {
    ui->wgtGraphics->setFitting(fitting);

    auto fitModel =
        calib::create(fitting->m_calibMethon, ui->sbxPower->value());
    if (fitModel && loadModel(*fitModel, fitting->m_calibPara))
      ui->textBrowser->setPlainText(
          QString::fromStdString(fitModel->toString()));
  } else {
    ui->wgtGraphics->clearAll();
    ui->textBrowser->clear();
  }

  if (!opt.iconName.isEmpty()) {
    QPixmap pixmap(QString(":/Res/algo/%1").arg(opt.iconName));
    ui->lblFunc->setPixmap(pixmap);
  } else {
    ui->lblFunc->clear();
  }
}

void CalibPageWgt::initUi() {
  connect(ui->listSubItem, &QListWidget::currentRowChanged, this,
          &CalibPageWgt::onSwitchFitting);
  connect(ui->listSampType, &QListWidget::currentRowChanged, this,
          &CalibPageWgt::onSwitchFitting);
}

void CalibPageWgt::initModel() {
  m_calibModel = new QStandardItemModel(16, 2, this);
  m_calibModel->setHeaderData(0, Qt::Horizontal, tr("浓度"));
  m_calibModel->setHeaderData(1, Qt::Horizontal, tr("反应度"));
  ui->tableViewCalib->setModel(m_calibModel);
  ui->tableViewCalib->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  DoubleSpinBoxDelegate *delegate;
  ui->tableViewCalib->setItemDelegateForColumn(
      0, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(0, 65535 * 100);
  ui->tableViewCalib->setItemDelegateForColumn(
      1, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(0, 65535 * 100);

  m_verifyModel = new QStandardItemModel(20, 2, this);
  m_verifyModel->setHeaderData(0, Qt::Horizontal, tr("反应度"));
  m_verifyModel->setHeaderData(1, Qt::Horizontal, tr("浓度"));

  ui->tableViewVerify->setItemDelegateForColumn(
      0, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(0, 65535 * 100);
  ui->tableViewVerify->setItemDelegateForColumn(
      1, delegate = new DoubleSpinBoxDelegate(6, this));
  delegate->setRange(0, 65535 * 100);
  ui->tableViewVerify->setModel(m_verifyModel);
  ui->tableViewVerify->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
  on_btnClear_clicked();
  on_btnClearFP_clicked();

  m_solubilityModel = new QStandardItemModel(16, 4, this);
  m_solubilityModel->setHeaderData(0, Qt::Horizontal, tr("反应度"));
  m_solubilityModel->setHeaderData(1, Qt::Horizontal, tr("浓度"));
  m_solubilityModel->setHeaderData(2, Qt::Horizontal, tr("计算浓度"));
  m_solubilityModel->setHeaderData(3, Qt::Horizontal, tr("偏差%"));
  ui->tableViewSolubility->setModel(m_solubilityModel);
  ui->tableViewSolubility->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);

  m_reactivityModel = new QStandardItemModel(16, 4, this);
  m_reactivityModel->setHeaderData(0, Qt::Horizontal, tr("浓度"));
  m_reactivityModel->setHeaderData(1, Qt::Horizontal, tr("反应度"));
  m_reactivityModel->setHeaderData(2, Qt::Horizontal, tr("计算反应度"));
  m_reactivityModel->setHeaderData(3, Qt::Horizontal, tr("偏差%"));
  ui->tableViewReactivity->setModel(m_reactivityModel);
  ui->tableViewReactivity->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Stretch);
}

void CalibPageWgt::initAlgo(DeviceType dev) {
  ui->cbbFittingAlgo->blockSignals(true);
  ui->cbbFittingAlgo->clear();
  m_algoOptions.clear();

  const bool isFluor = (dev == DeviceType::DT_Fluor);
  for (const auto &meta : kAlgoMeta) {
    if (meta.requireFluor && !isFluor)
      continue;
    ui->cbbFittingAlgo->addItem(tr(meta.label));
    m_algoOptions.append(
        {meta.algo, meta.enablePower, QString::fromLatin1(meta.icon)});
  }
  ui->cbbFittingAlgo->blockSignals(false);

  if (!m_algoOptions.isEmpty()) {
    ui->cbbFittingAlgo->setCurrentIndex(0);
    on_cbbFittingAlgo_currentIndexChanged(0);
  }
}

void CalibPageWgt::calcDeviation(FitModelPtr fmPtr) {
  if (fmPtr) {
    for (int i = 0; i < m_calibModel->rowCount(); i++) {
      auto x = m_calibModel->data(m_calibModel->index(i, 0)).toDouble();
      auto y = m_calibModel->data(m_calibModel->index(i, 1)).toDouble();

      if (x == 0 && y == 0) {
        m_solubilityModel->setData(m_solubilityModel->index(i, 0), 0);
        m_solubilityModel->setData(m_solubilityModel->index(i, 1), 0);
        m_solubilityModel->setData(m_solubilityModel->index(i, 2), 0);
        m_solubilityModel->setData(m_solubilityModel->index(i, 3), 0);

        m_reactivityModel->setData(m_reactivityModel->index(i, 0), 0);
        m_reactivityModel->setData(m_reactivityModel->index(i, 1), 0);
        m_reactivityModel->setData(m_reactivityModel->index(i, 2), 0);
        m_reactivityModel->setData(m_reactivityModel->index(i, 3), 0);
        continue;
      }

      auto cx = fmPtr->inverse(y);
      auto cy = fmPtr->predict(x);

      LOG_DEBUG << x << y << cx << cy;

      // 防止除零错误
      double dx = 0.0, dy = 0.0;
      if (!qFuzzyIsNull(cx)) {
        dx = (x > cx ? x / cx : cx / x) * 100 - 100;
      }
      if (!qFuzzyIsNull(cy)) {
        dy = (y > cy ? y / cy : cy / y) * 100 - 100;
      }

      QString dxStr = QString::number(dx, 'f', 2) + '%';
      QString dyStr = QString::number(dy, 'f', 2) + '%';

      m_solubilityModel->setData(m_solubilityModel->index(i, 0), y);
      m_solubilityModel->setData(m_solubilityModel->index(i, 1), x);
      m_solubilityModel->setData(m_solubilityModel->index(i, 2), cx);
      m_solubilityModel->setData(m_solubilityModel->index(i, 3), dxStr);

      m_reactivityModel->setData(m_reactivityModel->index(i, 0), x);
      m_reactivityModel->setData(m_reactivityModel->index(i, 1), y);
      m_reactivityModel->setData(m_reactivityModel->index(i, 2), cy);
      m_reactivityModel->setData(m_reactivityModel->index(i, 3), dyStr);
    }
  }

  // for (int i = 0; i < m_solubilityModel->rowCount(); i++) {
  //   m_solubilityModel->setData(m_solubilityModel->index(i, 0), 0);
  //   m_solubilityModel->setData(m_solubilityModel->index(i, 1), 0);
  //   m_solubilityModel->setData(m_solubilityModel->index(i, 2), 0);
  //   m_solubilityModel->setData(m_solubilityModel->index(i, 3), 0);
  // }

  // for (int i = 0; i < m_reactivityModel->rowCount(); i++) {
  //   m_reactivityModel->setData(m_reactivityModel->index(i, 0), 0);
  //   m_reactivityModel->setData(m_reactivityModel->index(i, 1), 0);
  //   m_reactivityModel->setData(m_reactivityModel->index(i, 2), 0);
  //   m_reactivityModel->setData(m_reactivityModel->index(i, 3), 0);
  // }
}

FitModelPtr CalibPageWgt::currentFitModel() {
  auto comboIdx = ui->cbbFittingAlgo->currentIndex();
  if (comboIdx < 0 || comboIdx >= m_algoOptions.size())
    return nullptr;

  auto algo = m_algoOptions[comboIdx].algo;

  ItemPtr ptr = DataSrv::instance().itemPtr();
  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();

  // 验证索引有效性
  if (subItemRow < 0 || subItemRow >= ptr->m_subItemPtrVect.size() ||
      sampTypeRow < 0 || sampTypeRow >= ptr->sampTypeCount()) {
    QMessageBox::warning(this, tr("错误"), tr("索引超出范围！"));
    return nullptr;
  }

  auto subItem = ptr->m_subItemPtrVect[subItemRow];
  auto sampType = ptr->sampTypeAt(sampTypeRow);
  auto key = fittingIndex(subItem->m_id, sampType->m_id);
  auto &fittingMap = DataSrv::instance().fittingMap();
  if (!fittingMap.contains(key))
    return nullptr;

  FittingPtr fitting = fittingMap[key];
  if (fitting->m_calibPara.isEmpty()) {
    QMessageBox::warning(this, tr("提示"), tr("请先对数据进行拟合！"));
    return nullptr;
  }

  auto fitModel = calib::create(algo);
  fitModel->setSearchRange(subItem->m_lineMin, subItem->m_lineMax);
  if (!fitModel || !loadModel(*fitModel, fitting->m_calibPara)) {
    QMessageBox::warning(this, tr("提示"), tr("请先对数据进行拟合！"));
    return nullptr;
  }
  return fitModel;
}

QString CalibPageWgt::fittingIndex(int siId, int stId) {
  if (siId == -1 || stId == -1) {
    ItemPtr ptr = DataSrv::instance().itemPtr();
    int subItemRow = ui->listSubItem->currentRow();
    int sampTypeRow = ui->listSampType->currentRow();

    if (subItemRow == -1 || sampTypeRow == -1) {
      siId = 0;
      stId = 0;
    } else {
      auto subItem = ptr->m_subItemPtrVect[subItemRow];
      auto sampType = ptr->sampTypeAt(sampTypeRow);
      siId = subItem->m_id;
      stId = sampType->m_id;
    }
  }

  return QString("%1-%2").arg(siId).arg(stId);
}

int CalibPageWgt::findAlgoIndex(calib::FiitingAlgo algo) const {
  for (int i = 0; i < m_algoOptions.size(); ++i) {
    if (m_algoOptions[i].algo == algo)
      return i;
  }
  return -1;
}

void CalibPageWgt::syncCalibTableToFitting(const QString &key) {
  if (key.isEmpty() || !m_calibModel)
    return;

  auto &fittingMap = DataSrv::instance().fittingMap();
  auto it = fittingMap.find(key);
  if (it == fittingMap.end())
    return;

  FittingPtr &fitting = it.value();
  if (fitting.isNull())
    return;

  std::vector<double> xs;
  std::vector<double> ys;
  const int rowCount = m_calibModel->rowCount();
  xs.reserve(static_cast<size_t>(rowCount));
  ys.reserve(static_cast<size_t>(rowCount));

  for (int row = 0; row < rowCount; ++row) {
    const double x =
        m_calibModel->data(m_calibModel->index(row, 0), Qt::EditRole)
            .toDouble();
    const double y =
        m_calibModel->data(m_calibModel->index(row, 1), Qt::EditRole)
            .toDouble();
    if (qFuzzyIsNull(x) && qFuzzyIsNull(y))
      break;
    xs.push_back(x);
    ys.push_back(y);
  }

  const int newCount = static_cast<int>(std::min(xs.size(), ys.size()));
  auto &points = fitting->m_fittingPointVect;
  auto &recycle = m_removedPoints[key];

  if (points.size() > newCount) {
    for (int idx = newCount; idx < points.size(); ++idx) {
      const auto &pt = points.at(idx);
      if (!pt.isNull())
        recycle.append(pt);
    }
  }

  points.resize(newCount);
  for (int idx = 0; idx < newCount; ++idx) {
    FittPointPtr &pt = points[idx];
    if (pt.isNull()) {
      if (!recycle.isEmpty()) {
        pt = recycle.takeLast();
      } else {
        pt = QSharedPointer<FittPointPo>::create();
        pt->m_id = -1;
      }
    }
    pt->m_solubility = xs[static_cast<size_t>(idx)];
    pt->m_reactivity = ys[static_cast<size_t>(idx)];
    pt->m_fittingPtr = fitting;
  }

  bindPointsToFitting(fitting);
}

void CalibPageWgt::syncCurrentCalibTable() {
  if (m_activeFittingKey.isEmpty())
    return;
  syncCalibTableToFitting(m_activeFittingKey);
}

void CalibPageWgt::on_btnClear_clicked() {
  for (int i = 0; i < m_verifyModel->rowCount(); i++) {
    for (int j = 0; j < m_verifyModel->columnCount(); j++) {
      m_verifyModel->setData(m_verifyModel->index(i, j), 0);
    }
  }
}

void CalibPageWgt::on_btnClearFP_clicked() {
  for (int i = 0; i < m_calibModel->rowCount(); i++) {
    for (int j = 0; j < m_calibModel->columnCount(); j++) {
      m_calibModel->setData(m_calibModel->index(i, j), 0);
    }
  }
}

void CalibPageWgt::on_btnFitting_clicked() {
  int comboIdx = ui->cbbFittingAlgo->currentIndex();
  if (comboIdx < 0 || comboIdx >= m_algoOptions.size())
    return;

  auto algo = m_algoOptions[comboIdx].algo;
  auto fitModel = calib::create(algo, ui->sbxPower->value());
  if (fitModel == nullptr)
    return;

  // auto *proxy = new QSortFilterProxyModel(this);
  // proxy->setSourceModel(m_calibModel);
  // proxy->setSortRole(Qt::DisplayRole);
  // proxy->setDynamicSortFilter(true);
  // ui->tableViewVerify->setModel(proxy);
  // proxy->sort(0, Qt::AscendingOrder);

  std::vector<double> xVect, yVect;
  // 预分配内存以提高性能
  xVect.reserve(m_calibModel->rowCount());
  yVect.reserve(m_calibModel->rowCount());

  for (int i = 0; i < m_calibModel->rowCount(); i++) {
    auto x = m_calibModel->data(m_calibModel->index(i, 0), 0).toDouble();
    auto y = m_calibModel->data(m_calibModel->index(i, 1), 0).toDouble();
    if (x == 0 && y == 0)
      break;
    xVect.push_back(x);
    yVect.push_back(y);
  }

  // 拟合
  if (!fitModel->fit(xVect, yVect)) {
    QMessageBox::warning(this, tr("提示"), tr("拟合失败！"));
    return;
  }

  ItemPtr ptr = DataSrv::instance().itemPtr();
  int subItemRow = ui->listSubItem->currentRow();
  int sampTypeRow = ui->listSampType->currentRow();

  // 验证索引有效性
  if (subItemRow < 0 || subItemRow >= ptr->m_subItemPtrVect.size() ||
      sampTypeRow < 0 || sampTypeRow >= ptr->sampTypeCount()) {
    QMessageBox::warning(this, tr("错误"), tr("索引超出范围！"));
    return;
  }

  auto subItem = ptr->m_subItemPtrVect[subItemRow];
  auto sampType = ptr->sampTypeAt(sampTypeRow);
  auto fitKey = fittingIndex(subItem->m_id, sampType->m_id);

  auto &fittingMap = DataSrv::instance().fittingMap();
  if (!fittingMap.contains(fitKey))
    return;

  const QByteArray payload = dumpModel(*fitModel);
  if (payload.isEmpty()) {
    QMessageBox::warning(this, tr("提示"), tr("模型序列化失败！"));
    return;
  }

  FittingPtr fitting = fittingMap[fitKey];
  fitting->m_calibMethon = algo;
  fitting->m_calibPara = payload;
  m_activeFittingKey = fitKey;
  syncCalibTableToFitting(fitKey);

  fitModel->setSearchRange(subItem->m_lineMin, subItem->m_lineMax);
  this->calcDeviation(fitModel);
  ui->wgtGraphics->setFitting(fitting);
  ui->textBrowser->setPlainText(QString::fromStdString(fitModel->toString()));

  emit valueChange();
}

void CalibPageWgt::on_btnCalcX_clicked() {
  auto fitModel = currentFitModel();
  if (fitModel == nullptr)
    return;

  for (int i = 0; i < 20; i++) {
    auto y = m_verifyModel->data(m_verifyModel->index(i, 0)).toDouble();
    if (y == 0)
      break;

    auto x = fitModel->inverse(y);
    m_verifyModel->setData(m_verifyModel->index(i, 1), x);
  }
}

void CalibPageWgt::on_btnCalcY_clicked() {
  auto fitModel = currentFitModel();
  if (fitModel == nullptr)
    return;

  for (int i = 0; i < 20; i++) {
    auto x = m_verifyModel->data(m_verifyModel->index(i, 1)).toDouble();
    if (x == 0)
      break;

    auto y = fitModel->predict(x);
    m_verifyModel->setData(m_verifyModel->index(i, 0), y);
  }
}

void CalibPageWgt::on_btnAutoSort_clicked() {
  std::vector<std::pair<double, double>> xy;
  // 预分配内存以提高性能
  xy.reserve(m_calibModel->rowCount());

  for (int i = 0; i < m_calibModel->rowCount(); ++i) {
    double x =
        m_calibModel->data(m_calibModel->index(i, 0), Qt::EditRole).toDouble();
    double y =
        m_calibModel->data(m_calibModel->index(i, 1), Qt::EditRole).toDouble();
    if (qFuzzyIsNull(x))
      continue;
    xy.emplace_back(x, y);
  }

  std::sort(xy.begin(), xy.end(),
            [](auto &a, auto &b) { return a.first < b.first; });

  for (int i = 0; i < m_calibModel->rowCount(); i++) {
    if (i < xy.size()) {
      m_calibModel->setData(m_calibModel->index(i, 0), xy[i].first);
      m_calibModel->setData(m_calibModel->index(i, 1), xy[i].second);
    } else {
      m_calibModel->setData(m_calibModel->index(i, 0), 0);
      m_calibModel->setData(m_calibModel->index(i, 1), 0);
    }
  }
}

// 新增：公共方法实现
void CalibPageWgt::populateSubItemList(const ItemPtr &ptr, int defaultRow) {
  ui->listSubItem->blockSignals(true);
  ui->listSubItem->clear();
  for (auto siPtr : ptr->m_subItemPtrVect) {
    ui->listSubItem->addItem(siPtr->m_name);
  }
  ui->listSubItem->setCurrentRow(defaultRow);
  ui->listSubItem->blockSignals(false);
}

void CalibPageWgt::populateSampTypeList(const ItemPtr &ptr, int defaultRow) {
  ui->listSampType->blockSignals(true);
  ui->listSampType->clear();
  const auto &sampTypes = ptr->sampTypePtrs();
  for (const auto &stPtr : sampTypes) {
    ui->listSampType->addItem(enumToUiString(stPtr->m_sampType));
  }
  ui->listSampType->setCurrentRow(defaultRow);
  ui->listSampType->blockSignals(false);
}
