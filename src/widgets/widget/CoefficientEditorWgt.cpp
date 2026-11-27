#include "CoefficientEditorWgt.h"
#include "TableViewClipboard.h"
#include "ModuleEditGuard.h"
#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QClipboard>
#include <QEvent>
#include <QFontMetrics>
#include <QHeaderView>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSplitter>
#include <QStandardItemModel>
#include <QStringList>
#include <QSvgRenderer>
#include <QTableView>
#include <QVariant>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
QPixmap themedFormulaPixmap(const QString &iconName, ThemeMode theme,
                            const QSize &availableSize,
                            qreal devicePixelRatio) {
  if (iconName.isEmpty() || availableSize.isEmpty())
    return QPixmap();

  QSvgRenderer renderer(QStringLiteral(":/Res/calibfit/%1").arg(iconName));
  const QSizeF sourceSize = renderer.viewBoxF().size();
  if (!renderer.isValid() || sourceSize.isEmpty())
    return QPixmap();

  // Keep the formula legible without changing the two-column layout.
  const qreal contentWidth = qMax(0, availableSize.width() - 24);
  const qreal contentHeight = qMax(0, availableSize.height() - 20);
  const qreal scale =
      std::min(qreal(1.8), std::min(contentWidth / sourceSize.width(),
                                    contentHeight / sourceSize.height()));
  if (!(scale > 0.0))
    return QPixmap();

  const QSizeF displaySize = sourceSize * scale;
  const qreal dpr = qMax(qreal(1.0), devicePixelRatio);
  const QSize pixelSize(int(std::ceil(displaySize.width() * dpr)),
                        int(std::ceil(displaySize.height() * dpr)));
  QImage image(pixelSize, QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::transparent);
  {
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(dpr, dpr);
    renderer.render(&painter, QRectF(QPointF(0.0, 0.0), displaySize));
  }
  if (theme == ThemeMode::VsDark) {
    QPainter painter(&image);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(image.rect(), Qt::white);
  }

  QPixmap pixmap = QPixmap::fromImage(image);
  pixmap.setDevicePixelRatio(dpr);
  return pixmap;
}


int scalarCount(calibfit::FittingAlgo algo) {
  using A = calibfit::FittingAlgo;
  switch (algo) {
  case A::Linear: case A::Log: case A::Exp: case A::Power: return 2;
  case A::Hill: case A::Logist3P: return 3;
  case A::Logist4P: case A::MMF: return 4;
  case A::Logist5P: case A::Exp5P: return 5;
  default: return 0;
  }
}

QString number(float value) {
  // Nine significant digits round-trip a float. Expand the exponent rather
  // than rounding to a fixed number of decimal places (which can erase small
  // but meaningful coefficients). Use the exact integer for the float limit.
  if (std::abs(value) == std::numeric_limits<float>::max())
    return QString::number(double(value), 'f', 0);
  QString text = QString::number(double(value), 'g',
                                 std::numeric_limits<float>::max_digits10);
  const int e = text.indexOf(QLatin1Char('e'), 0, Qt::CaseInsensitive);
  if (e < 0) return text;

  const int exponent = text.mid(e + 1).toInt();
  QString digits = text.left(e);
  const bool negative = digits.startsWith(QLatin1Char('-'));
  if (negative) digits.remove(0, 1);
  const int dot = digits.indexOf(QLatin1Char('.'));
  const int decimal = (dot < 0 ? digits.size() : dot) + exponent;
  digits.remove(QLatin1Char('.'));
  if (decimal <= 0)
    digits.prepend(QStringLiteral("0.") + QString(-decimal, QLatin1Char('0')));
  else if (decimal >= digits.size())
    digits.append(QString(decimal - digits.size(), QLatin1Char('0')));
  else
    digits.insert(decimal, QLatin1Char('.'));
  if (negative) digits.prepend(QLatin1Char('-'));
  return digits;
}
}

