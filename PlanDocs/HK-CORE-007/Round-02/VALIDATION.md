# HK-CORE-007 隔离验证和成本估算（第 2 轮）

## 环境与基线

- Windows 10 x64，i7-9750H 6 核 12 线程、16 GiB，UE 源码 5.4.3、VS2022 MSVC 14.38。
- 工作树 `D:\TEmp\HeroKill-ArchitectureEval`，分支 `codex/architecture-eval`，HEAD `b5e5d3805c3e684ae2baa880d3d44325e5c8c9f2`，Source 树 `f6b0b832a233b7e7586bb4bf47fda8be1ece9c2a` 与业务批准基线 `e9f2c18` 一致；Content 树 `c80c95dccde3d2b0479c99632b2e691a6eb067da`、Tools 树 `cb0c347b33d3c5e660b02db802dfbfdf3439a250` 同样一致。
- `D:\TEmp\HeroKill-28C01` 的未提交第 4 轮候选（184 项历史执行，待独立审核）未带入本树。以已批准业务基线 174 项为回归分母。
- 参考源码：本地参考工程 `D:\Soft\LanChat\ReceivedFiles\123`（无 `.git` 的本地目录快照，`CMakeLists.txt` 标示 `0.5.27`）；YGOPro Core 与 XMage 位于 `D:\TEmp\HeroKill-ArchitectureReferences`，上游实际 git HEAD 见 [RESEARCH](RESEARCH.md)。探针只处理合成内容。

## 上游原始源码执行记录

以下命令在对应研究项目目录运行，第 1 轮独立审核已逐项复现并核验 SHA256。依赖均位于同级 deps 目录，UE 产品没有引入该目录或运行时。证据日期 2026-12-23。

### 本地参考工程（`D:\Soft\LanChat\ReceivedFiles\123`）

使用 Lua 5.4.8 官方源包编译的独立 `lua.exe`（位于 `D:\TEmp\HeroKill-ArchitectureReferences\deps\lua.exe`），直接以 `D:\Soft\LanChat\ReceivedFiles\123` 为工作目录加载其 `lua/server/gameevent.lua`、`lua/server/gamelogic.lua`、`lua/core/trigger_event.lua`、`lua/lib/middleclass.lua` 与 `lua/core/util.lua`（复用探针 `architecture_probe.lua`，SHA256 `187304e2f9f2d874a1370a69b6e47db47b5b5aecb1873cb3d94d91c69e17eb10`，room 宿主模拟），独立实测输出：

```text
FK_NESTED_REQUEST_PASS parent.start,child.start,draw.start,draw.done,draw.clear,child.done,child.clear,parent.done,parent.clear
FK_GLOBAL_PRIORITY_OBSERVED seat2.high,seat6.low,seat4.low
FK_ABORT_CLEANUP_PASS abort.start,abort.clear
FK_PROBE_COMPLETE actual_source=GameEvent,GameLogic,TriggerEvent host=mock
```

证实全局优先级外循环与 HeroKill 席位优先（B68）冲突；该本地目录缺少顶层 `LICENSE` 与源码许可头（权利归属与 UE EULA 兼容性未获清权），故严禁直接引入或逐行翻译，仅做净室架构思想借鉴。

### YGOPro Core

Release x64 编译产出 `YGOPro-Core/build/bin/x64/Release/ocgcore.dll`（SHA256 `3f81c306d8455ae2523530bace5371ac3ce28714d0cf6c55a93ec904b4ccbf78`），探针 `architecture_probe.py`（SHA256 `591285cb31fc8be572a21120cb1905a6f0c02f7e0d68372dd106421fce6e3b09`）：

```text
YGO_SEVEN_SEATS_OBSERVED [5, 5, 0, 0, 0, 0, 0]
YGO_WAIT (11, 0) hands [1, 1]
YGO_WAIT (16, 1) hands [1, 1]
YGO_WAIT (16, 1) hands [1, 2]
YGO_WAIT (16, 0) hands [1, 2]
YGO_WAIT (11, 1) hands [1, 2]
YGO_SAME_SEED_MESSAGES_PASS 9911b62420b7b862f9b75fc1fdffaffc7605b77cf9b3d6725201eb125d0b5710
YGO_PROBE_COMPLETE native_dll=actual synthetic_card_data
```

