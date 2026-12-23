# HK-CORE-007 隔离验证、测试迁移映射、成本估算与验收门禁（第 3 轮）

## 环境与基线实况（如实区分历史批准成绩与本轮实测）

- 本机环境：Windows 10 x64，i7-9750H 6 核 12 线程、16 GiB，UE 5.4.3（注册表解析 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`）、VS2022 MSVC 14.38、系统 Python 3.13。
- 工作树 `D:\TEmp\HeroKill-ArchitectureEval`，分支 `codex/architecture-eval`，HEAD `b5e5d3805c3e684ae2baa880d3d44325e5c8c9f2`；`HEAD:Source`（`f6b0b832`）、`HEAD:Content`（`c80c95dc`）、`HEAD:Tools`（`cb0c347b`）与已批准业务基线 `e9f2c18` 完全一致。
- `D:\TEmp\HeroKill-28C01`（第 4 轮候选待审）与原工作树 `Step 29` 保全态均未合入本树。
- **静态检查实测**：第 2 轮独立审核运行 `Tools/Scripts/StaticGuard.bat` 退出码 0，扫描 211 文件，最长 993 行，`ERROR 0 / WARN 0 / INFO 38`。
- **自动化回归实测与前置恢复项（响应 `007-R2-05`）**：
  - **历史批准基线成绩**：Step 28B 终审批准基线 `e9f2c18` 全量 **174/174** 通过；第 1 轮选型含 3 项原型曾录得 **177/177**（`Run_20261223_102342_73147b` 及独立复跑 `Run_20261223_103331_832cb9`）。
  - **第 2 轮独立复核现状（不能宣称当前已全绿）**：同一工作树两次独立执行 `Tools/Scripts/RunHeadlessTests.bat`（[113025](../../AutomationReports/Run_20261223_113025_6fe102/index.json) 与 [113110](../../AutomationReports/Run_20261223_113110_7db37c/index.json)）均为 **176/177**（发现 177、成功 176、失败 1、未跑 0、警告 0，UE 退出码 255、脚本退出码 1）。两次唯一失败项均为 `HeroKill.S19B.Tools.BuildPanelLocalHostGuard`（`HeroKillS19BSkillAndPanelTest.cpp:459`），Python 3.13 向错端口 Host 发送带 `b'{}'` 请求体的 `POST /api/run` 读取响应时触发 `ConnectionAbortedError: [WinError 10053]`。`HeroKill.S19B.Fuzz.RandomActionsInvariant` 与 3 项 `HeroKill.ArchitectureEval.*` 两次均通过。
  - **候选排查点与处理原则**：[BuildPanelServer.py:222](../../Tools/Scripts/BuildPanelServer.py#L222) 在 Host 校验不通过时直接发 403 返回而未读完 POST 体，连接关闭行为是优先核查的候选根因（当前尚未实测确认根因，亦无证据表明与新内核有关）。本提案轮次**不改 Tools、旧测试或业务代码**；采纳后必须先通过独立的 **M0 前置基线恢复短门禁**（保留原四项 Host 断言 `200 / 200 / 403 / 403`，如确需改 `BuildPanelServer.py` 须走独立 CRDocs 审查，取得完整全绿报告后再开启 M1 的 5～8 人日计时）。

## 上游原始源码执行记录（第 1、2 轮独立复现汇总）

| 参考对象 | 独立复现证据（全部与 UE 产品构建隔离） | 选型结论 |
| --- | --- | --- |
| `D:\Soft\LanChat\ReceivedFiles\123` | 独立 Lua 5.4.8 跑模拟宿主探针（SHA256 `187304e2f9f2d874a1370a69b6e47db47b5b5aecb1873cb3d94d91c69e17eb10`），复现 `FK_NESTED_REQUEST_PASS`、`FK_GLOBAL_PRIORITY_OBSERVED seat2.high,seat6.low,seat4.low` 与 `FK_ABORT_CLEANUP_PASS`；核查缺 `LICENSE` 且 3 个调度文件与 GPL v3 参考仓 SHA256 一致 | 排除直接集成与无授权直译；作为核心战斗控制流程行为规格深度参考，以 HeroKill 规则原生 C++ 实现 |
| YGOPro Core | Release x64 `ocgcore.dll`（SHA256 `3f81c306...`）实测七席插牌仅见 `[5, 5, 0, 0, 0, 0, 0]`；二席等待恢复与同种子消息哈希一致 | 排除直接集成；借鉴纯 C++ 步骤状态机帧思想 |
| XMage | JBR Java 25.0.2 + Maven 3.9.11 跑 `Mage/pom.xml`：`Tests run: 124, Failures: 0, Errors: 0, Skipped: 0` | 排除直接集成（JVM/共享随机/全状态拷贝）；借鉴先替代再提交与脚本化场景测试思想 |

## 第 1 轮选型原型状态与清理口径（响应 `007-R2-03`）

- 第 1 轮未跟踪原型 [HeroKillArchitectureEvalTest.cpp](../../Source/HeroKillTests/Private/HeroKillArchitectureEvalTest.cpp)（490 行，含 3 项 `HeroKill.ArchitectureEval.*` 用例）已验证纯 C++ 帧栈可直接复用 `FHeroKillCardZoneManager`、`FHeroKillPlayerState`、`FHeroKillBattleRng`、`FHeroKillPermyriad`，同时已显式标注其 `EJob::Heal`“先判后问”缺陷、未计预算、无根父子 ID、缺装备/判定区与取消，以及文件行尾混用（第 9 行 CRLF、余行 LF、末缺换行）。
- **统一测试发现口径（消除 `182` vs `185` 冲突）**：在 **M0 前置门禁收口、M1 启动之前**，将 `HeroKillArchitectureEvalTest.cpp` 归档并移出 `Source/HeroKillTests/` 测试发现目录（其验证证据与报告已在 `PlanDocs/HK-CORE-007/Round-01/` 完整留存）。由此，M1 启动时的批准基线发现分母严格锁定为 **174 个真实 `fullTestPath`**；M1 自动化门禁不再写死单一魔数，而是**逐名对比报告**：`174 个既有批准用例全量发现且 0 失败` + `M1 试点清单（KP-01～KP-08 及其展开的全部 HeroKill.KernelPilot.* 具名子用例）全量发现且 0 失败`、`0 漏跑`。

## 现有规模及成本基础（与 `KERNEL_DESIGN.md` 100% 闭合）

基于批准业务基线 `HEAD`（`git ls-files Source`）的 `.h/.cpp/.cs` 逐文件物理行精确统计：

| 主模块 / 分类 | 文件数 | 物理行数 | 路线 B-Clean 精确处置 |
| --- | ---: | ---: | --- |
| **HeroKillData** | 35 | 9,663 | **完整保留**（仅直接 `#include` 9 个 Core 底座头文件；通过 `SingleHeroLoadout` 传递依赖数值参数消费查询，于 M2 抽离中立真值） |
| **HeroKillCore · 纯值底座（直接保留）** | 37 | 5,624 | **完整保留**（`Build.cs` 1/27、Core 根 4/127、`Cards/` 6/1,194、`Decks/` 除 `HandEmptyFacts` 5/1,667、`Heroes/` 2/173、`Players/` 2/201、`Probability/` 10/1,464、`Rules/` 2/164、`SealDefinition+SealLoadout.h` 3/356、`SkillDefinition.h` 1/213、`TurnPhase.h` 1/38） |
| **HeroKillCore · 单将配装校验（保留并轻解耦）** | 2 | 581 | **保留**（`Seals/HeroKillSingleHeroLoadout.{h,cpp}`）；M2 将 `DoesSkillConsumeNumericParamForCards` 抽为中立查询后消除对旧 `HeroKillSkillEffects.h` 的唯一依赖 |
| **HeroKillCore · 旧战斗实现（隔离替代目标）** | 64 | 20,880 | **M1～M5 原样不动**（`Battle/` 4/2,477、`Events/` 12/3,630、`Effects/` 21/7,005、`Skills/` 除 `SkillDefinition.h` 21/6,309、`TurnFlow.cpp` 1/485、`HandEmptyFacts` 2/167、`Seal{Binding,Loadout,Runtime}.cpp` 3/807）；纯规则按需抽取，M6 全量切流后拆除 |
| **HeroKill 工程壳 + Target.cs** | 5 | 139 | **完整保留**（`HeroKill/` 3/75 + `HeroKill*.Target.cs` 2/64） |
| **HeroKillTests（已跟踪基线）** | 59 | 25,969 | 覆盖 **174 项批准 `fullTestPath`**（53 个测试 `.cpp` + `HeroKillTestsModule.cpp` + 3 夹具 `.h` + `HeroKillTestsModule.h` + `HeroKillTests.Build.cs`）；分层迁移映射见下节 |
| **全仓 `Source/` 合计** | **202** | **62,856** | **Core 合计 39 保留(6,205) + 64 替代(20,880) = 103(27,085)；非测试保留合计 79(16,007)** |

