// ItemInfoHtmlRenderer.h  — Qt 5.15 / C++17  (i18n-ready)
#pragma once
#include <QtCore>
#include <QtGui>

#include "Database/Po/FittingPo.h"
#include "Database/Po/ItemPo.h"
#include "Database/Po/PeakPo.h"
#include "Database/Po/RangePo.h"
#include "Database/Po/SampTypePo.h"
#include "Database/Po/SubItemPo.h"
#include "PoEnumMappings.h"
#include "Public/Algorithm/Fitting/AlgoAgent.h"

class ItemInfoHtmlRenderer {
  Q_DECLARE_TR_FUNCTIONS(ItemInfoHtmlRenderer)  // 允许在类内使用 tr()
 public:
  // ====== 你的实体结构（保持不变；此处仅为示例） ======
  // struct PeakRangePo {
  //   int idx = 0;
  //   double beg = 0, end = 0;
  //   int take = 0;
  //   QString tag;
  //   QString name;
  // };
  // struct RangePo {
  //   int idx = 0;
  //   double minv = 0, maxv = 0;
  //   QString label;
  // };
  // struct SubItemPo {
  //   QString name, unit;
  //   int decimals = 2;
  //   QString ampFrom;
  //   double linearMin = 0, linearMax = 0;
  //   QList<RangePo> ranges;
  // };
  // struct FitPoint {
  //   double x = 0, y = 0;
  // };
  // struct FittingPo {
  //   QString subItemName;
  //   QString sampleType;
  //   int modelId = 0;
  //   QString modelName;
  //   QString modelExpr;
  //   QMap<QString, double> params;
  //   QList<FitPoint> points;
  // };
  // struct ItemPo {
  //   QString machineType, batchNo, itemName, itemCode;
  //   QDateTime makeTime;
  //   int portionCount = 0, sampleCount = 0;
  //   QString peakAlgoName;
  //   bool subtractBackground = false;
  //   QString peakTopRule;
  //   QString addSampleRule;
  //   QList<PeakRangePo> peakRanges;
  //   QStringList sampleTypes;
  //   QList<SubItemPo> subItems;
  //   QList<FittingPo> fittings;
  // };

  struct HtmlOptions {
    QString title;
    QString dateFmt;
    int tableCellPadding;
    QString sectionBg;
    int maxColsSubitemDir;

    HtmlOptions()
        : title(tr("试剂配置信息")),
          dateFmt(QStringLiteral("yyyy-MM-dd")),
          tableCellPadding(6),
          sectionBg(QStringLiteral("#eef3ff")),
          maxColsSubitemDir(3) {}
  };

