# GPT-6.3 Astra（High）· 仅初版使用 Skill 的 C++17 实验

[返回项目首页](../README.md) · [每轮源码与指标](snapshots.csv) · [函数明细](functions.csv) · [盲读答卷](readings.csv) · [复核代码](verify.py)

本实验使用 GPT-6.3 Astra，推理强度为 High。实验组只在编写初版时使用 Skill。之后每轮都由新会话接手，两组均禁用 Skill。我们关注初版的结构差异能否延续到第五轮。

[GPT 全程使用实验](gpt-continuous/README.md)由每组同一会话从头完成 R0–R5，使用独立生成的初版。

DeepSeek Flash 也在相同的三个项目上做了两次对照。[仅初版使用实验](deepseek-handoff/README.md)沿用本实验逐轮更换会话的维护流程。[全程使用实验](deepseek/README.md)中，每组在同一会话内连续完成初版和五轮变更。两次 DeepSeek 实验复用同一批初版。

![三个项目各自从 R0 到 R5 的单函数认知复杂度峰值](complexity.svg)

## 终版与五轮维护结果

下表按「不使用 Skill / 仅初版使用 Skill」排列。认知复杂度和圈复杂度分别取各自的单函数峰值。降幅以对照组终版为基准。

| 项目 | R5 认知复杂度 | 认知峰值降幅 | R5 圈复杂度 |
| --- | ---: | ---: | ---: |
| 双仓订单 | 47 / 27 | 42.6% | 37 / 25 |
| 智能快递柜 | 25 / 14 | 44.0% | 13 / 11 |
| 库存管理 | 25 / 21 | 16.0% | 18 / 16 |

| 维护与理解指标 | 不使用 Skill | 仅初版使用 Skill |
| --- | ---: | ---: |
| 变更首次通过验收 | 15/15 | 15/15 |
| AI 盲读预测正确 | 60/60 | 60/60 |
| 累计增删行数 | 210 | 188 |
| AI 维护总用时 | 335.40 秒 | 334.65 秒 |
| AI 盲读总用时 | 123.33 秒 | 122.38 秒 |

## 题面和源码

每个项目的 R0 是初版。后续每一轮沿用已通过验收的上一轮代码和累计需求。发生规则替换时，以最新题面为准。

| 轮次 | 双仓订单 | 智能快递柜 | 库存管理 |
| --- | --- | --- | --- |
| R0 | [订单与售后](order/baseline.md) | [投件模拟器](locker/baseline.md) | [Gilded Rose](rose/baseline.md) |
| R1 | [会员叠券](order/1.md) | [保留大格](locker/1.md) | [新增冷冻商品](rose/1.md) |
| R2 | [按件取消](order/2.md) | [乱序回执](locker/2.md) | [替换损耗档位](rose/2.md) |
| R3 | [逾期先关单](order/3.md) | [处理中回执](locker/3.md) | [密封例外](rose/3.md) |
| R4 | [会员运费及全退](order/4.md) | [大格等待窗口](locker/4.md) | [附魔与密封叠加](rose/4.md) |
| R5 | [人工恢复退款](order/5.md) | [故障尺寸隔离](locker/5.md) | [储备品跨期规则](rose/5.md) |

下面每个数字链接到当轮实际测量的实现。数值为单函数认知复杂度峰值。

| 项目 | 初版条件 | R0 | R1 | R2 | R3 | R4 | R5 | 增幅 |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 双仓订单 | 不使用 Skill | [39](order/without/R0.cpp) | [39](order/without/R1.cpp) | [48](order/without/R2.cpp) | [45](order/without/R3.cpp) | [45](order/without/R4.cpp) | [47](order/without/R5.cpp) | +8 |
| 双仓订单 | 使用 Skill | [27](order/with/R0.cpp) | [27](order/with/R1.cpp) | [27](order/with/R2.cpp) | [24](order/with/R3.cpp) | [24](order/with/R4.cpp) | [27](order/with/R5.cpp) | 0 |
| 智能柜 | 不使用 Skill | [17](locker/without/R0.cpp) | [17](locker/without/R1.cpp) | [17](locker/without/R2.cpp) | [17](locker/without/R3.cpp) | [19](locker/without/R4.cpp) | [25](locker/without/R5.cpp) | +8 |
| 智能柜 | 使用 Skill | [11](locker/with/R0.cpp) | [11](locker/with/R1.cpp) | [11](locker/with/R2.cpp) | [11](locker/with/R3.cpp) | [11](locker/with/R4.cpp) | [14](locker/with/R5.cpp) | +3 |
| 库存 | 不使用 Skill | [11](rose/without/R0.cc) | [16](rose/without/R1.cc) | [18](rose/without/R2.cc) | [19](rose/without/R3.cc) | [19](rose/without/R4.cc) | [25](rose/without/R5.cc) | +14 |
| 库存 | 使用 Skill | [7](rose/with/R0.cc) | [12](rose/with/R1.cc) | [8](rose/with/R2.cc) | [11](rose/with/R3.cc) | [15](rose/with/R4.cc) | [21](rose/with/R5.cc) | +14 |

## 实验设计

