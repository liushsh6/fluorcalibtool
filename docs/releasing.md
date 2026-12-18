# 发布 FluorCalibTool

## 版本与依赖

- 发布时在 `CMakeLists.txt` 的 `project(... VERSION ...)` 中更新应用版本。
- **不要更改** `builtin-baseline`、`dependencies`、`overrides` 或 `vcpkg/ports` 中的第三方库版本，除非确实需要升级依赖。
- vcpkg 缓存键排除了应用自身版本字段，因此仅更新应用版本不会让依赖缓存失效。

## 第一次准备缓存

构建依赖配置推送到默认分支 `main` 后，`Build and package` 会运行三个平台的构建、测试和打包，并将 vcpkg 二进制缓存保存到默认分支作用域。普通应用提交可以在 `Actions` 中按需手动验证。

注意：**GitHub Actions 不能直接在新标签读取旧的 `v4.0` 标签作用域缓存。** 因此第一次 `main` 预热可能需要重新编译一次 Qt；此后标签可以恢复 `main` 分支缓存。

工作流每周一、周四在默认分支运行缓存保活：仅配置和恢复 vcpkg 依赖，不执行应用编译、测试和打包。GitHub 计划任务可能延迟；建议将仓库 `Settings → Actions → General → Cache settings` 中的缓存保留期限调整为 30 天或更长（根据账户权限和套餐可用性）。

## 手动检查与发布（以 v4.5.1 为例）

1. 同步 `main`，确认版本提交已推送。需要完整验证时，在 GitHub `Actions → Build and package` 中点击 `Run workflow`，选择 `main` 并留空 `release_tag`。此时三个平台都会运行，忽略 `platform` 选项。

   ```bash
   git switch main
   git pull --ff-only origin main
   ```

2. 创建并推送与应用版本相符的**新**标签：

   ```bash
   git tag -a v4.5.1 -m "Release v4.5.1"
   git push origin v4.5.1
   ```

3. 打开 `Actions → Build and package`，等待该标签的 Linux、Windows、macOS 三个任务全部成功。发布时优先复用缓存，缺失的依赖由 vcpkg 补建。应用只编译主程序并运行启动冒烟测试，再将 `.deb`、Windows 安装 `.exe` 和 macOS `.dmg` 上传到 **Draft release**。
4. 打开 `Releases → Drafts`，核对三个安装包及版本号后点击 **Publish release**。

## 已有标签缺少某个平台的安装包

例如 `v4.5.1` 缺少 Windows 安装包，保留原标签和已上传的资产。

1. 确认包含补包入口的工作流已推送至 `main`。在 `Actions → Build and package → Run workflow` 中选择 **main**，填写 `release_tag` 为 `v4.5.1`，选择 `platform` 为 `windows-release`。其他平台可选 `linux-release` 或 `macos-release`。
2. 检查 `Check out the original release commit` 显示的提交。工作流使用 `main` 的构建步骤，检出原标签源码，要求该提交在 `main` 历史中且版本匹配。直接重跑旧标签的失败记录仍然使用旧工作流。
3. 启动测试和打包成功后，在 `Releases` 中查看对应草稿。若没有草稿，工作流会创建草稿。已有同名文件、标签在构建期间变化或版本已正式发布时，上传会停止。补包不会自动发布。

## 以后发布版本

修改应用版本号并推送至 `main`，再推送相应标签触发打包，核对安装包后发布草稿。只有在需要完整测试时才手动运行 `main` 构建。

## 缓存与构建结果说明

- 如果工作流显示失败且任务没有任何执行步骤，先查看任务摘要中的注释。遇到付款失败或支出上限提示时，在 GitHub 的 `Billing & plans` 处理后重新运行工作流。
- macOS 本地打包可运行 VS Code 的 `Pipeline(Release)`，也可在已准备依赖的 Mac 上运行 `cmake --preset macos-release && cmake --build --preset macos-release && ctest --preset macos-release && cpack --preset macos-release`。测试失败会阻止生成安装包，首个失败步骤会显示具体错误。
- `Configure` 中的 `Restored N package(s)` 表示 vcpkg 恢复二进制包，不等于是否命中 Actions 缓存；同时查看 `Restore vcpkg binaries` 的 `Cache restored from key`。
- `sccache --show-stats` 统计的是应用编译器调用结果，和 vcpkg 的包级二进制缓存不同。
- 即使 Actions 成功恢复缓存，vcpkg 仍可能因编译器或工具版本变化找不到匹配的包。新工作流会补建缺失的依赖。旧标签若使用 `--only-binarycaching`，应从 `main` 使用上述补包入口。只有同一平台反复补建且命中旧缓存键时，才考虑清理该平台的旧缓存并手动运行一次常规 `main` 验证。
- 留空 `release_tag` 的手动运行只验证打包。正式安装包直接上传到 GitHub Release 草稿，不生成 Actions Artifacts。
- 本地 macOS 打包会对 `.app` 进行临时签名（ad hoc）并校验资源完整性。可通过 Actions secrets 配置 Developer ID 签名和 Apple 公证。Windows 安装程序在没有签名凭据时以未签名版本生成。