- **测试词法引用核定（排除未跟踪原型）**：59 个已跟踪测试文件中，含 `FHeroKillBattle` 子串为 **46** 文件，含精确整词 `\bFHeroKillBattle\b` 为 **37** 个含用例 `.cpp`（另 1 个夹具 `.h` 合计 38 文件）、`FHeroKillDecisionRequest` **30** 文件、`FHeroKillCardZoneManager` **5** 文件、`FHeroKillBattleRng` **6** 文件。

## 批准基线 174 项逐类迁移映射与逐步回归策略（响应 `007-R2-03`、`007-R2-04`）

为彻底消除“旧 174 项绿色掩盖新内核缺口、全部战斗回归拖到 M6 一次性切流”的风险，精确盘点 174 个真实 `fullTestPath` 并规定 **M2～M5 按域立即迁入新入口对照验证**（旧测试保持原样作为批准基线对照，生产路径零新旧互调），M6 专做跨领域缺口补齐、逐名等价验收与切流删旧：

| 类别与测试前缀（精确 `fullTestPath` 范围） | 用例数 | 涉及 `FHeroKillBattle` / 跨层实况 | 规则例外与继承要求 | 迁入新内核入口的里程碑 |
| --- | ---: | --- | --- | --- |
| **A. 纯底座 / 数据 / 概率 / 存储 / 工具测试（46 项，零战斗调度依赖）** | **46** | **否**（15 个纯底座 `.cpp` 42 项 + 混合文件中 4 项纯非战斗用例） | **原样保留、全程必绿** | **M0～M6 全程原样运行** |
| ├─ `S01`～`S04`（核心加载、Schema、牌/牌堆定义、数据装载原子校验） | 9 | 否 | 完整保留 | 原样保留 |
| ├─ `S05`～`S08`（PCG32 三流、七区原子移牌、洗摸弃、回收与 10 万次守恒） | 13 | 否 | 完整保留 | 原样保留 |
| ├─ `S16`～`S18`（万分比、概率管线、漏斗与 10 万次 `5σ`） | 7 | 否 | 完整保留 | 原样保留 |
| ├─ `S23`（宝具静态模型、四类修正、星级/等级边界） | 4 | 否 | 完整保留 | 原样保留 |
| ├─ `S26.Storage.*`(8)、`S27.Economy.*`(1)、`S27.Migration.*`(1) | 10 | 否（`S27.Migration` 在 `HeroKillS27ProgressionAndMigrationTest.cpp` 内与 `S27.Loadout` 同文件） | 完整保留 V1→V2 与坏库恢复断言 | 原样保留 |
| ├─ `S09.HeroJson.*`(1)、`S19.Json.*`(1)、`S19B.Tools.BuildPanelLocalHostGuard`(1) | 3 | 否（分别与 `S09.Battle`、`S19.Registry`、`S19B.Skill` 同文件） | 保留全部 JSON 负例与四项 Host 断言（`200/200/403/403`） | 原样保留（`BuildPanelLocalHostGuard` 于 M0 恢复全绿） |
| **B. 跨层混合测试（Data + 单将配装 + 注册表 / 真实 Battle，5 项）** | **5** | **是**（测试含跨层混合行为，不可笼统归入纯底座） | **同时继承底座/Data 断言与战斗/注册断言** | **M2 首接，M5 联验，M6 收口** |
| ├─ `S19.Queue.SkipBrokenSuccessorWithZeroCost`、`S19.Registry.UniqueSourceAndStableOrder` | 2 | 直调旧 `FHeroKillSkillRegistry`（无 `FHeroKillBattle`） | 保留唯一来源与零消耗跳过；排序按已采纳 B68 留证对齐 | **M2**（迁入新 `HKSourceRegistry` 并留证） |
| ├─ `S26.Loadout.ManifestSealsConflictsAndCombos`、`S26.Loadout.StaleStaticDataSlotDiagnostics` | 2 | `HeroKillS26LoadoutValidationAndManifestTest.cpp:333,349` 调真实 `FHeroKillBattle` | 保留清单校验、槽位诊断及与真实开局一致性 | **M2**（经中立能力查询 + 新内核开局验证）→ **M6** 切流 |
| ├─ `S27.Loadout.DualModeSingleHeroConsistency` | 1 | `HeroKillS27ProgressionAndMigrationTest.cpp:78,108,149,164,208` 调真实 `FHeroKillBattle` | 保留正式/演示双模式单将预览与开局一致、未消费参数诊断 | **M2**（经中立能力查询 + 新内核开局验证）→ **M5/M6** |
| **C. 纯战斗与技能/宝具运行期测试（123 项，分域逐步迁入）** | **123** | **是**（覆盖 33 个战斗 `.cpp` + `S09.Battle` + `S19B.Skill`） | **原测试名与全部有效断言逐项继承，禁弱化** | **M2～M5 分域立即迁入，M6 补齐切流** |
| ├─ `S11.*`(3)、`S19A.Gate/Fault/Budget/R3.Budget/R4/R5`(7)、`S19B.Skill.*`(1)、`S20.*`(15)、`S21.*`(10) | 36 | 帧/意图/请求/预算/触发队列/取消/链式恢复/禁重/转化基础 | 保留 S21 `EFF_TRIGGER_TIMING` 末项限制不放宽；S19/S20 排序按 B68 留证对齐 | **M2**（事件帧、监听窗、排序、取消与受控嵌套） |
| ├─ `S09.Battle.*`(1)、`S10.*`(3)、`S14.Zone/Settlement`(2)、`S28.Multiplayer.*`(2)、`S28A.Phases.*`(1)、`S28B.Payment.*`(2)、`S28B.Trigger.*`(1) | 12 | 开局发牌、六阶段轮转、移牌空手、2～7 席环、B132、支付只读预检 | 保留七席跨环距离、整批原子与支付预检全量断言 | **M3**（回合六阶段、移牌写点与支付预检） |
| ├─ `S12.*`(2)、`S13.*`(3)、`S14.Trick`(1)、`S15.*`(4)、`S19A.Dying/Equipment/Judgment/R2/R3.Recover`(6)、`S19B.Dispatcher.*`(3)、`S22.*`(14)、`S28A` 其余 8 项、`S28B` 攻防/判定/锦囊/回复 12 项 | 53 | 攻防命中与转伤、伤害/流失/支付、B81/B83 濒死终局、四步判定延时、无懈/决斗/借刀/五谷与 10 示范牌 | 保留全部 14 项示范牌/英雄覆盖与 B76/B289/B222/B273 断言 | **M4**（攻防、生命濒死、判定延时与锦囊全链） |
| ├─ `S24.*`(7)、`S25.*`(9)、`S28B.Observer.*` 及暗拼点/攻心/舍身交互 5 项 | 21 | 主辅印四象限、等价换槽不变性、追加效果、参数消费、暗牌脱敏观察者视图 | 保留四象限、换槽三流一致与零泄密断言 | **M5**（多来源联动、主辅印与观察者零泄密） |
| ├─ `S19B.Fuzz.RandomActionsInvariant`(1) + 以上 M2～M5 全部跨模块终验与切流 | 1 (+全量) | 随机动作守恒模糊回归 + 全链性能/10 万次守恒/`5σ` + 生产入口切换拆旧 | S19B 模糊回归自 M6 切流起直跑新内核（M1～M5 同步在旧基线全程必过） | **M6**（跨模块缺口补齐、模糊回归切流与拆旧） |
| **合计（与批准报告逐名精确一致）** | **174** | `46 + 5 + 123 = 174` | 零漏项、零弱化；每次 CRDocs 交审附逐名迁移台账（原名、原断言/例外、新入口、所属 M 阶段、报告路径） | **M0 锁定 → M2～M5 逐步迁入 → M6 100% 切流** |

