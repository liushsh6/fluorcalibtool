#pragma once

#include <QChart>
#include <QDialog>
#include <QVector>
#include <vector>

#include "database/calibfit/iface/FittingEnumDef.hpp"
#include "settings/SysCfg.h"

QT_CHARTS_USE_NAMESPACE

namespace Ui {
class SegmentConfigDlg;
}
class SegmentedChartView;

// Widget geometry and the form itself live in SegmentConfigDlg.ui (Qt Designer).
// Only dynamic breakpoint rows and chart data are created at runtime.
class SegmentConfigDlg final : public QDialog {
  Q_OBJECT

public:
  SegmentConfigDlg(calibfit::FittingAlgo algorithm,
                   const std::vector<double> &x,
                   const std::vector<double> &y,
                   const std::vector<double> &savedBreakpoints,
                   bool hasExistingConfiguration, ThemeMode theme,
                   QWidget *parent = nullptr, unsigned savedDegree = 2,
                   bool savedAutomaticSpline = false);
  ~SegmentConfigDlg() override;

  std::vector<double> breakpoints() const;
  unsigned degree() const;
  bool automaticSpline() const;

private:
  void resetToDefault();
  void rebuildSelectors();
  void moveBreakpoint(int index, double atConcentration);
  void refreshPreview();
  int maxSegments() const;
  void updateAvailableSegmentCounts();
  std::vector<double> displayBreakpoints() const;
  void applyChartTheme();

  Ui::SegmentConfigDlg *ui = nullptr;
  calibfit::FittingAlgo m_algorithm;
  ThemeMode m_theme;
  std::vector<double> m_x, m_y;
  QVector<int> m_indices;
  SegmentedChartView *m_view = nullptr;
  QChart *m_chart = nullptr;
  bool m_ready = false;
};
