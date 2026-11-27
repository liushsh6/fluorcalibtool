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
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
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
// Size the complete formula/editor pair from its contents instead of
// stretching either half independently across the result tab.
class FormulaLabel final : public QLabel {
public:
  using QLabel::QLabel;
  QSize sizeHint() const override { return QSize(280, 100); }
  QSize minimumSizeHint() const override { return QSize(120, 48); }
};


class CoefficientTableView final : public QTableView {
public:
  using QTableView::QTableView;

  QSize sizeHint() const override {
    const int border = 2 * frameWidth();
    const int rowHeader = verticalHeader()->isHidden()
        ? 0 : verticalHeader()->sizeHint().width();
    return QSize(horizontalHeader()->length() + rowHeader + border +
                     verticalScrollBar()->sizeHint().width(),
                 horizontalHeader()->sizeHint().height() +
                     verticalHeader()->length() + border +
                     horizontalScrollBar()->sizeHint().height());
  }
};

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
  return QString::number(double(value), 'g', std::numeric_limits<float>::max_digits10);
}
}

CoefficientEditorWgt::CoefficientEditorWgt(QWidget *parent)
    : QWidget(parent), m_formula(new FormulaLabel(this)),
      m_title(new QLabel(this)),
      m_table(new CoefficientTableView(this)), m_model(new QStandardItemModel(this)),
      m_edit(new QPushButton(tr("编辑系数"), this)),
      m_apply(new QPushButton(tr("确定"), this)),
      m_cancel(new QPushButton(tr("取消"), this)),
      m_copy(new QPushButton(tr("复制系数"), this)),
      m_paste(new QPushButton(tr("粘贴系数"), this)) {
  auto *outer = new QHBoxLayout(this);
  outer->setContentsMargins(12, 4, 12, 4);
  auto *splitter = new QSplitter(Qt::Horizontal, this);
  splitter->setObjectName("coefficientSplitter");
  splitter->setChildrenCollapsible(false);
  splitter->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
  outer->addWidget(splitter, 0, Qt::AlignCenter);

  m_formula->setObjectName("lblFunc");
  m_formula->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
  m_formula->setMinimumWidth(120);
  m_formula->setAlignment(Qt::AlignCenter);
  m_formula->installEventFilter(this);
  splitter->addWidget(m_formula);

  auto *workspace = new QWidget(splitter);
  auto *layout = new QVBoxLayout(workspace);
  layout->setContentsMargins(8, 0, 0, 0);
  layout->setSpacing(4);
  layout->addStretch(1);

  auto *toolbar = new QWidget(workspace);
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
  layout->addWidget(toolbar);

  m_table->setObjectName("tableViewCoefficients");
  m_table->setModel(m_model);
  m_table->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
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
  header->setMinimumSectionSize(96);
  header->setDefaultSectionSize(132);
  header->setStretchLastSection(false);
  m_table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
  m_table->verticalHeader()->setDefaultSectionSize(26);
  layout->addWidget(m_table);
  layout->addStretch(1);
  connect(header, &QHeaderView::sectionResized, m_table,
          [this](int, int, int) { m_table->updateGeometry(); });

  splitter->addWidget(workspace);
  splitter->setStretchFactor(0, 0);
  splitter->setStretchFactor(1, 1);
  splitter->setSizes({280, 400});

  m_edit->setObjectName("btnEditCoefficients");
  m_apply->setObjectName("btnApplyCoefficients");
  m_cancel->setObjectName("btnCancelCoefficients");
  m_copy->setObjectName("btnCopyCoefficients");
  m_paste->setObjectName("btnPasteCoefficients");
  m_edit->setToolTip(tr("手动替换当前系数。再次拟合将重新计算系数。"));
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
  m_table->updateGeometry();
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
  const bool linear = algo == A::Linear || algo == A::MultiLine;
  QStringList headers;
  if (m_shape.segment_count) headers << tr("起始浓度");
  const int count = m_shape.scalar_count ? m_shape.scalar_count : m_shape.coeff_count;
  if (linear && count == 2) headers << "k" << "b";
  else for (int i = 0; i < count; ++i)
    headers << QString(QChar('a' + i));
  m_model->clear();
  m_model->setColumnCount(headers.size());
  m_model->setHorizontalHeaderLabels(headers);
  populate();
  m_table->resizeColumnsToContents();
  // Reserve room for a signed float with nine significant digits, including
  // scientific notation. Only grow individual columns when their text needs it.
  const int valueWidth = m_table->fontMetrics().horizontalAdvance(
      QStringLiteral("-1.23456789e-38")) + 24;
  for (int col = 0; col < m_model->columnCount(); ++col) {
    const int preferred = (m_shape.segment_count && col == 0)
        ? 104 : valueWidth;
    m_table->setColumnWidth(col, qMax(preferred, m_table->columnWidth(col)));
  }
  setEditing(false);
  m_table->updateGeometry();
  m_table->parentWidget()->updateGeometry();
  updateGeometry();
}

