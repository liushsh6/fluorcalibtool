#pragma once

#include <QtCore>
#include <QtGui>
#include <cstring>
#include <string>

#include "EnumMappings.h"
#include "database/calibfit/iface/PcModelAdapter.hpp"
#include "database/po/ItemPo.h"

class ItemInfoHtmlRenderer {
  Q_DECLARE_TR_FUNCTIONS(ItemInfoHtmlRenderer)

public:
  struct HtmlOptions {
    QString title;
    QString dateFmt;
    int tableCellPadding;
    QString sectionBg;
    QString sectionTextColor;
    QString alternateRowBg;
    QString bodyBg;
    QString bodyTextColor;
    QString tableBorderColor;
    QString linkColor;

    HtmlOptions();
  };

  static QString buildHtml(const ItemPo &document,
                           const HtmlOptions &opt = HtmlOptions());
};
