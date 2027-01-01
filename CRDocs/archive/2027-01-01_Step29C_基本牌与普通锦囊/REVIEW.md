# 独立审核记录（REVIEW）

<a id="s29c-r2"></a>

## Step 29C 第 2 轮独立 L2 · 2027-01-01

**APPROVED**　codex/architecture-eval，3d14f44 加送审工作树。[任务单](../PlanDocs/HK-CORE-005/Steps/29C.md) 13/13 等价，四项工程门禁缺口全部核销。未发现新的正常可达 P0、P1 或独立 P2。原第 1 轮结论与失败记录保留在下方。

### 逐项复核

- **S29C-R1-01 · RESOLVED**　对照 0ea266e 的 HeroKillS29OfficialCardsTest.cpp 282～364 与[旧名迁移](../Source/HeroKillTests/Private/HeroKillS29CLegacyTest.cpp#L70)。种子 29001，三席各五张按轮交错，实际推进到出牌阶段。持闪、无懈、满血药均拒绝，首问席 0，席 1 抵消后手牌减一。探囊与釜底分别过三席，盲选令牌替代下标，席 0 净数不变、席 2 减一，杀后席 1 体力 3 且守恒。旧名在专项与全量均唯一成功。
- **S29C-R1-02 · RESOLVED**　[局 29340](../Source/HeroKillTests/Private/HeroKillS29COfficialCardsTest.cpp#L697) 席 0 手持实体 1 无懈、4 无中，席 1 手持 2 无懈。无请求时拒绝原因命中牌种不匹配。窗内错席拒绝后按原号放弃再由席 1 支付。两次拒绝均经 138～168 比对牌区、请求、次数、预算和三流。
- **S29C-R1-03 · RESOLVED**　对照[三牌同号表](IMPLEMENTATION.md#第-2-轮整改--2027-01-01)和 29B-01～11。无中十项全量保留。釜底、探囊[复跑 116～280](../Source/HeroKillTests/Private/HeroKillS29CReverifyTest.cpp#L116)覆盖远席代答、七席跳死、非终局目标死亡、预算、0～3 层。席 1 先过再付，席 2 两次支付后跳空手，N02 分别 3/6/8/10 次，奇数抵消，偶数实际弃一或夺一。主测试 793～949 核配置、探囊锁后失马、C03 付款挂起及真人死亡停问。无中与釜底无距离限制。
- **S29C-R1-04 · RESOLVED**　[逐区差集](../Source/HeroKillTests/Private/HeroKillS29COfficialCardsTest.cpp#L348)每次新增弃牌恰为釜底和所选区实体，另局 C04 费用清空后仅费用与底牌入弃。[局 29338](../Source/HeroKillTests/Private/HeroKillS29COfficialCardsTest.cpp#L654)核原堆末张与回收无懈入手，D07 数量二、无 D08，仅无中留弃。该例 Contains 只证明组成，顺序另由[实际分段抽牌](../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L110)、[写点](../Source/HeroKillCore/Private/Kernel/HKCardDrawWritePoint.cpp#L104)及[既有 D06(1) → D07(2) 顺序回归](../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L430)交叉确认。

### 挂起与矩阵

[恢复用例](../Source/HeroKillTests/Private/HeroKillS29CReverifyTest.cpp#L283)与[独审轨迹](../AutomationReports/Run_20270101_170403_f8a1bf/index.json)相符。两牌均由席 0 对席 1 使用，根 2。C03 付款子窗席 1、请求 1、预算 4/0。以下各行两牌分别执行，子窗席 2，先拒旧无懈号和错席，再以原号确认并拒旧子窗号。

| 挂起时点与最终层数 | 链 / 父 / 子窗 / 请求 | 已付无懈 / 已弃 / 预算已用与预留 | 恢复动作 |
| --- | --- | --- | --- |
| M02 一、二层 | 5 / 10 / 11 / 3 | 1 / 1 / 6 与 0 | 完成回收后原链从席 0 重问，无重复弃置 |
| N03 一、二层 | 4 / 4 / 9 / 1 | 1 / 1 / 4 与 0 | 席 0 重问，每张只发一次 N03 |
| N04 零层 | 4 / 4 / 8 / 1 | 0 / 0 / 3 与 0 | 不重问，提交手牌令牌后弃一或夺一 |
| N04 一层 | 4 / 4 / 12 / 1 | 1 / 1 / 4 与 0 | 不重问，不选牌，抵消结清 |

[主测试](../Source/HeroKillTests/Private/HeroKillS29COfficialCardsTest.cpp)行号按本轮更新，逐项承接首轮依据。

| 29C | 判定 | 断言位置与结果 |
| --- | --- | --- |
| 01、02、03 | 各等价 | 205～266 首杀命中，超距与再杀拒绝，主动闪拒绝、响应闪不退次 |
| 04、05 | 各等价 | 268～324 满血拒绝、受伤回一、队友负一经零回一 |
| 06、08 | 各等价 | 326～485 三区弃置、全空禁发、费用清空安全收尾 |
| 07、13 | 各等价 | 487～594 超距拒绝，队友牌解绑可重挂，分局盲取、夺马、取判定，M09 增一且 M08 不变 |
| 09、10 | 各等价 | 596～737 反制奇偶、缺口、回收、窗内外。无中非法他席另见 [29B 预检](../Source/HeroKillTests/Private/HeroKillS29BNullifyTest.cpp#L256) |
| 11 | 等价 | 739～791 旁观不可见，裸实体、冲突及旧令牌拒绝，新令牌成功 |
| 12 | 等价 | 793～949 及复跑 116～390，见 R1-03 与上表 |

### 独立门禁与边界

- 四份源码 SHA256 与交接一致。对基线仅 [HKTrickFlow](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L45) 改生产代码，三牌在付款前校验正式定义与响应，反制后进入[摸牌或逐区选择](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L408)。本轮整改仅测试变化。中文注释、两类 git diff --check 通过，仅换行提示，未跟踪仅三份测试。
- StaticGuard.bat 退出 0，303 文件最长 990 行，主测试 952 行，HKTrickFlow.cpp 755 行。
  - [静态红线] ERROR 0 / WARN 0 / INFO 16
  - [静态红线通过] 无阻断项。
- BuildEditor.bat 退出 0，D:/Ga/UEEngine/UnrealEngine-5.4.3-release，Win64 Development，SDK 10.0.19041.0。目标已最新，无新增错误或警告，未强制重编。
- RunHeadlessTests.bat [旧名前缀 S29. 2/2](../AutomationReports/Run_20270101_170341_e9cf1f/index.json)、[S29C 11/11](../AutomationReports/Run_20270101_170403_f8a1bf/index.json)、[全量 567/567](../AutomationReports/Run_20270101_170419_cfcaaa/index.json)，完成日志与脚本均退出 0，无警告、失败、未跑或进行中。逐名对照 07beaf、816cb9 零缺失，较首轮只增加旧聚合名和 ThreeLayerAndRedecide。174 原名、159 项 S28C、S19B.Fuzz 均在。
- 仅验编辑器内核、正式牌定义、受控牌序与受限监听。旧聚合沿用历史构造牌组。判定区摆局不代替 29D，转化仿用留 29L，英雄、印、UI、AI 实机和[延期](DEFERRED.md)未核销。

<a id="s29c-r1"></a>

## Step 29C 第 1 轮独立 L2 · 2027-01-01

**REJECTED**。codex/architecture-eval，基线 3d14f44 加送审工作树。未发现已证实的正常玩法 P0/P1，未新增独立 P2。以下为批准用例和本步必交断言缺失，按[门禁](README.md#分级和收口)单列。已发现的 565 项均成功，仍不能核销缺失的正式路径。

### S29C-R1-01 · OPEN · 旧聚合用例未接入

[TRACE 第 43～48 行](../PlanDocs/HK-CORE-005/TRACE.md#L43)明确要求 29C 恢复 HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal 原名与完整断言。[历史 186 项](../AutomationReports/Run_20261221_224731_7b18cb/index.json)有此名，当前源码和独审全量均无。单独执行 RunHeadlessTests.bat --filter StartsWith:HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal，Run_20270101_155743_ca7ddd 无 index.json，UE 和脚本退出 255。保留原始输出如下。

> LogAutomationCommandLine: Error: No automation tests matched 'StartsWith:HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal'
>
> **** TEST COMPLETE. EXIT CODE: -1 ****

反查 0ea266e 的 Source/HeroKillTests/Private/HeroKillS29OfficialCardsTest.cpp 第 282～364 行。按统一内核恢复三席同局的出牌阶段、主动闪和无懈及满血药拒绝、无中首问与席 1 反制后手牌减一、探囊取席 1 手牌净数不变、釜底拆席 2 手牌减一、杀命中后席 1 体力为 3 和牌区守恒。按现有发牌顺序构造实体，用当前盲选令牌替代旧下标。逐项列出新旧断言与交互变化，保留新增分项测试。

### S29C-R1-02 · OPEN · 29C-10 窗外拒绝未使用持有的无懈

[局 29340](../Source/HeroKillTests/Private/HeroKillS29COfficialCardsTest.cpp#L625)按[逐轮发牌](../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L651)，席 0 持实体 1 无中、4 杀，唯一无懈为席 1 的实体 2。第 632 行却取席 0 的无懈，[查找失败](../Source/HeroKillTests/Private/HeroKillS29COfficialCardsTest.cpp#L75)返回 0。[预检](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L276)先以底牌不存在拒绝，未走到真实牌种判定。窗内错席拒绝、原号改答与合法反制通过。

让当前出牌席实际持有无懈，先断言实体、牌名、所有者、区域及无开放请求，再核窗外拒绝原因与状态不变。保留合法响应对照。横查同类负例，避免无效实体提前返回。此项只说明必测分支缺证，没有证明可在窗外打出无懈。

### S29C-R1-03 · OPEN · 29C-12 跨步复跑缺项

[29C-12](../PlanDocs/HK-CORE-005/Steps/29C.md#L51)和[TRACE](../PlanDocs/HK-CORE-005/TRACE.md#L62)要求逐模式对照 29B-01～11。[主测试 781～835](../Source/HeroKillTests/Private/HeroKillS29COfficialCardsTest.cpp#L781)两牌均只跑 0～2 层。席 1、2 各持一张，遇合法付款即出，无法证明第三层或同席先放弃后反制。[复跑 205～272](../Source/HeroKillTests/Private/HeroKillS29CReverifyTest.cpp#L205)只在一层抵消时挂起 N03/N04，未走 N04 恢复后实际选牌，也未复跑[无懈回收 M02 续点](archive/2027-01-01_Step29B_逐目标无懈与父窗口恢复/REVIEW.md#s29b-r2)。现有偶数层只专门断言探囊 M09，釜底未断言目标实际弃牌。

按 S29-A07 补两牌三层、跨层改答、回收等待、关闭后生效与抵消对照。验证旧号拒绝后原号继续，记录父子事件、请求号、游标、底牌、预算和目标区变化。列三牌同号表，无中可逐行引用本次全量中保留的 29B 用例，不适用项注明依据。

### S29C-R1-04 · OPEN · 29C-06 弃牌去向与 B127 回收

- [三区选弃 331～378](../Source/HeroKillTests/Private/HeroKillS29COfficialCardsTest.cpp#L331)核了选项、装备和判定区为空、M17、无 M09 与守恒。未逐次核原手牌减少和所选实体确实入弃牌堆。后续空区例也只核来源变空。分别对比源区差集和弃牌堆，区分釜底自身回收、额外费用与目标被弃实体。
- [任务单实施顺序第 5 条](../PlanDocs/HK-CORE-005/Steps/29C.md#L28)要求核无中反制后的牌堆回收。[564～621](../Source/HeroKillTests/Private/HeroKillS29COfficialCardsTest.cpp#L564)两层时原堆足两张，短堆时没有弃牌可洗。矩阵 09 的实得与 D08 已通过。另补两层后原堆余一张、已付无懈可洗的正例，核先摸原堆再补足、结算中无中不入洗、无错误缺口及守恒。

### 矩阵逐项复核

行号见[主测试](../Source/HeroKillTests/Private/HeroKillS29COfficialCardsTest.cpp)和[复跑](../Source/HeroKillTests/Private/HeroKillS29CReverifyTest.cpp)。

| 编号 | 判定 | 独审依据 |
| --- | --- | --- |
| 29C-01 | 等价 | 205～231，首杀挂闪、放弃扣一血，底牌回收且计次。 |
| 29C-02 | 等价 | 205～235，超距和同回合再杀拒绝，核牌区、次数、预算及三流。 |
| 29C-03 | 等价 | 236～266，持闪主动提交拒绝，响应闪不伤、不退杀次数。 |
| 29C-04 | 等价 | 268～295，满血拒绝，受伤自用 3→4，满血再拒。 |
| 29C-05 | 等价 | 296～324，队友 −1→0 仍求药，第二次回到 1 结清。 |
| 29C-06 | 未完成 | 326～455，三区候选与全空禁发通过，逐区弃置去向见 R1-04。 |
| 29C-07 | 等价 | 457～496，超距拒绝，取队友画地后 M17、M09 各一次，可重挂。判定区初态由受限入口布置。 |
| 29C-08 | 等价 | 379～410，C04 费用清空唯一手牌，反制结束后无选牌请求、空栈、无结算残留。 |
| 29C-09 | 等价 | 564～621，一层零张、两层两张，余一和双空的 D08 分别为 1、2。另见 R1-04。 |
| 29C-10 | 未完成 | 623～653，窗外底牌为 0，见 R1-02。 |
| 29C-11 | 等价 | 655～707，目标与旁观席无候选，裸 ID、冲突声明、旧令牌拒绝后新令牌成功。 |
| 29C-12 | 未完成 | 709～866 及复跑 116～272，锁后失马、七席跨零、死亡、超限与部分挂起通过，见 R1-03。 |
| 29C-13 | 等价 | 497～561，三局盲取、夺马、取画地，M09 加一、M08 不变。防马入手且槽空，[距离预检](../Source/HeroKillCore/Private/Kernel/HKPrecheckService.cpp#L89)实时读槽，画地可重挂。 |

### 独立门禁与边界

- 复核三份源码摘要与[交接](IMPLEMENTATION.md)一致。正式普通锦囊在 [HKTrickFlow](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L49)统一验证定义与响应后才支付，经逐目标反制进入[实时三区选择](../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L601)。中文注释、两类 git diff --check 通过，仅换行提示，未跟踪仅两份新测试。
- StaticGuard.bat 退出 0，302 文件最长 990 行，Kernel 81 文件最长 794 行，HKTrickFlow.cpp 755 行。
  - [静态红线] ERROR 0 / WARN 0 / INFO 15
  - [静态红线通过] 无阻断项。
- BuildEditor.bat 退出 0，D:/Ga/UEEngine/UnrealEngine-5.4.3-release，目标已是最新，无新增错误或警告，未强制重编。UBT 日志记录 VS2022 14.38.33145、SDK 10.0.19041.0。
- RunHeadlessTests.bat [S29C 定向 10/10](../AutomationReports/Run_20270101_155609_7c767d/index.json)、[全量 565/565](../AutomationReports/Run_20270101_155624_816cb9/index.json)，完成日志正常，编辑器和脚本退出 0，警告、失败、未跑、进行中均为 0。相对 07beaf 的 555 项只新增上述十项，174 原名、159 项 S28C 和 S19B.Fuzz 保留。旧名专项另跑失败见 R1-01。
- 两牌付款 C03 窗均为根 2、席 1、请求 1、预算 4/0。N03、N04 依次核到链 4 下的窗 9、12，席 2、请求 1、付款一次。仅证明对应分支。证据限编辑器内核、正式牌子集和受限监听。保留 29D 延时、29L 转化仿用与[既有延期](DEFERRED.md)。

- 前序 [Step 29B 第 2 轮独立 L2](archive/2027-01-01_Step29B_逐目标无懈与父窗口恢复/REVIEW.md#s29b-r2) 已 `APPROVED` 并提交于 `3d14f44`。
