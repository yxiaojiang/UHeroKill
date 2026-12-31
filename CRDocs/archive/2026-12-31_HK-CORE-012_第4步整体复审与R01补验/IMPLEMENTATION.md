# 执行记录（IMPLEMENTATION）

> 步骤 0 与第 1 步（1A + 1B）已归档至 [第 1 步归档记录](../../archive/2026-12-30_HK-CORE-012_第1步职责拆分与重开清理审核/IMPLEMENTATION.md)；切片 2A 初审（`REJECTED`）已归档至 [切片 2A 初审归档](../../archive/2026-12-30_HK-CORE-012_切片2A统一异步摸牌初审/IMPLEMENTATION.md)；切片 2A 复审（`APPROVED`）已归档至 [切片 2A 复审归档](../../archive/2026-12-30_HK-CORE-012_切片2A复审通过/IMPLEMENTATION.md)；切片 2B（`APPROVED`）已归档至 [切片 2B 归档](../../archive/2026-12-30_HK-CORE-012_切片2B其余入口与舍身验收/IMPLEMENTATION.md)；切片 3A 初审（`REJECTED`，含 5+3 `false` 分支逐项留证表）已归档至 [切片 3A 初审归档](../../archive/2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/IMPLEMENTATION.md)；切片 3A 复审（`APPROVED`）已归档至 [切片 3A 复审归档](../../archive/2026-12-30_HK-CORE-012_切片3A复审通过/IMPLEMENTATION.md)；切片 3B 初审（`REJECTED`）已归档至 [切片 3B 初审归档](../../archive/2026-12-30_HK-CORE-012_切片3B初审打回与C项主体/IMPLEMENTATION.md)；切片 3B 复审（`APPROVED`）已归档至 [切片 3B 复审归档](../../archive/2026-12-30_HK-CORE-012_切片3B复审通过/IMPLEMENTATION.md)；切片 3C（`APPROVED`）已归档至 [切片 3C 执行记录](../../archive/2026-12-30_HK-CORE-012_切片3C审核通过/IMPLEMENTATION.md)。下方保留全轮底账及追加复审后的整改交接。

## HK-CORE-012 全轮批准依据与待核底账（锁定，严禁按输出倒推期望）

