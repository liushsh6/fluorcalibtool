#ifndef CALIBRATIONCONFIGDLG_H
#define CALIBRATIONCONFIGDLG_H

#include <QDialog>
#include <QString>
#include <QVector>

#include "database/po/BindingPo.h"
#include "database/po/RangePo.h"
#include "database/po/RangeProfilePo.h"

class QComboBox;
class QTableWidgetItem;

namespace Ui {
class CalibrationConfigDlg;
}

class CalibrationConfigDlg final : public QDialog {
  Q_OBJECT

public:
  explicit CalibrationConfigDlg(const ItemPtr &item,
                                BindingPtrVect &deletedBindings,
                                RangeProfilePtrVect &deletedProfiles,
                                RangePtrVect &deletedRanges,
                                QWidget *parent = nullptr);
  ~CalibrationConfigDlg() override;

public slots:
  void accept() override;

private slots:
  void on_btnAddProfile_clicked();
  void on_btnDeleteProfile_clicked();
  void on_btnAddRow_clicked();
  void on_btnRemoveRow_clicked();
  void onProfileNameChanged(const QString &text);
  void onRangeCellChanged(QTableWidgetItem *cell);

private:
  struct RangeDraft {
    QString min;
    QString max;
    QString label;
    bool normal = false;
    RangePtr original;
  };

  struct ProfileDraft {
    RangeProfilePtr original;
    QString name;
    QVector<RangeDraft> ranges;
    bool active = true;
  };

  struct BindingDraft {
    SubItemPtr sub;
    SampTypePtr sample;
    BindingPtr original;
    FittingPtr fit;
    int rangeProfile = -1;
  };

  static QVector<RangeDraft> defaultRanges();

  void loadDrafts();
  void initializeBindingTable();
  int selectedProfile() const;
  int selectedRangeRow() const;
  void updateRowActions();
  void showProfile();
  void refreshRangeCombos();
  void refreshProfiles(int wantedIndex);
  bool validProfiles() const;
  bool validBindings() const;
  void applyDrafts();

  Ui::CalibrationConfigDlg *ui = nullptr;
  ItemPtr m_item;
  BindingPtrVect &m_deletedBindings;
  RangeProfilePtrVect &m_deletedProfiles;
  RangePtrVect &m_deletedRanges;
  QVector<ProfileDraft> m_profiles;
  QVector<BindingDraft> m_bindings;
  QVector<QComboBox *> m_rangeCombos;
};

#endif // CALIBRATIONCONFIGDLG_H
