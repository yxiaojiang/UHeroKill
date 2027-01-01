# Step 29B 执行记录

## 第 2 轮整改 · 2027-01-01

回应[第 1 轮独审](REVIEW.md)的 S29-A07（OPEN，门禁）和 S29B-R1-01（P2）。基线 c110937 加送审工作树。本轮只改测试文件 [HeroKillS29BNullifyTest.cpp](../Source/HeroKillTests/Private/HeroKillS29BNullifyTest.cpp)（765 行，SHA256 E4074364CFDB3743900E7A36F90EAD777CA0BF93BE1D45CC99A43B5D822BB74C），未改内核业务逻辑。

### S29-A07 · N03/N04 挂起恢复及同链续点

新用例 [HeroKill.S29B.Nullify.PublishResume](../Source/HeroKillTests/Private/HeroKillS29BNullifyTest.cpp#L367)。沿用正式无中、无懈，三席每席两张，牌堆多留一张，供监听摸牌。用受限可选 DrawCards 监听（席 2，AnySeat，每回合 1 次，要求确认），分别挂在 N03、N04 和无懈回收 M02。每个分支在真实 WindowSkillConfirm 处停住，记录局号、父子事件、请求号、席位、层数、游标、付款和预算。先提交上一张无懈旧号，再提交错席，两者都被拒绝，且 CheckUnchanged 全量不变（区、手牌、体力、请求、帧栈、预算、事实、来源次数、三流）。之后用原号继续，旧子窗号再提交也被拒绝。

| 分支 | 挂起轨迹（定向报告 AddInfo） | 恢复后断言 |
| --- | --- | --- |
| N03/1 局 29100 | 根 2 → 链 4，N03 事实 4（父 2）→ 子窗 9（父 4），请求 1 席 2，付款 1，询问 2，预算 4/0；`lyr=1/1,cur=0,lr=1,cl=0,rec=0/-1` | 从回合席 0 重问，新号属链 4；C03 付款与弃牌堆不变，N03 仍 1；全员放弃后奇数抵消，C12 一次，不摸牌 |
| N03/2 局 29101 | 同上 | 重问后席 2 付实体 3，第二张 N03 不再开窗；偶数层摸二一次，N03=2 |
| N04/0 局 29102 | N04 事实 4 → 子窗 8（父 4），询问 3，付款 0，预算 3/0；`lyr=0/0,cur=3,cl=1,dec=3` | N02 次数不变，关闭后无任何无懈请求；偶数摸二一次 |
| N04/1 局 29103 | N04 事实 4 → 子窗 12（父 4），付款 1，询问 5，预算 4/0；`lyr=1/1,cur=3,cl=1` | 不重开询问；奇数抵消一次，C12=1 |
| M02/1 局 29104 | 链 5，回收 M02 事实 10 的父为无懈结算事件 8，子窗 11（父 10），请求 3，预算 6/0；`lyr=1/0,rec=0/-1`，弃牌堆仅实体 2 | 续后才发布 N03 一次，从席 0 重问；无重复回收；奇数抵消 |
| M02/2 局 29105 | 同上 | 席 2 再付实体 3，偶数摸二一次 |

终局共用断言：奇偶、C12、D05（含监听摸一张一次）、本人手牌 1/3、N03 等于层数、N04 一次、弃牌等于层数加 1、无请求、帧栈空、预留为 0、结算区空且守恒。M02 每批都会发布，因此用例对非目标批次（出无中、付无懈）放弃确认，只在首张无懈回收后、N03 之前接受。

同链续点横查（StepNullifyFrame 及其询问路径上所有 PushedChild 出口）：

| 续点 | 证据 |
| --- | --- |
| 回收子窗 M02（第 45 行） | PublishResume M02 分支，本轮新增 |
| N03（第 61 行） | PublishResume N03 分支，本轮新增 |
| N02（第 85 行） | Death（N02 子树致死）与 DistanceLock（N02 付坐骑后续问），第 1 轮已有 |
| C04 询问前窗（OpenResponseRequest → OpenResponseAfterC04） | Options 与 Death C04 分支，第 1 轮已有 |
| N04（第 106 行） | PublishResume N04 分支，本轮新增 |
| 无懈付款 C03 子窗（HandleNullifyDecision 提交） | Resume 29041/29042，第 1 轮已有 |
| D04 父帧续点 | Resume 29040，第 1 轮已有 |

恢复路径如下。N03、M02 续点依靠 PublishedLayer、已清空的 PendingRecycle 和 CursorOffset=0，所以不会重复回收或重复发 N03，而是从回合席重问。N04 依靠 bClosePublished 和 CursorOffset=SeatCount，所以不重开询问，直接按奇偶交回父帧。与独审判断一致，现有逻辑无需修改。

### S29B-R1-01 · R04 差分初态

[Privacy](../Source/HeroKillTests/Private/HeroKillS29BNullifyTest.cpp#L695) 两局都用 {1,2} 配置。第二局只交换牌序第 1、3 位（席 1 首张与席 0 第二张），观察者席 2 的两张牌保持固定。比较视图前先断言本人实体号、牌名、花色、点数完全一致，并断言席 0、席 1 的暗牌确实不同。报告实测：席 2 两局均为 `3:CARD_NULLIFY:3:12,6:CARD_STRIKE:1:8`；席 0 为 `4:CARD_STRIKE:1:7 / 4:CARD_NULLIFY:1:11`。之后的请求节奏、日志、令牌比较不变，并且全部通过。

### 门禁

1. BuildEditor.bat 退出 0，UE 5.4.3，VS2022 14.38.33145，SDK 10.0.19041.0，仅重编测试模块，无警告或错误。
2. StaticGuard.bat 退出 0，共 300 文件，最长 990 行，ERROR 0 / WARN 0 / INFO 15。本测试 765 行。
3. RunHeadlessTests.bat：[定向 S29B 10/10](../AutomationReports/Run_20270101_102342_437f2d/index.json)，[全量 555/555](../AutomationReports/Run_20270101_102409_15759d/index.json)。两次均退出 0，无警告、失败、未跑或进行中。与第 1 轮独审全量 8cfe0e 逐名比对，零缺失，只新增 PublishResume。
4. git diff --check、git diff --cached --check 均退出 0。

边界：证据只覆盖正式牌定义子集、编辑器内核和受限监听，不代表真人实测。R04 正式英雄与印、29C/D/E/G 同号复跑、29L 转化，以及[原延期](DEFERRED.md)均按第 1 轮分工保留。送独立 L2 复审。

---

## 第 1 轮执行记录 · 2026-12-31

## 开工锁定

2026-12-31 · codex/architecture-eval · c110937，工作树、索引和未跟踪清单为空。29A 已独立验收，545 项基线。[任务单](../PlanDocs/HK-CORE-005/Steps/29B.md) · [B65～76](../.claude/contexts/requirements-2026-12-18.md#L64) · [B104～110](../.claude/contexts/requirements-2026-12-18.md#L89) · [TRACE](../PlanDocs/HK-CORE-005/TRACE.md#L33) · [原子时刻](../PlanDocs/HK-CORE-006/CATALOG.md#n02)。

| 现有入口 | 缺口 | 本步验收与禁止副作用 | 正式复验 |
| --- | --- | --- | --- |
| TryBeginTrick、TryResolveTrickCardRule、LoadoutRuntime | 正式无中 ID 未映射，零目标、自摸及必要响应配置待核 | 从正式手牌提交，先核定义和白名单，拒绝时不改区、预算、请求或三流 | 29C 普通锦囊，29L 转化与仿用 |
| StepTrickFrame、StepNullifyFrame、HandleNullifyDecision | 旧白名单来自内部调用，需验证正式来源及逐层恢复 | 三席、七席、零至三层、原号重试、支付一次，按奇偶结算 | 29C/D/E/G 逐模式 |
| C04、N02～N04、D04 和子树恢复 | R04 正式组合、支付挂起及目标失效缺正式证据 | 记录父子事件、游标、应答席与预算。终局停止，旧号和错席不消耗 | 29E 多目标，29G 借刀，32F 妙计 |

按 GUIDE 使用正式四表装载后的闭合牌定义子集。装备处理器由 29H～K 接入，当前开局 CollectEquipmentDefinitions 会校验未接入的装备处理器。仅取本步涉及的正式牌及其引用，不引入旧派发器。

## 修前证据

正式四表装载后取无中、无懈、杀和实际牌面，三席开局，每席两张，席 0 发无中。BuildEditor 退出 0，Run_20261231_224248_64f060/index.json 定向 Chain 失败，进程 255。TryResolveTrickCardRule 未识别 CARD_EX_NIHILO，写前报实体锦囊定义与类别不匹配。旧无懈白名单可由受限入口驱动空手询问，正式白名单须只约束响应身份，空手仍按公开资格跳过。

Run_20261231_224512_01e2f1 首测三层最后一圈，席 2 支付两张后空手，按公开资格跳过。Run_20261231_224706_e049e6 复查 C03 付款子窗的真实父链为根 2 → 反制链 4 → 付款事件 7 → 子窗 8，补核付款事实和父子对应。Run_20261231_224824_b540d8 复现 N02 监听致无中使用者非终局阵亡，仍在无懈链内继续询问，违反 B76/B83 与 29B-07。真人死亡终局按 B83 与 S14ZoneTrickTest.cpp:305 保留原结算底牌，立即终止。两种分支分别断言。

## 实现与验证范围

- [正式预检](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L25)接入 CARD_EX_NIHILO，空目标解析为行动者本身。提交前验证无中自身定义、摸二、唯一响应牌及 CARD_NULLIFY 的启用、类别、时机和处理器。按配置锁定白名单，外部自报仍拒绝。复用原 TryBeginTrick、C02 预检与 C03 用牌路径。
- [逐目标结算](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L370)传入白名单和受限空手询问标记。正式白名单只约束合法响应，受限场景保留空手询问能力。初问、N02 子树归来及 [C04 恢复](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L629)共用 [CanAskNullifySeat](../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp) 检查发起人、目标、存活、公开资格及本层放弃，私密选项与提交共用实体检查。失效时停止后续询问，以原帧收尾。
- [测试入口](../Source/HeroKillTests/Private/HeroKillS29BNullifyTest.cpp)复用从 29A 提取的 [四表请求](../Source/HeroKillTests/Private/HeroKillS29OfficialData.h)。按实际牌序明细逐份取牌，固定开局顺序，关闭洗牌，三席或七席，每席两张，牌堆余两张。席 0 真人我方，其他敌方，默认体力四，均在出牌阶段。种子与局号相同。仅使用内核允许的受限监听配置触发子事件，未改写运行时牌区、请求或游标。
- 事实与费用。C02 预检后原牌入结算区，必要移牌、C03、C10、N01、N02、C04 逐项推进。每层付款用独立逻辑事件，必要移动和 C03 子树结清后回收，N03 发布一次，清本层放弃集。各席按公开状态询问，N04 关闭一次。奇数层抵消当前目标，偶数层走 D04、实抽和 D05。受限监听按来源每回合限一次，选牌费用只在合法提交后支付。中断、失效和恢复均保留实际发生的移牌及次数。

## 正式复跑分工

| 步骤 | 同号复验与限制 |
| --- | --- |
| 29C | 釜底、探囊复验 01～11 适用行。08 用真实探囊限定距离，锁定后变化不撤销。无中短堆、无懈无请求拒绝随普通牌联验。 |
| 29D | 画地、雷在翻牌前反制，逐层、挂起、失效和终局沿用同号行。翻牌后普通无懈关闭；08 无限距，06 改核判定续点。 |
| 29E | 烽火、万箭、五谷、休养逐目标反查。07 在非终局目标失效后验证后续目标。06 分别核交杀、交闪、选池和回复；08 无限距。 |
| 29G | 决斗与借刀逐层回查。06 对应交杀及内嵌攻击，08 核借刀初始距离与锁后变化。S29-A12 补借刀目标及失效。 |
| 29L、31E、32F | S29-A06 仿用和转化回到同一入口，核来源标记与妙计；A07 按各模式挂起点、付款次数和父游标复查。29L 汇总 12 旧名与 30 种正式牌。 |

## 29B 逐行自测

测试体为 [HeroKillS29BNullifyTest.cpp](../Source/HeroKillTests/Private/HeroKillS29BNullifyTest.cpp)。以下共用断言在拒绝时比较移牌序号、七区相关牌堆、手牌、体力、原号、帧、预算、来源次数、事实和三流。源实例以当前注册表重查。底牌分移后核守恒。

| 编号 | 断言位置与观察结果 | 用例 |
| --- | --- | --- |
| 29B-01 | 131～190，席 0 出无中，席 2 跨阵营代抵消。192～219，七席远距第三方席 3 成功 | HeroKill.S29B.Nullify.Chain、HeroKill.S29B.Nullify.Seats |
| 29B-02 | 192～219，席 1 经体力流失、求药与死亡结算离场。6、0、2、3 后重开 6、0、2、3、4、5 | HeroKill.S29B.Nullify.Seats |
| 29B-03 | 131～190，零至三层分别摸二、抵消、摸二、抵消。N02 分别 3、6、8、10 次，N03 按张，N04 一次，C12 仅奇数层。回收顺序为每张无懈再原牌 | HeroKill.S29B.Nullify.Chain |
| 29B-04 | 148～172，席 1 首层放弃，下一层支付实体 5，席 2 两次支付 3、6 后空手跳过 | HeroKill.S29B.Nullify.Chain |
| 29B-05 | 289～365，C03 支付子窗挂起，原牌和本层底牌仍在结算区，旧号拒绝，恢复只回收一次，换号从席 0 再问 | HeroKill.S29B.Nullify.Resume |
| 29B-06 | 289～365，D04 前子窗挂起时两张仍在摸堆，恢复后实抽一次。C03 挂起的奇偶对照分别零次和一次 D05 | HeroKill.S29B.Nullify.Resume |
| 29B-07 | 451～496，N02 和 C04 子树使席 1 阵亡，停止本项，无摸牌、无退款，回收原牌，非终局继续 | HeroKill.S29B.Nullify.Death |
| 29B-08 | 525～575，演示探囊初始距离二拒绝，装进攻马后锁定，N02 支付坐骑后仍可选择原席，M09 一次 | HeroKill.S29B.Nullify.DistanceLock |
| 29B-09 | 221～264，空、错、重复白名单，定义缺失、禁用、时点及处理器错配、无摸牌定义均写前拒绝。另验自报目标、白名单、数量 | HeroKill.S29B.Nullify.Preflight |
| 29B-10 | 265～287、289～365、498～523，旧号、错席、非本人实体拒绝后原号重提，同根预算累计。预算 3 已用 2，付款与子窗需 2，超限封口且不付无懈 | HeroKill.S29B.Nullify.Preflight、HeroKill.S29B.Nullify.Resume、HeroKill.S29B.Nullify.Budget |
| 29B-11 | 451～496，真人在 N02、C04 子树阵亡，G08 一次，清栈停问，结算区保留已提交原牌，终局原因见死亡事实和 EnemyWin | HeroKill.S29B.Nullify.Death |
| R04 | 367～449、577～625，C04 后摸入、付费离手、保留第二张，选项为 1、0、1。错误世代和有效转化声明均拒绝，原生改答不扣转化额度。双局只交换暗牌，旁观手牌、日志、请求和后席令牌一致 | HeroKill.S29B.Nullify.Options、HeroKill.S29B.Nullify.Privacy |

### 恢复轨迹

定向报告 Resume 记录局号 29040～29042。无中根 2、反制链 4。29040 全员放弃，D04 子窗 9 的父为 2，确认号 1，预算 3，目标游标 0/1，父帧 Step 1，恢复消费一次摸二。29041、29042 席 1 支付实体 2，C03 事件 7 的父为 4，子窗 8 的父为 7，确认号 1，预算 4，原目标游标 0/1，反制帧层数 1、待回收 7。恢复后席 0 新号，29041 一层抵消，29042 席 2 再付实体 3，偶数层摸二。全程空余预留归零，原牌只回收一次。Death 记录非终局 NullifyInterrupted 与 TrickStoppedByActorDeathB76，终局按 B83 停止，不再派发或移牌。

## 五项门禁

1. 中文注释、接口及作用域核对。Source 与 GameData JSON 共 303 文件，按 29A 口径合成 SHA256 为 2509a89dd836909f863b973830bee7abdc8f37d8462d468d16853dfb63ec0da7。
2. Tools/Scripts/StaticGuard.bat 退出 0，300 个手写文件最长 990 行，Kernel 81 文件最长 794 行，均小于 800。
   - [静态红线] ERROR 0 / WARN 0 / INFO 15
   - [静态红线通过] 无阻断项。
3. Tools/Scripts/BuildEditor.bat 退出 0，UE 5.4.3 D:/Ga/UEEngine/UnrealEngine-5.4.3-release，VS2022 14.38.33145，SDK 10.0.19041.0，零编译错误及警告。
4. Tools/Scripts/RunHeadlessTests.bat --filter StartsWith:HeroKill.S29B 与默认全量退出 0，完成日志正常。AutomationReports 下 [定向 9/9](../AutomationReports/Run_20261231_225457_796ecd/index.json)、[全量 554/554](../AutomationReports/Run_20261231_225516_c1e23a/index.json)，零警告、失败、漏跑、进行中。相对 29A 545 名零缺失，仅增加上述九项。174 原名、159 项 S28C、S19B.Fuzz.RandomActionsInvariant 保留。
5. git diff --check、git diff --cached --check 均退出 0。未跟踪为 29A 五份归档、共用四表请求头及新测试，未见构建产物。

证据限正式牌定义子集、编辑器内核、受限子事件和演示距离对照。R04 已补正式牌证据，待独审核定。C06、正式英雄、印、余下模式与实机边界保留。送独立 L2。
