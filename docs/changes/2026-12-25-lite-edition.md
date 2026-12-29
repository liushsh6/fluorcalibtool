# FluorCalibTool 精简版（V4.6.1）

## 需求与范围

依据 2026-12-24 四张标注图（主页、实验、拟合、生成）及“文件”菜单、“项目”导航、二维码导入要求，实现同一份代码的两种编译版本。

| 区域 | 完整版（默认） | 精简版 |
| --- | --- | --- |
| 文件菜单 | 原有入口 | 隐藏；保留独立 Ctrl+S 保存 |
| 项目页 | 完整编辑 | 隐藏导航并阻止间接进入 |
| 试纸条示意图 | 原有显示 | 全部隐藏 |
| 主页 | 新建、删除、导入/导出项目 | 导入仪器试剂二维码、删除试剂项目；隐藏项目代号与采集点数 |
| 实验 | 原有图表 | 隐藏原始数据曲线；保留测量表、采集、统计、导出、转拟合 |
| 拟合 | 原有布局 | 隐藏公式图形及公式系数标题；保留系数表、编辑、复制、偏差及拟合验证 |
| 生成 | 刷卡、二维码及数据预览 | 隐藏刷卡及数据预览；保留二维码、试剂文件、系统消息与预览导出 |
| 调试 | 原有功能 | 隐藏并禁用调试导航，禁止间接切换进入调试页 |
| 引导 | 原有步骤 | 导入/选中试剂后直接进入实验，不引导至项目页 |

## 实现

- 两版统一“帮助 → 关于”菜单文字（英文 About），关于对话框仍显示各自程序名称。

- CMake 根目录选项 `FLUORCALIBTOOL_LITE` 默认 OFF，生成 `edition.hpp` 内数值宏（0/1）；每个受影响页面集中配置界面。
- 保留固定页面枚举、数据模型和原有算法；二维码按钮通过信号复用 `MainWindow::on_actionImportQr_triggered()`，既有未保存修改检查、重复项目处理及存储逻辑不变。
- 原始数据分析、拟合、二维码完整/精简码与试剂文件编解码协议不变。隐藏控件不是删除底层数据。
- 精简版使用独立应用名、安装路径、用户数据目录和更新清单参数，避免覆盖完整版。独立数据库不会自动复制已安装完整版的数据。GitHub 发布流水线同时构建完整版及精简版。
- 该版本为功能界面裁剪版本，并非数据加密或针对反编译的安全边界；实验、导出及系数编辑等明确保留功能仍可使用。

## 构建

```bash
# Full
cmake --preset linux-release
cmake --build --preset linux-release

# Lite
cmake --preset linux-release-lite
cmake --build --preset linux-release-lite
ctest --preset linux-release-lite
cpack --preset linux-release-lite
```

Windows/macOS 分别使用 windows-release-lite、macos-release-lite 配置。
精简版更新清单地址使用 APP_LITE_UPDATE_FEED_URL；未配置时不使用完整版更新服务。

## GitHub Actions 双版本发布

`.github/workflows/build-package.yml` 扩展构建矩阵，每个平台分别执行完整版及 Lite 版：

| 平台 | 完整版 preset | Lite preset |
| --- | --- | --- |
| Windows x64 | windows-release | windows-release-lite |
| Linux x64 | linux-release | linux-release-lite |
| macOS arm64 | macos-release | macos-release-lite |

- 普通手动运行以及符合触发路径的 main 推送执行六项构建、测试、打包；不占用 Actions artifact 配额。
- 推送新版本标签时，六项任务各执行应用构建、启动冒烟检查、打包及适用的签名，直接上传到同一 GitHub Release 草稿。按 README 的安装包清单核对六项全部成功后再手动发布。
- Windows EXE、安装包签名及 macOS APP、DMG 签名公证使用矩阵内的 preset 与产品名，互不覆盖；未配置签名凭据时仍生成未签名包。
- 补打已有标签时仅选一个平台及版本，以原标签代码构建；不覆盖已有安装包、不修改已发布版本。旧标签不存在 Lite preset 时提前拒绝。
- 定时预热仅运行三项完整版配置；每个平台共用 vcpkg triplet 和缓存键，由完整版保存缓存，Lite 只恢复缓存，避免竞争写入。
- 安装包必须非空、每项任务恰好生成一个且包名与版本对应，否则流水线失败。

