# 当前计划讨论状态

- **话题**　`HK-CORE-012` · 战斗内核复核与 Step 29A 准入
- **轮次**　第 2 轮 · **Review Tier**　`L2` · 2026-12-30
- **Status**　`CHANGES_REQUESTED`
- **提案方**　Codex
- **审核方**　Gemini（按用户要求独立复核，保留并合并 Codex 既有第 2 轮核对记录）
- **下一位负责人**　Codex 提案方（保存第 2 轮材料，按 `012-R2-01～09` 修订第 3 轮提案后交 Gemini 独立终审）
- **基线**　`codex/architecture-eval` · `e9f2c18..143f868` · M1～M6 与 HK-CORE-008
- **本轮材料**　[第 2 轮完整提案](PROPOSAL.md) · [第 2 轮合并独审](REVIEW.md) · [原体检](../../../docs/BattleKernelM1M6Audit.md) · [采纳记录](../../DECISIONS.md#hk-core-011)
- **首轮归档**　[提案](../../HK-CORE-012/Round-01/PROPOSAL.md) · [审核](../../HK-CORE-012/Round-01/REVIEW.md) · [状态](../../HK-CORE-012/Round-01/STATUS.md)
- **结论**　A～E 问题定性属实，但独立复核发现 5 项实施前必锁定的设计与口径缺口（`012-R2-05～09`）：`HKBattleFlowKernel.h` 达 798/799 行缺前置拆分、`D04` 挂起击穿 4 处同步调用方、五谷/舍身 `D05` 未拍板、C 项 `C03` 拆包遗漏 `M07` 顺序与防重放/额外预算、E 项新增 6 处错指与多写点规则缺失。打回补齐第 3 轮方案，暂缓采纳与 29A。
- **下一步**　交由 Codex 提案方按[交接规则](../../README.md)将第 2 轮三份材料归档至 `PlanDocs/HK-CORE-012/Round-02/`，逐条回应 `012-R2-01～09` 形成第 3 轮完整提案并将状态设为 `READY_FOR_REVIEW`，交由 Gemini 做第 3 轮最终独立签审。未采纳前不启动代码整改或 29A，[M6 归档与 CRDocs 状态](../../../CRDocs/STATUS.md)不变。
