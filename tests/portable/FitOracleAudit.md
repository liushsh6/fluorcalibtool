# 独立拟合精度基准（13 个算法）

本目录新增了一个**独立验证生产 C++ 实现**的测试通道：

- `tests/portable/FitOracleBridge.cpp`：只调用原有 `CalibEngine` 完成实际拟合，打印参数和预测值，**不修改生产算法**。
- `tools/verify-fit-oracles.py`：用 NumPy/SciPy 做独立参考计算，报告原始响应 SSE、预测差异与模型可用性。
- `tests/portable/NonlinearDiagnosticsTest.cpp`：新增 Logistic4P ↔ MMF 数学等价性回归测试，现有 `tools/check-hill.sh` 即可运行。

## Linux 使用方法

测试真实 C++ 拟合实现（推荐在项目根目录执行）：

```bash
python3 -m venv .venv-fit
source .venv-fit/bin/activate
python -m pip install numpy scipy
python tools/verify-fit-oracles.py
```

C++11 编译器 `g++` 必须可用。脚本运行时生成临时可执行文件，并在结束后清理。该脚本不需要网络；相关真实测量点已经以固定数值保存。

原有强制回归测试仍通过 `bash tools/check-hill.sh` 运行。独立精度审计是**诊断测试**，其 `GAP` / `REJECT` 不自动认定为程序缺陷，也不默认导致测试进程失败，因为多种算法要求严格单调或不同的损失函数。

## 数据覆盖

