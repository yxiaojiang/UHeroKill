# HK-CORE-007 隔离验证和成本估算（第 1 轮）

## 环境与基线

- Windows 10 x64，i7-9750H 6 核 12 线程、16 GiB，UE 源码 5.4.3、VS2022 MSVC 14.38。
- 工作树 `D:\TEmp\HeroKill-ArchitectureEval`，分支 `codex/architecture-eval`，HEAD `b5e5d3805c3e684ae2baa880d3d44325e5c8c9f2`，Source 树 `f6b0b832a233b7e7586bb4bf47fda8be1ece9c2a` 与业务批准基线 `e9f2c18` 一致；Content 树 `c80c95dccde3d2b0479c99632b2e691a6eb067da`、Tools 树 `cb0c347b33d3c5e660b02db802dfbfdf3439a250` 同样一致。
- `D:\TEmp\HeroKill-28C01` 的未提交第 4 轮候选（184 项历史执行，待独立审核）未带入本树。以已批准业务基线 174 项为回归分母。
- 研究仓库在 `D:\TEmp\HeroKill-ArchitectureReferences`。上游实际 git HEAD 见 [RESEARCH](RESEARCH.md)。探针只处理合成内容。

## 上游原始源码执行记录

以下命令在对应研究项目目录运行。依赖均位于同级 deps 目录，UE 产品没有引入该目录或运行时。证据日期 2026-12-23。

### FreeKill

Lua 5.4.8 官方源包编译的独立 Lua.exe。命令（PowerShell）：

```powershell
& ..\deps\lua.exe .\architecture_probe.lua
```

探针 SHA256 `187304e2f9f2d874a1370a69b6e47db47b5b5aecb1873cb3d94d91c69e17eb10`，文件名 `FreeKill/architecture_probe.lua`。运行原样 GameEvent、GameLogic、TriggerEvent 以及 middleclass、Util，room 宿主模拟。输出：

```text
FK_NESTED_REQUEST_PASS parent.start,child.start,draw.start,draw.done,draw.clear,child.done,child.clear,parent.done,parent.clear
FK_GLOBAL_PRIORITY_OBSERVED seat2.high,seat6.low,seat4.low
FK_ABORT_CLEANUP_PASS abort.start,abort.clear
FK_PROBE_COMPLETE actual_source=GameEvent,GameLogic,TriggerEvent host=mock
```

等待收到输入前轨迹仅为 parent.start、child.start、draw.start。恢复后完成所有清理再恢复父栈。全局优先级顺序已经实际观察。完整 FreeKill Qt 房间与游戏大厅没有构建，也没有验证全体真实技能。

### YGOPro Core

[上游 Windows 构建流程](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/.github/workflows/build.yml)使用 Premake5 beta8、Lua 5.4.8 和 MSBuild 17.14.19。Release x64 编译成功。Lua 源包 SHA256 `4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae`，Premake ZIP SHA256 `e64ce2ed8778e0098f63674cca61fe33941b5f0c8d9a4afd651152bdea3758ab`，均与上游工作流核验值一致。输出 `YGOPro-Core/build/bin/x64/Release/ocgcore.dll` SHA256 `3f81c306d8455ae2523530bace5371ac3ce28714d0cf6c55a93ec904b4ccbf78`。

```powershell
python .\architecture_probe.py
```

原始 C API + 合成卡数据库，探针 SHA256 `591285cb31fc8be572a21120cb1905a6f0c02f7e0d68372dd106421fce6e3b09`。第一次探测确定链响应类型 16，更新夹具对应行为后，连续运行同种子两次：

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

两席确实恢复及轮转，5 个额外席均无法插入。消息一致不代表本项目各独立概率流或槽位互换契约。

### XMage

JBR Java 25.0.2（本机 Rider）和 Apache Maven 3.9.11，Maven ZIP SHA512 `03e2d65d4483a3396980629f260e25cac0d8b6f7f2791e4dc20bc83f9514db8d0f05b0479e699a5f34679250c49c8e52e961262ded468a20de0be254d8207076`，已核验。以本地隔离仓库下载依赖；核心 Mage 模块执行：

```powershell
$env:JAVA_HOME = 'C:\Program Files\JetBrains\JetBrainsRider\jbr'
& ..\deps\apache-maven-3.9.11\bin\mvn.cmd -B -f Mage/pom.xml '-Dmaven.repo.local=D:\TEmp\HeroKill-ArchitectureReferences\deps\maven-local' test
```

