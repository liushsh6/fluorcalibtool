#pragma once

#include <QAbstractTableModel>
#include <QHash>
#include <QStringList>
#include <QVariant>
#include <QVector>

class QTableView;

// Both measurement tables present columns of this one ordered record list.
// A row key stays unchanged when a temporary database ID is assigned on save.
class MeasurementTableModel : public QAbstractTableModel {
  Q_OBJECT
public:
  struct Row {
    qint64 key = 0;
    qint64 recordId = 0;
    QVector<QVariant> raw;
    QVector<QVariant> results;
    QStringList tooltips;
  };

  explicit MeasurementTableModel(QObject *parent = nullptr);
  int rowCount(const QModelIndex &parent = {}) const override;
  int columnCount(const QModelIndex &parent = {}) const override;
  QVariant data(const QModelIndex &index,
                int role = Qt::DisplayRole) const override;
  QVariant headerData(int section, Qt::Orientation orientation,
                      int role = Qt::DisplayRole) const override;
  bool removeRows(int row, int count, const QModelIndex &parent = {}) override;

  int rawColumnCount() const { return m_rawColumns; }
  int resultColumnCount() const { return m_resultHeaders.size(); }
  int resultColumn(int column) const { return m_rawColumns + column; }
  const QStringList &resultHeaders() const { return m_resultHeaders; }
  QVariant resultValue(int row, int column) const;
  qint64 recordId(int row) const;
  qint64 rowKey(int row) const;
  int rowForKey(qint64 key) const;
  void setRawColumnCount(int count);
  void setResultHeaders(const QStringList &headers);
  void appendRow(Row row);
  void replaceResults(int row, QVector<QVariant> results, QStringList tooltips);
  void remapRecordIds(const QHash<qint64, qint64> &ids);
  void clear();

signals:
  void schemaAboutToChange();
  void schemaChanged();

private:
  QVector<Row> m_rows;
  int m_rawColumns = 600;
  QStringList m_resultHeaders;
  qint64 m_nextKey = 1;
};

void bindMeasurementTables(QTableView *rawView, QTableView *resultView,
                           MeasurementTableModel *model);
