#pragma once

#include <QtCore>
#include <QtGui>
#include <cstring>
#include <string>

#include "database/po/FittingPo.h"
#include "database/po/ItemPo.h"
#include "database/po/PeakPo.h"
#include "database/po/RangePo.h"
#include "database/po/SampTypePo.h"
#include "database/po/SubItemPo.h"
#include "database/calibfit/iface/PcModelAdapter.hpp"
#include "middle/service/DataSrv.h"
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
