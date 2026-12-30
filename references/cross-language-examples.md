# 同一条预约取消规则的不同表达

对已有预约，只有待确认状态允许取消。成功后状态为已取消，拒绝时原状态不变。对成功结果再次取消应被拒绝。先看调用方需要原地修改、返回新值，还是持久化变更。下列接口展示不同契约，移植时保留目标项目的约定。

## 目录

- [C 的模块操作](#c-的模块操作)
- [C++ 的实体方法](#c-的实体方法)
- [Python 的不可变记录](#python-的不可变记录)
- [TypeScript 的异步边界](#typescript-的异步边界)
- [Go 的显式错误](#go-的显式错误)
- [验证重点](#验证重点)

## C 的模块操作

调用方提供有效的可写指针并拥有记录。模块函数负责检查和原地更新，不分配新记录。

```c
#include <stdbool.h>
typedef enum { PENDING, CONFIRMED, CANCELLED } State;
typedef struct { State state; } Booking;

bool booking_try_cancel(Booking *booking) {
    if (booking->state != PENDING)
        return false;
    booking->state = CANCELLED;
    return true;
}
```

## C++ 的实体方法

实体决定是否允许取消并维护状态。调用方只在转换成功时保存。返回值表示是否获准取消。示例约定保存失败时抛出异常，事务和失败后的对象恢复由调用方负责。

```cpp
enum class State { Pending, Confirmed, Cancelled };

class Booking {
public:
    explicit Booking(State initial) : state_(initial) {}
    State Status() const { return state_; }

    bool TryCancel() {
        if (state_ != State::Pending)
            return false;
        state_ = State::Cancelled;
        return true;
    }

private:
    State state_;
};

template<class Store>
bool CancelAndSave(Booking& booking, Store& store) {
    if (!booking.TryCancel())
        return false;
    store.Save(booking);
    return true;
}
```

## Python 的不可变记录

原记录不可变，调用方接收返回的新状态。拒绝时返回原记录。

```python
from dataclasses import dataclass, replace

@dataclass(frozen=True)
class Booking:
    state: str

def try_cancel(booking: Booking) -> tuple[Booking, bool]:
    if booking.state != "pending":
        return booking, False
    return replace(booking, state="cancelled"), True
```

## TypeScript 的异步边界

只有允许时才提交变更。等待保存完成后再报告成功，失败沿原 Promise 传播。示例假设调用方已处理并发冲突。

```typescript
type Booking = Readonly<{ state: "pending" | "confirmed" | "cancelled" }>

async function cancelAndSave(
    booking: Booking,
    save: (next: Booking) => Promise<void>
): Promise<boolean> {
    if (booking.state !== "pending") return false
    await save({ ...booking, state: "cancelled" })
    return true
}
```

## Go 的显式错误

调用方持有有效指针。接收者方法原地更新，业务拒绝用可识别的错误返回。

```go
package booking

import "errors"

var ErrNotPending = errors.New("booking is not pending")

type Booking struct{ state string }

func (b *Booking) Cancel() error {
    if b.state != "pending" {
        return ErrNotPending
    }
    b.state = "cancelled"
    return nil
}
```

## 验证重点

三种初始状态分别尝试两次，第二次使用第一次操作后的状态。核对允许和拒绝时的返回值、状态、原记录是否改变，以及保存次数。异步接口再检查保存尚未完成和保存失败两条路径。
