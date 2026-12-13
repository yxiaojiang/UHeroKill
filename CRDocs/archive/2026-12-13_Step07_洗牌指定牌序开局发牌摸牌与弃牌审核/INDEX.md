# 归档索引 · Step 07（2026-12-13）

- **任务编号**：Step 07（实现洗牌、测试态指定牌序、开局发牌、摸牌与弃牌）
- **审核等级**：`L2`（中等级）
- **轮次**：第 1 轮（`APPROVED`）
- **最终结论**：`APPROVED`（P0、P1、P2 均为空，对应提交 `25f5bb5`）
- **日期**：2026-12-13
- **证据边界**：Windows Editor 编译与无头纯 C++ 测试。摸牌余量不足时只交实有的牌并保持余量精确，不回收。跨末尾弃牌回收、五区隔离补摸与 10 万次压力回归留在 Step 08，发布包留在 Step 35。
- **检索关键词**：`Step 07`、`ShuffleDrawPile`、`TryInjectFixedDrawOrder`、`DealOpeningHands`、`DrawCards`、`DiscardCards`、`ShortfallNoRecycle`、`HeroKill.S07.*`

## 原始文件

- [`STATUS.md`](STATUS.md) — Step 07 收口状态与审核索引
- [`REVIEW.md`](REVIEW.md) — 第 1 轮 `L2` `APPROVED`
- [`IMPLEMENTATION.md`](IMPLEMENTATION.md) — 第 1 轮实施与自测记录
