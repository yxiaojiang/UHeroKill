# CRDocs 历史审核索引

活动区只保留当前任务最近 3 轮交接；超过 3 轮的完整审核证据进入本目录。每个归档目录使用“日期_任务或阶段_审核内容概要”命名，并包含自己的 `INDEX.md`。

| 归档目录 | 内容 | 查找入口 |
| --- | --- | --- |
| `2026-12-13_Step05_PCG32随机源拒绝采样与三路流隔离审核` | Step 05（实现固定版本纯整数 PCG32 随机源、拒绝采样与三路流隔离，1 轮 `L2` 审核直接 `APPROVED`，Commit `becb5bd`） | [`INDEX.md`](2026-12-13_Step05_PCG32随机源拒绝采样与三路流隔离审核/INDEX.md) |
| `2026-12-13_Step04_HeroKillData模块与JSON整批原子校验审核` | Step 04（建立 `HeroKillData` 模块，实现 JSON 无损严格整数与整批原子校验，3 轮 `L2` 审核最终 `APPROVED`，Commit `b8a26a6`） | [`INDEX.md`](2026-12-13_Step04_HeroKillData模块与JSON整批原子校验审核/INDEX.md) |
| `2026-12-13_Step03_花色颜色点数与卡牌牌表纯C++模型审核` | Step 03（定义花色、颜色、点数与卡牌/牌表静态纯 C++ 模型，1 轮 `L2` 审核直接 `APPROVED`，Commit `41ffaa3`） | [`INDEX.md`](2026-12-13_Step03_花色颜色点数与卡牌牌表纯C++模型审核/INDEX.md) |
| `2026-12-13_Step02_四类清单Schema与最小基准夹具审核` | Step 02（冻结四类清单 Schema、最小基准 JSON 与测试夹具，2 轮 `L1` 审核最终 `APPROVED`，Commit `0b8a3eb`） | [`INDEX.md`](2026-12-13_Step02_四类清单Schema与最小基准夹具审核/INDEX.md) |
| `2026-12-13_Step01_工程骨架与构建面板审核` | Step 01（UE 5.4.3 工程骨架、构建面板修复与无头测试闭环，3 轮 `L1` 审核最终 `APPROVED`，Commit `7987b25`） | [`INDEX.md`](2026-12-13_Step01_工程骨架与构建面板审核/INDEX.md) |

## 检索规则

1. 先看活动区 `STATUS.md` 的当前任务和最近 3 轮表格。
2. 需要旧问题的完整证据、原始命令或逐项复核时，进入对应归档目录的 `INDEX.md`，再按任务编号和标题定位。
3. 后续归档目录继续使用 `YYYY-MM-DD_<任务或阶段>_<审核内容概要>`，禁止使用无意义的 `archive-1`、`old` 等名称。
