# 2026-12-29 旧版试剂包导入名称国际化（V4.6.2）

## 问题与修复

旧版 V2 标曲二维码、超容量回退后的精简标曲码及试剂卡不含可选定标详情。原实现通过固定中文字符串生成曲线与参考范围名称，英文界面导入后仍显示中文。

在 [ItemProtoMapper.cpp](../../src/database/codec/ItemProtoMapper.cpp) 的缺失定标详情分支改用 `QCoreApplication::translate`，并在 [en_US.ts](../../resources/res/lan/en_US.ts) 补充翻译。

| 内容 | 中文 | 英文 |
| --- | --- | --- |
| 默认曲线名称 | 导入曲线 1 | Imported Curve 1 |
| 默认参考范围名称 | 导入范围 1 | Imported Range 1 |

编号仍按各库顺序从 1 开始。含完整定标详情的二维码及试剂文件保留原名称，不翻译用户输入。已导入并保存的名称属于业务数据，不随切换软件语言自动改名。不修改数据库结构、二维码/试剂卡协议及拟合计算。

## 回归测试

[TranslationTest.cpp](../../tests/TranslationTest.cpp) 加载实际编译的中英文翻译资源，并故意将系统 Locale 设为相反语言；构造包含两条曲线、两个参考范围的 V2 试剂包，检查旧码、旧试剂文件、试剂卡的默认名称，以及完整二维码、完整试剂文件的原名称保留。通过 `TranslationChineseTest` 和 `TranslationEnglishTest` 执行。


本地 Linux Release 与 Lite Release 均成功构建，并分别运行完整 CTest：

| 构建版本 | CTest 结果 |
| --- | --- |
| linux-release | 49/49 通过（33.39 秒） |
| linux-release-lite | 49/49 通过（25.73 秒） |

两版的中英文导入测试均通过，翻译资源各生成 851 条已完成翻译。未重新生成安装包，未执行 Windows、macOS 构建或实机测试。
