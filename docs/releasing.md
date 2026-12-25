# FluorCalibTool GitHub Actions 构建与发布操作指南

本指南适用于从当前 `main` 发布新版本，以 **4.6 → 4.6.1** 为例。完整版（Full）和精简版（Lite）共享同一份源码和版本号，分别为 Windows x64、Linux x64、macOS arm64 构建，共六个安装包。

**所有 Git 提交、标签创建、推送及 GitHub Release 发布由发布人员手动执行。** 以下命令按步骤执行，不要整篇复制后一次运行。

## 1. 发布流程概览

```mermaid
flowchart TD
    A[修改应用版本号及变更日志] --> B[检查并提交源码到 main]
    B --> C[推送 main 到 GitHub]
    C --> D[Actions 六任务完整测试及打包验证]
    D --> E{全部通过且确认提交 SHA}
    E -- 否 --> F[定位并修复问题]
    F --> B
    E -- 是 --> G[创建并推送新标签 v4.6.1]
    G --> H[Actions 六任务发布构建]
    H --> I[六个安装包上传至同一 Release 草稿]
    I --> J{核对六包及安装验证}
    J -- 否 --> K[补打缺失安装包或修复后使用新版本]
    K --> I
    J -- 是 --> L[手动 Publish release]
```

工作流文件：[`.github/workflows/build-package.yml`](../.github/workflows/build-package.yml)，名称为 **Build and package**。

| 触发方式 | 构建内容 | 安装包去向 |
| --- | --- | --- |
| 推送 main，且修改工作流、CMakePresets 或 vcpkg 相关触发路径 | 三平台 × Full/Lite，完整构建、CTest、打包 | 仅验证，不上传 |
| 手动 Run workflow，`release_tag` 留空 | 三平台 × Full/Lite，完整构建、CTest、打包 | 仅验证，不上传 |
| 推送新的 `v*` 标签 | 三平台 × Full/Lite，主程序构建、AppSmokeTest、打包 | 同一 GitHub Release 草稿 |
| 从 main 手动填写已有 `release_tag` | 选定平台和版本，按原标签源码补打 | 对应 Release 草稿，补传缺失资产 |
| 每周一、周四定时任务 | 三平台依赖缓存预热 | 不编译应用、不打包 |

注意：只修改 `CMakeLists.txt` 中的版本号或普通应用源码后推送 main，不一定自动触发工作流。**正式发布的触发动作是推送新 Tag，而不是单独修改版本号或点击 Run workflow。**

## 2. 发布前检查

在 Ubuntu 终端进入当前工程：

```bash
cd /extend/workspace/qt_pro/fluorcalibtool_liushsh6_github/fluorcalibtool
git branch --show-current
git status --short
git remote -v
git log -1 --oneline
```

应确认：

- 当前分支为 `main`，远端 `origin` 指向 `liushsh6/fluorcalibtool`，而不是原上游仓库。
- Lite 功能、三平台双版本 CMake presets、工作流和文档均已纳入本次待发布修改。
- GitHub 仓库 Actions 已启用，本账号具备 main/Tag 推送及 Release 管理权限，Runner 配额足够。
- 当前工作树可能含未提交修改。检查清楚，不使用 `git reset --hard`、`git clean -fd` 或强制推送。

读取最新远端状态并检查是否落后：

```bash
git fetch origin --tags
git rev-list --left-right --count origin/main...HEAD
git tag --list v4.6.1
git ls-remote --tags origin refs/tags/v4.6.1
```

- `git rev-list` 的第一列是远端领先提交数，应为 0；若大于 0，先妥善保留本地修改并同步、解决冲突后重新测试，不直接覆盖远端。
- 最后两条命令均应没有匹配标签的输出（且执行成功）；如果已有 `v4.6.1`，先核实对应提交和 Release，不重复创建或移动已有标签。
- 旧标签 `v4.6` 应原样保留，即使它没有 Lite 版。