## 验收

- 两版编译及 QtTest 入口验证（EditionUiTest）。
- 检查项目页绕行、文件菜单动作、主页二维码导入与列隐藏；验证实验到拟合到生成，二维码生成、完整版调试页试纸条显示、精简版调试导航隐藏及切换阻止。
- 完整版功能回归：现有 ProjectDocumentUiTest、CalibrationDocumentUiTest、MeasDocumentUiTest、ItemPackageTest、GuideControllerTest 等。
- 实机采集、串口刷卡、Windows/macOS 安装包以及正式发布流程仍须对应环境验证。

### 本地验证结果（2026-12-25）

基线 main 78606bf；Ubuntu/Linux x64、Qt 5.15.18、GCC 15.2.0。两版 Release 分别编译，使用独立临时配置及测试数据库；复用现有 vcpkg Release 依赖，无新增第三方依赖。

| 验证项 | 完整版 | 精简版 |
| --- | --- | --- |
| 应用程序及专项测试目标编译 | 通过 | 通过 |
| AppSmokeTest | 通过 | 通过 |
| EditionUiTest（实际二维码文件选择/导入及页面切换） | 通过 | 通过 |
| GuideControllerTest | 通过 | 通过 |
| ItemPackageTest | 通过 | 通过 |
| CalibrationDocumentUiTest | 通过 | 通过 |
| ProjectDocumentUiTest | 通过 | 通过（仅完整项目页相关用例不适用） |
| MeasDocumentUiTest | 通过 | 通过（刷卡连续操作用例不适用） |

精简版 QtTest 明确跳过 10 个仅适用于完整版的子用例（项目页 8 个、连续刷卡 2 个），完整版覆盖原用例；其余所选测试组无失败。此处不是全仓库全部 CTest 的通过声明。

Linux 安装包：`build/linux-release-lite/fluorcalibtoollite_4.6_amd64.deb`。
包信息：fluorcalibtoollite / 4.6 / amd64，约 37 MB；已解压至临时目录运行包内可执行文件的 `--smoke-test`，返回 0（未安装系统）。检查安装路径、命令行符号链接、桌面入口及图标均独立于完整版。

SHA-256: `773d3e5dfd95dc8e44555db8515a867b79036805cca41be31b316fb92dc1015f`

菜单名称调整后两版 AppSmokeTest、EditionUiTest、TranslationChineseTest、TranslationEnglishTest 各 4 组通过；精简版 DEB 重新生成，包内启动检查通过。

调试页裁剪后，双版本 AppSmokeTest、EditionUiTest、MeasurementWorkflowTest 各 3 组通过；Lite 版跳过仅完整版适用的主窗口调试交互子用例，实验模拟采集仍受测试。精简版 DEB 重新生成且包内启动验证通过。


### 双版本流水线验证（2026-12-25）

- YAML 解析、常规六任务矩阵（标签推送/main 推送/手动运行）、定时三任务矩阵、六个单项补打选项、非法补打参数拒绝，以及六组 Bash 脚本语法检查通过。
- 安装包校验：六种平台/版本的有效文件名、缺失、空文件、重复文件及版本不符验证通过（Linux 使用实际安装包，Windows/macOS 使用模拟文件）。历史 v4.6 标签确实没有 Lite preset，拒绝补打 Lite；当前源码允许。
- Linux 双版本全量编译成功，CTest 各 49/49 组通过，0 组失败；Lite 版按设计跳过仅完整版适用的 11 个 QtTest 子用例（项目 8、调试 1、刷卡 2）。
- 两个 V4.6 Linux DEB 均已重新打包，解压后运行实际包内程序 `--smoke-test` 成功，未安装到系统。
- Windows/macOS 的实际编译、签名、公证及 GitHub Release 六资产上传需在 GitHub runner 验证；本次仅改本地工作区，未创建或推送标签。

最新 Linux 安装包 SHA-256：

- `build/linux-release/fluorcalibtool_4.6_amd64.deb`：`8e0811dc84811ee5f71fe1e49623c68f863390e714f37a1fb8b393c30a93d41c`
- `build/linux-release-lite/fluorcalibtoollite_4.6_amd64.deb`：`f1fdfa694f42e4a8eda71981412bc69375e2909df5d7d61584e2132821e4b3cc`
