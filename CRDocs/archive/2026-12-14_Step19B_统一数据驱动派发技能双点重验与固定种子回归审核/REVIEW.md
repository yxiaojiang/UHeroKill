# 独立审核记录（REVIEW）

> 本文件保留当前任务最近 3 轮独立审核与整改交接，最新在前。[归档索引](../INDEX.md)

## Step 19B 第 2 轮独立复审

- **日期／等级／结论**　2026-12-14／`L2`／`APPROVED`。第 1 轮 4 项 P1（`S19B-R1-01`～`04`）与 1 项 P2（`S19B-R1-05`）全部 `RESOLVED`，本轮无新增 P0/P1/P2。五项硬门禁独立复验通过。审核范围为 `main` 相对 Step 19A 基线 `6bd1017` 的送审工作区，含新增源码和归档文件。[第 2 轮整改记录](IMPLEMENTATION.md#第-2-轮整改实施记录--step-19b-逐项核销-s19b-r1-01-至-052026-12-14)
- **独立探针**　临时用例 `HeroKill.S19B.R2ReviewerProbe` 接入测试模块后重编，含探针全量 72/72 通过。探针用编译期检测确认五个旧写入口不可从外部访问，并复跑上轮三条失败断言，现均通过。另补测字符串 `Heal`、缺省 `Heal`、未绑定自带来源与加载期合计上限。探针已移出测试模块并全量重编。[探针报告](../../../AutomationReports/S19B_R2_Reviewer_20261214/probe/index.json) · [探针源码](../../../AutomationReports/S19B_R2_Reviewer_20261214/HeroKillS19BR2ReviewerProbe.cpp)

### S19B-R1-01　公开出牌入口仍可绕过定义派发（P1 `RESOLVED`）

- 攻击、锦囊、装备、延时、主动回复五个写入口均已改为 `private`，友元只有统一派发器和测试夹具；装备保留只读 `GetDistance` 公开。全源码检索显示，生产代码只经 `FHeroKillCardPlayDispatcher::TryPlayCard` 调用这五个入口。探针中九条 `static_assert` 成立，含私有成员检测为假的对照组，旧 `FHeroKillStrikePlay::TryBegin` 已无法从外部编译调用。[攻击入口](../../../Source/HeroKillCore/Public/Effects/HeroKillStrikePlay.h#L23) · [派发调用](../../../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp#L146)
- 新用例覆盖闪经 `TryPlayCard` 与 `TryCommitPlayIntent` 均被拒绝，禁用和缺失定义零变更拒绝。S12～S15、S19A 七个旧测试文件迁移到夹具入口，增删断言数逐文件相等，均为调用点一对一替换。[定向用例](../../../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L453)

### S19B-R1-02　濒死救援忽略定义里的 `Heal`（P1 `RESOLVED`）

- `TryResolveRescueHealAmount` 从局内定义解析回复量，资格条件与共用救援集合一致。`ValidateDecision` 在关闭请求前调用它，续体按 `int64` 求和后按 `MaxHp` 封顶。[解析](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L165) · [提交前预检](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L429) · [回复封顶](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L313)
- 送审用例覆盖 `Heal=2` 回 2、`Heal=5` 封顶、`Heal=0` 预检拒绝后请求序号、手牌和体力不变，以及 `-1→0→3` 两次救援只派发一次伤害后事件。探针补测字符串 `Heal` 拒绝后请求、手牌、弃牌、输入历史和体力均不变，缺省 `Heal` 回 1。[定向用例](../../../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L493)

### S19B-R1-03　技能费用合计溢出，双点证据未覆盖完整牌区（P1 `RESOLVED`）

- 加载期按 `int64` 校验两项合计不超 `MAX_int32`，实时重验按 `int64` 求和比较。探针确认合计恰为 `MAX_int32` 可加载，加 1 时产生 `cost` 字段的专门溢出诊断。运行时 `MAX_int32 + 1` 在出队与确认两点均以手牌不足拒绝，旧 `int32` 实现会因溢出为负数而放行。[加载校验](../../../Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp#L112) · [实时校验](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L405)
- 自带来源按持有者英雄 `InnateSkillIds` 实时绑定，送审用例和探针都验证了未绑定拒绝、已绑定放行。零消耗快照逐区比对七大区域实体序列、两项计次和技能随机流。整局上限、回合上限、禁用、颜色费用、装备来源、持有者死亡六类场景各自先过出队，再只改一个条件，确认时断言准确原因。死亡场景改用零费用、未禁用的独立技能。[自带绑定](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L124) · [分离场景](../../../Source/HeroKillTests/Private/HeroKillS19BSkillAndPanelTest.cpp#L347)
- 主印来源当前直接放行，探针实测零费用主印实例重验通过。这与恢复条件中的后续阶段约定一致，已登记延期项 `S19B-D01`。[主印分支](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L128) · [延期项](../../DEFERRED.md)

### S19B-R1-04　固定种子压测的探针、截断与状态断言未达门禁（P1 `RESOLVED`）

- 挂起探针从行动方手牌选出原本可主动打出的牌，调用 `TryPlayCard`，拒绝原因含“待响应请求”才计入 `PendingPlay`。拒绝原因来自统一行动闸门的挂起检查。[挂起探针](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L623)
- 合法动作与非法探针之后都调用 `EvaluatePostActionState`，第 500 步也不例外，依次判故障、预算、守恒、装备，终局时补做终局后探针。快照覆盖七大区域序列、事件帧、请求全字段与脱敏候选、双方状态和计数、输入历史与三路随机流。装备断言覆盖基础距离、攻击范围、进攻和防御修正。30 个种子逐一复跑，比对类别、终局、步数和带参数的动作序列。失败信息含种子、步号、最近动作与错误。[每步判定](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L499) · [逐一复跑](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L897)
- 独立两次运行汇总与执行者报告逐字一致：`NormalOutcome=28, TruncatedByStepCap=2 (A=0, B=2), BudgetExceeded=0, DeadlockOrFault=0`，探针 `Legal=5142, StaleSeq=84, WrongSeat=2078, PendingPlay=56, PostOutcome=28`。

### S19B-R1-05　脱敏选牌的送审回归少了真实失效场景（P2 `RESOLVED`）

- 常规回归在打开请求后移走首张暗手牌，让第二张顶到首槽。旧令牌被拒后，请求、序号、手牌、弃牌和输入历史不变，另一枚令牌可完成弃置。同用例覆盖错误响应座位、公开装备离区和 `Count != 1`。探针复跑上轮同一场景，结果一致。[定向用例](../../../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L591) · [复验实现](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L461)

### 非阻塞备注

- 压测汇总里的 `Replay30=30/30` 是固定字符串。复跑不一致会 `AddError` 使用例失败，结论不受影响，建议改为实际计数输出。
- `FHeroKillBattleTestAccessor` 仍以 `HEROKILLCORE_API` 公开，新增的 `*ForTest` 转发能让链接 Core 的模块自定伤害和限次。这沿用 19A 已通过的夹具约定；界面或电脑模块接入前，建议用 `WITH_DEV_AUTOMATION_TESTS` 或模块依赖检查加编译期隔离。
- 错座位和公开装备离区两条子断言只核对手牌或弃牌，JSON 溢出负例只断言诊断非空。探针已补足具体结论，后续可复用压测完整快照并固定诊断字段。
- `HeroKillS19ARegressionTest.cpp` 为 992 行，接近 1000 行预警线，后续追加用例前应先拆分。

### 五项硬门禁

| 门禁 | 结果 | 独立证据 |
| --- | --- | --- |
| 全中文注释 | 通过 | 扫描 38 个改动及新增源码，注释均为中文。ASCII 命中的 11 行均为指针解引用续行，不是注释。 |
| 1000／1500 行 | 通过 | `Source/` 与 `Tools/` 共 119 个手写源码文件，不含 HTML 为 118 个，均低于 1000 行，最长 992 行。[门禁日志](../../../AutomationReports/S19B_R2_Reviewer_20261214/git-and-source-gates.log) |
| UE 5.4.3 Editor | 通过 | 先带探针增量构建 4/4。移除探针后删除四个工程模块中间产物，全量重编 77/77 动作。目标 `HeroKillEditor Win64 Development`，VS2022 14.38.33145／MSVC 14.38.33130／SDK 10.0.19041.0，退出码 0，零错误零警告。[探针构建](../../../AutomationReports/S19B_R2_Reviewer_20261214/probe-build.log) · [全量重编](../../../AutomationReports/S19B_R2_Reviewer_20261214/final-build.log) |
| 全量无头回归 | 通过 | 最终报告 71/71，完成码与进程退出码均为 0，失败、漏跑、含警告、进行中均为 0。用例集相对第 1 轮仅新增 `RescueHealAndSelectEdgeCases`。三份 `Config/*.ini` SHA-256 前后一致。[含探针](../../../AutomationReports/S19B_R2_Reviewer_20261214/probe/index.json) · [最终全量](../../../AutomationReports/S19B_R2_Reviewer_20261214/final/index.json) |
| Git 洁净 | 通过 | `git diff --check`、`git diff --cached --check`、`GitDiffCheck.bat` 均返回 0。新增未跟踪源码无行尾空白，探针不在源码树。未跟踪项为送审源码、Step 19A 第 3～5 轮归档及原有 `Temps/P1.txt`，无构建产物。[门禁日志](../../../AutomationReports/S19B_R2_Reviewer_20261214/git-and-source-gates.log) |

证据范围是 Windows Editor 编译、无头纯 C++ 自动化和本机回环 HTTP。无懈可击由测试定义覆盖，真实技能发动、扣费和计次归 Step 20，触发型装备技能归 Step 22，主印实时绑定见 `S19B-D01`，正式 V1 内容与发布包实机证据分别归 Step 34、35。

## Step 19B 第 1 轮独立审核

- **日期／等级／结论**　2026-12-14／`L2`／`REJECTED`。P0 0 项、P1 4 项、P2 1 项，均为本轮首次提出。五项硬门禁中，无头用例执行通过，压测验收口径仍有缺项。审核范围为 `main` 相对 Step 19A 基线 `6bd1017` 的送审工作区，含新增源码和归档文件。[定稿 §3](../../../PlanDocs/HK-CORE-002/PROPOSAL.md#L90-L139)
- **独立探针**　从未改动的送审实现中复现三条失败断言，UE 测试完成码 `-1`，Windows 进程退出码 `255`。同一探针验证暗手牌失效令牌可安全拒绝并继续选牌。探针源码保存在本机忽略目录，已从测试模块移除并重编。[探针报告](../../../AutomationReports/S19B_Independent_20261214_122323/boundary/index.json) · [探针源码](../../../AutomationReports/S19B_Independent_20261214_122323/HeroKillS19BIndependentProbe.cpp)

### S19B-R1-01　公开出牌入口仍可绕过定义派发（P1 `OPEN`）

- 正式意图提交进入 `TryPlayCard`，派发器会查实体牌、局内定义、启用状态和时机。原结算类仍公开可直接修改局面的接口，允许调用方传入伤害、响应白名单、限次、装备槽或延时谓词，绕过上述检查。独立探针用同一张手中的闪验证，统一派发拒绝主动打出，公开 `FHeroKillStrikePlay::TryBegin` 却接受并起攻击；调用方还能自定 `BaseDamage` 和 `LimitPerTurn`。[正式意图](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L64) · [公开攻击接口](../../../Source/HeroKillCore/Public/Effects/HeroKillStrikePlay.h#L37) · [攻击预检](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L74)
- **恢复条件**　正式出牌与意图提交均须经实体 ID 和定义派发。盘点旧攻击、锦囊、装备、延时、回复写入口，将保留的底层结算与低层测试入口限制在各自作用域。复验闪仅能响应、错误或禁用定义拒绝、调用方无法覆盖牌的参数，原回归仍通过。

### S19B-R1-02　濒死救援忽略定义里的 `Heal`（P1 `OPEN`）

- 主动回复会读取 `Heal`，正式濒死响应只用局内共享集合检查牌资格，消费后固定加 1。独立探针用 `Heal=2` 的桃救援 0 体力目标，响应成功且消费了牌，实际体力为 1，定稿要求回复 2。资格集合和父事件恢复已走共用路径。[主动回复](../../../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp#L161) · [濒死续体](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L278)
- **恢复条件**　救援在响应提交前从同一局内定义解析并校验回复量，按实际值回复并封顶。覆盖 `Heal=2`、非法参数拒绝零变更、多次救援及父事件只恢复一次。

### S19B-R1-03　技能费用合计溢出，双点证据未覆盖完整牌区（P1 `OPEN`）

- 加载器按 `int32` 分别读取两个非负费用字段，实时重验又用有符号 `int32` 求和。两个字段各自合法也能让合计溢出并跳过手牌费用校验。UE 探针在手牌不足时设置 `CardCount=MAX_int32`、`DiscardCount=1`，实际被放行。[费用读取](../../../Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp#L53) · [实时费用校验](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L390)
- 两个实时入口都重新读对局和实例，零值与缺省整局上限通过，装备离区、颜色不足、禁用、死亡、正上限耗尽的定向场景运行通过。但即时快照只查座位 0 手牌张数、实例计次及技能流，无法发现等量换牌或其他牌区变化。死亡场景沿用颜色费用已不满足的实例，也只检查返回假，无法单独证明死因拦截。自带和主印来源在运行时接受已登记的持有者记录，当前夹具没有对照英雄的自带技能绑定。[实时双点入口](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L491) · [当前快照与场景](../../../Source/HeroKillTests/Private/HeroKillS19BSkillAndPanelTest.cpp#L197)
- **恢复条件**　费用合计与比较采用无溢出的表示，补两点拒绝和零消耗回归。每次调用前后对比实际牌区内容、计次和技能流。分离死亡、禁用、颜色费用、来源和限次场景，逐项先通过出队，再只修改相应条件并断言确认时的准确跳过原因。覆盖零值不限、缺省整局不限及自带来源绑定；主印后续阶段接入时仍须走实时绑定校验。正式技能发动流程与真实扣费计次沿用 Step 20 的边界。

### S19B-R1-04　固定种子压测的探针、截断与状态断言未达门禁（P1 `OPEN`）

- `PendingPlay=71` 实际调用 `TryAdvancePhase`，因此本轮结果无法证明挂起中插牌探针执行过。每步在动作前检查，最后一个动作执行后直接标记截断，可能漏查恰在第 500 步产生的正常终局、异常状态或守恒破坏，也会漏做相应终局探针。[探针调用](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L377) · [动作上限分类](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L539)
- 非法探针快照主要检查手牌、摸弃堆张数、事件数和请求序号，遗漏其他牌区、堆顺序、事件帧、请求内容与状态。装备断言只核对武器攻击范围。30 个固定种子仅抽取第 1、21 局逐条比对复跑，报告按组输出截断数但缺总 `TruncatedByStepCap` 栏。[快照](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L36) · [装备断言](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L179) · [复跑与统计](../../../Source/HeroKillTests/Private/HeroKillS19BFuzzTest.cpp#L631)
- **恢复条件**　用原本可主动出牌的手牌调用正式出牌入口做挂起探针并核对拒绝原因。按每条动作之后的状态判定，恰在第 500 步终局时完成终局探针再收样。扩展快照与装备断言，逐个固定种子复跑比对实际动作参数和结局。报告同时给出四类总数与 A/B 组截断明细，并保留失败的种子、步号、最近动作与错误。

### S19B-R1-05　脱敏选牌的送审回归少了真实失效场景（P2 `OPEN`）

- 请求仅公开盲选令牌和区域，手牌公开实体 ID 为 0。装备、判定候选按登记实体和目标座位复验。标准回归只提交非法区域及越界令牌，然后检查手牌张数。独立探针在打开请求后移走已登记实体，让原第二张牌占据第一槽，实测旧令牌被拒，请求、手牌、弃牌和输入历史保持原样，另一枚令牌可继续。建议把此用例接入常规回归，并覆盖错误响应座位、公开候选离区和 `Count != 1`。[绑定与复验](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L455) · [送审断言](../../../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L203) · [独立探针](../../../AutomationReports/S19B_Independent_20261214_122323/boundary/index.json)

### 通过的复核与证据边界

- **演示牌和参数**　演示牌的正式路径及既有 S12～S15 回归通过。改变 `Damage 1→2`、`DrawCount 2→3` 和武器 `AttackRange 1→2` 时，观测到对应伤害、摸牌数和防御马距离下的可命中性变化。无懈可击用测试定义覆盖；触发型武器核验装卸、槽位和基础属性，技能结算归 Step 22。[演示牌用例](../../../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L99) · [参数用例](../../../Source/HeroKillTests/Private/HeroKillS19BDispatcherTest.cpp#L312)
- **加载器与强类型**　协调器保留整批校验和发布，拆出规则、卡牌、牌表及共用读取，六个文件 79～408 行。非对象费用、负数、非法颜色和数组参数拒载，旧快照保留。技能表在开局深拷贝，强类型定义支持原演示技能。[加载协调](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L9) · [强类型用例](../../../Source/HeroKillTests/Private/HeroKillS19BSkillAndPanelTest.cpp#L76)
- **本机 Host**　独立在临时 `127.0.0.1` 端口验证两个实际端口合法值。GET 返回 200，合法 Host 的 POST 进入白名单校验并以 400 拒绝未知任务。缺 Host、缺端口、非本机名及端口错误在 GET 和 POST 均返回 Host 专有 403。此验证在本机回环运行。[HTTP 实测](../../../AutomationReports/S19B_Independent_20261214_122323/local-host.log)
- **Step 19A 归档**　根索引链接到第 1、2、3～5 轮，共五份实施记录和五份独立审核。第 3～5 轮的 `IMPLEMENTATION.md`、`REVIEW.md`、`STATUS.md` 与提交 `6bd1017` 的原活动文件核对，忽略相对链接迁移后的正文逐项一致，归档本地链接均可达。第 5 轮 `APPROVED` 与四个历史问题的 `RESOLVED` 结论存档。第 3～5 轮归档目录目前是送审的未跟踪文件，正式提交需随根索引保留。[归档根索引](../INDEX.md) · [Step 19A 终审归档](../2026-12-14_Step19A_第3至5轮整改与终审通过审核/INDEX.md) · [独立归档核对](../../../AutomationReports/S19B_Independent_20261214_122323/archive-and-source-gates.log)

### 五项硬门禁

| 门禁 | 结果 | 独立证据 |
| --- | --- | --- |
| 全中文注释 | 通过 | 核对本轮变更新增手写源码注释，说明使用中文，保留技术标识符。 |
| 1000／1500 行 | 通过 | `Source/` 与 `Tools/` 共 118 个约定扩展名的手写源码文件低于 1000 行，计入手写 HTML 为 119 个。最长 992 行，无预警或超限。[行数记录](../../../AutomationReports/S19B_Independent_20261214_122323/archive-and-source-gates.log) |
| UE 5.4.3 Editor | 通过 | `Tools\Scripts\BuildEditor.bat` 由注册表解析到 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`。触发实际重编，含定向探针的批次 22/22 编译与链接动作通过。移除探针后重链接通过。目标 `HeroKillEditor Win64 Development`，VS2022 工具链 14.38.33145／MSVC 14.38.33130／SDK 10.0.19041.0，退出码 0、零错误零警告。[实际重编](../../../AutomationReports/S19B_Independent_20261214_122323/probe-build.log) · [最终构建](../../../AutomationReports/S19B_Independent_20261214_122323/verification-build.log) |
| 全量无头回归 | 执行通过，压测验收未通过 | `Tools\Scripts\RunHeadlessTests.bat` 独立报告均为 70/70，退出码和完成码为 0，失败、漏跑、含警告、进行中均为 0。19A 基线 65 项全部存在，仅新增 5 项 S19B，三份 `Config/*.ini` SHA-256 前后一致。压测报告正常终局 28（A 组 20），A 截断 0、B 截断 2、预算超限与故障各 0。合法推进 5152、过期序号 79、错座位 2077、终局后操作 28。报告的挂起计数 71 只证明阶段推进被拦。验收条件见 `S19B-R1-04`。[首次全量](../../../AutomationReports/S19B_Independent_20261214_122323/headless/index.json) · [最终全量](../../../AutomationReports/S19B_Independent_20261214_122323/verification/index.json) |
| Git 洁净 | 通过 | `git diff --check`、`git diff --cached --check` 和 `Tools\Scripts\GitDiffCheck.bat` 均返回 0。核对送审新增源码、归档与原有未跟踪 `Temps/P1.txt`，未见构建产物进入版本库。[Git 门禁日志](../../../AutomationReports/S19B_Independent_20261214_122323/git-gates.log) |

证据范围是 Windows Editor 编译、无头纯 C++ 自动化和本机回环 HTTP。技能扣费计次归 Step 20，触发型装备技能归 Step 22，正式 V1 内容与发布包实机证据分别归 Step 34、35。