## 3. 将应用版本修改为 4.6.1

### 3.1 修改 CMakeLists.txt（必需）

文件：[`CMakeLists.txt`](../CMakeLists.txt)，项目根目录。

修改前：

```cmake
project(FluorCalibTool VERSION 4.6 LANGUAGES C CXX)
```

修改后：

```cmake
project(FluorCalibTool VERSION 4.6.1 LANGUAGES C CXX)
```

这是本工程应用版本的唯一构建来源。配置时自动生成 `generated/version.hpp`；应用窗口标题、关于对话框、安装包版本和文件名、macOS Bundle 版本均随 `PROJECT_VERSION` 更新。完整版和 Lite 版不需要分别修改版本。

无须手动修改生成的头文件、构建目录、CPackConfig.cmake、二维码协议版本或数据库版本。`vcpkg.json` 的 manifest 版本及第三方依赖也不需要随本次应用版本升级而修改。

### 3.2 更新变更说明

- 在 `CHANGELOG.md` 将本次尚未发布的 2026-12-25 变更记录归入 **V4.6.1**，包含 Lite 版、菜单与界面裁剪、六包流水线等内容。此前已发布的 V4.6 记录保持不变。
- 更新 README 中的安装包文件名示例（或以本指南 4.6.1 清单为准）。
- 保留 [Lite 版变更说明及本地测试记录](changes/2026-12-25-lite-edition.md)。其中 4.6 版本的测试结果及安装包哈希属于历史证据，不能当作 4.6.1 的实际构建结果。

版本改好后检查：

```bash
grep -n '^project(FluorCalibTool VERSION' CMakeLists.txt
git diff --check
git diff --stat
```

第一行应显示版本 `4.6.1`。

## 4. 提交并推送到 GitHub main

本次 v4.6.1 首次发布 Lite 版，需要将功能源码、构建配置、测试及文档一起提交。先浏览未暂存修改：

```bash
git status --short
git diff
```

确认所有待发布的已跟踪修改均属于本次发布后，执行以下暂存命令（这是本次 4.6.1 工作区的示例；以后版本按实际文件选取）：

```bash
git add -u -- .github CHANGELOG.md CMakeLists.txt CMakePresets.json README.md cmake docs packaging resources src tests
git add -- cmake/templates/edition.hpp.in \
    docs/changes/2026-12-25-lite-edition.md \
    packaging/windows/FluorCalibToolLiteExtra.iss \
    tests/EditionUiTest.cpp
```

目前存在未跟踪的 `src/widgets/widget/MainWindow_ui.py`，它不是本次 C++/Qt Widgets Lite 功能修改所需文件，未确认用途前不要纳入发布。不要直接用 `git add .` 将其他临时文件和个人设置一起提交。如有不属于本次发布的已跟踪修改，应先调整暂存范围。

检查暂存区，确认新文件已包含，且未加入生成文件、证书、密码、Token 等：

```bash
git diff --cached --check
git diff --cached --name-status
git diff --cached --stat
git status --short
```

确认无误后：

```bash
git commit -m "发布 v4.6.1：新增 Lite 版及三平台双版本安装包构建"
git push origin main
git rev-parse HEAD
git ls-remote origin refs/heads/main
```

最后两条命令显示的提交 SHA 应相同，记录该 SHA，后续 Actions 验证和版本标签均应对应这次提交。

## 5. GitHub 上先验证六个构建任务（推荐）

