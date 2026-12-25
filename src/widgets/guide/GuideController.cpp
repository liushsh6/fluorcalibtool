#include "edition.hpp"
#include "GuideController.h"

#include "widgets/dialog/NewItemDlg.h"
#include "widgets/widget/IPageWidget.h"
#include <QApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QKeySequence>
#include <QPalette>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <utility>

namespace {
class GuideOverlay final : public QWidget {
public:
  explicit GuideOverlay(QWidget *parent) : QWidget(parent) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setFocusPolicy(Qt::NoFocus);
  }
  void setHighlight(const QRect &rect) {
    if (m_highlight == rect) return;
    m_highlight = rect;
    update();
  }
protected:
  void paintEvent(QPaintEvent *) override {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QPainterPath shade;
    shade.setFillRule(Qt::OddEvenFill);
    shade.addRect(QRectF(rect()));
    if (!m_highlight.isEmpty())
      shade.addRoundedRect(QRectF(m_highlight), 5, 5);
    painter.fillPath(shade, QColor(0, 0, 0, 116));
    if (!m_highlight.isEmpty()) {
      painter.setPen(QPen(QColor(65, 150, 235), 2));
      painter.setBrush(Qt::NoBrush);
      painter.drawRoundedRect(QRectF(m_highlight), 5, 5);
    }
  }
private:
  QRect m_highlight;
};
} // namespace

GuideController::GuideController(QWidget *host, QStackedWidget *pages,
                                 Navigate navigate, HasProject hasProject)
    : QObject(host), m_host(host), m_pages(pages),
      m_navigate(std::move(navigate)), m_hasProject(std::move(hasProject)),
      m_overlay(new GuideOverlay(host)), m_card(new QFrame(host)),
      m_timer(new QTimer(this)),
      m_escape(new QShortcut(QKeySequence(Qt::Key_Escape), host)) {
  m_steps = {
#if FLUORCALIBTOOL_LITE
    {EHome, "btnImportQr", tr("导入仪器试剂二维码"), tr("导入仪器试剂二维码，或在主页选择已导入的项目。")},
#else
    {EHome, "btnAdd", tr("创建或选择试剂项目"), tr("点击新增试剂项目，或在主页选择已有项目。建议使用专门的练习项目，避免修改生产数据。")},
    {EItem, "groupBox", tr("基本参数"), tr("核对项目名称、代号、批号、适用机型和采样个数。")},
    {EItem, "cbbPeakType", tr("测试参数"), tr("选择经过验证的峰值算法，核对孵育时间和其他测试参数。")},
    {EItem, "groupBox_3", tr("峰区间"), tr("根据实际检测卡设置峰区间；确认检测项目公式和样本类型后保存。")},
#endif
    {ETest, "groupBox_8", tr("实验选项"), tr("选择样本类型及溶液序号。已有定标数据时可直接进入拟合页。")},
    {ETest, "btnMeasure", tr("采集与统计"), tr("连接仪器后设置重复次数和间隔，按实际实验要求测试。没有仪器可以跳过此操作。")},
    {ETest, "commandLinkButton", tr("转入拟合"), tr("按溶液序号汇总反应度并转入拟合。没有测量记录时，可下一步手动录入定标点。")},
    {EFitting, "tableViewCalib", tr("录入定标点"), tr("核对或录入已知浓度和对应反应度，选择合适的拟合算法及范围。")},
    {EFitting, "btnFitting", tr("拟合曲线"), tr("执行拟合，查看曲线与偏差。拟合失败时先修正定标数据或算法配置。")},
    {EFitting, "tableViewVerify", tr("计算验证"), tr("使用已知反应度反算浓度，检查偏差和适用范围。决定系数 R² 不能单独证明定标准确性。")},
    {EFitting, "btnCalibrationConfig", tr("绑定与参考范围"), tr("为检测项目和样本类型配置曲线、参考范围及校准系数，确认完整后保存。")},
#if FLUORCALIBTOOL_LITE
    {EGenerate, "btnGenerateQRcode", tr("生成试剂数据"), tr("按需生成二维码或试剂文件。练习数据不得用于实际检测。")},
#else
    {EGenerate, "btnGenerateQRcode", tr("生成试剂数据"), tr("检查数据预览，按需生成二维码或试剂文件。练习数据不得用于实际检测或写卡。")},
#endif
  };
  m_overlay->setObjectName("guideOverlay");
  m_card->setObjectName("guideCard");
  m_card->setFrameShape(QFrame::StyledPanel);
  m_card->setAutoFillBackground(true);
  m_card->setBackgroundRole(QPalette::Window);
  auto *layout = new QVBoxLayout(m_card);
  layout->setContentsMargins(16, 14, 16, 14);
  layout->setSpacing(10);
  m_progress = new QLabel(m_card);
  m_title = new QLabel(m_card);
  m_description = new QLabel(m_card);
  m_notice = new QLabel(m_card);
  m_progress->setObjectName("guideProgress");
  m_title->setObjectName("guideTitle");
  m_notice->setObjectName("guideNotice");
  auto font = m_title->font();
  font.setBold(true);
  font.setPointSizeF(font.pointSizeF() + 3);
  m_title->setFont(font);
  for (auto *label : {m_title, m_description, m_notice}) {
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
  }
  layout->addWidget(m_progress);
  layout->addWidget(m_title);
  layout->addWidget(m_description);
  layout->addWidget(m_notice);
  m_return = new QPushButton(tr("返回本步骤"), m_card);
  m_return->setObjectName("guideReturn");
  layout->addWidget(m_return);
  auto *links = new QHBoxLayout;
  m_manual = new QPushButton(tr("用户手册"), m_card);
  m_exit = new QPushButton(m_card);
  m_exit->setObjectName("guideExit");
  links->addWidget(m_manual);
  links->addStretch();
  links->addWidget(m_exit);
  layout->addLayout(links);
  auto *buttons = new QHBoxLayout;
  m_previous = new QPushButton(tr("上一步"), m_card);
  m_next = new QPushButton(m_card);
  m_previous->setObjectName("guidePrevious");
  m_next->setObjectName("guideNext");
  buttons->addStretch();
  buttons->addWidget(m_previous);
  buttons->addWidget(m_next);
  layout->addLayout(buttons);
  connect(m_previous, &QPushButton::clicked, this, [this] { advance(-1); });
  connect(m_next, &QPushButton::clicked, this, [this] { advance(1); });
  connect(m_exit, &QPushButton::clicked, this, &GuideController::stop);
  connect(m_return, &QPushButton::clicked, this, &GuideController::returnToStep);
  connect(m_manual, &QPushButton::clicked, this, &GuideController::manualRequested);
  connect(m_escape, &QShortcut::activated, this, &GuideController::stop);
  connect(m_timer, &QTimer::timeout, this, &GuideController::refresh);
  m_timer->setInterval(80);
  m_escape->setEnabled(false);
  m_overlay->hide();
  m_card->hide();
}

