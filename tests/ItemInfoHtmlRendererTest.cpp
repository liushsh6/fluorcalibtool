#include "database/show/ItemInfoHtmlRenderer.h"

#include <QTextBlock>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextTable>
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
  void incubationTimeIsShownInTestParameters() {
    auto item = makeItem();
    item.incubationTime = 123;
    const QString html = ItemInfoHtmlRenderer::buildHtml(item);
    const int start = html.indexOf(QStringLiteral("二、测试参数"));
    const int end = html.indexOf(QStringLiteral("三、峰值区间"));
    QVERIFY(start >= 0 && end > start);
    const QString section = html.mid(start, end - start);
    QVERIFY(section.contains(QStringLiteral(
        "<b>孵育时间</b></td><td width=\"30%\">123 s</td>")));
    item.incubationTime = 0;
    QVERIFY(ItemInfoHtmlRenderer::buildHtml(item).contains(QStringLiteral(
        "<b>孵育时间</b></td><td width=\"30%\">0 s</td>")));
  }
  void reportUsesConsistentTableLayoutAndTheme() {
    auto item = makeItem();
    item.incubationTime = 123;
    item.curves[0].points.append({1, 2});
    ItemInfoHtmlRenderer::HtmlOptions options;
    options.sectionBg = QStringLiteral("#2d2d30");
    options.alternateRowBg = QStringLiteral("#252526");
    options.bodyBg = QStringLiteral("#1e1e1e");
    options.bodyTextColor = QStringLiteral("#d4d4d4");
    const auto html = ItemInfoHtmlRenderer::buildHtml(item, options);
    QVERIFY(!html.contains(QStringLiteral("width=\"60%\"")));
    QVERIFY(!html.contains(QStringLiteral("width=\"40%\"")));
    QVERIFY(html.contains(QStringLiteral("<td colspan=\"4\" bgcolor=\"#2d2d30\"")));
    QVERIFY(html.contains(QStringLiteral("<tr bgcolor=\"#252526\">")));
    QVERIFY(html.contains(QStringLiteral("<td width=\"20%\" bgcolor=\"#252526\">")));
    QVERIFY(html.contains(QStringLiteral("background-color:#1e1e1e")));
    QVERIFY(html.contains(QStringLiteral("<td align=\"right\">1.000000</td>")));

    // Inspect the tables after Qt's own HTML parser has imported the report.
    QTextBrowser browser;
    browser.resize(800, 600);
    browser.setHtml(html);
    const auto frames = browser.document()->rootFrame()->childFrames();
    QVector<QTextTable *> tables;
    for (auto *frame : frames)
      if (auto *table = qobject_cast<QTextTable *>(frame))
        tables.append(table);
    QVERIFY(tables.size() >= 3);
    auto *basic = tables.at(1);
    auto *test = tables.at(2);
    QCOMPARE(basic->columns(), 4);
    QCOMPARE(basic->rows(), 5);
    QCOMPARE(basic->cellAt(0, 0).columnSpan(), 4);
    QCOMPARE(basic->cellAt(4, 1).columnSpan(), 3);
    QCOMPARE(test->columns(), 4);
    QCOMPARE(test->rows(), 3);
    QCOMPARE(test->cellAt(1, 2).firstCursorPosition().block().text(),
             QStringLiteral("孵育时间"));
    QCOMPARE(test->cellAt(1, 3).firstCursorPosition().block().text(),
             QStringLiteral("123 s"));
    QCOMPARE(test->format().width().type(), QTextLength::PercentageLength);
    QCOMPARE(test->format().width().rawValue(), qreal(100));
  }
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
    QVERIFY(html.contains(QStringLiteral("<td>偏高</td><td align=\"center\">否</td>")));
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

QTEST_MAIN(ItemInfoHtmlRendererTest)
#include "ItemInfoHtmlRendererTest.moc"
