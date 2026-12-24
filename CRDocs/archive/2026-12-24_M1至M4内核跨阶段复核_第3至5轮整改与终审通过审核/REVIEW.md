# 独立审核记录（REVIEW · 归档副本）

## M1～M4 跨阶段复核第 5 轮（2026-12-24，L2）

**APPROVED，0 P0、0 P1、0 P2。KA-R4-01 · RESOLVED。** 本轮针对第 4 轮底牌错移问题，前四轮累计 10 项均已关闭。第 2 轮已归档，活动区保留第 3～5 轮。

### 代码与复现

- 比对上轮副本和送审工作区，核心差异为 3 个文件，新增 KA11 测试位于 KernelHardeningA。[取牌与按剩余张数摸牌](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L723) 共用 ResolveSettlementOwnerEventId。A07 取尽后保持空集合，不再按有无剩牌推断父级归属。[伤害事实](../../../Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp#L584) 在冻结候选前为杀、决斗、群攻绑定致伤牌事件。核对了 HKStrikeFlow 和 HKTrickFlow 传入的父号。
- 用上轮未改动的 [NestedClaim 探针](file:///D:/UserTemp/HKReview_1798091876784/AutomationReports/Run_20261224_161721_9f507a/index.json) 复跑种子 92111。单、双 A07 均只获得杀，借刀由外层回收 1 批，体力 3、栈深 0、自指 0。旧双监听错拿借刀且外层回收 0 批的反例消失。普通出杀 Mode 10 仍无自指。
- [KA11](../../../Source/HeroKillTests/Private/HeroKillM4KernelHardeningA_Test.cpp#L657) 对照覆盖 A07、H07 先取再摸与仅摸。正式用例并非逐组断言所有收尾字段。仅在独立副本对六组追加公共断言，按测试组重跑 [11/11](file:///D:/UserTemp/HKReview_1798091876784/AutomationReports/Run_20261224_161824_5890e8/index.json)。940101～940106 均无未答请求、无自指、栈深与预留为 0，席 2 体力 3、手牌净增 1，均未取得借刀且外层恰回收一次。取尽后不额外摸牌，仅摸对照各摸 1 张。

### 验证范围

原工程 UE 5.4.3 BuildEditor 退出 0，[独立全量 376/376](../../../AutomationReports/Run_20261224_161626_e870fc/index.json) 与送审报告逐名一致，相对上轮只新增 KA11。StaticGuard 扫描 290 文件，最长 993 行，ERROR 0 / WARN 0 / INFO 42。Git 工作区和暂存区 diff --check 均通过。副本 HeroKillCore 与送审源码无差异，额外断言未写入原工程。手捧雷救回取牌仍按 [29D-11](../../../PlanDocs/HK-CORE-005/Steps/29D.md#L50) 验收，本轮不替代正式牌库、UI、性能、Shipping 或 M5/M6 验收。原延期项不变。

## M1～M4 跨阶段复核第 4 轮（2026-12-24，L2）

**REJECTED，0 P0、1 P1、0 P2。** 上轮 KA-R1-06 已关闭。新增 KA-R4-01，涉及本轮变更的结算区底牌查询。第 1 轮已归档，活动区保留第 2～4 轮。

### KA-R4-01 · P1 · OPEN　嵌套杀底牌取尽后，第二次取牌误拿外层借刀

- **独立复现**　复用 KA10 的 92111 三席借刀配置，席 0 使用借刀，席 1 装武器并交实体杀，席 2 放弃闪。在席 2 注册一个或两个不同 SkillId、HandlerId 的强制 A07 监听，订阅 Affected，目标 Self，动作 ClaimSettlementBaseCard。只改变监听数量，按实体 ID 检查手牌和外层 SettlementFinish 的批次。
- **实测**　单监听时席 2 仅得到杀，借刀回收 1 批。双监听时席 2 同时得到杀和借刀，借刀回收 0 批。两组均为体力 3、栈深 0、自指 0。这是实际错移实体牌，与父号自指分开计。既有 KA10 分别测了嵌套攻击与根攻击取牌，未覆盖两者组合。
- **根因**　[HKBattleFlowWindows.cpp:692–715](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L692) 以当前事件剩余牌数决定是否改查父事件。首次取走杀后，第二次查询将空集合解释为应从父事件取牌，实际切换到借刀。按剩余底牌数摸牌的 [585–589 行](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L585) 也使用同样逻辑，该分支仅静态核对。依据 [007 结算区事件归属](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md#L52)。
- **复验要求**　根据事件语义明确底牌所属事件，按所属事件实时查剩余牌。A07 只读本次攻击，取尽或零底牌时保持为空。伤害子事件仍应能定位实际致伤牌，避免简单删除全部父级查询。两条分支共用归属规则。补单监听、双监听、先取再按剩余数摸牌对照，验证外层牌始终由外层回收一次、已取杀无重复回收，保留原父链与预算断言。

### KA-R1-06 · RESOLVED

对比上轮副本与当前工作区，核对 8 个核心文件及 1 个测试文件的差异。普通出杀 Mode 10 原 12 条自指降至 0，A02/A07 均为根 2、父 0、事件 2，目标体力 3、栈深 0。KA10 普通出杀预算 2、嵌套借刀父链及判定等场景通过，双监听扩展反例也无自指。其余已关闭项维持原结论。

### 独立证据

原工程 UE 5.4.3 编译退出 0，[无头全量 375/375](../../../AutomationReports/Run_20261224_160615_b2b0de/index.json)，与送审报告逐名一致，含 10 项 KernelHardening。StaticGuard 290 文件、最长 993 行、ERROR 0 / WARN 0 / INFO 42，Git 工作区和暂存区 diff --check 均通过。独立副本编译退出 0，[本机报告](file:///D:/UserTemp/HKReview_1798091876784/AutomationReports/Run_20261224_160712_335b15/index.json) 的 HeroKill.ReAudit.NestedClaim 与 Probe 均完成采集，异常数据见 entries。[组合探针](file:///D:/UserTemp/HKReview_1798091876784/Source/HeroKillTests/Private/HeroKillM4KernelHardeningB_Test.cpp) 仅追加在副本末尾，未改原工程业务及测试。未启动 M5，未验收 UI、实机、性能或发布包。

## M1～M4 跨阶段复核第 3 轮（2026-12-24，L2）

**REJECTED，0 P0、1 P1、0 P2。** 第 2 轮四个具体反例均已修复。三项关闭，KA-R1-06 在普通出杀路径仍可复现。保留同一问题编号，不重复计算历史问题。

### KA-R1-06 · P1 · OPEN　普通出杀仍发布父事件指向自身的事实

- 独立副本 Mode 10（两席，种子 92110，席 0 使用实体 CARD_STRIKE 攻击席 1，放弃应答）返回成功，事件 2，目标体力 4→3，栈深归零。检查 GetPublishedFacts，FactId 2～10、15～17 共 12 条记录均为 RootEventId=ParentEventId=EventId=2，包括 A02（9）和 A07（10）。伤害结算正常，但沿父号无法回到根的空父节点。未观察到运行时死循环。
- [HKStrikeFlow.cpp:303–305](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L303) 支付移牌把父号和事件号都设成 StrikeEvId，[A02](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L464) 和 [A07](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L609) 也两次传入 FrameEventId。[HKCardMoveWritePoint.cpp:127–129](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L127) 与 [HKBattleFlowWindows.cpp:240–242](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L240) 按原值发布。另查到同形赋值在 [底牌回收](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L19)、[锦囊支付](../../../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L426)、[判定](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L294)、[死亡](../../../Source/HeroKillCore/Private/Kernel/HKDyingDeathFlow.cpp#L346) 和 [特殊交互](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L149)，后四类为静态证据。
- 依据 [007 父子事件树与 KP-01](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md#L119)，同事件投影可复用事件号，但须继承该事件真实父号。独立根父号为 0，嵌套帧保留真实父号，监听窗仍指向所属事实事件。结算区归属与事实父号分开处理，避免破坏取牌或回收。不应通过给每条投影新增帧或统一清零父号解决。
- 复验普通出杀和嵌套攻击全程，检查同一事件父号一致、无自环、向上可终止，底牌仅回收一次且预算不因投影增扣。对上述同形调用补相同断言。原 H12/H15 修复有效，Mode 3、4 中 H12 为根 2、父 0、事件 2，KA06 的 H15 和子窗断言通过。

### 已关闭

- **KA-R1-01 · RESOLVED**　两项跳过排程已接入统一门禁。Mode 3 挂起时两项均拒绝，原答复成功且清栈，KA01 轮转、摸牌和空闲排程通过。
- **KA-R1-05 · RESOLVED**　统一按目标角色校验，显式表优先。Mode 7、8 的仅转闪来源不能发动决斗或多底牌合杀，均保留两张手牌。KA05 合法转化对照通过。
- **KA-R2-01 · RESOLVED**　根与费用窗联合预留先于锁定限次。Mode 9 预算 1 时保留原牌，事实与扣额均 0。KA09 预算 2 时跨 M07 挂起仅扣一次。第 2 轮已关闭的其余五项维持关闭。

### 独立证据与边界

比对上轮副本与当前工作区，整改涉及 8 个核心文件、2 个测试文件。原工程 UE 5.4.3 编译退出 0，[全量 374/374](../../../AutomationReports/Run_20261224_154923_ae9fff/index.json) 与送审报告逐名一致，含 9 项 KernelHardening。StaticGuard 290 文件、最长 993 行、ERROR 0 / WARN 0 / INFO 42，工作区及暂存区 diff --check 均通过。独立副本重新编译，[观察探针](file:///D:/UserTemp/HKReview_1798091876784/Source/HeroKillTests/Private/HKReviewProbe.cpp) 的 11 组输入见 [本机报告](file:///D:/UserTemp/HKReview_1798091876784/AutomationReports/Run_20261224_154958_a49f38/index.json) 的 entries。探针成功只表示采集完成。未改原工程业务与测试，未启动 M5，未做 UI、实机、性能和 Shipping 验收。下一轮写入前先归档最旧一轮。

> 更早轮次见 [`2026-12-24_M1至M4内核跨阶段复核_第2轮审核与整改`](../2026-12-24_M1至M4内核跨阶段复核_第2轮审核与整改/INDEX.md) 与 [`2026-12-24_M1至M4内核跨阶段复核_第1轮审核与整改`](../2026-12-24_M1至M4内核跨阶段复核_第1轮审核与整改/INDEX.md)。
