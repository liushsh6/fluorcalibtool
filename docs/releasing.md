# 发布 FluorCalibTool

## 版本与依赖

- 发布时在 `CMakeLists.txt` 的 `project(... VERSION ...)` 中更新应用版本。
- **不要更改** `builtin-baseline`、`dependencies`、`overrides` 或 `vcpkg/ports` 中的第三方库版本，除非确实需要升级依赖。
- vcpkg 缓存键排除了应用自身版本字段，因此仅更新应用版本不会让依赖缓存失效。

## 第一次准备缓存

构建依赖配置推送到默认分支 `main` 后，`Build and package` 会运行三个平台的构建、测试和打包，并将 vcpkg 二进制缓存保存到默认分支作用域。普通应用提交可以在 `Actions` 中按需手动验证。

注意：**GitHub Actions 不能直接在新标签读取旧的 `v4.0` 标签作用域缓存。** 因此第一次 `main` 预热可能需要重新编译一次 Qt；此后标签可以恢复 `main` 分支缓存。

工作流每周一、周四在默认分支运行缓存保活：仅配置和恢复 vcpkg 依赖，不执行应用编译、测试和打包。GitHub 计划任务可能延迟；建议将仓库 `Settings → Actions → General → Cache settings` 中的缓存保留期限调整为 30 天或更长（根据账户权限和套餐可用性）。

## 手动检查与发布（以 v4.5 为例）

1. 同步 `main`，确认版本提交已推送。需要完整验证时，可以在 GitHub `Actions → Build and package` 中点击 `Run workflow` 并选择 `main`。

   ```bash
   git switch main
   git pull --ff-only origin main
   ```

2. 创建并推送与应用版本相符的**新**标签：

   ```bash
   git tag -a v4.5 -m "Release v4.5"
   git push origin v4.5
   ```

3. 打开 `Actions → Build and package`，等待该标签的 Linux、Windows、macOS 三个任务全部成功。标签构建复用预编译 vcpkg 库，只编译主程序并运行启动冒烟测试，再将 `.deb`、Windows 安装 `.exe` 和 macOS `.dmg` 上传到 **Draft release**。
4. 打开 `Releases → Drafts`，核对三个安装包及版本号后点击 **Publish release**。

## 以后发布版本

修改应用版本号并推送至 `main`，再推送相应标签触发打包，核对安装包后发布草稿。只有在需要完整测试时才手动运行 `main` 构建。

## 缓存与构建结果说明

- 如果工作流显示失败且任务没有任何执行步骤，先查看任务摘要中的注释。遇到付款失败或支出上限提示时，在 GitHub 的 `Billing & plans` 处理后重新运行工作流。
- macOS 本地打包可运行 VS Code 的 `Pipeline(Release)`，也可在已准备依赖的 Mac 上运行 `cmake --preset macos-release && cmake --build --preset macos-release && ctest --preset macos-release && cpack --preset macos-release`。测试失败会阻止生成安装包，首个失败步骤会显示具体错误。
- `Configure` 中的 `Restored N package(s)` 表示 vcpkg 恢复二进制包，不等于是否命中 Actions 缓存；同时查看 `Restore vcpkg binaries` 的 `Cache restored from key`。
- `sccache --show-stats` 统计的是应用编译器调用结果，和 vcpkg 的包级二进制缓存不同。
- 默认分支的定期运行会刷新缓存访问时间。标签构建在缺少兼容二进制缓存时直接失败。缓存被淘汰或依赖 ABI 变化后，需要先在 `main` 上准备兼容缓存。如果 ABI 已变化而缓存键仍然命中，需要先移除该平台的旧缓存，再手动运行 `main`，使新二进制包能够保存。
- 手动运行工作流只验证打包，不生成 Actions Artifacts；正式安装包通过版本标签上传至 GitHub Release，避免 Actions Artifact 配额耗尽导致失败。
- 本地 macOS 打包会对 `.app` 进行临时签名（ad hoc）并校验资源完整性。可通过 Actions secrets 配置 Developer ID 签名和 Apple 公证。Windows 安装程序在没有签名凭据时以未签名版本生成。
