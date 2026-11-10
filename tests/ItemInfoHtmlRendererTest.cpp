#include "database/show/ItemInfoHtmlRenderer.h"

#include <QtTest>

class ItemInfoHtmlRendererTest : public QObject {
  Q_OBJECT

  static ItemPo makeItem() {
    ItemPo item;
    item.peaks.append({PeakType::PT_C, 0, 100, 10});
    item.peaks.append({PeakType::PT_T1, 100, 200, 10});
    item.subItems.append(SubItemPo{-1, QStringLiteral("项目 A")});
    item.subItems.append(SubItemPo{-2, QStringLiteral("项目 B")});
    item.sampleTypes.append({-11, SampType::WholeBlood});
    item.sampleTypes.append({-12, SampType::Serum});

    FittingPo firstCurve;
    firstCurve.id = -21;
    firstCurve.name = QStringLiteral("曲线 1");
    item.curves.append(firstCurve);
    FittingPo secondCurve = firstCurve;
    secondCurve.id = -22;
    item.curves.append(secondCurve);

    RangeProfilePo firstRange;
    firstRange.id = -31;
    firstRange.name = QStringLiteral("范围 A");
    firstRange.ranges.append({0, 10, QStringLiteral("正常"), true});
    item.rangeProfiles.append(firstRange);
    RangeProfilePo secondRange;
    secondRange.id = -32;
    secondRange.name = QStringLiteral("范围 B");
    secondRange.ranges.append({10, 20, QStringLiteral("偏高"), false});
    item.rangeProfiles.append(secondRange);

    // 同名曲线故意绑定到第二条，验证导航按照 ID 而非名称匹配。
    item.bindings.append({-1, -11, -22, -32});
    return item;
  }

private slots:
  void sectionsAndBindingLinks() {
    const ItemPo item = makeItem();
    const QString html = ItemInfoHtmlRenderer::buildHtml(item);
    const QStringList sections{
        QStringLiteral("一、基本参数"),
        QStringLiteral("二、测试参数"),
        QStringLiteral("三、峰值区间"),
        QStringLiteral("四、样本类型"),
        QStringLiteral("五、项目 × 样本类型绑定"),
        QStringLiteral("六、检测项目"),
        QStringLiteral("七、曲线库"),
        QStringLiteral("八、参考范围组库")};
    int previous = -1;
    for (const QString &section : sections) {
      const int offset = html.indexOf(section);
      QVERIFY2(offset > previous, qPrintable(section));
      previous = offset;
    }

    QVERIFY(html.contains(QStringLiteral("class=\"peak-ranges\"")));
    QVERIFY(html.contains(QStringLiteral("text-align:left")));
    const QString sampleNames =
        EnumMappings::toText(SampType::WholeBlood) + QStringLiteral(" | ") +
        EnumMappings::toText(SampType::Serum);
    QVERIFY(html.contains(sampleNames));

    const QString projectLink =
        QStringLiteral("<a href=\"#project1\">项目 A</a>");
    const int firstBinding = html.indexOf(QStringLiteral("<td>") + projectLink);
    QVERIFY(firstBinding >= 0);
    const int rowEnd = html.indexOf(QStringLiteral("</tr>"), firstBinding);
    QVERIFY(rowEnd > firstBinding);
    const QString row = html.mid(firstBinding, rowEnd - firstBinding);
    QVERIFY(row.contains(QStringLiteral("href=\"#C2\"")));
    QVERIFY(row.contains(QStringLiteral("href=\"#R2\"")));
    QVERIFY(!row.contains(QStringLiteral("href=\"#C1\"")));
    QVERIFY(!row.contains(QStringLiteral("href=\"#R1\"")));

    QVERIFY(html.contains(QStringLiteral("<a name=\"project1\"></a>")));
    QVERIFY(html.contains(QStringLiteral("<a name=\"project2\"></a>")));
    QVERIFY(html.contains(QStringLiteral("<a name=\"C1\"></a>")));
    QVERIFY(html.contains(QStringLiteral("<a name=\"C2\"></a>")));
    QVERIFY(html.contains(QStringLiteral("<a name=\"R1\"></a>")));
    QVERIFY(html.contains(QStringLiteral("<a name=\"R2\"></a>")));
    QVERIFY(!html.contains(QStringLiteral("曲线1：曲线 1")));
    QCOMPARE(html.count(QStringLiteral("<b>曲线 1</b>")), 2);
    QVERIFY(html.contains(QStringLiteral("六、检测项目（共 2 个）")));
    QVERIFY(html.contains(QStringLiteral("七、曲线库（共 2 个）")));
    QVERIFY(html.contains(QStringLiteral("八、参考范围组库（共 2 个）")));
    QVERIFY(html.contains(QStringLiteral("正常范围")));
    QVERIFY(html.contains(QStringLiteral("<td>偏高</td><td>否</td>")));
  }

  void missingReferencesAndEmptyGroups() {
    ItemPo item;
    item.subItems.append(SubItemPo{-1, QStringLiteral("项目<&")});
    item.sampleTypes.append({-11, SampType::WholeBlood});
    FittingPo curve;
    curve.id = -21;
    curve.name = QStringLiteral("曲线<&");
    item.curves.append(curve);
    RangeProfilePo profile;
    profile.id = -31;
    profile.name = QStringLiteral("范围<&");
    item.rangeProfiles.append(profile);
    // 已存在的绑定指向缺失的曲线，参考范围未选择。
    item.bindings.append({-1, -11, 999, 0});

    const QString html = ItemInfoHtmlRenderer::buildHtml(item);
    QVERIFY(html.contains(
        QStringLiteral("<a href=\"#project1\">项目&lt;&amp;</a>")));
    QVERIFY(html.contains(
        QStringLiteral("<a href=\"#C1\">曲线&lt;&amp;</a>")));
    QVERIFY(html.contains(
        QStringLiteral("<a href=\"#R1\">范围&lt;&amp;</a>")));
    QVERIFY(html.contains(QStringLiteral("无参考范围")));
    const int bindingStart = html.indexOf(QStringLiteral("五、项目"));
    const int bindingEnd = html.indexOf(QStringLiteral("六、检测项目"));
    QVERIFY(bindingStart >= 0 && bindingEnd > bindingStart);
    const QString matrix = html.mid(bindingStart, bindingEnd - bindingStart);
    QVERIFY(matrix.contains(QStringLiteral("未选择")));
    QVERIFY(!matrix.contains(QStringLiteral("href=\"#C1\"")));
    QVERIFY(!matrix.contains(QStringLiteral("href=\"#R1\"")));
    QVERIFY(!html.contains(QStringLiteral("项目<&")));

    item.rangeProfiles[0].ranges.append(
        {0, 1, QStringLiteral("<script>"), true});
    const QString escapedHtml = ItemInfoHtmlRenderer::buildHtml(item);
    QVERIFY(escapedHtml.contains(QStringLiteral("&lt;script&gt;")));
    QVERIFY(!escapedHtml.contains(QStringLiteral("<script>")));
  }
};

QTEST_APPLESS_MAIN(ItemInfoHtmlRendererTest)
#include "ItemInfoHtmlRendererTest.moc"
