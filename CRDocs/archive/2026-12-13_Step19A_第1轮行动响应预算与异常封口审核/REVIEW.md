# 独立审核记录归档 · Step 19A 第 1 轮

> 归档自活动区 `CRDocs/REVIEW.md`，正文与原活动区一致，仅调整相对路径，未改任何审核结论、问题 ID 或证据边界。

## Step 19A 第 1 轮独立审核

- **结论**　`REJECTED`，`L2`，2026-12-13。P0 无，P1 三项，P2 无。
- **审查对象**　`main` 工作区中的 Step 19A 送审改动（`HEAD=f4afc85`，Step 19 代码基线 `e7e213e`），包括新建的 Core 访问器与 `S19A` 用例。验收依据为[已采纳定稿 §2](../../../PlanDocs/HK-CORE-002/PROPOSAL.md#L40-L86)和[开发计划中的 Step 19A](../../../.claude/Plan.md#L205-L218)。

### P1 阻塞项

#### S19A-R1-01　挂起期间仍可通过公开效果入口改局面，普通用药缺少正式闭环（`OPEN`）

- **依据与实际行为**　定稿 §2.1 要求回合命令经统一闸门，伤害、翻牌、阶段结算与事件收尾只由内部活动事件调用。`FHeroKillDamagePlay::Apply`、`FHeroKillVitality::TryRecover` 仍为公开写入口，均可在防御请求挂起时直接改体力。`TryFlip`、`BeginJudgmentPhase` 和 `TryFinishSettlement` 等内部入口也仍公开。S14 的结算底牌测试在抵消请求挂起时直接调用 `TryTransfer` 移走底牌，S15 的用药用例先调用 `TryRecover`，再由调用者另行弃牌，缺少统一闸门和一次调用的回复、消费、收尾。 [伤害入口](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L189) · [回复入口](../../../Source/HeroKillCore/Private/Effects/HeroKillVitality.cpp#L10) · [判定入口](../../../Source/HeroKillCore/Public/Effects/HeroKillJudgment.h#L88) · [收尾入口](../../../Source/HeroKillCore/Public/Effects/HeroKillTrickPlay.h#L63) · [S14 底牌用例](../../../Source/HeroKillTests/Private/HeroKillS14ZoneTrickTest.cpp#L151) · [S15 用药用例](../../../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp#L323)
- **独立复现**　双方初始体力为 3，座位 0 打出杀并挂起防御请求。直接回复行动方后体力从 3 变为 4，直接对响应方结算 1 点伤害后体力从 3 变为 2。两次调用都成功，且未提交防御响应。 [探针 `PendingMutation`](../../../AutomationReports/S19A_R1_Reviewer_Probes/index.json)
- **恢复条件**　区分正式命令、内部效果与仅测试操作。将本轮定稿列明的内部写入口限定为合法续体调用，既有低层测试改经夹具，保留原断言。普通用药通过一个正式入口经统一闸门完成实体牌消费、体力回复和根事件收尾。补正反用例验证挂起或错座位时体力、牌区、请求和栈零变更，合法用药只消费一次并能继续下一命令。

#### S19A-R1-02　延时判定子流程提前清零根操作预算（`OPEN`）

- **依据与实际行为**　定稿 §2.3 要求根命令的预算贯穿所有子事件，并在超限事件移牌或抽随机数前阻断。`TryAdvancePhase` 开始延时判定时尚未建立父操作，第一次 `TryFlip` 因此把自身视为根操作并在返还前调用 `EndRootOperation`，丢掉刚扣掉的翻牌预算。后续延时牌弃置再次分配事件号，导致同一次阶段推进少计一次。当前超限分支保留局面、种子和现存栈帧，但未记录当前根命令及已提交响应的输入序列，无法按定稿从诊断信息复现。 [阶段入口](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L144) · [翻牌的独立操作判断](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L85) · [翻牌后的重置](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L181) · [延时弃置的事件分配](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L113) · [预算拦截](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L63)
- **独立复现**　预算设为 2，使用正式出牌入口向同一座位放两张合法延时牌，轮到该座位时正式推进判定。按当前翻牌与延时弃置分别占一个事件的口径，第一张应耗尽两个名额，第二张应在翻牌前阻断。实测判为 `BudgetExceeded` 时摸牌堆由 7 张变为 5 张，预期应剩 6 张。该探针从实际行动方手牌取两张实体，覆盖首次探索时固定实体 ID 误取另一座位手牌的问题。 [有效探针 `JudgmentBudget`](../../../AutomationReports/S19A_R1_Reviewer_Budget/index.json)
- **恢复条件**　由外层判定推进持有完整操作周期，只有根操作收尾才清零。明确同事件的移牌共用 `EventId`，新事件在各自副作用前扣预算。用多张延时牌经正式阶段推进验收 `N` 和 `N+1`，同时核对牌区、洗牌偏移、计数与超限状态。记录或通过现有通道提供足以复现超限的事件链、种子、局面和输入序列。

#### S19A-R1-03　无效延时谓词先移牌，目标回合推进后无法恢复（`OPEN`）

- **依据与实际行为**　正式延时入口 `TryPlace` 校验目标和手牌后即分配事件、移牌并保存绑定，判定谓词的必填条件却直到 `TryFlip` 才检查。空谓词是绑定类型的默认值，公开命令因此可接受一项下一回合无法解释的输入。正式 `TryAdvancePhase` 返回失败并停留在起始阶段，延时牌仍在判定区，按相同输入重试仍会失败。 [延时出牌](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L11) · [延时绑定类型](../../../Source/HeroKillCore/Public/Effects/HeroKillDelayedPlay.h#L21) · [判定谓词拒绝](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L79) · [阶段推进入口](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L135)
- **独立复现**　使用默认构造的延时绑定，仅设置合法的手牌实体 ID 后放给下一座位。出牌成功且实体离手，下一座位进入判定时推进失败。 [探针 `DelayedPrecheck`](../../../AutomationReports/S19A_R1_Reviewer_Probes/index.json)
- **恢复条件**　在分配事件和移动实体之前，按实际判定规则验证绑定并明确返回拒绝原因。补用例比对手牌、判定区、操作预算和随机流零变更，并验证下一座位可正常推进。若阶段内先前已提交操作、随后遇到不可恢复的内部错误，按 §2.5 统一封口。

### 独立验证

- 本机解析源码版 UE `5.4.3` 于 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`。`Tools\Scripts\BuildEditor.bat` 对 `HeroKillEditor Win64 Development` 返回 `0`。编译临时探针及移除探针后重链均通过。工具链为 VS2022 14.38.33145 / MSVC 14.38.33130 / SDK 10.0.19041.0，审核构建日志无编译错误或警告。
- 使用 `Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S19A_R1_Reviewer_Final` 独立复跑送审用例，发现 `58` 项且全部通过，失败、漏跑、警告和进行中均为 `0`。与原 52 项基线比较，用例名仅新增 6 项 `HeroKill.S19A.*`。 [独立全量报告](../../../AutomationReports/S19A_R1_Reviewer_Final/index.json) · [52 项基线](../../../AutomationReports/HK-CORE-002_R1_Baseline_20261213/index.json)
- 临时探针使用 `--filter StartsWith:HeroKill.S19A.Reviewer`，三个缺陷场景复现时自动化以 `-1` 结束，Windows 脚本返回 `255`。首份报告中的预算场景有摆牌错误，以单独修正后重跑的预算报告为准。临时探针已移除，报告保留在本机忽略目录。
- 三份 `Config/*.ini` 的 SHA-256 前后一致。送审源码最长文件为 `HeroKillS19AHardeningTest.cpp`（862 行），低于 1000 行预警线。`git diff --check` 与 `git diff --cached --check` 均返回 `0`，构建产物未纳入跟踪。
- 本轮证据限于 Windows Editor 编译、无头 Core 测试与源码检查。19B 的数据派发、暗手牌选牌、技能双点重验与固定种子回归，Step 20 的实际技能扣费计次，以及发布包实机均按原计划验收。