2026-12-23 10:22:49 +0800，上游输出 `Tests run: 124, Failures: 0, Errors: 0, Skipped: 0`，`BUILD SUCCESS`，总时长 08:31（含首次依赖下载）。11 个测试类 XML 见 `XMage/Mage/target/surefire-reports`，包括 ContinuousEffectImplTest、WatcherTest、ManaAbilityCopyIsolationTest、RoleAssignmentTest 等。完整 Mage.Tests 卡组/服务器套件未跑，124 项证明核心模块自身可构建且已有基础回归，支撑范围以源码和试验各自证据为准。

## HeroKill 隔离纯 C++ 验证

实际源代码 [HeroKillArchitectureEvalTest.cpp](../../Source/HeroKillTests/Private/HeroKillArchitectureEvalTest.cpp)。共 490 物理行，仅测试模块，复用已审 `FHeroKillCardZoneManager`、`FHeroKillPlayerState`、`FHeroKillBattleRng`、`FHeroKillPermyriad`。测试自有类型化帧、监听者 ID、历史事实、实时身份复核、单活动请求和事件预算等均为原型。

| UE 用例后缀 | 实测内容 | 证明边界 |
| --- | --- | --- |
| NestedReuseAndReplay | 7 席；弃最后手牌→摸二→全场承接→第三方概率回复挂起→帧恢复→第二次重查新手牌；拒绝旧序号/令牌；等待不重复 RNG；逐牌3次/批2次；同种子逆注册轨迹一致 | 合成监听及请求，不含完整生产 B437 技能条件；第二选只覆盖手牌，未覆盖装备、判定，真实 ObserverView 和技能 registry 留待纵切 |
| AtomicBatchAndSeatOrder | 两张相同 ID 的无效请求原子拒绝、无移牌窗口；真实批两张成功后触发一次归零与两张摸；锚点席6 低优先先于席5 高优先 | 真实牌区原语、模拟展示与监听列表，未测登记/撤销所有来源世代 |
| RescueTerminalAndBudget | 负体力 -1→0→1，两次合成救援；人类阵亡即阻断后续帧；刻意自触发循环按根预算停止 | 使用真实体力原语，救援顺序和敌友过滤及完整死亡清理尚未接产品，预算 12 仅试验，256 生产契约仍待验证 |

原型证明复用可行、栈可执行、回归门禁可运行。未完成真实生产入口穿透、全 13 类时刻、根/父事件完整 ID、实际 UI/AI、终局栈回收或性能证明。不得将上述三项用例视为 28C 正式验收。

运行命令：

```powershell
.\Tools\Scripts\StaticGuard.bat
.\Tools\Scripts\BuildEditor.bat
.\Tools\Scripts\RunHeadlessTests.bat --filter StartsWith:HeroKill.ArchitectureEval
.\Tools\Scripts\RunHeadlessTests.bat
```

最终 StaticGuard 实扫 211 个手写文件，ERROR 0 / WARN 0 / INFO 38（既有提示），最长 993 行。首次干净编辑器构建发现探针缺少 BattleRng 完整头文件，补充 include 后原路径增量编译成功（退出 0）。定向报告 3/3、全量报告 177/177，均零警告成功、零失败、零未跑和执行中。对照原批准 [174 项报告](../../../HeroKill/AutomationReports/Run_20261221_195234_6cc6bb/index.json)，fullTestPath 集合恰好新增三个 ArchitectureEval 项，未减少原用例。
- [定向报告](../../AutomationReports/Run_20261223_102103_53fb89/index.json)
- [全量报告](../../AutomationReports/Run_20261223_102342_73147b/index.json)

这些报告为本机生成、Git 忽略的产物，复核者可重新执行命令。Git 差异检查通过，原型源码及提案未发现尾随空白；提案本地文件链接及引用上游 Git 对象路径均检查存在。

## 现有规模及成本基础

基于批准业务 Source 的 .h/.cpp/.cs 文件物理行统计，含空行及注释。源规模衡量阅读及迁移影响，不能直接作为改写行数比例。

| 主模块 | 文件数 | 行数 | 路线 A |
| --- | ---: | ---: | --- |
| HeroKillCore | 103 | 27,085 | 仅针对调度及涉及事实所有权的存量代码调整 |
| 其中 Battle | 4 | 2,477 | 保留外部入口、替换推进权威 |
| Events | 12 | 3,630 | 重点重构事件、响应、时序 |
| Effects | 21 | 7,005 | 分步迁移状态写点和业务原语 |
| Skills | 22 | 6,522 | 统一来源/机会、改依赖边界 |
| Turns | 2 | 523 | 统一回合阶段推进 |
| Cards + Decks | 13 | 3,028 | 优先复用实体和值类型、事务 |
| Heroes + Players + Rules | 6 | 538 | 优先复用角色/玩家/规则数据 |
| Probability + Seals | 18 | 3,208 | 保留 RNG、阈值及配印模型 |
| 其他 Core 根文件 | 5 | 154 | 保持模块依赖 |
| HeroKillData | 35 | 9,663 | 复用仓库、配装、存档和经济；局外结算适配 |
| HeroKillTests | 59 | 25,969 | 174 原有路径保留含义，测试适配 |
| HeroKill 壳 | 3 | 75 | 维持 UE 边界 |