1. **固定起点。** 从同题、同起始材料、同公开测试的对照实验取六份初版，每个场景每组一份。使用 Skill 的初版采用改名前的同一套规则。与[本次发布所用的规则文件](https://github.com/YorkWade/code-for-humans/blob/56e6d1da4f1a52bfcb4df8396092444db31eef5c/SKILL.md)相比，只有名称字段和一级标题不同。实验时主文件的 SHA-256 为 `82B4E2EE9222F61C86C199E568E925EB5D4626B64FF407D1CAC28ADA13A110A2`。
2. **依次变更。** 每轮由两个独立 AI 会话接手三个项目，每个会话对同一项目只接触一组。不同业务交叉分配，两组接手者均禁用 Skill，看不到组别、对照实现、未来题面及隐藏测试。隔离依赖独立上下文、目录和任务说明。
3. **提交和验收。** 公开测试首次通过后封卷。独立验收检查完整行为，最多允许三次提交。两组各 15 次变更都一次通过。每份 R0 至 R4 代码还要按下一轮规则运行，确认测试能识别尚未实现的需求。
4. **终版盲读。** 四个新的 AI 会话在不知道分组且禁用 Skill 的条件下只读终版，按给定调用预测输出。每项目每组 10 题，各由两名读者独立作答。每题三个字段全部正确才计分。两组都是 60/60，无法区分理解准确率。
5. **分开解释。** 三条演化路径上的 15 次配对具有前后依赖，无法视作 15 次独立重复。本次 GPT 实验没有设置持续使用 Skill 的维护组，也没有测量真人阅读速度或跨模型泛化能力。

## 验收与勘误

- [订单](order/check.cpp)使用[逐件参考模型](order/reference.hpp)比对每次事件后的仓位、金额和订单状态。完整序列都正确才算通过。
- [智能柜](locker/check.cpp)核对返回结果、完整发送记录和输入回执是否保持不变。新增输入类型也计入变更样本。
- [库存](rose/check.cpp)按明确的产品标签和损耗表计算预期，每条轨迹连续七天都正确才算通过。题面和相关代码基于 Emily Bache 的 Gilded Rose Kata，保留[原 MIT 许可](rose/LICENSE.txt)。

**库存 R3 勘误。** [原判卷程序](rose/check-before.cpp)提前应用了 R4 的附魔密封规则，导致两组各误报 754 条轨迹。对照已发题面后，仅修正判卷程序中密封标签的生效轮次，保留原提交、题面、样本和作答时间，重新编译并回放 R0 至 R3。所有公开统计采用[修正后的判卷程序](rose/check.cpp)。

## 如何复核

在仓库根目录执行。已验证的环境为 Windows、Python 3.12、MSVC 19.51、clang-tidy 22.1.3 和 Lizard 1.26.2。

### 1. 核对记录和趋势图

只需 Python 3.10 或更高版本，使用标准库。第一条命令检查完整性并输出分组汇总，第二条命令从 CSV 重新生成图。

```sh
python benchmarks/verify.py
python -B benchmarks/chart.py
```

### 2. 重新编译、运行验收和盲读判卷

在 Visual Studio 的 x64 开发者 PowerShell 中运行。脚本为各快照创建独立临时目录，按轮次恢复头文件中新增的枚举值，以 C++17 模式编译。R1 至 R5 还会运行当轮公开测试。

```powershell
python benchmarks/verify.py --replay
```

### 3. 复算认知复杂度与圈复杂度

在装有 LLVM 工具的同一开发环境中，用隔离的 Python 环境安装 Lizard。若 `clang-tidy.exe` 不在 PATH 中，将参数换成本机可执行文件路径。

```powershell
python -m pip install lizard==1.26.2
python benchmarks/verify.py --tidy clang-tidy.exe
```

也可以合并运行 `--replay --tidy clang-tidy.exe`。本次发布前已对 36 份源码完整回放。编译器与标准库版本可能影响固定种子产生的样本序列。复核程序重新检验已生成的代码与答卷，无法重现当时的模型生成过程和计时。

## 记录说明

- [snapshots.csv](snapshots.csv) 记录源码路径、父版本、SHA-256、验收结果和每轮指标。`stable` 和 `changed` 表示原有行为样本及受本轮影响的样本。`priorWrongChanged` 是上一轮实现面对本轮新要求时出错的样本数。R0 没有维护计时。
- [functions.csv](functions.csv) 包含 201 条具名函数记录。`cog` 为 clang-tidy 的认知复杂度，`ccn` 为 Lizard 的普通圈复杂度。两个峰值可能来自不同函数。全文件分支量以各函数 `ccn − 1` 之和近似，订单终版两组均为 66，库存均为 24。
- [readings.csv](readings.csv) 保存匿名答卷和秒数。程序用终版实现重新计算[订单](order/reading.hpp)、[智能柜](locker/reading.hpp)和[库存](rose/reading.hpp)的正确输出。
- 维护时间从接手到公开测试通过，含工具调用和编译，独立判卷时间除外。机器负载与服务等待未受控。使用 Skill 组在 15 次变更中有 10 次耗时更长。
- 逐轮用 Git 比较实现文件，忽略行末回车，增删都计入。使用 Skill 组 9 次增删量更小、1 次相同、5 次更大。事后敏感性检查去掉差异最大的订单 R5（30 行与 7 行）后，总量从 210 / 188 变为 180 / 181。主结果保留全部任务。

[自动触发测试计划](routing.md)与本实验分开记录。显式要求使用 Skill 的效果不能直接回答模型能否自行选择它。
