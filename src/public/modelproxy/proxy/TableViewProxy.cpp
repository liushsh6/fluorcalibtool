#include "TableViewProxy.h"

#include <QHeaderView>
#include <QItemSelectionModel>
#include <QTableView>
#include <QTime>
#include <cmath>

#include "../model/PoModel.h"

TableViewProxy::TableViewProxy(QObject *parent)
    : QObject{parent},
      m_onePagerNum(0),
      m_tolPagerNum(0),
      m_curPagerNum(0),
      m_poModel(nullptr),
      m_pageShowLbl(nullptr),
      m_selectShowLbl(nullptr),
      m_previousBtn(nullptr),
      m_nextBtn(nullptr),
      m_finalBtn(nullptr),
      m_foremostBtn(nullptr),
      m_jumpSbx(nullptr),
      m_jumpBtn(nullptr) {}

void TableViewProxy::uptPagerInfo(quint32 onePagerNum, quint32 curPagerNum) {
  if (!m_poModel) {
    // LOG_DEBUG << "poModel is nullptr!!!";
    return;
  }

  m_onePagerNum = onePagerNum;
  m_curPagerNum = curPagerNum;
  m_tolPagerNum = std::ceil(double(m_poModel->totalCount()) / m_onePagerNum);
}

void TableViewProxy::setPoModel(AbstractPoModel *m) {
  if (m_poModel != nullptr) {
    delete m_poModel;
  }
  m_poModel = m;
  m_poModel->setProxy(this);
}

void TableViewProxy::setTableView(QVector<QTableView *> tvVect) {
  m_tableViewVect = tvVect;
  for (QTableView *tableView : m_tableViewVect) {
    // tableView->setEditTriggers(QTableView::NoEditTriggers);
    // tableView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // tableView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // tableView->setSelectionMode(QAbstractItemView::MultiSelection);
    // tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    // tableView->verticalHeader()->hide();
    // tableView->verticalHeader()->setResizeMode(QHeaderView::Fixed);
    // tableView->verticalHeader()->setDefaultSectionSize(51);
    // tableView->horizontalHeader()->setFixedHeight(51);

    connect(tableView->selectionModel(),
            SIGNAL(selectionChanged(const QItemSelection &,
                                    const QItemSelection &)),
            this,
            SLOT(onTableSelectChange(const QItemSelection &,
                                     const QItemSelection &)));

    // connect(
    //     tableView->selectionModel(),
    //     SIGNAL(currentRowChanged(const QModelIndex &, const QModelIndex &)),
    //     this,
    //     SLOT(onTableSelectRowChange(const QModelIndex &, const QModelIndex
    //     &)));
  }
}

void TableViewProxy::setShowLabel(QLabel *lbl) {
  m_pageShowLbl = lbl;
  m_pageShowFormat = lbl->text();
}

void TableViewProxy::setSelectLabel(QLabel *lbl) {
  m_selectShowLbl = lbl;
  m_selectShowFormat = lbl->text();
}

void TableViewProxy::setPreviousButton(QAbstractButton *btn) {
  if (m_previousBtn == nullptr && btn != nullptr) {
    m_previousBtn = btn;
    connect(btn, SIGNAL(clicked()), this, SLOT(onPreviousBtnClicked()));
  }
}

void TableViewProxy::setNextButton(QAbstractButton *btn) {
  if (m_nextBtn == nullptr && btn != nullptr) {
    m_nextBtn = btn;
    connect(btn, SIGNAL(clicked()), this, SLOT(onNextBtnClicked()));
  }
}

void TableViewProxy::setFinalButton(QAbstractButton *btn) {
  if (m_finalBtn == nullptr && btn != nullptr) {
    m_finalBtn = btn;
    connect(btn, SIGNAL(clicked()), this, SLOT(onFinalBtnClicked()));
  }
}

void TableViewProxy::setForemostButton(QAbstractButton *btn) {
  if (m_foremostBtn == nullptr && btn != nullptr) {
    m_foremostBtn = btn;
    connect(btn, SIGNAL(clicked()), this, SLOT(onForemostBtnClicked()));
  }
}

void TableViewProxy::setJumpWidgets(QAbstractButton *btn, QSpinBox *sbx) {
  if (btn != nullptr && sbx != nullptr) {
    m_jumpSbx = sbx;
    m_jumpBtn = btn;
    connect(btn, SIGNAL(clicked()), this, SLOT(onJumpBtnClicked()));
  }
}

