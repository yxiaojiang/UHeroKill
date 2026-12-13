# Step 20 前置加固方案终轮独立审核

- **Topic ID**　`HK-CORE-002`
- **Round**　第 3 轮（终轮恢复条件复核）
- **Review Tier**　`L2`（中等级）
- **提案方 / 审核方**　Antigravity / Codex
- **日期**　2026-12-13
- **交接入口**　[终轮提案](Round-03/PROPOSAL.md) · [第 2 轮审核](Round-02/REVIEW.md) · [当前状态](STATUS.md) · [审核规则](../README.md)

## 本轮核对了什么

- 对照前两轮归档、终轮对 R2-01～R2-05 的处理、Step 19 交接和 `HK-CORE-001` 已采纳契约。沿对局入口检查出牌收尾、锦囊致濒死与救援、回收和判定的分段提交、技能限次默认值、演示数据与随机回归判据。第 2 轮顶层审核原文与归档 SHA-256 一致。[第 1 轮归档](Round-01/STATUS.md) · [第 2 轮归档](Round-02/STATUS.md) · [终轮回应](Round-03/PROPOSAL.md#对上一轮审核的处理) · [Step 19 交接](../../CRDocs/STATUS.md)
- 本轮基线仍是 `main` 的 `e7e213e`。检查 `Source/`、`Content/`、`Tools/`、`Config/` 及项目文件与 HEAD 的差异及未跟踪文件，未发现 19A 或 19B 实现。复核了第 1 轮 Windows 10 x64、源码版 UE 5.4.3 的无头报告，52 项通过，失败、漏跑、含警告成功和进行中均为 0。本轮另外按提案的 64 位运算枚举了指定的 30 个派生种子，30 个值互异。[基线报告](../../AutomationReports/HK-CORE-002_R1_Baseline_20261213/index.json) · [种子与回归规格](Round-03/PROPOSAL.md#L131-L138)
- 用户已确认允许回收时先重洗弃牌堆再判定翻牌，并明确基础范围与扩展排除边界。既有演示数据仍按演示夹具核销。正式内容来源和逐项规格沿用已采纳方案及清单流程。[终轮范围](Round-03/PROPOSAL.md#L16-L21) · [已采纳的内容边界](../HK-CORE-001/PROPOSAL.md#L23-L42) · [清单约定](../../docs/ManifestSchema.md#L8-L24)
- 恢复复核逐条对照原 `BLOCKED` 结论、提案正文与单步验收，并读取现有伤害路径、技能加载逻辑及演示 JSON。Git 确认 `main` 仍为 `e7e213e`，`Source/`、`Content/`、`Tools/`、`Config/` 和 `HeroKill.uproject` 均与该基线一致。[补齐说明](Round-03/PROPOSAL.md#L221-L233) · [19A、19B 验收](Round-03/PROPOSAL.md#L164-L186)

## 属实

| 上轮意见 | 终轮核对结果 |
| --- | --- |
| R2-01 | 已补齐。开局独立校验，未完成结算的旧入口降为夹具。19A 对外出牌验收检查关闭请求、清根栈、按归属处置底牌及下一命令可执行。 |
| R2-02 | 已补齐。三条已写状态后的确定性故障夹具、拒绝重试及原牌顶优先断言均写入 19A。 |
| R2-03 | 19B 已定义脱敏选牌、目标复验和单张数量校验。两步共用的救援集合在 19A 接入，见 R3-01。 |
| R2-04 | 已补齐谓词映射、实例计次及出队通过后局面变化导致确认拒绝的验收设计。零值不限语义已补齐，见 R3-02。 |
| R2-05 | 已补齐短局正常终局、长局截断、种子派生与探针计数。随机回归实际结果留待实施验证。 |

19A 前置装备所需的最小 Core 定义，19B 再接完整派发、加载器和技能重验的划分合理。连锋刃授予的技能 ID 与其效果 ID 已区分，距离验证也改为实际跨过命中边界的夹具。[19A 定义边界](Round-03/PROPOSAL.md#L68-L71) · [数据消费证明](Round-03/PROPOSAL.md#L100-L116)

- **R3-01 已闭合。** 现有锦囊创建伤害请求时未填 `RescueCardIds`，旧濒死响应会拒绝空名单交牌，现有 S14 锦囊用例只覆盖放弃救援。修订提案在 19A 从开局深拷贝的 `Battle.CardsById` 筛选已启用、允许濒死使用且有 `EFF_HEAL_HP` 的定义。实际筛过演示牌 JSON，唯一命中 `CARD_DEMO_PEACH`。杀、锦囊等伤害来源在 19A 共用该集合，19B 派发层继续复用。19A 的验收可用正式响应入口分别验证交药救回并恢复父事件，以及无人救回时只写入一次死亡终局。[锦囊伤害请求](../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L294-L308) · [空名单拒绝交牌](../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L215-L251) · [S14 用例](../../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L180-L203) · [演示牌定义](../../Content/GameData/Cards/demo_cards.json#L46-L64) · [提案与验收](Round-03/PROPOSAL.md#L68-L72) · [19B 复用](Round-03/PROPOSAL.md#L98-L99) · [19A 定向验收](Round-03/PROPOSAL.md#L166-L174)
- **R3-02 已闭合。** Core 的回合与整局上限均以 0 表示不限，加载器在 `limitPerMatch` 缺省时保留 0。演示文件的 5 项技能均省略整局上限，其中 2 项的回合上限也为 0。19B 对两个维度分别仅在上限为正时比较实例已用次数，验收覆盖零值及缺省放行、正上限恰好耗尽时拒绝，并在出队和确认时各自重读当前实例次数、核对重验零消耗。实际扣费和累加次数留在 Step 20。[Core 定义](../../Source/HeroKillCore/Public/Skills/HeroKillSkillDefinition.h#L111-L115) · [JSON 加载](../../Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp#L167-L176) · [演示技能](../../Content/GameData/Skills/demo_skills.json) · [19B 重验规则](Round-03/PROPOSAL.md#L122-L129) · [19B 定向验收](Round-03/PROPOSAL.md#L176-L182)
- **R3-03 已闭合。** 用户确认以《英雄杀》基础牌库的类别与术语作参考，并排除高级扩展。提案正文明确继续采用 `HK-CORE-001` 已采纳的原创或用户提供内容口径。正式 V1 条目、逐项规格、规则来源和版本由用户按清单流程确认，演示只用于验证机制。[参考边界](Round-03/PROPOSAL.md#L16-L21) · [正式内容边界](Round-03/PROPOSAL.md#L27-L36) · [已采纳约定](../HK-CORE-001/PROPOSAL.md#L296-L301) · [正式清单流程](../../docs/ManifestSchema.md#L5-L28)

## 不成立或说重了

- 提案「未核实」仍使用「正式基础牌库」的简称。该处描述待确认的规格，正式内容边界以「要决定的问题」和「建议决定」中明确的来源及逐项确认流程为准。措辞问题不阻塞收口。[待确认规格](Round-03/PROPOSAL.md#L156-L160) · [正式内容边界](Round-03/PROPOSAL.md#L27-L36)

## 遗漏

- 本次范围内无阻塞遗漏。原实施核对项已写入提案。19B 在请求打开时锁定盲选令牌与实体的内部映射，提交时复验同一实体仍在对手手牌区。随机回归在正常终局后追加拒绝且零变更的探针再收样，按四类结果统计，普通演示局要求 `BudgetExceeded` 与 `DeadlockOrFault` 均为 0。[盲选协议](Round-03/PROPOSAL.md#L94-L97) · [终局与探针分类](Round-03/PROPOSAL.md#L131-L138)

## 顺序

1. 终轮复核结束，交用户决定是否采纳 `HK-CORE-002`。[终轮状态规则](../README.md#状态与采纳)
2. 用户采纳后先实施 **19A**。通过独立出牌收尾、正式锦囊救回与无人救回、统一故障封口、跨挂起预算和回收判定的单步门禁。
3. 再实施 **19B**。通过定义驱动派发、暗手牌候选复验、技能双点重验、零值限次兼容，以及随机回归分类门禁。
4. **Step 20 → Step 21 → … → Step 36** 维持已采纳的编号与分工。Step 34 按最终确认的正式清单验收。[已采纳顺序](../DECISIONS.md#已采纳的实施顺序八阶段-36-步)

## 未核实

- 本次复核使用未变的源码、演示数据及既有 52 项通过的报告，编译和无头套件未重跑。19A、19B 尚未实施，真实救回、故障注入、跨挂起预算、技能双点重验与 30 局随机回归仍需实测。已核对种子互异，轨迹、覆盖与耗时以实施时的实跑报告为准。
- 正式牌种、花色、点数、份数、规则来源及版本待用户按清单流程逐项确认。

## 结论

**`CONVERGED`。** R3-01、R3-02、R3-03 的方案恢复条件均已闭合。交由用户决定是否采纳。采纳后的实施顺序为 **19A → 19B → Step 20**，两步各自通过单步门禁后再推进。
