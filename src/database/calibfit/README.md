# 定标算法

PC 工具和 STM32H723 固件共用这份代码。`core`、`solvers`、`models`、`iface`、`codec`
限制在 C++11，不使用堆、异常和 RTTI（`ModelText`、`PcModelAdapter` 只在 PC 上用，可以用堆）。

## 结构

| 目录 | 内容 |
|---|---|
| `core/` | 系数 `Coefficients`、线性范围 `Domain`、拟合选项 `FitOptions`、容量上限 |
| `solvers/` | 直线回归、LM 迭代、QR、截断 SVD、矩阵运算、二分反算 |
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
- 拟合接口可选输出 `FitDiagnostics`，记录本次拟合的状态和迭代次数，不写入协议或定标系数。
  4P、5P、Hill 和 MMF 区分迭代上限、停滞和数值异常；其他模型未提供详细原因时返回通用失败。
  达到迭代上限仍视为拟合失败，界面明确提示尚未收敛。
- 4P、5P、Exp5P、MMF 拟合前按浓度排序，结果与表格行序无关。
- Logist3P 对应原程序关闭常数项的普通 Logistic。优先使用该设置的原线性化初值与
  Marquardt 停止规则，不可用时回退正参数多初值最小二乘。两条路径均检查保存系数后
  的浓度分辨能力；该模型适用于递增响应。
- 4P、MMF 接受 x=0 的空白点，在两种等价参数化下使用中心对数浓度、归一化响应和解析 Jacobian 的 QR 求解。
  对实际保存的系数检查浓度往返误差。当标准 4PL 迭代候选也满足精度、浓度分辨能力和残差要求时优先采用。
  数据未覆盖饱和区时，渐近参数可能难以辨识；数值收敛不代表可以可靠地向外推算。
- Exp5P 同时搜索可按 float32 存储的固定幅度和基线，按实际保存系数的正算误差选优。
- 无节点 Poly 在原浓度坐标上用截断 SVD 拟合，再转成设备使用的局部多项式系数。转换损失过大时使用归一化 QR。带节点的多项式和回归样条使用归一化 QR。

## 数学域与反算

`valid` 只判断系数的结构与模型基本约束，允许加载可继续编辑的草稿。
`valid_on_domain` 判断指定范围内是否有定义、连续并能唯一反算；13 个模型使用同一入口。
拟合在校准点覆盖的范围内检查该契约，反算和导出在声明的线性范围内检查。
因此，样本区间拟合成功但向外延伸后发生转折的曲线仍能编辑；修正声明范围前禁止反算或导出。

- 4P 的反算方向同时考虑上下渐近值和幂指数的符号。
- 标准 5PL 使用 `D+(A-D)/(1+(x/C)^B)^E`，系数次序为 `A,B,C,D,E`，要求
  `C>0、E>0、B≠0、A≠D`；正负 B 均支持，零浓度使用对应连续极限。
  指数 5P 检查对数域内导数二次式的端点和内部极值，
  包含零浓度时另外检查固定空白值与右极限是否连续。
- 分段模型共享完整区间的连接连续性、导数符号和外推检查，PC 与设备执行相同判断。
- 可唯一反算的孤立零导数或端点零导数不会被误判为区间转折；分段反算只搜索当前声明范围。
- 导出同时检查桌面的原始范围和协议 float 范围，避免传输舍入后跨越转折点；结果计算在量程判断前也检查模型域。
- Hill、Logist3P、MMF 正算使用稳定指数求值，避免固定指数裁剪制造人为平台。
- 有效范围外的非线性响应在解析反算溢出前返回对应端点。无效范围保留原有解析无界反算约定；
  迭代反算遇到无效范围、非有限响应或未定义函数返回 NaN，不把错误变成端点。
- 不新增误差指标、误差报告或验收阈值，继续使用现有 R 展示。

## Hill 求解器

`models/HillModel.hpp` 优先按 ELISACalc 的初始化、Marquardt 迭代与停止条件计算，
对保存后的曲线检查有限性、定义域和浓度往返误差。该候选不可用时调用
`solvers/TrustRegionLM.hpp` 的多初值求解，使用列主元 Householder QR、解析 Jacobian 和正参数对数坐标。
两条路径均为 C++11 固定容量实现。Hill、普通 Logistic、4PL、5PL 和无节点多项式的数值例程改编自
Jean Debord 的 DMath，许可为 LGPL-2.0。[来源与许可](../../../third_party/licenses/DMath-NOTICE.md)

Hill 的指数允许正负，分别用于递增和递减响应；负指数的零浓度极限为饱和响应。
拟合方向由全部样本的浓度/响应趋势决定，常量数据或无法确定方向的数据拒绝拟合，
避免将方向错误的近水平曲线发布为成功定标。

