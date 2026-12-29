# HK-CORE-011｜M6 停工复盘、等价复验与切流门禁独立复审

2026-12-29 · 第 2 轮 · Review Tier `L2` · 独立 AI 审核 · `CONVERGED`

[本轮提案](PROPOSAL.md) · [交接状态](STATUS.md) · [第 1 轮提案](../Round-01/PROPOSAL.md) · [第 1 轮双审合并稿](../Round-01/REVIEW.md) · [第 5 轮代码独审](../../../CRDocs/REVIEW.md)

## 本轮核对了什么

按 [交接规则](../../README.md)、[007 切流门禁](../../HK-CORE-007/VALIDATION.md#L90)、[008 统一状态](../../HK-CORE-008/PROPOSAL.md#L129)、[009 执行顺序](../../HK-CORE-009/PROPOSAL.md#L114)、[010 单机口径](../../HK-CORE-010/PROPOSAL.md)及[项目规则第九条](../../../.claude/Rules.md#L70)，以 `L2` 中等级标准对 [第 2 轮提案](PROPOSAL.md) 执行只读独立复审。

- **归档与边界核查**：核对 `PlanDocs/HK-CORE-011/Round-01/` 三份归档（`PROPOSAL.md`、`REVIEW.md`、`STATUS.md`），确认第 1 轮双审合并稿（含 `011-R1-01`～`06`）完整保存，相对路径均已同步调整；运行脚本校验本轮 `PROPOSAL.md`（80 链）、`STATUS.md`（8 链）及第 1 轮三份归档（34/75/5 链）全部 0 断链；确认 `PROPOSAL.md` 具备全部 7 个规范二级标题；检查工作树时间戳与 `git status`，确认 `Source/`、`CRDocs/`、`.claude/` 未被本轮修改。
- **逐条回应与新增源码事实反查**：逐条对照 [第 1 轮双审合并稿](../Round-01/REVIEW.md) 的 `011-R1-01`～`06`，反查本轮提案正文各对应章节；独立核对本轮新增引用的源码行号与原例公式，包括 `git show 21ded6f:Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp`（L825～900 种子派生与轮/步上限）、[HeroKillM6PairProbe.cpp](../../../../HeroKill_M6R5_20261227_105803/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp#L565-L605)（终局分支前 `DrawPile` 比较）、[HKSpecialInteractionFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L295-L335)、[HKLoadoutFlow.cpp](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L425-L475)、[HKBattleFlowTurns.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L1-L40)、[HKBattleFlowKernel.cpp](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L58-L230) 及 [DECISIONS.md](../../DECISIONS.md#L204-L289) 的 `HK-CORE-007` 量化性能阈值。本轮未编译、未运行 UE、未改业务代码或提案。

## 属实

- **第 1 轮归档与本轮格式完整。** `HK-CORE-011/Round-01/` 完整保存了第 1 轮提案、双审合并审核与状态；全部 202 条跨文件链接零断链；本轮未越界改动代码、测试、CRDocs 或正式计划。
- **新增源码引用与原例公式全部核实准确。**
  - `21ded6f` 的 `HeroKillS19BFuzzTest.cpp` L850～866 确为三组基种子 `{20261213, 20261214, 20261215}` 各 10 局、局种子 `BaseSeed ^ ((MatchIndex + 1) * 0x9E3779B97F4A7C15ULL)`、前 20 局 `MaxRounds = 12`、后 10 局 `Snapshot.MaxRounds`、500 步上限、PCG 流号 199 与 `MatchSeed ^ 0xA5A5A5A5A5A5A5A5ULL`。
  - [HeroKillM6PairProbe.cpp](../../../../HeroKill_M6R5_20261227_105803/Source/HeroKillTests/Private/HeroKillM6PairProbe.cpp#L586) 确已在 `if (New.GetOutcome() != EHKBattleOutcome::InProgress)`（L587）之前执行 `TestEqual(Stage, A.GetDrawPile(), B.GetDrawPile())`。提案方独立核查并更正了第 1 轮合并稿关于终局未比 `DrawPile` 的推断，该纠偏属实。
  - [HKSpecialInteractionFlow.cpp#L307](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L307)（S12 发布）、[HKLoadoutFlow.cpp#L443](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L443)（`FHKProbSourceSpec` 构造）、[HKBattleFlowTurns.cpp#L8](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L8)（`BeginFreshRootScope`）、[HKBattleFlowKernel.cpp#L198](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L198)（`SealFault`）与 [DECISIONS.md#L214](../../DECISIONS.md#L214)（`HK-CORE-007` N3 量化性能阈值 `<= 1.25x` 或 `< 5ms`、KP-01 `< 5ms`、深度 `<= 16`、根预算峰值 `<= 64/256`）均与原文一致。
- **`011-R1-01`～`06` 全部实质落地到位。**

| 编号 | 复核结论 | 落地位置与核实要点 |
| --- | --- | --- |
| `011-R1-01` | **已到位** | [PROPOSAL.md](PROPOSAL.md#L94-L105) 将同版隔离先验、同副本拆旧（移除 64 旧文件及 `HeroKillM6PairProbe.cpp`、还原 `HeroKillTests.Build.cs`）、核对拆后 `Source/`（274 份或冻结新总数）100% 字节一致、双树重编复跑全量与五项门禁（含隔离树临时索引静态检查）设为必经顺序；精确界定旧入口并核实 `HeroKill`/`HeroKillData` 无旧核依赖；历史首次切流缺证独立保留不追认，停点与恢复条件明确。 |
| `011-R1-02` | **已到位** | [PROPOSAL.md](PROPOSAL.md#L33-L47) 明确 56 应答提交后 `C14`→续体推进一次性故障点；完整落地 56 重洗三层断点修复（预览副本屏蔽 `bTestFailAfterRecycle`、`CommitDraw` 透传 `bStateMutated`、`CommitDrawCards` 遇 `!bSuccess && bStateMutated` 统一 `SealFault`、横查全部 10 处摸牌调用方确保封口即止步）；59 纳入 `L2.Partial`（乐思、实录牌顶、2 原位、封口）；61 备合法乐思；144 核 `G07/G08` 各一次、终局中断后无窗 `L09`、`L10/L11` 零次及非终局对照；56 延时补摸与 59 五参数转入兼容裁决表。 |
| `011-R1-03` | **已到位** | [PROPOSAL.md](PROPOSAL.md#L48-L61) 完整列出七项兼容裁决表（56 延时、59 参数、72 主动技意图、93 临时贡献、149 OTHER、152 同席双来源、124 后段同名辅印），逐项区分“可先验内容”与“建议裁决及获准后验收”，明确未决时暂停该分支、继续独立项，且将 124 后段与 93 分开标明并严守 `B37～40` 及原生专属限制。 |
| `011-R1-04` | **已到位** | [PROPOSAL.md](PROPOSAL.md#L62-L75) 将 69 原双席 PCG 策略（含原种子、流号 199、30% 探针、75% 出牌、全层业务游标快照、首个分歧及派生动作）与固定策略 `SeededTurns` 30 局分别交付；保留已核实的 `DrawPile` 与逐实体断言，补 15 次敌方救援与 15 局终局差异的逐种子明细、集合无重复并集闭合与判定区核对，另补扩展动作池（拆/牵/延时/判定摸牌）对照。 |
| `011-R1-05` | **已到位** | [PROPOSAL.md](PROPOSAL.md#L76-L92) 明确先补生产写点再验载荷：同步 `HKAtomicCatalog.cpp` 失效与独立核符号为统一内核真实符号；在共用窗口放弃/支付取消路径补配装概率技 P02 记账并沿 `SkillStatistics` 核落库冷读；补 S10/S11 与 Q01～05 结构化记录（且只记不触发监听不耗预算）；落地 06.02 两底牌恰好清空与决斗重复底牌保号重提、05.28 先证两次等待与提交成功、07.10 被跳席本人留置延时牌并延局验证下轮实际判定。 |
| `011-R1-06` | **已到位** | [PROPOSAL.md](PROPOSAL.md#L25-L32) 与「建议顺序」明确第 1 批动代码前先迁出 `HKBattleFlowKernel.h`（792 行）测试内联体至 `HKBattleFlowTestSupport.cpp`、迁出 `HKBattleFlowKernel.cpp`（797 行）只读查询与诊断至 `HKBattleFlowDiagnostics.cpp`；将 `StaticGuard` 与全部 `Kernel < 800` 行检查前移为每批收口必检项；第二批后按实耗与剩余工作分项校准工时且不重复计费。 |

## 不成立或说重了

无阻塞级事实错误或说重项。本轮提案对七项兼容边界均如实区分了“已批准工程/回归缺口”与“尚未证实正式对局 P0/P1”，符合 [HK-CORE-010](../../HK-CORE-010/PROPOSAL.md) 单机验收口径。

## 遗漏

无会改变下一步决策、顺序或工程门禁的实质遗漏。以下三项记为**非阻塞实施与归档备注**（不构成打回依据）：

1. **N1 · P02 共用防重机会键（第 7 批实施提示）**：[PROPOSAL.md#L80](PROPOSAL.md#L80) 提出 P02 记账沿 [HKLoadoutFlow.cpp#L443](../../../Source/HeroKillCore/Private/Kernel/HKLoadoutFlow.cpp#L443) 共用参数与机会键。核对代码见 L452 当前机会键为 `Loadout:%llu:%d`（依赖发动时递增的 `++Ctx->LoadoutRollCount`），而 [HKBattleFlowWindowStep.cpp#L335](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindowStep.cpp#L335) 的放弃/取消分支尚未进入发动递增计数。第 7 批抽取共用记账逻辑时，应改用稳定锚点（如 `WindowEventId + Cand.OpportunityKey` 或 `FactId + SourceInstanceId + SourceGeneration`）构造防重键，避免与发动计数器耦合。
2. **N2 · 扩展动作池终局弃堆基数泛化（第 6 批实施提示）**：[PROPOSAL.md#L73](PROPOSAL.md#L73) 的 `Old.Discard.Num() == New.Discard.Num() + DeadHand + DeadEquip + DeadJudgment + 1` 在历史固定策略样本（已先断言新核结算区仅 1 张当前杀）中完全成立；第 6 批跑扩展动作池时，若出现非 1 张结算牌致死的终局样本，按 `+ New.Settlement.Num()` 泛化核对即可。
3. **N3 · 采纳文档锚点补齐（归档提示）**：[PROPOSAL.md#L100](PROPOSAL.md#L100) 引用了 `DECISIONS.md#hk-core-007`，当前 [DECISIONS.md#L204](../../DECISIONS.md#L204) `HK-CORE-007` 标题上方暂无显式 `<a id="hk-core-007"></a>` 锚点（008～010 均有）；采纳写入 `DECISIONS.md` 时顺手补上该锚点即可。

## 顺序

**不改。** 同意 [PROPOSAL.md#建议顺序](PROPOSAL.md#L121-L141) 的完整八批顺序、前置拆分、阶段停点与工时重估机制（72～119 有效工时作为复用已有证据的暂估，第二批结束后按实耗与剩余项校准）：

1. 用户决定是否采纳本方案，并在需要开工时明确授权启动 CRDocs 第 6 轮（先归档 CRDocs 第 3 轮，登记开工确认与基线保全）。
2. **第 1 批（13 项，8～13h）**：先执行 `HKBattleFlowKernel.{h,cpp}` 职责迁出腾挪余量，再闭环 56（应答续体与重洗三层断点及 10 处调用横查）、59 部分提交、61 挂起放延时、144 末敌终局三区及同类入口；锁定 69 旧驱动与观察量；登记 56 延时/59 参数差异。
3. **第 2 批（16 项，12～20h）**：先核 72、93、152、149 及 124 后段边界与同类入口，汇总七项兼容差异交用户逐项裁决并提交工时重估（未决项按分支暂停，独立项继续）。
4. **第 3 批（14 项，6～10h）**：演示十牌、装备、实体去向、英雄自带技与 68 真实用药/盲选。
5. **第 4 批（14 项，9～15h）**：主辅印、改费、阈值、追加、换槽与跨层开局（124 前段正规换槽与后段同名策略分列留证）。
6. **第 5 批（18 项，11～18h）**：嵌套、观察者、双闪、舍身、妙计、仿用与主动记录（172 杀/桃分局验证）。
7. **第 6 批（1 项 + Pair，9～15h）**：69 原双席 PCG 策略、全层快照、同核复跑与双核差分；另交 `SeededTurns` 15 次救援/15 局终局逐种子闭合对账（留意 N2）与扩展动作池对照。
8. **第 7 批（跨步复验，12～20h）**：先补 P02 放弃漏斗（留意 N1）、对齐 `HKAtomicCatalog.cpp` 实际符号、补 S10/S11 与 Q01～05 结构化记录，再核 159 行、164 项、两条基准轨迹、原 30 行 40 处映射、05-A～F（含 05.28）与 M1～M3 同局（含 07.10 被跳席延时顺延）及 06.02；改动共用入口时回查前六批。
9. **第 8 批（切流终验，5～8h）**：在保留旧核的隔离副本完成全部前置门禁（含数值/性能/临时索引静态检查/`Kernel < 800`）→ 全部通过后于同副本移除 64 旧文件及 Pair 探针并还原 `HeroKillTests.Build.cs` → 核对拆后与主树全部源码字节一致 → 双树重编复跑全量与五项门禁 → 交独立 L2 终审。M6 通过并提交后再进入 `29A～32K`（573 行）及 `33～39`。

## 未核实

延续 [PROPOSAL.md#未核实](PROPOSAL.md#L114-L119) 所列边界：首次切流前的历史完整源码快照与逐例等价记录缺失事实维持保留；七项兼容边界待用户裁决；56 摸牌封口修复后的实测传播、P02 漏斗冷读、目录载荷、69 原动作池双核首个分歧、Pair 逐种子差值、同版隔离切流实跑与真实耗时均须在用户采纳并确认开工后通过 CRDocs 第 6 轮实测与独立 L2 代码复审核实。桌面 UI、AI 整局、完整正式内容、Shipping（`M2-D05`）及两项 P2 继续按原计划与[延期清单](../../../CRDocs/DEFERRED.md)承接。

## 结论

**CONVERGED。** `011-R1-01`～`06` 已全部实质落地，无阻塞级事实错误、遗漏或顺序冲突，可以按 [第 2 轮提案](PROPOSAL.md) 交由用户决定是否采纳。

- **采纳与开工边界**：请用户确认是否采纳本方案（以及采纳时是否顺手明确兼容表七项的倾向或留待第 2 批收口后逐项拍板）。采纳后由用户指定收口方按 [PlanDocs/README.md](../../README.md) 写入 `DECISIONS.md`、将各轮稿件与定稿归档至 `PlanDocs/HK-CORE-011/`、核对链接（顺手补 N3 锚点）并将顶层状态恢复为 `IDLE`。
- **代码状态**：[M6 第 5 轮代码审核](../../../CRDocs/REVIEW.md)仍为 `REJECTED`，当前保持停工，待用户明确采纳并下达开工指令后再归档 CRDocs 第 3 轮、启动第 6 轮代码实施；暂不提交 Git、不进入 `29A`。
