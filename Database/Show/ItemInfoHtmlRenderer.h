#pragma once

#include <QtCore>
#include <QtGui>
#include <cstring>
#include <string>

#include "Database/Po/FittingPo.h"
#include "Database/Po/ItemPo.h"
#include "Database/Po/PeakPo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SampTypePo.h"
#include "Database/Po/SubItemPo.h"
#include "Database/calibfit/iface/ModelAdapters.hpp"
#include "Middle/Service/DataSrv.h"
#include "PoEnumMappings.h"

class ItemInfoHtmlRenderer {
  Q_DECLARE_TR_FUNCTIONS(ItemInfoHtmlRenderer)

public:
  struct HtmlOptions {
    QString title;
    QString dateFmt;
    int tableCellPadding;
    QString sectionBg;
    QString sectionTextColor;
    QString bodyBg;
    QString bodyTextColor;
    QString tableBorderColor;
    QString linkColor;
    int maxColsSubitemDir;

    HtmlOptions();
  };

  static QString buildHtml(const ItemPtr itPtr,
                           const HtmlOptions &opt = HtmlOptions());
};
