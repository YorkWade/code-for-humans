# 会议室自动节能的 C++ 示例

## 目录

- [从一段混杂的代码中找出主题](#从一段混杂的代码中找出主题)
- [让入口只讲节能流程](#让入口只讲节能流程)
- [在关机操作中保留重要分支](#在关机操作中保留重要分支)
- [从调用处看函数命名](#从调用处看函数命名)
- [哪些代码值得留在一起](#哪些代码值得留在一起)
- [评审示例](#评审示例)
- [重构时的行为对照](#重构时的行为对照)

以下片段省略类型和辅助函数声明。连续无人时长按整数分钟记录。会议室信息取自同一次检查，设备记录在操作期间有效。这里把设备作为只读记录，保留独立的 `CanPowerOff` 判断。若项目已有设备实体，且在线、空闲、可写是通用的关机许可条件，可由实体自身回答。

| 职责 | 会议室节能示例 |
| --- | --- |
| 业务流程 | 检查节能条件，跳过本轮或发起关机，返回结果。 |
| 业务逻辑 | 根据连续无人时长、会议和预约判断是否应该关机。 |
| 控制机制 | 查找设备、登记回执、投递消息、等待通知。 |

## 从一段混杂的代码中找出主题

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

读者刚核对完会议预约，马上要追踪链表指针，随后又要理解线程通信。先给这三段起标题，再确定哪些标题需要出现在业务入口。

## 让入口只讲节能流程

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

连续无人 20 分钟，5 分钟后有预约。只看这两个函数就知道应跳过本轮，连设备也不必查找。手动关机入口完成自身权限检查后，可以共用关机动作，无需满足节能条件。

原代码只在连续无人超过 15 分钟且没有会议进行时调用 `HasBookingWithin`。重构后仍通过短路求值保留这一顺序，避免把预约查询提前到每轮检查的开头。

## 在关机操作中保留重要分支

```cpp
Result TurnOffProjector(int id)
{
    const Device* device = FindDevice(id);
    if (!device)
        return Result::NotFound;
    if (!CanPowerOff(*device))
        return Result::NotAllowed;

    const auto cmd = CreateCommand(device->id, CommandType::PowerOff);
    return SendAndWaitForResult(cmd);
}

bool CanPowerOff(const Device& device)
{
    return device.online && !device.busy && !device.readOnly;
}

Result SendAndWaitForResult(const Command& cmd)
{
    auto pending = RegisterReply(cmd.id);
    if (!worker.Post(cmd))
        return Result::SendFailed;
    if (!pending.WaitFor(timeout))
        return Result::Timeout;
    return EvaluateResult(cmd, pending.Get());
}
```

`FindDevice` 保持原有的首个匹配语义。设备忙时，节能规则可能成立，设备仍不允许操作。`!device` 已经清楚，包装成 `IsDevicePointerNull` 没有增加信息。`CanPowerOff` 虽然只有一行，却给三个条件共同表达的关机许可规则起了名字。

先登记回执再投递消息，保留快速回执的接收机会。等待对象在所有退出路径上沿用原有的清理约定。`EvaluateResult` 核对本次命令和设备的最终回执。超时只表示未及时取得结果，不能据此自动重发。

## 从调用处看函数命名

- `TurnOffProjector`、`FindDevice` 说清了动作和对象。`ProcessStep2` 只描述步骤编号，`SearchList` 只描述查找方式。
- `ShouldTurnOffProjector` 表达节能需要，`CanPowerOff` 表达关机许可，`SendAndWaitForResult` 提醒调用者会阻塞等待，`EvaluateResult` 判定本次结果。
- 若接口只发送命令，可命名为 `SendCommand`。若还会等待回执，`SendAndWait` 更准确。单独等待可用 `WaitForReceipt`。
- 若操作会启动设备并等待就绪，`StartAndWaitUntilReady` 能提醒调用者它会改变状态并阻塞。`IsDeviceReady` 容易让人以为它只读取状态。

## 哪些代码值得留在一起

每个样本代表一分钟，按时间从早到晚排列，`true` 表示有人。

```cpp
int CurrentVacantMinutes(const std::vector<bool>& occupied)
{
    int minutes = 0;
    for (auto it = occupied.rbegin(); it != occupied.rend(); ++it) {
        if (*it)
            break;
        ++minutes;
    }
    return minutes;
}
```

倒序、遇人停止、逐分钟累加，三者合起来表达“截至当前连续无人多久”。拆成三个函数会让读者来回拼接规则。用“先无人 8 分钟、有人 1 分钟、再无人 9 分钟”检查，结果应为 9 分钟。

## 评审示例

| 位置 | 发现的特征 | 阅读影响 | 修改建议 | 行为保持 |
| --- | --- | --- | --- | --- |
| 重构前 `ManageEnergySaving` 中的设备查找 | 逐个访问链表节点 | 读者要先理解存储结构才能继续读关机流程 | 提取 `FindDevice` | 返回首个匹配项，未找到时不发命令 |
| `CurrentVacantMinutes` | 倒序、遇人停止、计数 | 连起来正好说明“截至当前连续无人多久” | 保留原样 | 只统计末尾连续无人时段 |

## 重构时的行为对照

假设未提及的其他条件均满足。

| 场景 | 应保留的行为 |
| --- | --- |
| 恰好无人 15 分钟，或仍在开会 | 跳过，预约和设备查找都不调用 |
| 无人 20 分钟，5 分钟后有预约 | 查询预约一次，跳过设备查找 |
| 无人 16 分钟，无会议和近期预约 | 先查预约，再查设备，各一次 |
| 找不到设备或设备忙 | 分别返回未找到或不允许，均不发命令 |
| 投递失败 | 直接返回发送失败，不进入等待 |
| 回执在投递后、等待前到达 | 仍能取得并核对本次回执 |
| 等待超时 | 返回超时，投递次数保持为一次 |
| 收到其他设备的成功回执 | 不得将其判为本次成功 |
