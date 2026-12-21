# 独立审核记录（REVIEW）

## Step 28 第 2 轮独立复审（2026-12-21｜Review Tier `L2`｜`APPROVED`）

**S28-R1-01～06 全部 RESOLVED，无 P0/P1/P2 阻断，无活动延期项。** 基线 `main@5395e9c`。按 [Step 28](../.claude/Plan.md#L254) 核对[本轮实施](IMPLEMENTATION.md)、代码、调用链及正式回归。第 1 轮七条失败断言对应路径均已通过。

### 逐项结论

- **S28-R1-01 · P1 · RESOLVED**　[B132 伤害父事件收尾](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L54) 先处理攻击、伤害根帧和锦囊续体，在无栈、无请求、无故障、未终局且原行动席死亡时才[清理并移交](../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L229)。[四人正式回归](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L561) 走致命伤害和放弃求药，挂起期间仍为 2，死亡后自动移至 3，回合计数只增 1，到期状态和死者手牌清空。非零先手、跳整回合及整轮计数通过。
- **S28-R1-02 · P1 · RESOLVED**　[团队死亡分支](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L454) 在清区前评估胜负，终局关闭请求并记录 B83 中断原因。[正式回归](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L718) 验证真人死判 EnemyWin 并保留手牌，末敌死判 AllyWin，预置非空手牌、武器和判定区的数量均不变。独立探针补验终局不再询问下一目标。
- **S28-R1-03 · P1 · RESOLVED**　[B81 团队救援](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L410) 实际回复后若仍濒死则保留当前询问席，Pass 推进，轮末按本轮是否实际回复决定重开。[正式三例](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L592) 覆盖同人两药 −1 → 0 → 1、主动让过后重开再救、全轮无回复死亡。独立探针另验盟友救援。
- **S28-R1-04 · P1 · RESOLVED**　[开局](../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L98) 新旧入口 Official 均拒重复英雄，真人只能为 Ally，旧演示同将及纯电脑双阵营正例保留。[显式伤害来源](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L261) 和[主动技能目标](../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L121) 在扣血或写意图前按本局人数校验。正式 7、−2 拒绝，−1 分别作为无来源、无显式目标放行。独立三席局再验来源 3 被拒，目标仍为 4 血。
- **S28-R1-05 · P1 · RESOLVED**　[七人转化](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L429) 座位 6 经主动技意图提交，无显式目标时由 0 响应，放行后 6 手牌净变动 0、弃牌堆加 1、请求与事件栈清空。[被动光环](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L303) 以 6→2 基础环距 3 配武器和坐骑，带状态锚点的范围光环使 3 → 5，减距光环使距离托底为 1，禁用后恢复范围 3、距离 2。原实体默认响应、末席排序、跨环死者缩距及 6→2 锦囊恢复均通过。
- **S28-R1-06 · P2 · RESOLVED**　[出牌前](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L129)及[回合末](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L530)的两处阶段说明已改为中文并保留枚举对照。

### 独立交叉验证

[HeroKill.Review28R2.TrickDeath 报告](../AutomationReports/Run_20261221_100220_a88db2/index.json) 1/1，零警告，退出 0。三席纯内存夹具中 0 为真人、1 为我方电脑、2 为末敌。由行动席 1 发起两目标测试锦囊，首项造成伤害，后项为摸牌。通过正式响应入口处理放行与救援，未手改生死或手调交接。三例均验证底牌入弃牌堆、无挂起、父子栈清空。

| 首项结果 | 观察结果 |
| --- | --- |
| 1 受 4 点伤害，座位 1、0 依次放弃救援 | 来源死亡，按[修订版 B76](../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L203)停止后续目标，行动席 1 → 2，回合只增 1。 |
| 2 受 4 点伤害并放弃 | AllyWin，末敌手牌不变，行动席仍为 1，回合增量 0。 |
| 1 受 5 点伤害，0 救至 0 后让过，第二轮再救至 1 | 恢复后续目标，2 可放行，原行动席 1 保持不变，回合增量 0。 |

### 五项硬门禁与边界

| 门禁 | 独立结果 |
| --- | --- |
| 中文注释 | 扫描 19 个已跟踪变更及 4 个新增 Source 文件，复核整改处，原两处问题已消除。 |
| 行数 | Source/Tools 手写文件 176 个，排除范围外 bundle.py，最长 S19A 992 行，无文件达到 1000 行。 |
| 编译 | UE 5.4.3 `D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，VS2022 MSVC 14.38.33145、SDK 10.0.19041.0。Build.bat HeroKillEditor Win64 Development -NoUBTMakefiles，探针编译 4/4、删除后重链 3/3，均退出 0、零编译警告。 |
| 无头回归 | 移除探针后 RunHeadlessTests.bat [独立全量 145/145](../AutomationReports/Run_20261221_100247_369761/index.json)，进程与完成日志退出 0，失败、含警告成功、漏跑、进行中均为 0。与[第 2 轮送审](../AutomationReports/Run_20261221_095842_fe091f/index.json)和[第 1 轮复跑](../AutomationReports/Run_20261221_095051_78816b/index.json)逐名一致，保留 [Step 27 全部 143 项](../AutomationReports/Run_20261221_093426_087695/index.json)，含 S26 十项、S27 三项、S19B Fuzz 与面板 Host 检查，另有 S28 两项。 |
| Git | git diff --check 与 git diff --cached --check 均退出 0，无新增尾随空白或构建污染。范围外 Tools/bundle.py、Tools/HeroKill_Bundle.md 未动。 |

验证限本机 Windows Editor 无头及隔离夹具，真实 %LOCALAPPDATA%/HeroKill 前后不存在。团队死亡与求药按 Seats 入口核验，旧双席保留演示兼容。独立探针以测试目标构造伤害，未验正式角色反击、多层无懈、UI 或发布包。临时探针已移除，仅回写审核与状态，未提交验收、未进入 Step 28A。

### 下一份提示词

> 读取 CRDocs，依据 Step 28 第 2 轮 L2 APPROVED 做 Step 28 验收收口，核对提交范围、刷新项目记忆和计划并独立提交。停在 Step 28，不进入 Step 28A。

---

## Step 28 第 1 轮独立审核（2026-12-21｜Review Tier `L2`｜`REJECTED`）

**5 项 P1 OPEN、1 项 P2 OPEN，无 P0。** 基线 `main@5395e9c`。按 [Step 28 验收标准](../.claude/Plan.md#L254)与 [HK-CORE-004](../PlanDocs/HK-CORE-004/PROPOSAL.md#L109) 核对[送审实现](IMPLEMENTATION.md)。正式全量复跑最终 145/145，但独立探针有 7 条失败断言，不能验收。

[独立探针 HeroKill.Review28.DeathAndSeats](../AutomationReports/Run_20261221_094937_fe9eef/index.json) 使用 S28 同源纯内存牌组。除旧入口特例外，三席为我方真人 0、我方电脑 1、敌方电脑 2，各 4 血。进入出牌阶段后通过 [ApplyDamageForTest 直调 Apply](../Source/HeroKillCore/Private/Battle/HeroKillBattleTestAccessor.cpp#L362)，按实际请求序号提交响应，未手改存活标志。以下 01～04 共六个场景，探针 1 项失败、Editor 退出 255。临时源码已移除。

### S28-R1-01 · P1 · OPEN — B132 非终局死亡没有自动交接

- 座位 1 先手，2 对 1 造成 4 点伤害，我方依次放弃救援。1 已死亡、双方仍有人、事件栈已空，行动席仍是 1，预期为 2。[伤害父事件收尾](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L59) 未接入 [HandleTurnOwnerDeathCleanup](../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L229)。全仓调用仅见[测试直接置死并手动收尾](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L406)。
- 按 [B132](../.claude/contexts/requirements-2026-12-18.md#L152)，保留原归属直至合法待处理效果结清，随后自动跳过未进入阶段，仅处理到期状态和限次并移交一次。正式回归走伤害与求药链，验证无正常回合末奖励、无提前换席、无重复推进，终局优先。

### S28-R1-02 · P1 · OPEN — B83 末敌死亡在判胜前已清区

- 0 击倒唯一敌方 2，放弃求药后正确判 AllyWin，但 2 的手牌从 2 张变为 0 张。[死亡分支](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L433) 只对真人先判负，电脑先执行 ClearSeatZones 再判阵营全灭。[B83](../.claude/contexts/requirements-2026-12-18.md#L75) 要求死亡确认导致终局时立即停止剩余效果。
- 在死亡移牌前判定终局并记录中断原因。补最后一名敌方阵亡时手牌、装备、判定区不迁移且不推进剩余目标的回归，同时保留非终局死亡正常清区和现有真人死亡保牌正例。

### S28-R1-03 · P1 · OPEN — B81 有药仍濒死时被强制换席

- 0 先手且持两张药，受 5 点伤害降至 −1，第一张救至 0，下一请求直接给 1。[救援分支](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L407) 立即递增 AskIndex，失去[逐张连续救援](../.claude/contexts/requirements-2026-12-18.md#L73)机会。[现有二轮测试](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L465) 只验证末位救援后回到起点。
- 允许当前救援者继续给药或主动结束，再按顺序推进。分别验证同人连续两张、主动让过后整轮有回复仍濒死则重开并允许先前放弃者再救、整轮无回复结束。保持跳过敌方及独立轮次。

### S28-R1-04 · P1 · OPEN — 旧双席正式入口和座位校验遗漏

- [开局](../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L98) 仅在 Seats 非空时做正式禁重。探针清空 Seats、指定 Official、Seat0Hero 与 Seat1Hero 同为 Same，旧入口仍成功。另将三人局唯一真人 0 配为 Enemy，仍能开局，[终局逻辑](../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L885) 却固定真人死亡判 EnemyWin，与[我方真人契约](../.claude/contexts/requirements-2026-12-18.md#L115)冲突。
- [伤害入口](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L249) 只查目标。三人局 SourceSeat=7、TargetSeat=0、基础伤害 1，实际返回成功且 0 体力 4 → 3。此为 Core 直接调用证据，未推断 UI 可达。
- 正式两条入口一致禁重，保留双席演示兼容。真人须归我方，纯电脑模拟单独保留。在任何副作用前按本局人数校验显式来源，区分允许的无来源哨兵与非法座位。补上述三例及边界拒绝后对局、血量、事件和资源不变断言。

### S28-R1-05 · P1 · OPEN — S28 正式回归缺转化默认目标及技能光环联验

- [七人测试](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L281) 覆盖实体默认响应 6→0，未走[转化提交](../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp#L598)。[距离场景](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L223) 摆放武器和两匹马，未注册能改变距离或范围的[被动技能光环](../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L245)。两条实现路径均存在，缺少本步要求的多人运行证据。
- 增补七人转化摸牌锦囊无显式目标时默认对手、实际受益者、挂起恢复和费用一次性断言，覆盖越界显式目标零副作用。6→2 基础距离 3 上叠加非零技能光环与装备，验证实际距离、范围及最低 1。保留原 145 项。

### S28-R1-06 · P2 · OPEN — 中文注释门禁

新增测试[第 129 行](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L129)和[第 375 行](../Source/HeroKillTests/Private/HeroKillS28MultiplayerCoreTest.cpp#L375)仅用英文阶段名描述流程。按[中文注释契约](../.claude/Plan.md#L11)补中文说明，可保留枚举名。随本轮整改，不单独作为 P1。

### 已通过部分与审核边界

- 动态开局、配印数组、挂起席校验、诊断、存活环距、末席排序、非零先手、跳整回合到期时钟、双阵营胜负及实体与转化默认对手查找均已改造。正式七人 6→2 锦囊抵消恢复、死者缩距、6 起跳敌求药、四人整轮、真人死亡保牌与 S27 三项通过。未逐一实测所有人数排列。
- [注册](../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp)、[限次与封锁](../Source/HeroKillCore/Private/Skills/HeroKillSkillUsageAndDisable.cpp)、[重验与排序](../Source/HeroKillCore/Private/Skills/HeroKillSkillRecheckAndQueue.cpp)、[内部声明](../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistryInternal.h) 分别 407、97、493、54 行，职责拆分成立。执行器与技能链传实际座位数，印与技能效果动态遍历。保留的双席诊断字段与演示分支不单独打回。
- 修订版 B76 的[锦囊后续目标](../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L203)与[追加攻击](../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L262)有来源死亡检查。正式锦囊用例手动置死后中止后续询问并清栈通过，未据此认定真实致死反击已贯通。当前抵消仍为单目标单次，完整多层无懈与嵌套反击按 [28A](../.claude/Plan.md#L267) 联验，不在本轮提前验收或单独打回。

### 独立五项硬门禁

| 项目 | 结果 |
| --- | --- |
| 中文注释 | 19 个已跟踪与 4 个新增 Source 文件，发现两处英文流程注释，见 06。 |
| 行数 | Source/Tools 手写文件 176 个，排除外部 bundle.py，最长 S19A 992 行，达到 1000/1500 行均为 0。 |
| UE 编译 | `D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，VS2022 MSVC 14.38.33145，SDK 10.0.19041.0。Build.bat HeroKillEditor Win64 Development -NoUBTMakefiles，探针 4/4、移除后重链 3/3，退出 0，零编译警告。 |
| 无头回归 | RunHeadlessTests.bat [首次 144/145](../AutomationReports/Run_20261221_095014_58a39d/index.json)，仅 S19B.Tools.BuildPanelLocalHostGuard 连接中止 WinError 10053，退出 255。未改代码[复跑 145/145](../AutomationReports/Run_20261221_095051_78816b/index.json)，进程及完成日志退出 0，零失败、警告、漏跑、进行中。与[送审](../AutomationReports/Run_20261221_094624_c08637/index.json)逐名一致，[原 143 项](../AutomationReports/Run_20261221_093426_087695/index.json)含 S19B Fuzz 全保留，仅新增两项 S28。未将首次连接异常归因于本步。 |
| Git | 两项 diff --check 均退出 0，含 cached。新增源码无尾随空白，未见构建污染。外部 Tools/bundle.py、Tools/HeroKill_Bundle.md 未动。 |

限本机 Windows Editor 无头及隔离夹具，真实 %LOCALAPPDATA%/HeroKill 前后不存在。无活动延期项，未改业务代码、未提交验收、未进入 Step 28A。

### 给执行者的下一份提示词

> 读取 CRDocs，按 Step 28 第 1 轮 L2 REVIEW.md 闭合 S28-R1-01～06。将七条失败断言转为正式回归，贯通 B132 自动交接、B83 全灭先判停、B81 连续救援，补旧入口正式禁重、真人阵营与伤害来源校验、七人转化默认响应和技能光环联验，修正中文注释。复跑五项门禁，更新 IMPLEMENTATION.md 与 STATUS.md，交第 2 轮独立复审后停下，不提交验收、不进入 Step 28A。

---

> Step 27 第 4～6 轮独立复审（终审 `APPROVED`，提交 `5395e9c`）已完整归档至 [`archive/2026-12-21_Step27_第4至6轮整改与终审通过审核/REVIEW.md`](archive/2026-12-21_Step27_第4至6轮整改与终审通过审核/REVIEW.md)。