void GuideController::start() {
  if (m_running) {
    refresh();
    return;
  }
  m_running = true;
  m_index = -1;
  updateText();
  refresh();
  m_timer->start();
}

void GuideController::prepareNewItemDialog(NewItemDlg *dialog) {
  if (!m_running || m_index != 0 || m_navigating ||
      m_pages->currentIndex() != EHome)
    return;
  dialog->setGuideText(
      tr("新手引导 · %1 / %2").arg(m_index + 1).arg(m_steps.size()) +
      QStringLiteral("\n") +
      tr("填写适用机型、试剂批号、项目名称和代号，确认过期日期与采样个数，再点击确定。建议使用练习项目；创建成功后返回引导，点击下一步。"));
}

void GuideController::stop() {
  if (!m_running) return;
  m_running = false;
  m_timer->stop();
  m_escape->setEnabled(false);
  m_card->hide();
  m_overlay->hide();
}

void GuideController::advance(int direction) {
  if (!m_running || m_navigating) return;
  const int next = m_index + direction;
  if (next >= m_steps.size()) {
    stop();
    return;
  }
  if (next < -1) return;
  if (next >= 0) {
    const auto &step = m_steps[next];
    if (step.page != EHome && !m_hasProject()) {
      m_notice->setText(tr("请先创建或选择一个试剂项目，再继续引导。"));
      m_notice->show();
      refresh();
      return;
    }
    m_navigating = true;
    const bool switched = m_navigate(step.page);
    m_navigating = false;
    if (!m_running) return;
    if (!switched) {
      m_notice->setText(tr("页面尚未切换，请先完成现有的保存或校验操作。"));
      m_notice->show();
      refresh();
      return;
    }
  }
  m_index = next;
  updateText();
  refresh();
}

