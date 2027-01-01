# 已完成计划归档（HeroKill）

## 2026-12-13 · 方案规划与协作基线初始化

- [x] ~~初始化项目四件套协作规范（`CRDocs/`、`PlanDocs/`、`.claude/`、`Tools/`）。~~（2026-12-13）
- [x] ~~完成首期核心玩法与 UE 5.4.3 开发路线方案论证、两轮 `L2` 独立审核与用户采纳收口（[`PlanDocs/DECISIONS.md`](../PlanDocs/DECISIONS.md) · [`PlanDocs/HK-CORE-001/`](../PlanDocs/HK-CORE-001/STATUS.md)），并落盘八阶段 36 步详细执行清单至 [`Plan.md`](Plan.md)。~~（2026-12-13）

## 2026-12-16 · 第五阶段收口

- [x] ~~第五阶段「对局加固、共用触发入口与全量卡牌收口」（Step 19、19A、19B、20～22）已完成。~~
  - Step 19 完成技能定义加载、多来源注册、稳定排序与出队/确认双点重验，Commit `e7e213e`。
  - Step 19A 完成统一行动响应、跨挂起事件预算、装备派生与异常封口，Commit `6bd1017`。
  - Step 19B 完成数据驱动派发、强类型参数、固定种子回归与安全边界，Commit `039afb6`。
  - Step 20 完成主动/被动/强制/可选发动确认、按发动/按成功计次及回合/整局限次重置，Commit `3a84acc`。
  - Step 21 完成实时光环、底牌转化、父子技能链、同名冲突与预算熔断，Commit `7fa4055`。
  - Step 22 完成触发型装备装卸注销、追击、判定、转化、无视防具、命中弃置，以及演示清单逐牌逐英雄回归，110/110 无头用例通过，Commit `25b4e6e`。

## 2026-12-21 · 第一～四阶段补折叠（Step 01～18，均于 2026-12-13 验收通过）

> 折叠前的完整实施细项与单步验收标准见提交 `d18f28d` 中的 `.claude/Plan.md`。

- [x] ~~第一阶段「UE5 工程骨架、牌组与区域守恒」（Step 01～08）~~
  - Step 01 建立 UE 5.4.3 三模块骨架（`HeroKill` / `HeroKillCore` 仅依赖 Core / `HeroKillTests` 仅 Editor）、修复构建面板并打通无头测试，Commit `7987b25`。
  - Step 02 冻结四类清单 Schema 与 `Content/GameData/` 最小演示 JSON 夹具，Commit `0b8a3eb`。
  - Step 03 定义花色、颜色、点数（无点数不等于 0）与卡牌、牌表静态模型，Commit `41ffaa3`。
  - Step 04 建立 `HeroKillData`，实现 JSON 整批原子校验、路径防穿越与旧快照零污染，Commit `b8a26a6`。
  - Step 05 实现固定版本纯整数 PCG32、无偏拒绝采样与洗牌／技能／AI 三路流隔离，Commit `becb5bd`。
  - Step 06 实现实体牌唯一 ID、虚拟牌 `0..N` 底牌派生、七大区域与唯一移牌入口 `MoveCards`，Commit `6496784`。
  - Step 07 实现洗牌、测试态指定牌序、开局发牌、摸牌与弃牌，Commit `25f5bb5`。
  - Step 08 实现跨牌堆末尾回收、五区隔离与 10 万次移牌守恒压测（热路径 UObject 增量 0），Commit `fb58ac6`。
- [x] ~~第二阶段「对局状态、回合阶段与嵌套事件栈」（Step 09～11）~~
  - Step 09 加载英雄定义并初始化双座位对局，Commit `3edcaa2`。
  - Step 10 实现座次轮转、六阶段状态机、越权零副作用拒绝与回合末清理，Commit `b1ea8b8`。
  - Step 11 实现意图取消零消耗、嵌套事件栈恰好恢复一次、`DrawExhausted` / `DrawRoundLimit` 平局与 `BudgetExceeded` 异常，Commit `142313b`。
- [x] ~~第三阶段「基础逐牌结算」（Step 12～15）~~
  - Step 12 实现目标校验、座次距离与基础攻防闭环，Commit `1071e39`。
  - Step 13 实现回复上限、伤害修正流水线、濒死求救与死亡终局，Commit `67317b0`。
  - Step 14 实现摸弃转移效果、结算区底牌被取走后防误弃、多目标逐一响应与抵消，Commit `cdbfa44`。
  - Step 15 实现判定翻牌（含 `NoJudgmentCard`）、延时牌、纯属性装备子槽替换与基础牌核销，Commit `a4cb8af`。
- [x] ~~第四阶段「万分比概率引擎与统计契约」（Step 16～18）~~
  - Step 16 实现 `0..10000` 万分比阈值、`u < k` 判定、0 与 10000 不消耗随机流及测试态强制结果，Commit `5d0aadc`。
  - Step 17 实现槽位无关 `int64` 定点修正流水线（加算 `Σr`、仅一次远离零舍入、取高／取低／覆盖）与多来源独立判定，Commit `71b4cc5`。
  - Step 18 实现七级概率漏斗、三组各 10 万次 `5σ` 统计回归与同种子复跑零差异，Commit `bc58830`。

## 2026-12-21 · 第六阶段折叠（Step 23～27）

> 折叠前的完整实施细项与单步验收标准见提交 `d18f28d` 中的 `.claude/Plan.md`；各步审核证据见 [`CRDocs/archive/INDEX.md`](../CRDocs/archive/INDEX.md)。

- [x] ~~第六阶段「主印、辅印联动、本地持久化与 V2 养成经济」（Step 23～27）~~
  - Step 23 实现主辅印定义加载、品质等级表与四类修正八元组模型，2026-12-17 第 2 轮 L2 通过，Commit `a01aa19`。
  - Step 24 实现印槽装卸隔离、互斥与适用校验、同名策略及孤儿辅印 `Inactive: TargetSkillMissing`，2026-12-17 第 2 轮 L2 通过（121/121），Commit `96999cb`。
  - Step 25 验证英雄＋主印＋辅印跨来源四象限联动与等价辅槽交换零差异，2026-12-17 第 3 轮 L2 通过（130/130），Commit `9483ed2`。
  - Step 26 收口 V1 SQLiteCore 十表、备份恢复与全量配装回归，2026-12-20 第 6 轮 L2 通过（140/140），Commit `40f2876`。
  - Step 27 完成单将双模式配装、V1→V2 分版本迁移、隔离夹具经济／商店／调试服务与 `BattleId` 幂等结算，2026-12-21 第 6 轮 L2 通过（143/143），Commit `5395e9c`。

## 2026-12-29 · 第七阶段已验收步骤与 M6 阶段工作快照

以下为折叠前原文；第七阶段和 M6 均未整体完成。M6 第 1～2 批仅为阶段复核放行，并非 M6 最终验收。

- [x] ~~**Step 28｜扩展 `HeroKillCore` 至 2～7 人双阵营全链路、多人响应/距离/默认目标改造与注册限次封锁拆分（`HK-CORE-004` 调整｜Review Tier: `L2`）**~~（2026-12-21 第 2 轮 L2 独立复审 `APPROVED`，145/145 通过，`S28-R1-01`～`06` 全部核销，无 P0/P1/P2 阻断项；详见 [CRDocs STATUS](../CRDocs/STATUS.md) 与 [REVIEW](../CRDocs/REVIEW.md)）
  - **涉及路径**：`Source/HeroKillCore/Public/Battle/`、`Source/HeroKillCore/Private/Battle/`、`Source/HeroKillCore/Private/Turns/`、`Source/HeroKillCore/Private/Effects/`、`Source/HeroKillCore/Private/Events/`、`Source/HeroKillCore/Private/Skills/`、`Source/HeroKillCore/Private/Seals/`、`Source/HeroKillData/Private/Storage/HeroKillLoadoutValidator.cpp`、`Source/HeroKillTests/`。
  - **详细实施内容**：
    1. **非穷举全仓双席清扫与动态 2～7 人环形语义**：升级 `FHeroKillBattle` 支持 `2..7` 座位、我/敌双公开阵营皆有人、正式局全场 `HeroId` 禁重、任意指定先手 `FirstActiveSeat`、逆时针跳过死者轮转与真实“全体存活各完一回合计 1 轮”（默认 `MaxRounds = 100`，JSON 可配）；同步清扫全仓双席/模 2/固定距离 1/`1 - Seat` 默认目标假设（涵盖开局与 `EquippedSeals`、轮转、挂起响应席 `EventStack:427`、技能注册与排序 `SkillRegistry:30,109,254,391`、`SealRuntime:37`、`SkillEffects:287`、锦囊目标与多层抵消 `TrickPlay:81,162-164`、装备跨环距离 `EquipmentPlay:237-255`、濒死起点与求药 `DamagePlay:201,308,366,388`、实体与转化默认目标 `CardPlayDispatcher:195` / `VirtualCardConvert:603` 及胜负诊断 `EventStack:318-325,878-897`），保留双座位演示兼容构造。
    2. **多人胜负、求药与全局中断契约**：实现存活环形最短路径基础距离（叠加武器/坐骑/光环，他人间下限 `1`）；真人席阵亡立即判我方失败并中止一切剩余效果（含死亡专属移牌，B83/C6），否则任一阵营全灭判另一方胜；濒死求药自回合归属者起逆时针跳过敌方（预留吕雉鸩杀破例钩子，落实 `B81` 整轮有回复仍 `≤ 0` 重开新一轮）；落实**修订版 B76（攻击/多目标发起者中途阵亡即停，预留单技能豁免标志）**、`B132` 回合归属者中途非终局死亡收尾、跳整回合与过点到期时钟。三态语义与 B65/B71 的完整交互在 28B 联验。
    3. **拆分技能注册、限次与封锁**　将 HeroKillSkillRegistry.cpp 中对应职责按生命周期分离，避免向事件栈叠加座次逻辑。复验 Step 27 单将预览、正式禁重和独立辅印激活。
  - **单步验收标准**：`HeroKill.S28.*` 必过**七人局（座位 `0..6`）座位 `6` 发起、座位 `2` 响应贯通用例**（技能注册、锦囊目标、挂起恢复、跨环基础距离 3 叠加装备光环、求药自座位 `6` 起算）、实体/转化默认目标与非法座位（`-1`/`7`）零副作用拒绝、非零先手、末席排序、`B132`、`B81` 二轮求药、真人即死终局、修订版 B76 及预览兼容断言；`S01～S27` 全绿。

