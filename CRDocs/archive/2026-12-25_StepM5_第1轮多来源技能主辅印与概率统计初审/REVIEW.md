# 独立审核记录（REVIEW）· 第 1 轮归档

## 第 1 轮｜Step M5 · 2026-12-25 · Reviewer · L2 · REJECTED

审核 `codex/architecture-eval` 的 `46d58fb..8db7ee1`。P0 0 项，P1 8 项均为 `OPEN`，P2 0 项。依据[正式计划](../../../.claude/Plan.md#L127)、[008 采纳范围](../../../PlanDocs/HK-CORE-008/PROPOSAL.md)、[迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)、[28C-10](../../../PlanDocs/HK-CORE-006/Steps/28C-10.md)及[28C-11](../../../PlanDocs/HK-CORE-006/Steps/28C-11.md)。以下缺口由源码调用链和现有断言核对确定，反例为复审验收条件。

### P1｜阻断项

1. **M5-R1-01｜多来源和四象限未接入战斗。** [TryStart](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L174)只设置首席与阶段，默认直接进入出牌。第 264～265 行仅重置两个运行时。全 Core 检索，`TryBindSeatLoadoutAtomic`、`ResolveEffectiveSnapshot`、`ExecuteAppendedSubEffects`、`EvaluateHookBatch`、`FinalizeDeferredEffect` 均无战斗调用方。[四象限用例](../../../Source/HeroKillTests/Private/HeroKillM5MultiSourceAndObserverTest.cpp#L379)独立构造注册表和联动对象，[追加效果](../../../Source/HeroKillCore/Private/Kernel/HKSealLinkage.cpp#L298)只将 ID 放进数组。按同一配置开局，辅印修正无法进入真实射程、目标数、费用或效果，战斗也不会产生对应概率记录。接通完整开局和首回合，沿用注册表与窗口，在目标、伤害、判定、移牌、濒死五处共用候选、资格、支付、限次、掷骰、恢复重验和提交。验原生/主印/独立辅印/装备/状态替换、封锁、失活、取消与已付恢复，真实子效果挂起、预算和死亡截断。按迁移台账逐项对照 M5 直接归属的 17 项（115～130、155）及 S26/S27 运行期、S28B 混合交互复验，保留旧例。**M2-D04 运行期继续延期**，持久化归 M6。

2. **M5-R1-02｜配装失败会卸掉原配置。** [HKSealLinkage.cpp](../../../Source/HeroKillCore/Private/Kernel/HKSealLinkage.cpp#L72)先注销旧来源，再逐个登记，失败只停用本次新增，提交序号已推进。旧绑定数组仍指向失活实例。已有合法配装后，换入与同席原生 Reject 来源同技能的印，预检只看本批，随后[注册表](../../../Source/HeroKillCore/Private/Kernel/HKSourceRegistry.cpp#L154)拒绝。登记时还将策略统一写成 Independent，丢失配置语义。用同一注册规则预检整批和既有来源，成功后一次提交。验冲突、后项失败、重复策略、孤儿与跨槽隔离，失败前后旧来源及世代、绑定、限次、序号、快照均一致。

3. **M5-R1-03｜概率判定键冲突及条件推进缺口。** [MakeJudgmentKey](../../../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L30)遗漏席位、来源实例与世代。两席同技能同处理器同机会单位，第二项会被已有记录去重。跳过和放弃只记漏斗，重入会重复计数。批内精准成功也没有推进后续盾的资格，仍读取原始 Ctx。[11.02/03](../../../Source/HeroKillTests/Private/HeroKillS28C11ProbabilityTest.cpp#L90)预置精准成功或直接测盾，缺少真实精准成败联动。[11.06～12](../../../Source/HeroKillTests/Private/HeroKillS28C11ProbabilityTest.cpp#L212)使用独立运行时和手工上下文。统一按实际来源、机会和业务单位去重，区分换槽稳定排序与来源身份。按真实效果更新后续资格，验同名跨席、重装、重复跳过/放弃、精准与盾、末马拆除、反死、群攻仿用、自然成败和目标失效。逐行交 11.01～12 的真实前后差值、三流、漏斗、重放及换槽对照，保留纯逻辑测试。

4. **M5-R1-04｜有效花色存在两条求值路径。** [攻心](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L437)使用新规则，[QueryEffectiveSuit](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L332)仅读旧席位覆盖和原牌面，[判定](../../../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L502)与[杀颜色](../../../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L27)仍调用后者。按现有[黑桃变红桃夹具](../../../Source/HeroKillTests/Private/HeroKillM5MultiSourceAndObserverTest.cpp#L353)，同席同牌可在攻心算红桃、判定算黑桃。统一按实际持有者或判定者派生，覆盖转化、混色无色、光环封锁与恢复，验原牌面不变。

5. **M5-R1-05｜B4 暗牌仍可通过推进节奏推断。** [无懈轮询](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L48)默认跳过无牌席，[观察者投影](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp#L191)仍公开等待标志，后续公开请求使用真实序号。把唯一无懈从非观察者手中换到底牌堆，保持手牌数和公开状态一致，可产生等待与直接结算的差异。现有[双局](../../../Source/HeroKillTests/Private/HeroKillM5MultiSourceAndObserverTest.cpp#L124)双方均持有一张无懈，只换持有席，未对照日志与后续请求。统一公开轮询或等待、序号与日志投影，私下发合法选项。对照有无无懈、多人持有、借刀省问、暗拼、攻心、五谷、舍身，逐席比较揭示前视图、请求次数、节奏、日志及旧令牌，核对装备和判定区实际内容。真实网络时延另测。

6. **M5-R1-06｜B9 响应底牌声明和支付不统一。** [提交策略](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L379)将单牌和数组合并为一个布尔值，[决斗收集](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L566)优先取数组，双重声明可被静默忽略。[借刀](../../../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L396)只读单牌，数组单独提交会进入零底牌分支。决斗第 348～378 行在移牌成功前扣授权、清问并推进计数。统一按请求种类校验声明、来源允许的张数和牌区、支付后距离及费用，预留预算后原子提交。验原生单牌、授权零/单/多底牌、双报、重复、错区、越权、超距、失败重试，区分一杀多底牌与双杀两次应答。横查闪、群攻、无懈和救援等同类入口。

7. **M5-R1-07｜B7/B8 移牌和嵌套交互仍有断点。** [延时放置与雷传递](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L164)第 164、315 行均传 false，[共用写点](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L77)只记录事实。拼点 [S12 和收尾](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L281)忽略发布及回收结果，先发 S12 再尝试批移。[嵌套特殊交互](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L780)未传来源与机会，[内部入口](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L79)要求有效单次授权，失败仅落入局部错误。按 M 族原因派窗，先预留和保存续点，检查失败并保持单次提交。由规则签发并传递子帧所需授权。验延时放置/传递各一次，拼点整批失败、按席 M06/M07、非空对照、S13 挂起取牌、结算回收及逐席揭示。补嵌套特殊交互成功与拒绝、继承根预算和父游标单次推进。现有[拼点测试](../../../Source/HeroKillTests/Private/HeroKillM5MultiSourceAndObserverTest.cpp#L236)只核平点、总数和弃牌。

8. **M5-R1-08｜M2-D03 真实帧复验缺口。** [M5 用例](../../../Source/HeroKillTests/Private/HeroKillM5MultiSourceAndObserverTest.cpp#L426)以同种问闪、反击和阵营全灭收尾。[M4 混栈与跨帧](../../../Source/HeroKillTests/Private/HeroKillM4MigrationRegressionTest.cpp#L271)及 [B76 非终局](../../../Source/HeroKillTests/Private/HeroKillS28C08StrikeDefenseTest.cpp#L532)有对应证据，但 [09.09](../../../Source/HeroKillTests/Private/HeroKillS28C09DamageDyingTest.cpp#L430)仅验授权攻击扣血，未使来源死亡。按[05.16/18/22/23](../../../PlanDocs/HK-CORE-006/Steps/28C-05.md#L163)补齐 12 类真实帧逐类置顶终局与混栈清零、回合归属者非终局死亡、真实反死后 B76 与授权 B289 对照，交旧问拒绝、父帧恢复和清理计数。**M2-D03 继续延期**。

### 独立复核证据与边界

- 本机 UE 5.4.3，`D:/Ga/UEEngine/UnrealEngine-5.4.3-release/Engine`，VS 2022 14.38.33145，SDK 10.0.19041.0。沙箱首次写用户配置受限，提权重试后 `Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5` 退出 0，10 项完成，未见编译警告。
- `UnrealEditor-Cmd.exe` 按执行记录的无头参数独立运行 `Automation RunTests StartsWith:HeroKill;Quit`，进程与完成日志均为 0。[独立报告](../../../AutomationReports/M5R1Audit/index.json) · [日志](../../../AutomationReports/M5R1Audit.log)。逐名比对 [405 基线](../../../AutomationReports/P2R5Audit/index.json)，缺 0，新增 19，**424/424 Success**，0 错 0 警，含 S19B.Fuzz、S28C10 和 S28C11 各 12 项。B3 非终局与 B83 对照、B6 测试直移装卸重装、B10 有效边计算有通过证据。补 B6 实际换装与世代、B10 反序注册及成环对照。
- `StaticGuard.bat` 通过，ERROR 0 / WARN 0 / INFO 41。核对增量、中文注释、工作树及 `git diff --check 46d58fb HEAD`、`git diff --check`、`git diff --cached --check`。Git 读取用户全局 ignore 有权限提示，项目差异检查通过。证据限本机无头、内存夹具和源码审阅。正式数据、实机、Shipping、M6 切流及持久化沿[延期清单](../../DEFERRED.md)承接。

**交接**　执行者按 M5-R1-01～08 统一整改，逐项附真实业务反例、对照及五项门禁，回写 IMPLEMENTATION.md 和 STATUS.md 后转 READY_FOR_REVIEW。第 1 轮无需归档。
