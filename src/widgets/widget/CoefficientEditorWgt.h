#pragma once

#include "database/calibfit/core/Coefficients.hpp"
#include "database/calibfit/iface/FittingEnumDef.hpp"
#include "settings/SysCfg.h"
#include <QString>
#include <QVector>
#include <QWidget>
#include <optional>

class QLabel;
class QPushButton;
class QStandardItemModel;
class QTableView;
class QEvent;

// A transient coefficient draft. Only the page can publish it to the document.
class CoefficientEditorWgt : public QWidget {
  Q_OBJECT
public:
  explicit CoefficientEditorWgt(QWidget *parent = nullptr);
  void setFormula(const QString &icon);
  void applyTheme(ThemeMode theme);
  void setResult(calibfit::FittingAlgo algo,
                 const std::optional<calibfit::Coefficients> &coefficients,
                 const QVector<double> &origins, int degree, bool available,
                 const QVector<double> &segmentR2);
  bool isEditing() const { return m_editing; }
  bool readCoefficients(calibfit::Coefficients &result, QString &error) const;
  QString coefficientsText() const;

signals:
  void editingChanged(bool editing);
  void applyRequested();

protected:
  bool eventFilter(QObject *watched, QEvent *event) override;

private:
  void setEditing(bool editing);
  void populate();
  int coefficientColumnCount() const;
  void updateCellAppearance();
  void renderFormula();

  QLabel *m_formula;
  QLabel *m_title;
  QTableView *m_table;
  QStandardItemModel *m_model;
  QPushButton *m_edit, *m_apply, *m_cancel, *m_copy;
  QString m_icon;
  ThemeMode m_theme = ThemeMode::VsDark;
  calibfit::FittingAlgo m_algo = calibfit::FittingAlgo::Linear;
  calibfit::Coefficients m_coefficients{};
  QVector<double> m_segmentR2;
  bool m_hasCoefficients = false;
  bool m_available = false;
  bool m_editing = false;
};
