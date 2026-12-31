# 独立审核记录（REVIEW）

<a id="r01-final-l2"></a>

## HK-CORE-012 第 4 步 R01 补验与整体复审｜2026-12-31｜L2

**结论　`APPROVED`，Step 29A 暂缓至授权独立提交。** 本轮核销 R01 · P1，维持 R02、R03 工程阻断和 R04 内核 P2 的核销。无 P0、P1 或工程阻断剩余。T10 复验步标注有一项非阻断 P2，已登记[延期](DEFERRED.md#t10-step)。本次依据[单机分级](../../README.md#分级和收口)、[轮末规则](../../../PlanDocs/HK-CORE-001/PROPOSAL.md#L95)和[第 4 步门禁](../../../.claude/Plan.md#L158)，范围限编辑器统一内核、受限监听和对应自动化。下方两轮打回及[原终审](../../archive/2026-12-31_HK-CORE-012_第4步原全量终审/REVIEW.md)保留原结论。

### R01 · 等价 · RESOLVED

- **修前反查**　[原探针](../../archive/2026-12-31_HK-CORE-012_M1至M6整体复审证据/HeroKillProbe.cpp.txt)与[原始报告](../../archive/2026-12-31_HK-CORE-012_M1至M6整体复审证据/index.json)四项六错。补验修前 `Run_20261231_151210_16c9c7/index.json` 的 RoundSkipProgress 八处错误分别来自末席自选和两席预约同一首席。两组均首轮耗尽、T10 为零、仍留标记。按 [D6](../../../PlanDocs/DECISIONS.md#L37)，实际新增和到点移除是持续状态变化。
- **写点**　[T08](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L186)经[监听校验](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowAuth.cpp#L92)及[确认选席](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindowStep.cpp#L404)，缺目标保留原号，存活目标交[执行](../../../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp#L225)。[整回合排程](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L34)以集合实际新增累积进展，重复写入不置位。受限预约同源，阶段预约按原因去重，[画地](../../../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L575)共用。T07、[T10](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L456)及剩余阶段预约清理只记实际移除。隔离回合核的[预约](../../../Source/HeroKillCore/Private/Kernel/HKTurnPhaseFrames.cpp#L629)与消费也按实际变化处理。
- **实测**　[120315](../../../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L844)用双空两席自然轮转。末席缺目标被拒后同号选自己，首轮继续且标记保留。两席分别选首席时，新轮到点立即消费。两组均只发一次 T10，第三轮无变化才耗尽。放弃组首轮耗尽、T10 为零。无费用配置，双堆空、三流零消耗、守恒且预约清空。重复组验证一次跳过，重复写入是否单独置位由集合返回值核定。
- **原例与横查**　[120304](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L217)无行动首轮耗尽，武器入槽后第二轮才耗尽。[对照](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L583)覆盖预演、取消、拒绝、延时、零实得、费用和状态。移牌与摸牌按[实际写入](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L167)登记，体力、状态增删、门神及来源封锁与恢复按变更登记。[轮转](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L751)先判胜负再发 G06，[轮末](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L376)双空无进展优先于轮限，只有新轮重置进展。纯轮转、限次重置不计，预算故障单列。

### R02～R04 · 原例反查与同版复验

| 编号 | 判定 | 独立证据 |
| --- | --- | --- |
| R02 | 等价 · RESOLVED | [120305](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L286)按 T14/T05/T06 计，无超限为 0/1/1，超限直出、放弃恢复及连续挂起均为 1/1/1。少弃拒绝后重提，T14 和 T05 两次等待均核阶段、父链和同根预算，补摸后不重弃。弃牌子树结束经 [BeginPhaseExit](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L487)统一发 T05，再续 T06。终局清续点，跳过阶段不发虚假出口。T05 代表与分支期望同步迁移。 |
| R03 | 等价 · RESOLVED | [120306](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L426)按摸堆/弃堆 0/2、1/1、0/0、1/2 实测 D07(2)→D06(0)、D06(1)→D07(1)→D06(0)、D08(2)、D06(1)→D07(2)。短缺、禁回收、恰好抽空及两次监听等待均通过。[分段实抽](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L109)与[事实投影](../../../Source/HeroKillCore/Private/Kernel/HKCardDrawWritePoint.cpp#L94)按事实号区分同批机会。核实体顺序、计次、三流、回执及 D04/D05 各一次。[暂存](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L813)五谷无普通 D04/D05，舍身仅待分配 D04。 |
| R04 | 等价 · RESOLVED | [120302](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L139)本人手牌 3、无懈 1、选项 1，旧号和错席拒绝后原号提交成功。[C04 后](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L619)重查公开询问条件、存活与实时手牌，候选与提交[共用实体校验](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L117)。[离手](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L660)剩余与空列表、[三席差分](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L920)及 3C 放弃通过。008 原生提交限制保留，错误或有效世代的转化声明均拒绝，原号改答不扣转化额度。 |

**T10 · P2 · DEFERRED**　[目录](../../../Source/HeroKillCore/Private/Kernel/HKAtomicCatalog.cpp#L74)的 `FormalReverifyStep` 标为 32G，[006 映射](../../../PlanDocs/HK-CORE-006/MAPPING.md#L68)与 [32H-11/12](../../../PlanDocs/HK-CORE-005/Steps/32H.md#L53)归 32H。当前字段仅用于复验索引，实际写点与跳过次数已核。按 32H 安排正式复验，标注偏差不阻断本步。

### 同版五项门禁

1. **候选**　`codex/architecture-eval` 的 `8f74895` 加工作树。按 UTF-8 项目相对路径排序，逐项拼接路径、零字节和内容 SHA256 二进制摘要。Source 289 文件复跑前后合成 SHA256 均为 `805bbaaf4e90e3bdb2703d685c2f5ad9af587bb63bd040a18856359e21eee231`，与执行者一致。基线以来 51 个受跟踪源码文件加新测试，核中文注释、公开契约和生产增量审查编号。
2. **Git**　`git diff --check`、`git diff --cached --check`、`git diff --check 143f868..HEAD` 均退出 0，工作树有换行转换提示。未跟踪为五份归档、新测试及原 `docs/Astra_Judge.md`，无构建产物。
3. **静态**　StaticGuard.bat 退出 0，扫描 297 个手写文件，最长 990 行。ERROR 0 / WARN 0 / INFO 15。Kernel 81 文件按换行数加一核算，最长 HKBattleFlowTurns.cpp 794 行，主头 753 行。
4. **编译**　BuildEditor.bat 退出 0，UE 5.4.3 `D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，目标已最新，本次零错误零编译警告。执行者编译记录为 VS2022 14.38.33145，SDK 10.0.19041.0。Core、Tests 最新源码均为 15:12:57，DLL 分别为 15:14:50、15:15:26。
5. **无头回归**　RunHeadlessTests.bat 定向 `StartsWith:HeroKill.Recheck` 的 `AutomationReports/Run_20261231_215604_ac1a4a/index.json` 10/10，全量 `AutomationReports/Run_20261231_215622_4f873d/index.json` 542/542。均退出 0，完成日志正常，零失败、警告、漏跑、进行中。与执行者 542 名一致。相对 532、508 基线均缺失 0，分别新增 10、34，新增 10 名与定向集合一致。174 原名齐全。006 目录、生产表和独立期望表各 164 个唯一编号，159 业务加 5 项 Q，差集为空。A～E、原例 56、69、164 归属、S19B.Fuzz、M6.Fuzz、S08/S18、M6 十万守恒与 5σ、KP08、M6.Bench 和零 UObject 通过。M6 实测移牌序号增量 100000，概率命中 35153，区间 34246～35754。

**边界与停点**　C06 正式提供通道仍未完成。正式无懈交 29B，蓄谋交 32H。保留 M5-R1-03、M5-R8-10、M2-D05 及后续实机边界。待授权完成独立提交后方可启动 29A。

---

<a id="recheck-l2"></a>

## HK-CORE-012 第 4 步追加整体复审整改后独立复审｜2026-12-31｜L2

**结论　`REJECTED`，暂缓 Step 29A。** 原探针四项六处失败均已消除。R01 原装备例通过，但同类跨轮状态写入仍漏记进展，保留 **R01 · P1 · OPEN**。R02、R03 工程阻断和 R04 内核 P2 均 **RESOLVED**。无已确认 P0。以下按 [010 单机口径](../../../PlanDocs/HK-CORE-010/PROPOSAL.md)和[项目规则第 9 条](../../../.claude/Rules.md#L68)判定。保留[原结论](../../archive/2026-12-31_HK-CORE-012_第4步原全量终审/REVIEW.md#prior-step4)、下方打回记录及[原始探针与失败报告](../../archive/2026-12-31_HK-CORE-012_M1至M6整体复审证据/INDEX.md)。

### R01 · 原例等价，同类状态变化未完成

- **实测**　[RoundProgress](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L217) 120304 无动作判耗尽，装武器后首轮继续，下一轮无变化才耗尽。[RoundControls](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L583) 覆盖预演、取消、拒绝、延时、零实得、费用及状态施加。实移牌和摸牌在[统一提交](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L167)按写入结果累积。装备装卸、延时布置与传递、获得、回收和费用共用移牌写点。伤害、流失、支付与回复各有体力写点。状态增删、门神绑定与到期及来源有效性切换有进展登记。[轮末](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L361)先核双空再核轮限，新轮才重置。死亡和预算故障优先分支通过原专项及 ExitControls。
- **同类缺口，静态调用链举证**　按[轮末规则](../../../PlanDocs/HK-CORE-001/PROPOSAL.md#L95)和[已采纳决定](../../../PlanDocs/DECISIONS.md#L37)，新增跨轮持续状态属于实质进展。用 120304 无操作双空局，按[现有 M6 配置](../../../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L541)仅给末席 1 注册 T08、Actor、DeferredSelect、可选确认、无费用的 ScheduleSkipSeatFullTurn。双方自然推进，席 1 在结束阶段接受并选存活的自己。该动作由[正式监听校验](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowAuth.cpp#L92)允许，[确认](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindowStep.cpp#L404)检查目标存活后交给[执行](../../../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp#L225)，新增下回合跳过标记却未登记进展。标记要到[下次 T01](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L440)才消费，[轮转](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L710)先走 G06。由代码可推得双空且进展位仍为假，提前判 DrawExhausted，无法执行下一轮 T10。预期首轮继续并保留标记，放弃对照才判耗尽。此组合未单独跑过，P1 依据为当前统一核允许的正常输入及可追溯的提前终局路径。正式蓄谋组合留 32H。
- **复验要求**　用同一真实监听验证首次排程、原号拒绝后确认、放弃、重复排程及到点消费。核首轮结果、标记、T10 次数、下一轮进展与无额外费用、抽样及残留。核清排程状态变更与纯轮转的边界，避免以受理或重置次数登记进展。原装备、费用、零实得及优先级断言继续保留。

### R02～R04 · 原例及同类入口反查

| 编号 | 判定 | 证据 |
| --- | --- | --- |
| R02 | 等价 · RESOLVED | [DiscardExit](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L286) 120305 无超限为 0/1/1，超限直出及 T14 放弃恢复均为 1/1/1。少弃拒绝后重提，T14 与 T05 连续挂起分别验后继未提前、两次补摸、同根预算、父链与无重弃。真人阵亡清续点，[跳过与预算](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L765)通过。三路共用 [BeginPhaseExit](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L471)，T05 代表和分支同步迁移，原归属断言等价。 |
| R03 | 等价 · RESOLVED | [DrawDepletion](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L426) 120306 的 0/2、1/1、0/0、1/2 分别为 D07(2)→D06(0)、D06(1)→D07(1)→D06(0)、D08(2)、D06(1)→D07(2)。短缺、禁回收、恰好抽空及两次监听等待均通过。核同批 D04/D05、实得顺序、三流、次数和回执。[实抽](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L109)与[投影](../../../Source/HeroKillCore/Private/Kernel/HKCardDrawWritePoint.cpp#L94)共用分段结果，D06 按事实号区分机会。[五谷及舍身](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L813)保留各自暂存边界。判定重洗走移牌 D07，翻牌走 J04。原例 56 与 S19A 故障封口通过。 |
| R04 | 等价 · RESOLVED | [C04Draw](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L139) 120302 本人手牌 3、原生无懈 1、选项 1，旧号和错席拒绝后原号成功。无窗与恢复均在 [C04 后](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L619)重查存活与公开询问条件，选项与提交[共用实体校验](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L117)。[费用离手](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L660)核剩余及空列表，[三席差分](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L920)核旁观视图和后席节奏。3C 放弃与派生令牌、旧盲选拒绝均保留。 |

**R04 权限边界**　[提交入口](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowRequests.cpp#L122)先执行 [HKDecisionPolicy](../../../Source/HeroKillCore/Private/Kernel/HKDecisionPolicy.cpp#L21)，NullifyRespond 默认纯原生。[008 既定策略](../../archive/2026-12-25_HK-CORE-008_第二段第3至5轮整改与终审通过审核/IMPLEMENTATION.md)的 9360～9362 对照保留。配置转化来源时错误世代与有效世代的转化声明均拒绝，纯原生改答不扣转化额度。白名单仅供受限测试，公开询问条件和私密令牌保持原契约。正式组合复验交 [29B](DEFERRED.md#r04)。

### 同版独立门禁

- **候选**　codex/architecture-eval 的 8f74895 加工作树。按路径排序拼接 UTF-8 项目相对路径、零字节与内容 SHA256 二进制摘要，Source 289 文件合成 SHA256 为 `bd6a83c38df7e95738197fae5dca61a80e546a172993b2c541789457a7801af3`，与执行者一致。Core、Tests 最新源码分别为 14:59:33、15:00:49，DLL 分别为 14:59:39、15:00:57，均早于独审报告。
- **编译、静态与 Git**　BuildEditor.bat 退出 0，UE 5.4.3 `D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，目标已最新，独审增量无编译警告。StaticGuard.bat 退出 0，297 文件最长 990 行，ERROR 0 / WARN 0 / INFO 14。Kernel 81 文件最长 781。基线以来 51 个源码文件核中文注释、接口与生产增量审查编号。工作树、暂存区及 143f868..HEAD 三路 diff --check 均 0，工作树有换行转换提示。未跟踪项为归档、Recheck 测试和原 docs/Astra_Judge.md，未见构建产物。3D 已归档，活动区本轮共三轮。
- **独立复跑**　RunHeadlessTests.bat 定向 StartsWith:HeroKill.Recheck 退出 0，`AutomationReports/Run_20261231_150334_35f477/index.json` 9/9。默认全量退出 0，`AutomationReports/Run_20261231_150355_3f2ccb/index.json` 541/541。均有完成日志，零失败、警告、漏跑、进行中。原探针断言保留，原四项及扩展分支均通过。
- **集合与专项**　相对 508 和 532 基线缺失均为 0，分别新增 33 和 9，与执行者 541 名完全相同。迁移台账 174 原名齐全，006 目录、生产表、独立期望表各 164 个唯一编号，159 业务加 5 项 Q，差集为空。164 归属守门、S19B.Fuzz、M6.Fuzz、S08/S18 与 M6 十万次守恒和 5σ、KP08、M6.Bench 与零 UObject 专项通过。

**边界及下一步**　仅验证编辑器内核。C06 正式提供通道仍未完成。29B、M5-R1-03、M5-R8-10 与 M2-D05 保留。执行者先补 R01 同类反例并复核持续状态口径，整改后重新提交同版五项门禁。下轮前按规则归档最旧轮次。独立 L2 通过并获授权独立提交后才准入 29A。

---

## HK-CORE-012 第 4 步追加整体复审｜M1～M6｜2026-12-31｜L2

**结论　`REJECTED`，暂缓 Step 29A。** 本轮沿用 [010 单机口径](../../../PlanDocs/HK-CORE-010/PROPOSAL.md)、[分级规则](../../README.md#分级和收口)与 [项目规则第 9 条](../../../.claude/Rules.md#L68)。无已确认 P0。R01 为内核 P1，R02、R03 为独立工程阻断，R04 为非阻断 P2。先前第 4 步的通过记录保留原文，其放行意见由本轮新证据取代。M6 和已关闭的 3C/3D P2 不回改。

**候选与实测**　`codex/architecture-eval` 的 `8f74895` 加第 4 步现有两份测试改动。原工程 UE 5.4.3 编译、StaticGuard、三路差异检查通过，定向 23/23、全量 532/532。生产文件逐字节相同的独立副本中，`HeroKill.Recheck` 最终 4 项失败、6 个断言错误，退出码 255。详见[复现步骤、输入和对照](../../archive/2026-12-31_HK-CORE-012_M1至M6整体复审证据/INDEX.md)、[探针源码文本](../../archive/2026-12-31_HK-CORE-012_M1至M6整体复审证据/HeroKillProbe.cpp.txt)与[原始报告](../../archive/2026-12-31_HK-CORE-012_M1至M6整体复审证据/index.json)。以下行号以本次候选为准。小牌堆验证内核路径，未宣称正式牌库或实机发生频率。

### R01 · OPEN · P1 阻断 · 装备入槽仍判整轮零进展

- **合法路径与影响**　两席从开始阶段自然轮转，双堆空，席 0 成功把手中武器装入空槽，席 1 结束回合。已断言武器入槽且双方走完一轮，仍判 `DrawExhausted`，提前结束对局。整轮无操作对照才应判平。依据[已采纳决定](../../../PlanDocs/DECISIONS.md#L37)与[轮末规则](../../../PlanDocs/HK-CORE-001/PROPOSAL.md#L95)。
- **根因与要求**　[装备动作](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L75)经[移牌提交](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L152)后没有把真实移牌计入[轮末判断](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L365)。统一以实质状态变化登记进展。横查移牌、普通与额外摸牌、装备装卸、延时布置与传递、体力及持续状态变化，逐项说明写点和排除条件。保留轮内已发生的进展，轮切换只重置一次。禁止只在装备入口补标记、用动作受理或事实条数推断进展。
- **验收**　保留原例；有装备移牌时继续，下一整轮确无变化再判耗尽。补真实延时或其他移牌路径、零实得、预演、拒绝、取消和仅轮转或重置次数对照，核死亡胜负优先、耗尽优先于满轮、预算故障不判平。只发生费用移牌也须按实际变化判断。

### R02 · OPEN · 工程阻断 · 超限弃牌跳过阶段结束前窗口

- **合法路径与影响**　正常摸二后六张弃二，直接结清及 T14 等待后恢复均实测 `T14×1 → T05×0 → T06×1`，已进入结束阶段。不超限为 `T05×1 → T06×1`。超限分支遗漏所有 T05 订阅机会，违反[每个实际阶段的公共契约](../../../PlanDocs/HK-CORE-006/CATALOG.md#L34)。未推定具体英雄受损。
- **根因与要求**　[TryDiscardForTurn](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L673)直接设置 `Phase_AfterT05`，[恢复分支](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L155)随即发 T06。对照 [TryAdvancePhase](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L513) 和 [TryEndPlay](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L587)，复用实际阶段退出流程。T14 整棵子树结束后再发一次 T05，保留当前阶段、同根预算与父子关系，T05 子树结束后再发一次 T06。禁提前发、补日志、另开根、重新判超额或重收弃牌。
- **验收**　用 `FHKBattleFlowKernel` 复验无需弃牌、正常超限、张数错误后合法重提、T14 挂起后 T05 再挂起、T14 后补摸与跳过阶段。两次等待分别核后续未提前发生，恢复核事实顺序、订阅实际执行和最终阶段。死亡中断或终局按原契约清理。原 [M3 用例](../../../Source/HeroKillTests/Private/HeroKillM3Round2HardeningTest.cpp#L110)只证明另一阶段核挂起时未早发及恢复后已进结束阶段。若发布方法迁移，同步核目录、分支表和动态断言。

### R03 · OPEN · 工程阻断 · 重洗后再次抽空漏发 D06

- **合法路径与影响**　首席自然弃牌，第二席摸二。摸堆/弃堆为 0/2 时只发 D07，1/1 时只发 D06(1)、D07(1)，两者均实得两张却各漏一次 D06(0)。依据[每次转空与持续空的区别](../../../PlanDocs/HK-CORE-006/CATALOG.md#L56)和[跨重洗验收](../../../PlanDocs/HK-CORE-012/PROPOSAL.md#L75)。已证事实遗漏，未发现这两例少给牌。
- **根因与要求**　[真实抽取](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L91)有首抽、重洗、补抽，[投影](../../../Source/HeroKillCore/Private/Kernel/HKCardDrawWritePoint.cpp#L56)只看请求前的摸堆。用实际分段结果统一预演、预算和事实投影，每次由非空转空均记录当时尚需张数，按真实顺序与 D07 交织。区分同批两次转空的机会身份，禁止按批误吞、拆成两次摸牌、补抽重掷或只看最终空堆。
- **验收**　对照 0/2、1/1、0/0、1/2 摸二，D06 分别 1、2、0、1 次。另验重洗后仍不足、禁回收和恰好抽空。核 D07 仅实际重洗时发一次、D08 缺口、实体顺序、同批可执行监听及挂起恢复。普通摸牌保持同批 D04、D05 各一次；五谷无普通 D04/D05，舍身仅待分配 D04、无普通 D05。复验原例 56 写后故障封口、预算和随机流。

### R04 · OPEN · P2 非阻断 · C04 后无懈选项与合法提交不一致

- **范围与影响**　沿用 [3C 的可选监听](../../../Source/HeroKillTests/Private/HeroKillHK012PrivateToken3CTest.cpp#L360)，改为接受并摸入唯一无懈。本人视图手牌 3、无懈 1、请求选项 0，按本人可见实体提交成功。仅受限监听组合已复现，未证正式英雄可达或跨席泄密。原 3C 放弃分支与令牌修复仍有效。
- **根因与要求**　[初次生成](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L105)在 C04 之前，[恢复](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L624)只从旧集合删牌，[提交](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L162)读取当前状态。初次和恢复开放前共用候选生成与有效性判定，按当前手牌、原生角色、白名单、存活和授权重验。保留公开信息决定是否询问、本人可见、私密序号和派生令牌，禁止以暗牌省问、增加令牌鉴权或拒绝新摸合法牌来对齐。
- **验收**　覆盖放弃、摸入、离手、剩余合法候选、可转化授权、旧号/错席拒绝后原号合法重提和三席差分。建议同轮修复；若留待后续，记录原因、影响、失败证据和[29B 复验条件](DEFERRED.md#r04)。此项不单独阻断 29A，正式可达时立即重评。

### 执行与再审条件

1. 按[执行记录](IMPLEMENTATION.md)先锁依据与修前结果。只处理本轮四项，共性问题横查同类入口，保留既有通过分支和断言。不得以隔离核、受控事实、手改中间状态或按当前输出反改预期核销。若同因连续两轮被独审打回，按规则停工复盘。
2. 将原例和对照固化到正式自动化测试，逐条映射探针到正式断言。拒绝、取消、跳过和恢复按适用项核牌区归属、费用、额度、三流、预算、游标、残留及同窗后续。已合法支付或抽样依原规则保留。对未修 P2 单列独立结果，不削弱断言，不将失败计入成功。
3. 同一候选执行[第 4 步门禁](../../../.claude/Plan.md#L158)。核中文注释、全 Kernel 末行严格小于 800、StaticGuard 零错零警、UE 5.4.3 编译、定向与全量、工作树/暂存区/基线区间差异及未跟踪文件。保留现有 532 个成功名和有效断言，核 174 原名、159 业务编号、164 归属及全部基准专项。正式回归含新增用例零失败、零警告、零漏跑、零进行中。
4. 执行者逐项提交证据，满足送审条件才置 `READY_FOR_REVIEW` 并停下。R01～R03 关闭、R04 处理有据、同版门禁通过、独立 L2 复审通过并按[准入条款](../../../.claude/Plan.md#L166)完成独立提交后方可解除暂缓。保持 `C06` 未完成边界和原延期项。禁止启动 29A、修改正式资产、自批或擅自提交。

---

[第 4 步原全量终审归档](../../archive/2026-12-31_HK-CORE-012_第4步原全量终审/REVIEW.md)

[切片 3D 归档](../../archive/2026-12-31_HK-CORE-012_切片3D审核通过/REVIEW.md)

[HK-CORE-012 切片 3C 审核（APPROVED）归档记录](../../archive/2026-12-30_HK-CORE-012_切片3C审核通过/REVIEW.md) · [HK-CORE-012 切片 3B 复审（APPROVED）归档记录](../../archive/2026-12-30_HK-CORE-012_切片3B复审通过/REVIEW.md) · [HK-CORE-012 切片 3B 初审（REJECTED）归档记录](../../archive/2026-12-30_HK-CORE-012_切片3B初审打回与C项主体/REVIEW.md) · [HK-CORE-012 切片 3A 复审（APPROVED）归档记录](../../archive/2026-12-30_HK-CORE-012_切片3A复审通过/REVIEW.md) · [HK-CORE-012 切片 3A 初审（REJECTED）归档记录](../../archive/2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/REVIEW.md) · [HK-CORE-012 切片 2B（APPROVED）归档记录](../../archive/2026-12-30_HK-CORE-012_切片2B其余入口与舍身验收/REVIEW.md) · [HK-CORE-012 切片 2A 复审（APPROVED）归档记录](../../archive/2026-12-30_HK-CORE-012_切片2A复审通过/REVIEW.md) · [HK-CORE-012 切片 2A 初审（REJECTED）归档记录](../../archive/2026-12-30_HK-CORE-012_切片2A统一异步摸牌初审/REVIEW.md) · [HK-CORE-012 第 1 步（步骤 0 + 1A + 1B）归档记录](../../archive/2026-12-30_HK-CORE-012_第1步职责拆分与重开清理审核/REVIEW.md) · [Step M6 第 4～6 轮独立审核记录](../../archive/2026-12-29_StepM6_第4至6轮整改切流与终审通过审核/REVIEW.md) · [历史索引](../../archive/INDEX.md) · [当前状态](STATUS.md)