| 项 | 批准依据与原断言定位 | 正式输入 / 真实时点 | 预期结果 | 负例 / 禁止副作用 | 当前阶段状态 |
| --- | --- | --- | --- | --- | --- |
| **1A 前置职责拆分** | `HK-CORE-012` 第 3 轮定稿「前置拆分与重开」及 `011` 第 1 批；全 `Kernel/` 编辑器末行 `< 800` | `HKBattleFlowKernel.h` (799→736)、4 个拆分文件 | 迁出 4 个值状态结构与 4 个完整职责实现；全量 `508/508` 集合一致 | **等价**（零行为变更） | **`APPROVED`**（已归档） |
| **1B 开局重开清理** | `HK-CORE-012` 证据 F 与 `HKBattleFlowStartup.cpp:332-461` | 主动技费用等待与摸后等待分别触发非法/合法重开 | 非法重开零副作用；合法重开清全部跨局续点与开发故障位 | **已批准变化**（`509/509` 全绿） | **`APPROVED`**（已归档） |
| **A 统一异步摸牌 `D04` 与顺序（切片 2A）** | `HK-CORE-012` A、`006` `D04/D05` 指南第 56 行 | 正常摸二与无中生有统一走 `BeginSuspendableDraw`/`ContinueSuspendableDraw`，含原例 `56`、死亡中断与 `Delta` 重读 | 不增第 13 种业务帧；`D04`/`D05` `PerBatch` 同批；`M03/M04→M11→M12→M06→D05`；无中不重开无懈；死亡中断清续点 | **已批准变化**（复审 **`APPROVED`**，`514/514` 全绿） | **`APPROVED`** |
| **A 其余 8 处入口与两段式舍身（切片 2B）** | `HK-CORE-012` A、`012-R3-N1`、`009-R2-N1` | 监听摸牌、杀之贪、配装、普通主动技、追加、判中、受限延时、舍身、五谷无 `D05` | 全数接可挂起摸牌与回执消费；闭合 4 处同步断点；五谷/舍身无普通 `D05`；`StepWindowFrame` 恢复先于 `S08` | **已批准变化**（独审 **`APPROVED`**，`518/518` 全绿） | **`APPROVED`** |
| **B 结算底牌、`M09` 与 5+3 `false` 分支** | `HK-CORE-012` B、`B354～360`、`HeroKillS28C12FullChainA_Test.cpp:560-617`、`HeroKillM4KernelHardeningA_Test.cpp:814-835` | `ClaimSettlementBaseCard`、探囊/借刀 `M09`、5 处 `CommitCardMove(..., false)` + 3 处 `RecycleSettlementCardsForEvent(..., false)` | 单底伤害只取一次并走真实获得子树；`M09` 要求有效异席原主；5+3 分支逐项留证 | 禁止机械全改 `true`；禁止五谷/承接/结算底牌发 `M09`；禁止回取外层牌 | **`APPROVED`**（第 3A 复审，`524/524`） |
| **C 五谷池帧栈化与群攻拆窗** | `HK-CORE-012` C、`B74`/`B413～416`/`32F-11`/`11.09`、`012-R3-N2/N3`、`HeroKillS28BRound3FixesTest.cpp:249-294`、`HeroKillS28C12FullChainA_Test.cpp:238` | 两席存活 + 被动妙计 + 原生五谷（A/B/C）；烽火/万箭 + 匹配/错印来源 | 五谷先摸 A 再亮 B/C，删全局 `ActiveHarvestPool` 改栈顶五谷帧；群攻写前多预留 1 格、`M07/M13→N05 锁威力→冻结 C03 延迟窗→逐目标反制` | 严禁提前写 `PublishedFacts`/`DispatchedFactIndices`；锁后变更不重掷；不伪造仿用五谷 | **`APPROVED`**（第 3B 复审，`528/528`） |
| **D 逐席私密选项派生令牌** | `HK-CORE-012` D、`008 B4`、`012-R3-N4`、`HeroKillM5R3VerificationTest.cpp:296-331` | 三席双局差分（席 1 暗牌与未公开无懈互换），`NullifyRespond`/`DirectAssignSelect` | `OpenFlowRequest` 按 `(uint64(RequestSeq) << 16) \| (OptionIdx + 1)` 派生，删 `NextPrivateOpaqueToken`，含 48 位/65535 项越界报错 | 禁止静默截断；不新增私密令牌鉴权；拒旧局/旧号/旧盲选令牌 | **`APPROVED`**（第 3C 审核，`531/531`） |
| **E 164 项真实归属与 `C06` 边界** | `HK-CORE-012` E、`011` 第 7 批、`012-R3-N5`、`HeroKillM6Batch7AuditTest.cpp:135-154`、`HeroKillS28C01CatalogTest.cpp:185-194` | `HKAtomicCatalog.cpp` 164 项 | 修 29 处缺 `F` 与 21 处错指（共 50 行），单字符串代表+全分支期望表自动守门；`C06` 如实单列未完成边界 | 禁止虚构 `C06` 或仅改字符串核销 | **`APPROVED`**（第 3D，`532/532`，**`C06` 当前未完成**） |

[切片 3D 归档](../../archive/2026-12-31_HK-CORE-012_切片3D审核通过/IMPLEMENTATION.md)

[第 4 步原全量终审归档](../../archive/2026-12-31_HK-CORE-012_第4步原全量终审/IMPLEMENTATION.md)

### 第 4 步追加整体复审后的整改交接（2026-12-31，执行完成）

