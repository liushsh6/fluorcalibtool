# 2026-12-22 详细标曲二维码兼容（V4.6）

## 变更来源与目的

- 源工程：`fluorcalibtool_github/fluorcalibtool`。
- 源提交：`7180cbf2f285e27599f5ccd8128874319c1e7c5e`（特性：完成详细二维码兼容）。
- 目标工程：`fluorcalibtool_liushsh6_github/fluorcalibtool`。

旧版 V2 标曲二维码和仪器试剂文件仅保存拟合系数、参考范围及组合绑定等信息，不包含拟合点和曲线、参考范围名称。新版需要在不改变旧版精简码和试剂卡格式的前提下，尽可能保留已绑定的定标详情。

## 修改内容

| 模块 | 文件 | 修改说明 |
| --- | --- | --- |
| 协议 | [package.proto](../../src/database/calibfit/proto/package.proto) | 在 V2 `ItemPackage` 中新增可选字段 `details = 5`，包含曲线名称、拟合点和参考范围名称；以 `empty` 标记区分空白溶液行和有效的 (0, 0) 点。 |
| 数据映射 | [ItemProtoMapper.cpp](../../src/database/codec/ItemProtoMapper.cpp) | 按已绑定曲线库、范围库顺序保存详情；导入时校验详情与库的数量、拟合点数量及空行内容。旧包未包含详情时，自动生成“导入曲线 N”“导入范围 N”名称。 |
| 编解码 | [ItemPackageCodec.cpp](../../src/database/codec/ItemPackageCodec.cpp)、[ItemPackageCodec.h](../../src/database/codec/ItemPackageCodec.h) | 区分标曲二维码与试剂文件接口。当完整二维码 Base45 内容超过 2048 字节或完整原始消息超出协议容量时，清除可选详情并尝试生成旧格式标曲码；精简码仍超限则报错。试剂文件上限为 1 MiB，同时受原始协议容量限制；试剂卡编码主动去除详情。 |
| 界面 | [CardPageWgt.cpp](../../src/widgets/page/CardPageWgt.cpp)、[CardPageWgt.h](../../src/widgets/page/CardPageWgt.h)、[HomePageWgt.cpp](../../src/widgets/page/HomePageWgt.cpp) | 在生成或导出精简标曲码时弹出提示，告知省略内容及完整试剂文件导出途径；试剂文件导出和导入使用独立编解码接口，读取时限制文件大小。 |
| MCU 及生成工具 | [package.options](../../src/database/calibfit/proto/package.options)、[generate-item-limits.py](../../tools/generate-item-limits.py) | nanopb 对 `details` 使用 `FT_IGNORE`，保持固定内存布局，生成工具同步生成该选项。 |
| 版本、文档与翻译 | [CMakeLists.txt](../../CMakeLists.txt)、[README.md](../../README.md)、[en_US.ts](../../resources/res/lan/en_US.ts) | 版本由 4.5.1 更新为 4.6，补充完整/精简码行为说明及英文提示。 |

完整与精简标曲码均保留拟合系数、范围区间和绑定关系。完整试剂文件保留已绑定的拟合点、曲线名称和参考范围名称，不包含原始扫描或未绑定的研发配置；标识码及试剂卡内容不变。

## 回归测试

源提交同步的测试文件包括 [ItemPackageTest.cpp](../../tests/ItemPackageTest.cpp)、[ItemValidationTest.cpp](../../tests/ItemValidationTest.cpp) 和 [MeasDocumentUiTest.cpp](../../tests/MeasDocumentUiTest.cpp)，覆盖完整/旧版数据映射、Base45 容量边界、精简码与旧版字节一致性、非法详情拒绝、名称及空行保留、界面超限提示和文件导出导入。

本次在 Ubuntu 目标工程进行了以下验证：

- 源提交涉及的 15 个文件与目标工作树逐文件比较，内容全部一致；未重复应用补丁。原有 `.vscode/launch.json` 修改未动。
- `git diff --check`：通过。
- `python3 tools/generate-item-limits.py --check`：通过，生成文件为最新。
- `ninja -C build/linux-release -n`：无待构建任务（已有 Release 构建产物）。
- 在隔离的临时用户目录、Qt 离屏环境运行 `ctest --test-dir build/linux-release -R '^(ItemPackageTest|ItemValidationTest|MeasDocumentUiTest)$' --output-on-failure`：3 项全部通过（0 项失败）。

本次未重新完整构建，也未进行实际仪器、MCU 硬件、Windows/macOS 及全量测试验证。

## 手工验证建议

1. 创建包含多个拟合点（含空白溶液行和有效零值点）的试剂，设置曲线和参考范围名称，完成所有必要绑定。
2. 生成容量允许的完整标曲码，导入后检查拟合点、空行、名称、系数、范围和绑定关系。
3. 使用较大试剂数据生成标曲码，确认超过容量时显示精简提示；导入精简码，确认名称自动编号且拟合数据仍可使用。
4. 导出同一试剂的 `FluorReagent` 文件，导入后确认详情完整，二维码的 2 KB 上限不影响该文件。
5. 使用目标仪器与旧版 V2 数据、标识码及试剂卡分别联调，确认设备端兼容性。
