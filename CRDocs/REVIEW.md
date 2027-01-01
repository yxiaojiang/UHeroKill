# 独立审核记录（REVIEW）

<a id="s29b-r2"></a>

## Step 29B 第 2 轮独立 L2 · 2027-01-01

**APPROVED · 11/11 等价**。codex/architecture-eval，c110937 加送审工作树。[首轮](#s29b-r1)缺失的 29B-05、06 恢复证据已补齐，S29-A07 在 29B 范围内及 S29B-R1-01 均为 RESOLVED。无新增 P0/P1/P2。保留首轮原结论，本轮不涉及业务修复。

### S29-A07 · RESOLVED（29B）

独立核对 [PublishResume 367～483](../Source/HeroKillTests/Private/HeroKillS29BNullifyTest.cpp#L367)、[反制帧](../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L28)、[父帧消费](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L98)和[本轮定向报告](../AutomationReports/Run_20270101_154222_c04234/index.json)。以下六局根事件均为 2，目标游标 0/1，席 2 在 WindowSkillConfirm 等待。先拒上一无懈请求和错席，核牌区、移牌序号、体力、帧、预算、事实数、来源次数与三流，再用原号接受，重交子窗号遭拒。

| 挂起点与局号 | 独审实测 | 恢复结果 |
| --- | --- | --- |
| M02，29104、29105 | 链 5，付款事件 8 → 回收事件 10 → 窗 11，请求 3，预算 6/0。实体 2 已弃，层数/已发布为 1/0，待回收已清 | 只补发一次 N03，从席 0 重问。最终一层抵消、两层摸二。 |
| N03，29100、29101 | 链 4 → 窗 9，请求 1，预算 4/0。已付一次，层数/已发布为 1/1，游标 0 | 新号仍属链 4，从席 0 重问。无重复付款、回收或发布，第二层由席 2 支付实体 3。 |
| N04，29102、29103 | 链 4 → 窗 8、12，请求 1，预算分别 3/0、4/0。游标 3，关闭标志已置，累计询问 3、5 次 | 不再发 N02 或重开请求。零层摸二，一层抵消。两局均只关闭一次。 |

29B-05 的付款 C03、回收 M02、提交 N03 分别验证。29B-06 的 N04 交回奇偶值，偶数进入 D04 后按摸牌回执推进。六局均核 C12、D05、本人手牌、弃牌数、空栈、无请求、无预留、结算区清空与守恒。原 Resume 同版复跑，保留 C03 付款仍在结算区及 D04 未实抽的对照。

另反查[整改初测的八处失败](../AutomationReports/Run_20270101_102255_6efc18/index.json)。六处 D05 差一来自[监听摸一](../Source/HeroKillCore/Private/Kernel/HKWindowListenerExecution.cpp#L115)同样按批发 [D05](../Source/HeroKillCore/Private/Kernel/HKCardDrawWritePoint.cpp#L161)，另两处为 N04 恢复时[父帧已回收原牌](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L583)。现断言分别核席 2 增一、席 0 最终 1/3 张、无懈回收数及总弃牌数，符合原规则。

### S29B-R1-01 · RESOLVED（P2）

[Privacy 695～762](../Source/HeroKillTests/Private/HeroKillS29BNullifyTest.cpp#L695)两局均按位置集合 {1,2} 取正式牌，第二局仅交换下标 1、3。独审日志确认席 2 均持实体 3 无懈 ♣Q、6 杀 ♠8，席 0 的实体 4 从杀 ♠7 变为无懈 ♠J。席 1 本人选项为 1/0，旁观视图、询问节奏及席 2 令牌一致。结合 Options 的 C04 摸入、离手、保留第二张及拒绝重试，R04 的正式牌与受限监听部分通过。

### 其余矩阵与门禁

- [矩阵](../PlanDocs/HK-CORE-005/Steps/29B.md#L39) 01～04 等价，Chain、Seats 核第三方、跨零跳死、零至三层及重参与。07、11 等价，Death 核 N02/C04 失效回收与真人终局清栈。08 等价，DistanceLock 核演示探囊锁后失马。09、10 等价，Preflight、Budget、Resume 核配置、旧号、错席、同根预算及超限不付款。
- 核源码差异和中文注释。303 文件按首轮口径合成 SHA256 为 03b67f836df971bf40c9fee038b3af1dc79a2639eae6752e4a805c207a3a0fa4。测试文件摘要与[整改记录](IMPLEMENTATION.md)一致。Kernel 81 文件最长 794 行。
- StaticGuard.bat 退出 0，扫描 300 文件，最长 990 行。
  - [静态红线] ERROR 0 / WARN 0 / INFO 15
  - [静态红线通过] 无阻断项。
- BuildEditor.bat 退出 0，D:/Ga/UEEngine/UnrealEngine-5.4.3-release，目标已是最新，未强制重编，无新增警告或错误。VS2022 14.38.33145、SDK 10.0.19041.0 据同版编译记录。
- RunHeadlessTests.bat [定向 10/10](../AutomationReports/Run_20270101_154222_c04234/index.json)、[全量 555/555](../AutomationReports/Run_20270101_154301_07beaf/index.json)，均有 TEST COMPLETE，编辑器和脚本退出 0，含警告成功、失败、未跑、进行中均 0。逐名对照首轮 554 项仅新增 HeroKill.S29B.Nullify.PublishResume，与整改自测集合一致。545 基线、174 原名、159 项 S28C、S19B.Fuzz.RandomActionsInvariant 无缺失。
- git diff --check 与 git diff --cached --check 均退出 0。未跟踪仅 29A 五份归档、共用请求头及测试，无构建产物。

证据限编辑器内核、正式牌子集和受限监听。四表请求关闭英雄与主辅印，未验证真实英雄或印在 C04 改手牌。保留[延期边界](DEFERRED.md#r04)，29C/D/E/G 按模式复跑，29L 核转化与仿用，31E、32F 复核正式来源。后续正式来源能在 C04 改变应答者手牌时，按 Options 和 Privacy 对照复验。

<a id="s29b-r1"></a>

## Step 29B 第 1 轮独立 L2 · 2027-01-01

**REJECTED**。分支 codex/architecture-eval，基线 c110937 加送审工作树。正式无中、无懈的现有路径均复跑成功，未发现已证实的正常玩法 P0/P1。阻断项为 S29-A07 的必交恢复证据缺失。另有一项非阻断 P2。

### S29-A07 · OPEN · 工程验收未完成

正常出无中后，支付一张无懈必经 N03，整圈放弃后必经 N04。[TRACE 第 34 行](../PlanDocs/HK-CORE-005/TRACE.md#L34)要求每个可达挂起点留请求号、父帧、游标，不能构造时列调用依据。[006 映射](../PlanDocs/HK-CORE-006/MAPPING.md)将无懈的 N02、N03、N04 交给 29B。[共用断言](../PlanDocs/HK-CORE-005/GUIDE.md#L79)要求记录恢复前后状态。

- [StepNullifyFrame](../Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp#L28)中付款 C03 子树退出后先回收无懈，才写 PublishedLayer 并发 N03（55～62）。N04 则在写 bClosePublished 后、向父帧交回奇偶值前发布（95～112）。两处均允许压入子窗并返回 PushedChild。[发布入口](../Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp#L497)会为匹配监听压窗，[监听校验](../Source/HeroKillCore/Private/Kernel/HKBattleFlowAuth.cpp#L79)未禁止本步使用的可选 DrawCards 监听订阅这两处。此为调用链证据，未声称已复现错误结算。
- [Resume](../Source/HeroKillTests/Private/HeroKillS29BNullifyTest.cpp#L299)只在付款 C03 和摸牌 D04 挂起。独审报告中付款等待时仍为 lyr=1/0、rec=7/1，D04 等待时反制帧已退栈。两者均未覆盖上述中间续点。Chain 与 Resume 仅计 N03、N04 次数。[执行记录](IMPLEMENTATION.md)也未列不可构造依据。
- 整改时沿用正式无中与无懈、受限可选监听，分别在 N03 和 N04 真正等待，记录局号、父子事件、请求号、席位、层数、目标游标、付款与预算。先拒旧号再原号继续。N03 恢复应从回合席重问，无重复支付或回收。N04 恢复不重开询问，奇偶各验抵消或摸二一次。横查无懈回收子窗等同链续点，逐项附轨迹或不可达依据。无需为补证预改业务逻辑。

### S29B-R1-01 · P2 · OPEN · R04 差分初态

[Privacy](../Source/HeroKillTests/Private/HeroKillS29BNullifyTest.cpp#L577)用相同种子将无懈位置从 {1,2} 改为 {3,2}。按 Configure 第 34～47 行从[正式牌堆](../Content/GameData/Decks/official_deck.json)逐份取牌，席 2 自己的实体 3 在两局分别为 ♣Q 与 ♠J。实体号相同，牌面不同。现有请求节奏、令牌与日志比较仍有效，无法据此证明本人牌面完全相同的对照，也未证明运行时泄密。固定观察者两张牌，仅交换其他席的暗牌，先断言本人 ID、牌名、花色、点数一致再比较。R04 实时选项部分通过，差分待补，正式英雄仍未验证。本项单独不阻断。

### [矩阵](../PlanDocs/HK-CORE-005/Steps/29B.md)逐行复核

以下行号均指[本步测试](../Source/HeroKillTests/Private/HeroKillS29BNullifyTest.cpp)。四表真实加载，取正式牌定义与固定小牌堆，子事件来自受限监听。下表 05、06 的既有分支通过，按 A07 保留缺口。

| 编号 | 判定 | 证据 |
| --- | --- | --- |
| 29B-01 | 等价 | Chain 131～190，席 0 起问，敌方席 2 可代抵消。Seats 远席另验。 |
| 29B-02 | 等价 | Seats 192～219，席 1 正常死亡后 6→0→2→3，席 2 放弃、3 支付，新层再从 6 经 0、2 至 5。 |
| 29B-03 | 等价 | Chain 零至三层，N02 为 3、6、8、10 次，N03 逐张、N04 一次，奇数 C12、偶数摸二，原牌最后回收。 |
| 29B-04 | 等价 | 148～172，席 1 首轮放弃后付 5，席 2 两次付 3、6，空手跳过。 |
| 29B-05 | 未完成 | Resume 289～365，根 2→链 4→付款 7→窗 8，预算 4。C03 恢复只回收一次、换号重问，缺 N03 挂起恢复。 |
| 29B-06 | 未完成 | 同例 D04 窗 9 父 2，游标 0/1、预算 3。恢复后按回执推进，未落通用效果数组。缺 N04 挂起后的奇偶交回。 |
| 29B-07 | 等价 | Death 451～496，N02、C04 子树使席 1 阵亡，日志含 NullifyInterrupted、B76、B132，不退款、不摸牌，原牌回收，未终局。 |
| 29B-08 | 等价 | DistanceLock 525～575，演示探囊初距二拒绝，装马锁定后支付坐骑，仍对原目标完成一次 M09。正式探囊交 29C。 |
| 29B-09 | 等价 | Preflight 221～264，八组缺失或错误配置均在付款前拒绝，另拒他席目标、自报白名单与数量。核手牌、移牌序号、预算、事实和三流。 |
| 29B-10 | 等价 | 265～287、Resume、Budget 498～523，错席、旧号及错误实体拒绝后可续答。预算 3 已用 2，再需 2 时报 BudgetExceeded，未付无懈。 |
| 29B-11 | 等价 | Death 两时点真人死亡，停止询问、清栈、原牌留结算区。核 [DeathOutcome](../Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp#L271)、G08 一次、EnemyWin。 |

R04 的 Options 367～449 实测 C04 摸入、付费离手、保留第二张，选项 1／0／1。旧号、错误世代和转化声明拒绝后原号可改答，转化额度未扣。前后共用 CanAskNullifySeat 与 TryCollectNullifyCards。按[分工](IMPLEMENTATION.md)保留 29C/D/E/G 同号复跑、29L 转化、31E/32F 正式英雄与印及[原延期](DEFERRED.md)。

### 同版独立回归

- 303 个源码和数据文件合成 SHA256 为 2509a89dd836909f863b973830bee7abdc8f37d8462d468d16853dfb63ec0da7。已核中文注释、六份内核差异、共用请求头和 29A 断言保留。Kernel 81 文件最长 794 行。
- StaticGuard.bat 退出 0，300 文件最长 990 行。
  - [静态红线] ERROR 0 / WARN 0 / INFO 15
  - [静态红线通过] 无阻断项。
- BuildEditor.bat 退出 0，D:/Ga/UEEngine/UnrealEngine-5.4.3-release，Win64 Development 已是最新，无新增编译警告或错误。VS2022 14.38.33145、SDK 10.0.19041.0 据同版构建记录，未强制重编。
- RunHeadlessTests.bat 的 [StartsWith:HeroKill.S29B 定向 9/9](../AutomationReports/Run_20270101_101105_beb7a1/index.json)及[全量 554/554](../AutomationReports/Run_20270101_101205_8cfe0e/index.json)均正常完成，编辑器与脚本退出 0，无警告、失败、未跑、进行中。逐名比对 29A 的 d6a916，545 项无缺失，差集恰为定向九项。174 原名、159 项 S28C 和 S19B.Fuzz.RandomActionsInvariant 齐全。
- 两类 git diff --check 均退出 0。未跟踪仅前序五份归档、共用头及新测试，无生成物。[前序 29A](archive/2026-12-31_Step29A_正式牌表与底账独立L2/INDEX.md)
