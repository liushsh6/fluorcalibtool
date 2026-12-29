# FluorCalibTool

荧光定标桌面工具。工程使用 CMake、Qt 5.15 和 vcpkg，可在 Windows x64、Linux x64 与 Apple Silicon macOS 上构建和打包。

## 前置条件

- CMake 3.24 或更新版本
- Git、Ninja（所有平台均使用 Ninja generator）
- Windows：Visual Studio 2022，安装“使用 C++ 的桌面开发”；从 Developer PowerShell 启动 VS Code，以便 Ninja 使用 MSVC
- Linux：GCC，以及 Qt/XCB 和 vcpkg host tools 所需系统包。Ubuntu 可执行：

  ```bash
  sudo apt-get update
  sudo apt-get install -y autoconf autoconf-archive automake bison libtool pkg-config
  sudo apt install python3.14-venv  # python3-venv
  sudo apt install libxi-dev libxtst-dev 
  sudo apt-get install -y \
    libgl1-mesa-dev libegl1-mesa-dev \
    libx11-xcb-dev libxi-dev \
    libxkbcommon-dev libxkbcommon-x11-dev \
    libxrender-dev libxtst-dev \
    '^libxcb.*-dev'
  ```
- macOS：Xcode Command Line Tools，以及 Homebrew 安装的 `ninja nasm
  autoconf autoconf-archive automake libtool`；最低运行版本 macOS 13

依赖不需要手动编译。准备任务会把固定版本的 vcpkg 下载到工程内的 `.tools/vcpkg` 并完成 bootstrap；CMake 配置时，vcpkg manifest 会自动获取并构建 Qt 5.15、QxOrm、ZXing、Protobuf、zlib 和 Eigen。QxOrm 使用仓库中的 overlay port。

```bash
cmake -P cmake/PrepareVcpkg.cmake
```

该命令在 Windows、Linux 和 macOS 通用，不要求设置 `VCPKG_ROOT`。工程固定使用 Ninja，并保留 vcpkg 默认的 host-tools 行为，因此 vcpkg 会按需获取与固定 baseline 匹配的构建工具；Windows 编译器仍由 Visual Studio Developer Environment 提供。

## 工程目录

```text
src/
  app/          应用入口
  database/
    item/       试剂业务校验与 PO 值操作（无独立 Document 结构）
    po/         PC 唯一试剂模型与 QxOrm 字段、关系注册
    store/      唯一 SQLite 仓储，负责事务、行归属及存储格式适配
    codec/      当前 V2 试剂包的 PO 映射与编解码
    calibfit/   PC/MCU 共用的定标与结果计算
  middle/       项目摘要模型、编辑会话和导出服务
  public/       公共组件、设备通信和配置
    utils/
      base45/   随 ItemData 编译的 Base45 C 源码
  widgets/      页面、对话框和复合控件
resources/      Qt 资源、图标、主题、翻译和 Windows 资源
cmake/          CMake 依赖和安装打包模块
  templates/    配置阶段生成文件使用的模板
packaging/      平台安装元数据
vcpkg/
  ports/        overlay ports（当前包含 QxOrm）
  triplets/     项目自定义目标构建配置
tests/          CTest 测试
```

根 `CMakeLists.txt` 只负责工程配置、依赖、子目录和打包，应用 target 定义位于 `src/CMakeLists.txt`。

## VS Code

安装工作区推荐的 CMake Tools 与 C/C++ 扩展。无需为 VS Code 单独配置 Qt、vcpkg 路径或 `VCPKG_ROOT`。

通过“终端 → 运行任务”可直接使用：

- `Environment | Prepare`
- `Debug | Configure、Build、Test、Run`
- `Release | Configure、Build、Test、Run、Package`
- `Release | Full Pipeline`
- `Clean | Debug、Rebuild Debug`

Configure、Build 和完整流水线会先自动执行环境准备任务，然后根据当前操作系统选择 Linux、Windows 或 macOS preset。调试面板中选择本平台的 `Debug FluorCalibTool` 配置；三个配置都使用 CMake Tools 返回的实际目标路径，不需要配置 Qt 或动态库目录。

