# Step M6 第 4～6 轮整改、同版切流与独立 L2 终审通过归档

- **任务编号**：Step M6（`HK-CORE-007` + `HK-CORE-011`）
- **归档轮次**：第 4 轮（`REJECTED`）、第 5 轮（`REJECTED`）、第 6 轮第 1～8 批（最终独立 L2 **`APPROVED`**）
- **审核等级**：`Review Tier: L2`（适用 `HK-CORE-010` 单机口径）
- **终审日期**：2026-12-29；分支 `codex/architecture-eval`，M5 基线 `21ded6f`
- **终审结论**：**`APPROVED`**。`M6-R1-01 / 02 / 03 / 04 / 06` 全部核销为 `RESOLVED`（`M6-R1-05` 与 `M2-D04` 维持 `RESOLVED`）；2026-12-26 首次主树拆旧的历史时序缺证事实如实独立保留、不作追认。
- **核心复验指标**：冻结同版候选 `297` 份文件汇总 SHA-256 `16794eb4c918042c7fc69f413a1cac4f74cc384580b71d97e322679b16e51d9a`；`8.3` 拆旧前隔离先验 `516/516` 全绿（含 8 项 `Pair.*`）；`8.4` 同副本移除 64 旧核 + 3 份 Pair 探针并还原 `HeroKillTests.Build.cs`，拆后双树 297 文件 100% 字节一致；独立 L2 复跑主树与隔离副本均 `508/508` 全绿（483 基线 0 缺失 + 25 项增量，含 `S19B.Fuzz`、10 万次移牌守恒、3500bp 10 万次 5σ `35153`、`M6.Bench`、`KP08` 与热路径零 `UObject`）；`StaticGuard` `286` 文件 `ERROR 0 / WARN 0 / INFO 13`，`Kernel/` 全 `77` 文件 `< 800` 行（最长 `HKBattleFlowKernel.h` `798` 行）。
- **未验证边界与延期**：仅限本机 Windows UE 5.4.3 无头内核及隔离 SQLite；正式 UI、AI 整局、完整正式内容与 Shipping 打包未验。有效延期项保留在活动区 [`DEFERRED.md`](../../DEFERRED.md)（`M5-R1-03`、`M5-R8-10`、`M2-D05`）。
- **原始文件**：[`STATUS.md`](STATUS.md)、[`REVIEW.md`](REVIEW.md)、[`IMPLEMENTATION.md`](IMPLEMENTATION.md)、[`DEFERRED.md`](DEFERRED.md)、[`M6_R6_B8_Evidence/`](M6_R6_B8_Evidence/)（关联复盘底账保留于 `CRDocs/M6_R4_TRACE.md` 与 `CRDocs/M6_R5_*.md` 以维持 `PlanDocs/HK-CORE-011` 引用有效）。
- **检索关键词**：Step M6、HK-CORE-007、HK-CORE-011、174 原名、1A～7A、原例 69、Pair 差分、164 目录符号、P02 漏斗、同版切流、拆旧、516/516、508/508、APPROVED。