证实原生二席硬编码贯穿核心，且使用单 `mt19937` 与 Lua 效果脚本；仅借鉴其纯 C++ 强类型步骤状态机帧思想。

### XMage

JBR Java 25.0.2 + Apache Maven 3.9.11 对核心 `Mage/pom.xml` 执行测试：11 个测试类 XML（`XMage/Mage/target/surefire-reports`）合计 `Tests run: 124, Failures: 0, Errors: 0, Skipped: 0`，`BUILD SUCCESS`。证实核心模块可构建但受限于 JVM、共享 `RandomUtil`、全状态复制与万智牌优先权+LIFO 栈；仅借鉴其事件替代（Replacement）、状态检查与脚本化场景测试框架思想。

## HeroKill 隔离纯 C++ 验证

第 1 轮原型源码 [HeroKillArchitectureEvalTest.cpp](../../Source/HeroKillTests/Private/HeroKillArchitectureEvalTest.cpp)（490 行，仅 Editor 测试模块）复用已审 `FHeroKillCardZoneManager`、`FHeroKillPlayerState`、`FHeroKillBattleRng`、`FHeroKillPermyriad`，证实纯 C++ 显式事件帧栈可直接对接现有底座原语。

| UE 用例后缀 | 实测内容 | 已核实的原型边界（第 2 轮显式标注） |
| --- | --- | --- |
| NestedReuseAndReplay | 7 席；弃最后手牌→摸二→全场承接→第三方回复挂起→帧恢复→重查新手牌；旧序号/令牌拒绝；同种子逆注册一致 | 合成监听；**`EJob::Heal` 系“先掷骰后询问”，与项目正式“可选技先询问、放弃不耗随机”契约相反**；`Publish` 未计预算；无根/父事件 ID；未覆装备/判定区与取消 |
| AtomicBatchAndSeatOrder | 重复牌原子拒绝；整批两张触发一次归零；归属席 6 优先于远席 5 高优先 | 真实牌区原语，未覆盖来源世代、叠加封锁与同席自选排序 |
| RescueTerminalAndBudget | 负体力 -1→0→1 两次救援；真人阵亡阻断后续帧；自触发循环受预算停机 | 使用真实体力原语；预算 12 仅试验，不含真实敌友救援轮、死亡清区与 256 生产契约 |

- **已验证测试成绩**（提案方与第 1 轮独立审核均已重跑通过）：`StaticGuard` 扫描 211 文件（最长 993 行，ERROR 0 / WARN 0 / INFO 38）；定向 3/3（[Run_20261223_102103_53fb89](../../AutomationReports/Run_20261223_102103_53fb89/index.json) 与独立复跑 `Run_20261223_103230_b63ca7`）；全量 177/177（[Run_20261223_102342_73147b](../../AutomationReports/Run_20261223_102342_73147b/index.json) 与独立复跑 `Run_20261223_103331_832cb9`），对比原批准 174 项仅精确新增上述 3 项。
- **文件卫生勘误与清理口径（响应第 1 轮审核与 N01）**：`git diff --check` 仅扫描已跟踪文件，未覆盖未跟踪的 `HeroKillArchitectureEvalTest.cpp`（实查第 9 行为 CRLF、其余 488 行为 LF、文件末缺换行）。该选型原型仅作第 1 轮验证留痕，不计入正式玩法验收；采纳路线 B-Clean 启动正式试点（`HeroKillKernelPilotTest.cpp`）或于 M6 收口时归档/移除，避免混淆 174 项业务基线分母。

## 现有规模及成本基础

基于批准业务基线 `HEAD`（`git ls-files Source`）的 `.h/.cpp/.cs` 物理行统计（含空行与注释）及头文件依赖扫描：