  static QString buildHtml(const ItemPtr itPtr,
                           const HtmlOptions& opt = HtmlOptions()) {
    QString h;
    h.reserve(64 * 1024);
    auto pad = [&](int p) { return QString("cellpadding=\"%1\"").arg(p); };
    auto pct = [](int n) { return QString::number(n) + "%"; };
    auto esc = [](const QString& s) { return QString(s).toHtmlEscaped(); };
    auto num = [](double v, int dec = 3) {
      return QLocale::c().toString(v, 'f', qBound(0, dec, 9));
    };
    auto kv = [&](QString k, QString v, int kw = 10, int vw = 15) {
      return QString("<td width=\"%1\"><b>%2</b></td><td width=\"%3\">%4</td>")
          .arg(pct(kw), esc(k), pct(vw), esc(v));
    };
    auto trrow = [](const QString& inner) {
      return "<tr>" + inner + "</tr>\n";
    };

    h += "<!DOCTYPE html><html><head><meta charset=\"utf-8\">";
    h += "<title>" + esc(opt.title) + "</title></head>\n";
    h += "<body style=\"font-family:Arial,Helvetica,'Microsoft "
         "YaHei',sans-serif; font-size:12pt;\">\n";

    // 顶部标题/时间
    h += "<table border=\"0\" width=\"100%\" cellspacing=\"0\" " + pad(4) +
         ">\n<tr>";
    h += "<td align=\"left\"><b style=\"font-size:14pt;\">" + esc(opt.title) +
         "</b></td>";
    h += "<td align=\"right\">" + esc(tr("生成时间：")) +
         esc(QDateTime::currentDateTime().toString(opt.dateFmt)) + "</td>";
    h += "</tr></table>\n<hr/>\n";

    // 一、基本参数
    h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td colspan=\"8\" bgcolor=\"%1\"><b>%2</b></td>")
                   .arg(opt.sectionBg, esc(tr("一、基本参数"))));
    {
      QString r1;
      r1 += kv(tr("适用机型"),
               EnumMappings::toText(itPtr->m_deviceType));  // TODO
      r1 += kv(tr("试剂批号"), itPtr->m_batchNumber);
      r1 += kv(tr("项目名称"), itPtr->m_name);
      r1 += kv(tr("项目代号"), itPtr->m_code);
      h += trrow(r1);

      QString r2;
      r2 += kv(tr("过期时间"), itPtr->m_expiration.toString(opt.dateFmt));
      r2 += kv(tr("试剂编号"), QString::number(itPtr->m_serialNumber));
      r2 += kv(tr("采样个数"), QString::number(itPtr->m_collectingPoints));
      r2 += "<td></td><td></td>";
      h += trrow(r2);
    }
    h += "</table>\n<br/>\n";

    // 二、测试参数
    h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td colspan=\"8\" bgcolor=\"%1\"><b>%2</b></td>")
                   .arg(opt.sectionBg, esc(tr("二、测试参数"))));
    {
      QString r;
      r += kv(tr("峰值算法"), EnumMappings::toText(itPtr->m_peakAlgor));
      r += kv(tr("去除本底"), itPtr->m_isRemoveBase ? tr("是") : tr("否"));
      r += kv(tr("判断冲顶"),
              itPtr->m_isToTop
                  ? QString("%1 · %2")
                        .arg(EnumMappings::toText(itPtr->m_topPeakType))
                        .arg(itPtr->m_topThreshold)
                  : "--");
      r += kv(tr("判断加样"),
              itPtr->m_isToBottom
                  ? QString("%1 · %2")
                        .arg(EnumMappings::toText(itPtr->m_bottomPeakType))
                        .arg(itPtr->m_bottomThreshold)
                  : "--");
      h += trrow(r);
    }
    h += "</table>\n<br/>\n";

    // 三、峰值区间
    if (!itPtr->m_peakPtrVect.isEmpty()) {
      h += QString("<table border=\"1\" width=\"60%\" cellspacing=\"0\" %1>\n")
               .arg(pad(opt.tableCellPadding));
      h += trrow(
          QString("<td colspan=\"4\" bgcolor=\"%1\"><b>%2</b></td>")
              .arg(opt.sectionBg, esc(tr("三、峰值区间（峰个数：%1）")
                                          .arg(itPtr->m_peakPtrVect.size()))));
      h += "<tr><th width=\"15%\">" + esc(tr("峰")) + "</th><th>" +
           esc(tr("起点")) + "</th><th>" + esc(tr("终点")) + "</th><th>" +
           esc(tr("取值")) + "</th></tr>\n";
      for (const auto& pkPtr : itPtr->m_peakPtrVect) {
        const QString name = QString("X%1").arg(uint(pkPtr->m_peakType) + 1);
        h += trrow(QString("<td>%1</td><td>%2</td><td>%3</td><td>%4</td>")
                       .arg(name)
                       .arg(pkPtr->m_startPos)
                       .arg(pkPtr->m_endPos)
                       .arg(pkPtr->m_number));
      }
      h += "</table>\n<br/>\n";
    }

    // 四、样本类型
    if (!itPtr->m_sampTypePtrVect.isEmpty()) {
      h += QString("<table border=\"1\" width=\"60%\" cellspacing=\"0\" %1>\n")
               .arg(pad(opt.tableCellPadding));
      h += trrow(QString("<td bgcolor=\"%1\"><b>%2</b></td>")
                     .arg(opt.sectionBg, esc(tr("四、样本类型"))));

      QStringList sampList;
      for (auto stPtr : itPtr->m_sampTypePtrVect) {
        sampList << EnumMappings::toText(stPtr->m_sampType);
      }

      h += trrow(
          QString("<td>%1</td>")
              .arg(esc(sampList.join(QString::fromUtf8("　/　")))));  // TODO
      h += "</table>\n<br/>\n";
    }

    // 五、子项目目录
    if (!itPtr->m_subItemPtrVect.isEmpty()) {
      h += QString("<table border=\"1\" width=\"60%\" cellspacing=\"0\" %1>\n")
               .arg(pad(opt.tableCellPadding));
      h += trrow(QString("<td colspan=\"%1\" bgcolor=\"%2\"><b>%3</b></td>")
                     .arg(opt.maxColsSubitemDir)
                     .arg(opt.sectionBg)
                     .arg(esc(tr("五、子项目（共 %1 个）")
                                  .arg(itPtr->m_subItemPtrVect.size()))));
      int col = 0;
      h += "<tr>";
      for (int i = 0; i < itPtr->m_subItemPtrVect.size(); ++i) {
        const auto& sitPtr = itPtr->m_subItemPtrVect[i];
        const QString anchor = QString("T%1").arg(i + 1);
        h += QString("<td><a href=\"#%1\">%2</a></td>")
                 .arg(anchor,
                      esc(tr("T%1 · %2").arg(i + 1).arg(sitPtr->m_name)));
        if (++col == opt.maxColsSubitemDir &&
            i + 1 < itPtr->m_subItemPtrVect.size()) {
          h += "</tr><tr>";
          col = 0;
        }
      }
      if (col > 0) {
        for (; col < opt.maxColsSubitemDir; ++col) h += "<td></td>";
        h += "</tr>";
      } else {
        h += "</tr>";
      }
      h += "</table>\n<br/>\n";
    }

    // 五·子项目详情
    for (int i = 0; i < itPtr->m_subItemPtrVect.size(); ++i) {
      const auto& sitPtr = itPtr->m_subItemPtrVect[i];
      const QString anchor = QString("T%1").arg(i + 1);

      h += QString("<a name=\"%1\"></a>\n").arg(anchor);
      h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
               .arg(pad(opt.tableCellPadding));
      h += trrow(QString("<td colspan=\"10\" bgcolor=\"%1\"><b>%2</b></td>")
                     .arg(opt.sectionBg, esc(tr("%1 · %2")
                                                 .arg(QString("T%1").arg(i + 1))
                                                 .arg(sitPtr->m_name))));

      QString r;
      r += kv(tr("名称"), sitPtr->m_name, 8, 12);
      r += kv(tr("单位"), sitPtr->m_unit, 8, 12);
      r += kv(tr("小数位"), QString::number(sitPtr->m_decimal), 8, 8);
      r += kv(tr("幅值计算"), EnumMappings::toText(sitPtr->m_calcType), 8,
              8);  // todo
      r += kv(tr("线性范围"),
              tr("%1 ~ %2")
                  .arg(num(sitPtr->m_lineMin, 6))
                  .arg(num(sitPtr->m_lineMax, 6)),
              8, 20);
      h += trrow(r);
      h += "</table>\n";

      if (!sitPtr->m_rangePtrVect.isEmpty()) {
        h +=
            QString("<table border=\"1\" width=\"60%\" cellspacing=\"0\" %1>\n")
                .arg(pad(opt.tableCellPadding));
        h += "<tr><th width=\"10%\">" + esc(tr("区间")) +
             "</th><th width=\"25%\">" + esc(tr("最小值")) +
             "</th><th width=\"25%\">" + esc(tr("最大值")) +
             "</th><th width=\"40%\">" + esc(tr("标签")) + "</th></tr>\n";

        for (int j = 0; j < sitPtr->m_rangePtrVect.size(); j++) {
          const auto& rgPtr = sitPtr->m_rangePtrVect[j];
          h += trrow(QString("<td>%1</td><td>%2</td><td>%3</td><td>%4</td>")
                         .arg(QString::number(j + 1), num(rgPtr->m_minValue, 3),
                              num(rgPtr->m_maxValue, 3), esc(rgPtr->m_label)));
        }
        h += "</table>\n<br/>\n";
      } else {
        h += "<br/>\n";
      }
    }

    // 六、拟合目录
    FittingPtrVect allFittingVect;
    if (!itPtr->m_subItemPtrVect.isEmpty()) {
      for (auto sitPtr : itPtr->m_subItemPtrVect) {
        for (auto fitPtr : sitPtr->m_fittingPtrVect) {
          allFittingVect << fitPtr;
        }
      }

      h += QString("<table border=\"1\" width=\"60%\" cellspacing=\"0\" %1>\n")
               .arg(pad(opt.tableCellPadding));
      h += trrow(QString("<td colspan=\"1\" bgcolor=\"%2\"><b>%3</b></td>")
                     .arg(opt.sectionBg)
                     .arg(esc(tr("六、拟合组合目录（共 %1 个）")
                                  .arg(allFittingVect.size()))));

      {
        QStringList links;
        for (int i = 0; i < allFittingVect.size(); ++i) {
          const auto& fitPtr = allFittingVect[i];
          links << QString("<a href=\"#C%1\">%2</a>")
                       .arg(i + 1)
                       .arg(esc(tr("%1 · %2")
                                    .arg(fitPtr->m_subItemPtr->m_name)
                                    .arg(EnumMappings::toText(
                                        fitPtr->m_sampTypePtr->m_sampType))));
        }
        h += trrow(
            QString("<td>%1</td>").arg(links.join(QString::fromUtf8(" | "))));
      }
      h += "</table>\n<br/>\n";

      for (int i = 0; i < allFittingVect.size(); ++i) {
        const auto& fitPtr = allFittingVect[i];
        const QString anchor = QString("C%1").arg(i + 1);
        h += QString("<a name=\"%1\"></a>\n").arg(anchor);

        h += QString(
                 "<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
                 .arg(pad(opt.tableCellPadding));
        h += trrow(QString("<td colspan=\"6\" bgcolor=\"%1\"><b>%2</b></td>")
                       .arg(opt.sectionBg,
                            esc(tr("组合：%1 · %2")
                                    .arg(fitPtr->m_subItemPtr->m_name)
                                    .arg(EnumMappings::toText(
                                        fitPtr->m_sampTypePtr->m_sampType)))));

        // auto packParams = [&](const QMap<QString, double>& P) {
        //   QStringList segs;
        //   for (auto it = P.begin(); it != P.end(); ++it)
        //     segs << tr("%1 = %2").arg(esc(it.key()), num(it.value(), 6));
        //   return segs.join(QString::fromUtf8("　"));
        // };

        QString r;
        r += kv(tr("拟合算法"), EnumMappings::toText(fitPtr->m_calibMethon), 10,
                20);
        r += kv(tr("模型"), EnumMappings::modelExpr(fitPtr->m_calibMethon), 10,
                20);

        QString paramsStr;
        auto calibPtr = calib::create(fitPtr->m_calibMethon);
        if (calibPtr->deserialise(fitPtr->m_calibPara)) {
          paramsStr = QString::fromStdString(calibPtr->toString());
        }

        r += kv(tr("参数"), paramsStr, 10, 30);
        h += trrow(r);
        h += "</table>\n\n";

        std::vector<double> xVect;
        std::vector<double> yVect;
        fitPtr->getCalibData(xVect, yVect);

        if (!xVect.empty() && !yVect.empty() && xVect.size() == yVect.size()) {
          h += QString(
                   "<table border=\"1\" width=\"40%\" cellspacing=\"0\" %1>\n")
                   .arg(pad(opt.tableCellPadding));
          h += "<tr><th width=\"10%\">" + esc(tr("序")) + "</th><th>" +
               esc(tr("浓度 (X)")) + "</th><th>" + esc(tr("响应度 (Y)")) +
               "</th></tr>\n";
          for (int k = 0; k < xVect.size(); ++k) {
            h += trrow(QString("<td>%1</td><td>%2</td><td>%3</td>")
                           .arg(QString::number(k + 1), num(xVect[k], 6),
                                num(yVect[k], 6)));
          }
          h += "</table>\n";
        }
        h += "<br/>\n";
      }
    }

#if 0
    // 六、验证/拟合目录与详情
    if (!itPtr.fittings.isEmpty()) {
      h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
               .arg(pad(opt.tableCellPadding));
      h += trrow(
          QString("<td bgcolor=\"%1\"><b>%2</b></td>")
              .arg(opt.sectionBg, esc(tr("六、验证/拟合 · 组合目录（共 %1 项）")
                                          .arg(po.fittings.size()))));
      {
        QStringList links;
        for (int i = 0; i < po.fittings.size(); ++i) {
          const auto& f = po.fittings[i];
          links << QString("<a href=\"#C%1\">%2</a>")
                       .arg(i + 1)
                       .arg(
                           esc(tr("%1 · %2").arg(f.subItemName, f.sampleType)));
        }
        h += trrow(
            QString("<td>%1</td>").arg(links.join(QString::fromUtf8(" | "))));
      }
      h += "</table>\n<br/>\n";

      for (int i = 0; i < po.fittings.size(); ++i) {
        const auto& f = po.fittings[i];
        const QString anchor = QString("C%1").arg(i + 1);
        h += QString("<a name=\"%1\"></a>\n").arg(anchor);

        h += QString(
                 "<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
                 .arg(pad(opt.tableCellPadding));
        h += trrow(
            QString("<td colspan=\"6\" bgcolor=\"%1\"><b>%2</b></td>")
                .arg(
                    opt.sectionBg,
                    esc(tr("组合：%1 · %2").arg(f.subItemName, f.sampleType))));

        auto packParams = [&](const QMap<QString, double>& P) {
          QStringList segs;
          for (auto it = P.begin(); it != P.end(); ++it)
            segs << tr("%1 = %2").arg(esc(it.key()), num(it.value(), 6));
          return segs.join(QString::fromUtf8("　"));
        };

        QString r;
        r += kv(tr("拟合算法"), QString::number(f.modelId) + ". " + f.modelName,
                10, 20);
        r += kv(tr("模型"), f.modelExpr, 10, 20);
        r += kv(tr("参数"), packParams(f.params), 10, 30);
        h += trrow(r);
        h += "</table>\n\n";

        if (!f.points.isEmpty()) {
          h += QString(
                   "<table border=\"1\" width=\"40%\" cellspacing=\"0\" %1>\n")
                   .arg(pad(opt.tableCellPadding));
          h += "<tr><th width=\"10%\">" + esc(tr("序")) + "</th><th>" +
               esc(tr("浓度 (X)")) + "</th><th>" + esc(tr("响应度 (Y)")) +
               "</th></tr>\n";
          for (int k = 0; k < f.points.size(); ++k) {
            const auto& p = f.points[k];
            h += trrow(
                QString("<td>%1</td><td>%2</td><td>%3</td>")
                    .arg(QString::number(k + 1), num(p.x, 6), num(p.y, 6)));
          }
          h += "</table>\n";
        }
        h += "<br/>\n";
      }
    }
#endif

    h += "<hr/>\n</body>\n</html>";
    return h;
  }
};