## 配置、构建与测试

Linux：

```bash
cmake --preset linux-release
cmake --build --preset linux-release
ctest --preset linux-release
```

Windows：

```powershell
cmake --preset windows-release
cmake --build --preset windows-release
ctest --preset windows-release
```

Apple Silicon macOS：

```bash
cmake --preset macos-release
cmake --build --preset macos-release
ctest --preset macos-release
```

首次配置会从源码构建 Qt，耗时较长；后续构建会复用 vcpkg 缓存。

## 打包

```bash
cmake --build --preset linux-release
cpack --preset linux-release
```

Windows 和 macOS 分别使用 `windows-release`、`macos-release`。Windows 本地打包需要 CMake 3.27+ 和 Inno Setup 6+（`ISCC` 可用）；GitHub Actions 会自动安装 Inno Setup。默认产物：

- Windows x64：Inno Setup `.exe`
- Linux x64：`.deb`
- macOS arm64：`.dmg`

安装阶段会收集 Qt 插件、SQLite 驱动、QxOrm、ZXing 及其他运行库。GitHub Actions 使用已配置的签名凭据签署 Windows 和 macOS 安装包。

Windows 完整版和 Lite 安装向导提供仪器网络访问选项：专用网络默认允许，公用网络可选；规则仅适用于本版本程序、本地子网和 UDP 10089/TCP 10087。卸载时清理本安装器规则。网线直连及排查见[仪器连接指南](docs/instrument_connect.md)。

## 应用数据

配置和数据库存放在 Qt 的标准用户数据目录：

- Windows：`%LOCALAPPDATA%/Fluor/FluorCalibTool`
- macOS：`~/Library/Application Support/Fluor/FluorCalibTool`
- Linux：`${XDG_DATA_HOME:-~/.local/share}/Fluor/FluorCalibTool`

程序在标准用户数据目录中创建和使用 `config.ini` 与 `database_v2.db`，已有文件不会被覆盖。

内部 SQLite 数据库和二维码、试剂卡的数据包均使用 **V2**，设备采样协议保持 **1**。程序直接打开符合现有 V2 表、字段和约束的数据库，无需迁移。数据库和试剂包中保存的算法编号按现行含义使用，旧编号不会自动换算。使用旧项目或旧试剂包时，请确认当前算法并重新定标。

PC 端仅有 `ItemPo` 和各子实体 PO 一套权威试剂数据结构，界面、校验、仓储和试剂包编解码使用同一组 PO；原 `ItemDocument` 已移除。`ItemEditSession` 管理已保存快照和当前编辑内容。项目、定标、实验及生成页面共享同一编辑会话，但每次离开模块都先校验本模块输入，并处理保存、放弃或继续编辑；成功离开后不遗留未保存修改。输入错误允许继续编辑或放弃，提示具体字段、位置和限制。工具栏保存只执行当前模块校验和保存，不触发退出流程。底层仍以整条试剂为单位事务保存或恢复快照。`ItemRepository` 是数据库唯一写入口，失败保留编辑内容。首页只显示摘要，分页不影响当前文档。

数据库实体在 `src/database/po/` 中各自定义 `.h/.cpp`，字段和 QxOrm 关系注册随实体放置。仓储按指定关系读取配置，曲线的定标点、范围组的区间使用受控关系保存。绑定仅用数值 ID，不再持有 `shared_ptr` 关系图，允许安全深拷贝编辑。拟合系数和断点的 BLOB 只作为持久化适配字段，在仓储边界编解码。删除移出集合的旧行、共享曲线与范围的归属、波形正文按需读取及 ID 发布由仓储统一控制；PO 业务值图直接由编辑会话持有，QxOrm 对象关系只用于归属的一对多读取与保存。

已有实体按 ID 排序；新实体使用文档内唯一负 ID，提交成功才统一替换为正 ID。校准点和区间使用有序值列表，保存重载保持行序。原始扫描属于试剂和样本，一次扫描用于全部检测项目；删除检测项目保留扫描，删除样本或整条试剂才清理相应扫描。