标准 5PL 优先使用 ELISACalc Logis3 的平方 log-logit 初值、`E=0.5`、解析
Jacobian 和 Marquardt 停止规则。以实际保存的 float 系数检查浓度分辨能力；
标准候选不可用时，对上下渐近值进行线性最小二乘消元，使用归一化响应、中心对数浓度
和 QR 多初值搜索拟合其余三个形状参数。正负指数均支持。
对于可在 float 精度内准确描述的无噪声曲线，保留精确候选，避免原参数停止容差
造成可见响应误差；其他实测曲线优先采用合法的标准路径结果。
正算对极小正浓度保持连续；校准点包含 `0<x<1e-7` 时使用归一化求解，避免原程序
将这些浓度视作零点的绝对阈值破坏单位缩放。公式和参数次序与 Logis3 一致，
浮点存储及不可用原始数值路径的回退不承诺逐位相同。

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
压缩后端使用堆。当前协议的 30 组参考范围、每组 6 个区间、每个标签最多
480 字节，仅标签静态数组就超过 64 KiB。完整包对象必须由调用者分配，
不要在测量任务栈上创建；RAW/CMP 工作区也应单独按容量配置。
工具报告实际生成的 nanopb 对象大小、最大编码大小以及 Cortex-M7 单函数栈帧；
调用链、工作区和设备线程的实际栈高水位仍需实机测量。

## 固件接入

把 `core`、`solvers`、`models`、`iface`（不含 `PcModelAdapter`、`ModelText`）、`codec/ModelCodec.hpp`、
`codec/ModelCodecNanopb.cpp` 和 `proto/` 带到固件，并让 `ItemPackage.cpp` 直接编码 `src.coefficients`。

当前 Nanopb 0.4.x 接入必须在整个固件目标统一定义 `PB_FIELD_32BIT`
（包括 pb_common.c、pb_encode.c、pb_decode.c、所有生成的 .pb.c 及引用 pb.h 的 C/C++ 源码），
重新生成协议并全量重编译，不能混用旧的 16 位描述符对象。
该宏只改变 Nanopb 内部结构 ABI，不改变 Protobuf 编码和试剂包版本。

实机验收要测的项目（PC 上测不了）：

- 测量任务的栈高水位，`tools/verify-calibfit.sh` 只给出编译器估算的单函数栈帧。
- 链接后的 flash 和 RAM 占用，`McuModelAdapter` 对象约 950 B。
- 13 个模型 `inverse` 的耗时。
- 用同一批校准点比较 PC 和设备的反算结果。

## PC 端数学公式与系数展示约定

SVG 展示公式使用常见数学记法，但必须与已有求值模型一致；不修改算法、系数存储次序或设备协议。

| 模型 | 数学表达式 | 特别说明 |
|---|---|---|
| Linear | y = kx + b | k 为斜率 |
| Log | y = a + b ln(x) | x > 0 |
| Exp | y = a exp(bx) | 对 ln(y) 进行线性拟合 |
| Power | y = ax^b | 双对数线性拟合 |
| Hill | y = ax^b/(c^b + x^b) | b 可正可负；x=0 使用连续极限 |
| Logistic3P | y = a/(1 + b exp(-cx)) | Logistic 3P 并非唯一参数化 |
| Logistic4P | y = d + (a-d)/(1 + (x/c)^b) | 常见 4PL |
| StandardLogistic5P | y = d + (a-d)/(1 + (x/c)^b)^e | 标准非对称 5PL / Richards，a/b/c/d/e 与标准软件同序 |
| Exp5P | y = e + a exp(bL + cL^2 + dL^3), L = ln(x) | x=0 处的空白值另定义为 e |
| MMF | y = (ab + cx^d)/(b + x^d) | Morgan–Mercer–Flodin |
| SplineCubic | S_i(x) = a_i + b_i(x-x_i) + c_i(x-x_i)^2 + d_i(x-x_i)^3 | 最小二乘 C² 三次回归样条；支持 1 段 |
| MultiLine | y = k_i x + b_i | 分段线性 |
| Poly | P_i(x) = sum[k=0..n] a_(i,k)(x-x_i)^k | n=2..5，文本中 a/b/c/d/e/f 依次对应 a_(i,0)..a_(i,5) |

三次样条统一采用截断幂基的最小二乘回归：`S(x) = a + bx + cx² + dx³ + Σ γⱼ(x-ξⱼ)₊³`。
内部分段点 K=0 时为单段完整三次曲线；K≥1 时各段维持函数值、一阶、二阶导数连续（C²）。
K 个内部分段点有 K+4 个待求参数，需要至少 K+4 个不同浓度的校准点。
与旧版不同，**不再要求自然样条的端点二阶导数为零**，因此多段重新拟合的系数及数值可能发生变化。
已保存的分段系数仍按原公式求值，拟合算法枚举、序列化结构和设备协议不变；如果固件也执行拟合，应同步更新模型源码。

分段结果只输出段起点与系数，例如 `seg1 at 0: a=1 b=2 c=3 d=4`。Spline 的 `coeffs[0..3]` 对应 a/b/c/d；MultiLine 为 k/b；Poly 依次为 a..f。此处仅重命名显示符号。

参考资料：
- Casio 回归数学形式：https://support.casio.com/global/en/calc/manual/fx-95MS_500MS_en/using_calculation_modes/statistical_calculations/regression_calculations.html
- Timothy Sauer, Numerical Analysis §3.4（三次样条）：https://eclass.aueb.gr/modules/document/file.php/MISC249/Sauer%20-%20Numerical%20Analysis%202e.pdf
- Quantitative ligand binding calibration（4PL/5PL）：https://link.springer.com/article/10.1208/s12248-017-0159-4
- MMF 模型：https://search.r-project.org/CRAN/refmans/growthmodels/html/mmf.html

三次回归样条的数学定义与最小二乘基函数参考：*An Introduction to Statistical Learning*, Chapter 7，https://www.statlearning.com/ 。