void CoefficientEditorWgt::populate() {
  const bool segmented = m_shape.segment_count != 0;
  const int rows = segmented ? m_shape.segment_count : (m_shape.scalar_count ? 1 : 0);
  const int count = segmented ? m_shape.coeff_count : m_shape.scalar_count;
  m_model->setRowCount(rows);
  m_table->verticalHeader()->setVisible(segmented);
  for (int row = 0; row < rows; ++row) {
    if (segmented) {
      auto *origin = new QStandardItem(number(m_shape.segments[row].x0));
      origin->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
      origin->setEditable(false);
      m_model->setItem(row, 0, origin);
    }
    for (int j = 0; j < count; ++j) {
      QString value;
      if (m_saved)
        value = number(segmented ? m_saved->segments[row].coeffs[j] :
                                   m_saved->scalars[j]);
      auto *item = new QStandardItem(value);
      item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
      m_model->setItem(row, j + int(segmented), item);
    }
  }
}

void CoefficientEditorWgt::setEditing(bool editing) {
  const bool next = editing && m_available;
  const bool changed = m_editing != next;
  m_editing = next;
  const int first = m_shape.segment_count ? 1 : 0;
  for (int row = 0; row < m_model->rowCount(); ++row)
    for (int col = first; col < m_model->columnCount(); ++col)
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
    m_table->setCurrentIndex(m_model->index(0, first));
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
      const bool origin = m_shape.segment_count && col == 0;
      item->setData(origin ? QVariant(originText) : QVariant(), Qt::ForegroundRole);
      item->setData(m_editing && !origin ? QVariant(editableBackground) : QVariant(),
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
    for (int col = int(segmented); col < m_model->columnCount(); ++col) {
      bool ok = false;
      const double value = m_model->index(row, col).data(Qt::EditRole).toString().trimmed().toDouble(&ok);
      if (!ok || !std::isfinite(value) ||
          std::abs(value) > std::numeric_limits<float>::max() ||
          (value != 0 && float(value) == 0)) {
        error = tr("第%1行 %2 系数无效或超出数值范围。")
            .arg(row + 1).arg(m_model->headerData(col, Qt::Horizontal).toString());
        return false;
      }
      if (segmented) result.segments[row].coeffs[col - 1] = float(value);
      else result.scalars[col] = float(value);
    }
  }
  return true;
}

void CoefficientEditorWgt::copyCoefficients() {
  QStringList rows;
  for (int row = 0; row < m_model->rowCount(); ++row) {
    QStringList cells;
    for (int col = m_shape.segment_count ? 1 : 0; col < m_model->columnCount(); ++col)
      cells << m_model->index(row, col).data().toString();
    rows << cells.join('\t');
  }
  QApplication::clipboard()->setText(rows.join('\n'));
}

void CoefficientEditorWgt::pasteCoefficients() {
  if (!m_editing) return;
  m_table->clearSelection();
  m_table->setCurrentIndex(m_model->index(0, m_shape.segment_count ? 1 : 0));
  TableViewClipboard::pasteText(m_table, QApplication::clipboard()->text());
}