- 24 组由各自数学模型独立产生的可复现无噪声样例：覆盖全部 13 个枚举、样条 1–3 段、多段线性 1–3 段以及多项式 2–5 次（含 1/2 段）。
- 12 组真实测量对比：Puromycin treated、Orange Tree 1、Indometh Subject 1（包括同一组数据对应不同候选模型）；另有 1 组完全无噪声、自由基线非零的 Exp5P 对抗性测试（12 点）。
- 真实测量来自 [Rdatasets 固定提交](https://github.com/vincentarelbundock/Rdatasets/tree/1dcc2bf5f955cc1224a3e1307256e1fe86b68dae/csv/datasets)。Puromycin 同浓度双次测量按均值合并。
- 解析与可线性化算法使用 NumPy 最小二乘；非线性族使用 SciPy 的多初值 `least_squares` 作为参考。**数值最小值不保证是全局最优**，尤其在五参数模型中。

## 2026-11-13 独立参考计算的初步证据

以下数据是独立 Python 数值复算，**还不是这份新增 C++ bridge 的实跑输出**：

| 数据 | 算法/方法 | 原始响应 SSE |
|---|---|---:|
| Puromycin treated（6 个浓度平均值） | Exp5P 固定首点基线、对数线性化 | 155.214518 |
| 同上 | SciPy 五参数联合非线性拟合 | 29.125245 |
| Orange Tree 1（7 点） | Exp5P 固定首点基线、对数线性化 | 115.793333 |
| 同上 | SciPy 五参数联合非线性拟合 | 113.015257 |
| 自造严格遵循 Exp5P 公式的无噪声 12 点 | Exp5P 固定首点基线 | 0.123520 |
| 同上 | SciPy 自由参数拟合 | 约 0 |
| Indometh Subject 1（11 点下降响应） | 当前 Logistic3P 线性化＋正斜率钳制的独立 Python 等价计算 | 2.775809（R²=-0.26978） |
| Indometh Subject 1（11 点下降响应） | SciPy 允许负 `c` 的 Logistic3P | 0.048900 |

数值解释：

1. `Exp5PModel::fit_log_cubic()` 把基线 `e` 固定在首点 `y[0]`（上升情况）或半个末点响应（下降情况），所以当前**不是**严格的五参数联合优化。Puromycin 的残差差距具有统计意义，但 SciPy 求得的负基线可能不符合特定仪器的物理约束。应先明确 `e` 是否允许为负，再决定是否修改生产算法。
2. `Logist3PModel::linearize()` 把负的指数斜率强制钳成 `1e-6`，导致真实下降曲线仍可能返回成功但形状不对。允许 `c<0` 是数学上的**模型扩展**，不能在未经业务定义时悄悄修改。
3. `Logist5P` 的生产公式为 `R + K*sigmoid(A+B*ln(x)+C*x)`，**不是**经典 Richards 五参数 Logistic。独立参考使用项目真实公式，不会使用错误的模型作比较。
4. `SplineCubic` 是以截断幂为基、在节点处具有 `C²` 连续性的三次回归样条，无**自然端点**边界约束；当前已更正枚举里的误导性注释。
5. Logistic4P 与 MMF 当 4P 的 `B>0` 时是同一个函数族：`(a,b,c,d)_MMF=(A,C^B,D,B)_4P`。同一数据的最优 SSE 应一致；实际求解可能因初值、条件数与停止规则不同而不同。

## 2026-11-13 Linux 端完整首轮实测

用户在 `audit/independent-fit-oracles-20261113` 分支执行了 `bash tools/check-hill.sh` 和 `python tools/verify-fit-oracles.py`：

- 原有 96,000 次真实数据审计的 `CONTRACT_NONFINITE`、`CONTRACT_ORDER_FAILURES`、`CONTRACT_INVERSE_RESPONSE_MISMATCH` 全部为 0。
- 24 组无噪声数学基准：21 CLOSE、2 GAP、1 REJECT。Logist3P_exact SSE=19.1544872，Exp5P_exact SSE=2.02160563，Logist5P_exact SSE=0.0363360201。
- Poly5-2 原测试采用接近浓度域左端的 `x=8` 节点，在 `[1,128]` 范围构成条件数约 `2.0021943e7` 的病态截断幂设计矩阵；`REJECT(2)` 来自秩保护，不能归因为拟合公式失效。新增更新将普通精度测试该节点移到 `x=32`（条件数约 `6.8022e4`），并单列旧节点作为允许拒绝的病态矩阵诊断。这项更新**尚未本机复测**。
- 实测 Puromycin treated：Exp5P SSE 155.214502，SciPy 全五参数候选解 SSE 29.1252448（后者 e=-51.61142，可能不满足业务基线约束）；4P/MMF SSE 同为 48.4030835，与 SciPy 一致；Hill SSE 56.1807677，亦与 SciPy 一致。
- 实测 Indometh Subject 1：3P 的 `c=1e-6` 正斜率钳制 SSE 2.77580921，允许下降的 SciPy 参考 `c=-1.3562712` SSE 0.048899729。
- Logist5P 在 Puromycin treated 和 Orange Tree 1 上均达到 200 次迭代上限（status=4）；独立 SciPy 同一五参数方程可找到单调候选曲线，SSE 分别约 25.77、151.68。此处属于值得继续调查的求解器收敛风险，但候选解尚不是全局最优证明。
- Orange Tree1 Exp5P 返回 `NonInvertible`（status=7）；SciPy 不固定基线的候选解 SSE≈113.015，可在测量范围保持单调。

首轮结论：数值契约通过不代表精度合格；3P 与 Exp5P 的准确性缺口已得到无噪声反例支持，5P 的迭代拒绝也有独立可行候选解。以上修复需求**不授权擅自改写用户实际定标的参数语义与系数协议**。

## 同参数约束的独立再核验（2026-11-13）

上面的 SciPy 对照有些放宽了生产模型参数空间，不能直接用 SSE 差距判定优化器缺陷。现有 `tools/verify-fit-oracles.py` 另输出 `MATCHED_CONSTRAINTS`，仅额外做诊断，不改变生产实现。

在独立 Python/SciPy、相同显式方程下核验的结果：

| 例子 | 约束 | 生产 SSE | SciPy 参考 SSE | 说明 |
|---|---|---:|---:|---|
| Logist3P_exact | `a,b,c>0`, `a>=max(y)` | 19.1544872 | 约 `1.6e-27` | 相同正斜率三参数模型即可近乎精确复原 |
| Indometh Subject 1 | 同上 | 2.77580921 | 约 2.18606 | 仍较差，但下降数据本来不符合正斜率模型，应首先判定适用性 |
| Orange Tree 1 | 同上 | 284.456871 | 约 176.994862 | 同参数符号约束下，闭式两轮线性化仍显著次优 |
| Puromycin treated Exp5P | `0<=e<min(y)`，正幅值，五参数联合 | 155.214502 | 约 30.34123 | 可取 `e≈0`，且采样区间的对数曲线导数保持正号 |
| Exp5P_planted_12 | 同上 | 0.123519855 | 约 `3.55e-29` | 参考 `e=2`，所有 12 点来自完全相同公式 |
| Logist5P_exact | 同项目方程，单调解 | 0.0363360201 | 约 `4.5e-27` | 完全相同参数族存在几乎零误差解 |

这些参考解是**多初值局部优化的数值候选解**，不是全局最优证明；但对于由已知参数无噪声生成的数据，原参数本身已构成零 SSE 的数学证据。涉及负浓度、零点连续性、反算精度和测量噪声时需要另外检查。参考解若要求不同的业务基线、单调方向、浓度域，必须明确标记，不能直接合入生产代码。

## 结果判定

- `CLOSE`：生成的无噪声曲线相对于独立数学参考值的最大响应差小于观测响应跨度的 `0.1%`。这是探索性数值阈值，**不是医疗仪器的定量准确度验收标准**。
- `GAP`：预测值或 SSE 与独立候选解存在差距；需要分析参数约束、权重、基线、收敛和浮点精度，不能直接判为 bug。
- `REJECT`：实际模型拒绝拟合；可能是数学定义域、单调性、退化参数或迭代失败所致。
- 真实测量属于其他实验领域的公开资料，不等同于荧光定标数据；最终仍须结合仪器标准曲线、重复性、误差上限及低/高值判定完成验收。

**原则：先保留原始参数协议和正反算数学定义，完成对比并解释差异，再单独修改一个有充分证据的算法。**