void TableViewProxy::updatePagerBtn() {
  m_tolPagerNum = std::ceil(double(m_poModel->totalCount()) / m_onePagerNum);
  if (m_curPagerNum > m_tolPagerNum) m_curPagerNum = m_tolPagerNum;
  if (m_tolPagerNum <= 1) {
    if (m_previousBtn) m_previousBtn->setEnabled(false);
    if (m_nextBtn) m_nextBtn->setEnabled(false);
    if (m_finalBtn) m_finalBtn->setEnabled(false);
    if (m_foremostBtn) m_foremostBtn->setEnabled(false);
  } else {
    if (m_curPagerNum == 1) {
      if (m_previousBtn) m_previousBtn->setEnabled(false);
      if (m_foremostBtn) m_foremostBtn->setEnabled(false);
      if (m_nextBtn) m_nextBtn->setEnabled(true);
      if (m_finalBtn) m_finalBtn->setEnabled(true);
    } else if (m_curPagerNum == m_tolPagerNum) {
      if (m_previousBtn) m_previousBtn->setEnabled(true);
      if (m_foremostBtn) m_foremostBtn->setEnabled(true);
      if (m_nextBtn) m_nextBtn->setEnabled(false);
      if (m_finalBtn) m_finalBtn->setEnabled(false);
    } else {
      if (m_previousBtn) m_previousBtn->setEnabled(true);
      if (m_foremostBtn) m_foremostBtn->setEnabled(true);
      if (m_nextBtn) m_nextBtn->setEnabled(true);
      if (m_finalBtn) m_finalBtn->setEnabled(true);
    }
  }

  if (m_pageShowLbl) {
    if (m_tolPagerNum != 0) {
      m_pageShowLbl->setText(
          QString(m_pageShowFormat).arg(m_curPagerNum).arg(m_tolPagerNum));
    } else {
      m_pageShowLbl->setText(QString(m_pageShowFormat).arg(1).arg(1));
    }
  }

  if (m_jumpSbx) {
    m_jumpSbx->setRange(1, m_tolPagerNum);
  }
}

void TableViewProxy::updateModel() {
  m_poModel->updateModel(m_onePagerNum, m_curPagerNum);
}

void TableViewProxy::updateView() {
  // for (int i = 0; i < m_tableViewVect.size(); i++) {
  //   QTableView *tableView = m_tableViewVect[i];
  //   if (tableView) {
  //     QVector<int> cWidth = m_poModel->columnsWidth();

  //     // 设置拉伸行为
  //     int wSize = cWidth.size() - 1;
  //     // tableView->horizontalHeader()->setResizeMode(QHeaderView::Fixed);
  //     // tableView->horizontalHeader()->setResizeMode(wSize,
  //     QHeaderView::Stretch);

  //     // 设置行宽
  //     for (int j = 0; j < wSize; j++) {
  //       tableView->setColumnWidth(j, cWidth[j]);
  //     }

  //     // 设置多视图隐藏行为
  //     if (m_tableViewVect.size() >= 2) {
  //       tableView->setUpdatesEnabled(false);
  //       int startj = m_onePagerNum / m_tableViewVect.size() *
  //                    (m_tableViewVect.size() - i);
  //       int stopj = m_onePagerNum / m_tableViewVect.size() *
  //                   (m_tableViewVect.size() - i - 1);
  //       for (int j = startj - 1; j >= stopj; j--) {
  //         tableView->setRowHidden(j, true);
  //       }
  //       tableView->setUpdatesEnabled(true);
  //     }
  //   }
  // }

  // 选中对应的行
  // QVector<int> selRowVect;
  // m_poModel->getSelectRows(m_curPagerNum, selRowVect);
  // for (int i = 0; i < m_tableViewVect.size(); i++) {
  //   m_tableViewVect[i]->selectionModel()->blockSignals(true);
  //   for (int j = 0; j < selRowVect.size(); j++) {
  //     m_tableViewVect[i]->setCurrentIndex(
  //         m_poModel->index(selRowVect[j], 0, QModelIndex()));
  //   }
  //   m_tableViewVect[i]->selectionModel()->blockSignals(false);
  // }
}

void TableViewProxy::updateEnableBtn() {
  quint32 selCount = m_poModel->selectCount();
  // LOG_DEBUG << "selCount2" << selCount;
  for (QAbstractButton *btn : m_enableBtnList) {
    if ((selCount == 0 && m_enableBtnMap[EBtn::Zore].contains(btn)) ||
        (selCount == 1 && m_enableBtnMap[EBtn::One].contains(btn)) ||
        (selCount > 1 && m_enableBtnMap[EBtn::Many].contains(btn))) {
      btn->setEnabled(true);
    } else {
      btn->setEnabled(false);
    }
  }

  if (m_selectShowLbl) {
    m_selectShowLbl->setText(QString(m_selectShowFormat)
                                 .arg(m_poModel->selectCount())
                                 .arg(m_poModel->totalCount()));
  }
}

void TableViewProxy::updateAll() {
  if (m_poModel) {
    updatePagerBtn();
    updateModel();
    updateView();
    updateEnableBtn();
  }
}