## 迁移增量成本（人日，同口径估算，待 M1 实测校准）

按同一名熟悉本项目与 UE 的工程人员有效工作日估算，**已计入实现、自测、交接及多轮 L2 独立审阅返工余量**（不含等待用户决策的自然日）。**不因参考 `123` 流程规格而提前扣减工期**——实际产能须在 M1 1 周试点完成后依据实测速度重新校准 M2～M6 余量。鉴于本项目 28A（6 轮）、28B（9 轮）、28C-01（4 轮）的 L2 审阅强度，规划预算建议以中位～上限为准。

| 里程碑 / 工作包 | B-Clean 留底座＋参考 123 C++ 重写（推荐） | A 局部重构调度 | D 继续原 28C-01～12 | B-Full 全仓另起炉灶 |
| --- | ---: | ---: | ---: | ---: |
| M0｜前置基线恢复（诊断 Host 10053 + 归档 R1 原型） | 0.5～1（独立前置短门禁，不计入 M1 5～8 人日） | 同左 | 同左 | 不适用 |
| M1｜核心骨架、脚本夹具与 1 周 B437 试点（KP-01～08） | 5～8 | 3～5（含试点夹具） | 3～5（28C-01 目录） | 18～30（重建工程/底座） |
| M2｜13 族目录/模型、监听注册、能力查询抽离与 05 全核销（迁入 41 项） | 10～16 | 6～10 | 8～14（28C-02～04） | 12～20 |
| M3｜回合六阶段、移牌写点与支付前只读预检（迁入 12 项） | 10～18 | 8～14（含帧/请求/预算） | 8～14（28C-05～07） | 12～22 |
| M4｜攻防转移、生命濒死、判定延时、锦囊全链（迁入 53 项） | 16～28 | 12～20（改旧入口） | 10～17（28C-08～10） | 20～35 |
| M5｜多来源/主辅印联动、观察者脱敏与概率统计（迁入 21 项） | 10～20 | 计入上项 | 3～5（28C-11 概率） | 15～25 |
| M6｜模糊回归切流、174 全量逐名等价、10 万次压测、切流删旧 | 9～20 | 8～14（174 回归与差分） | 3～5（28C-12 总验） | 18～28 |
| **内核架构合计（不含 M0，替代原 28C，非叠加）** | **60～110** | **37～63** | **35～60** | **95～160+** |