**开工锁定。** 基线为 codex/architecture-eval 的 8f74895，原工作树含 3C、3D 测试和 CRDocs 五文件改动，未跟踪 3B、3C、整体复审三份归档及 docs/Astra_Judge.md。原探针四项六错，原结果按下表锁定。全 Kernel 81 文件最长 781，回合 780、牌区 744、头文件 746，改前逐文件复核余量。 [原独审](REVIEW.md#hk-core-012-第-4-步追加整体复审m1m62026-12-31l2)已打回，暂缓 29A。下表记录审核者交付的[修前输入与结果](../../archive/2026-12-31_HK-CORE-012_M1至M6整体复审证据/INDEX.md)，执行者先复跑原例，再改生产代码。原第 4 步送审记录为历史证据。

| 编号 | 原例与验收依据 | 首验及不得发生的副作用 | 执行者证据 |
| --- | --- | --- | --- |
| R01 | `RoundProgress`，D6 与 [轮末优先级](../../../PlanDocs/DECISIONS.md#L37) | 空槽装备必须算进展，下一轮无变化才判耗尽。拒绝、预演和零实得不得虚增进展 | 120304 装备入槽误判耗尽 |
| R02 | `DiscardExit`，[每实际阶段 T05](../../../PlanDocs/HK-CORE-006/CATALOG.md#L34) | 无超限、超限、T14 与 T05 连续挂起。退出事件各一次，不重弃、不提前进结束阶段 | 120305 超限直出及恢复均漏 T05 |
| R03 | `DrawDepletion`，[每次转空 D06](../../../PlanDocs/HK-CORE-006/CATALOG.md#L56) | 按四组初态逐段验缺口、监听和回执。禁止拆批、吞第二次转空或多耗随机流 | 120306 0/2 和 1/1 各漏一次 D06(0) |
| R04 | `C04Draw`，[3C 原放弃分支](../../../Source/HeroKillTests/Private/HeroKillHK012PrivateToken3CTest.cpp#L394) | 接受后新增、离手删除与放弃对照，选项与当前合法牌一致，其他席不泄密；[29B 正式复验](DEFERRED.md#r04) | 120302 接受 C04 后选项 0，合法提交成功 |

**修前复跑**　[原探针](../../archive/2026-12-31_HK-CORE-012_M1至M6整体复审证据/HeroKillProbe.cpp.txt)迁入正式自动化，保留四个原名与断言。编译 0，定向 `Run_20261231_144424_3dc85d/index.json` 进程 255，4 项失败、6 个断言错误，逐项与原独审一致。修后扩展时，`145236_d42ae1` 暴露救援尚待应答，`145435_d0a12a` 暴露延时待应答和无懈转化限制。补走真实放弃流程并复核既有策略。暂存补例先后被目标顺序、非出牌阶段、重复推进和过期机会拒绝（`145817_0a4127`、`145849_7adff9`、`145942_b4f9af`、`150018_089d08`），改为第二席合法出牌、D01 替代摸牌、按座次及当轮授权执行。

**执行记录**　[新增正式用例](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp)使用起局配置、正常动作、真实监听和应答。拒绝、取消对照比较移牌序号、手牌、双堆、原号、帧快照、来源计次、预算、预留、事实及三流。新增测试文件 978 行，仅承载本轮回归。

- **R01 · 原装备例等价，跨轮状态未完成**　[实移牌](../../../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L138)依据实际记录标记写入，[统一提交](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L167)与[实摸](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowCardIO.cpp#L262)累积本轮变化。装备装卸、延时布置及传递、费用、回收、获得与所有普通及额外摸牌共用写点。预演在副本，零底牌与零实得不置位。移除主动技、杀、锦囊受理及正常摸牌回执的重复登记。伤害、流失、支付及回复由原体力写点登记，状态增删、门神绑定与到期、来源封锁及恢复按实际变化登记。开局与新轮清零，回合轮转及限次重置不计。隔离回合核同步使用真实写入结果。 [装备原例](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L218)首轮继续、次轮无变化耗尽，[对照](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L584)覆盖预演取消、延时、无费空摸、付费空摸、状态及满轮优先级。死亡与同死优先复验 M6，预算故障见 ExitControls。
- **R02 · 等价**　[统一阶段出口](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L471)由普通推进、结束出牌及弃牌后 `Discard_AfterT14` 共用。原根预算内 T14 子树结束后发 T05，再续 T06。同步更新目录、164 项分支期望及 M6 归属断言。[原例与连续挂起](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L287)核超额拒绝后重提、两次补摸、事实顺序、同根、父链、最终阶段、无重弃与真人阵亡终局。[跳过与预算](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L766)核无虚假出口、故障不判平。
- **R03 · 等价**　[手牌与结算区共用实抽](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp)记录首段及补抽转空时剩余需求、实际重洗张数。[事实投影](../../../Source/HeroKillCore/Private/Kernel/HKCardDrawWritePoint.cpp#L94)按 D06、D07、D06 条件顺序生成，转空以事实号作为独立机会，保留同批身份。预演、预算及提交共用写点。判定重洗独立走移牌 D07。[八组对照](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L427)逐项核 0/2、1/1、0/0、1/2、重洗后不足、禁回收、恰好抽空、双次等待。核实体顺序、D04/D05 单批、D08、消耗与回执。[暂存复验](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L814)验证五谷及舍身双次转空和各自 D04/D05 边界。原例 56 写后故障见 2A 与 S19A。
- **R04 · 等价**　[开放入口](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L595)统一在 C04 最终结束后按当前存活、公开询问条件与实时手牌生成选项。[无懈资格](../../../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp)与提交共用实体、角色和白名单判定。[摸入原例](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L140)验本人选项、令牌、旧号错席拒绝后原号提交，[费用离手](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L661)验剩余、空列表及转化声明，[三席差分](../../../Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp#L921)验旁观信息及后席询问节奏。3C 放弃原例保留。依据 [008 原生提交策略](../../archive/2026-12-25_HK-CORE-008_第二段第3至5轮整改与终审通过审核/IMPLEMENTATION.md)，配置转化来源仍禁止无懈转化声明，原号可改答原生且不扣转化额度。正式组合交 29B 复验。

**同版五项门禁**　`8f74895` 加工作树，Source 289 文件按路径排序逐个拼接 UTF-8 相对路径、零字节、内容 SHA256 二进制摘要，整体 SHA256 为 `bd6a83c38df7e95738197fae5dca61a80e546a172993b2c541789457a7801af3`。

1. 差异及新增共 51 个源码文件，中文注释及公开契约复核，纯英文句注释扫描 0。现存 10 处审查注释在本次改动之外。Kernel 81 文件末行均小于 800，最长 781，回合 773、牌区 746、主头 751。
2. `git diff --check`、`git diff --cached --check`、`git diff --check 143f868..HEAD` 均 0。未跟踪项为原三份归档、3D 归档、新测试和原 docs/Astra_Judge.md，构建产物未入库。
3. `Tools/Scripts/StaticGuard.bat` 退出 0。末两行摘要为「[静态红线] 扫描 297 个手写文件，最长 990 行（Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp）。」「[静态红线] ERROR 0 / WARN 0 / INFO 14」。3D 已完整归档，活动区及新增归档链接核查通过。
4. `BuildEditor.bat` 退出 0，UE 5.4.3 `D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，VS2022 14.38.33145，SDK 10.0.19041.0，零编译错误和警告。Core 源码 14:59:33 → DLL 14:59:39，Tests 源码 15:00:49 → DLL 15:00:57，均无晚于 DLL 的源码。
5. `RunHeadlessTests.bat --filter StartsWith:HeroKill.Recheck` 及默认全量均退出 0，完成日志正常。AutomationReports 下 `Run_20261231_150058_a71e11/index.json` 定向 9/9，`Run_20261231_150115_7b5adb/index.json` 全量 541/541，零失败、警告、漏跑、进行中。与 `Run_20261229_195148_68c677` 508 和 `Run_20261231_113825_bc25cb` 532 逐名对照缺失 0，新增仅 9 项。174 原名齐全，159 业务加 5 项 Q 与代码集合一致，164 归属、S19B.Fuzz、M6.Fuzz、S08/S18 与 M6 十万守恒及 5σ、KP08、M6.Bench 与零 UObject 全通过。

**未完成**　C06 正式提供通道、29B 正式组合、原延期项及实机边界保留。当前证据限编辑器内核与受限监听。29A 暂缓，等待独立 L2 复审及授权独立提交。

### R01 连续两轮阻断复盘与补验锁定

[独审](REVIEW.md#recheck-l2)已核销 R02～R04，R01 装备例通过后仍因同类进展缺口打回。先停工复盘。按 [D6](../../../PlanDocs/DECISIONS.md#L37)，轮内实移牌、体力或持续状态改变才算进展。上次统一了牌区提交及状态增删，却漏查独立的跳过排程容器。T08 选席经合法确认后直接写入 ScheduledSkipFullTurns，下一轮才消费，G06 先判双空。只修移牌无法覆盖这条链。

统一修法为在整回合与阶段预约实际新增和到点移除处累积进展。T08、受限预约、画地和隔离回合核均核写点，重复写同一标记、放弃、无效选择和纯轮转不计。沿用原 G06 优先级及新轮重置，清理直接写入旁路。复验末席选自己、拒绝后同号重提、同一目标重复预约、到点仅跳一次、下一整轮无变化再判平。首验 [M6 监听](../../../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L541)与原双空局，修前确认 T08 已设置标记但仍判耗尽。保留原四项及全部门禁。

**修前实测**　[RoundSkipProgress](../../../Source/HeroKillTests/Private/HeroKillM6PersistenceAndUnifiedTest.cpp#L844) 120315，双空两席，末席 T08 选自己及两席重复预约首席，均在第一轮判耗尽，T10 为 0，仍留预约。放弃组正常。编译 0，单名过滤未发现用例，改用 `StartsWith:HeroKill.Recheck`，`Run_20261231_151210_16c9c7/index.json` 进程 255，9 通过、1 失败、8 处断言错误。

**R01 补验 · 等价**　[排程写点](../../../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L26)统一记录阶段预约原因与整回合预约，按新增去重，消费或实际清理时计入本轮。T08 选席、受限预约和画地均调用共用入口，隔离回合核同步核对实际新增与到点移除。原轮末优先级和新轮重置保留。120315 的末席自选、重复预约首席均在首轮继续，下一轮只发一次 T10，第三轮无变化才判耗尽。首席在新轮开始立即消费，末席在到点前保留标记。放弃组首轮耗尽。缺目标拒绝后同号确认，三流零消耗，双堆空、守恒、无残留。

**补验候选五项门禁**　基线 8f74895 加工作树，Source 289 文件按前述口径摘要 `805bbaaf4e90e3bdb2703d685c2f5ad9af587bb63bd040a18856359e21eee231`。原第 4 步终审已[完整归档](../../archive/2026-12-31_HK-CORE-012_第4步原全量终审/INDEX.md)，活动区与新增归档链接核对通过。

1. 基线以来 52 个源码文件复核中文注释、接口与审查编号。新增私有方法复用原接口，纯英文句注释扫描 0。Kernel 81 文件均小于 800，最长 HKBattleFlowTurns.cpp 794，主头 753。
2. 工作树、暂存区、143f868..HEAD 三路 Git 差异检查均 0，未跟踪项含归档、新测试和原 docs/Astra_Judge.md，无构建产物。
3. StaticGuard.bat 退出 0。末两行「[静态红线] 扫描 297 个手写文件，最长 990 行（Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp）。」「[静态红线] ERROR 0 / WARN 0 / INFO 15」。
4. BuildEditor.bat 退出 0，UE 5.4.3 D:/Ga/UEEngine/UnrealEngine-5.4.3-release，VS2022 14.38.33145，SDK 10.0.19041.0。受影响模块编译及最新目标复核通过，零编译错误和警告。Core、Tests 最新源码 15:12:57，DLL 分别 15:14:50、15:15:26，均无晚于 DLL 的源文件。
5. RunHeadlessTests.bat 定向 StartsWith:HeroKill.Recheck 与默认全量均退出 0。AutomationReports 下 `Run_20261231_215225_48a011/index.json` 10/10，`Run_20261231_215322_f03187/index.json` 542/542，零警告、失败、漏跑和进行中。532 与 508 基线均缺失 0，新增 10 个 Recheck 名称，174 原名齐全，159 业务加 5 项 Q 集合一致。164 归属、S19B.Fuzz、M6.Fuzz、S08/S18 和 M6 十万守恒、5σ、KP08、M6.Bench、零 UObject 全通过。

[独立 L2 复审](REVIEW.md#r01-final-l2)已通过，R01～R04 全部核销。C06 未完成，R04 正式组合交 29B，蓄谋交 32H。保留原延期与实机边界。第 4 步随本次独立提交收口，Step 29A 已解冻。

---

[历史 Step M6 第 4～6 轮执行记录](../../archive/2026-12-29_StepM6_第4至6轮整改切流与终审通过审核/IMPLEMENTATION.md) · [历史索引](../../archive/INDEX.md) · [当前状态](STATUS.md)
