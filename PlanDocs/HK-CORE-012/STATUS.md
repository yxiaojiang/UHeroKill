# HK-CORE-012｜战斗内核复核与 Step 29A 准入采纳记录

- **Status**　`ADOPTED` · 2026-12-30 · 第 3 轮 · Review Tier `L2`
- **采纳依据**　用户明确采纳[第 3 轮定稿](PROPOSAL.md)并指定审核方完成决定记录、计划更新与归档收口。[独立终审](REVIEW.md)结论为 `CONVERGED`，`012-R2-01～09` 均已实质落地。
- **执行边界**　分支 `codex/architecture-eval`，基线 `e9f2c18..143f868`（M1～M6 与 HK-CORE-008）。[采纳决定](../DECISIONS.md#hk-core-012)已同步[正式计划](../../.claude/Plan.md)（已写入面向后续执行模型的防跑偏八条铁律与四步轨道清单）及[项目简报](../../.claude/SessionBrief.md)。暂缓 `Step 29A` 正式牌表工作，保留现有统一内核 `FHKBattleFlowKernel`、M6 历史归档与 005 后续 573 行；[CRDocs 状态](../../CRDocs/STATUS.md)暂维持 `IDLE`，待用户在新会话下达开工指令后启动 `CRDocs` `L2` 按序实施。
- **保留执行提示**　`012-R3-N1` 追加摸牌（`HKStrikeResolve.cpp:82,103`）须防撑爆 800 行，且 `StepWindowFrame` 推进 `PendingDraw` 与消费回执须排在 `HKBattleFlowWindowStep.cpp:110` 发 `S08` 之前；`012-R3-N2` 群攻拆窗须明确转化/仿用 `C07/C08` 归属并验 `11.09`；`012-R3-N3` `GetActiveHarvestPool()` 返回栈顶最近已公开五谷帧引用或静态空数组引用，兼容 8 处既有测试签名；`012-R3-N4` `OpenFlowRequest` 令牌位宽越界保护须走 `SealFault` 或改为返回 `bool` 禁止静默截断；`012-R3-N5` E 项多分支期望表补齐 `G05/G07/G08/T01/H13/S02` 实发分支。详见[终审非阻塞备注](REVIEW.md#遗漏)。

| 轮次 | 提案 | 独立审核 | 采纳前交接快照 |
| --- | --- | --- | --- |
| 1 | [初稿](Round-01/PROPOSAL.md) | [首轮独审（012-R1-01～16）](Round-01/REVIEW.md) | [CHANGES_REQUESTED](Round-01/STATUS.md) |
| 2 | [二轮修订稿](Round-02/PROPOSAL.md) | [合并独审（012-R2-01～09）](Round-02/REVIEW.md) | [CHANGES_REQUESTED](Round-02/STATUS.md) |
| 3 | [三轮定稿](Round-03/PROPOSAL.md) | [独立终审（012-R3-N1～N5）](Round-03/REVIEW.md) | [CONVERGED](Round-03/STATUS.md) |

轮次快照保留当时的交接措辞。采纳仅确认整改方案与准入顺序，业务代码整改与验收另走 [CRDocs](../../CRDocs/README.md)。