void GuideController::returnToStep() {
  if (!m_running || m_navigating || m_index < 0) return;
  m_navigating = true;
  const bool switched = m_navigate(m_steps[m_index].page);
  m_navigating = false;
  if (!m_running) return;
  if (switched) {
    m_notice->clear();
    m_notice->hide();
  } else {
    m_notice->setText(m_hasProject() ? tr("页面尚未切换，请先完成现有的保存或校验操作。") : tr("请先创建或选择一个试剂项目，再继续引导。"));
    m_notice->show();
  }
  refresh();
}

void GuideController::updateText() {
  m_notice->clear();
  m_notice->hide();
  const bool intro = m_index < 0;
  m_progress->setText(intro ? tr("快速入门")
                          : tr("新手引导 · %1 / %2").arg(m_index + 1).arg(m_steps.size()));
  m_title->setText(intro ? tr("欢迎使用 FluorCalibTool") : m_steps[m_index].title);
  m_description->setText(intro ? tr("跟随引导了解试剂配置、实验、拟合和生成流程。引导不会自动修改数据或操作仪器，可随时退出。") : m_steps[m_index].description);
  m_previous->setVisible(!intro);
  m_next->setText(intro ? tr("开始引导")
                       : m_index == m_steps.size() - 1 ? tr("完成") : tr("下一步"));
  m_exit->setText(intro ? tr("暂不引导") : tr("退出引导"));
  m_return->hide();
}

QWidget *GuideController::resolveTarget() const {
  if (m_index < 0) return nullptr;
  const auto &step = m_steps[m_index];
  if (m_pages->currentIndex() != step.page) return nullptr;
  auto *target = m_pages->currentWidget()->findChild<QWidget *>(QString::fromLatin1(step.target));
  return target && target->isVisibleTo(m_host) ? target : nullptr;
}

void GuideController::refresh() {
  if (!m_running) return;
  // Dialogs and device acquisition retain their existing modality and controls.
  const bool suspended = m_navigating || !m_host->isVisible() ||
                         !m_host->isEnabled() || QApplication::activeModalWidget();
  m_escape->setEnabled(!suspended);
  if (suspended) {
    m_card->hide();
    m_overlay->hide();
    return;
  }
  const auto *target = resolveTarget();
  const bool missing = m_index >= 0 && !target;
  m_return->setVisible(missing);
  if (missing && m_notice->text().isEmpty()) {
    m_notice->setText(tr("请先返回本步骤所在页面，或退出引导继续操作。"));
    m_notice->show();
  } else if (!missing && m_notice->text() == tr("请先返回本步骤所在页面，或退出引导继续操作。")) {
    m_notice->clear();
    m_notice->hide();
  }
  // Keep the next step available for optional operations; a click does not
  // certify any calibration, measurement or export as successful.
  QRect highlight;
  if (target) {
    highlight = QRect(target->mapTo(m_host, QPoint()), target->size())
                    .adjusted(-4, -4, 4, 4).intersected(m_host->rect());
  }
  m_overlay->setGeometry(m_host->rect());
  static_cast<GuideOverlay *>(m_overlay)->setHighlight(highlight);
  m_overlay->show();
  m_overlay->raise();
  const int margin = 14;
  m_card->setFixedWidth(qMin(390, qMax(1, m_host->width() - 2 * margin)));
  m_card->adjustSize();
  const QSize size = m_card->size();
  const int right = qMax(margin, m_host->width() - size.width() - margin);
  const int bottom = qMax(margin, m_host->height() - size.height() - margin);
  QPoint position(right, bottom);
  if (m_index < 0) {
    position = QPoint(qMax(0, (m_host->width() - size.width()) / 2),
                      qMax(0, (m_host->height() - size.height()) / 2));
  } else {
    const QPoint candidates[] = {{right, bottom}, {right, margin},
                                {margin, bottom}, {margin, margin}};
    auto overlap = [&](const QPoint &p) {
      const QRect intersection = QRect(p, size).intersected(highlight);
      return intersection.width() * intersection.height();
    };
    for (const auto &candidate : candidates)
      if (overlap(candidate) < overlap(position)) position = candidate;
  }
  m_card->move(position);
  m_card->show();
  m_card->raise();
}
