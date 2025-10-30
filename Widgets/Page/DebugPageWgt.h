#ifndef DEBUGPAGEWGT_H
#define DEBUGPAGEWGT_H

#include <QChartGlobal>
#include <QItemSelection>
#include <QStandardItemModel>
#include <QWidget>

#include "Database/Po/PeakPo.h"
#include "Database/calibfit/Fluor/SignalAnalyzer.h"
#include "Public/NetWork/TcpSocket.h"
#include "Widgets/Widget/IPageWidget.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

namespace Ui {
class DebugPageWgt;
}

class DebugPageWgt : public IPageWidget {
  Q_OBJECT

public:
  explicit DebugPageWgt(QWidget *parent = nullptr);
  ~DebugPageWgt();

  void onEnter(EPageModel) override;
  bool onLeave(EPageModel) override;

  void save() override;
  void applyTheme(ThemeMode theme) override;

private:
  void loadConfig();
  void saveConfig();

private slots:
  void onPeakItemChanged(QStandardItem *item);
  void onSelectModel(const QItemSelection &selected,
                     const QItemSelection &deselected);
  void frameReady(TcpSocket::EventType e, Instruction instr, QByteArray dat);

  void on_btnTest_clicked();

  void on_cbbPeak_currentIndexChanged(int index);

  void on_btnCalcResult_clicked();

  void on_btnDelRows_clicked();

  void on_btnClearAll_clicked();

  void on_btnExport_clicked();

private:
  void initPeak();
  void initModel();

private:
  Ui::DebugPageWgt *ui;

  // 峰值
  PeakPtrVect m_peakVect;
  PeakPtrVect m_delPeakVect;
  QStandardItemModel *m_peakModel = nullptr;

  // 表格模型
  bool m_syncingSel = false;
  QStandardItemModel *m_dataModel;
  QStandardItemModel *m_resultModel;
  QStandardItemModel *m_statisModel;

  // 数据处理
  int m_runTimes = 0;
  SignalAnalyzer m_signalAnalyzer;
  QVector<QPair<std::vector<uint16_t>, std::vector<double>>> m_rawDataVect;
};

#endif // DEBUGPAGEWGT_H
