#ifndef MEASPAGEWGT_H
#define MEASPAGEWGT_H

#include <QChartGlobal>
#include <QItemSelection>
#include <QLegendMarker>
#include <QStandardItemModel>
#include <QWidget>
#include <cstdint>

#include "Database/Po/RawDataPo.h"
#include "Database/calibfit/Fluor/SignalAnalyzer.h"
#include "Public/NetWork/DeviceServer.h"
#include "Widgets/Widget/IPageWidget.h"

QT_CHARTS_USE_NAMESPACE
QT_BEGIN_NAMESPACE

namespace Ui {
class MeasPageWgt;
}

class MeasPageWgt : public IPageWidget {
  Q_OBJECT

public:
  explicit MeasPageWgt(QWidget *parent = nullptr);
  ~MeasPageWgt();

  void onEnter(EPageModel) override;
  bool onLeave(EPageModel next) override;

  void save() override;
  void giveUp() override;
  void applyTheme(ThemeMode theme) override;

private slots:
  void onSwitchRawData();
  void onSelectModel(const QItemSelection &selected,
                     const QItemSelection &deselected);

  void onSignalAcqReceived(QByteArray data, uint32_t sampleCount,
                           bool compressed);
  void onDeviceError(DeviceServer::DeviceError err);

  void on_btnMeasure_clicked();
  void on_btnClearAll_clicked();
  void on_btnDelRows_clicked();
  void on_btnClearAllData_clicked();
  void on_btnCalcResult_clicked();
  void on_commandLinkButton_clicked();

  void on_btnExport_clicked();

private:
  void initUi();
  void initModel();

  void appendRawData(QByteArray rawData, int row);
  QString rawDataIndex(int si = -1, int st = -1);
  void populateSubItemList(const ItemPtr &ptr, int defaultRow = 0);
  void populateSampTypeList(const ItemPtr &ptr, int defaultRow = 0);
  void updateResultHeaderLabel(const QString &label,
                               bool adjustColumnWidth = false);

private:
  Ui::MeasPageWgt *ui;

  // 表格模型
  bool m_syncingSel = false;
  QStandardItemModel *m_dataModel;
  QStandardItemModel *m_resultModel;
  QStandardItemModel *m_statisModel;

  // 数据处理
  int m_runTimes = 0;
  SignalAnalyzer m_signalAnalyzer;

  // 删除缓存
  QVector<RawDataPtr> m_delRawDataVect;
};

#endif // MEASPAGEWGT_H