定标页面允许先独立保存拟合曲线或参考范围的组合绑定（草稿配置），不要求两者同时设置。已拟合但声明范围暂不能唯一反算的曲线也可保存草稿，修正范围前禁止反算及导出。未完成的组合不能导出二维码或试剂卡；导出前必须补齐所有检测项目与样本类型组合。

试剂协议容量由 `src/database/calibfit/proto/item_limits.json` 统一生成 C++11 常量和 nanopb options，使用 `python3 tools/generate-item-limits.py --check` 检查。项目和检测项目名称最多 30 个 Unicode 字符，允许 `/`；参考范围标签最多 30 个字符，单位最多 10 个字符，代号与批号沿用 10/20 个 ASCII 字符。在模块退出或保存时检查，提示仅说明超出字符数；UTF-8 后备容量与字符上限配套生成，导出仍检查完整绑定与最终包容量。精简版标曲码或试剂卡仍超出容量时，生成失败并提示实际大小和容量上限。

二维码组的导出文件名将项目名称中的 `/` 替换为 `_`，二维码内容保留原名称。

导出固件建表脚本：

```bash
cmake --build build/linux-debug --target export-firmware-schema
```

该目标从 QxOrm 新建库生成 `mcu/schema_v2.sql`；`SchemaExportTest` 检查导出 SQL 与实际新库结构一致。完整 PC/nanopb 试剂包互操作、资源检查见 `tools/verify-calibfit.sh`。

Windows 日志保存到 `%LOCALAPPDATA%/Fluor/FluorCalibTool/logs/now.log`，
不依赖安装目录的写入权限；日志文件无法打开时不会中止程序。

## 实验转拟合与计算验证

实验页“按溶液序号去拟合”对当前样本类型的所有溶液分组，按所选检测项目的公式反应度计算有效测量的均值。溶液 N 对应拟合表第 N 行；未测量的组不覆盖已有行，浓度列保留原值或留空待填写。目标曲线需重新拟合。拟合页计算验证的浓度校准系数默认 1，仅用于验证：反算结果乘系数，正算输入除以系数，不修改试剂绑定配置、拟合曲线或拟合偏差。

## 数据管理

- **试剂文件（仪器）**沿用 V2 协议和文件名 `FluorReagent`，包含已绑定的拟合点、曲线名称和参考范围名称，保留溶液序号对应的空行。文件不受二维码的 2 KB 限制，不含原始扫描和未绑定的研发配置。
- **标曲二维码**优先使用与试剂文件相同的完整内容。压缩并转为 Base45 后超过 2048 字节时，自动生成旧版 V2 标曲码，并弹窗提示省略上述三项信息。拟合系数、范围区间和绑定关系保持不变。更新后的校准工具和仪器均可读取两种格式，旧码导入时自动为曲线和范围编号。标识码和试剂卡格式不变。
- **试剂项目包（研发）**：`.fprj` 是带独立类型标识的单项目 SQLite V2 文件，包含定标点、原始波形、全部曲线和参考范围；可导出合法的草稿。导入时重新分配本地实体 ID，并沿用重复试剂确认流程。
- **数据库备份**：`.fbak` 是一致性 SQLite 快照，恢复前验证类型、版本、结构及完整性；恢复会事务性替换全部试剂数据，并在用户数据目录的 `recovery/` 自动保存恢复前备份。配置、日志不在数据库备份内。
- 主页仅提供新增、删除、导入和导出试剂项目；仪器试剂文件和二维码通过“文件”菜单导入，生成页仍提供仪器试剂导出入口。

## CI 与签名

**正式发布操作请参照 [GitHub Actions 构建与发布操作指南（以 v4.6.1 为例）](docs/releasing.md)**，其中包含版本修改、Git 提交、main 验证、Tag 推送、六包验收及补打流程。

