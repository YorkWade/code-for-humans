# Code for Humans

**让读代码的人一眼看懂业务流程，改规则的人知道从哪里下手。**

Code for Humans 是一个用于编写、重构和评审业务代码的 Agent Skill。它帮助 AI 把业务决策、状态变化和技术细节放在合适的位置，减少理解一次操作时需要追踪的分支和跳转。

[开始使用](#开始使用) · [C++ 重构示例](#一条节能规则应该写在哪里) · [对照实验](#连续五轮需求变更后代码有什么不同) · [最佳实践自评](#skill-最佳实践自评)

## 一条节能规则应该写在哪里？

会议室连续无人超过 15 分钟、没有正在进行的会议，且未来 10 分钟内没有预约时，自动关闭投影仪。

假设现在要**把无人时间从 15 分钟改成 30 分钟**。你需要读多少代码才能确定这次修改会影响什么？

### 重构前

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

### 按 Skill 的原则重构后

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

**在三个 C++17 项目的 15 次配对比较中，初版使用 Skill 的一组，每轮变更后的单函数认知复杂度峰值都更低。** 两组功能验收和 AI 盲读均为满分，维护总用时接近。

每个项目从相同的初始材料和需求出发，各生成两份初版。只有一组在编写初版时使用 Skill。之后每轮都由新的 AI 会话接手上一轮通过验收的代码，**两组后续维护和盲读均不使用 Skill**。这样可以观察初版结构在后续需求变化中的影响。

![三组 C++17 项目从初版到第五轮的单函数认知复杂度峰值。橙色虚线为不使用 Skill，绿色实线为使用 Skill。](benchmarks/complexity.svg)

R0 是初版，R1 至 R5 是五轮连续需求变更。下表中认知复杂度取 clang-tidy 测得的单函数最高值，圈复杂度取 Lizard 测得的单函数最高值。终版降幅以不使用 Skill 组的终版为基准。

| 业务场景 | 不使用 Skill · 认知 R0 → R5 | 使用 Skill · 认知 R0 → R5 | 终版认知降幅 | 终版圈复杂度（不使用 / 使用） |
| --- | ---: | ---: | ---: | ---: |
| [双仓订单](benchmarks/order) | 39 → 47 | 27 → 27 | **42.6%** | 37 / 25 |
| [智能快递柜](benchmarks/locker) | 17 → 25 | 11 → 14 | **44.0%** | 13 / 11 |
| [库存管理](benchmarks/rose) | 11 → 25 | 7 → 21 | **16.0%** | 18 / 16 |

双仓订单先后增加了会员叠券、部分取消、逾期关单、运费退款和人工恢复退款。五轮后，使用 Skill 组的峰值回到初版的 27。可以直接比较两份终版的 `applyEvent` 函数。

[查看不使用 Skill 的订单实现](benchmarks/order/without/R5.cpp) · [查看使用 Skill 的订单实现](benchmarks/order/with/R5.cpp)

| 维护与理解指标 | 不使用 Skill | 使用 Skill |
| --- | ---: | ---: |
| 变更首次通过验收 | 15/15 | 15/15 |
| AI 盲读预测正确 | 60/60 | 60/60 |
| 累计增删行数 | 210 | 188 |
| AI 维护总用时 | 335.40 秒 | 334.65 秒 |
| AI 盲读总用时 | 123.33 秒 | 122.38 秒 |

**如何解读这些结果？** 库存管理两组的认知复杂度都增加了 14，终版差距来自初版。订单和库存两组各自的全文件分支量相同。排除增删量差异最大的一次变更后，累计增删行数为 180 和 181。现有数据支持这些样本的单函数复杂度峰值更低，尚不足以推断真人阅读更快或普遍节省维护时间。

三个项目各自连续演化，15 次比较存在前后依赖。本次实验仅覆盖 C++17，尚未验证跨模型效果。

[实验设计与复核方法](benchmarks/README.md) · [36 份源码与逐轮数据](benchmarks/snapshots.csv) · [201 条函数记录](benchmarks/functions.csv) · [盲读答卷](benchmarks/readings.csv)

## Skill 最佳实践自评

| 公开指南 | 项目自评 | 主要待验证项 |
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
| 跨模型实测 | 0 | 缺少不同目标模型在相同任务上的有效对照。 |

| OpenAI 指南检查项 | 分数 | 依据 |
| --- | ---: | --- |
| 职责聚焦 | 2 | 围绕业务代码的可读性和可维护性。 |
| 执行步骤 | 2 | 分别说明新写、重构、评审的输入、步骤和交付要求。 |
| 验证条件 | 2 | 要求核对行为等价、边界和副作用，附有[可复核实验](benchmarks/README.md)。 |
| 触发边界 | 1 | 描述说明了适用情形，尚未明示何时跳过。 |
| 自动选择测试 | 0 | 已准备[正反用例](benchmarks/routing.md)，尚无完整的自动触发实测记录。 |

</details>

## 开始使用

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
