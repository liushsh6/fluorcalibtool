#ifndef POMODELFILED_H
#define POMODELFILED_H

#include "Utils/TypeCaster.h"

template <typename PO>
class PoModelFiled {
 public:
  PoModelFiled() {}
  PoModelFiled(const QString &headerName, int colWidth,
               std::function<QVariant(const PO *)> getPtr)
      : m_headerName(headerName), m_colWidth(colWidth), m_poGetPtr(getPtr) {}

 public:
  int m_colWidth;
  QString m_headerName;
  std::function<QVariant(const PO *)> m_poGetPtr;
  //  std::function<void(PO *, const QVariant)> m_poSetPtr;
};

#endif  // POMODELFILED_H