GitHub Actions 在 Ubuntu 22.04、Windows Server 2022 和 Apple Silicon macOS 上并行构建完整版与 Lite 版（3 个平台 × 2 个版本，共 6 个安装包）。

| 平台 | 完整版 | Lite 版 |
| --- | --- | --- |
| Windows x64 | `FluorCalibTool_V4.6_setup.exe` | `FluorCalibToolLite_V4.6_setup.exe` |
| Linux x64 | `fluorcalibtool_4.6_amd64.deb` | `fluorcalibtoollite_4.6_amd64.deb` |
| macOS arm64 | `FluorCalibTool-4.6-macOS-arm64.dmg` | `FluorCalibToolLite-4.6-macOS-arm64.dmg` |

- 推送与 CMake 项目版本一致、尚未使用的新标签（例如项目版本升为 4.6.1 后推送 `v4.6.1`）触发六个构建任务，将安装包直接上传到同一个 GitHub Release 草稿；确认六个任务均成功、六个安装包齐全后，再手动发布。
- Actions → Build and package → Run workflow：`release_tag` 留空，执行六个构建、测试及打包任务（不上传安装包，避免占用 Actions artifact 配额）。
- 补打已有标签时，从 main 手动运行，填写 `release_tag`，在 `platform` 中选择对应的完整版或 Lite preset；只构建并补传缺失的单个安装包至草稿。旧标签不含 Lite preset 时只能补打原版。
- 定时任务仍只在三个平台预热共享 vcpkg 依赖缓存，不生成安装包；两版按相同平台和 triplet 复用缓存。

可选签名 secrets：

- Windows：`WINDOWS_CERTIFICATE_BASE64`、`WINDOWS_CERTIFICATE_PASSWORD`
- macOS：`APPLE_CERTIFICATE_BASE64`、`APPLE_CERTIFICATE_PASSWORD`、`APPLE_SIGNING_IDENTITY`、`APPLE_ID`、`APPLE_TEAM_ID`、`APPLE_APP_PASSWORD`

凭据缺失不会阻止生成未签名安装包。


## 客户帮助与更新

“帮助”菜单包含离线中英文用户手册（F1）、快速入门、常见问题、导出诊断信息、检查更新和“关于”。用户手册以自包含 HTML 打包进 Qt Resource，使用默认浏览器打开，无需网络。说明见 [docs/customer-help.md](docs/customer-help.md)。

诊断 ZIP 默认仅包含软件版本和通用系统信息；用户明确选择后才附带最多 1 MiB 的当前运行日志。不会包含数据库、配置文件，也不会自动上传。

检查更新读取由发行方提供的公开 HTTPS JSON 清单。私有 GitHub Releases 不能直接供客户检查，因此默认不配置更新 URL。发行前使用 CMake 的 `APP_UPDATE_FEED_URL` 配置公开服务地址；未配置时软件会明确提示。更新提示仅打开发行方下载链接，不静默下载安装程序。

翻译维护：运行 `cmake --build <build-dir> --target update_translations` 调用
`lupdate` 扫描全部 C++/头文件/UI，补全 `resources/res/lan/en_US.ts` 后，运行
`cmake --build <build-dir> --target translations` 通过 `lrelease` 生成 QM。
正常构建自动编译并嵌入英文业务翻译及 `qtbase_zh_CN.qm`，Windows、macOS、Linux
安装包共用该资源，不依赖安装机器的 Qt 翻译目录。vcpkg 的 `qt5-translations`
是必需依赖；使用其他 Qt 安装时须提供匹配版本的翻译包（可用
`QTBASE_ZH_CN_QM` 指定文件路径）。语言以软件设置为准，修改后重启生效；
文件选择统一使用 Qt 对话框，以保持按钮与软件语言一致。


## 原始扫描的14种算法

峰值算法使用 LABExTool V2.0.16.1 的 0 至 13 号原始编号，包含胶体金平均。统一去本底字段原样保留并在界面隐藏，各算法按自身规则处理本底。