void TableViewProxy::onTableSelectChange(const QItemSelection &selected,
                                         const QItemSelection &deselected) {
  // 判断是否超过选择最大范围
  quint32 selCount = m_poModel->selectCount();
  if (selCount >= 100 && selected.indexes().size() > 0) {
    QObject *senderObj = sender();
    if (senderObj) {
      QItemSelectionModel *selectModel =
          qobject_cast<QItemSelectionModel *>(senderObj);
      selectModel->blockSignals(true);

      // 视图移除最后一个选中
      QModelIndexList selectedIndexes = selected.indexes();
      while (selectedIndexes.size() > 0) {
        selectModel->select(selectedIndexes.last(),
                            QItemSelectionModel::Deselect);
        selectedIndexes.removeLast();
      }

      // 模型移除最后一个选中
      if (m_poModel) {
        m_poModel->cacheSelectPo(m_curPagerNum, selected, deselected);
      }

      selectModel->blockSignals(false);
    }
    emit beyondSelectionRange();
    return;
  }

  // 更新当前选中数据
  if (m_poModel) {
    if (m_curPagerNum > m_tolPagerNum) m_curPagerNum = m_tolPagerNum;
    m_poModel->cacheSelectPo(m_curPagerNum, selected, deselected);
  }

  // 更新按钮
  selCount = m_poModel->selectCount();
  for (QAbstractButton *btn : m_enableBtnList) {
    if (selCount == 0 && m_enableBtnMap[EBtn::Zore].contains(btn)) {
      btn->setEnabled(true);
    } else if (selCount == 1 && m_enableBtnMap[EBtn::One].contains(btn)) {
      btn->setEnabled(true);
    } else if (selCount > 1 && m_enableBtnMap[EBtn::Many].contains(btn)) {
      btn->setEnabled(true);
    } else {
      btn->setEnabled(false);
    }
  }

  if (m_selectShowLbl != nullptr) {
    m_selectShowLbl->setText(QString(m_selectShowFormat)
                                 .arg(m_poModel->selectCount())
                                 .arg(m_poModel->totalCount()));
  }

  emit selectChange();
}

void TableViewProxy::onTableSelectRowChange(const QModelIndex &current,
                                            const QModelIndex &previous) {
  // LOG_DEBUG << ":::::" << current.row() << previous.row();
}

long TableViewProxy::curPagerNum() const { return m_curPagerNum; }

void TableViewProxy::clearSelection() {
  for (QTableView *tableView : m_tableViewVect) {
    tableView->clearSelection();
  }
  if (m_selectShowLbl) {
    m_selectShowLbl->setText(QString(m_selectShowFormat)
                                 .arg(m_poModel->selectCount())
                                 .arg(m_poModel->totalCount()));
  }
  m_tolPagerNum = std::ceil(double(m_poModel->totalCount()) / m_onePagerNum);
}

void TableViewProxy::onTableViewClicked(const QModelIndex &) {
  QModelIndexList selectedIndexes;
  for (QTableView *tableView : m_tableViewVect) {
    selectedIndexes.append(tableView->selectionModel()->selectedRows());
  }

  for (QAbstractButton *btn : m_enableBtnList) {
    if (selectedIndexes.size() == 0 &&
        m_enableBtnMap[EBtn::Zore].contains(btn)) {
      btn->setEnabled(true);
    } else if (selectedIndexes.size() == 1 &&
               m_enableBtnMap[EBtn::One].contains(btn)) {
      btn->setEnabled(true);
    } else if (selectedIndexes.size() > 1 &&
               m_enableBtnMap[EBtn::Many].contains(btn)) {
      btn->setEnabled(true);
    } else {
      btn->setEnabled(false);
    }
  }
}

void TableViewProxy::onPreviousBtnClicked() {
  m_curPagerNum--;
  if (m_curPagerNum < 1) {
    m_curPagerNum = 1;
  }
  updateAll();
}

void TableViewProxy::onNextBtnClicked() {
  m_curPagerNum++;
  if (m_curPagerNum > m_tolPagerNum) {
    m_curPagerNum = m_tolPagerNum;
  }
  updateAll();
}

void TableViewProxy::onFinalBtnClicked() {
  m_curPagerNum = m_tolPagerNum;
  updateAll();
}

void TableViewProxy::onForemostBtnClicked() {
  m_curPagerNum = 1;
  updateAll();
}

void TableViewProxy::onJumpBtnClicked() {
  m_curPagerNum = m_jumpSbx->value();
  updateAll();
  m_jumpSbx->clearFocus();
}

void TableViewProxy::setEnableBtn(EBtn ebtn, QList<QAbstractButton *> btnList) {
  m_enableBtnMap[ebtn] = btnList;
  m_enableBtnList.append(btnList);
}

void TableViewProxy::getSelectRows(QVector<int> &selRows) {
  for (QTableView *tableView : m_tableViewVect) {
    QItemSelectionModel *selectionModel = tableView->selectionModel();
    QModelIndexList selectedIndexes = selectionModel->selectedRows();
    for (const QModelIndex &index : selectedIndexes) {
      selRows.push_back(index.row());
    }
  }
}