CoefficientEditorWgt::CoefficientEditorWgt(QWidget *parent)
    : QWidget(parent), m_formula(new QLabel(this)),
      m_title(new QLabel(this)),
      m_table(new QTableView(this)), m_model(new QStandardItemModel(this)),
      m_edit(new QPushButton(tr("编辑系数"), this)),
      m_apply(new QPushButton(tr("确定"), this)),
      m_cancel(new QPushButton(tr("取消"), this)),
      m_copy(new QPushButton(tr("复制系数"), this)),
      m_paste(new QPushButton(tr("粘贴系数"), this)) {
  // One full-width command bar, one resizable result pane. No independent
  // centering, fixed-size table container, or per-algorithm layout.
  auto *outer = new QVBoxLayout(this);
  outer->setContentsMargins(6, 4, 6, 4);
  outer->setSpacing(4);

  auto *toolbar = new QWidget(this);
  toolbar->setObjectName("coefficientToolbar");
  auto *actions = new QHBoxLayout(toolbar);
  actions->setContentsMargins(0, 0, 0, 0);
  actions->setSpacing(4);
  m_title->setObjectName("lblCoefficientTitle");
  auto font = m_title->font();
  font.setBold(true);
  m_title->setFont(font);
  actions->addWidget(m_title);
  actions->addStretch();
  actions->addWidget(m_copy);
  actions->addWidget(m_paste);
  actions->addWidget(m_edit);
  actions->addWidget(m_cancel);
  actions->addWidget(m_apply);
  outer->addWidget(toolbar);

  auto *splitter = new QSplitter(Qt::Horizontal, this);
  splitter->setObjectName("coefficientSplitter");
  splitter->setChildrenCollapsible(false);
  splitter->setHandleWidth(5);
  outer->addWidget(splitter, 1);

  auto *formulaPane = new QWidget(splitter);
  formulaPane->setMinimumWidth(110);
  formulaPane->setMaximumWidth(320);
  auto *formulaLayout = new QVBoxLayout(formulaPane);
  formulaLayout->setContentsMargins(4, 2, 4, 0);
  formulaLayout->setSpacing(0);
  m_formula->setObjectName("lblFunc");
  m_formula->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
  m_formula->setMaximumHeight(112);
  m_formula->setAlignment(Qt::AlignCenter);
  m_formula->installEventFilter(this);
  formulaLayout->addWidget(m_formula, 1);
  formulaLayout->addStretch();
  splitter->addWidget(formulaPane);

  m_table->setObjectName("tableViewCoefficients");
  m_table->setModel(m_model);
  m_table->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  m_table->setSizeAdjustPolicy(QAbstractScrollArea::AdjustIgnored);
  m_table->setMinimumSize(0, 0);
  m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
  m_table->setSelectionBehavior(QAbstractItemView::SelectItems);
  m_table->setShowGrid(false);
  m_table->setAlternatingRowColors(true);
  m_table->setWordWrap(false);
  m_table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
  m_table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
  auto *header = m_table->horizontalHeader();
  header->setSectionResizeMode(QHeaderView::Interactive);
  header->setDefaultAlignment(Qt::AlignCenter);
  header->setMinimumSectionSize(90);
  header->setStretchLastSection(false);
  m_table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
  m_table->verticalHeader()->setDefaultSectionSize(
      qMax(25, m_table->fontMetrics().height() + 8));
  splitter->addWidget(m_table);
  splitter->setStretchFactor(0, 1);
  splitter->setStretchFactor(1, 3);
  splitter->setSizes({220, 660});

  m_edit->setObjectName("btnEditCoefficients");
  m_apply->setObjectName("btnApplyCoefficients");
  m_cancel->setObjectName("btnCancelCoefficients");
  m_copy->setObjectName("btnCopyCoefficients");
  m_paste->setObjectName("btnPasteCoefficients");
  m_edit->setToolTip(tr("手动替换当前系数。再次拟合将重新计算系数。"));
  m_paste->setToolTip(tr("粘贴完整系数，不包含参数名或起始浓度。"));
  connect(m_edit, &QPushButton::clicked, this, [this] { setEditing(true); });
  connect(m_cancel, &QPushButton::clicked, this, [this] {
    populate();
    setEditing(false);
  });
  connect(m_apply, &QPushButton::clicked, this, [this] {
    finishActiveEditor(this);
    emit applyRequested();
  });
  connect(m_copy, &QPushButton::clicked, this, &CoefficientEditorWgt::copyCoefficients);
  connect(m_paste, &QPushButton::clicked, this, &CoefficientEditorWgt::pasteCoefficients);
  // Excel or another fitting tool may still supply exponential notation.
  // Normalize valid input immediately, without changing the persisted float.
  connect(m_model, &QStandardItemModel::itemChanged, this, [this](QStandardItem *item) {
    if (!m_editing || item->column() == 0 ||
        !item->text().contains(QLatin1Char('e'), Qt::CaseInsensitive))
      return;
    bool ok = false;
    const double value = item->text().trimmed().toDouble(&ok);
    if (!ok || !std::isfinite(value) ||
        std::abs(value) > std::numeric_limits<float>::max() ||
        (value != 0 && float(value) == 0))
      return;
    item->setText(number(float(value)));
    m_table->setColumnWidth(item->column(),
        qMax(m_table->columnWidth(item->column()),
             m_table->fontMetrics().horizontalAdvance(item->text()) + 24));
  });
  setEditing(false);
  applyTheme(m_theme);
}

