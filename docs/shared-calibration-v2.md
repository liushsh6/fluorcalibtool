# 共享拟合曲线 V2（不兼容）

## 设计与操作

* 「拟合」页面不再按「项目 × 样本类型」创建拟合，而是管理所属试剂条的独立曲线库。每条曲线保存拟合算法、系数、线性范围和 PC 端拟合点。
* 「项目」页面的「配置拟合绑定」打开矩阵，每个子项目 × 样本类型选择已存在的曲线，设置独立的参考范围和浓度倍率。未绑定是显式状态，不生成隐式默认拟合。
* 各组合的浓度换算约定为：`result = inverse(response, curve) * dilutionFactor`。倍率默认为 `1.0`。非 1 倍率仅保存在绑定中，不生成新的系数。
* 新组合的参考范围从子项目默认参考范围复制，用户在矩阵中独立修改。每组参考范围必须且只能选择一个正常范围。
* 曲线被任何组合引用时不能直接删除。删除子项目或样本类型时删除对应绑定；仍被其他组合使用的曲线不删除。

## 数据库

PC 端使用新的 `database_shared_v2.db`，不对旧 `database.db` 做静默迁移。旧数据库需自行备份；新库启动时没有旧项目数据。此方案不兼容旧版数据库格式。

主要表：
* `d_fitting`：`item_id`、`name`、`calib_method`、`line_min`、`line_max`、`calib_para`，其 `d_fitt_point` 仅供 PC 编辑、回归验证。
* `d_calibration_binding`：`item_id`、`sub_item_id`、`samp_type_id`、`fitting_id`、`dilution_factor`。
* `t_range`：`binding_id` 对应每个组合的独立范围；`sub_item_id` 对应 PC 默认范围模板。

## 设备协议

* QR、卡片统一使用帧 **V2**。旧版（V1）不在该分支的解码器中支持。
* Protobuf `ItemPackage` 中新增 `bindings`；`fittings` 只传实际被引用的独立曲线，不传拟合原始点，也不发送曲线名称。导入到 PC 后生成可编辑的占位名称。
* `Binding` 使用 `subItemIndex`、`sampTypeIndex`、`fittingIndex`（从 0 开始）引用数组，独立存储参考范围、非默认浓度倍率。默认倍率 1.0 不发送，解码时补为 1.0。
* `Item.subItems` 不再包含运行时参考范围；所有参考范围属于绑定。二维码与写卡在序列化前调用统一校验：覆盖所有组合、拒绝重复/悬空绑定、无效曲线、缺失正常范围或非法倍率。
* **必须同步修改设备固件**：设备需要解析 `bindings`，按索引选曲线、应用倍率和对应样本的参考范围。仅升级 PC 软件，设备不能正确使用 V2 数据。

## 限制和交付验收

* 本次更改不对旧项目、旧数据库或旧二维码做迁移。
* 现有 `FluorReagent` 文件导出仍复用二维码内容，因此其导入只能还原设备运行所需的曲线系数与绑定，**不能还原二维码未传输的原始拟合点**。要把它作为 PC 完整备份文件，需另外定义包含拟合点和未绑定曲线的归档格式。
* 旧的 UI/编码测试需适配 V2 语义；新增 `SharedCalibrationTest` 覆盖 5 项目 × 2 样本共享一条曲线、独立范围、倍率、QR/卡片回环以及未绑定拒绝。
* 待执行完整桌面 CMake 编译与回归，特别关注 QxOrm 递归持久化、数据库触发器、Nanopb 最大静态容量、峰值公式及真实二维码扫描容量。

建议本地验收：

```bash
cmake --preset linux-debug
cmake --build --preset linux-debug
ctest --preset linux-debug --output-on-failure
tools/verify-calibfit.sh
```

编译测试需已配置原项目的 vcpkg / Qt 5 / Protobuf / QxOrm / nanopb 环境。
