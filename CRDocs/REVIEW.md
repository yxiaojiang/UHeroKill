# 独立审核记录（REVIEW）

<a id="s29d-r2"></a>

## Step 29D 第 2 轮独立 L2 · 2027-01-01

**APPROVED**　codex/architecture-eval，51a1361 加送审工作树。[任务单](../PlanDocs/HK-CORE-005/Steps/29D.md) 13/13 等价，S29-A01 在 29D 范围核销。首轮五项均已解决，未发现正常路径 P0/P1。另有非阻断测试维护建议，见下文。第 1 轮原文保留。

### 逐项核销

- **S29D-R1-01 · RESOLVED**　逐项对照[两牌同号表](IMPLEMENTATION.md#第-2-轮整改--2027-01-01)。[复跑 192～451](../Source/HeroKillTests/Private/HeroKillS29DReverifyTest.cpp#L192)中 29B-01～04 验第三席、0～3 层、改答和两牌从席 6 跨零跳过死席 1。07 由席 1 正式自挂雷或席 0 放画地，N02 宿主非终局死亡后原牌入弃，无 J04，推进到席 2。08 两牌均无限距，限距由 29C 承担。09 [两牌分别清空响应表](../Source/HeroKillTests/Private/HeroKillS29DDelayedTest.cpp#L302)均写前拒绝。11 两牌均在 N02 真人宿主阵亡后 EnemyWin，停问且无 J04/J11。05、06、10 的实测见下。
- **S29D-R1-02 · RESOLVED**　[恢复测试 453～593](../Source/HeroKillTests/Private/HeroKillS29DReverifyTest.cpp#L453)命中两牌共 14 个子窗，原无懈提交重放、错席、旧子窗均拒绝，核请求、栈、次数、牌区、预算及三流。原号确认后席 2 仅摸一。N03 逐张，N04 一次，奇数 J04 为零，偶数一次。画地本回合分别进出牌或弃牌，雷分别传递或炸三弃置。逐实体实付和回收另由独审补测确认。
- **S29D-R1-03 · RESOLVED**　[连续改判 621～714](../Source/HeroKillTests/Private/HeroKillS29DDelayedTest.cpp#L621)按花色点数选牌。画地首改红桃 9，末改梅花 8，跳过出牌。雷首改黑桃 6，末改红桃 9，不伤且传席 1。次位看到首改实体，旧牌立弃，唯一 J07 绑定末改实体与 Unmatched，结算区清空。[求值写点](../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L611)读取最后实体。画地局原翻为红桃 3，雷局席 1 先摸两张才原翻黑桃 5。
- **S29D-R1-04 · RESOLVED**　[双雷 326～342](../Source/HeroKillTests/Private/HeroKillS29DDelayedTest.cpp#L326)按正式黑桃 A、红桃 Q 首挂后拒第二张，原实体仍在判定区，禁重在[绑定写前](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L148)返回。主测试 232～241、460、601、803 均锁同一回合与宿主，逐步从判定进摸牌和出牌。501～504 翻后拒绝再用原改判请求收尾，588～589 无费取消拒绝后原号支付。
- **S29D-R1-05 · RESOLVED**　五份源码 SHA256 逐项匹配。按换行数加一，Startup 422、DelayedFlow 799、Legacy 263、DelayedTest 975、Reverify 594。两份内核与首轮哈希相同。相对 51a1361 仍有启动解析、正式配置与目标校验、反制白名单、宿主死亡及 J11 恢复差异。[旧聚合](../Source/HeroKillTests/Private/HeroKillS29DLegacyTest.cpp#L160)局 A 补两次双席计数，两个 0ea266e 旧名及首轮有效结果保留。

### 独立恢复与预算证据

[定向挂起记录](../AutomationReports/Run_20270101_173455_a0e642/index.json)与[独审补测 2/2](../AutomationReports/Run_20270101_173614_1dfd03/index.json)互证。复用本轮局面，在独立测试副本增加恢复快照，按实体 2、4 统计 C03、M03 手牌到结算、M03 结算到弃牌。14 局共 28 组对照，使用者三项均为 1，未使用者均为 0。下表子窗均为席 2，数字依次为子事件、父事件、请求号。

| 时点与最终层数 | 画地挂起 | 雷挂起 | 原号确认后 |
| --- | --- | --- | --- |
| C03 一层 | 34/33/1 | 113/112/1 | 原链 31、109 重问 |
| M02 一、二层 | 37/36/3 | 116/115/3 | 原链 32、110 重问 |
| N03 一、二层 | 35/31/1 | 114/109/1 | 原链 31、109 重问 |
| N04 零层 | 35/31/1 | 113/109/1 | 不重问，翻一次 |
| N04 一层 | 38/31/1 | 117/109/1 | 不重问，不翻牌 |

前三行画地恢复到席 1 请求 1000002，雷恢复到席 0 请求 1000003。29B-10 两局付款前已用预算 3，支付实体 2 后进入子事件 35、114，确认请求 2、3 时均已用 5。BudgetExceeded 时预留为零、C03 一次、已付无懈入弃、N03 尚未发布。对应[无懈回收先于 N03](../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L28)。

### 矩阵和工程门禁

| 29D | 本轮判定 | 复核位置 |
| --- | --- | --- |
| 01、02 | 各等价 | 主测试 256～401，转化后禁重、双雷及后放先判 |
| 03、04、05 | 各等价 | 403～619，奇偶、翻后关闭、红桃与非红桃、取消留置再判 |
| 06、07、08 | 各等价 | 621～809，末改求值、黑桃 1/2/9/10、双空不改判 |
| 09、10 | 各等价 | 811～878，跳死亡、同名、免疫，留回或弃置不循环 |
| 11、12 | 各等价 | 880～974，救回取得与真人雷伤终局停判 |
| 13 | 等价 | 复跑 192～593 与上述独审补测，29B 适用行已覆盖 |

- StaticGuard.bat 退出 0，306 文件，最长 990 行。两类 git diff --check 通过，仅换行提示。未跟踪仅三份送审测试。
  - [静态红线] ERROR 0 / WARN 0 / INFO 17
  - [静态红线通过] 无阻断项。
- BuildEditor.bat 退出 0，D:/Ga/UEEngine/UnrealEngine-5.4.3-release，Win64 Development，目标已最新。独审临时测试已移除，Build.bat -gather 以 VS2022 14.38.33145、SDK 10.0.19041.0 重新链接测试模块，退出 0。核对链接输入和 DLL 无临时测试，[恢复后定向 13/13](../AutomationReports/Run_20270101_173659_c1aed4/index.json)。
- RunHeadlessTests.bat [旧名 4/4](../AutomationReports/Run_20270101_173441_ca4980/index.json)、[定向 13/13](../AutomationReports/Run_20270101_173455_a0e642/index.json)、[全量 582/582](../AutomationReports/Run_20270101_173510_94e920/index.json)。UE、脚本与完成日志均为 0，无警告、失败、未跑或进行中。与首轮独审及本轮执行报告逐名相同，29C 的 567 项、174 原名、159 项 S28C 和 S19B.Fuzz 全保留。
- **非阻断维护建议**　复跑 553 行比较两个本地计数，不能单独证明实际扣牌。下次维护可固化上述逐实体统计。主测试 631～632、659～660 注释及实施记录中的原翻牌面与实际牌序部分不符，后续按本轮核对值校正。两次改判的结果相反，未影响判定结论。
- 范围限编辑器内核、正式牌定义、受控牌序与受限监听。天香、变法、集权、免疫及转化仿用按后步复验，未验 UI、AI 真人实机或发布包。[延期](DEFERRED.md)不变。

<a id="s29d-r1"></a>

## Step 29D 第 1 轮独立 L2 · 2027-01-01

**REJECTED**　codex/architecture-eval，51a1361 加送审工作树。玩家与 AI 都可能连续改判、重复持雷或在判定前反制。当前正式入口未发现已证实的正常玩法 P0/P1。以下四项均属[必交验收门禁](README.md#分级和收口)，不能据此推断生产结算错误。保留已通过的旧名和分项断言。

### S29D-R1-01 · OPEN · 29D-13 两牌跨步复验缺项

[TRACE 第 62 行](../PlanDocs/HK-CORE-005/TRACE.md#L62)要求两牌分别对照 [29B-01～11](../PlanDocs/HK-CORE-005/Steps/29B.md#L39)。[复跑](../Source/HeroKillTests/Private/HeroKillS29DReverifyTest.cpp#L238)第 238 行注释写了真人宿主 N02 阵亡，实际 285～315 只杀非真人席 1。主测试 864～889 的真人死亡发生在雷伤中，此时无懈链已经结束。以下为两牌同号核查，整改时附用例、断言与报告。

| 29B | 画地与雷的独审结果 |
| --- | --- |
| 01、03、04 | 160～232 两牌均有第三席支付、0～3 层与改答。保留 N02、N03、N04 计数，画地奇数层同回合结果见 R1-04。 |
| 02 | 246～283 画地从 0 起至 6 结束，未跨 6→0。雷从 6 起跨零。画地改为对非零宿主放置，核跨零跳死。 |
| 05、06 | 两牌已有 M02、N03、N04 挂起，恢复缺证见 R1-02。 |
| 07 | 两牌非终局停问且无 J04。雷在 304 行由测试入口直接从席 0 手牌放入席 1 判定区。补席 1 正式自挂后自然轮转，核死亡清理后原实体去向、不退款和继续推进。 |
| 08 | 两牌均无距离上限，限距正例由 29C 探囊承担。 |
| 09 | [主测试 278～298](../Source/HeroKillTests/Private/HeroKillS29DDelayedTest.cpp#L278)仅画地清空响应表，雷只改点数、伤害。补雷缺响应配置拒绝及状态守恒。 |
| 10 | 317～332 只测雷，推进至判定即失败，无实际无懈提交，仅核 Faulted 与手牌。两牌均须在真实请求跨挂起累计预算，核 BudgetExceeded、付款前后实体、N03 与预留。 |
| 11 | 两牌均缺反制期间真人死亡。用受限子事件触发，核终局原因、停问、无后续翻牌或传递。 |

### S29D-R1-02 · OPEN · 挂起轨迹没有证明恢复只结算一次

[PublishResume 370～418](../Source/HeroKillTests/Private/HeroKillS29DReverifyTest.cpp#L370)记录挂起快照，未断言最终 Paid、下一应询席、无懈实体的支付与回收次数或 J04 次数。411 与 416 两行对画地奇偶层都只检查弃牌堆包含原牌。若恢复时少付一层或多翻一张同花色牌，该判断仍可通过。另一个无挂起用例的计数无法覆盖这里。

- 参照 [29B 原断言](../Source/HeroKillTests/Private/HeroKillS29BNullifyTest.cpp#L405)，两牌补无懈支付 C03 子窗，保留回收 M02、逐张 N03 与关闭 N04。核实命中指定事实、层数、按实体支付与回收各一次、N03 逐张、N04 一次。M02/N03 恢复从宿主重问，N04 不重开。奇数不翻，偶数仅翻一次，再验当回合阶段或雷的实际去向。
- 按[共用断言](../PlanDocs/HK-CORE-005/GUIDE.md#L77)保留原提交，拒旧号、错席后比较请求、牌区、费用次数、预算与随机流，再用原号继续。补恢复后的事件、席位、目标、游标与付款记录。当前 392、399 行从新窗拼旧序号，只能证明序号拒绝。

### S29D-R1-03 · OPEN · 29D-06 不能区分首次与最终改判

[局 29460、29461](../Source/HeroKillTests/Private/HeroKillS29DDelayedTest.cpp#L580)按逐轮发牌，席 1 先得实体 2 梅花 4，再得 4 红桃 9。[FindHand](../Source/HeroKillTests/Private/HeroKillS29DDelayedTest.cpp#L75)取首张杀，593 行实际选梅花 4。画地首次与末次均非红桃，雷两次均非黑桃，误用第一次替换牌也能得到当前预期。已证明次位可见新牌和旧牌立即入弃。

按 B102 锁定改判席序及实体花色点数，令两次替换的命中结果相反。两牌均核[唯一 J07 的实体与判定结果](../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L611)、最终牌去向及实际跳过、伤害或传递。保留逐次旧牌立即弃置检查。

### S29D-R1-04 · OPEN · 同名雷自挂及当回合阶段证据

- [TRACE 第 95 行](../PlanDocs/HK-CORE-005/TRACE.md#L95)要求同名雷自挂拒绝。主测试 267～276 只有雷放他席与转化画地禁重，双雷留回例为不同席各挂一张。[旧 S28A](../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L569)两次放他席不经过正式自挂规则。用正式定义让同席持两张雷，先自挂，再拒第二张，核原绑定、手牌、费用、预算与三流不变。
- [AdvanceUntilSeatPlay 192～217](../Source/HeroKillTests/Private/HeroKillS29DDelayedTest.cpp#L192)可结束当前回合并跨其他席再找出牌阶段。417、550、721 行无法排除本回合误跳、下回合才出牌。对一层抵消、翻前取消、无牌可判三局，直接从本次判定逐步断言摸牌和出牌，保持同一回合。537 行无费取消拒绝后补状态比较，使用原请求支付。457 行翻后拒绝后继续原改判请求并核收尾。

### 矩阵逐项判定

行号见[主测试](../Source/HeroKillTests/Private/HeroKillS29DDelayedTest.cpp)与[复跑](../Source/HeroKillTests/Private/HeroKillS29DReverifyTest.cpp)。

| 29D | 判定 | 证据 |
| --- | --- | --- |
| 01 | 等价 | 232～299 授权转化杀为画地后原生同名禁重。另交 TRACE 雷自挂见 R1-04。 |
| 02 | 等价 | 304～355 后放画地先问，再判雷，J09/J10 各二。 |
| 03 | 未完成 | 360～459 两牌支付一、二层，画地不跳与翻后重试见 R1-04。 |
| 04 | 等价 | 462～500 红桃可杀，非红桃跳至弃牌，摸牌与结束阶段保留。 |
| 05 | 未完成 | 506～564 留置、无翻无传与下次重判通过，同回合与拒绝见 R1-04。 |
| 06 | 未完成 | 570～630 见 R1-03。 |
| 07 | 等价 | 635～678 黑桃 2、9 无源 H09 三伤，无 H08，1、10 传递。 |
| 08 | 未完成 | 681～723 双空不问改判、雷传递通过，画地见 R1-04。 |
| 09、10 | 各等价 | 729～792 跳死亡、已有雷和免疫席，留回或弃置不循环。 |
| 11 | 等价 | 798～862 两药救回后 H09 取得雷，判定牌独立弃置。 |
| 12 | 等价 | 864～889 底层画地受限预置，正式雷伤终局，J09 一次，无后续取得。 |
| 13 | 未完成 | 复跑 160～421，见 R1-01、02。 |

### 独立证据与边界

- 五份 SHA256 与[交接](IMPLEMENTATION.md)一致。检查 [启动解析](../Source/HeroKillCore/Private/Kernel/HKBattleFlowStartup.cpp#L34)、[放置与绑定](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L126)、[自然判定](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L222)、无懈后宿主死亡保护、判定、雷伤与 J11/J10 收尾。正式配置校验在目录命中时执行，未把无目录旧夹具视作正式输入。
- 对照 0ea266e 的 HeroKillS29OfficialCardsTest.cpp 第 493 行起与 HeroKillS29DelayedFormalTest.cpp 第 21 行起。[旧名迁移](../Source/HeroKillTests/Private/HeroKillS29DLegacyTest.cpp#L124)恢复自然阶段、禁自放、禁重、跳出牌、双雷留回和默认两席询问后黑桃五炸三。聚合例两次固定放弃改用 DeclineAll，建议显式保留两席计数。默认雷例已核两席。S29-A01 待上述缺口复审后整体核销。
- [定向轨迹](../AutomationReports/Run_20270101_172423_f8b300/index.json)确认 12 条子窗记录。画地 M02、N03、N04 零层及一层的窗号为 35、35、35、38，雷为 114、114、113、117。应答席 2，M02 请求 2，其余请求 1。证据仅限所记录的挂起点。
- StaticGuard.bat 退出 0，306 文件最长 990 行。**P2 · S29D-R1-05**　交接行数不符。按换行数加一实测 HKDelayedFlow.cpp **799**、HKBattleFlowStartup.cpp 422，Legacy、Delayed、Reverify 分别 243、893、424。修正交接，延时文件仍低于 800，后续扩展先评估职责余量。
  - [静态红线] ERROR 0 / WARN 0 / INFO 16
  - [静态红线通过] 无阻断项。
- BuildEditor.bat 退出 0，D:/Ga/UEEngine/UnrealEngine-5.4.3-release，Win64 Development，SDK 10.0.19041.0，目标已最新，无新增错误警告，未强制重编。中文注释与两类 Git 差异检查通过，仅换行提示，未跟踪仅三份测试。
- RunHeadlessTests.bat [旧名 4/4](../AutomationReports/Run_20270101_172408_14c35a/index.json)、[定向 13/13](../AutomationReports/Run_20270101_172423_f8b300/index.json)、[全量 582/582](../AutomationReports/Run_20270101_172438_052702/index.json)。完成日志、UE 与脚本退出 0，无警告、失败、未跑或进行中。与执行报告逐名一致，较 29C 的 cfcaaa 仅增两个旧名和十三项定向，174 原名、159 项 S28C 与 S19B.Fuzz 均保留。
- 仅验编辑器内核、正式定义与构造牌序，未验正式英雄、印、UI 或 AI 实机。天香、变法、集权、免疫与转化按后步复验。[延期](DEFERRED.md)不变。