| 主模块 / 子目录 | 文件数 | 行数 | 路线 B-Clean（留底座净室重写）处置 |
| --- | ---: | ---: | --- |
| **HeroKillData** | **35** | **9,663** | **完整保留**（实测仅依赖底座 5 目录 + `SkillDefinition.h`，对旧战斗零依赖） |
| **HeroKillCore · 底座部分** | **42** | **~8,055** | **保留**（`Cards` 1,194 + `Decks` 除 `HandEmptyFacts` + `Heroes` 173 + `Players` 201 + `Probability` 1,464 + `Rules` 164 + `Seals` 定义/单将校验 + `SkillDefinition` + Core 根 154；仅轻解耦 `SingleHeroLoadout.cpp` 1 处引用） |
| **HeroKillCore · 旧战斗部分** | **61** | **~19,030** | **净室替换目标**（`Battle` 2,477 + `Events` 3,630 + `Effects` 7,005 + `Skills` 执行期 + `Turns` 523 + `HandEmptyFacts` + `Seal{Binding,Loadout,Runtime}`）；建设期不动，M6 切流后拆除 |
| **HeroKill 壳** | **3** | **75** | **完整保留** |
| **HeroKillTests（原基线 59 文件）** | **59** | **25,969** | **底座测试 16 文件 44 项原样保留**；**战斗测试 38 文件 130 项**作为活规格，M6 迁入新内核接口验等价 |

- **测试词法引用精确勘误（修正第 1 轮偏差）**：仅统计基线已跟踪的 59 个原测试文件（排除未跟踪原型文件）：提及 `FHeroKillBattle` 子串为 **46** 个文件（精确整词 `\bFHeroKillBattle\b` 为 **38** 个文件，其余匹配 `FHeroKillBattleRng`/`BattleSettlement`/`BattleTestAccessor`）、`FHeroKillDecisionRequest` **30** 个、`FHeroKillCardZoneManager` **5** 个、`FHeroKillBattleRng` **6** 个。

## 迁移增量成本（人日）

按同一名熟悉本项目与 UE 的工程人员有效工作日估算，**已计入实现、自测、交接及多轮 L2 独立审阅修复余量**（不含等待用户决策的自然日）。无历史人均产能校准，所有区间均为方案估算；**鉴于本项目 28A（6 轮）、28B（9 轮）、28C-01（4 轮）的实际 L2 审阅强度，各路线的下限均对审阅返工高度敏感，规划预算建议以中位～上限为准**。所有路线在架构收口后均仍需另行支付 29A～32K 正式内容与 33～39 AI/UI/发行工期。

| 里程碑 / 工作包 | B-Clean 留底座净室重写（推荐） | A 局部重构调度 | D 继续原 28C-01～12 | B-Full 全仓另起炉灶 |
| --- | ---: | ---: | ---: | ---: |
| M1｜基线、净室骨架、脚本测试夹具与 1 周试点 | 5～8 | 3～5（含试点夹具） | 3～5（28C-01 目录） | 18～30（重建工程/牌区/随机/数据） |
| M2｜13 族原子时刻、唯一写点、全场监听与排序/取消 | 10～16 | 6～10 | 8～14（28C-02～04） | 12～20 |
| M3｜回合六阶段、摸弃移牌与支付前只读预检 | 10～18 | 8～14（含帧/请求/预算） | 8～14（28C-05～07） | 12～22 |
| M4｜攻防转移、伤害濒死、判定延时、锦囊全链路 | 16～28 | 12～20（改旧入口） | 10～17（28C-08～10） | 20～35 |
| M5｜多来源技能/主辅印/装备联动与观察者零泄密 | 10～20 | 计入上项 | 3～5（28C-11 概率） | 15～25 |
| M6｜130 项战斗回归迁入、全链验收、切流删旧与性能 | 9～20 | 8～14（174 回归与差分） | 3～5（28C-12 总验） | 18～28 |
| **合计（替代原 28C，非叠加）** | **60～110** | **37～63** | **35～60** | **95～160+** |

