# HK-CORE-008｜M1～M4 复核与 M5 前修复独立审核

第 1 轮 · Review Tier `L2` · 2026-12-24 · **`CHANGES_REQUESTED`** · [提案](PROPOSAL.md) · [交接状态](STATUS.md)

## 本轮核对了什么

用户要求独立核对方案正确性、完整性及遗漏。本轮只审核方案。以 Windows 本地工作树 `codex/architecture-eval@37d3cdf` 为准，核对了 [Opus 原稿](../../../docs/Opus5.6_M1ToM4_Review/Opus5.6_M1ToM4_Review.md)、[已采纳决定](../../DECISIONS.md)、[玩法决定](../../../.claude/contexts/requirements-2026-12-18.md)、[006 目录](../../HK-CORE-006/CATALOG.md)、28C-05/10、29D/G、31C/F 和 [延期清单](../../../CRDocs/DEFERRED.md)。

以下行号对应 [内核实现](../../../Source/HeroKillCore/Private/Kernel/)、[公开类型](../../../Source/HeroKillCore/Public/Kernel/) 和 [自动化测试](../../../Source/HeroKillTests/Private/)。从入口追踪到预检、写点、派窗、子帧返回和请求清理，反查 M4、S28C08～10 及旧 S28A/B 夹具。下文的反例和验收要求均为静态推导，实测另列。

## 属实

| 提案 | 独立核对及处理意见 |
| --- | --- |
| A1、A2 | HKDelayedFlow.cpp:194–195、340–341 忽略提交结果后按键访问，HKBattleFlowCardIO.cpp:67 将同一表传到 HKCardMoveWritePoint.cpp:297–299 删除绑定。两条成功传递路径均有缺键风险。普通分支只弃置，雷命中先弃后伤。赞成合并传递、原子维护生效身份、补 J09/J10 和本回合跳出牌，提前保留致伤实体。 |
| A3、A4 | HKBattleFlowTurns.cpp:262–312、556–580 只为跳 Play 设去向。HKStrikeFlow.cpp:435–451、490–497、574–610、949–977 有跨项残留。赞成 T07 前登记续点，按目标项隔离进度。补验跳过项也无 T05，T07 携带原因，前项放弃防伤后本项不重问、下一项可问。 |
| A5～A7 | HKSpecialInteractionFlow.cpp:8–38、95–108、203–222 可签发无法完成的强制请求。HKStrikeFlow.cpp:93–130、HKTrickFlow.cpp:668、HKDelayedFlow.cpp:8–67 支持提案所述受信输入风险。HKBattleFlowTypes.h:144–160 与 HKBattleFlowWindows.cpp:575–720 对照确认三动作缺分支。赞成开局及 TestOnly_AddListener 同校验，明确 None 与 SuspendConfirmOnly 的处理。 |
| B1～B3、B5 | HKDyingDeathFlow.cpp:113–124、190–205、235–304 缺射程、本人禁毒及普通救援阵营复核，提前修。337–366 先标死、L09 只记事实。M5 开死亡窗还须处理 HKBattleFlowWindows.cpp:52 的存活过滤，仅为合法死亡专属开放，保留 B83。借刀确有先清问再启动子杀的问题。 |
| B4、B6～B9 | HKNullifyFlow.cpp:48–71 与 HKBattleFlowDiagnostics.cpp:182–194 支持有条件泄露判断。HKCardMoveWritePoint.cpp:96–111 仅在提供规格时注册装备，HKBattleFlowKernel.cpp:102–115 与 HKBattleFlowTurns.cpp:841–850 分别为开局与测试绑定。移牌记录和派窗可分离，监听动作缺锦囊、特殊交互入口，决斗与借刀仍读单牌。赞成 M5 接通来源、观察者、嵌套、移牌窗和多底牌。 |
| B10、架构 | HKWindowScheduler.cpp:92–148 及 HKBattleFlowKernel.cpp:102–107 在开局按全图算层级，B 缺席时 A 仍可能先于早席 C。按 B68 保留专项优先，M5 先锁定有效边与无关席预期。HKBattleFlowWindows.cpp:113–131 确实复制预演。未见同局四套调度并跑的证据，支持先测性能、按职责拆分、M6 等价后切流。 |