- [x] ~~**Step 28A｜栈顶帧统一恢复、嵌套判定与六阶段挂起（HK-CORE-004｜Review Tier: `L2`）**~~（2026-12-21 用户裁定验收通过，跳过第 6 轮独立复审，Commit: `d18f28d`）
  - **涉及路径**　HeroKillCore 的 Battle、Events、Effects、Turns、Skills 及 HeroKillTests。先从 HeroKillEventStack.cpp 分离请求预检和按帧恢复路由至独立编译单元，栈保留压弹与预算。拆出攻防命中与目标转移、受伤濒死与摸弃联动。
  - **实施约束**　28A、28B 只用最小隔离夹具，禁止正式英雄 ID 硬编码、动态键值状态包、堆分配多态脚本节点和每帧整局复制。热路径零 UObject 分配。详见[判定与窗口契约](../PlanDocs/HK-CORE-004/PROPOSAL.md#L27)。
  - **详细实施内容**
    1. 由栈顶 `FrameKind + EventId + ResumeCursor` 恢复轻量纯 C++ 值类型续体。保存父子事件号、下一游标、支付与询问进度，子结果只消费一次。外层请求恢复签发新序号，逻辑窗口已用次数不重置。移除全局标志猜测父流程。
    2. 覆盖攻击目标序列与转移链、实伤前整笔转移、濒死求药前窗口和多轮打断、锦囊逐目标多层无懈、决斗轮询、借刀内嵌攻击、五谷亮牌池与选牌暂存。接管重叠两刀保留两个目标项；转移或接管后按新目标重新求值防御、强命与豹头／精准标记（B222/B273），不得继承旧结果。
    3. 六阶段保存窗口位置。逐张判定延时牌，摸牌替代与修正、弃牌后换牌、结束摸牌或选人均可挂起。跳整回合仍结到期时钟。延时绑定记录生效牌名，统一禁重、后放先判，生效时暂驻所属事件结算区，救回后取牌窗口结束再留置、传递或弃置，已被取得不再移动。
    4. 延时先处理无懈链，再依次处理翻前取消、翻牌入结算区、逐人改判、按实际判定者有效花色求值与最终牌去向。区分延时留置、技能来源本回合封锁、防具仅本次禁重判。无牌可判不改判、不算失败，传递型尝试传递。改判旧牌立即弃置，最终牌可按规则取得。
  - **单步验收标准**　`HeroKill.S28A.*` 逐项验收以下场景，并保留七人贯通回归。
    - 重叠两刀、反击结束恢复原伤害窗口再补刀、整笔转伤、借刀内嵌攻击、决斗交替双响应和多层无懈。父目标只推进一次，底牌费用只结一次，旧请求拒绝，跨挂起预算累计。B76 来源死停后续目标，B289 仅在未终局时允许特例，终局始终优先。
    - 在防御中挂起判定，分别走取消后继续交闪、改判后恢复原攻防帧、无牌可判禁止改判。验同一防御机会禁重判、下一机会可判。另验延时取消原位留置、雷伤挂起救回后取得致伤牌且不误弃、传递无接收者停手。
    - 判定逐牌、摸牌替代、弃牌后、结束选人分别挂起恢复，核对不重复摸弃、不跳过下一张延时牌、跳回合仍到期。此步只验流程与恢复点，输入用隔离夹具，28B 再用统一响应复跑。

- [x] ~~**Step 28B｜支付预检、统一响应、触发时序与观察者视图（HK-CORE-004｜Review Tier: `L2`）**~~（2026-12-21 第 9 轮 L2 独立复审 `APPROVED`，独立全量 174/174 通过，`S28B-R1-01`～`08` 全部 `RESOLVED`，无 P0/P1/P2 阻断项；详见 [CRDocs 归档](../CRDocs/archive/2026-12-21_Step28B_第7至9轮整改与终审通过审核/INDEX.md)）
  - **涉及路径**　HeroKillCore 的 Events、Decks、Effects、Skills、Seals 与 HeroKillTests。扩展预检单元，观察者视图独立编译，完成转化与有效花色光环、主动交互职责拆分。原始牌面不变，按持有者计算有效花色。
  - **详细实施内容**
    1. **支付前只读预检（B93、B116、B437）。** 按规则检查手牌、装备区、归属、去重和来源限制。用临时视图排除拟移走的手牌与装备，再核对剩余装备能力、距离、攻击范围、目标数与已用次数。锁定本次许可后才能提交。已出杀后移除唯一虎符不得借原无限次数再杀，弃武器或进攻马后目标超距则拒绝，博浪锤不得弃自身。失败不移牌、不消费次数、费用或随机数，原请求可重试。合法支付后才因子事件失效的目标按规则跳过，默认不退款。
    2. **统一响应。** 保留 `BattleId / RequestSeq / ResponderSeat / Kind`。动作携带来源实例、使用方式、有序 `0..N` 底牌、另列费用和合法目标。旧单牌适配成一张底牌，拒绝双重声明。Core 按当前窗口重验并推导视为牌和花色，客户端不能自报合法结果。覆盖原生单牌、防具零底牌判定、手牌杀闪互转、装备区红牌转化、任意手牌作决斗杀及芦叶枪双手牌。零底牌须有合法来源，不等同放弃。濒死区分求药前诀别、轮到本人时谪仙、普通救援和轮到吕雉时对射程内他人的鸩杀。后者可对敌，仅收原生实体药，拒绝回春转化，立即打断求药和谪仙并保留原伤害来源。
    3. **整批移牌。** 唯一入口在批次原子提交后按持有者输出批次号、原因及手牌数由正变零的事实，失败批次不触发。先锁定杀入结算区瞬间狼牙棒的 1～3 个目标，再派发空手事件。强运按批次摸 2，无固定次数上限，受事件预算保护。正常弃牌阶段弃空、死亡清区、睿德换牌和疏财送空排除。连续两闪分属独立请求，第一闪清空手牌摸到的新牌可用于第二闪。验证驭人、图强、蝶魂关联移牌不重复派发。
    4. **选择与取消。** 特殊顺序优先，否则从回合归属者起逆时针逐人处理，强制先按稳定优先级执行。同人同级可选技由持有者选序，不看槽位。单项放弃继续下一项；进入支付选牌后取消，关闭本人本次机会所有剩余可选项，不影响他人、强制项或新机会（B65、B68、B71、B72）。请求向界面提供两种操作的不同后果。
    5. **观察者视图。** 暗拼点双方各自封存后同时揭示，盲选只传不透明令牌，五谷只公开亮牌池，攻心牌在猜测期间暂存结算区，舍身摸牌直接分配给合法存活目标、不先进入发动者手牌。逐观察者检查请求、可见结果与战报，禁止通过候选、日志或旧令牌还原他人暗牌。
  - **单步验收标准**　`HeroKill.S28B.*` 将旧 `EntityCardId` 适配为单底牌，保留 S12～S25 预检失败零变更和可重试语义，不删改或放宽旧断言。复跑 28A 窗口，验支付后失距与失去虎符、装备禁弃自身、零／单／多底牌、重复底牌、濒死专属动作、批次空手与排除原因、换槽后自选顺序及取消边界。暗拼点、五谷、攻心、舍身逐观察者验证，非法提交零副作用、全程牌区守恒。区分原生／奸雄仿用／转化、攻击杀／响应杀、伤害／体力流失／支付体力，覆盖 B367、B388、B414、B426。累计复核原 Step 28 全部验收项。


- [x] ~~**Step M0｜前置基线恢复短门禁（`HK-CORE-007`｜Review Tier: `L1`｜估 0.5～1 人日，不计入 M1）**~~（2026-12-23 第 2 轮 L1 独立复审 `APPROVED`，174/174 全绿，`M0-R1-01` 已 `RESOLVED`，`BuildPanelServer.py` `drain_bounded_body` 修复通过 50/50 + 20/20 压测，`StaticGuard` 0 错 0 警；详见 [CRDocs 归档](../CRDocs/archive/2026-12-23_StepM0_HK-CORE-007前置基线恢复与采纳归档/INDEX.md)）
  - **实施内容**　归档并移出 R1 选型原型 `HeroKillArchitectureEvalTest.cpp`（3 项），重新编译测试目标；复验本机回环 `HeroKill.S19B.Tools.BuildPanelLocalHostGuard`（保留原四项 Host 断言 `200/200/403/403`，如需修 `Tools/Scripts/BuildPanelServer.py` 走独立 L1 CRDocs）。
  - **单步验收**　逐名核对报告精确发现并全部通过 **174/174**（0 失败、0 漏跑、0 警告，含 `BuildPanelLocalHostGuard` 与 `S19B.Fuzz.RandomActionsInvariant`，3 项原型不再发现），`StaticGuard` 0 错 0 警，`git diff --check` 无错；获批后方可开启 M1 计时。

- [x] ~~**Step M1｜1 周最小骨架试点（`HK-CORE-007`｜Review Tier: `L2`｜硬上限 5～8 有效人日）**~~（2026-12-23 第 4 轮 L2 独立复审 `APPROVED`，独立全量 182/182 + 独立探针 10/10 全绿，`M1-R1-01`～`07` 全部 `RESOLVED`，`StaticGuard` 0 错 0 警，`Kernel/` 8 文件最长 791 行，HitB437 avg 0.0372 ms / maxDepth 5 / peakBudget 8/256 / UObject 增量 0；累计约 2.0～2.5 有效人日，详见 [CRDocs 归档](../CRDocs/archive/2026-12-23_StepM1_第2至4轮整改与终审通过审核/INDEX.md)）
  - **详细规格**　[KERNEL_DESIGN.md 第 5 节](../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md#5-m0-前置基线复验与-m1-1-周58-人日最小骨架试点规格响应-007-r2-020305)。
  - **实施内容**　参考 `123` 父子事件栈、请求挂起与生命链，在独立 `Kernel/` 以原生 C++ 与真实底座原语建成唯一推进循环、强类型帧池、四段式最小原子窗、带身份唯一请求、256 根预算写入前预留与脚本化测试工具；受限最小隔离定义仅 `#if WITH_DEV_AUTOMATION_TESTS` 显式许可，普通 `TryStart` 拒绝测试保留号；不改旧战斗与 174 项旧测试。
  - **单步验收**　`HeroKill.KernelPilot.KP01.*`～`KP08.*` 全部通过（通用路径 B437 + 移除第三方与 1 牌补 0 对照、先问后掷与无偏拒绝采样、整批原子空手、席优先与取消、双向令牌交叉与暗牌零泄密、非零席 B81 二轮救援与 B83 终局及 `ExitClean/AbortClean` 分离、256 预留恰足/缺一与无进度 `Faulted`、稳定字段轨迹与等价换槽）；已确认量化性能阈值：可比场景 `<= 1.25x` 基线或 `< 5 ms`，KP-01 `< 5 ms`、帧深 `<= 16`、预算峰值 `<= 64/256`、热路径零 `UObject`、单文件 `< 800` 行；174 原用例 + 试点全具名项 0 失败 0 漏跑。独立 L2 达标并重估 M2～M6 后请用户 **Go/No-Go**（不达标即冻结试点退回最新获批 M0 基线评估路线 A/28C）。

- [x] ~~**Step M2｜13 族目录、强类型模型、监听注册、中立能力查询与 05 骨架（`HK-CORE-007`｜Review Tier: `L2`｜估 10～16 人日）**~~（2026-12-23 第 3 轮 L2 独立复审 `APPROVED`，独立全量 265/265 全绿，`M2-R1-01`～`08` 全部 `RESOLVED`，`StaticGuard` 0 错 0 警，`Kernel/` 21 文件最长 792 行，`HeroKillBattle.h` 与 174 旧测试零改动，跨阶段边界登记 `DEFERRED.md` `M2-D01`～`05`；详见 [CRDocs 归档](../CRDocs/archive/2026-12-23_StepM2_第1至3轮整改与终审通过审核/INDEX.md)）
  - **承接 006 验收**　`28C-01`（10 行）、`28C-02`（12 行）、`28C-03`（13 行）、`28C-04`（14 行）全量核销 + `28C-05`（28 行）受控骨架与 `05.26`（含规则/牌/技能/辅印 JSON 拒绝测试号；`05.16/18` 改以新内核跨类型帧验结构，`05.22/23` 随帧类型补验，Shipping 注入剔除如环境不足记 CRDocs 由 Step 39 核销）。
  - **实施内容**　建立 164 项唯一归属与写点目录、独立 `(SourceInstanceId, SourceGeneration)` 注册表、B68 排序与 B65/B71/B72 取消；按 `N1` 抽离 `DoesSkillConsumeNumericParamForCards` 为带卡牌与技能定义上下文的中立只读能力查询供旧执行器/Data 单将校验/新内核三方共用（不触碰 `HeroKillBattle.h`）。
  - **渐进迁入回归**　立即迁入台账标明 `M2` 首次完整核销的既有测试（`S11`、`S19.Queue/Registry`、`S19A` 帧/预算/门禁、`S19B.Skill`、`S21` 末项约束、`S26/S27` 配装开局一致性），跨阶段攻防/濒死/无懈断言标明延至 M4/M5 首次完整验收。

- [x] ~~**Step M3｜回合六阶段、唯一移牌写点与支付前只读预检（`HK-CORE-007`｜Review Tier: `L2`｜估 10～18 人日）**~~（2026-12-23 第 5 轮 L2 独立复审 `APPROVED`，独立全量 295/295 + 独立探针 3/3 全绿，`M3-R1-01`～`05` 全部 `RESOLVED`，核销 `M2-D01` 与 `28C-06/07` 22 行及 11 项迁入测试，`StaticGuard` 0 错 0 警，`Kernel/` 32 文件最长 792 行，`HeroKillBattle.h` 与 174 旧测试零改动；详见 [CRDocs 归档](../CRDocs/archive/2026-12-23_StepM3_第3至5轮整改与终审通过审核/INDEX.md)）
  - **承接 006 验收**　`28C-06`（11 行）、`28C-07`（11 行）全量核销。
  - **实施内容**　参考 `123` `movecard/gameflow` 骨架落实 2～7 席双阵营环、任意先手、六阶段实进/跳过、B132 过点清理、100 轮限/双空和局、唯一移牌写点整批原子投影与 `0..N` 模拟支付预检、结算区 `EventId` 归属。
  - **渐进迁入回归**　立即迁入台账标明 `M3` 首次完整核销的 `S09.Battle`、`S10`、`S14.Zone/Settlement`、`S28A.Phases`、`S28B.Payment` 等用例，保持既有全回归绿灯。

- [x] ~~**Step M4｜攻防转移、伤害濒死、四步判定与锦囊全链（`HK-CORE-007`｜Review Tier: `L2`｜估 16～28 人日）**~~（2026-12-24 第 9 轮 L2 独立复审 `APPROVED`，独立全量 365/365 + 紧预算探针 1/1 全绿，`M4-R1-01`～`09` 全部 `RESOLVED`，核销 `M2-D02`、`28C-08/09/10` 36 行矩阵及 53 项迁入测试，`StaticGuard` 0 错 0 警，`Kernel/` 45 文件全部 `< 1000` 行，`HeroKillBattle.h` 与 174 旧测试零改动；详见 [CRDocs 归档](../CRDocs/archive/2026-12-24_StepM4_第7至9轮整改与终审通过审核/INDEX.md)）
  - **承接 006 验收**　`28C-08`（12 行）、`28C-09`（12 行）全量核销 + `28C-10`（12 行）判定/无懈/锦囊主体 + 复验 `05.16/18/22/23` 真实业务帧。
  - **实施内容**　按 `123` `usecard/hp/death/judge` 迁移表实现攻防命中与目标转移链（B222/B273、B76/B289 及 `N2` 非终局底牌合法收尾）、伤害/流失/支付三态、非零席 B81 多轮求药、B83 终局截断、延时无懈链、四步判定（无牌不改判不算失败、有效花色求值、取牌后不误弃）、多层无懈/群攻/决斗/借刀/五谷池。
  - **渐进迁入回归**　首次完整核销涉及真实攻防/生命/判定/无懈的全部 `S12～S15`、`S19A` 生命判定、`S19B.Dispatcher`、`S20/S21` 跨阶段项、`S22` 14 项、`S28` 与 `S28A/B` 攻防生命判定锦囊用例。

#### ~~HK-CORE-008｜M5 前独立整改（L2，第一段与第二段均已独立终审 `APPROVED` 并完整归档）~~

第一段（`6edabc0`，390/390）已归档至[第一段归档](../CRDocs/archive/2026-12-25_HK-CORE-008_第一段A1至A5与B5第1至2轮整改与终审通过审核/INDEX.md)；第二段（`9000a89`，第 5 轮独立 L2 `APPROVED`，405/405 + 副本 264 策略断言与 25 组对照全绿，统一决策提交策略门禁覆盖全部 23 类请求）已完整归档至[第二段第 3～5 轮归档](../CRDocs/archive/2026-12-25_HK-CORE-008_第二段第3至5轮整改与终审通过审核/INDEX.md)。[具名基线](../CRDocs/HK-CORE-008-Baseline.md)。

- [x] ~~**Step M5｜多来源技能/主辅印联动、观察者零泄密与概率统计（`HK-CORE-007`｜Review Tier: `L2`｜估 10～20 人日）**~~（2026-12-26 第 9 轮独立 L2 复评 APPROVED，提交定位 `git log -1 --format=%h -- CRDocs/archive/2026-12-26_StepM5_第7至9轮整改与单机口径独立复审通过审核/INDEX.md`）
  - [第 7～9 轮完整归档](../CRDocs/archive/2026-12-26_StepM5_第7至9轮整改与单机口径独立复审通过审核/INDEX.md) · [009 验收细目](../PlanDocs/HK-CORE-009/PROPOSAL.md#L40) · [010 复评](../CRDocs/archive/2026-12-26_StepM5_第7至9轮整改与单机口径独立复审通过审核/REVIEW.md)。核销 28C-10 特殊交互、28C-11 十二行本步范围、五窗配装、攻防四组合与死亡、观察者视图、概率统计及 D04 运行期。主工程 483/483，含 174 原名与旧入口 Fuzz。
  - [延期](../CRDocs/DEFERRED.md) 保留 03 目标作用域和 10 强制标记两项 P2，均未修复。30F 复核群攻印，31E 复验奸雄，32D、32I 正式复验攻心和舍身。保留旧核对照至 M6 切流，后续按 010 与 Rules 第九条验证合法玩法及真实恢复路径。


### M6 步骤 0 与第 1～2 批原执行清单

  - [ ] **步骤 0｜开工前置与归档（修改第 1 行源码前必完）**
    - 确认收到用户针对第 6 轮的明确开工指令。
    - 按 `CRDocs/README.md` 3 轮滚动规则，将活动区**第 3 轮**完整归档至 `CRDocs/archive/` 并更新 `CRDocs/archive/INDEX.md`（确保活动区只保留第 4、5、6 轮）。
    - 在 `CRDocs/STATUS.md` 与 `CRDocs/IMPLEMENTATION.md` 登记：本机开工确认时间、依据定稿 `PlanDocs/HK-CORE-011/PROPOSAL.md`、基线 `21ded6f`、现状工作树清单与停工复盘记录（不回滚任何已有改动）。

  - [ ] **第 1 批｜前置拆分 + 故障、回合与终局（13 项：`30, 40, 53, 54, 56, 58, 59, 61, 62, 63, 144, 145, 148`｜估 8～13h）**
    - **1A 前置职责迁出（必先完成并验收，才准动 1B）**：
      - 将 `Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h`（792 行，L321 起）的 `TestOnly_GetFrameStackSnapshot`、`TestOnly_HasPendingChildResult` 等测试内联实现迁入 `Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp`（295 行），头文件仅留声明（维持 `#if WITH_DEV_AUTOMATION_TESTS`）。
      - 将 `Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp`（797 行，L58 起）的诊断输入重置/追加、事实计数等只读查询与诊断职责迁入 `Source/HeroKillCore/Private/Kernel/HKBattleFlowDiagnostics.cpp`（327 行），保留提交、推进与 `SealFault` 写点。
      - 验证迁移前后定向回归一致、`BuildEditor.bat` 0 错、`StaticGuard.bat` 0 错 0 警、全部 `Kernel/` 文件 `< 800` 行。
    - **1B 四项明确缺口治本修复与回归**：
      - **原例 56（应答续体 + 重洗补摸三层断点）**：
        1. 应答提交：真实防御请求先交错牌保号零变，再用原号合法放弃；在 `HKBattleFlowKernel.cpp:765` `SubmitDecision` 处理成功、追加输入并发布 `C14` 后、续体推进处用一次性受限注入触发失败；核提交返回 `false`、受理记录恰 1 次、已提交状态保留、原请求关闭、`Faulted` 且无规则胜负、原号再答与推进均拒。
        2. 重洗补摸（**三层必修断点**）：① `HKBattleFlowWindows.cpp:314` `PreviewDrawNeedsWindow` 在拷贝 `PreviewZones` 后屏蔽一次性 `bTestFailAfterRecycle`（保留真实标志，防止预览副本提前吞掉故障导致真牌堆零写入）；② `HKCardMoveWritePoint.cpp:569` `CommitDraw` 失败返回前将 `RawDraw.bStateMutated` 透传至 `FHKCardMoveWriteResult`；③ `HKBattleFlowCardIO.cpp:209` `CommitDrawCards` 释放未用预留，遇 `!bSuccess && bStateMutated` 统一调用 `SealFault`；④ **横查全内核全部 10 处 `CommitDrawCards` 调用方**（`HKBattleFlowTurns.cpp:270`、`HKBattleFlowCombatProb.cpp:301/502`、`HKBattleFlowKernel.cpp:585`、`HKJudgmentFlow.cpp:654`、`HKLoadoutFlow.cpp:686`、`HKSpecialInteractionFlow.cpp:603`、`HKTrickFlow.cpp:662`、`HKTrickResolve.cpp:305`、`HKWindowListenerExecution.cpp:110`），确保封口后立即返回故障、禁续访旧上下文/发窗/推进。重点实测正常摸牌与概率摸牌，对照写前失败零损可重试、正常回收与合法空堆。
      - **原例 59（部分提交封口入原名）**：参照独立探针 `HeroKill_L2_20261229_083300/.../HeroKillS19ARegressionTest.cpp:473`，仅布场时直移无绑定实体 2，再经合法入口放实体 1（`CARD_DEMO_DELAY_SKIP` 乐思），实录实际牌顶 ID，后入先判核 1 与翻牌已弃、2 原位、`InvalidFrameState` 封口、守恒与禁推进。
      - **原例 61（挂起期放合法延时）**：另备合法乐思（旧实体 5 是桃），防御挂起时试放被 `HKDelayedFlow.cpp:42` 拒且全状态零变，原号交闪解除后同牌同目标成功放置，保留原用药正反例。
      - **原例 144（末敌三区终局冻结）**：三席末敌先装备、前席合法放延时，另一友席致死并全员放弃救援；核 `HKDyingDeathFlow.cpp:501` 与 `HKBattleFlowKernel.cpp:318` 判 `AllyWin`、三区实体与绑定原位冻结、`G07/G08` 各 1 次、终局中断后无窗 `L09`、`L10/L11` 均为 0、死亡专属与伤后全停；另局非终局对照专属先行与 `L11` 一次，保留真人阵亡优先。
    - **1C 同批 9 项待核原例逐例反查**：`30, 40, 53, 54, 58, 62, 63, 145, 148`（逐项按 `CRDocs/M6_R5_FOLLOWUP.md` 第一批条件与 `21ded6f` 核实，已有补映射，漏项补测）。
    - **1D 锁定设计与登记差异**：锁定原例 69 旧驱动与观察量字段设计（**本批不改 69 实现**）；登记 `56 延时补摸` 与 `59 五种旧参数` 差异留待第 2 批一并交用户裁决。
    - **【第 1 批收口门禁与停点】**：`BuildEditor.bat` 0 错 + 本批定向全绿 + `StaticGuard.bat` 0 错 0 警 + 全 `Kernel/` `< 800` 行 + `git diff --check` 0 错 + 更新 `CRDocs/IMPLEMENTATION.md` → **立即停下向用户汇报**。

  - [ ] **第 2 批｜来源、意图、判定与兼容裁决（16 项：`70, 72, 75, 77, 78, 79, 85, 86, 91, 93, 94, 95, 146, 147, 149, 152`｜估 12～20h）**
    - **2A 先验兼容敏感项的“可先验部分”（禁止擅自改未批规则）**：
      - **72**：先验阶段/缺费拒绝、合法付一摸二、先计次、日志与超限拒绝；登记主动技设置/取消/重设/提交意图差异并横查 `68, 75, 86, 94, 95, 123, 124, 168, 169, 171, 172`。
      - **93**：先验同实例、撤一保留、独立双触发与等级覆盖；登记临时状态贡献者 `+2000bp`（`3000→5000→3000`，计次 `1→2`）兼容范围（正式配装严守 `B37～40`）。
      - **152**：先验单来源、异席改判、翻前取消与 B132；登记按 `006 28C-10` 与 `B102/B103` 支持同席双来源 `A→B`（拒重用 A 保号保牌、旧牌弃置子树恢复、异席 A 可用）的受限实现范围（正式变法维持原生专属）。
      - **149**：先验三席多层无懈、各层重开、偶数实得、翻前取消锁、内外判定恢复、雷无接收者留现持有席与下张画地；登记 `OTHER` 黑桃命中摸一差异。
      - **关联预核 124 后段**：预核 `21ded6f` S25 第 516～571 行同名辅印不同等级（`Merge 7500 / Independent 5500`）与 93 机制的差异边界，纳入裁决表（第 4 批再执行完整 124 回归）。
    - **2B 同批其余 12 项逐例反查**：`70, 75, 77, 78, 79, 85, 86, 91, 94, 95, 146, 147`（按 `M6_R5_FOLLOWUP.md` 第二批逐例条件）。
    - **【第 2 批全线硬停点——必须暂停等待用户拍板！】**：跑完本批自检（编译/定向/`StaticGuard`/`Kernel < 800`/`git diff --check`）后，向用户提交两份正式表格并**立即停下**：
      1. **七项兼容裁决表**：`56 延时补摸`、`59 五参数`、`72 主动技意图`、`93 临时状态贡献`、`149 OTHER`、`152 同席双来源`、`124 后段同名辅印`（每项列清原断言、已先验结果、建议兼容范围与需用户选定的结论）；
      2. **工时重估表**：基于第 1～2 批实际用时，分别单列职责拆分、56 封口横查、获批兼容实现、69/Pair、P02 与目录写点、隔离切流重建与复验，更新剩余区间（不重复计费）。
      - 未决项按分支暂停，待用户裁决后再补获批分支或按指令继续第 3 批。


## 2026-12-29 · Step M6 终审收口（Step M0～M6 全部验收通过）

- [x] ~~**Step M6｜全量等价终验、模糊回归切流与拆旧（`HK-CORE-007` + `HK-CORE-011` 定稿｜Review Tier: `L2`）**~~（2026-12-29 第 6 轮独立 L2 终审 **`APPROVED`**，提交定位 `git log -1 --format=%h -- CRDocs/archive/2026-12-29_StepM6_第4至6轮整改切流与终审通过审核/INDEX.md`）
  - **归档与核销**：[Step M6 第 4～6 轮终审归档](../CRDocs/archive/2026-12-29_StepM6_第4至6轮整改切流与终审通过审核/INDEX.md) · [终审记录](../CRDocs/archive/2026-12-29_StepM6_第4至6轮整改切流与终审通过审核/REVIEW.md) · [HK-CORE-011 定稿](../PlanDocs/HK-CORE-011/PROPOSAL.md)。`M6-R1-01 / 02 / 03 / 04 / 06` 全部核销为 `RESOLVED`（`M6-R1-05` 与 `M2-D04` 维持 `RESOLVED`）；2026-12-26 首次主树拆旧历史时序缺证事实如实独立保留不追认。
  - **全量等价与切流结果**：累计完成第 1～8 批全部验收——174 原名（47 正文一致 + 46 原等价 + 5 批准变化 + 76/76 逐项补证与用户批准 `1A～7A`）、原例 `69` 原 PCG 流号 199 驱动与 12 类业务帧全层只读快照、隔离 Pair 逐种子对账（`OriginalFuzzDiff` 30/30、`SeededTurns` 30/30、`ExtendedActions` 12/12 零未解释差异）、`HKAtomicCatalog.cpp` 全部 164 项对齐 58 个统一内核真实生产符号、`P02` 放弃/取消/`ConditionSkipped` 漏斗与正式 `SettleAndRecordBattleOutcome` 冷读、`S10/S11`、`Q01～05`、重开隔离（`B7-R1-01`）、真实 `M02` 防重（`B7-R1-03`）、`06.02`/`05.28`/`07.10` 同局闭环及 159 行矩阵/原 30 行/05-A～F；冻结同版 `297` 份文件（SHA-256 `16794eb4...`）先在隔离副本完成 `8.3` 先验 `516/516` 全绿，再于 `8.4` 同副本彻底移除 64 个旧战斗文件 + 3 份 Pair 探针并还原 `HeroKillTests.Build.cs`（拆后双树 297 文件 100% 字节一致），`8.5` 及独立 L2 复跑双树均 **`508/508` 全绿**（483 基线 0 缺失 + 25 项增量，含 `S19B.Fuzz`、10 万次移牌守恒、3500bp 10 万次 5σ `35153`、`M6.Bench`、`KP08` 与热路径零 `UObject`），`StaticGuard` `286` 文件 `ERROR 0 / WARN 0`，`Kernel/` 全 77 文件严格 `< 800` 行（最长 `HKBattleFlowKernel.h` `798` 行）。
  - **第 3～8 批原清单留档**：第 3 批（14 项：`36, 66～68, 97～102, 104, 105, 107, 110` + `106` 随组复验）、第 4 批（14 项：`115, 116, 118～124, 128～131, 142` 含 `7A`）、第 5 批（18 项：`150, 151, 153～156, 158, 160, 162～169, 171, 172`）、第 6 批（原例 `69` + 固定策略 `SeededTurns` 逐种子对账与 `ExtendedActions` 扩展动作池）、第 7 批（7A 生产写点与 164 目录符号对齐 + 7B 159 行矩阵/06.02/05.28/07.10/M1～M3 同局 + `B7-R1-01/02/03` 短补漏）、第 8 批（`8.1～8.5` 同版切流门禁、同副本拆旧与双树五项门禁复验）均已闭环。

## 2027-01-01 · HK-CORE-012 折叠归档（Step 29A 准入前战斗内核有限整改，已于 2026-12-31 验收通过）

> 折叠前原文（原 .claude/Plan.md 第 65～167 行），已于 375bc37 独立提交核销 R01～R04 并解冻 Step 29A。

- [x] ~~**HK-CORE-012｜Step 29A 准入前战斗内核有限整改（第 3 轮定稿｜L2｜不新增正式验收点）**~~（2026-12-31 验收通过，见第 4 步独立提交）
  - **权威依据与底账**：[HK-CORE-012 第 3 轮定稿](../PlanDocs/HK-CORE-012/PROPOSAL.md) · [独立终审与提示 N1～N5](../PlanDocs/HK-CORE-012/REVIEW.md) · [已采纳决定](../PlanDocs/DECISIONS.md#hk-core-012) · [原体检记录](../docs/BattleKernelM1M6Audit.md) · [006 执行契约](../PlanDocs/HK-CORE-006/GUIDE.md) · [010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md) · [项目规则第 9 条](Rules.md#L68) · [延期清单](../CRDocs/DEFERRED.md)。
  - **基线与准入边界**：基线 `codex/architecture-eval` 的 `143f868`（508 个既有唯一成功名零回退、M6 历史归档不追改、005 后续 573 行不减）。仅对已成立的玩法 P1（五谷与被动妙计）及四类工程门禁（A 统一异步摸牌 `D04` 与入手顺序 / B 结算区底牌取得与 `M09` 及同类移牌核查 / C 五谷帧内取池嵌套池与群攻拆窗锁威力 / D 逐席私密选项派生令牌 / E 164 项真实归属与 `C06` 边界）+ 并入的 `TryStart` 重开清理做有限整改。降级项（原 P1-04 改判撤销阻断、扩目标、拼点畸形字段、规模测试注释）与正式英雄/牌/印内容不提前塞入本轮。

  #### HK-CORE-012 执行者防跑偏八条铁律（升级优化自 M6 六条铁律，开工前逐条必读，任一条均不可违背）
  1. **严禁跨步/跨段连跑与跳过停点**：严格按下方「步骤 0 → 第 1 步 → 第 2 步（先 2A 再 2B）→ 第 3 步（3A → 3B → 3C → 3D）→ 第 4 步」受控推进。每次会话**只执行用户明确指定的 1 个步骤（或 1 个字母子段）**；跑完本步自检并更新 `CRDocs/IMPLEMENTATION.md` 后**立即停下汇报**，绝不自行连跑下一步、绝不提前触碰 `Step 29A` 及任何正式牌/印/英雄资产。
  2. **严禁顶爆 `Kernel < 800` 行硬红线与机械伪拆分**：一律按 `Tools/Scripts/StaticGuard.py` 编辑器末行号口径（`count('\n') + 1`）核算。当前基线：`HKBattleFlowKernel.h` **799**、`HKStrikeResolve.cpp` **791**、`HKBattleFlowKernel.cpp` **788**、`HKKernelWritePoints.cpp` **781**、`HKDelayedFlow.cpp` **780**、`HKCardMoveWritePoint.cpp` **769**、`HKTrickResolve.cpp` **763**。**第 1 步完成职责迁出并验明余量前，禁止改动任何业务规则**；此后每改完一个 `Kernel/` 文件即复核末行，任一达到 800 行立即停手调整职责；**严禁向 `HKStrikeResolve.cpp`（791）与 `HKKernelWritePoints.cpp`（781）直接追加**；严禁把单个函数截半、严禁新建 `Utils/MiscHelper` 垃圾桶类。
  3. **严禁篡改旧断言、绕路凑测或擅改既定架构**：
     - 保留全部 508 个既有测试名、174 原名、159 编号与有效断言零回退；若发现旧断言与已批准新顺序冲突，**必须先停下举证对照已采纳决定**，严禁顺手改期望迎合实现；
     - 每个新增反例/缺口**必须先留修前失败证据（或等价反证）**再改生产代码，严禁手填修正、伪造替身时点、旁路状态凑测或拿总数全绿抵扣；
     - **严禁新增第 13 种业务帧**（保持现有 11 类业务帧池与原例 69 全层只读快照兼容）；
     - **严禁虚构 `C06` 提供动作、把拼点当提供，或仅改 `HKAtomicCatalog.cpp` 字符串核销 `C06`**；若批准范围内统一核确实缺真实提供通道与双方身份，必须如实标明「未完成」并报告。
  4. **严禁半异步与栈引用悬垂（A 项专项防坑，含 `012-R3-N1`）**：
     - 必须横查并覆盖全内核全部 **11 处 `CommitDrawCards` 调用方**，任何等待挂起期间**严禁引用栈上 `OutResult`**，子树退出后必须按 `(PoolIndex, PoolGeneration)` 重取对象池上下文（旧局、失效帧不得回填）；
     - 必须将 **4 处同步断点**（舍身 `PendingDrawnIds`、监听摸牌 `bActionSucceeded / bSkillApplied / S08` 及 `bCountOnSuccessOnly` 预占、杀之贪 `FinalizeDeferredEffect` 核实际实得张数而非仅验存活、配装 `bLoadoutApplied`）以及无中生有 `CurrentTargetIdx` 游标全数改为回执消费；
     - **执行提示 `012-R3-N1`**：`ExecuteNextAppendedSubEffectInBattle` 除 `Advance()` 根续点（`HKBattleFlowKernel.cpp:563`）外还在 `HKStrikeResolve.cpp:82,103`（791 行）调用，接入 `APPEND_DRAW` 回执时必须走公共推进助手防止撑爆 800 行；`StepWindowFrame`（`HKBattleFlowWindowStep.cpp:20-120`）中监听/配装摸牌的回执消费**必须排在第 110 行 `!SettlingSkill.IsEmpty()` 发布 `S08` 之前**，严禁 `D04` 恢复时提前结清技能。
  5. **严守 4 条已拍板口径与终审避坑提示（`012-R3-N2～N5`）**：
     - **两类暂存无普通 `D05`**：五谷公开亮池绝不发普通 `D04/D05`（仅按条件发 `D06/D07/D08`、`M03/M04/M18` 与 `N12`）；舍身发待分配 `D04`，私密暂存不发 `D05/M11/M12` 或发动者 `OnDraw`，最终交付按实际接收席发 `M11/M12/M06` 与唯一 `S17` 且不补普通 `D05`；
     - **群攻拆窗与防重放（`012-R3-N2`）**：按 `StepDamageFrame` 冻结模式（`HKDamageResolve.cpp:241-322`），`CommitCardMove` 提交时构造必要移动事实与冻结 `C03`（含历史候选与空集）暂存锦囊帧，**严禁提前写入 `PublishedFacts` 或 `DispatchedFactIndices`**（防被 `HKBattleFlowWindows.cpp:362` 防重放误吞）；`HKTrickFlow.cpp:592` 写前联合预留 `1 + 必要移动有窗 + 延后 C03 有窗`（`N05` 独立核算）；实施记录须明确转化/仿用群攻 `C07/C08`（`HKCardMoveWritePoint.cpp:252-261`）归属并核 `11.09`；非群攻 `UseCard` 保持同包且必要移牌（含末手 `M07` 与适用 `M13`）排在 `C03` 前；
     - **五谷池帧栈化兼容（`012-R3-N3`）**：删除全局 `ActiveHarvestPool` 成员，观察视图从栈顶向下取最近仍公开的五谷帧；`GetActiveHarvestPool()`（`HKBattleFlowKernel.h:257`）返回栈顶最近已公开五谷帧的 `HarvestPoolCardIds` 常量引用（无公开池时返回静态空数组引用），兼容 8 处既有测试签名；
     - **D 项派生令牌与越界保护（`012-R3-N4`）**：仅在 `OpenFlowRequest` 分配 `RequestSeq` 后对 `NullifyRespond`/`DirectAssignSelect` 原私密选项写 `(uint64(RequestSeq) << 16) | (OptionIdx + 1)`，删除 `NextPrivateOpaqueToken`；因 `OpenFlowRequest` 现返回 `void`，48 位 / 65535 项越界保护须显式走 `SealFault(EHKFaultCode::InvalidFrameState, ...)` 或改为返回 `bool` 并由调用方检查，禁止静默空请求或截断；不新增私密令牌鉴权。
  6. **严禁机械开窗、越权降级或扩大架构**：B 项 5 处 `CommitCardMove(..., false)` 与 3 处 `RecycleSettlementCardsForEvent(..., false)` 必须**逐项查明原因、事实、恢复点与排除依据**，确认合法后置漏调度才修，严禁一刀切全改 `true`；不以受限监听冒充正式英雄收益，不为假想作弊加鉴权，不引入通用解析框架，不把原 P1-04（改判）、扩目标、拼点夹带字段或规模测试注释扩写成新架构。
  7. **严禁越界收口与连续试错打补丁**：严禁自行将 `CRDocs/STATUS.md` 标为 `APPROVED`；未经用户明确指令禁止 `git commit`、`git reset`、`git checkout` 还原工作树；严禁修改 `PlanDocs/DECISIONS.md` 或回改 M6 历史归档；同一阻断缺陷或同类根因若连续 **2 轮** 被独立审核打回，按 [Rules 第 9 条](Rules.md#L77)立即停工复盘，先确认统一治本方案再编码。
  8. **每步固定 6 步工作闭环（缺一不可）**：
     - ① 在 `CRDocs/IMPLEMENTATION.md` 先锁定本步批准依据、原断言位置、正式输入、真实时点、预期结果、负例与禁止副作用，并记录修前失败或等价反证；
     - ② 动手前核算所有待改及接收文件的 `StaticGuard` 末行号余量（严守 `< 800`）；
     - ③ 执行最小共用治本修改，全部手写注释使用中文（遵守 [Rules 第 6 条](Rules.md#L55)，生产代码注释严禁写审查轮次号）；
     - ④ 补齐正反例：每项拒绝/取消/跳过核手牌与归属、费用、额度、三流、预算、续点及同窗后续；可重试先拒绝再原号重提；锁定后效果前改变条件再恢复；最后额度对照同实例竞争、独立来源、失败与重入；
     - ⑤ 运行本步门禁：`BuildEditor.bat` 0 错 + 定向无头回归（第 4 步跑全量）+ `StaticGuard.bat` 0 错 0 警 + 全 `Kernel/` 编辑器末行严格 `< 800` + `git diff --check` 与 `git diff --cached --check` 0 错；
     - ⑥ 逐项更新 `CRDocs/IMPLEMENTATION.md`（标明「等价 / 已批准变化 / 未完成」、退出码、当次报告路径与末行快照）→ **立即停下汇报，等用户指令**。

  #### HK-CORE-012 轨道执行清单（步骤 0 + 第 1～4 步，逐项勾选）

  - [x] ~~**步骤 0｜新会话开工登记与基线锁定（修改第 1 行源码前必完）**~~（2026-12-30 `APPROVED`，见 [第 1 步归档](../CRDocs/archive/2026-12-30_HK-CORE-012_第1步职责拆分与重开清理审核/INDEX.md)）
    - 核对 `git rev-parse --short HEAD` 为 `143f868`（或用户指定的采纳收口提交）、`git status --short` 洁净无脏构建产物；确认已读取 `.claude/Rules.md`、`SessionBrief.md`、`Plan.md`、`CRDocs/README.md`、`CRDocs/RULES.md`、`CRDocs/STATUS.md`、`CRDocs/DEFERRED.md` 与 `PlanDocs/HK-CORE-012/{PROPOSAL,REVIEW}.md`。
    - 在 `CRDocs/STATUS.md` 开启 `HK-CORE-012` 第 1 轮（`Review Tier: L2`，状态设在途开发/勿写 `APPROVED`），在 `CRDocs/IMPLEMENTATION.md` 写入本轮开工登记、基线提交、依据定稿与待核清单底账（锁定 A～E 批准依据、原断言、正式输入、真实时点、预期、负例与禁止副作用）。

  - [x] ~~**第 1 步｜前置职责拆分（1A）与开局重开清理（1B）**~~（2026-12-30 `APPROVED`，509/509 全绿，见 [第 1 步归档](../CRDocs/archive/2026-12-30_HK-CORE-012_第1步职责拆分与重开清理审核/INDEX.md)）
    - **1A 前置职责迁出与余量核验（必先验收通过，才准动 1B 及后续任何业务）**：
      - `HKBattleFlowKernel.h`（799 → **≤759，先净减 ≥60 行，后续新增接口 ≤20 行，留 ≥40 行余量**）：将主动技快照与游标、桃、判中补摸、回合续点连同重置和待办判断归入 `HKBattleFlowContexts.h`（431 → ≤611，预计 +≤180 行）的根续点值结构；将同生命周期的请求序号与开放请求状态另行归组；迁出内联查询实现至 cpp。
      - `HKCardMoveWritePoint.cpp`（769 → 约 614）：将完整 `CommitDraw`（现 183 行）及摸牌投影迁入同类的摸牌写点实现文件（约 −180 行，为后续移牌重排与 `M09` 预留约 +25 行）。
      - `HKTrickResolve.cpp`（763 → 约 613）：迁出独立的 `HandleTrickDecision`（现 258 行）输入校验与提交（约 −250 行，为后续帧内亮池、分窗与回执预留约 +100 行）。
      - `HKDelayedFlow.cpp`（780 → 约 675）：迁出受限延时布置与测试注入（现 161 行，保留 `#if WITH_DEV_AUTOMATION_TESTS` 隔离，约 −150 行，为补摸与回收恢复预留约 +45 行）。
      - `HKBattleFlowKernel.cpp`（788）：先迁出请求生命周期职责；`HKStrikeResolve.cpp`（791）与 `HKKernelWritePoints.cpp`（781）不直接追加；全部接收文件同受 `< 800` 行红线约束。
      - 迁移前后对照原例 `56`、`69`、重开与嵌套恢复，证明**纯重构行为 100% 等价**。
    - **1B 开局 `TryStart` 重开清理并入**：
      - 在 `HKBattleFlowStartup.cpp:332-461` 所有拒绝检查通过后、安装新局状态前，复用 `ClearAllPendingContinuations()`（`HKBattleFlowKernel.cpp:130-157`），确保彻底清零 `PendingActiveSource`、`bPendingActiveSkillStart`、主动技快照及游标、待消费回执、`LastGroupTurn`、`LastGroupActor` 与开发宏内 `bTestFailAfterDecisionCommit`；区分故障中断与新局初始化，保留新装配与 `bResumingAction`/`bResumingOpportunity` 的 `TGuardValue` 作用域保护。
      - 补正反例：在主动技费用等待（可能尚欠 `S07`）与摸后等待（`S07` 已发可能欠 `S08`）分别触发非法重开与合法重开——非法重开零副作用且原号可继续提交；合法重开拒旧问，且首推进、三流、预算、事实、审计与全新实例 100% 一致（Step 34 正式会话复用留后续复验）。
    - **【第 1 步收口门禁与停点】**：`BuildEditor.bat` 0 错 + 定向回归全绿（含原例 56/69/重开/嵌套）+ `StaticGuard.bat` 0 错 0 警 + 全 `Kernel/` 编辑器末行 `< 800`（`HKBattleFlowKernel.h` 须腾出 ≥60 行余量）+ `git diff --check` & `git diff --cached --check` 0 错 + 更新 `CRDocs/IMPLEMENTATION.md` → **立即停下汇报**。

  - [x] ~~**第 2 步｜A 项：唯一可挂起摸牌请求、回执闭环、顺序修正与两类暂存口径**~~（2026-12-30 `2A` `514/514`、`2B` `518/518` 均 `APPROVED`，见 [2B 归档](../CRDocs/archive/2026-12-30_HK-CORE-012_切片2B其余入口与舍身验收/INDEX.md)）
    - **2A 核心承载与首验（正常摸二 + 无中生有 + 原例 56 故障传播）**（✅ 2026-12-30 复审 `APPROVED`，514/514 全绿，见 [REVIEW.md](../CRDocs/REVIEW.md)）：
      - 采用现有栈顶推进与父帧回执，给每个发起帧或根续点持有独立摸牌值状态（**不增第 13 种业务帧**）；存父事件、池索引与世代、原因、受益席或待分配、请求数及阶段再开窗；统一 `D04` 与普通 `D05` 为 `PerBatch / BusinessBatchId`（对齐 `HKTurnPhaseKernel.cpp:635`），一请求一批号、嵌套另号、恢复不重分，实提交分配 `CommitSeq`。
      - 写前校验及预留所需窗口，先置等待态再发一次 `D04`；正常摸由 `Draw_AfterD03`（`HKBattleFlowTurns.cpp:242-285`）在替代与修正后发起，移除原 `PerPhase` 发布，`Draw_AfterD04` 只续跑同一请求并重读 `PendingDrawModifierDelta`（杜绝双发），额外摸不走正常修正。
      - 恢复后重验资格、数量、牌堆与后窗预算，按最新状态预演（`PreviewDrawNeedsWindow` 同源且不开窗、不耗真随机流、屏蔽测试故障标志）并释放多余预留；区分未发起、失效中止、完成零张、完成有牌、故障五态。
      - 实摸阶段同步调用 `CommitDrawCards → CommitDraw` 仅一次，保存实际实体、有序明细与数量；修正 `HKCardMoveWritePoint.cpp:623-694` 顺序为「真实移牌 → 按张 `M11` → 按席 `M12` → 手牌变化 `M06` → `D05`」；后窗整棵子树结束才交回执，父方一次消费后推进（正常摸实得才标 `bAnyProgressThisRound`；无中 `HKTrickResolve.cpp:292-305` 消费回执后才推进 `CurrentTargetIdx` 一次且不再开无懈）。
      - 死亡中断、终局或封口清未用预留与续点，不重新进根，不重复支付/抽样/耗预算。
      - 复验**原例 56 写后故障**：`D04` 等待恢复后重洗改区且补摸失败，沿 `bStateMutated → SealFault(InternalWriteFailure) → Faulted` 传回帧推进、根循环及本次应答调用，清请求和未消费回执，禁续跑/假成功/回滚重抽；覆盖直接推进、应答续体与三层嵌套，对照写前拒绝零改区与合法双空零张。
      - 首验正反例：正常摸二与无妙计/未抵消无中——`D04` 等待时抽牌尚未发生；实摸后同一请求核 `M11(A) → M11(B) → M12(A,B) → M06 → D05(2)`；首张监听等待时两牌已入手且后续监听未执行（区分整包事实入账与逐项执行）；替代原请求/无中被抵消/未发起均无 `D04`；双空零张无获得、完成一次、无欠债；跨重洗只算一批且 `D06/D07` 与明细一致。
    - **2B 其余 8 处摸牌入口 + 两段式舍身 + 五谷/舍身无 `D05` 唯一口径（闭合 4 处同步断点与 `012-R3-N1`）**：
      - **监听摸牌（`HKWindowListenerExecution.cpp:77-110`）**：等回执实际数量决定 `bActionSucceeded`、`bSkillApplied` 与 `S08`；`bCountOnSuccessOnly` 成功计次先预占（复用 `PendingOnSuccessQuotaReservations`），实得扣一次、零张释放、发动计次不退；核同来源最后一次额度嵌套竞争；**严守 `012-R3-N1`**（`StepWindowFrame` 消费回执排在 `HKBattleFlowWindowStep.cpp:110` 发 `S08` 之前）。
      - **杀之贪（`HKBattleFlowCombatProb.cpp:301`）**：保存本次抽样与效果标识，`FinalizeDeferredEffect` 依真实回执结 `P04`（不可仅验存活）；等待中牌堆被取尽时命中仍在、效果未成功。
      - **配装（`HKLoadoutFlow.cpp:688`）**：等回执实得再合并 `bLoadoutApplied`，零张不得覆盖此前成功或制造成功，主效果与追加游标各推一次（同守 `012-R3-N1`）。
      - **普通主动技（`HKBattleFlowKernel.cpp:537-554`）、追加（`HKBattleFlowCombatProb.cpp:502` 含 `HKStrikeResolve.cpp:82,103` 守 `012-R3-N1`）、判中补摸（`HKJudgmentFlow.cpp:698-711`）、受限延时补摸（`HKDelayedFlow.cpp:666`）**：各自保存来源、效果序号与父事件，回执完成后才续跑追加/判定/延时收尾；逐入口对照有牌、耗尽与等待恢复，核 `S07/S08`、次数与牌区、无二次伤害或重发。
      - **两段式舍身（`HKSpecialInteractionFlow.cpp:592-723`）与两类暂存唯一口径**：
        - **五谷取池**：仅按条件发 `D06/D07/D08`、`M03/M04/M18` 与 `N12`，**绝无普通 `D04/D05`**；
        - **舍身**：Step 0 发待分配 `D04`（不把行动席当已获得者），等真实暂存回执填 `PendingDrawnIds` 后才进 Step 1（等待不是双空，拒绝不丢牌，收尾无残留）；私密暂存**绝不发 `D05/M11/M12` 或发动者 `OnDraw`**；依 `009-R2-N1` 与 `HeroKillM5R8SpecialAndParityTest.cpp:290`，双空无 `S16/S17`，有牌发 `S16` 且跨回收先拒再原号合法提交；交付按接收席发 `M11/M12/M06`（同席两张 2×`M11`+1×`M12`，异席两张 2×`M11`+2×`M12`），最后获得子树结束后仅一次 `S17`，交付**不补普通 `D05`**；对照发动者未获牌与本人合法受领（`07.08` 预填席只证分牌）。
    - **【第 2 步收口门禁与停点】**：`BuildEditor.bat` 0 错 + A 项新正反例与受影响既有回归（含 `S10/S19A/S20/S21/S28C06/S28C07/M3/M4/M5/M6`）全绿 + `StaticGuard.bat` 0 错 0 警 + 全 `Kernel < 800` + 两类 `git diff --check` 0 错 + 更新 `CRDocs/IMPLEMENTATION.md` → **立即停下汇报**。

  - [x] ~~**第 3 步｜B / C / D / E 依次收口（可按 3A～3D 逐段执行与停点自检）**~~（2026-12-31 `3A` `524/524`、`3B` `528/528`、`3C` `531/531`、`3D` `532/532` 均已独立 L2 `APPROVED`；`C06` 保留未完成边界，3C/3D 非阻塞 P2 留待第 4 步收口）
    - **3A｜B 项：结算区底牌取得、`M09` 有效原主与 5+3 处同类移牌核查**（✅ 2026-12-30 复审 `APPROVED`，`524/524`，见 [3A 复审归档](../CRDocs/archive/2026-12-30_HK-CORE-012_切片3A复审通过/INDEX.md)）
      - `HKWindowListenerExecution.cpp:237-261`（`ClaimSettlementBaseCard`）：沿已有预演、预算、去重和调度入口贯通真实获得子树（传 `true`），保留 `HeroKillS28C12FullChainA_Test.cpp:560-617` 按张三次/按批两次断言及 `HeroKillM4KernelHardeningA_Test.cpp:814-835` 不回取外层牌。单底伤害首验：只取一次、`M11/M12` 按张按批、获得等待结束才恢复父动作、回收不重复；对照前源取尽/无底/阵亡无额外获得（芦叶枪双底/手捧雷/救回后留 32F，不作正式回血 P1）。
      - `HKCardMoveWritePoint.cpp:328-337`（`M09`）：修正 `StealTake` 要求原主有效（`FromLocation.OwnerSeat != INDEX_NONE`）且异席；正例探囊（`HKBattleFlowCardIO.cpp:374-390`）与借刀夺武器（`HKTrickResolve.cpp:52-61`），负例五谷、弃牌承接、结算底牌 `M09` 为零且保留 `M11/M12`。
      - **5+3 处 `false` 分支逐项留证（禁止机械全改 `true`）**：登记 5 处 `CommitCardMove(..., false)`（`HKDelayedFlow.cpp:367,527,600,636`、`HKWindowListenerExecution.cpp:261`）与 3 处 `RecycleSettlementCardsForEvent(..., false)`（`HKDelayedFlow.cpp:685`、`HKNullifyFlow.cpp:45`、`HKSpecialInteractionFlow.cpp:362`）的原因、事实、可订阅性、恢复点与排除依据；确认合法后置漏调度（如延时 `M17/M18`、雷余牌回收、无懈/拼点 `SettlementFinish` 的 `M02/M03/M04`，用毕不算 `M08`）按门禁修正并验等待恢复不重复伤害/传递。
    - **3B｜C 项：五谷帧内取池/嵌套帧栈化 + 群攻拆窗与预算预留（含 `012-R3-N2/N3`）**（✅ 2026-12-30 复审 `APPROVED`，`528/528`，见 [REVIEW.md](../CRDocs/REVIEW.md)）
      - **五谷（玩法 P1）与池帧栈化**：将取池与亮池从 `HKTrickFlow.cpp:659-705` 迁回 `StepTrickFrame`，在 `C03` 子树结束后按**存活人数**只取一次（免疫过滤只影响可选席），先存续点、实体及归属，必要移动窗结束再于 `N12` 公开（前窗未结不得公开新池，空池有明确状态）；移除全局可变 `ActiveHarvestPool` 成员，观察视图从栈顶向下取最近仍公开五谷帧，`GetActiveHarvestPool()` 返回栈顶池引用或静态空数组引用（**`012-R3-N3`**）；选牌只扣本帧，普通子锦囊退出不动父池，子五谷公开显子池、回收恢复父池剩余明细，终局/故障无残留。
        - 正反例：两席存活 + 行动席被动妙计 + 原生非黑桃 `CARD_HARVEST`（`Amount=1`、目标留空自动生成），牌顶 A/B/C 实证手 A、池 B/C；另验可选监听等待期间未公开池、无妙计/妙笔红桃手牌（按 `31I-09`）负例、短堆/回收/首人被无懈后余池不减/后席选牌/余牌清理、父池已取一张后嵌套锦囊与拒绝重试恢复（保留 `HeroKillS28BRound3FixesTest.cpp:249-294`；不伪造仿用五谷）。
      - **群攻拆窗与锁威力（工程门禁，含 `012-R3-N2`）**：
        - `HKTrickFlow.cpp:592` 写前联合预留按同一预演分别判断两窗：`1 + 必要移动有窗 + 延后 C03 有窗`（两窗均需时 +1 格，扣来源与移牌前完成，延后格归本锦囊帧持有，`N05` 独立核算不得挪用，空窗/失败/中断/清栈各释放未消费部分一次）；对照恰足、差一（禁先移牌/扣次/抽样/留预留）、仅单窗。
        - `CommitCardMove` 对群攻按伤害冻结模式（`HKDamageResolve.cpp:241-322`）同时构造必要移动事实与 `C03`，冻结使用事实号、有效牌名、有序底牌、来源世代与历史候选（含空集）暂存锦囊帧，**绝不提前写 `PublishedFacts` 或 `DispatchedFactIndices`**；在实施记录明确转化/仿用/零底牌 `C07/C08` 归属（**`012-R3-N2`**）；非群攻 `UseCard` 保持同包，必要移牌（含末手 `M07` 与适用 `M13`）排在 `C03` 之前，投影/预演/监听一致。
        - `StepTrickFrame` 严格按「必要移动子树结束 → `N05` 窗结束 → 按张判定锁本事件威力 → 带冻结候选调 `PublishAndPushWindow` 一次 → `C03` 子树结束 → 逐目标反制」推进，压窗前存续点，执行重验存活/封锁/世代/剩余额度、后装不追溯。
        - 正反例：保留 `HeroKillS28C12FullChainA_Test.cpp:238` 与 `11.09`（`HeroKillM5R8SpecialAndParityTest.cpp:586`），新增非空 `RequiredEffectiveCardId` 匹配与错印对照，在其他用牌技等待时核实际判定记录/随机流/本事件威力，锁后受效前改变可变条件再恢复验证不重掷不改锁值，核末手/非末手、失效跳过与同窗后续、自然失败/全抵消不退不重判、合法仿用新事件独立判。
    - **3C｜D 项：逐席私密选项派生令牌（含 `012-R3-N4`）**（✅ 2026-12-30 独立 L2 `APPROVED`，`531/531`，见 [REVIEW.md](../CRDocs/REVIEW.md)）
      - 在 `OpenFlowRequest`（`HKBattleFlowKernel.cpp:319`）分配 `RequestSeq` 后，仅对 `NullifyRespond` 与 `DirectAssignSelect` 原私密编号选项按 `(uint64(RequestSeq) << 16) | (OptionIdx + 1)` 生成 `OpaqueToken`；删除 `NextPrivateOpaqueToken` 及初始化；保留独立 `NextPrivateRequestSeq` 与公共盲选映射。
      - 限定请求号 ≤ 48 位、每问 ≤ 65535 项，越界在开放前报错禁止截断（**`012-R3-N4`**：明确走 `SealFault(EHKFaultCode::InvalidFrameState, ...)` 或改签名返回 `bool` 并由调用点检查，禁止静默）；保留实体授权与目标/暂存牌校验，不新增私密令牌鉴权。
      - 跨席双局差分：三席从 0 起问，席 0 留一普通手牌，席 1 一张普通暗牌与未公开无懈互换，席 2 固定持一无懈，0/1 放弃；比较本人信息相同观察者在每次等待时的请求、可见手牌、选项、日志、序号与公开节奏完全一致；覆盖 `C04` 挂起重开、非法重提保原号、多层无懈、舍身后续分配、拒旧局旧号与公共盲选旧令牌拒绝。
    - **3D｜E 项：164 项真实归属全表守门与 `C06` 边界（含 `012-R3-N5`）**（✅ 2026-12-31 独立 L2 `APPROVED`，`532/532`，`C06` 保留未完成边界，2 项非阻塞 P2 留第 4 步前收口，见 [REVIEW.md](../CRDocs/REVIEW.md)）
      - 修正 `HKAtomicCatalog.cpp` 全部 29 行缺 `F`（第 57、78、85～88、92～109、114、118～120、179 行，含 `L11` 不重复计数）及全部写点错指：`L11`（`StepDeathFrame`）、`D04`（修后共用入口）、`T13`（`PumpTurnLifecycle`）、`A19`（`BeginStrikeInternal`）、`C05/C06`（`FHKCardMoveWritePoint::CommitMoveBatch` 且单列 `C06` 未完成边界）、`C12/C13`（攻击/锦囊主责代表+分支）、`L05/J03/J06`（恢复发布点）、`N03/N09/N11/S14/S17`（对应帧发布点）、`G06`（`RotateToNextAliveTurnOwner`）、`T05`（`TryAdvancePhase` 代表 + `TryEndPlay`）、`A05/A12`（`StepStrikeFrame`）、`H14`（`ExecuteRecoverHpInCurrentRoot`）、`J11`（`StepDelayedSettleFrame`）；核 `G01` 委托与 `H16/L12` 夹具标注。
      - 单字符串 `WritePointOwner` 规则：共用生产写点填共用点，独立多分支填常规主流程代表（不拼接多符号），在测试期望表与交接表全量登记全部实际分支——覆盖 `T05、C10～13、D07、M03/04/06/11/12/18、S03、S09` 以及 **`012-R3-N5` 补充的 `G05、G07/G08、T01、H13、S02`**。
      - 升级 `HeroKillM6Batch7AuditTest.cpp:135-154`：以独立审定的 164 项编号到代表及分支集合为期望，自动校验 164 项唯一、无缺漏、完整类名含 `F`、方法名精确相等、代表属于分支集合（改名/漏 `F`/错换无关函数必检出）；动态正反例按族与已批准矩阵执行，不造 164 套新场景。
      - **`C06` 未完成处置**：核查批准范围下统一核是否缺真实提供通道与提供者/受益者双方身份；若属缺口须补真实通道与正反例才可核销，若确属后续正式对象则列批准依据与复验步，无依据则保留未完成，**严禁虚构或改串核销**。
    - **【第 3 步收口门禁与停点】**：每子段（3A/3B/3C/3D）完成均跑定向回归 + `StaticGuard` + 全 `Kernel < 800` + 两类 `git diff --check` 并更新 `CRDocs/IMPLEMENTATION.md`；第 3 步全部收口后**立即停下汇报**（降级项 F 除并入的重开与 `M09` 外按原触发点留后续复查，不在本步扩写）。

  - [x] ~~**第 4 步｜同版五项硬门禁全量复验与独立 L2 送审**~~（2026-12-31 验收通过，542/542，提交定位 `git log -1 --format=%h -- Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp`）
    - 2026-12-31 原终审 532/532 后，[追加整体复审](../CRDocs/REVIEW.md#hk-core-012-第-4-步追加整体复审m1m62026-12-31l2)打回 R01 装备后误判耗尽、R02 超限弃牌漏 T05、R03 重洗后漏 D06、R04 C04 后漏无懈选项。按[原始反例](../CRDocs/archive/2026-12-31_HK-CORE-012_M1至M6整体复审证据/INDEX.md)整改，执行者定向 10/10、全量 542/542，首轮独审核销 R02～R04，R01 补验 T08 跨轮预约后[独立 L2 通过](../CRDocs/archive/2026-12-31_HK-CORE-012_第4步整体复审与R01补验/REVIEW.md#r01-final-l2)，四项全部核销。保留 C06、29B 正式组合与 32H 蓄谋复验，T10 标注偏差登记非阻断 P2。
    - 在同一冻结候选上依次核验并留存同版退出码、日志与报告路径：
      1. **中文注释与代码规范**：全部新增/改动文件全中文注释、公开契约完整、生产代码注释零审查轮次号；
      2. **Git 洁净全项检查**：工作树 `git diff --check` 0 错、暂存区 `git diff --cached --check` 0 错、基线至候选提交区间差异检查 0 错、`git status` 未跟踪文件清单核对无构建脏产物；
      3. **静态红线与 `< 800` 行红线**：`Tools/Scripts/StaticGuard.bat` 退出码 `0`（`ERROR 0 / WARN 0`），贴出末两行摘要；全 `Kernel/` 每个文件按 `count('\n')+1` 编辑器末行号**严格 `< 800` 行**；
      4. **UE 5.4.3 编译**：`BuildEditor.bat` 零错误，记录引擎路径、工具链版本与警告情况；
      5. **定向及全量无头回归**：`RunHeadlessTests.bat` 退出码 `0`，逐名核对 508 个既有测试名及有效断言零回退、174 原名齐全、159 编号齐全、164 项归属自动守门通过、A～E 全部增量正反例通过，保留 `HeroKill.S19B.Fuzz.RandomActionsInvariant`、综合模糊、10 万次移牌守恒、5σ、`KP08`、`M6.Bench` 与热路径零 `UObject`，`0` 失败、`0` 警告、`0` 漏跑、`0` 进行中。
    - 完整更新 `CRDocs/IMPLEMENTATION.md`（逐项标明「等价 / 已批准变化 / 未完成」与全部报告定位），将 `CRDocs/STATUS.md` 置为 `READY_FOR_REVIEW` 交独立 L2 代码审核（**严禁执行者自行写 `APPROVED`、未经用户授权不得提交 Git**）。
  - **单步最终退出门槛**：`HK-CORE-012` 第 1～4 步及同版五项硬门禁获独立 L2 终审 `APPROVED` 并完成独立 Git 提交后，方可解冻并启动 [Step 29A](../PlanDocs/HK-CORE-005/Steps/29A.md#L40)。
