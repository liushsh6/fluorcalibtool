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
