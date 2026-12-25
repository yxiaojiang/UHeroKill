# 独立审核记录（REVIEW）· 第 2 轮归档

## 第 2 轮｜Step M5 · 2026-12-25 · Reviewer · L2 · REJECTED

审核 `codex/architecture-eval` 上的 `8db7ee1` 加第 2 轮工作树，含 4 个未跟踪文件。P0 0 项，P1 6 项 `OPEN`，P2 0 项。核销 2 项。沿用[正式计划](../../../.claude/Plan.md#L127)、[008 采纳范围](../../../PlanDocs/HK-CORE-008/PROPOSAL.md)、[迁移台账](../../../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)及[延期条件](../../DEFERRED.md)。

### 独立验证

- UE 5.4.3 `Build.bat HeroKillEditor Win64 Development` 按执行记录复查，目标已是最新，退出 0。另在隔离副本完整编译 42 项、增量编译 4 项均退出 0，VS 2022 14.38.33145，SDK 10.0.19041.0。
- 原工程 `UnrealEditor-Cmd.exe` 按送审无头参数独立运行 `Automation RunTests StartsWith:HeroKill;Quit`，退出 0，**433/433 Success**，0 错 0 警，含 S19B.Fuzz。与 405 基线、上轮 424 项逐名比较均缺 0，本轮新增 9 项。[全量报告](../../../AutomationReports/M5R2Audit/index.json) · [完成日志](../../../AutomationReports/M5R2Audit.log)
- 在 `Temps/M5R2AuditProbe` 复制当前 Source、Config、Content 和工程描述，仅在副本追加两个审核用例，运行 `Automation RunTests StartsWith:HeroKill.AuditR2;Quit`。两项均失败，7 条失败断言，UE 完成码 -1，进程 255。首次启动路径重复拼接，修正后运行。首次拼点探针误用 FinalDamaged，改为 AnySeat 后确认 M07 挂起并复跑。以下引用最终结果。[反例报告](../../../AutomationReports/M5R2AuditProbeFinal/index.json) · [日志](../../../AutomationReports/M5R2AuditProbeFinal.log) · [副本用例](../../../Temps/M5R2AuditProbe/Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L618)
- `StaticGuard.bat` 退出 0，310 文件，最长 993 行，ERROR 0 / WARN 0 / INFO 41。检查源码差异、测试变更及未跟踪文件，`git diff --check` 和 `git diff --cached --check` 通过。Git 提示全局 ignore 权限和换行转换。证据限本机无头、内存夹具及源码核查。

### 已核销

- **M5-R1-02 · RESOLVED**　[影子注册表](../../../Source/HeroKillCore/Private/Kernel/HKSealLinkage.cpp#L56)在全批成功后才替换原表与提交序号，保留策略及贡献者。[R2.02](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L175)验证后项冲突时旧配置、来源和快照保留，覆盖孤儿诊断及同名策略。
- **M5-R1-04 · RESOLVED**　[QueryEffectiveSuit](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L358)统一委托派生入口。判定、杀颜色与攻心汇合，[R2.04](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L358)核对黑桃变红桃、判定、红盾和原牌面。该例实际使用静态规则，动态光环和其他来源的恢复重验归入 01。

### P1｜仍待整改

1. **M5-R1-01 · OPEN**　已接入出杀、主动技和部分伤后效果。**实测**完整开局两席各发一张，G03 计数为 0。[TryStart](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L165)丢弃发牌投影，提交后才发布 G01/G02，顺序与[目录](../../../PlanDocs/HK-CORE-006/CATALOG.md#L15)相反。第 247～266 行主动技在影子提交后注册，失败被忽略。主印登记为 Aura，[快照](../../../Source/HeroKillCore/Private/Kernel/HKSealLinkage.cpp#L270)读取等级，监听仍走[独立限次](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L32)。[R2.01](../../../Source/HeroKillTests/Private/HeroKillM5R2IntegrationAndCounterexamplesTest.cpp#L103)配置两个主动技但无发动断言。须将全席来源、配装和开局事实统一预检提交，验 G01～G05 顺序、首手明细、冲突拒绝、主印授技与等级锁定、五处资格和恢复，以及动态光环封锁。按台账 115～130、155 及 S26/S27 运行时逐项给出新内核断言。**M2-D04 运行期仍待核销**。

2. **M5-R1-03 · OPEN**　来源键和批内精准屏蔽盾已修复，R2.03 的末马与反死对照通过。仍有三个共性问题。
   - [强化](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L186)在命中前调用，[按整张杀一次判定](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L270)后给所有目标加伤。按[已采纳对象表](../../../PlanDocs/HK-CORE-006/MAPPING.md#L81)应逐有效命中目标判定，防伤替代跳过，原笔加伤。群攻第 564～590 行只判定，未消费成功结果修改威力。狼烟与万箭须分别按牌种匹配。
   - [自然成功](../../../Source/HeroKillCore/Private/Kernel/HKProbabilityRuntime.cpp#L281)默认立即计为生效。战斗路径没有设置 `bDeferEffectFinalize` 或写入待结清键，反伤子帧尚未执行便已入账。[伤后移牌](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L438)多处关闭派窗且忽略写入结果。须按真实提交和子帧恢复结清一次，分别验目标失效、跳过、自然失败、强制与生效，逐行补齐 11.01～12 的三流、漏斗、重放和换槽对照。
   - 副本配置同席两个不同技能 ID 的精准，首项成功仍消耗 2 次技能流。此项是额外诊断，须先按同组重复拒绝规则核定注册合法性。另核对显式概率来源的席位、技能、世代及限次，[登记入口](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowSealsAndProb.cpp#L124)对非零实例直接收录。按同组拒绝、异组独立、跨席隔离补验。

3. **M5-R1-05 · OPEN**　公开轮询和请求序号已隔离。**实测**两局同种子、同手牌数，以釜底抽薪选对手唯一手牌。对手有无懈时席 0 看到首个盲选令牌 9002，换普通牌后为 9001。两局都放弃无懈。[私有选项](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L65)与[后续盲选](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L777)共用递增计数器。按请求隔离令牌分配和映射，保持旧令牌拒绝。补逐观察者的后续选项、公开装备/判定区实际内容、日志与交互对照。R2.05 只比后续序号及数组维度。

4. **M5-R1-06 · OPEN**　双报与原生数组已拒绝，决斗先写牌再扣次。**实测**沿用 R2.06 的 `SK_TWO_SLASH` 来源，将两底牌改为三张合法手牌，提交成功且手牌从 3 变 0。[共用收集器](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L610)只验证去重、归属、区域和转化权限，缺少来源规定的数量与牌面条件。[追杀](../../../Source/HeroKillCore/Private/Kernel/HKStrikeResolve.cpp#L625)仍读取单牌。统一按来源和用途定义底牌约束，验证同一双牌能力交一、二、三张及单转、跨区、零底牌、超距与重试。错误提交须保留请求、牌区、限次和预算，覆盖决斗、借刀、闪、群攻、无懈、救援和追杀。

5. **M5-R1-07 · OPEN**　延时放置/传雷派窗及嵌套分配成功路径已接通。**实测**双方各余一张暗拼，M07 监听挂起后放弃，S13 为 0，弃牌堆为 0。[StepSpecialInteractionFrame](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L248)每次重入都调用 [CanStartPindian](../../../Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp#L32)，共同移牌后双方空手，恢复提前完成。将启动资格与已提交续点分离，保证共同揭示、结果、剩余牌回收各一次。补 M06/M07 按席、末牌与非空、整批失败、S13 挂起取牌、各观察者揭示前后及嵌套失败回收。R2.07 的拼点描述在注释中，正文只测延时与直接分配。

6. **M5-R1-08 · OPEN**　[第 2 轮 D03](../../../Source/HeroKillTests/Private/HeroKillM5R2D03RealFramesTest.cpp#L56)已补真实非终局 B76/B289 对照。05.22 仍缺逐帧置顶证据。前 3 组从攻击、流失和延时进入子树后终局，后 4 组在无懈、顺弃、监听、特殊交互挂起时注入终局。混栈经过某帧无法证明该帧置顶时清理，且验收函数只要求离开进行态，故障也能满足。按[05.22](../../../PlanDocs/HK-CORE-006/Steps/28C-05.md#L169)逐类记录终局前栈顶种类及终局后胜负、续点、待消费结果、池槽、请求和禁止清区的断言。补 B6 实际换装世代及 B10 反序注册对照，现有末段仅验成环。**M2-D03 仍待核销**。

**交接**　执行者按 01、03、05～08 统一整改，保留已核销项和既有回归。复跑独立反例并附五项门禁及逐行对照，回写 IMPLEMENTATION.md 和 STATUS.md 后交第 3 轮 L2。当前两轮，无需归档。M6 持久化和切流、Step 39 的 M2-D05 继续按原计划承接。
