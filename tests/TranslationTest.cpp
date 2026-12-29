#include "database/codec/ItemPackageCodec.h"
#include "database/codec/ItemProtoMapper.h"
#include "database/codec/Package.hpp"
#include "database/item/ItemValidation.h"
#include <QApplication>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QLocale>
#include <QPushButton>
#include <QTranslator>
#include <cstdio>

int main(int argc, char **argv) {
  QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
  QApplication app(argc, argv);
  const bool english = app.arguments().contains("--english");
  QLocale::setDefault(QLocale(english ? "zh_CN" : "en_US"));
  QTranslator translation;
  if (!translation.load(english ? ":/Res/lan/en_US.qm"
                                : ":/Res/lan/qtbase_zh_CN.qm") ||
      !app.installTranslator(&translation))
    return 1;
  QDialogButtonBox buttons(QDialogButtonBox::Cancel);
  const auto cancel =
      buttons.button(QDialogButtonBox::Cancel)->text().remove('&');
  if (cancel != (english ? QStringLiteral("Cancel") : QStringLiteral("取消"))) {
    std::fprintf(stderr, "Unexpected cancel: %s\n", qPrintable(cancel));
    return 3;
  }
  if (english && QCoreApplication::translate("MainWindow", "保存成功") !=
                     "Saved successfully")
    return 4;
  auto item = makeDefaultItemPo();
  item.name = QString::fromUtf8("一").repeated(31);
  item.code = QStringLiteral("CODE");
  item.batchNumber = QStringLiteral("20261112");
  const auto validation = validateProjectMetadata(item);
  const QString message = validation.userMessage();
  if (validation.errors.size() != 1 ||
      validation.errors.first().path != "name" ||
      message != (english
                      ? QStringLiteral("Item name is 1 character(s) too long.")
                      : QString::fromUtf8("项目名称超出1个字符。"))) {
    std::fprintf(stderr, "Unexpected validation message: %s\n",
                 qPrintable(message));
    return 9;
  }
  item.name = QStringLiteral("CRP");
  item.subItems[0].unit = QString::fromUtf8("一").repeated(11);
  const QString unitMessage =
      validateModuleInputs(item, ValidationModule::Project).userMessage();
  if (unitMessage != (english
                          ? QStringLiteral("Unit is 1 character(s) too long.")
                          : QString::fromUtf8("单位超出1个字符。"))) {
    std::fprintf(stderr, "Unexpected unit message: %s\n",
                 qPrintable(unitMessage));
    return 10;
  }
  struct ButtonText {
    const char *source;
    const char *english;
  };
  const ButtonText moduleButtons[] = {{"提示", "Notice"},
                                      {"是否保存更改？", "Save changes?"},
                                      {"保存更改", "Save changes"},
                                      {"放弃更改", "Discard changes"},
                                      {"继续编辑", "Continue editing"}};
  for (const auto &button : moduleButtons) {
    const QString actual =
        QCoreApplication::translate("ModuleEditGuard", button.source);
    const QString expected =
        QString::fromUtf8(english ? button.english : button.source);
    if (actual != expected) {
      std::fprintf(stderr, "Unexpected module button: %s\n",
                   qPrintable(actual));
      return 11;
    }
  }
  if (QCoreApplication::translate("CalibPageWgt", "继续拟合") !=
      (english ? QStringLiteral("Continue fitting")
               : QString::fromUtf8("继续拟合")))
    return 12;
  if (QCoreApplication::translate("MeasPageWgt", "继续实验") !=
      (english ? QStringLiteral("Continue experiment")
               : QString::fromUtf8("继续实验")))
    return 13;
  const struct {
    const char *context;
    const char *source;
    const char *english;
  } guideTexts[] = {
      {"MainWindow", "新手引导", "Getting started tour"},
      {"MainWindow", "关于", "About"},
      {"GuideController", "欢迎使用 FluorCalibTool", "Welcome to FluorCalibTool"},
      {"GuideController", "开始引导", "Start tour"},
      {"GuideController", "填写适用机型、试剂批号、项目名称和代号，确认过期日期与采样个数，再点击确定。建议使用练习项目；创建成功后返回引导，点击下一步。",
       "Enter the instrument type, reagent batch, project name and code. Check the expiration date and sample count, then click OK. Use a practice project; after creation, return to the tour and click Next."},
      {"GuideController", "暂不引导", "Not now"},
      {"GuideController", "退出引导", "Exit tour"},
      {"GuideController", "上一步", "Back"},
      {"GuideController", "下一步", "Next"},
      {"GuideController", "完成", "Finish"},
      {"GuideController", "新手引导 · %1 / %2", "Getting started · %1 / %2"},
      {"GuideController", "快速入门", "Quick start"},
      {"GuideController", "用户手册", "User guide"},
      {"GuideController", "返回本步骤", "Return to step"},
      {"GuideController", "拟合曲线", "Fit curve"},
      {"GuideController", "计算验证", "Calc. & verify"},
  };
  for (const auto &entry : guideTexts) {
    const QString actual = QCoreApplication::translate(entry.context, entry.source);
    const QString expected = QString::fromUtf8(english ? entry.english : entry.source);
    if (actual != expected) {
      std::fprintf(stderr, "Unexpected onboarding translation: %s\n",
                   qPrintable(actual));
      return 14;
    }
  }
  // Use the actual compiled translation catalog and real package decoder.
  // The selected application language, not the system locale, controls defaults.
  auto reagent = makeDefaultItemPo();
  reagent.name = QStringLiteral("Test");
  reagent.code = QStringLiteral("T");
  reagent.batchNumber = QStringLiteral("B");
  reagent.subItems.clear();
  reagent.sampleTypes.clear();
  reagent.rangeProfiles.clear();
  TemporaryIdAllocator ids(reagent);
  reagent.sampleTypes.append({ids.next(), static_cast<SampType>(0)});
  for (int i = 0; i < 2; ++i) {
    SubItemPo sub;
    sub.id = ids.next();
    sub.name = QStringLiteral("S%1").arg(i);
    reagent.subItems.append(sub);
    FittingPo curve;
    curve.id = ids.next();
    curve.name = i == 0 ? QStringLiteral("自定义曲线")
                        : QStringLiteral("Custom curve");
    curve.coefficients = calibfit::Coefficients{};
    curve.coefficients->scalar_count = 2;
    curve.coefficients->scalars[0] = 1;
    curve.coefficients->scalars[1] = 0;
    reagent.curves.append(curve);
    RangeProfilePo range;
    range.id = ids.next();
    range.name = i == 0 ? QStringLiteral("自定义范围")
                        : QStringLiteral("Custom range");
    range.ranges.append({0, 100, "normal", true});
    reagent.rangeProfiles.append(range);
    reagent.bindings.append({sub.id, reagent.sampleTypes[0].id, curve.id,
                             range.id});
  }
  QString error;
  fluor::ItemPackage legacy;
  if (!ItemProtoMapper::toProto(reagent, legacy, &error)) {
    std::fprintf(stderr, "Test package creation failed: %s\n",
                 qPrintable(error));
    return 15;
  }
  legacy.clear_details();
  item_io::PcBackend backend;
  item_io::pkg::PkgCodec codec(backend);
  const auto legacyQr = QByteArray::fromStdString(codec.protoToQr(legacy));
  QByteArray card, fullQr, fullFile;
  bool fallback = true;
  if (legacyQr.isEmpty() ||
      !ItemPackageCodec::encodeCard(reagent, 3720, card, &error) ||
      !ItemPackageCodec::encodeQr(reagent, fullQr, &error, &fallback) ||
      fallback ||
      !ItemPackageCodec::encodeReagentFile(reagent, fullFile, &error))
    return 16;
  for (int format = 0; format < 5; ++format) {
    ItemPo decoded;
    bool ok = false;
    switch (format) {
    case 0: ok = ItemPackageCodec::decodeQr(legacyQr, decoded, &error); break;
    case 1: ok = ItemPackageCodec::decodeReagentFile(legacyQr, decoded, &error); break;
    case 2: ok = ItemPackageCodec::decodeCard(card, decoded, &error); break;
    case 3: ok = ItemPackageCodec::decodeQr(fullQr, decoded, &error); break;
    case 4: ok = ItemPackageCodec::decodeReagentFile(fullFile, decoded, &error); break;
    }
    if (!ok || decoded.curves.size() != 2 || decoded.rangeProfiles.size() != 2) {
      std::fprintf(stderr, "Import format %d failed: %s\n", format,
                   qPrintable(error));
      return 17;
    }
    for (int i = 0; i < 2; ++i) {
      const auto expectedCurve = format < 3
          ? QString::fromUtf8(english ? "Imported Curve %1" : "导入曲线 %1").arg(i + 1)
          : reagent.curves[i].name;
      const auto expectedRange = format < 3
          ? QString::fromUtf8(english ? "Imported Range %1" : "导入范围 %1").arg(i + 1)
          : reagent.rangeProfiles[i].name;
      if (decoded.curves[i].name != expectedCurve ||
          decoded.rangeProfiles[i].name != expectedRange) {
        std::fprintf(stderr, "Import format %d, index %d: unexpected names %s / %s\n",
                     format, i, qPrintable(decoded.curves[i].name),
                     qPrintable(decoded.rangeProfiles[i].name));
        return 18;
      }
    }
  }

  QFileDialog dialog;
  dialog.setAcceptMode(QFileDialog::AcceptSave);
  auto *fileButtons = dialog.findChild<QDialogButtonBox *>();
  if (!fileButtons || !fileButtons->button(QDialogButtonBox::Save))
    return 7;
  const auto save = fileButtons->button(QDialogButtonBox::Save)->text();
  if (!save.contains(english ? QStringLiteral("Save") : QStringLiteral("保存")))
    return 8;
  if (!dialog.testOption(QFileDialog::DontUseNativeDialog) &&
      !QApplication::testAttribute(Qt::AA_DontUseNativeDialogs))
    return 5;
  return 0;
}
