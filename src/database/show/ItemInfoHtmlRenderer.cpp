#include "database/show/ItemInfoHtmlRenderer.h"
#include "database/po/CalibrationBindingPo.h"

ItemInfoHtmlRenderer::HtmlOptions::HtmlOptions()
    : title(ItemInfoHtmlRenderer::tr("试剂配置信息")),
      dateFmt(QStringLiteral("yyyy-MM-dd")),
      tableCellPadding(6), sectionBg(QStringLiteral("#eef3ff")),
      sectionTextColor(QStringLiteral("#1e1e1e")),
      bodyBg(QStringLiteral("#ffffff")),
      bodyTextColor(QStringLiteral("#1e1e1e")),
      tableBorderColor(QStringLiteral("#d0d0d0")),
      linkColor(QStringLiteral("#2677c0")), maxColsSubitemDir(3) {}

QString ItemInfoHtmlRenderer::buildHtml(const ItemPtr itPtr,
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
  h += trrow(QString("<td colspan=\"8\" bgcolor=\"%1\" "
                     "style=\"color:%2;\"><b>%3</b></td>")
                 .arg(opt.sectionBg, opt.sectionTextColor, esc(tr("一、基本参数"))));
  {
    QString r1;
    r1 += kv(tr("适用机型"), EnumMappings::toText(itPtr->m_deviceType));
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
  h += trrow(QString("<td colspan=\"8\" bgcolor=\"%1\" "
                     "style=\"color:%2;\"><b>%3</b></td>")
                 .arg(opt.sectionBg, opt.sectionTextColor, esc(tr("二、测试参数"))));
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
    h += trrow(QString("<td colspan=\"4\" bgcolor=\"%1\" "
                       "style=\"color:%2;\"><b>%3</b></td>")
                   .arg(opt.sectionBg, opt.sectionTextColor,
                        esc(tr("三、峰值区间（峰个数：%1)")
                                .arg(itPtr->m_peakPtrVect.size()))));
    h += "<tr><th width=\"15%\">" + esc(tr("峰")) + "</th><th>" +
         esc(tr("起点")) + "</th><th>" + esc(tr("终点")) + "</th><th>" +
         esc(tr("取值")) + "</th></tr>\n";
    for (const auto &pkPtr : itPtr->m_peakPtrVect) {
      const QString name = EnumMappings::toText(pkPtr->m_peakType);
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
    h +=
        trrow(QString("<td bgcolor=\"%1\" style=\"color:%2;\"><b>%3</b></td>")
                  .arg(opt.sectionBg, opt.sectionTextColor,
                       esc(tr("四、样本类型"))));

    QStringList sampList;
    const auto &sampTypeVect = itPtr->m_sampTypePtrVect;
    for (const auto &stPtr : sampTypeVect) {
      sampList << EnumMappings::toText(stPtr->m_sampType);
    }

    h += trrow(QString("<td>%1</td>")
                   .arg(esc(sampList.join(QString::fromUtf8("　/　")))));
    h += "</table>\n<br/>\n";
  }

  // 五、检测项目目录
  if (!itPtr->m_subItemPtrVect.isEmpty()) {
    h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td colspan=\"%1\" bgcolor=\"%2\" "
                       "style=\"color:%3;\"><b>%4</b></td>")
                   .arg(opt.maxColsSubitemDir)
                   .arg(opt.sectionBg)
                   .arg(opt.sectionTextColor)
                   .arg(esc(tr("五、检测项目（共 %1 个）")
                                .arg(itPtr->m_subItemPtrVect.size()))));
    int col = 0;
    h += "<tr>";
    for (int i = 0; i < itPtr->m_subItemPtrVect.size(); ++i) {
      const auto &sitPtr = itPtr->m_subItemPtrVect[i];
      const QString anchor = QString("project%1").arg(i + 1);
      h += QString("<td><a href=\"#%1\">%2</a></td>")
               .arg(anchor,
                    esc(sitPtr->m_name.trimmed().isEmpty() ? tr("项目%1").arg(i + 1) : sitPtr->m_name));
      if (++col == opt.maxColsSubitemDir &&
          i + 1 < itPtr->m_subItemPtrVect.size()) {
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
  for (int i = 0; i < itPtr->m_subItemPtrVect.size(); ++i) {
    const auto sitPtr = itPtr->m_subItemPtrVect[i];
    const QString anchor = QString("project%1").arg(i + 1);

    h += QString("<a name=\"%1\"></a>\n").arg(anchor);
    h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td colspan=\"8\" bgcolor=\"%1\"><b>%2</b></td>")
                   .arg(opt.sectionBg, esc(sitPtr->m_name.trimmed().isEmpty() ? tr("项目%1").arg(i + 1) : sitPtr->m_name)));

    QString r;
    r += kv(tr("名称"), sitPtr->m_name, 8, 12);
    r += kv(tr("检测类型"), (sitPtr->m_flags & 0x1u) ? tr("定量") : tr("定性"), 8, 8);
    r += kv(tr("单位"), sitPtr->m_unit, 8, 12);
    r += kv(tr("小数位"), QString::number(sitPtr->m_decimal), 8, 8);

    const QString ampText =
        QString("%1 | %2")
            .arg(EnumMappings::toText(sitPtr->m_formulaType))
            .arg(EnumMappings::peakMappingStr(sitPtr->m_p1, sitPtr->m_p2,
                                              sitPtr->m_p3));
    r += kv(tr("幅值公式"), ampText, 12, 36);

    h += trrow(r);
    h += "</table>\n";

    if (!sitPtr->m_rangePtrVect.isEmpty()) {
      h += QString("<table border=\"1\" width=\"60%\" cellspacing=\"0\" %1>\n")
               .arg(pad(opt.tableCellPadding));
      h += "<tr><th width=\"10%\">" + esc(tr("区间")) +
           "</th><th width=\"20%\">" + esc(tr("最小值")) +
           "</th><th width=\"20%\">" + esc(tr("最大值")) +
           "</th><th width=\"30%\">" + esc(tr("标签")) +
           "</th><th width=\"20%\">" + esc(tr("正常范围")) + "</th></tr>\n";

      for (int j = 0; j < sitPtr->m_rangePtrVect.size(); j++) {
        const auto &rgPtr = sitPtr->m_rangePtrVect[j];
        h += trrow(QString("<td>%1</td><td>%2</td><td>%3</td><td>%4</td><td>%5</td>")
                       .arg(QString::number(j + 1), num(rgPtr->m_minValue, 6),
                            num(rgPtr->m_maxValue, 6), esc(rgPtr->m_label),
                            esc(rgPtr->m_isNormal ? tr("是") : tr("否"))));
      }
      h += "</table>\n<br/>\n";
    } else {
      h += "<br/>\n";
    }
  }

  // 六、独立拟合曲线库（每条曲线只存储一份系数）
  QVector<FittingPtr> allFittingVect = itPtr->m_fittingPtrVect;
  if (allFittingVect.isEmpty())
    allFittingVect = DataSrv::fetchCalibrations(itPtr);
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
      if (!fitPtr)
        continue;
      const QString name = fitPtr->m_name.isEmpty()
                               ? tr("曲线%1").arg(i + 1)
                               : fitPtr->m_name;
      links << QString("<a href=\"#C%1\">%2</a>")
                   .arg(i + 1)
                   .arg(esc(name));
    }
    h += trrow(QString("<td>%1</td>").arg(
        links.join("&nbsp;&nbsp;&nbsp;|&nbsp;&nbsp;&nbsp;")));
    h += "</table>\n<br/>\n";

    for (int i = 0; i < allFittingVect.size(); ++i) {
      const auto &fitPtr = allFittingVect.at(i);
      if (!fitPtr)
        continue;

      const QString name = fitPtr->m_name.isEmpty()
                               ? tr("曲线%1").arg(i + 1)
                               : fitPtr->m_name;
      h += QString("<a name=\"C%1\"></a>\n").arg(i + 1);
      h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
               .arg(pad(opt.tableCellPadding));
      h += trrow(QString("<td colspan=\"4\" bgcolor=\"%1\" "
                         "style=\"color:%2;\"><b>%3</b></td>")
                     .arg(opt.sectionBg, opt.sectionTextColor,
                          esc(tr("曲线%1：%2").arg(i + 1).arg(name))));

      QString info;
      info += kv(tr("拟合算法"), EnumMappings::toText(fitPtr->m_calibMethod), 10, 20);
      info += kv(tr("模型"), EnumMappings::modelExpr(fitPtr->m_calibMethod), 10, 20);
      h += trrow(info);

      QString paramsStr;
      if (!fitPtr->m_calibPara.isEmpty()) {
        const auto model = fitPtr->toCalibModel();
        if (model) {
          const std::string doc = model->toString();
          paramsStr = QString::fromUtf8(doc.data(), static_cast<int>(doc.size()));
        }
      }
      const QString paramRendered =
          paramsStr.isEmpty() ? esc(tr("无参数"))
                              : esc(paramsStr).replace("\n", "<br/>");
      h += trrow(QString("<td><b>%1</b></td><td colspan=\"3\">%2</td>")
                     .arg(esc(tr("参数")), paramRendered));
      h += "</table>\n";

      std::vector<double> xVect, yVect;
      fitPtr->getCalibData(xVect, yVect);
      if (!xVect.empty() && xVect.size() == yVect.size()) {
        h += QString("<table border=\"1\" width=\"40%\" cellspacing=\"0\" %1>\n")
                 .arg(pad(opt.tableCellPadding));
        h += "<tr><th>" + esc(tr("序")) + "</th><th>" +
             esc(tr("浓度 (X)")) + "</th><th>" +
             esc(tr("响应度 (Y)")) + "</th></tr>\n";
        for (size_t k = 0; k < xVect.size(); ++k)
          h += trrow(QString("<td>%1</td><td>%2</td><td>%3</td>")
                         .arg(QString::number(k + 1), num(xVect[k], 6),
                              num(yVect[k], 6)));
        h += "</table>\n";
      }
      h += "<br/>\n";
    }
  }

  // 七、项目 × 样本类型的绑定矩阵及独立参考范围
  if (!itPtr->m_subItemPtrVect.isEmpty() &&
      !itPtr->m_sampTypePtrVect.isEmpty()) {
    h += QString("<table border=\"1\" width=\"100%\" cellspacing=\"0\" %1>\n")
             .arg(pad(opt.tableCellPadding));
    h += trrow(QString("<td colspan=\"5\" bgcolor=\"%1\" "
                       "style=\"color:%2;\"><b>%3</b></td>")
                   .arg(opt.sectionBg, opt.sectionTextColor,
                        esc(tr("七、项目 × 样本类型绑定矩阵"))));
    h += "<tr><th>" + esc(tr("检测项目")) + "</th><th>" +
         esc(tr("样本类型")) + "</th><th>" +
         esc(tr("拟合曲线")) + "</th><th>" +
         esc(tr("浓度倍率")) + "</th><th>" +
         esc(tr("独立参考范围")) + "</th></tr>\n";

    const auto samePo = [](const auto &a, const auto &b) {
      return a && b &&
             (a == b || (a->m_id > 0 && b->m_id > 0 && a->m_id == b->m_id));
    };
    for (const auto &sub : itPtr->m_subItemPtrVect) {
      if (!sub)
        continue;
      for (const auto &sample : itPtr->m_sampTypePtrVect) {
        if (!sample)
          continue;
        CalibrationBindingPtr binding;
        for (const auto &candidate : itPtr->m_bindingPtrVect) {
          if (candidate && samePo(candidate->m_subItemPtr, sub) &&
              samePo(candidate->m_sampTypePtr, sample)) {
            binding = candidate;
            break;
          }
        }
        const QString subName = esc(sub->m_name);
        const QString sampleName = esc(EnumMappings::toText(sample->m_sampType));
        if (!binding || !binding->m_fittingPtr) {
          h += trrow(QString("<td>%1</td><td>%2</td><td colspan=\"3\">%3</td>")
                         .arg(subName, sampleName, esc(tr("未绑定"))));
          continue;
        }
        const QString curveName = binding->m_fittingPtr->m_name.isEmpty()
                                      ? tr("未命名曲线")
                                      : binding->m_fittingPtr->m_name;
        QStringList ranges;
        for (const auto &range : binding->m_rangePtrVect) {
          if (!range)
            continue;
          const QString rangeText =
              QString("%1 ~ %2 %3%4")
                  .arg(num(range->m_minValue, 6),
                       num(range->m_maxValue, 6),
                       range->m_label,
                       range->m_isNormal ? tr("（正常）") : QString());
          ranges << esc(rangeText);
        }
        h += trrow(QString("<td>%1</td><td>%2</td><td>%3</td>"
                           "<td>%4</td><td>%5</td>")
                       .arg(subName, sampleName, esc(curveName),
                            num(binding->m_dilutionFactor, 6),
                            ranges.isEmpty() ? QStringLiteral("-")
                                             : ranges.join("<br/>")));
      }
    }
    h += "</table>\n<br/>\n";
  }

  h += "<hr/>\n</body>\n</html>";
  return h;
}
