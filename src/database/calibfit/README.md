# 定标算法

PC 工具和 STM32H723 固件共用这份代码。`core`、`solvers`、`models`、`iface`、`codec`
限制在 C++11，不使用堆、异常和 RTTI（`ModelText`、`PcModelAdapter` 只在 PC 上用，可以用堆）。

## 结构

| 目录 | 内容 |
|---|---|
| `core/` | 系数 `Coefficients`、线性范围 `Domain`、拟合选项 `FitOptions`、容量上限 |
| `solvers/` | 直线回归、LM 迭代、QR、矩阵运算、二分反算 |
| `models/` | 13 个无状态模型，只含数学；系数和线性范围都由参数传入 |
| `iface/` | `CalibEngine` 持有一次定标；`PcModelAdapter`、`McuModelAdapter` 是它的薄壳 |
| `codec/` | `ModelCodec.hpp` 是编解码接口，PC 链接 protobuf 实现，固件链接 nanopb 实现 |

新增算法：增加一个 `models/` 文件，再改 `FittingEnumDef.hpp`、`ModelFactory.cpp`、`ModelText.cpp`。

`proto/item_limits.json` 是项目协议容量的唯一声明。修改后执行
`python3 tools/generate-item-limits.py`，CI/验证用 `--check` 检查生成物。
算法自身上限留在 `core/Limits.hpp`，通过静态断言与生成容量对齐。

## 数据格式

`calib_para` 列保存 `fitting.proto` 里的 `Coefficients`：10 个标量模型用 `scalars`，
顺序见各模型文件开头；Spline、Poly 的 `segments` 是 `(x-x0)` 的升幂系数；MultiLine 是 `k, b`。
系数按 float 保存，二维码的体积和计算结果都依赖这一点。

## 行为约定

- 线性范围只约束反算，`forward` 和 R 不受它影响。
- 响应超出曲线范围时，反算返回响应方向对应的范围端点。
- 线性范围无效（反向或非有限）时，解析反算不截断，二分反算返回 NaN。
- 没有设置线性范围就拟合时，使用校准点的范围。
- 拟合或加载失败时保留原来的定标；未定标时 `forward`、`inverse` 返回 NaN。
- 4P、5P、Exp5P 拟合前按浓度排序，结果与表格行序无关。
- Logist3P 直线回归严格使用 slope/intercept 顺序；不猜测交换系数。
- MMF 接受 x=0 的空白点，但数据看不出饱和时不会收敛，此时拟合失败。

## Hill 求解器

`models/HillModel.hpp` 使用项目自研的 C++11 无堆分配求解器
`solvers/TrustRegionLM.hpp`，不存在 CMinpack/Eigen/BLAS 等运行时或源码依赖。

求解器保留了成熟 LM 的基础数值方法：列主元 Householder QR 处理增广最小二乘方程，
Jacobian 按解析公式计算、参数使用对数空间保持正值、按实际与预测误差下降比率
调整阻尼，并且多初值求解。求解器返回收敛、数值异常、停滞、最大迭代等状态。

在实际标定中，数值收敛不等于参数可辨识；未覆盖饱和区的数据可能无法可靠地
估计 Hill 饱和响应。增加定标点并覆盖曲线的上升区与平台区更有价值。

## 验证

```bash
tools/check-hill.sh               # 13 模型解析样例、Hill 残差、LineFit/Logist3P 契约、无堆回归
ctest --preset linux-debug         # 含 CalibPortableTest、CalibCpp11Check
tools/verify-calibfit.sh           # 全部 proto、完整包互操作、Cortex-M7 编译和资源报告
```

完整包检查还需要 nanopb 相邻目录的 miniz 源码（或设置 `MINIZ_ROOT`），
以及 miniz CMake 配置生成的 `miniz_export.h`。CI 使用固定的 miniz 源码执行同一工具。

无堆和栈预算门禁只覆盖可移植定标核心及系数适配器。完整试剂包的 miniz
压缩后端使用堆；当前 Cortex-M7 编译报告中，nanopb 完整包对象约 20 KB，
解帧函数的单函数栈帧约 20.6 KB。工具单独报告这部分，调用者缓冲区、调用链
和设备线程的实际栈高水位还需实机测量。

## 固件接入

把 `core`、`solvers`、`models`、`iface`（不含 `PcModelAdapter`、`ModelText`）、`codec/ModelCodec.hpp`、
`codec/ModelCodecNanopb.cpp` 和 `proto/` 带到固件，并让 `ItemPackage.cpp` 直接编码 `src.coefficients`。

实机验收要测的项目（PC 上测不了）：

- 测量任务的栈高水位，`tools/verify-calibfit.sh` 只给出编译器估算的单函数栈帧。
- 链接后的 flash 和 RAM 占用，`McuModelAdapter` 对象约 950 B。
- 13 个模型 `inverse` 的耗时。
- 用同一批校准点比较 PC 和设备的反算结果。
