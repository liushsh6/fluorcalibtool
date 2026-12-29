# 2026-12-29 Windows 安装包自动配置仪器防火墙（V4.6.2）

## 问题

`src/public/network/DeviceServer.cpp` 监听 AnyIPv4 的 UDP 10089（接收发现报文）和 TCP 10087（仪器主动连接）。默认入站阻止或规则绑定另一个版本的 EXE 时可能无法发现/连接仪器。两个版本不能同时占用 TCP 10087。

## 实现

`cmake/Packaging.cmake` 在原有 CPack / Inno Setup 管线加入共享安装任务 [InstrumentFirewallTasks.iss](../../packaging/windows/InstrumentFirewallTasks.iss) 与 [InstrumentFirewall.pas](../../packaging/windows/InstrumentFirewall.pas)。沿用管理员安装权限，通过 Windows Firewall COM API 配置，不调用外部脚本、无需联网或新依赖。

| 设置 | 内容 |
| --- | --- |
| 默认选项 | 专用网络 Private |
| 可选 | 公用网络 Public，仅可信仪器直连时启用 |
| 程序 | 实际 `{app}\bin\FluorCalibTool.exe` 或 `FluorCalibToolLite.exe` |
| 规则 | UDP 10089 + TCP 10087，入站允许 |
| 远程地址 | LocalSubnet |
| Edge traversal | 禁止 |
| 域网络 | 不自动配置；由单位管理员管理 |

规则的固定名称为 `<程序名>.Installer.UDP.10089` 和 `<程序名>.Installer.TCP.10087`。重装/升级移除本安装器旧规则，再按选择创建新规则；全部取消则清理而不创建。卸载同样只清理本版本自己的固定规则。按每版单一安装管理（不支持同一版本在不同目录多份并存）。其他版本、手工规则及显式阻止策略保留，不修改全局防火墙状态、网络配置文件或出站策略。

若移除失败，不新增规则；若创建失败，尝试清理新规则对，记录错误并提示管理员。安装可继续用于离线业务。安装日志默认启用；静默安装时查看日志。卸载排查可为卸载程序指定 `/LOG` 以保留清理日志。Windows 组策略可能覆盖本地规则，安装成功不等于连通性验证成功。

## Windows 验收

在干净的 Windows 11 测试机或快照虚拟机使用新生成的安装包，切勿在正在使用的生产电脑上执行安装卸载回归。以下检查是只读的，可在管理员 PowerShell 运行 [WindowsFirewallInstallerTest.ps1](../../tests/WindowsFirewallInstallerTest.ps1)。

```powershell
# 首次安装后，替换为实际安装路径
.\tests\WindowsFirewallInstallerTest.ps1 -Edition Full -Profiles Private -InstallDir "C:\Program Files\FluorCalibTool"
# 升级/重装后选择 Private 和 Public，再验证
.\tests\WindowsFirewallInstallerTest.ps1 -Edition Full -Profiles PrivatePublic -InstallDir "C:\Program Files\FluorCalibTool"
# 卸载后或安装向导取消两个网络任务后
.\tests\WindowsFirewallInstallerTest.ps1 -Edition Full -Profiles None
```

Lite 使用 `-Edition Lite` 和自己的安装路径。依次验证：

1. 首次安装默认只启用 Private 两条规则，应用能够发现仪器。
2. 重装选择两项，仍只有两条规则，配置文件为 Private + Public；可信直连网络实测 UDP 发现及 TCP 连接。
3. 取消 Public 后重装，Public 不再启用；取消两项后管理规则消失。
4. 使用其他安装目录验证规则路径更新。
5. 同机安装两版（不要同时运行），卸载任一版本后另一版本规则保持。
6. 在单位策略阻止或本地防火墙服务不可用的独立测试环境，检查安装日志/提示，确认不关闭防火墙、不覆盖其他规则。
7. 实际测试非本地子网及未选中的 Public/Domain 网络不会因安装器规则获准访问。

当前未在 Windows 机器上执行上述验收。部署时须完成 Inno Setup 编译、安装、升级及卸载实测。

## 本地验证记录

- 隔离 CMake 配置测试：在临时目录使用模拟 Qt 目标，执行实际 `Packaging.cmake` 的 Windows 分支；两版生成的 CPackConfig 均包含正确的产品宏、额外任务脚本、Pascal 代码、管理员权限和安装日志配置。核对规则端口与 DeviceServer 常量、选项默认值和本地子网限制通过。
- Linux 完整版成功构建，CTest 49/49（28.32 秒）；Lite 成功构建，CTest 49/49（24.34 秒）。
- 上述检查不是 ISCC 编译或 Windows 防火墙规则实测。当前 Ubuntu 环境无 Windows/Inno Setup 编译执行条件，尚未生成新的 Windows 安装包；Windows 只读校验脚本也未在目标系统执行。
