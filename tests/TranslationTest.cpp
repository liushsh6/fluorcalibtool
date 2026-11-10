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
  if (english &&
      QCoreApplication::translate("MainWindow", "包含日志") != "Include logs")
    return 4;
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