void CoefficientEditorWgt::setFormula(const QString &icon) {
  m_icon = icon;
  renderFormula();
}

void CoefficientEditorWgt::applyTheme(ThemeMode theme) {
  m_theme = theme;
  const bool dark = theme == ThemeMode::VsDark;
  m_table->setStyleSheet(QStringLiteral(
      "QTableView#tableViewCoefficients { padding: 0; border-radius: 0; "
      "alternate-background-color: %1; }"
      "QTableView#tableViewCoefficients::item { padding: 0 8px; border-radius: 0; }"
      "QTableView#tableViewCoefficients QHeaderView::section { padding: 3px 6px; border-right: 0; }")
      .arg(dark ? QStringLiteral("#252526") : QStringLiteral("#f6f7f9")));
  renderFormula();
  updateCellAppearance();
}

bool CoefficientEditorWgt::eventFilter(QObject *watched, QEvent *event) {
  if (watched == m_formula && event->type() == QEvent::Resize)
    renderFormula();
  return QWidget::eventFilter(watched, event);
}

void CoefficientEditorWgt::renderFormula() {
  m_formula->setPixmap(themedFormulaPixmap(m_icon, m_theme, m_formula->size(),
                                           m_formula->devicePixelRatioF()));
}

void CoefficientEditorWgt::setResult(
    calibfit::FittingAlgo algo,
    const std::optional<calibfit::Coefficients> &coefficients,
    const QVector<double> &origins, int degree, bool available) {
  using A = calibfit::FittingAlgo;
  m_shape = {};
  m_saved = coefficients;
  m_available = available;
  if (coefficients) {
    m_shape = *coefficients;
  } else if (const int count = scalarCount(algo)) {
    m_shape.scalar_count = count;
  } else if (!origins.isEmpty() &&
             origins.size() <= int(calibfit::Limits::max_spline_segments)) {
    m_shape.segment_count = origins.size();
    m_shape.degree = algo == A::Poly ? degree : 0;
    m_shape.coeff_count = algo == A::MultiLine ? 2 :
                          algo == A::SplineCubic ? 4 : degree + 1;
    for (int i = 0; i < origins.size(); ++i)
      m_shape.segments[i].x0 = float(origins[i]);
  }
  m_available = m_available && (m_shape.scalar_count || m_shape.segment_count);
  m_algo = algo;
  const bool segmented = m_shape.segment_count != 0;
  QStringList headers;
  if (segmented) {
    headers << tr("起始浓度");
    if (algo == A::MultiLine) headers << "k" << "b";
    else for (int i = 0; i < m_shape.coeff_count; ++i)
      headers << QString(QChar('a' + i));
  } else if (m_shape.scalar_count) {
    headers << tr("参数") << tr("数值");
  }

  m_model->clear();
  m_model->setHorizontalHeaderLabels(headers);
  populate();

  auto *header = m_table->horizontalHeader();
  header->setStretchLastSection(false);
  header->setSectionResizeMode(QHeaderView::Interactive);
  m_table->resizeColumnsToContents();
  // Decimal notation can be long. Keep content-sized columns and scroll
  // horizontally when needed instead of truncating significant digits.
  for (int col = 0; col < headers.size(); ++col) {
    const int minimum = col == 0 ? 104 : 132;
    m_table->setColumnWidth(col, qMax(minimum, m_table->columnWidth(col)));
  }
  header->setStretchLastSection(!segmented && m_shape.scalar_count);
  setEditing(false);
}

void CoefficientEditorWgt::populate() {
  const bool segmented = m_shape.segment_count != 0;
  const int rows = segmented ? m_shape.segment_count : m_shape.scalar_count;
  m_model->setRowCount(rows);
  m_table->verticalHeader()->setVisible(segmented);
  for (int row = 0; row < rows; ++row) {
    const QString key = segmented ? number(m_shape.segments[row].x0)
        : m_algo == calibfit::FittingAlgo::Linear
            ? QString(row == 0 ? "k" : "b")
            : QString(QChar('a' + row));
    auto *label = new QStandardItem(key);
    label->setTextAlignment((segmented ? Qt::AlignRight : Qt::AlignLeft) |
                            Qt::AlignVCenter);
    label->setEditable(false);
    m_model->setItem(row, 0, label);

    const int count = segmented ? m_shape.coeff_count : 1;
    for (int j = 0; j < count; ++j) {
      QString value;
      if (m_saved)
        value = number(segmented ? m_saved->segments[row].coeffs[j] :
                                   m_saved->scalars[row]);
      auto *item = new QStandardItem(value);
      item->setTextAlignment((segmented ? Qt::AlignRight : Qt::AlignLeft) |
                             Qt::AlignVCenter);
      m_model->setItem(row, j + 1, item);
    }
  }
}