Events/Effects/Skills/Turns 合计 17,680 行为 A 的主要审阅范围；加上 Battle 入口与写点边界，实际修改范围待试点细化。词法检索发现 47 个原测试文件提及 FHeroKillBattle、30 个提及 FHeroKillDecisionRequest、6 个提及 FHeroKillCardZoneManager、7 个提及 FHeroKillBattleRng。这说明直接替换都必须重新验证现有接口及结果。涉及多个名称的文件可重叠，出现字样不代表实际直接依赖。

## 迁移增量成本（人日）

假设一名熟悉当前业务和 UE 的工程人员，已有用例与需求可重用，工期含实现、测试、提交交接和独立审阅修复余量（不含等待用户审核的自然日）。只计架构迁移增量，后续首版缺失玩法、现有计划未实现部分和 UI/发行两路线均另需。无历史人均产能校准，区间为估计而非承诺。

| 工作包 | A 局部重构调度和受影响入口 | B 整体规则核心重写 |
| --- | ---: | ---: |
| 基线、状态接口、唯一写点与试点夹具 | 3～5 | 15～25（还需重建牌区/玩家/生命周期） |
| 事件事实、全场窗口、来源身份、顺序 | 6～10 | 10～18 |
| 类型帧、请求作用域、子树/根预算/终局 | 8～14 | 10～18 |
| 业务入口、攻击/判定/伤害/回合等迁移 | 12～20 | 20～35（重建规则原语） |
| 概率、配印、外部 Data 与接口兼容 | 计入前项 | 8～14 |
| 174 回归、差分轨迹、契约验收与审阅修复 | 8～14 | 14～25 |
| **合计** | **37～63** | **77～135** |

A 预计复用状态底座，优先集中 5 个模块的执行责任。B 虽有新结构自由度，却需要重做已有正确状态语义并处理旧 API/用例和长期迁移。直接接入上游的工作量无法合理估到小于 B，因为 FreeKill 涉及 UE 不兼容许可和语言边界，YGOPro 需重写贯穿核心的席位与规则，XMage 需跨 JVM/纯 C++ 和调度语义；若用户愿变更这些约束，另案做估算。

## 迁移与退出条件

以下是待审核的正式实施门禁，并非本轮实验已达到标准。

1. 先冻结批准基线、原测试和 732 验收映射；建立按状态字段/入口的唯一写点责任表。复审 28C-01 现有清单，按原子时刻 13 族核对真实入口。A 试点人日包含于前述工作包，建议 5～8 人日上限，达到后提交证据及重新估算。
2. 纵切必须由真实 Battle 行动及提交接口运行真实装备 B437、强运、第三方合成监听，包含手牌/装备/判定三区、锁防伤、弃二、重验、一次归零、满/空、窗口取消、全场锚点、子请求、旧令牌、独立 RNG、终局及预算。相同输入运行两次及等价槽位交换，事件/记录/RNG 消耗、合法状态与终局原因逐项相同；对比批准实现的稳定规则，不将旧缺陷定为期望。
3. 逐步迁移前，确保一条生产入口只通过一个调度器获得推进权；跨新旧边界仅经有版本和生命周期定义的桥接接口。先拆状态写点和帧依赖，随后迁移完整业务链，成功后删除替代旧推进路径。未迁移入口需有独立责任，不能形成两套互相嵌套且都会发布事实的调度器。
4. 现有 174 路径全部成功且玩法条件未弱化；新增纵切、负例、全局监听、死亡与回放测试通过；StaticGuard 零错误、构建和 Git 检查通过。统计 10 万次概率及既有 10 万次实体守恒/零 UObject 组；比较同机同输入基线运行耗时和内存，报告中位与最坏，性能预算待基线实测后正式裁定。
5. 对 732 条逐行登记迁移、未来实现与交付点，执行到各正式步骤时核销；不得用总体测试数替代逐对象验收。每个切片走 CRDocs 独立评审，失败留痕并回到已批准入口。
6. 若试点不能保持基线 API、真实链完成顺序、唯一写点、可见投影或确定性，或表现/新增成本超过用户接受范围，暂停 A，存档试点，在原批准提交上开启 B 另案评审。原 28C 和 Step29 已保全候选可独立比较和复用。用户正式采纳并更新 Plan 后才能恢复实施。