1. 打开仓库的 [Actions](https://github.com/liushsh6/fluorcalibtool/actions)，左侧选择 **Build and package**。
2. 如果本次 main 推送已经触发了对应提交 SHA 的工作流（本次修改了 YAML 和 presets，通常会自动触发），直接等待该次运行，不再重复手动触发。
3. 如没有自动触发，点击 **Run workflow**，按下表配置并再次点击运行。

   | 参数 | 值 |
   | --- | --- |
   | Use workflow from | Branch: main |
   | release_tag | 留空 |
   | platform | 保持默认即可，留空 release_tag 时忽略此项 |

4. 检查运行详情对应的 commit SHA 与第 4 节记录一致，等待 `plan` 及下列六个矩阵任务均成功：

   - Build and package (linux-release)
   - Build and package (linux-release-lite)
   - Build and package (windows-release)
   - Build and package (windows-release-lite)
   - Build and package (macos-release)
   - Build and package (macos-release-lite)

5. 每个任务都应依次完成依赖准备、Configure、Build、完整 CTest（Test）、Package、适用签名以及 Verify installer output。检查测试结果和安装包名属于对应版本。

这一轮是完整验证，**不会保存 Actions Artifacts，也不会创建 Release 草稿**，这是工程为避免 Actions 安装包存储配额问题而保留的设计。正式安装包由下一步 Tag 流水线生成。

若任务失败，先定位失败步骤并修复提交，再推送和验证新的 SHA，不要给尚未通过验证的提交打发布标签。

## 6. 创建并推送 v4.6.1 标签（正式触发发布构建）

完成第 5 节后，重新在仓库终端检查：

```bash
git branch --show-current
git status --short
git rev-parse HEAD
git ls-remote origin refs/heads/main
git tag --list v4.6.1
git ls-remote --tags origin refs/tags/v4.6.1
```

应确认：

- main 的本地 HEAD、远端 main 及已通过六个构建任务验证的 SHA 一致，相关修改均已提交。
- `CMakeLists.txt` 中是 4.6.1，且标签 v4.6.1 未被使用。
- 不能给未验证的新提交、含未提交发布变更的工作区或旧 v4.6 提交打标签。

创建带注释的 Git 标签并推送：

```bash
git tag -a v4.6.1 -m "Release v4.6.1"
git rev-parse 'v4.6.1^{commit}'
git push origin refs/tags/v4.6.1
git ls-remote --tags origin 'refs/tags/v4.6.1*'
```

`git rev-parse` 的输出应是之前验证成功的提交。远端查询对附注标签通常返回标签对象及 `refs/tags/v4.6.1^{}` 两行，后者是该提交 SHA。

**推送 v4.6.1 会自动触发 GitHub Actions，不需要再次点击 Run workflow。** 工作流按标签精确检出源码，`Check the release version` 比对标签与 CMake 项目版本；例如项目版本仍是 4.6 时推送 v4.6.1 会失败。

进入 Actions，确认出现分支/标签标记为 `v4.6.1` 的 Build and package 运行记录，并等待全部六个矩阵任务成功。与 main 验证不同，此轮只构建应用主程序并运行 AppSmokeTest、打包、适用签名、公证和上传，以缩短发布耗时。

## 7. 核对 Release 草稿及六个安装包

1. 打开仓库的 [Releases](https://github.com/liushsh6/fluorcalibtool/releases)。
2. 找到标签为 `v4.6.1` 的 **Draft release**；草稿可能在全部任务完成前已经出现，这时不要急于发布。
3. 确认六个构建任务均为成功，且对应 `Upload tagged assets to draft release` 步骤成功。
4. 对照下表核对草稿 Assets 中六个非空安装包，名称不得重复、版本号不得为 4.6 或其他版本。

| 平台 | 完整版（Full） | 精简版（Lite） |
| --- | --- | --- |
| Windows x64 | `FluorCalibTool_V4.6.1_setup.exe` | `FluorCalibToolLite_V4.6.1_setup.exe` |
| Linux x64 | `fluorcalibtool_4.6.1_amd64.deb` | `fluorcalibtoollite_4.6.1_amd64.deb` |
| macOS arm64 | `FluorCalibTool-4.6.1-macOS-arm64.dmg` | `FluorCalibToolLite-4.6.1-macOS-arm64.dmg` |

### 7.1 发布前验收

建议从实际草稿下载六包，在相应操作系统上安装并检查：

- [ ] 六个文件均对应 v4.6.1，应用关于菜单显示 4.6.1。
- [ ] 同一平台 Full 与 Lite 可以分别启动，安装路径和用户数据目录互不覆盖。
- [ ] Full 保留文件菜单、项目和调试页等原功能；Lite 隐藏相应界面，并能导入仪器试剂二维码、完成实验、拟合、生成流程。
- [ ] 如分发政策要求签名，确认 Windows 安装包签名、macOS 签名和公证有效；没有配置相应 secrets 时，工作流可能成功生成未签名包，不能视为已完成签名。
- [ ] 记录实际发布文件名、SHA-256、测试环境及验收结果。不要使用 4.6 的历史哈希替代。

如果已安装 GitHub CLI 并完成登录，可从终端只读查看和下载草稿资产进行校验（可选）：

```bash
gh release view v4.6.1 --repo liushsh6/fluorcalibtool --json tagName,isDraft,assets,url
mkdir -p /tmp/fluorcalibtool-v4.6.1-check
gh release download v4.6.1 --repo liushsh6/fluorcalibtool --dir /tmp/fluorcalibtool-v4.6.1-check
sha256sum /tmp/fluorcalibtool-v4.6.1-check/*
```

使用空的下载目录，避免混入此前下载的文件。必须有查看当前私有仓库草稿的权限。

### 7.2 正式发布

在草稿的编辑页面：

1. Release title 填写 `FluorCalibTool v4.6.1`。
2. 填写发行说明，可从 CHANGELOG 提取本版内容，例如：

   ```markdown
   ## v4.6.1

   - 新增 FluorCalibTool Lite 精简版，保留二维码导入、实验、拟合和生成等主要流程。
   - 完整版与 Lite 版采用独立应用和安装标识。
   - 发布 Windows x64、Linux x64 和 macOS arm64 的双版本安装包，共六个。
   ```

3. 根据本次发布性质选择正式版或 Pre-release。正式稳定版不勾选 Pre-release。
4. 完成第 7.1 节验收后，点击 **Publish release**。
5. 刷新 Release 页面，确认不再是 Draft、标签正确、六个 Assets 仍完整且可下载。

注意：GitHub Release 是否公开取决于仓库访问权限；私有仓库的安装包不会因发布 Release 而自动向公众开放。应用的在线更新清单与 Release 是不同机制，两个版本的更新服务分别使用 `APP_UPDATE_FEED_URL`、`APP_LITE_UPDATE_FEED_URL`；需要在线更新时应另行维护正确的版本和下载地址。

## 8. 流水线失败及单独补打安装包

### 8.1 常见情况

| 现象 | 处理方法 |
| --- | --- |
| 推送 main 后没有 Action | 检查触发路径；普通应用修改可在 main 上手动 Run workflow，release_tag 留空 |
| 推送 Tag 后没有 Action | 检查标签是否已推到正确远端、名称是否为 v4.6.1、标签提交是否包含新 YAML、Actions 是否启用 |
| Check the release version 失败 | 检查标签与标签源码的 CMake 项目版本是否一致，不移动已推送标签 |
| Configure 失败 | 检查 vcpkg 日志、缓存和 Runner 环境 |
| 测试或签名失败 | 检查具体失败步骤；如果是临时环境问题，可重跑失败任务，必须等待通过后再发布 |
| 任务排队或没有执行步骤 | 查看 Actions 任务摘要，检查 Runner 配额、Billing & plans、组织/仓库策略 |
| 草稿缺少一包或几包 | 保持 Draft 状态，按第 8.2 节选择缺失的对应版本补打 |
| 已正式发布后发现源码问题 | 修复并使用新的版本号和 Tag（如 v4.6.2），不要重打或强制覆盖 v4.6.1 |

### 8.2 使用补打入口（只补一个已有标签的安装包）

例如 v4.6.1 草稿中缺少 Windows Lite 安装包：

1. 先确认原标签流水线已经结束，草稿仍未正式发布，且包含补打入口的工作流已推送至 main。
2. 在 **Actions → Build and package → Run workflow** 中选择 **main**，设置：

   | 参数 | 值 |
   | --- | --- |
   | release_tag | v4.6.1 |
   | platform | windows-release-lite |

3. 点击 Run workflow。此次只有 `plan` 和选定的一个构建任务，检查 `Check out the original release commit` 显示的是原标签提交，而非当前 main 的新代码。
4. 检查 AppSmokeTest、Package、Verify installer output、Add missing installer to draft release 成功后回到草稿，重新核对六包。

可选的 platform：

| 平台 | 完整版 | Lite 版 |
| --- | --- | --- |
| Linux | linux-release | linux-release-lite |
| Windows | windows-release | windows-release-lite |
| macOS | macos-release | macos-release-lite |

补打会保存原 Tag 和其他资产；如果不存在草稿，会尝试创建草稿。补打不覆盖已有同名资产，也不会自动发布。检测到 Tag 被修改、版本已正式发布或选择了原标签不存在的 Lite preset 时会失败。若需要修改源代码才能编译成功，不能借补打入口把修改后的程序加入同一历史版本，应使用新的版本号和标签。直接重新运行旧标签任务会使用该次运行对应的旧工作流。

## 9. 依赖缓存及签名说明

- `vcpkg.json` 的应用版本字段不参与 manifest 依赖哈希；应用升级时不要为了改版本而修改 baseline、dependencies、overrides 或 ports，除非确实要升级第三方库。工作流还会将 CMakePresets、PrepareVcpkg、ports、triplets 纳入缓存键。
- 两版使用同一个平台的 vcpkg triplet 和缓存键，仅 Full 任务保存缓存，避免重复写入。定时任务仅预热三个 Full 配置；新标签可恢复 main 的缓存，但不能直接读取旧 Tag 作用域缓存。
- 第一次预热或 ABI 与缓存不一致时可能需要重新构建 Qt；检查 Restore vcpkg binaries 的缓存命中状态以及 Configure 中的 restored package 提示；sccache 统计的则是编译器缓存。
- Windows 签名由 `WINDOWS_CERTIFICATE_BASE64`、`WINDOWS_CERTIFICATE_PASSWORD` 控制；macOS 签名/公证使用 `APPLE_CERTIFICATE_BASE64`、`APPLE_CERTIFICATE_PASSWORD`、`APPLE_SIGNING_IDENTITY`、`APPLE_ID`、`APPLE_TEAM_ID`、`APPLE_APP_PASSWORD`。凭据应只放在 GitHub Actions Secrets，不提交源码。凭据未配置时可能生成未签名包。
- macOS 本地打包可运行 VS Code 的 Release 流水线，或在已准备依赖的 Mac 使用 `cmake --preset macos-release && cmake --build --preset macos-release && ctest --preset macos-release && cpack --preset macos-release`；Lite 将 preset 替换为 `macos-release-lite`。本地 macOS 打包使用 ad hoc 签名，并不等同于正式 Developer ID 签名与公证。

## 10. 发布确认清单

- [ ] 修改 CMake 应用版本与本版 CHANGELOG。
- [ ] 审查、提交、推送 main，并记录提交 SHA。
- [ ] main 上三平台 Full/Lite 六项完整构建和测试通过。
- [ ] 创建并推送与应用版本匹配且未使用的新标签。
- [ ] Tag 对应的六项发布构建全部成功。
- [ ] Release 草稿含六个正确版本的安装包，完成安装与验收检查。
- [ ] 填写发行说明，手动 Publish release 并复核资产。

以后发布只需替换本文的版本示例，不改变上述触发逻辑。**本指南编写时，当前代码版本仍为 4.6，v4.6.1 是待发布示例，并非已经发布版本。**