## 迁移与退出条件（全部硬门禁须独立 L2 审核留证）

1. **M0 前置基线恢复与快照保全**：采纳后先诊断修复 `HeroKill.S19B.Tools.BuildPanelLocalHostGuard`（保留原 4 项 Host 断言，涉及 Tools 变更走独立 L1 CRDocs），归档移除 R1 原型，取得 **174/174 全绿**与 `StaticGuard` 0 错 0 警基线报告；归档 `D:\TEmp\HeroKill-28C01` 第 4 轮候选（含未提交改动及未跟踪文档）为只读参考快照，保全 `Step 29` 原态；同步更新正式 `Plan.md`，以 M0 + M1～M6 替换原 `28C-01～12` 并登记全部 732 行承接映射（同时保留回退原基线与路线 A/28C 的入口）。
2. **M1 1 周最小骨架试点门禁（5～8 有效人日硬上限）**：在独立 `Source/HeroKillCore/{Public,Private}/Kernel/` 内以真实生产入口 + 真实底座原语 + 受限最小隔离定义通过 [KERNEL_DESIGN.md](KERNEL_DESIGN.md#试点-8-项必过验收组herokillkernelpilotkp01--kp08组内可拆多子用例逐名追踪) 的 **KP-01～KP-08**，逐名报告核对 174 既有项 + M1 试点全部具名项 0 漏跑 0 失败，`HeroKillBattle.h` 零改动，新文件全部 `< 800` 行，产出同机性能基准并按实测速率重估 M2～M6。
3. **M2～M5 逐步回归与零混合双调度器原则**：建设期新内核 `Kernel/` 与旧战斗代码完全隔离，**严禁新旧两套调度器互相调用**；每步按上表立即迁入所属既有测试与 006 验收行至新内核入口实跑，同时继续跑完整批准基线作为对照，禁止把 128 项跨层/战斗回归拖到 M6 集中爆雷。
4. **安全、性能与 M6 切流拆旧门禁**：
   - 继承 `006-05.26`：M1 生产入口拒绝测试保留处理号，M2 补齐 JSON/技能/印/牌/规则 `effectHandlers` 全拒绝测试，Shipping 构建验证剔除注入能力（若当步环境不足记 CRDocs 由 Step 39 核销）；
   - M6 切流前：174 项既有全名等价通过（含 S19B 模糊回归直跑新内核、S19 按 B68 留证迁移、S21 限制不放宽）、006 159 行全量核销、10 万次概率 `5σ`、10 万次实体守恒、热路径零 `UObject`、同机性能对照、`StaticGuard` 0 错 0 警（`Kernel/` 单文件 `< 800` 行）；切流并拆除 64 个旧战斗文件后再次跑完完整全量回归并过独立 L2 终审，方可进入 `29A～32K`（573 行）。
5. **硬性止损回退条件**：M1 超 8 有效人日未闭环 KP-01～KP-08、未过硬门禁、或实测性能/复杂度/重估余量超出用户可接受范围，立即触发 No-Go，存档 `Kernel/` 试点分支并退回批准基线 `b5e5d38` 评估路线 A 或恢复原 28C。
