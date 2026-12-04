#ifndef CALIBRATIONCONFIGDLG_H
#define CALIBRATIONCONFIGDLG_H
#include "database/po/ItemPo.h"
#include <QDialog>
class QComboBox;
class QTableWidgetItem;
namespace Ui {
class CalibrationConfigDlg;
}
class CalibrationConfigDlg final : public QDialog {
  Q_OBJECT
public:
  explicit CalibrationConfigDlg(const ItemPo &document,
                                QWidget *parent = nullptr);
  ~CalibrationConfigDlg() override;
  const ItemPo &document() const { return m_document; }
public slots:
  void accept() override;
private slots:
  void on_btnAddProfile_clicked();
  void on_btnRenameProfile_clicked();
  void on_btnDeleteProfile_clicked();
  void on_btnAddRow_clicked();
  void on_btnRemoveRow_clicked();
  void onRangeCellChanged(QTableWidgetItem *cell);

private:
  struct RangeDraft {
    QString min, max, label;
    bool normal = false;
    EntityId id = 0; // Database identity of a persisted range row.
    QString tag;
  };
  struct ProfileDraft {
    EntityId id;
    QString name;
    QVector<RangeDraft> ranges;
  };
  static QVector<RangeDraft> defaultRanges();
  void loadDrafts();
  void initializeBindingTable();
  EntityId selectedProfile() const;
  int selectedRangeRow() const;
  ProfileDraft *profile(EntityId id);
  const ProfileDraft *profile(EntityId id) const;
  void updateRowActions();
  void showProfile();
  void refreshRangeCombos();
  void refreshProfiles(EntityId wantedId);
  bool buildDocument(ItemPo &candidate, QString &error,
                     QString &errorPath) const;
  void focusValidationError(const QString &path);
  Ui::CalibrationConfigDlg *ui;
  ItemPo m_document;
  QVector<ProfileDraft> m_profiles;
  QVector<BindingPo> m_bindings;
  QVector<QComboBox *> m_rangeCombos;
};
#endif
