#include "database/show/ItemInfoHtmlRenderer.h"

ItemInfoHtmlRenderer::HtmlOptions::HtmlOptions()
    : title(ItemInfoHtmlRenderer::tr("试剂配置信息")),
      dateFmt(QStringLiteral("yyyy-MM-dd")), tableCellPadding(6),
      sectionBg(QStringLiteral("#eef3ff")),
      sectionTextColor(QStringLiteral("#1e1e1e")),
      bodyBg(QStringLiteral("#ffffff")),
      bodyTextColor(QStringLiteral("#1e1e1e")),
      tableBorderColor(QStringLiteral("#d0d0d0")),
      linkColor(QStringLiteral("#2677c0")) {}

QString ItemInfoHtmlRenderer::buildHtml(const ItemPo &document,
                                        const HtmlOptions &opt) {
  QString h;
  h.reserve(64 * 1024);
  auto pad = [&](int p) { return QString("cellpadding=\"%1\"").arg(p); };
  auto pct = [](int n) { return QString::number(n) + "%"; };
  auto esc = [](const QString &s) { return QString(s).toHtmlEscaped(); };
  auto num = [](double v, int dec = 3) {
    return QLocale::c().toString(v, 'f', qBound(0, dec, 9));
  };
  auto kv = [&](QString k, QString v, int kw = 10, int vw = 15) {
    return QString("<td width=\"%1\"><b>%2</b></td><td width=\"%3\">%4</td>")
        .arg(pct(kw), esc(k), pct(vw), esc(v));
  };
  auto displayName = [](const QString &name, const QString &fallback) {
    return name.trimmed().isEmpty() ? fallback : name;
  };
  auto link = [&](const QString &anchor, const QString &name) {
    return QString("<a href=\"#%1\">%2</a>").arg(anchor, esc(name));
  };
  auto trrow = [](const QString &inner) { return "<tr>" + inner + "</tr>\n"; };

  h += "<!DOCTYPE html><html><head><meta charset=\"utf-8\">";
  h += "<title>" + esc(opt.title) + "</title>";
  h += "<style>table { border-collapse: collapse; }"
       "table[border=\"1\"] { border:1px solid " +
       opt.tableBorderColor +
       "; }"
       "table[border=\"1\"] td, table[border=\"1\"] th { border:1px solid " +
       opt.tableBorderColor +
       "; }"
       "a { color: " +
       opt.linkColor +
       "; }"
       "table.peak-ranges th, table.peak-ranges td { text-align:left; }"
       "</style></head>\n";
  h += QString("<body style=\"font-family:Arial,Helvetica,'Microsoft "
               "YaHei',sans-serif; font-size:12pt; background-color:%1; "
               "color:%2;\">\n")
           .arg(opt.bodyBg, opt.bodyTextColor);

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
  h += trrow(
      QString("<td colspan=\"8\" bgcolor=\"%1\" "
              "style=\"color:%2;\"><b>%3</b></td>")
          .arg(opt.sectionBg, opt.sectionTextColor, esc(tr("一、基本参数"))));
  {
    QString r1;
    r1 += kv(tr("适用机型"),
             EnumMappings::toText(DeviceType(document.deviceType)));
    r1 += kv(tr("试剂批号"), document.batchNumber);
    r1 += kv(tr("项目名称"), document.name);
    r1 += kv(tr("项目代号"), document.code);
    h += trrow(r1);

    QString r2;
    r2 += kv(tr("过期时间"), document.expiration.toString(opt.dateFmt));
    r2 += kv(tr("试剂编号"), QString::number(document.serialNumber));
    r2 += kv(tr("采样个数"), QString::number(document.collectingPoints));
    r2 += "<td></td><td></td>";
    h += trrow(r2);
  }
  h += "</table>\n<br/>\n";

  // 二、测试参数
  h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
           .arg(pad(opt.tableCellPadding));
  h += trrow(
      QString("<td colspan=\"8\" bgcolor=\"%1\" "
              "style=\"color:%2;\"><b>%3</b></td>")
          .arg(opt.sectionBg, opt.sectionTextColor, esc(tr("二、测试参数"))));
  {
    QString r;
    r +=
        kv(tr("峰值算法"), EnumMappings::toText(PeakAlgor(document.peakAlgor)));
    r += kv(tr("去除本底"), document.isRemoveBase ? tr("是") : tr("否"));
    r += kv(tr("判断冲顶"),
            document.isToTop
                ? QString("%1 · %2")
                      .arg(EnumMappings::toText(PeakType(document.topPeakType)))
                      .arg(document.topThreshold)
                : "--");
    r += kv(tr("判断加样"), document.isToBottom
                                ? QString("%1 · %2")
                                      .arg(EnumMappings::toText(
                                          PeakType(document.bottomPeakType)))
                                      .arg(document.bottomThreshold)
                                : "--");
    h += trrow(r);
  }
  h += "</table>\n<br/>\n";

  // 三、峰值区间
  if (!document.peaks.isEmpty()) {
    h += QString("<table class=\"peak-ranges\" border=\"1\" width=\"60%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td colspan=\"4\" bgcolor=\"%1\" "
                       "style=\"color:%2;\"><b>%3</b></td>")
                   .arg(opt.sectionBg, opt.sectionTextColor,
                        esc(tr("三、峰值区间（峰个数：%1)")
                                .arg(document.peaks.size()))));
    h += "<tr><th align=\"left\" width=\"15%\">" + esc(tr("峰")) +
         "</th><th align=\"left\">" + esc(tr("起点")) +
         "</th><th align=\"left\">" + esc(tr("终点")) +
         "</th><th align=\"left\">" + esc(tr("取值")) + "</th></tr>\n";
    for (const auto &pkPtr : document.peaks) {
      const QString name = EnumMappings::toText(PeakType(pkPtr.peakType));
      h += trrow(QString("<td>%1</td><td>%2</td><td>%3</td><td>%4</td>")
                     .arg(name)
                     .arg(pkPtr.startPos)
                     .arg(pkPtr.endPos)
                     .arg(pkPtr.number));
    }
    h += "</table>\n<br/>\n";
  }

  // 四、样本类型
  if (!document.sampleTypes.isEmpty()) {
    h += QString("<table border=\"1\" width=\"60%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td bgcolor=\"%1\" style=\"color:%2;\"><b>%3</b></td>")
                   .arg(opt.sectionBg, opt.sectionTextColor, esc(tr("四、样本类型"))));
    QStringList samples;
    for (const auto &sample : document.sampleTypes)
      samples << EnumMappings::toText(SampType(sample.sampleType));
    h += trrow(QString("<td>%1</td>").arg(esc(samples.join(" | "))));
    h += "</table>\n<br/>\n";
  }

  // 五、项目 × 样本类型绑定
  if (!document.subItems.isEmpty() && !document.sampleTypes.isEmpty()) {
    h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td colspan=\"4\" bgcolor=\"%1\" style=\"color:%2;\">"
                       "<b>%3</b></td>")
                   .arg(opt.sectionBg, opt.sectionTextColor,
                        esc(tr("五、项目 × 样本类型绑定"))));
    h += "<tr><th>" + esc(tr("检测项目")) + "</th><th>" +
         esc(tr("样本类型")) + "</th><th>" + esc(tr("拟合曲线")) +
         "</th><th>" + esc(tr("参考范围配置")) + "</th></tr>\n";
    for (int projectIndex = 0; projectIndex < document.subItems.size(); ++projectIndex) {
      const auto &sub = document.subItems.at(projectIndex);
      const QString projectLink =
          link(QString("project%1").arg(projectIndex + 1),
               displayName(sub.name, tr("项目%1").arg(projectIndex + 1)));
      for (const auto &sample : document.sampleTypes) {
        const BindingPo *binding = nullptr;
        for (const auto &candidate : document.bindings) {
          if (candidate.subItemId == sub.id &&
              candidate.sampleTypeId == sample.id) {
            binding = &candidate;
            break;
          }
        }
        QString curveText = esc(tr("未绑定"));
        QString rangeText = esc(tr("未绑定"));
        if (binding) {
          curveText = esc(tr("未选择"));
          rangeText = esc(tr("未选择"));
          if (binding->curveId) {
            for (int i = 0; i < document.curves.size(); ++i) {
              const auto &curve = document.curves.at(i);
              if (curve.id == binding->curveId) {
                curveText = link(QString("C%1").arg(i + 1),
                                 displayName(curve.name, tr("曲线%1").arg(i + 1)));
                break;
              }
            }
          }
          if (binding->rangeProfileId) {
            for (int i = 0; i < document.rangeProfiles.size(); ++i) {
              const auto &profile = document.rangeProfiles.at(i);
              if (profile.id == binding->rangeProfileId) {
                rangeText = link(QString("R%1").arg(i + 1),
                                  displayName(profile.name,
                                              tr("参考范围组%1").arg(i + 1)));
                break;
              }
            }
          }
        }
        h += trrow(QString("<td>%1</td><td>%2</td><td>%3</td><td>%4</td>")
                       .arg(projectLink,
                            esc(EnumMappings::toText(SampType(sample.sampleType))),
                            curveText, rangeText));
      }
    }
    h += "</table>\n<br/>\n";
  }

  // 六、检测项目目录
  if (!document.subItems.isEmpty()) {
    h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td bgcolor=\"%1\" style=\"color:%2;\"><b>%3</b></td>")
                   .arg(opt.sectionBg, opt.sectionTextColor,
                        esc(tr("六、检测项目（共 %1 个）")
                                .arg(document.subItems.size()))));
    QStringList links;
    for (int i = 0; i < document.subItems.size(); ++i)
      links << link(QString("project%1").arg(i + 1),
                    displayName(document.subItems.at(i).name,
                                tr("项目%1").arg(i + 1)));
    h += trrow(QString("<td>%1</td>").arg(links.join(" | ")));
    h += "</table>\n<br/>\n";
  }

  // 六、检测项目详情
  for (int i = 0; i < document.subItems.size(); ++i) {
    const auto &sub = document.subItems.at(i);
    const QString name = displayName(sub.name, tr("项目%1").arg(i + 1));
    h += QString("<a name=\"project%1\"></a>\n").arg(i + 1);
    h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td colspan=\"8\" bgcolor=\"%1\"><b>%2</b></td>")
                   .arg(opt.sectionBg, esc(name)));
    QString r;
    r += kv(tr("溶度数值"), sub.hideConcentration ? tr("隐藏") : tr("显示"), 10, 10);
    r += kv(tr("单位"), sub.unit, 10, 10);
    r += kv(tr("小数位数"), QString::number(sub.decimal), 10, 10);
    const QString ampText =
        QString("%1 | %2")
            .arg(EnumMappings::toText(FormulaType(sub.formulaType)))
            .arg(EnumMappings::peakMappingStr(
                PeakType(sub.p1), PeakType(sub.p2), PeakType(sub.p3)));
    r += kv(tr("幅值公式"), ampText, 10, 30);
    h += trrow(r);
    h += "</table>\n<br/>\n";
  }

  // 七、曲线库（每条曲线只存储一份系数）
  const auto &allFittingVect = document.curves;
  if (!allFittingVect.isEmpty()) {
    h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td bgcolor=\"%1\" style=\"color:%2;\"><b>%3</b></td>")
                   .arg(opt.sectionBg, opt.sectionTextColor,
                        esc(tr("七、曲线库（共 %1 个）")
                                .arg(allFittingVect.size()))));
    QStringList links;
    for (int i = 0; i < allFittingVect.size(); ++i) {
      const auto &fitPtr = allFittingVect.at(i);
      const QString name =
          displayName(fitPtr.name, tr("曲线%1").arg(i + 1));
      links << QString("<a href=\"#C%1\">%2</a>").arg(i + 1).arg(esc(name));
    }
    h += trrow(QString("<td>%1</td>")
                   .arg(links.join(" | ")));
    h += "</table>\n<br/>\n";

    for (int i = 0; i < allFittingVect.size(); ++i) {
      const auto &fitPtr = allFittingVect.at(i);

      const QString name =
          displayName(fitPtr.name, tr("曲线%1").arg(i + 1));
      h += QString("<a name=\"C%1\"></a>\n").arg(i + 1);
      h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
               .arg(pad(opt.tableCellPadding));
      h += trrow(QString("<td colspan=\"4\" bgcolor=\"%1\" "
                         "style=\"color:%2;\"><b>%3</b></td>")
                     .arg(opt.sectionBg, opt.sectionTextColor,
                          esc(name)));

      QString info;
      info += kv(tr("拟合算法"),
                 EnumMappings::toText(calibfit::FittingAlgo(fitPtr.method)), 10,
                 20);
      info += kv(tr("模型"),
                 EnumMappings::modelExpr(calibfit::FittingAlgo(fitPtr.method)),
                 10, 20);
      h += trrow(info);

      QString paramsStr;
      if (fitPtr.coefficients) {
        calibfit::PcModelAdapter model;
        if (model.create(calibfit::FittingAlgo(fitPtr.method),
                         *fitPtr.coefficients)) {
          model.setDomain(fitPtr.lineMin, fitPtr.lineMax);
          paramsStr = QString::fromStdString(model.toString());
        }
      }
      const QString paramRendered = paramsStr.isEmpty()
                                        ? esc(tr("无参数"))
                                        : esc(paramsStr).replace("\n", "<br/>");
      h += trrow(QString("<td><b>%1</b></td><td colspan=\"3\">%2</td>")
                     .arg(esc(tr("参数")), paramRendered));
      h += "</table>\n";

      std::vector<double> xVect, yVect;
      for (const auto &point : fitPtr.points) {
        xVect.push_back(point.concentration);
        yVect.push_back(point.response);
      }
      if (!xVect.empty() && xVect.size() == yVect.size()) {
        h +=
            QString("<table border=\"1\" width=\"40%\" cellspacing=\"0\" %1>\n")
                .arg(pad(opt.tableCellPadding));
        h += "<tr><th>" + esc(tr("序")) + "</th><th>" + esc(tr("浓度 (X)")) +
             "</th><th>" + esc(tr("响应度 (Y)")) + "</th></tr>\n";
        for (size_t k = 0; k < xVect.size(); ++k)
          h += trrow(QString("<td>%1</td><td>%2</td><td>%3</td>")
                         .arg(QString::number(k + 1), num(xVect[k], 6),
                              num(yVect[k], 6)));
        h += "</table>\n";
      }
      h += "<br/>\n";
    }
  }

  // 八、参考范围组库：目录以及每组独立的详情表
  if (!document.rangeProfiles.isEmpty()) {
    h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td bgcolor=\"%1\" style=\"color:%2;\"><b>%3</b></td>")
                   .arg(opt.sectionBg, opt.sectionTextColor,
                        esc(tr("八、参考范围组库（共 %1 个）")
                                .arg(document.rangeProfiles.size()))));
    QStringList links;
    for (int i = 0; i < document.rangeProfiles.size(); ++i)
      links << link(QString("R%1").arg(i + 1),
                    displayName(document.rangeProfiles.at(i).name,
                                tr("参考范围组%1").arg(i + 1)));
    h += trrow(QString("<td>%1</td>").arg(links.join(" | ")));
    h += "</table>\n<br/>\n";

    for (int i = 0; i < document.rangeProfiles.size(); ++i) {
      const auto &profile = document.rangeProfiles.at(i);
      const QString name =
          displayName(profile.name, tr("参考范围组%1").arg(i + 1));
      h += QString("<a name=\"R%1\"></a>\n").arg(i + 1);
      h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
               .arg(pad(opt.tableCellPadding));
      h += trrow(QString("<td colspan=\"4\" bgcolor=\"%1\" "
                         "style=\"color:%2;\"><b>%3</b></td>")
                     .arg(opt.sectionBg, opt.sectionTextColor, esc(name)));
      h += "<tr><th>" + esc(tr("最小值")) + "</th><th>" +
           esc(tr("最大值")) + "</th><th>" + esc(tr("标签")) +
           "</th><th>" + esc(tr("正常范围")) + "</th></tr>\n";
      if (profile.ranges.isEmpty())
        h += trrow(QString("<td colspan=\"4\">%1</td>")
                       .arg(esc(tr("无参考范围"))));
      for (const auto &range : profile.ranges)
        h += trrow(QString("<td>%1</td><td>%2</td><td>%3</td><td>%4</td>")
                       .arg(num(range.minValue, 6), num(range.maxValue, 6),
                            esc(range.label),
                            esc(range.isNormal ? tr("是") : tr("否"))));
      h += "</table>\n<br/>\n";
    }
  }

  h += "<hr/>\n</body>\n</html>";
  return h;
}
