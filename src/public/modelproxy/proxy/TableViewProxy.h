#ifndef TABLEVIEWPROXY_H
#define TABLEVIEWPROXY_H

#include <QAbstractButton>
#include <QLabel>
#include <QList>
#include <QObject>
#include <QSpinBox>
#include <QTableView>

enum class EBtn { Zore, One, Many };

class AbstractPoModel;
class TableViewProxy : public QObject {
  Q_OBJECT
 public:
  explicit TableViewProxy(QObject *parent = nullptr);

  // 更新并初始化当前页
  void uptPagerInfo(quint32 onePagerNum, quint32 curPagerNum);

  // 添加模型和视图
  void setPoModel(AbstractPoModel *m);
  void setTableView(QVector<QTableView *> tvVect);

  // 添加翻页相关控件
  void setShowLabel(QLabel *lbl);
  void setSelectLabel(QLabel *lbl);
  void setPreviousButton(QAbstractButton *btn);
  void setNextButton(QAbstractButton *btn);
  void setFinalButton(QAbstractButton *btn);
  void setForemostButton(QAbstractButton *btn);
  void setJumpWidgets(QAbstractButton *btn, QSpinBox *sbx);

  // 添加自动使能按钮
  void setEnableBtn(EBtn ebtn, QList<QAbstractButton *> btnList);

  // 获取当前选中行的行
  void getSelectRows(QVector<int> &selRows);

  // 当前页码
  long curPagerNum() const;

  // 清除当前选中
  void clearSelection();

 signals:
  void selectChange();
  void beyondSelectionRange();

 public slots:
  void updateModel();
  void updatePagerBtn();
  void updateAll();

  void updateView();
  void updateEnableBtn();

 private slots:
  void onPreviousBtnClicked();
  void onNextBtnClicked();
  void onFinalBtnClicked();
  void onForemostBtnClicked();
  void onJumpBtnClicked();
  void onTableViewClicked(const QModelIndex &);
  void onTableSelectChange(const QItemSelection &selected,
                           const QItemSelection &deselected);
  void onTableSelectRowChange(const QModelIndex &current,
                              const QModelIndex &previous);

 private:
  long m_onePagerNum;                     // 一页条数
  long m_tolPagerNum;                     // 总页数
  long m_curPagerNum;                     // 当前页数
  QString m_pageShowFormat;               // 页码格式
  QString m_selectShowFormat;             // 选中行格式
  AbstractPoModel *m_poModel;             // 当前模型
  QVector<QTableView *> m_tableViewVect;  // 当前视图

 private:
  QLabel *m_pageShowLbl;           // 页码
  QLabel *m_selectShowLbl;         // 页码
  QAbstractButton *m_previousBtn;  // 上一页
  QAbstractButton *m_nextBtn;      // 下一页
  QAbstractButton *m_finalBtn;     // 最后一页
  QAbstractButton *m_foremostBtn;  // 最前一页

  QSpinBox *m_jumpSbx;         // 页码
  QAbstractButton *m_jumpBtn;  // 跳转

 private:
  QList<QAbstractButton *> m_enableBtnList;             // 全部按钮
  QMap<EBtn, QList<QAbstractButton *>> m_enableBtnMap;  // 按钮分类
};

#endif  // TABLEVIEWPROXY_H
