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
  app/          应用入口和主窗口
  database/     数据库、数据对象和定标算法
  middle/       模型、委托和服务
  public/       公共组件、设备通信和配置
    utils/
      base45/   随应用 target 编译的 base45 C 源码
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

安装阶段会收集 Qt 插件、SQLite 驱动、QxOrm、ZXing 及其他运行库。无签名凭据时 Windows/macOS 文件名带 `unsigned`。

## 应用数据

配置和数据库存放在 Qt 的标准用户数据目录：

- Windows：`%LOCALAPPDATA%/Fluor/FluorCalibTool`
- macOS：`~/Library/Application Support/Fluor/FluorCalibTool`
- Linux：`${XDG_DATA_HOME:-~/.local/share}/Fluor/FluorCalibTool`

程序在标准用户数据目录中创建和使用 `config.ini` 与 `database_v2.db`，已有文件不会被覆盖。

未发布的 V2 数据库结构已直接调整：移除 `sort_order` 列，相关数据按 ID 升序排序。数据库版本和文件名仍为 V2，不提供旧结构自动迁移。如果本机已生成更改前的 `database_v2.db`，请先备份并根据需要重新创建。

定标页面允许先独立保存拟合曲线或参考范围的组合绑定（草稿配置），不要求两者同时设置。未完成的组合不能导出二维码或试剂卡；导出前必须补齐所有检测项目与样本类型组合。

Windows 日志保存到 `%LOCALAPPDATA%/Fluor/FluorCalibTool/logs/now.log`，
不依赖安装目录的写入权限；日志文件无法打开时不会中止程序。

## CI 与签名

GitHub Actions 在 Ubuntu 22.04、Windows Server 2022 和 Apple Silicon macOS 上构建、测试并打包。标签 `v*` 会发布安装包到 GitHub Release。

可选签名 secrets：

- Windows：`WINDOWS_CERTIFICATE_BASE64`、`WINDOWS_CERTIFICATE_PASSWORD`
- macOS：`APPLE_CERTIFICATE_BASE64`、`APPLE_CERTIFICATE_PASSWORD`、`APPLE_SIGNING_IDENTITY`、`APPLE_ID`、`APPLE_TEAM_ID`、`APPLE_APP_PASSWORD`

凭据缺失不会阻止生成未签名安装包。