## 不成立或说重了

**008-R1-01｜B5 的“失败后原令牌可重试”须限定失败类型。** HKTrickFlow.cpp:293–316 只验原持刀席、存活和武器，改写在后，676–681 按最终目标签问，844–859 到交杀才查射程。HKStrikeFlow.cpp:244–265 已预演并预留攻击帧和支付窗。HKBattleFlowKernel.cpp:318–329、394–418 预留失败会以 BudgetExceeded 清请求、释放栈。[28C-05](../../HK-CORE-006/Steps/28C-05.md) 要求区分预算停止和可重试输入。

最小修正为复用同一预检与一次预留。根支付前验证持刀者 A 与受击者 B 异席、有武器、初始可达，允许 B 为借刀者本人。改写或无懈子树后复查最终关系、死者及武器。非法应答保留原问，合法支付后的失效按原因收尾，预算少一保留诊断并停止，恰足只扣一次。按 [29G-05～11](../../HK-CORE-005/Steps/29G.md) 补夹具，保留 HeroKillM4MigrationRegressionTest.cpp:275 的合法回打及 B274 合法指定后门神接管自伤。

## 遗漏

**008-R1-02｜A1/A2 前先保护判定帧自己的返回值。** HKJudgmentFlow.cpp:289–302、350–362、508–546 在 J03/J07 派窗前把结果写入 ChildNumericValue，之后还有回收及 J08 窗（572–593）。HKBattleFlowKernel.cpp:656–671 把子帧同一字段写回父帧。普通确认窗默认值为 0（HKBattleFlowKernel.h:210），恰好是 Unmatched（HKBattleFlowTypes.h:68–71）。HKDelayedFlow.cpp:148 和 HKStrikeFlow.cpp:415–424 据此分支。红桃判定挂起后可能误跳出牌，雷命中可能误传，取消和无牌也可能被当成失败。

将最终判定保存在对应判定上下文，完成返回时才交付，或分离本帧输出和子帧输入。禁止依赖全局最近结果。分别在 J03、J07、J08 加可执行确认监听，对照无监听轨迹，验取消留置、无牌、红桃、雷命中和防具成功。雷伤按独立归属事件传递底牌及逻辑牌号，核对 HKBattleFlowWindows.cpp:723–736 对无逻辑牌伤害返回 0，避免误取判定牌。绕回自身只跳过该实体，仍要判其余延时牌（B111、B189）。

**008-R1-03｜A5 与 B7 缺拼点共同结算。** HKSpecialInteractionFlow.cpp:111–134 先公布赢家，再从手牌直弃两牌，忽略提交结果。即使两牌各弃一次且打开监听，也不满足 B151/B152。提案应把建根拒绝和可答性留在整改，并把以下完整链明确列入 M5 的 28C-10 交互收口。

双方暗选完毕后复核两牌，同批进入同一事件结算区，同时公开，比点并落实结果，最后仅弃仍属该事件的牌。区分失手与收尾，不能把两次移动都算作失手。补双方都只剩一牌、平点、挂起恢复、提交失败用例，验各席 M06/M07 一次、无提前泄露、无重复弃置或未提交即宣布成功。保留 S28C10.11，正式侠胆仍由 31C 复跑。

