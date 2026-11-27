#include "CoefficientEditorWgt.h"
#include "TableViewClipboard.h"
#include "ModuleEditGuard.h"
#include <QApplication>
#include <QClipboard>
#include <QEvent>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSplitter>
#include <QStandardItemModel>
#include <QStringList>
#include <QSvgRenderer>
#include <QTableView>
#include <QVBoxLayout>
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
  return QString::number(double(value), 'g', std::numeric_limits<float>::max_digits10);
}
}

CoefficientEditorWgt::CoefficientEditorWgt(QWidget *parent)
    : QWidget(parent), m_formula(new QLabel(this)),
      m_table(new QTableView(this)), m_model(new QStandardItemModel(this)),
      m_edit(new QPushButton(tr("编辑系数"), this)),
      m_apply(new QPushButton(tr("确定"), this)),
      m_cancel(new QPushButton(tr("取消"), this)),
      m_copy(new QPushButton(tr("复制系数"), this)),
      m_paste(new QPushButton(tr("粘贴系数"), this)) {
  auto *outer = new QHBoxLayout(this);
  outer->setContentsMargins(0, 0, 0, 0);
  auto *splitter = new QSplitter(Qt::Horizontal, this);
  splitter->setObjectName("coefficientSplitter");
  splitter->setChildrenCollapsible(false);
  outer->addWidget(splitter);
  m_formula->setObjectName("lblFunc");
  m_formula->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
  m_formula->setMinimumWidth(90);
  m_formula->setAlignment(Qt::AlignCenter);
  m_formula->installEventFilter(this);
  splitter->addWidget(m_formula);

  auto *right = new QWidget(splitter);
  auto *layout = new QVBoxLayout(right);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(4);
  m_table->setObjectName("tableViewCoefficients");
  m_table->setModel(m_model);
  m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
  m_table->setSelectionBehavior(QAbstractItemView::SelectItems);
  m_table->setMinimumSize(0, 0);
  m_table->setSizeAdjustPolicy(QAbstractScrollArea::AdjustIgnored);
  m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  m_table->horizontalHeader()->setMinimumSectionSize(76);
  m_table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
  m_table->verticalHeader()->setDefaultSectionSize(26);
  layout->addWidget(m_table, 1);

  auto *actions = new QHBoxLayout;
  actions->setSpacing(4);
  actions->addWidget(m_copy);
  actions->addWidget(m_paste);
  actions->addStretch();
  actions->addWidget(m_edit);
  actions->addWidget(m_cancel);
  actions->addWidget(m_apply);
  layout->addLayout(actions);
  splitter->addWidget(right);
  splitter->setStretchFactor(0, 3);
  splitter->setStretchFactor(1, 7);
  splitter->setSizes({300, 700});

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
}

void CoefficientEditorWgt::setFormula(const QString &icon) {
  m_icon = icon;
  renderFormula();
}

void CoefficientEditorWgt::applyTheme(ThemeMode theme) {
  m_theme = theme;
  renderFormula();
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
  setEditing(false);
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
  m_copy->setEnabled(m_saved.has_value() || m_editing);
  m_apply->setVisible(m_editing);
  m_cancel->setVisible(m_editing);
  m_paste->setVisible(m_editing);
  if (m_editing) {
    m_table->clearSelection();
    m_table->setCurrentIndex(m_model->index(0, first));
    m_table->setFocus();
  }
  if (changed) emit editingChanged(m_editing);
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
