# 双仓订单与售后

用 C++17 实现 order.hpp 中的 simulate，纯内存、单订单，调用之间互不影响。价格单位为分。返回建单后及每一条事件处理后的完整快照（共事件数加一），result 即本步审计结论，每步重新赋值。不得依赖外部服务、系统时间或随机数。

## 数据与建单
- 两种商品编号 0、1，两仓编号 0、1，stock[仓][商品] 是可售库存，held 同下标表示预占。qty 各为 0..12，至少一件，单价 1..100000，库存各为 0..20，券额 0..200000，deadline 1..1000。输入保证上述范围。事件时间 0..100000 非递减，id 为正数。sku、count、cents 可能不合法，sku 范围 -1..2，count 范围 -1..30，cents 范围 -1..3000000。各事件只看指定字段。
- 任一商品总库存不足，建单 Invalid / Rejected。保留原 stock，其余字段取 View 默认值。此后第一次见到的事件一概 Ignored。库存足够则 Waiting / Created，按每种商品先仓 0 再仓 1 预占，从 stock 转入 held。
- 原价总额 G。三种优惠互斥取最大，会员优惠为 G 的 10% 向下取整，G≥10000 满减 1500，G≥5000 才可用券额。discount 不超过 G。净货款 N=G-discount，N≥8000 免运费，否则 freight=500。due=N+freight。建单后上述三个快照金额永久不变。
- 按商品 0 再商品 1 展开各件，F(x)=floor(N*x/G)，x 为原价前缀和。一件应退货款是它前后两个前缀的 F 值之差。保留定价，不因取消或退货重算阶梯。中间乘积用 64 位。

## 事件
先检查 id，重复 id 一律 Duplicate 且其他状态完全不动。首次出现就记录，即使被忽略。下列条件满足时 result 为 Accepted，否则 Ignored 且业务状态完全不动。没有隐含计时器，只有下述事件会改变状态。
- Pay 只看 cents，须正好等于 due 且未收款。Waiting 时收款并变 Paid，即使时间已过 deadline 但未收到超时 Tick 也照收。Closed 时允许首次足额迟到付款，保持 Closed，记 collected 并应退全部实收。其他阶段忽略。
- Tick 在 Waiting 且 time≥deadline 时关闭，归还所有 held。也用于下面的退款重试。Cancel 在 Waiting 或 Paid 时关闭并归还所有 held，已发货部分照旧。即使已发完也允许关单。Closed 不得再发货。
- Ship 只限 Paid。sku 有效，count>0 且不超过该商品剩余 held 时，按仓 0 再仓 1 消耗 held，累加 shipped。不再改变 stock，不自动关单。数量不合法时整笔忽略。
- Return 适用于 Paid 或 Closed。sku 有效且 0<count≤shipped[sku]-returned[sku]，累加 returned，该数量加回仓 0 可售库存。shipped 是累计发货量，永不减少。每种商品按原始件序从前往后发货，退货也按发货顺序。

## 退款与补偿
- claim 表示累计应退总额，包含已退。未收款为零。已收款时累计所有退货的货款及所有被取消的未发货件货款。每个商品未发货取消从末尾算。仅在已收款、已关闭且从未发过货时退运费。迟到付款同此规则。
- refunded 为累计实退。差额 claim-refunded 从零变正立即发起退款，attempts=1、retryAt=-1。待退期间追加金额并入同一笔，保留尝试次数和等待时点，不重置。状态由快照这些字段表达，无真实网络。
- 有差额且 retryAt=-1 表示正在处理。此时 Success 将 refunded 更新到 claim，attempts 清零，retryAt 仍为 -1。Fail 时若 attempts 为 1 或 2 则设置 retryAt=time+5*attempts。第 3 次失败则 retryAt=-2，保留 attempts=3，进入人工处理，本题不再自动处理该笔。
- retryAt≥0 且 time≥retryAt 的 Tick 触发重试，attempts 加一，retryAt 恢复 -1。等待重试或人工处理时的 Fail、Success 忽略，已满足条件的退货仍可继续累加。各类退款事件不看 cents、sku 或 count。
