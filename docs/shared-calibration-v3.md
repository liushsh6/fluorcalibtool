# 共享拟合曲线及参考范围配置 V3（不兼容）

## 唯一数据模型

一张试剂卡（ItemPo）包含：
- SubItemPo[]：子项目，包含名称、单位、精度、检测类型及 P1/P2/P3 幅值公式；不持有参考范围或拟合曲线
- SampTypePo[]：试剂支持的样本类型
- PeakPo[]：峰值区间
- FittingPo[]：拟合曲线库，保存算法、系数、有效范围、PC 原始拟合点
- RangeProfilePo[]：参考范围配置库，命名配置，持有 1～6 个 RangePo，且正好一个 isNormal
- CalibrationBindingPo[]：对每一个 SubItem × SampType 组合，引用一条 FittingPo、一条 RangeProfilePo，配置独立 dilutionFactor

两类库只在所属试剂内部共享，不是跨试剂的全局库。多组合使用相同的曲线或相同的参考范围配置，不复制数据。

## UI 与保存

- 「项目」页面仅管理试剂、子项目、样本类型、峰值与公式，不编辑参考范围，也不配置绑定
- 「拟合」页面继续编辑独立曲线库，新增「参考范围与绑定...」对话框
- 对话框「参考范围库」支持新增、重命名、编辑区间（正常范围单选）、删除未被引用的配置
- 对话框「组合绑定」：每行分别下拉选择拟合曲线、参考范围配置，并编辑浓度倍率
- 未选择曲线且未选择参考范围的组合为未绑定；只选其中一个不允许保存
- 对话框取消不会更改 PO 对象；接受后统一交给拟合页面的事务保存，删除持久化记录和保存新对象在同一事务中完成
- 新试剂仅创建一个名为「默认参考范围」的共享配置，其中 6 段参考范围的第 1 段为正常范围；各绑定仍需手动设置

## PC 数据库（全新且不兼容）

数据库文件是 database_shared_v3.db，不迁移旧 database.db/database_shared_v2.db。

- t_item -> d_fitting：一对多
- t_item -> d_range_profile：一对多（name、item_id）
- d_range_profile -> t_range：一对多（range_profile_id、min_value、max_value、label、is_normal）
- t_item -> d_calibration_binding：一对多
- d_calibration_binding：item_id、sub_item_id、samp_type_id、fitting_id、range_profile_id、dilution_factor
- t_sub_item 不含参考范围关联；t_range 不再包含旧 sub_item_id/binding_id
- d_fitt_point：仅供 PC 原始拟合点的编辑/回归；不下发设备

删除项目/样本时删除关联绑定，不删除仍可能被其他绑定引用的拟合曲线与参考范围配置。删除试剂时级联清理绑定、曲线、范围配置及其子记录。

## 设备运行包 V3

Frame version=3。Protobuf ItemPackage 包含：
- item：试剂基本参数、子项目与样本、峰值
- fittings[]：被绑定引用的独立曲线，仅系数
- rangeProfiles[]：被绑定引用的独立参考范围配置，仅范围数据
- bindings[]：每条含 subItemIndex、sampTypeIndex、fittingIndex、rangeProfileIndex 和 dilutionFactor

索引均为从零开始的包内数组索引，不是数据库 ID。曲线和范围配置各按引用去重，不传名称、不传原始拟合点。缺省 1× 倍率在包内不编码，解码为 1.0。

校验要求：5 个以内子项目、6 个以内样本类型、30 个以内绑定，全部组合必须且只出现一次绑定；每个绑定的曲线/参考范围配置必须属于本试剂；算法系数有效；稀释倍率为有限正数；所有范围配置为有限有序区间，且只有一个正常区间；范围标签最多 10 个 UTF-8 字节。

二维码、写卡、导出的 FluorReagent 运行数据均使用同一 V3 包。旧 V1/V2 设备固件无法直接解码，必须同步更新固件；不能把 FluorReagent 当作 PC 工程备份，原始拟合点和未被引用配置不会从此运行包恢复。

## 验证项目

- 新建、重命名、删除参考范围配置；多个组合共享一份配置，修改该配置影响全部引用
- 组合绑定同时选择曲线和参考范围；任一缺失或非法即拒绝生成完整二维码/写卡
- Qt/QxOrm SQLite 保存、重启、重新载入后，各组合共享对象关联保持正确
- 5 子项目 × 2 样本类型以及 5 × 6 上限的 V3 包尺寸和编码、解码回环
- 设备固件的 V3 索引、浓度倍率与参考范围处理联调

在 Linux 构建环境执行：

    cmake --preset linux-debug
    cmake --build --preset linux-debug
    ctest --preset linux-debug --output-on-failure

注意：GitHub 便携式算法和固件协议测试不替代 Qt 桌面构建或真实设备验证。