**对比结论**：
- **B-Clean vs B-Full**：保留已验收无耦合底座（Data + Core 底座 + 44 底座测试 + 工具链）直接节省约 **35～50+ 人日**且避免重踩存储/随机/牌区守恒旧坑。
- **B-Clean vs A / D**：B-Clean 比 A/D 多付出约 **23～47 人日**的前期重写成本，换取彻底消除 6 套并行旁栈、消除 969 行 `HeroKillBattle.h` 耦合与混合期双调度器适配税，并以 M1 1 周试点提前锁定架构可行性。

## 迁移与退出条件

以下为采纳路线 B-Clean 后的正式实施硬门禁（均须独立 L2 审核留证）：

1. **基线冻结与 `28C-01` 处置**：采纳后先冻结 `b5e5d38`、174 项基线（44 底座 + 130 战斗）与 732 行正式验收矩阵；`D:\TEmp\HeroKill-28C01` 第 4 轮候选归档为只读参考（不再合入旧战斗主干），Step 29 继续保全。同步更新正式 `Plan.md`，以 M1～M6 独立 L2 验收点替代原 `28C-01～12`。
2. **M1 1 周最小骨架试点门禁（5～8 人日上限）**：在独立 `Source/HeroKillCore/{Public,Private}/Kernel/` 内以**真实新内核公开入口 + 真实底座原语 + 最小隔离规则定义**（不引入正式 29K/32C `Content/GameData` 资产，不充抵 29K/32C 验收）全部通过 [KERNEL_DESIGN.md](KERNEL_DESIGN.md#试点-8-项必过验收矩阵HeroKillKernelPilot) 的 **KP-01～KP-08**（含 B437 三区连环嵌套、先询问后掷骰、整批原子拒绝、席位优先与支付取消、暗牌遮蔽、濒死多轮与真人阵亡即时截断、256 根预算超限诊断、确定性回放）。期间原有 174 项测试零改动且 100% 绿灯，`HeroKillBattle.h` 零改动，新文件全部 `< 800` 行。完成后按实测速率重估 M2～M6 余量。
3. **零混合期双调度器原则**：整个 M1～M5 建设期，新内核 `Kernel/` 与旧战斗实现完全物理隔离，**绝不允许新旧两套调度器互相调用或嵌套发事实**；仅在 M6 全量行为等价回归通过后，一次性切换对外生产入口并整块拆除旧战斗代码。
4. **安全、回归与性能门禁**：
   - 继承 `006-05.26` 门禁：规则 JSON、牌、技能、辅印与普通开局/注册均拒绝测试保留处理号，Shipping 构建验证剔除测试注入能力（若当步环境不足记入 CRDocs 由 Step 39 核销）。
   - M6 切流前：44 项底座测试 + 迁入新内核的 130 项旧战斗行为等价测试（保留原语义与 S19B 模糊回归，S19 按 B68 留证迁移、S21 限制不放宽）+ 13 族原子时刻全链验收全部通过；`StaticGuard` 零错零警（全工程单文件 `< 1000` 行、`Kernel/` 单元 `< 800` 行）；复跑 10 万次概率 `5σ`、10 万次实体守恒、零 UObject 核验及同机基线耗时/峰值内存对比。
5. **732 行正式验收逐行可追溯**：M2～M6 完成后，原 `HK-CORE-006` 的 159 行原子时刻语义全部由新内核对应验收矩阵承接核销，随后无缝进入 `HK-CORE-005` 的 39 步 573 行正式内容交付；不得用总体测试数替代逐对象验收。每里程碑独立走 CRDocs L2 审核与单步 Git 提交。
6. **硬性止损回退条件**：若 M1 试点超 8 人日仍未通过 KP-01～KP-08，或实测性能/复杂度/重估工期超出用户可接受范围，立即暂停路线 B-Clean，存档 `Kernel/` 试点分支，退回已批准基线 `b5e5d38` 另行启用路线 A（局部重构）或恢复原 28C。
