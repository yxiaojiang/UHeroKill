# Step 29A 执行记录

## 开工锁定

2026-12-31，codex/architecture-eval，HEAD 1662077（仅在 375bc37 后补交复审报告）。索引、跟踪差异、未跟踪清单均空。M6 与 012 已通过，基准 542 项。[前序三轮](../../archive/2026-12-31_HK-CORE-012_第4步整体复审与R01补验/INDEX.md) · [任务单](../../../PlanDocs/HK-CORE-005/Steps/29A.md) · [TRACE](../../../PlanDocs/HK-CORE-005/TRACE.md) · [GUIDE](../../../PlanDocs/HK-CORE-005/GUIDE.md) · [B438～439](../../../.claude/contexts/requirements-2026-12-18.md#L409)。

| 现有入口 | 缺失实现 | 缺失断言 | 后续 |
| --- | --- | --- | --- |
| LoadAndValidateBatch 解析规则、卡牌、牌堆、英雄、技能、印，零诊断才返回快照 | 正式四表仅在 0ea266e，默认英雄与印混批，技能元数据未对齐 | 29A-07/08/12 逐份破坏引用、版本和授予，失败空结果、旧指针及内容保持 | 29L 完整牌批，31J/32J 扩表 |
| InitializeFromDeck 按 count 生成实体，MoveCards 原子移牌 | 当前分支无正式输入 | 29A-01～06 按 B438 逐项核数，同总量换一份，重复牌面分移，拒绝无改区 | 29B～K 接实际行为 |
| S02/S04 现有演示，旧 S29 聚合在备份 | 仅迁入旧纯数据用例 | 29A-09～13 分域、清单、依赖与旧名对账，七对按 GUIDE 固定 | A09 交 29L，A10 待实机 |

四表来源固定为 0ea266e，首验只取 JSON、加载依赖、旧数据断言。牌面保留已采纳暂用表。数据层无对局事实、监听、费用、次数、挂起或随机抽样。具体行为首接见逐牌表。

## 29A-11 差异归属与可编译边界

所有本步块在 1662077 与下列依赖上同版编译。0ea266e 只取四表和分批加载所需改动，旧分支的聚合测试只迁纯数据断言。四份 JSON 归一换行后与备份逐字节相等。

| 定义与差异块 | 调用方、依赖与验证 | 首接 |
| --- | --- | --- |
| HeroKillGameDataTypes.h 的 FHeroKillDataBatchRequest 三个加载开关 | LoadAndValidateBatch 按开关解析路径及装载英雄、主印、辅印。默认全开，OfficialRequest 显式关闭三者。旧 S29 和 S04 验默认入口 | 29A |
| HeroKillGameDataLoader.cpp 的路径、英雄、主辅印分支 | HeroKillGameDataStore::ReloadBatch 调用，路径检查保留，隔离目录仅含四表。入口失败返回空快照 | 29A |
| HeroKillGameDataReader.h、HeroKillSkillJson.cpp、HeroKillGameDataLoader.cpp 的 LoadSkillDefinitions | 同一待发布快照提供规则注册表、版本和作用域。技能解析完成才写 SkillsById。新增混批、禁用授予和错来源拒载 | 29A |
| Rules/official_rules.json 的规则与注册表，Skills/official_skills.json 的七项定义 | ParseRulesSection → LoadSkillDefinitions → 装备引用校验。注册仅证明静态引用，行为按 29H～K | 29A |
| Cards/official_cards.json 的 30 种定义，Decks/official_deck.json 的 95 条明细 | ParseCardsSection → ParseDecksSection → InitializeFromDeck → MoveCards，依赖规则处理器与技能，核实体与独立份数 | 29A |
| HeroKillS29ADeckTest.cpp 的请求、旧名、Entities、AtomicReload | 依赖 HeroKillData 的 Loader/Store 和 Core 牌区，使用独立隔离目录，后两项分别核实体及拒载 | 29A |
| CardsManifest.md 与 S29ADeckLedger.md | 对照 TRACE、B438、B439、旧数据用例及 Entities，逐行反查 ID、处理器和测试全名，待验项交 29L | 29A |
| CRDocs 活动记录、前序三轮归档、索引及项目进度 | 仅文档，按 375bc37 原记录重定位相对链接 | 29A |

备份中 HeroKillCardPlayDispatcher、HeroKillTrickModes、HeroKillEventResumeRouter、HeroKillResumeTypes 的无中及无懈分流归 29B。选区归 29C，HeroKillDelayedPlay 归 29D，群体归 29E，HeroKillDecisionPrecheck、HeroKillStrikePlay、HeroKillVirtualCardConvert 的共用底牌归 29F，HeroKillOfficialTrickPlay 的决斗与借刀归 29G。HeroKillOfficialEquipment、HeroKillSkillEffects、HeroKillSkillExecutor、HeroKillSkillRecheckAndQueue 的装备分支按 29H～K 接入。旧 HeroKillBattle、测试访问器及相关头文件已拆旧，后续须按现有 FHKBattleFlowKernel 入口逐项迁移。整份旧聚合与旧派发依赖无法在此候选独立编译。备份的打包工具、汇编文档均排除。

## 旧十二项与后续缺口

以 0ea266e 的 Source/HeroKillTests/Private/HeroKillS29{文件}Test.cpp 行号定位旧断言。逐名对照历史 186 项报告和 TRACE，12 项完全匹配。下列 11 项待按首次完整可运行步迁移，已有夹具或旧断言不能充抵正式复验。

| 测试全名 | 文件与断言行 | 首接 | 已有断言及待补 |
| --- | --- | --- | --- |
| HeroKill.S29.OfficialDeck.CountAndSuitDistribution | OfficialCards 212～273 | 29A | 原 31 处断言已迁移，核总量、花色、分类、逐名、七技能、演示。扩表时重验完整并集 |
| HeroKill.S29.BasicAndSingleTricks.LegalAndIllegal | OfficialCards 290～364 | 29C | 杀闪药、无中、釜底、探囊及非法使用，补三区与无懈恢复 |
| HeroKill.S29.DelayedTricks.ImprisonAndLightning | OfficialCards 501～563 | 29D | 画地自挂与重挂拒绝、跳阶段、雷传递停手，补改判与救回 |
| HeroKill.S29.Lightning.DefaultJudgmentAndNullify | DelayedFormal 27～47 | 29D | 默认判定、无懈和余牌归属，补无合法接收者 |
| HeroKill.S29.ArrowBarrage.NullifyBeforeDefense | OfficialCards 880～933 | 29E | 先询问、奇层免伤、偶层恢复交闪，补逐目标 |
| HeroKill.S29.AoeAndSpecialTricks.Settlement | OfficialCards 381～484 | 29G | 全满禁休养、借刀、决斗与群攻结算，补真实底牌与嵌套 |
| HeroKill.S29.SpecialTricks.NullifyCancelsTarget | OfficialCards 946～982 | 29G | 六种模式抵消、借刀留武器、五谷续人、休养不回复，补父游标及原号拒绝 |
| HeroKill.S29.BorrowAndMount.FormalSettlement | OfficialCards 828～867 | 29H | 防御马距离、放弃借刀夺武器，补自然装备与换槽 |
| HeroKill.S29.OfficialReplay.S28AAndS28B | OfficialCards 759～815 | 29H | 模拟移出虎符后越次、来源冲突，29L 复跑完整正式链 |
| HeroKill.S29.Equipment.ArmorAndSpear | OfficialCards 580～641 | 29I | 混色无色、鱼肠无视玉如意，补真实双手牌与连续响应 |
| HeroKill.S29.Equipment.WeaponsAndMounts | OfficialCards 658～742 | 29K | 坐骑偏移、博浪禁弃自身与强命、龙鳞免伤，补逐张确认和动态重查 |
| HeroKill.S29.OverlordBow.ChooseDefensiveHorse | BowChoice 28～56 | 29K | 双马选防御马、保留进攻马，补无马、单马、先卸后弓 |

历史问题按原号保留。S29-A01 交 29D，A02 交 29G/I、31F，A03 交 29J、32F，A04 交 29K、30E，A05 交 29H、31D，A06 交 29B/L、31E、32F，A07 交 29B 与各模式，A08 交 29K、32C/J，A09 交 29L，A10 待实机，A11 交 29E，A12 交 29B/G。A01、A04、A11 保留部分整改边界，A07、A11、A12 待可达性核查。

## 29A 逐行结果

[测试体](../../../Source/HeroKillTests/Private/HeroKillS29ADeckTest.cpp) · [卡牌清单](../../../docs/Manifests/CardsManifest.md) · [30 行及 106 实体](../../../docs/Manifests/S29ADeckLedger.md)

修前编译通过，原名在 Run_20261231_221755_a5a874/index.json 失败，进程 255。默认演示英雄与印混入正式批次，引发版本、作用域和引用诊断。启用显式分批后原名在 Run_20261231_222144_9a363e 通过。Run_20261231_222201_c12956 的 AtomicReload 两项诊断定位断言失败，技能来源与启用状态错误由卡牌授予引用处报告，纠正测试的预期文件为 Cards，保留原字段、ID 与拒载断言。

| 编号 | 实际结果与断言位置 | 用例或证据 |
| --- | --- | --- |
| 29A-01 | 214～257，106 个实体，53/36/17，七区守恒 | HeroKill.S29A.OfficialDeck.Entities |
| 29A-02 | 232～262，26/26/27/27，逐张核 1～13 及暂用表四处差异 | HeroKill.S29A.OfficialDeck.Entities |
| 29A-03 | 123～158、215，杀30、闪15、药8，逐 ID 对照独立表 | HeroKill.S29A.OfficialDeck.Entities |
| 29A-04 | 267～280，釜底一份换探囊，仍 106，仅这两项偏差 | HeroKill.S29A.OfficialDeck.Entities |
| 29A-05 | 241～266，15 个装备 ID，11 机制，两种马各三 | HeroKill.S29A.OfficialDeck.Entities |
| 29A-06 | 282～299，同面两张分移，旧来源拒绝无改区、无增序，最终两席各一张 | HeroKill.S29A.OfficialDeck.Entities |
| 29A-07 | 326～376，重复牌与技能、未知授予、未知牌及处理器分别拒载，版本和作用域混批拒绝 | HeroKill.S29A.OfficialDeck.AtomicReload |
| 29A-08 | 326～350、377～384、408，四份各缺一次、点数 0/14、份数 0/-1，诊断文件、条目、字段匹配。失败空结果、原指针与内容保留，合法重载换新 | HeroKill.S29A.OfficialDeck.AtomicReload |
| 29A-09 | 45～115，正式 30 种、7 技能、演示独立加载且 ID 无交集，原断言保留 | HeroKill.S29.OfficialDeck.CountAndSuitDistribution |
| 29A-10 | 清单 30 项均为 PENDING，逐项核对链接、处理器、ID 与 106 行明细，玩法空缺归到具体步 | 文档反查，S29-A09 待 29L |
| 29A-11 | 上述差异表与实际 Git 清单核对，仅四表、数据入口、测试及文档，当前候选独立编译 | 差异归属与编译 |
| 29A-12 | 161～190、216、372～374、386～405，完整七对通过。少授、多授、错挂由独立期望检出，非 Equipment 或禁用由加载器拒载 | HeroKill.S29A.OfficialDeck.Entities、HeroKill.S29A.OfficialDeck.AtomicReload |
| 29A-13 | 原名逐项核对，旧 12 项首接表与 TRACE 一致。当前接入 1 项，其余 11 项按表迁移 | HeroKill.S29.OfficialDeck.CountAndSuitDistribution、全量集合及旧名表 |

## 同版门禁

1. 复核中文注释、请求字段默认值与内部接口。Source 与 GameData JSON 共 301 文件，按相对路径排序拼接 UTF-8 路径、零字节和内容 SHA256 二进制摘要，合成 SHA256 为 261e257a1cc32b3c635b4fe0fde835c52d9a1399abfe7e5091d721433abe885b。
2. Tools/Scripts/StaticGuard.bat 退出 0。扫描 298 个手写文件，最长 990 行（Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp）。Kernel 81 文件最长 794 行，均小于 800。
   - [静态红线] ERROR 0 / WARN 0 / INFO 15
   - [静态红线通过] 无阻断项。
3. Tools/Scripts/BuildEditor.bat 退出 0，UE 5.4.3 D:/Ga/UEEngine/UnrealEngine-5.4.3-release，VS2022 14.38.33145，SDK 10.0.19041.0，零编译错误及警告。
4. Tools/Scripts/RunHeadlessTests.bat --filter StartsWith:HeroKill.S29A 和默认全量均退出 0，完成日志正常。AutomationReports 下 Run_20261231_222308_99b951/index.json 定向 2/2，Run_20261231_222329_23a844/index.json 全量 545/545，零警告、失败、漏跑、进行中。对照 215622_4f873d 的 542、195148_68c677 的 508、113825_bc25cb 的 532 均缺失 0。174 原名、159 个 S28C 前缀用例、S19B.Fuzz.RandomActionsInvariant、M6.Fuzz、KP08、M6.Bench、十万守恒和 5σ 均通过。
5. git diff --check、git diff --cached --check 均退出 0。未跟踪清单为四表、新测试、底账与五份归档，未含构建产物。

证据限编辑器静态数据和实体移牌。七对精确关系由独立测试守门，通用加载器校验引用、启用和来源。29B 起接行为，29L 补逐牌签收，B439 保留实机待核。送独立 L2，审核通过并单步提交后再进入 29B。
