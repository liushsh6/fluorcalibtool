# FluorCalibTool 客户帮助与售后支持

## 菜单与离线文档

帮助菜单包含：新手引导、用户手册（F1）、快速入门、常见问题、导出诊断信息、检查更新、关于 FluorCalibTool。

用户手册源文件在：

- resources/res/help/zh_CN/index.html
- resources/res/help/en_US/index.html

单文件自包含 HTML（包括 CSS 和搜索脚本），打包到 resources/res.qrc；启动时按用户当前语言导出至标准应用数据目录下的 help/<软件版本>/<语言>/index.html，交给系统默认浏览器打开。快速入门与常见问题以 HTML 锚点跳转，不需要 Qt WebEngine，也无需网络。Qt UI 改动必须继续在 MainWindow.ui 中维护。

修改任何影响用户操作路径的功能时，同步更新两种语言的手册。不要将开发用 README 或发行流程作为客户使用说明。

## 交互式新手引导

软件启动时不会自动弹出新手引导（包括首次启动）；用户可随时从“帮助 → 新手引导”手动启动。引导使用原有业务页面，支持前进、后退、退出、Esc 和用户手册。未选择试剂时不会跳入试剂编辑页面；页面保存或校验拒绝切换时停留在当前步骤。弹出模态对话框或采集禁用窗口期间暂停主窗口遮罩；第一步打开新建试剂对话框时，在对话框内显示填写提示，关闭后恢复原引导步骤。引导不自动创建、修改、采集、拟合、导出或写卡，阅读步骤不代表定标成功。建议使用专门练习项目，不将练习数据用于实际检测。

## 关于

独立 AboutDlg（Qt Designer UI），展示应用图标、应用名称、软件版本和复制版本按钮。版本来自 CMake 生成的 APP_VERSION_STR，不允许手写第二份版本号。版权和技术支持的真实发行主体、邮箱或网址确定后可在 AboutDlg.ui 中补充，不得填写未经确认的联系方式。

## 导出诊断包

从菜单发起时直接选择 ZIP 保存路径，无需选择是否包含日志。输出为用户选定路径的标准 ZIP 格式，包括：

- README.txt：归档内容及分享提醒。
- diagnostics.json：应用名称、软件版本、UTC 时间、操作系统名称、CPU 架构、Qt 版本、日志文件数与字节数。
- logs/now.log 与 logs/yyyyMMdd_hhmmss.log（同秒多次轮转时为 yyyyMMdd_hhmmss_0001.log 等）：自动附带当前和保留的历史日志，合计上限 32 MiB。日志不存在、不可读取或超限时明确报错，不产生不完整的诊断包。

**不收集、不自动上传**数据库、配置、网络凭据、主机名或序列号。日志本身可能含试剂或设备数据，支持人员应要求客户检查并确认可以分享后再接收归档。

## 更新服务

仓库为私有仓库，客户端不能直接匿名读取私有 GitHub Releases。升级检查使用发行方维护的**公开 HTTPS JSON**，默认禁用。当未配置更新源时，菜单说明“当前安装包尚未配置更新服务”，而不是假装没有更新。

**发行时**在 CMake 配置阶段传入：

\`\`\`bash
cmake --preset windows-release -DAPP_UPDATE_FEED_URL=https://downloads.example.org/fluorcalibtool/stable.json
\`\`\`

macOS 和 Linux 换为相应 preset。这里的域名为示例，**不是已部署的更新源**。CI 发布时同样需要注入真实 URL；如果不提供，三个平台均不启用在线检查。不要将私有仓库凭据打包到客户端。

清单示例见 [update-feed-example.json](update-feed-example.json)。必须为所有要交付的平台提供 HTTPS 下载 URL，version 必须为纯数字的点分版本（例如 4.0.3）。应用使用 QVersionNumber 比较版本并在发现新版本时展示说明、询问用户，再通过默认浏览器打开当前平台的下载页面。程序不自动执行下载或安装，不静默修改数据库，也不绕过系统签名检查。

推荐将清单上传到自己的 HTTPS 静态站点或对象存储，手动审核安装包后更新清单。正式安装包的数字签名、公证以及发布前备份是独立的交付要求。

## 验证项目

- Windows/macOS/Linux：F1 手册可离线打开，快速入门、FAQ 锚点可跳转；中文、英文分别显示相应版本。
- 关于窗口版本与安装包版本一致，复制按钮有效。
- 诊断包始终包含运行日志，取消导出不产生文件；当前日志和保留的历史日志均来自 AppLocalDataLocation/logs/，缺失或无法读取时导出失败。
- Windows/macOS/Linux 均能持续写入 now.log；日志达到上限轮转，较旧的历史日志优先清理。
- ZIP 可被系统解压软件解压，内容没有 config.ini、database_v2.db。
- 不配置 URL 时出现明确提示；配置公开 HTTPS 清单后能识别较新、相同和更旧版本，异常 JSON、HTTP 链接及网络故障均报错。
- CTest 中的 HelpSupportTest 校验归档头、版本解析和安全 URL 拒绝逻辑。

注意：仓库层面的 CTest 不代替各平台安装包的手工 GUI 验收，尤其是默认浏览器打开和 macOS 签名行为。