void CoefficientEditorWgt::setEditing(bool editing) {
  const bool next = editing && m_available;
  const bool changed = m_editing != next;
  m_editing = next;
  for (int row = 0; row < m_model->rowCount(); ++row)
    for (int col = 1; col < m_model->columnCount(); ++col)
      m_model->item(row, col)->setEditable(m_editing);
  m_table->setEditTriggers(m_editing
      ? QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed |
        QAbstractItemView::AnyKeyPressed
      : QAbstractItemView::NoEditTriggers);
  m_edit->setVisible(!m_editing);
  m_edit->setEnabled(m_available);
  m_copy->setVisible(!m_editing);
  m_copy->setEnabled(m_saved.has_value());
  m_apply->setVisible(m_editing);
  m_cancel->setVisible(m_editing);
  m_paste->setVisible(m_editing);
  if (m_editing) {
    m_table->clearSelection();
    m_table->setCurrentIndex(m_model->index(0, 1));
    m_table->setFocus();
  }
  QString title = m_editing ? tr("编辑系数") : tr("公式系数");
  if (m_shape.segment_count)
    title += QStringLiteral("  ·  ") + tr("%1 段").arg(m_shape.segment_count);
  m_title->setText(title);
  updateCellAppearance();
  if (changed) emit editingChanged(m_editing);
}

void CoefficientEditorWgt::updateCellAppearance() {
  const bool dark = m_theme == ThemeMode::VsDark;
  const QBrush originText(dark ? QColor("#9da3ac") : QColor("#646b73"));
  const QBrush editableBackground(dark ? QColor("#25394c") : QColor("#eaf3fd"));
  for (int row = 0; row < m_model->rowCount(); ++row) {
    for (int col = 0; col < m_model->columnCount(); ++col) {
      auto *item = m_model->item(row, col);
      const bool readOnly = col == 0;
      item->setData(readOnly ? QVariant(originText) : QVariant(), Qt::ForegroundRole);
      item->setData(m_editing && !readOnly ? QVariant(editableBackground) : QVariant(),
                    Qt::BackgroundRole);
    }
  }
}

bool CoefficientEditorWgt::readCoefficients(calibfit::Coefficients &result,
                                            QString &error) const {
  if (!m_editing) return false;
  result = m_shape;
  const bool segmented = result.segment_count != 0;
  for (int row = 0; row < m_model->rowCount(); ++row) {
    for (int col = 1; col < m_model->columnCount(); ++col) {
      bool ok = false;
      const double value = m_model->index(row, col).data(Qt::EditRole).toString().trimmed().toDouble(&ok);
      if (!ok || !std::isfinite(value) ||
          std::abs(value) > std::numeric_limits<float>::max() ||
          (value != 0 && float(value) == 0)) {
        error = tr("第%1行 %2 系数无效或超出数值范围。")
            .arg(row + 1).arg(segmented
                ? m_model->headerData(col, Qt::Horizontal).toString()
                : m_model->index(row, 0).data().toString());
        return false;
      }
      if (segmented) result.segments[row].coeffs[col - 1] = float(value);
      else result.scalars[row] = float(value);
    }
  }
  return true;
}

void CoefficientEditorWgt::copyCoefficients() {
  QStringList rows;
  for (int row = 0; row < m_model->rowCount(); ++row) {
    QStringList cells;
    for (int col = 1; col < m_model->columnCount(); ++col)
      cells << m_model->index(row, col).data().toString();
    rows << cells.join('\t');
  }
  QApplication::clipboard()->setText(rows.join('\n'));
}

void CoefficientEditorWgt::pasteCoefficients() {
  if (!m_editing) return;
  QString text = QApplication::clipboard()->text().trimmed();
  text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
  text.replace(QChar('\r'), QChar('\n'));
  QStringList rows = text.split(QChar('\n'), Qt::KeepEmptyParts);
  // External fitting software commonly exports scalar parameters as one row.
  // Accept both a row and a column without changing the on-screen property grid.
  if (m_shape.scalar_count && rows.size() == 1)
    rows = rows.first().split(QChar('\t'), Qt::KeepEmptyParts);
  const int columns = m_model->columnCount() - 1;
  bool matches = rows.size() == m_model->rowCount();
  for (const auto &row : rows)
    matches = matches && row.split(QChar('\t'), Qt::KeepEmptyParts).size() == columns;
  if (!matches) {
    QMessageBox::warning(this, tr("提示"),
        tr("粘贴数据尺寸与当前系数表不一致，请仅复制系数数值。"));
    return;
  }
  m_table->clearSelection();
  m_table->setCurrentIndex(m_model->index(0, 1));
  TableViewClipboard::pasteText(m_table, rows.join(QChar('\n')));
}