`PeakAlgorithms.hpp`提供无Qt的C++11整扫描计算，`VendorFloat.hpp`在不同平台恢复原DLL的中间精度；`SignalAnalyzer`负责U16原始扫描、公式与绘图结果。项目配置选择一种算法用于全部峰，使用全扫描参考定位及公共本底模式0。算法内部的本底照常处理。改变信号定义会让原定标失效，原始扫描与供查阅的定标点保留。

独立浓度拟合的13种模型不属于这14种原始信号算法。波形图采用各算法的填充图案和显示区间，保留本项目青蓝曲线及各峰配色。

### 分段拟合工作区

在拟合页选择分段线性、三次样条或多项式算法时，主图上方显示分段数量、分段点及多项式次数。可直接拖动虚线或选择浓度；始终实时拟合，成功时同步更新主图、系数与偏差。计算验证始终自动沿用最后一次求浓度或求反应度方向，保留输入，拟合成功或校准系数改变后自动更新结果；失败或待拟合时清除输出、不覆盖上次有效曲线，并禁止保存未完成的分段配置。拟合失败时可恢复上次有效拟合，仍保留手动拟合按钮。

图表中心化：分段点直接显示为 X 标签，可拖动虚线或标签，悬停时两者联动高亮，右键添加/删除分段点；精确选择浓度统一在分段点设置中进行；“分段点...”打开非模态批量编辑工具窗。分段配置支持撤销/重做（一次拖动为一步），默认显示配置的线性范围，可通过图表下方的 X 轴滑块和数值输入框调整，重置恢复线性范围，不改变实际拟合域。

每条曲线最多使用 20 个定标点；每种样本类型支持溶液 1–20，实验按溶液序号汇总后对应填入拟合点 1–20。计算验证仍为 100 行，分段数量及仪器试剂协议不变。

系数 Tab 使用可调整宽度的左右布局（公式与系数表格），顶部工具栏横跨整个系数区域，左侧为紧凑可调宽度公式区，右侧表格可视区域随窗口伸缩，所有算法的列宽统一按该列最宽的表头或数值自适应（最小72px），行高固定，不自动填充剩余空间。普通函数采用参数/数值纵向表格，分段函数采用矩阵表格，末列显示每段 R²（只读，保留六位小数；有效点不足或反应度无变化时显示 N/A），尺寸不足时表格内部滚动。复制系数不包含 R²，编辑成功后重新计算。编辑时只高亮可编辑系数，参数名及起始浓度保持只读并使用主题默认文字颜色。系数显示、编辑和复制采用普通十进制数值，采用按有效位数确定小数位数的固定十进制格式，保留 float 往返精度；输入有效科学计数法时自动转换为普通小数，自动拟合和手动系数统一校验模型、校准区间、线性范围及仪器编码容量，成功后同步更新曲线、偏差、R² 和计算验证。分段起始浓度由现有分段配置确定，不在系数表重复编辑。取消不会修改项目；再次拟合仍会重新计算系数。无新增数据模型字段。

全局及分段拟合优度统一显示决定系数 R² = 1 - SSE/SST，直接使用实际值，不取平方根、不截断负值。分段以该段实测反应度均值为基准；少于两个有效点或反应度无变化时显示 N/A。R² 不替代浓度偏差验证。


## 完整版与精简版构建

默认 `FLUORCALIBTOOL_LITE=OFF`，现有 release/debug preset 生成完整版。
精简版使用独立 Release preset（Windows/macOS 同理）：

```bash
cmake --preset linux-release-lite
cmake --build --preset linux-release-lite
ctest --preset linux-release-lite
cpack --preset linux-release-lite
```

精简版生成 `FluorCalibToolLite`，与完整版使用不同的安装标识和用户数据目录；数据库结构及二维码、试剂文件协议一致。需要在两版之间迁移试剂时，通过允许的文件/二维码流程导入，不自动复制或覆盖已有数据库。精简版更新服务独立配置 `APP_LITE_UPDATE_FEED_URL`。若需要完整试剂配置编辑和数据库管理，使用完整版。详见 [精简版变更说明](docs/changes/2026-12-25-lite-edition.md)。
