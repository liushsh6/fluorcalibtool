#include "database/show/ItemInfoHtmlRenderer.h"

ItemInfoHtmlRenderer::HtmlOptions::HtmlOptions()
    : title(ItemInfoHtmlRenderer::tr("试剂配置信息")),
      dateFmt(QStringLiteral("yyyy-MM-dd")), tableCellPadding(6),
      sectionBg(QStringLiteral("#eef3ff")),
      sectionTextColor(QStringLiteral("#1e1e1e")),
      bodyBg(QStringLiteral("#ffffff")),
      bodyTextColor(QStringLiteral("#1e1e1e")),
      tableBorderColor(QStringLiteral("#d0d0d0")),
      linkColor(QStringLiteral("#2677c0")), maxColsSubitemDir(3) {}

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
    h += QString("<table border=\"1\" width=\"60%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td colspan=\"4\" bgcolor=\"%1\" "
                       "style=\"color:%2;\"><b>%3</b></td>")
                   .arg(opt.sectionBg, opt.sectionTextColor,
                        esc(tr("三、峰值区间（峰个数：%1)")
                                .arg(document.peaks.size()))));
    h += "<tr><th width=\"15%\">" + esc(tr("峰")) + "</th><th>" +
         esc(tr("起点")) + "</th><th>" + esc(tr("终点")) + "</th><th>" +
         esc(tr("取值")) + "</th></tr>\n";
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
    h += trrow(
        QString("<td bgcolor=\"%1\" style=\"color:%2;\"><b>%3</b></td>")
            .arg(opt.sectionBg, opt.sectionTextColor, esc(tr("四、样本类型"))));

    QStringList sampList;
    const auto &sampTypeVect = document.sampleTypes;
    for (const auto &stPtr : sampTypeVect) {
      sampList << EnumMappings::toText(SampType(stPtr.sampleType));
    }

    h += trrow(QString("<td>%1</td>")
                   .arg(esc(sampList.join(QString::fromUtf8("　/　")))));
    h += "</table>\n<br/>\n";
  }

  // 五、检测项目目录
  if (!document.subItems.isEmpty()) {
    h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(
        QString("<td colspan=\"%1\" bgcolor=\"%2\" "
                "style=\"color:%3;\"><b>%4</b></td>")
            .arg(opt.maxColsSubitemDir)
            .arg(opt.sectionBg)
            .arg(opt.sectionTextColor)
            .arg(esc(
                tr("五、检测项目（共 %1 个）").arg(document.subItems.size()))));
    int col = 0;
    h += "<tr>";
    for (int i = 0; i < document.subItems.size(); ++i) {
      const auto &sitPtr = document.subItems[i];
      const QString anchor = QString("project%1").arg(i + 1);
      h += QString("<td><a href=\"#%1\">%2</a></td>")
               .arg(anchor, esc(sitPtr.name.trimmed().isEmpty()
                                    ? tr("项目%1").arg(i + 1)
                                    : sitPtr.name));
      if (++col == opt.maxColsSubitemDir && i + 1 < document.subItems.size()) {
        h += "</tr><tr>";
        col = 0;
      }
    }
    if (col > 0) {
      for (; col < opt.maxColsSubitemDir; ++col)
        h += "<td></td>";
      h += "</tr>";
    } else {
      h += "</tr>";
    }
    h += "</table>\n<br/>\n";
  }

  // 五·检测项目详情
  for (int i = 0; i < document.subItems.size(); ++i) {
    const auto sitPtr = document.subItems[i];
    const QString anchor = QString("project%1").arg(i + 1);

    h += QString("<a name=\"%1\"></a>\n").arg(anchor);
    h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td colspan=\"8\" bgcolor=\"%1\"><b>%2</b></td>")
                   .arg(opt.sectionBg, esc(sitPtr.name.trimmed().isEmpty()
                                               ? tr("项目%1").arg(i + 1)
                                               : sitPtr.name)));

    QString r;
    r += kv(tr("名称"), sitPtr.name, 8, 12);
    r += kv(tr("溶度数值"), sitPtr.hideConcentration ? tr("隐藏") : tr("显示"),
            8, 8);
    r += kv(tr("单位"), sitPtr.unit, 8, 12);
    r += kv(tr("小数位"), QString::number(sitPtr.decimal), 8, 8);

    const QString ampText =
        QString("%1 | %2")
            .arg(EnumMappings::toText(FormulaType(sitPtr.formulaType)))
            .arg(EnumMappings::peakMappingStr(
                PeakType(sitPtr.p1), PeakType(sitPtr.p2), PeakType(sitPtr.p3)));
    r += kv(tr("幅值公式"), ampText, 12, 36);

    h += trrow(r);
    h += "</table>\n";

    h += "<br/>\n";
  }

  // 六、独立拟合曲线库（每条曲线只存储一份系数）
  const auto &allFittingVect = document.curves;
  if (!allFittingVect.isEmpty()) {
    h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td bgcolor=\"%1\" style=\"color:%2;\"><b>%3</b></td>")
                   .arg(opt.sectionBg, opt.sectionTextColor,
                        esc(tr("六、拟合曲线库（共 %1 条）")
                                .arg(allFittingVect.size()))));
    QStringList links;
    for (int i = 0; i < allFittingVect.size(); ++i) {
      const auto &fitPtr = allFittingVect.at(i);
      const QString name =
          fitPtr.name.isEmpty() ? tr("曲线%1").arg(i + 1) : fitPtr.name;
      links << QString("<a href=\"#C%1\">%2</a>").arg(i + 1).arg(esc(name));
    }
    h += trrow(QString("<td>%1</td>")
                   .arg(links.join("&nbsp;&nbsp;&nbsp;|&nbsp;&nbsp;&nbsp;")));
    h += "</table>\n<br/>\n";

    for (int i = 0; i < allFittingVect.size(); ++i) {
      const auto &fitPtr = allFittingVect.at(i);

      const QString name =
          fitPtr.name.isEmpty() ? tr("曲线%1").arg(i + 1) : fitPtr.name;
      h += QString("<a name=\"C%1\"></a>\n").arg(i + 1);
      h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
               .arg(pad(opt.tableCellPadding));
      h += trrow(QString("<td colspan=\"4\" bgcolor=\"%1\" "
                         "style=\"color:%2;\"><b>%3</b></td>")
                     .arg(opt.sectionBg, opt.sectionTextColor,
                          esc(tr("曲线%1：%2").arg(i + 1).arg(name))));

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

  // 七、共享参考范围配置库。
  if (!document.rangeProfiles.isEmpty()) {
    h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td colspan=\"4\" bgcolor=\"%1\" style=\"color:%2;\">"
                       "<b>%3</b></td>")
                   .arg(opt.sectionBg, opt.sectionTextColor,
                        esc(tr("七、参考范围配置库"))));
    h += "<tr><th>" + esc(tr("配置名称")) + "</th><th>" + esc(tr("最小值")) +
         "</th><th>" + esc(tr("最大值")) + "</th><th>" +
         esc(tr("标签 / 正常范围")) + "</th></tr>\n";
    for (const auto &profile : document.rangeProfiles) {
      for (const auto &range : profile.ranges) {
        h += trrow(QString("<td>%1</td><td>%2</td><td>%3</td><td>%4</td>")
                       .arg(esc(profile.name), num(range.minValue, 6),
                            num(range.maxValue, 6),
                            esc(range.label + (range.isNormal ? tr("（正常）")
                                                              : QString()))));
      }
    }
    h += "</table>\n<br/>\n";
  }

  // 八、绑定矩阵只引用曲线和参考范围配置，不复制范围。
  if (!document.subItems.isEmpty() && !document.sampleTypes.isEmpty()) {
    h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td colspan=\"4\" bgcolor=\"%1\" style=\"color:%2;\">"
                       "<b>%3</b></td>")
                   .arg(opt.sectionBg, opt.sectionTextColor,
                        esc(tr("八、项目 × 样本类型绑定矩阵"))));
    h += "<tr><th>" + esc(tr("检测项目")) + "</th><th>" + esc(tr("样本类型")) +
         "</th><th>" + esc(tr("拟合曲线")) + "</th><th>" +
         esc(tr("参考范围配置")) + "</th></tr>\n";
    for (const auto &sub : document.subItems) {
      for (const auto &sample : document.sampleTypes) {
        const BindingPo *binding = nullptr;
        for (const auto &candidate : document.bindings)
          if (candidate.subItemId == sub.id &&
              candidate.sampleTypeId == sample.id) {
            binding = &candidate;
            break;
          }
        const QString subName = esc(sub.name);
        const QString sampleName =
            esc(EnumMappings::toText(SampType(sample.sampleType)));
        if (!binding) {
          h += trrow(QString("<td>%1</td><td>%2</td><td colspan=\"2\">%3</td>")
                         .arg(subName, sampleName, esc(tr("未绑定"))));
          continue;
        }
        const auto *curve =
            binding->curveId ? findEntityById(document.curves, binding->curveId)
                             : nullptr;
        const auto *profile = binding->rangeProfileId
                                  ? findEntityById(document.rangeProfiles,
                                                   binding->rangeProfileId)
                                  : nullptr;
        h += trrow(QString("<td>%1</td><td>%2</td><td>%3</td><td>%4</td>")
                       .arg(subName, sampleName,
                            curve ? esc(curve->name) : esc(tr("未选择")),
                            profile ? esc(profile->name) : esc(tr("未选择"))));
      }
    }
    h += "</table>\n<br/>\n";
  }

  h += "<hr/>\n</body>\n</html>";
  return h;
}
