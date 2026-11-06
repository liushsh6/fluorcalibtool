> 历史方案归档：本文描述早期 Document/PO 双模型。当前架构已将 PC 业务结构统一为 PO，请以 README 和源码为准。

# 独立 PO 与 QxOrm 关系恢复计划

> 用户已批准恢复上一条讨论的方案；直接修改当前 main 工作区，不创建提交、分支或新工作树。采用 writing-plans、test-driven-development 与 subagent-driven-development 流程；用户的工作区交付要求优先。

**Goal:** 持久化实体恢复独立 `.h/.cpp` 和 QxOrm 字段、关系注册，关系真正用于仓储查询与适当的从属数据保存。

**Architecture:** 页面和 ItemEditSession 继续使用值文档；ItemRepository 独占持久化 PO 图。独立 PO 在 `src/database/po`，每种实体负责自身注册；仓储明确控制事务、删除、归属和提交成功后的 ID 发布。

**Tech Stack:** Qt 5.15、桌面 C++17、QxOrm、SQLite、现有 CMake/CTest。

## 已批准设计与约束

- 软件 4.0、数据库 user_version=2、试剂包头 2，现有十表的列、类型、顺序及约束完全保持；不迁移、不删除现有数据库。
- 保留当前工作区此前所有修改，main HEAD=f848733，索引不动，不提交。
- ItemDocument/ItemEditSession/编解码/UI 对外接口保持；PO 仅仓储内部使用，不恢复 DataSrv、APo、递归可持久化基类或 PoCleanup。
- 拆出 ItemPo、SubItemPo、SampTypePo、PeakPo、FittingPo、FittPointPo、RangeProfilePo、RangePo、BindingPo、RawDataPo 各自 `.h/.cpp`；删除集中式 ItemRows.h/.cpp，不保留旧 Row 别名或聚合注册文件。
- PO 可继续使用当前简洁字段名。每个头文件声明 QxOrm primary key、registration 和显式 mapping specialization，避免 Release 内联空注册模板。
- 试剂到子项目/样本/峰/曲线/范围组/绑定/扫描声明一对多；曲线到定标点、范围组到范围声明一对多；绑定对项目/样本/共享曲线/共享范围声明多对一。
- 只建立需要的导航方向，避免父子双向强引用环；所有者 ID 可以保留为标量，绑定引用使用仅带 ID 的关联对象，避免为了保存绑定递归保存共享实体。
- 使用指定关系路径加载项目配置及曲线点/范围，避免对多个大集合做一个无边界全量 JOIN；扫描正文继续按需读取。
- 从属点/范围允许使用指定关系保存。集合缩减、删除样本/项目/曲线/范围组的业务清理由仓储明确处理；删项目保留共享扫描，删样本才清该样本扫描。
- 所有数据库操作显式使用同一个 QxSession 连接；失败保持 working/base/输出和临时 ID 不变；成功才发布 ID 映射。

## Review Focus

- 多个子集合加载后的数量/顺序、共享绑定身份和新增 ID 映射。
- 单向关系及稀疏引用不产生强引用环或递归写回被引用曲线。
- 缩减定标点/范围及删除共享绑定，不留下旧行、不误删库对象。
- 配置保存不加载或重写已存波形，新增/已有波形元数据正确。
- Debug/Release 注册一致，实际 QxOrm DDL 与当前 schema_v2.sql 完整同构。

## Task 1：持久化结构和关系切换

**Files:** 创建十对 `src/database/po/*Po.h/.cpp`；替换 `src/database/store/ItemRepository.cpp`、`DatabaseInitializer.cpp`、`src/ItemData.cmake`；删除 `store/rows/ItemRows.*`；新增 `tests/PoRelationsTest.cpp` 并登记测试；必要时补充 ItemRepositoryTest 的行为回归。

**Interfaces:** ItemRepository 的公共签名不变；PO 声明和关系名称以实体职责命名，保留原表字段。新增测试目标 PoRelationsTest。

- [x] 先加入关系行为回归并观察预期失败：按指定关系读取子实体、点/范围、共享绑定与扫描归属；使用现有仓储/临时数据库 fixture，避免仅检查注册文本。
- [x] 创建各 PO 并分别注册字段、关系；把关系路径用于仓储 load 和受控的点/范围 save，移除集中 Row。
- [x] 回归：共享曲线被两个绑定引用时仅删除其中一个绑定，曲线和另一个绑定保留；曲线点从多变少、范围组从多变少后重开无旧条目；扫描正文保持。
- [x] Debug/Release 定向运行 PoRelationsTest、ItemRepositoryTest、ItemEditSessionTest、SchemaV2Test、SchemaExportTest，记录红绿证据。
- [x] 从修改前快照生成本轮 diff，独立检查设计一致性与代码质量，修复真实发现。

## Task 2：整体验证与交付

- [x] 更新 README 和计划状态，准确描述 PO 文件/关系边界，不保留过时 Row 架构说明。
- [x] Debug/Release 完整构建与全部 CTest；生成容量 `--check`、schema 导出同构及 diff whitespace 检查。
- [x] 一次最终范围审查；有发现时一次统一修复和限定复核。
- [x] 检查 main HEAD 与暂存区未变化，直接交付当前工作区修改；不要求用户选择合并或提交。


## 执行结果

- 十对独立 PO 文件已恢复，集中 ItemRows.h/.cpp 已删除，关系用于实际仓储读写。
- Debug/Release 完整构建和完整 CTest 各 23/23 通过；新增 PoRelationsTest 覆盖真实关系读取与关键保存边界。
- SchemaExportTest 同时比较实际 QxOrm、导出 SQL 和既有 V2 DDL；修改前后完整十表定义及 user_version=2 相同，导出文件只更换说明注释。
- 容量生成检查、格式检查和 git diff --check 通过；独立最终审查通过。
- main HEAD 保持 f848733，暂存区为空；直接交付工作区，不创建提交。
- 本次实际验证平台为 Linux x64；Windows/macOS 和设备实机未运行。
- 证据保留在 build/po-relations：task-1-report.md、final-review.md、final-debug-tests.log、final-release-tests.log、final-schema-export.log。