**008-R1-04｜A6、B1/B2 缺零底牌跨用途拒绝和决斗换边复算。** HKBattleFlowTypes.h:425 只有通用零底牌键表。HKStrikeFlow.cpp:192、HKPrecheckService.cpp:241–247、HKTrickFlow.cpp:87–120、HKDyingDeathFlow.cpp:287–304 均查这张表。即使补齐阵营检查，友方仍可拿仅授权杀的键空手救人。HKTrickFlow.cpp:412 还允许授权路径传入可否无懈，786–790 换边后固定欠一杀，与 [31F-07](../../HK-CORE-005/Steps/31F.md) 不符。

整改先把零底牌许可绑定到席、来源、用途、牌种及当前机会，测试杀键不能救人或发锦囊，救援键不能发杀，己方合法救援仍通。决斗首次和每次换边都从对手能力推导需求，验单方双杀跨两轮、双方双杀及交一张不换边。正式英雄和完整来源生命周期仍按 M5、31F 承接。特殊交互也要纳入入口分类，HKSpecialInteractionFlow.cpp:137–157 只查归属，169–188 可按输入名单直接摸牌，受信构造不能作为玩家指令。

**008-R1-05｜A6 的测试迁移清单须覆盖正向授权。** HeroKillS28C10JudgeNullifyTrickTest.cpp:211–228 用 H0[1] 替换 H1 可修归属，但 CARD_A/B 等没有因此获得合法延时身份。247–248 还需席 1 在席 0 回合布雷，386–395 直接设 Amount=2。HeroKillM4FullMigration53Test.cpp:243–246 用公开入口指定反击和忽略距离，要求第二次 C03。只改 10.04 无法证明新边界和原断言同时成立。

第 2 轮列明上述用例如何通过受限布场、显式定义或真实内部机会构造，玩家路径保留同输入拒绝对照。10.04 同名负例要确保除同名外均合法，反向用例单独验证他人持牌权。保留原名、有效断言及 174 项旧基线，禁止靠放宽生产入口维持全绿。

## 顺序

1. 先固定 376 具名基线、入口分类和夹具迁移表，逐组先写失败反例，传雷崩溃探针独立进程运行。
2. 整改先修 A1 绑定和 008-R1-02 判定返回，再做 A5 可答性、B5 预检与预算、A3 跳阶段、A2 画地及雷伤归属、A4 目标隔离。A6 配套 008-R1-04/05，随后 B1/B2、A7。沿用提案的 UE 5.4.3、StaticGuard、376 加新增逐名全量、Git 和 CRDocs 独立 L2 停点。
3. 用户启动 M5 后先接完整开局和五类来源，再接替代、费用、限次和概率。接 B3、B6～B10 及 008-R1-03，复验 B4 全观察者链、有效花色、四象限、等价换槽、统计及 S24～27、S28B、28C-10/11，核销 M2-D03 和 D04 运行期部分。
4. M6 统一状态直跑迁移台账和组合模糊回归，复核 174 项、159 行、10 万次守恒、5σ、性能、零热路径 UObject、单文件小于 800 行及 D04 持久化。等价通过再切流拆旧、全量独审。按 005 接 29A～32K 全部 573 行，再接 33～39，Step 39 核销 D05。

## 未核实

本轮实跑 `Tools/Scripts/StaticGuard.bat` 退出 0，290 文件，ERROR 0 / WARN 0 / INFO 42。按含末空行重数四个实现文件为 985、979、928、908 行，与提案一致。核到本机测试模块 DLL，解析[历史报告](../../../AutomationReports/Run_20261224_161626_e870fc/index.json)得 376 个唯一测试名，成功 376、失败及未跑均 0，含 S19B.Fuzz。未重编或重跑 UE。原稿目录只有未跟踪的 Markdown，无法据此独立确认 378 项、崩溃栈或实际耗时。上述建议用例均待实施验证。

## 结论

**`CHANGES_REQUESTED`。** 同意先独立整改、保留既往终审和 85 个验收点。008-R1-01～05 会改变失败语义、修复依赖或验收覆盖，请提案方保存本轮两稿，逐项回应并提交第 2 轮。尚未采纳，不启动整改或 M5。
