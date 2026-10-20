#ifndef PEAKRANGECOLORS_H
#define PEAKRANGECOLORS_H

#include <QColor>
#include <array>

namespace PeakRangeColors {
// C、T1～T4 共用试剂条与图表区间的配色，保留原四种颜色。
inline QColor color(int index) {
  static const std::array<QColor, 5> colors{
      QColor("#76bbd0"), QColor("#d6a261"),
      QColor("#ae99df"), QColor("#8abfa1"), QColor("#d18aa8")};
  return colors[static_cast<std::size_t>(index) % colors.size()];
}

// 浅色表面使用深一档文字，区间填充仍保留原有柔和色。
inline QColor labelColor(int index, bool dark) {
  const QColor base = color(index);
  return dark ? base.lighter(120) : base.darker(170);
}
}

#endif // PEAKRANGECOLORS_H
