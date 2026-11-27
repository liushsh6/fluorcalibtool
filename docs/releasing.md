# 发布 FluorCalibTool

## 版本与依赖

- 应用版本由 `CMakeLists.txt` 中的 `project(... VERSION ...)` 决定；同时将 `vcpkg.json` 顶层 `version-semver` 改成同一应用版本。
- **不要更改** `builtin-baseline`、`dependencies`、`overrides` 或 `vcpkg/ports` 中的第三方库版本，除非确实需要升级依赖。
- vcpkg 缓存键排除了应用自身版本字段，因此仅更新应用版本不会让依赖缓存失效。

## 第一次准备缓存

应用源码、资源、测试、打包文件或构建依赖更新推送到默认分支 `main` 后，`Build and package` 会自动运行三个平台的构建、测试和打包，并将 vcpkg 二进制缓存保存到默认分支作用域。

注意：**GitHub Actions 不能直接在新标签读取旧的 `v4.0` 标签作用域缓存。** 因此第一次 `main` 预热可能需要重新编译一次 Qt；此后标签可以恢复 `main` 分支缓存。

工作流每周一、周四在默认分支运行缓存保活：仅配置和恢复 vcpkg 依赖，不执行应用编译、测试和打包。GitHub 计划任务可能延迟；建议将仓库 `Settings → Actions → General → Cache settings` 中的缓存保留期限调整为 30 天或更长（根据账户权限和套餐可用性）。

## 手动检查与发布（以 v4.0.1 为例）

1. 在 GitHub `Actions → Build and package` 查看 `main` 的构建结果；确认 Linux、Windows 和 macOS 三项均成功。也可以点击 `Run workflow` 选择 `main` 手动完整验证。
2. 同步 `main`，确保本地和远程都包含已验证的版本提交：

   ```bash
   git switch main
   git pull --ff-only origin main
   ```

3. 创建并推送**新**的版本标签（不要复用现有 `v4.0`）：

   ```bash
   git tag -a v4.0.1 -m "Release v4.0.1"
   git push origin v4.0.1
   ```

4. 打开 `Actions → Build and package`，等待该标签的 Linux、Windows、macOS 三个任务全部成功。标签构建自动将 `.deb`、Windows 安装 `.exe` 和 macOS `.dmg` 上传到 **Draft release**。
5. 打开 `Releases → Drafts`，核对三个安装包及版本号后，由你自己点击 **Publish release**。如果任一平台失败，不要发布草稿，先修复问题。

## 以后发布 v4.0.2 等版本

先修改 `CMakeLists.txt` 和 `vcpkg.json` 中的**应用版本号**，提交并推送至 `main`；在 `Actions` 中手动执行 `Build and package` 验证三平台；通过后再创建相应 `v4.0.2` 标签并推送，最后在 GitHub 网页发布 Draft release。

## 缓存与构建结果说明

- 如果工作流显示失败且任务没有任何执行步骤，先查看任务摘要中的注释。遇到付款失败或支出上限提示时，在 GitHub 的 `Billing & plans` 处理后重新运行工作流。
- macOS 本地打包可运行 VS Code 的 `Pipeline(Release)`，也可在已准备依赖的 Mac 上运行 `cmake --preset macos-release && cmake --build --preset macos-release && ctest --preset macos-release && cpack --preset macos-release`。测试失败会阻止生成安装包，首个失败步骤会显示具体错误。
- `Configure` 中的 `Restored N package(s)` 表示 vcpkg 恢复二进制包，不等于是否命中 Actions 缓存；同时查看 `Restore vcpkg binaries` 的 `Cache restored from key`。
- `sccache --show-stats` 统计的是应用编译器调用结果，和 vcpkg 的包级二进制缓存不同。
- 默认分支定期预热会触及 GitHub Actions 缓存，降低 7 天默认过期风险，但被仓库配额淘汰或依赖 ABI 改变时仍需重新构建。
- 手动运行工作流只验证打包，不生成 Actions Artifacts；正式安装包通过版本标签上传至 GitHub Release，避免 Actions Artifact 配额耗尽导致失败。
- 本地 macOS 打包会对 `.app` 进行临时签名（ad hoc）并校验资源完整性。可通过 Actions secrets 配置 Developer ID 签名和 Apple 公证。Windows 安装程序在没有签名凭据时以未签名版本生成。
