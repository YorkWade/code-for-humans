# Code for Humans

**让读代码的人一眼看懂业务流程，改规则的人知道从哪里下手。**

Code for Humans 是一个用于编写、重构和评审业务代码的 Agent Skill。它帮助 AI 把业务决策、状态变化和技术细节放在合适的位置，减少理解一次操作时需要追踪的分支和跳转。

[如何使用](#如何使用) · [使用效果](#使用效果) · [对照实验](#连续五轮需求变更后代码有什么不同) · [最佳实践自评](#skill-最佳实践自评)

## 如何使用

按 [Codex 的用户级 Skill 目录约定](https://learn.chatgpt.com/docs/build-skills)，选择与你的环境对应的命令。已有同名 Skill 时请先核对安装位置，避免重复安装。

**macOS / Linux**

```sh
git clone https://github.com/YorkWade/code-for-humans.git "$HOME/.agents/skills/code-for-humans"
```

**Windows PowerShell**

```powershell
git clone https://github.com/YorkWade/code-for-humans.git "$HOME\.agents\skills\code-for-humans"
```

在 Codex 中输入 `$code-for-humans`，然后说明需求。

**编写业务代码**

```text
$code-for-humans 用 C++17 实现订单退款。支持部分取消、重复事件和失败重试，说明金额约束并测试边界。
```

**重构已有代码**

```text
$code-for-humans 重构投件流程，让选格策略和回执处理更容易追踪。保持接口、消息顺序和超时语义，验证行为等价。
```

**只做评审**

```text
$code-for-humans 评审这段库存更新代码，指出哪些条件难以理解、哪些逻辑应该留在一起。给出最小修改建议，不改文件。
```

## 使用效果

会议室连续无人超过 15 分钟、没有正在进行的会议，且未来 10 分钟内没有预约时，自动关闭投影仪。

假设现在要**把无人时间从 15 分钟改成 30 分钟**。你需要读多少代码才能确定这次修改会影响什么？

### 重构前，节能判断和设备操作写在一起

```cpp
Result ManageEnergySaving(const Room& room)
{
    if (room.unoccupiedMinutes <= 15 || room.meetingInProgress ||
        room.HasBookingWithin(10))
        return Result::Skipped;

    for (const Node* p = head; p; p = p->next) {
        const Device& device = *p->data;
        if (device.id != room.projectorId)
            continue;
        if (!device.online || device.busy || device.readOnly)
            return Result::NotAllowed;

        const auto cmd = CreateCommand(device.id, CommandType::PowerOff);
        auto pending = RegisterReply(cmd.id);
        if (!worker.Post(cmd))
            return Result::SendFailed;
        if (!pending.WaitFor(timeout))
            return Result::Timeout;
        return EvaluateResult(cmd, pending.Get());
    }
    return Result::NotFound;
}
```

### 重构后，看一个函数就能确认自动关机的条件

```cpp
Result ManageEnergySaving(const Room& room)
{
    if (!ShouldTurnOffProjector(room))
        return Result::Skipped;

    return TurnOffProjector(room.projectorId);
}

bool ShouldTurnOffProjector(const Room& room)
{
    return room.unoccupiedMinutes > 15
        && !room.meetingInProgress
        && !room.HasBookingWithin(10);
}
```

现在只看 `ShouldTurnOffProjector` 就能确认时间边界。即使房间已经空了 20 分钟，只要 5 分钟后有预约，本轮就跳过，连设备也不会查找。手动关机可以复用 `TurnOffProjector`，无需经过自动节能判断。

这个教学示例省略了声明和关机实现。[完整示例](references/cpp-examples.md)展示了如何保留设备检查、先登记回执再发送、超时处理和原有的短路求值顺序。

### Skill 如何判断该不该拆函数？

| 阅读代码时的问题 | 处理原则 |
| --- | --- |
| 这次操作先做什么，何时结束？ | 让入口保留关键决策，把设备遍历、通信和等待放在对应操作中。 |
| 哪些条件决定结果？ | 首条命中、分段计算、规则叠加分别表达，写清优先级和边界。 |
| 谁负责维护状态约束？ | 把因同一条规则而变化的数据和行为放在一起。 |
| 拆分后是否更容易理解？ | 如果拆分只增加跳转，就把紧密相关的步骤留在一起。 |
| 改完还能保持原来的行为吗？ | 对照正常、边界和失败路径，核对返回值、状态、调用次数与副作用顺序。 |

[核心规则](SKILL.md) · [跨语言示例](references/cross-language-examples.md) · [领域建模](references/domain-modeling.md) · [异步流程](references/async-flow.md) · [编程范式](references/programming-paradigms.md) · [评审指南](references/review-signals.md)

## 连续五轮需求变更后，代码有什么不同？

**四次实验中，使用 Skill 组的单函数认知复杂度峰值在绝大多数变更中更低。** 每组沿用同一会话、全程使用 Skill 时，GPT-6.3 Astra（High）和 DeepSeek Flash 都是 15/15 次更低，累计增删行数分别增加 41.9% 和 80.5%。只在初版使用、逐轮更换会话时，GPT 的改动量减少 10.5%，DeepSeek 增加 55.8%。

三个 C++17 项目分别是双仓订单、智能快递柜和库存管理。每个项目从初版 R0 开始，连续变更五轮（R1–R5）。每行只比较同一次实验中的两组，箭头表示「全程不使用 Skill → 按该行设置使用 Skill」。首次通过和增删行数均只计五轮变更。

| 模型与实验报告 | 实验组使用阶段 | 维护会话 | 认知峰值更低 | 首次通过（共 15 次） | 累计增删行数 | AI 盲读正确（共 60 题） |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| [GPT-6.3 Astra（High）](benchmarks/README.md) | 仅 R0 | 每轮更换 | 15/15 | 15 → 15 | 210 → 188（−10.5%） | 60 → 60 |
| [DeepSeek Flash](benchmarks/deepseek-handoff/README.md) | 仅 R0 | 每轮更换 | 14/15 | 14 → 14 | 215 → 335（+55.8%） | 59 → 60 |
| [GPT-6.3 Astra（High）](benchmarks/gpt-continuous/README.md) | 全程 R0–R5 | 每组沿用同一会话 | 15/15 | 15 → 15 | 136 → 193（+41.9%） | 59 → 59 |
| [DeepSeek Flash](benchmarks/deepseek/README.md) | 全程 R0–R5 | 每组沿用同一会话 | 15/15 | 15 → 15 | 261 → 471（+80.5%） | 59 → 59 |

四次实验的各组最终都通过了全部变更验收。盲读只测独立 AI 会话能否从终版源码预测程序输出，现有结果不足以判断真人阅读是否更快。

### 仅初版使用 Skill · 每轮由新会话接手

GPT 和 DeepSeek 使用相同的维护题面、公开测试和隐藏验收，各自从本模型生成的初版出发。下表按「初版 → 终版」列出 clang-tidy 测得的单函数认知复杂度峰值。数值越高，表示最复杂的函数中有更多打断线性阅读的控制流程或更深的嵌套。

| 项目 | GPT · 不使用 | GPT · 仅初版使用 | DeepSeek · 不使用 | DeepSeek · 仅初版使用 |
| --- | ---: | ---: | ---: | ---: |
| 双仓订单 | 39 → 47 | 27 → 27 | 122 → 181 | 10 → 11 |
| 智能快递柜 | 17 → 25 | 11 → 14 | 33 → 59 | 27 → 61 |
| 库存管理 | 11 → 25 | 7 → 21 | 26 → 51 | 3 → 10 |

#### GPT-6.3 Astra（High）

![GPT 三个项目逐轮的单函数认知复杂度峰值，三个项目终版均以仅初版使用组更低。](benchmarks/complexity.svg)

双仓订单先后增加了会员叠券、部分取消、逾期关单、运费退款和人工恢复退款。五轮后，实验组峰值回到初版的 27。库存管理两组的峰值都增加了 14，终版差距全部来自初版。累计增删行数的差异也集中在个别变更上，去掉差额最大的一次后，两组分别为 180 和 181 行。

[GPT 实验报告与复核方法](benchmarks/README.md) · [订单对照组源码](benchmarks/order/without/R5.cpp) · [订单实验组源码](benchmarks/order/with/R5.cpp)

#### DeepSeek Flash

![DeepSeek 仅初版使用 Skill。订单和库存的峰值持续更低，快递柜在第五轮反超对照组。](benchmarks/deepseek-handoff/complexity.svg)

**唯一的反例是快递柜第五轮。** 新需求要求某个格口卡住后，跳过所有同尺寸格口。[对照组](benchmarks/deepseek-handoff/locker/without/R5.cpp)记录故障尺寸，选格时跳过。[仅初版使用组](benchmarks/deepseek-handoff/locker/with/R5.cpp)在回执处理循环里先查故障格口，再遍历同尺寸格口。`dispatch` 的嵌套达到 7 层，峰值从 35 升至 61，超过对照组的 59。

订单 R2 的首次隐藏验收发现两组都有同一个错误。部分取消后再整单取消，会重复退还已取消商品的款项。两组收到反例后都修复了这个问题。实验组多增删的 120 行中，97 行来自快递柜 R1 和库存 R4。

[DeepSeek 逐轮换会话报告与改动量曲线](benchmarks/deepseek-handoff/README.md) · [逐轮源码与指标](benchmarks/deepseek-handoff/snapshots.csv) · [盲读判卷](benchmarks/deepseek-handoff/readings.csv)

### 全程使用 Skill · 每组沿用同一会话

每种模型各开两个独立会话，每个会话依次完成三个项目从 R0 到 R5 的 18 项任务。一个会话全程使用同一份 99 行 Skill，另一个全程禁用。四个编写会话都首次通过了全部 15 次后续变更验收。

#### GPT-6.3 Astra（High）

![GPT 全程使用 Skill。订单终版峰值为 39 与 21，快递柜为 49 与 16，库存为 27 与 13。](benchmarks/gpt-continuous/complexity.svg)

| 项目 | 不使用 Skill · R0 → R5 | 全程使用 Skill · R0 → R5 | 五轮累计增删行数（不使用 / 全程使用） |
| --- | ---: | ---: | ---: |
| 双仓订单 | 31 → 39 | 21 → 21 | 56 / 72 |
| 智能快递柜 | 30 → 49 | 11 → 16 | 34 / 61 |
| 库存管理 | 23 → 27 | 5 → 13 | 46 / 60 |

**快递柜的峰值差距最大。** [对照组](benchmarks/gpt-continuous/locker/without/R5.cpp)在 `dispatch` 中选格、发送、重试并处理回执。[全程使用组](benchmarks/gpt-continuous/locker/with/R5.cpp)用 `candidates` 选格，`sendAndWait` 匹配回执，`dispatch` 决定重发或换格。单函数认知复杂度峰值从 49 降至 16，全文件分支量估计却从 28 增至 30。

三个项目终版合计有 11 / 27 个具名函数，五轮累计增删 136 / 193 行。这里能观察到单个函数承担的判断减少，维护改动量增加。

[GPT 全程使用报告与改动量曲线](benchmarks/gpt-continuous/README.md) · [逐轮源码与指标](benchmarks/gpt-continuous/snapshots.csv) · [盲读判卷](benchmarks/gpt-continuous/readings.csv)

#### DeepSeek Flash

![DeepSeek 全程使用 Skill。订单终版峰值为 165 与 12，快递柜为 93 与 40，库存为 59 与 10。](benchmarks/deepseek/complexity.svg)

| 项目 | 不使用 Skill · R0 → R5 | 全程使用 Skill · R0 → R5 | 五轮累计增删行数（不使用 / 全程使用） |
| --- | ---: | ---: | ---: |
| 双仓订单 | 122 → 165 | 10 → 12 | 79 / 125 |
| 智能快递柜 | 33 → 93 | 27 → 40 | 120 / 247 |
| 库存管理 | 26 → 59 | 3 → 10 | 62 / 99 |

订单终版的峰值相差 153。[对照组](benchmarks/deepseek/order/without/R5.cpp)把事件处理集中在 `simulate` 中，[全程使用组](benchmarks/deepseek/order/with/R5.cpp)把付款、取消、退货和退款恢复等操作拆开。两版分别有 1 个和 26 个具名函数，全文件分支量估计为 92 和 87。峰值差异主要来自分支在函数之间的分布。

[DeepSeek 全程使用报告与改动量曲线](benchmarks/deepseek/README.md) · [逐轮源码与指标](benchmarks/deepseek/snapshots.csv) · [盲读判卷](benchmarks/deepseek/readings.csv)

**结论的边界**　每个项目每组只有一条连续演化路径，五轮结果相互依赖。两次 GPT 实验分别生成初版，两次 DeepSeek 实验共享初版。从逐轮换会话到持续会话，Skill 使用阶段也同时改变，无法单独估计持续使用 Skill 的作用。持续会话的计时包含隐藏验收，逐轮换会话的计时不含，不能据此给模型排名或断定维护更快。

## Skill 最佳实践自评

下表保留引入 DeepSeek 实验前的自评分数。现在两个模型都已完成仅初版使用 Skill 的对照，独立重复和自动触发测试仍待开展。

| 公开指南 | 初次自评 | 初评时主要待验证项 |
| --- | ---: | --- |
| [Anthropic · Skill authoring best practices](https://platform.claude.com/docs/en/agents-and-tools/agent-skills/best-practices) | **8 / 10** | 跨模型有效性 |
| [OpenAI · Build skills](https://learn.chatgpt.com/docs/build-skills) 和 [Testing Agent Skills Systematically with Evals](https://developers.openai.com/blog/eval-skills/) | **7 / 10** | 不适用场景说明、自动触发与误触发 |

评分由项目自行选取检查项并等权计分。两家均未为本项目评分或认证。每项满足得 2 分，部分满足得 1 分，缺少实现或验证证据得 0 分。未验证项不代表已观察到失败。

<details>
<summary>展开查看 10 个检查项和评分依据</summary>

| Anthropic 指南检查项 | 分数 | 依据 |
| --- | ---: | --- |
| 简洁性 | 2 | [SKILL.md](SKILL.md) 共 99 行，集中描述判断和执行步骤。 |
| 渐进式披露 | 2 | [六份参考文档](references)按问题选读。 |
| 指令自由度 | 2 | 按风险和项目惯例选择处理方式，允许保留紧密相关的步骤。 |
| 描述与适用范围 | 2 | 元数据列出目标任务、典型代码问题和适用场景。 |
| 跨模型实测 | 0 | 初评时仅有 GPT 数据。后续已补充 [DeepSeek 同一维护流程的对照](benchmarks/deepseek-handoff/README.md)。 |

| OpenAI 指南检查项 | 分数 | 依据 |
| --- | ---: | --- |
| 职责聚焦 | 2 | 围绕业务代码的可读性和可维护性。 |
| 执行步骤 | 2 | 分别说明新写、重构、评审的输入、步骤和交付要求。 |
| 验证条件 | 2 | 要求核对行为等价、边界和副作用，附有[可复核实验](benchmarks/README.md)。 |
| 触发边界 | 1 | 描述说明了适用情形，尚未明示何时跳过。 |
| 自动选择测试 | 0 | 已准备[正反用例](benchmarks/routing.md)，尚无完整的自动触发实测记录。 |

</details>
