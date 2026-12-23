# HK-CORE-007｜第 1 轮独立审核

- **Topic**　`HK-CORE-007`
- **Round**　1
- **Review Tier**　`L2`（默认）
- **审核日期**　2026-12-23
- **工作树 / 分支 / 基线**　`D:\TEmp\HeroKill-ArchitectureEval` · `codex/architecture-eval` · `b5e5d3805c3e684ae2baa880d3d44325e5c8c9f2`
- **结论**　`CHANGES_REQUESTED`

[提案](PROPOSAL.md) · [研究](HK-CORE-007/RESEARCH.md) · [需求覆盖](HK-CORE-007/REQUIREMENTS.md) · [验证与成本](HK-CORE-007/VALIDATION.md) · [状态](STATUS.md) · [审核规范](README.md)

## 本轮核对了什么

- **范围与制度**：按 `L2` 尺度独立审核 `HK-CORE-007` 第 1 轮全部材料（[PROPOSAL.md](PROPOSAL.md)、[STATUS.md](STATUS.md)、[RESEARCH.md](HK-CORE-007/RESEARCH.md)、[REQUIREMENTS.md](HK-CORE-007/REQUIREMENTS.md)、[VALIDATION.md](HK-CORE-007/VALIDATION.md)），对照 [PlanDocs/README.md](README.md)、[DECISIONS.md](DECISIONS.md)、[Plan.md](../.claude/Plan.md)、[ProjectMemory.md](../.claude/ProjectMemory.md)、[需求纪要](../.claude/contexts/requirements-2026-12-18.md)、[HK-CORE-006 定稿](HK-CORE-006/PROPOSAL.md)、[28C-05](HK-CORE-006/Steps/28C-05.md)、[MAPPING.md](HK-CORE-006/MAPPING.md) 以及 `HK-CORE-005/Steps/`、`HK-CORE-006/Steps/` 全量任务单；只读核查 `D:\TEmp\HeroKill-28C01\CRDocs\STATUS.md` 与 `D:\TEmp\HeroKill\CRDocs\STATUS.md`。
- **上游三引擎源码与探针**：独立核验 `D:\TEmp\HeroKill-ArchitectureReferences` 下三仓库 Git HEAD、LICENSE 头部与全部引用源码行段，校验 `architecture_probe.lua`、`architecture_probe.py`、`ocgcore.dll` 的 SHA256；本机重新执行 FreeKill 与 YGOPro 探针，逐份核查 XMage `Mage/target/surefire-reports/*.xml`（11 个测试类）。
- **HeroKill 源码与存量统计**：核验 `HEAD` 与批准业务基线 `e9f2c18` 的 `Source`/`Content`/`Tools` 树哈希；逐一打开 [RESEARCH.md](HK-CORE-007/RESEARCH.md#L51-L58) 引用的 6 处 `HeroKillCore` 源码及 [HeroKillArchitectureEvalTest.cpp](../Source/HeroKillTests/Private/HeroKillArchitectureEvalTest.cpp) 全文（490 行）；基于 `git ls-files Source` 重算基线源码文件数、物理行数及测试词法引用；重算 732 条正式验收矩阵行号、60/11/30 对象计数与 39 英雄 `B133～B428` 连续性；检查提案全部本地链接。
- **本机测试环境与独立实测**：Windows 10 x64、UE 5.4.3（注册表解析至 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`）。独立运行 `git diff --check`、`git diff --cached --check`、`.\Tools\Scripts\StaticGuard.bat`（扫描 211 个手写文件，最长 993 行，`ERROR 0 / WARN 0 / INFO 38`，退出码 `0`）、定向测试 `.\Tools\Scripts\RunHeadlessTests.bat --filter StartsWith:HeroKill.ArchitectureEval`（3/3 通过，退出码 `0`，报告 `Run_20261223_103230_b63ca7`）及全量无头测试 `.\Tools\Scripts\RunHeadlessTests.bat`（177/177 通过，退出码 `0`，报告 `Run_20261223_103331_832cb9`），并比对 177 项与原批准 174 项（`Run_20261221_195234_6cc6bb`）的用例全集差集。

## 属实

1. **三项候选引擎的源码事实、许可冲突与隔离探针结果均属实，排除“直接替换接入（路线 C）”的结论成立。**
   - **FreeKill**（`56655d22bd15fe06fd930519aa8a73e4a6674d9c`，GPL-3.0-or-later）：`gameevent.lua#L325-L356`、`gamelogic.lua#L135-L253`、`trigger_event.lua#L77-L206`、`movecard.lua#L45-L58,L165-L213`、`request.lua#L124-L203` 均与描述一致。重跑 `architecture_probe.lua`（SHA256 `187304e2...eb10` 吻合）复现 `FK_NESTED_REQUEST_PASS`、`FK_GLOBAL_PRIORITY_OBSERVED seat2.high,seat6.low,seat4.low` 与 `FK_ABORT_CLEANUP_PASS`，证实其外循环按全局优先级、与本项目席位优先（B68）冲突，且 GPL-3.0 与 UE EULA 不兼容。
   - **YGOPro Core**（`2ba354e0741739576b3a87d6cb69ae4599f8389b`，MIT）：`processor.cpp#L19-L76`、`field.h#L141,L367`（`player_info player[2]`）、`common.h#L14`（`playerid >= 0 && playerid <= 1`）、`ocgapi.cpp#L131-L160`、`mtrandom.h#L114`（单 `std::mt19937`）全部吻合。重跑 `architecture_probe.py`（探针及 `ocgcore.dll` SHA256 均吻合）复现 `YGO_SEVEN_SEATS_OBSERVED [5, 5, 0, 0, 0, 0, 0]` 及两席同种子消息哈希 `9911b624...05b710` 一致，证实原生二席硬编码贯穿核心。
   - **XMage**（`1c23f486b8edb0e3be53dee487a7272298dd2767`，MIT）：`GameImpl.java#L1850-L1906,L2537-L2597`、`GameState.java#L1085`、`RandomUtil.java#L14`（静态共享 `java.util.Random`）及 `ContinuousEffects.java`、`GameStates.java`、`CardTestPlayerAPIImpl.java` 全部核对属实。`Mage/target/surefire-reports` 中 11 个测试类 XML 合计 124 项全部 0 失败 0 错误 0 跳过。JVM、共享随机、全状态复制及 MTG 优先权+LIFO 栈均与 HeroKill 纯 C++ 确定性约束冲突。
2. **HeroKill 现有基线洁净、规模统计准确，且“局部重构（路线 A）优于整核重写（路线 B）”的相对排序成立。**
   - `HEAD`（`b5e5d380`）的 `Source`（`f6b0b832`）、`Content`（`c80c95dc`）、`Tools`（`cb0c347b`）树哈希与业务批准基线 `e9f2c18` 完全一致。
   - 独立重算 `git ls-files Source` 基线规模：`HeroKillCore` 103 文件 27,085 行（其中 `Events/Effects/Skills/Turns` 合计 17,680 行，`Battle` 2,477 行，`Cards+Decks` 3,028 行，`Probability+Seals` 3,208 行，`Heroes+Players+Rules` 538 行）、`HeroKillData` 35 文件 9,663 行、`HeroKillTests` 59 文件 25,969 行、`HeroKill` 3 文件 75 行，与 [VALIDATION.md](HK-CORE-007/VALIDATION.md#L98-L114) 逐项一致。牌区事务、玩家状态、PCG32 三流、万分比与 V2 持久化已有成熟原语，整核重写（77～135 人日）成本显著高于聚焦调度重构（37～63 人日）的判断合理。
3. **HeroKill 现存调度痛点的源码证据属实。**
   - 逐一核对 [HeroKillEventStack.cpp#L446](../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L446)、[HeroKillBattle.h#L874](../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L874)、[HeroKillEventResumeRouter.cpp#L19](../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L19)、[HeroKillSkillExecutor.cpp#L307](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L307)、[HeroKillStrikePlay.cpp#L571](../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L571)（含 `#L708`、`#L800`）与 [HeroKillCardZoneManager.cpp#L195](../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L195)：确有 6 套并行续体/旁栈（`Strike`/`Dying`/`Trick`/`ActiveDamage`/`Judgment`/`SkillTrigger`）与多处调用方通过比对全局事件 ID 猜测是否切入子续体的结构负担。
4. **全部首版需求索引与验收分母核对属实。**
   - [REQUIREMENTS.md](HK-CORE-007/REQUIREMENTS.md) 完整覆盖 A1～5、B1～441、C1～9、D1～7、E1～4 及 13 个原子时刻族；39 英雄区间 `B133～B428` 连续无断层；独立复数 [MAPPING.md](HK-CORE-006/MAPPING.md) 确为 60 英雄技能（55 可授 + 5 专属）、11 独立辅印、30 牌定义；独立复数 `006`（12 份任务单 159 行）+ `005`（39 份任务单 573 行，已排除旧 `28C.md`）= 732 行；146 项 + B202 实机复核清单与需求纪要一致；提案全部本地链接均有效。
5. **隔离原型编译与无头回归属实。**
   - 独立重跑定向测试 3/3、全量无头测试 177/177 均零警告零失败退出码 0；对比基线 174 项报告，全集恰好仅新增 `HeroKill.ArchitectureEval.{AtomicBatchAndSeatOrder,NestedReuseAndReplay,RescueTerminalAndBudget}` 3 项，原 174 项一例未少；StaticGuard 零错零警通过。

## 不成立或说重了

1. **原测试文件词法引用统计混入了未跟踪原型文件且存在子串误计**（[VALIDATION.md#L114](HK-CORE-007/VALIDATION.md#L114)）。原文称“47 个原测试文件提及 `FHeroKillBattle`、30 个提及 `FHeroKillDecisionRequest`、6 个提及 `FHeroKillCardZoneManager`、7 个提及 `FHeroKillBattleRng`”。独立检索基线 59 个已跟踪原测试文件（`git ls-files Source/HeroKillTests`），结果实际为：`FHeroKillBattle` 子串 46 个（整词 `\bFHeroKillBattle\b` 仅 38 个，其余匹配 `FHeroKillBattleRng`/`BattleSettlement`/`BattleTestAccessor`）、`FHeroKillDecisionRequest` 30 个、`FHeroKillCardZoneManager` 5 个、`FHeroKillBattleRng` 6 个。提案扫描目录时把未跟踪的 `HeroKillArchitectureEvalTest.cpp`（含 `FHeroKillBattleRng` 与 `FHeroKillCardZoneManager`）一并计入了“原测试文件”。不推翻接口兼容成本判断，但属事实计数偏差，须在修订时修正。
2. **`git diff --check` 未覆盖未跟踪原型源码，该文件实际存在混用行尾**（[VALIDATION.md#L92](HK-CORE-007/VALIDATION.md#L92)）。`git diff --check` 仅扫描已跟踪差异，不检查未跟踪文件；直检 [HeroKillArchitectureEvalTest.cpp](../Source/HeroKillTests/Private/HeroKillArchitectureEvalTest.cpp) 发现第 9 行（`#include "Probability/HeroKillPermyriad.h"`）为 CRLF，其余 488 行为 LF，且文件末尾无换行符。
3. **原型 `EJob::Heal` 的抽数时点与项目正式规则相反**（[HeroKillArchitectureEvalTest.cpp#L310-L318](../Source/HeroKillTests/Private/HeroKillArchitectureEvalTest.cpp#L310-L318)）。原型在 `Ask(Frame.Subject, {1, 0})` 询问玩家之前就先调用 `FHeroKillPermyriad::TryRoll` 并计入 `Rolls.Attempts`，与已采纳决定（[DECISIONS.md#L44](DECISIONS.md#L44)：可选技能须先询问，放弃不耗随机数且不入有效分母）相反；此外 `Publish()` 直接 `Frames.Add(Window)` 未扣 `UsedBudget`，帧内尚未承载根/父事件 ID 与同席取消语义。虽然 [VALIDATION.md#L77](HK-CORE-007/VALIDATION.md#L77) 已声明其为合成原型，但表内应显式标注“先判后问”差异，防止后续误以为已验证可选技能概率时点。

## 遗漏

### 007-R1-01｜路线 A 与已采纳路线 D（`HK-CORE-006` 28C-01～12）缺少结构对照、同口径成本估算与 `28C-01` 处置口径

影响：用户选型裁定（步骤 1）与正式 Plan 修订（步骤 2）。

**事实**　本项目已正式采纳的 `HK-CORE-006`（`28C-01～12`，尤其是 [28C-05](HK-CORE-006/Steps/28C-05.md)）本身就是在 `b5e5d38` 基线上实施的局部调度重构：已包含强类型事实、全场监听、专用 `AtomicWindow` 帧、唯一栈顶推进循环（05-C）、请求路由与候选重建（05-D）、终局与根预算（05-E）。但 [PROPOSAL.md#L24-L29](PROPOSAL.md#L24-L29) 在选型表中将路线 D（原 28C）的增量人日留空为“按原计划全部验收”，也未对比路线 A 与原 28C 的真实架构差异（核心差异实为：① 用帧自持类型化上下文取代 6 套并行旁栈；② 将 B437 端到端纵切试点前置到开工头 5～8 人日用于早验证/早止损，而不是拖到 `28C-12` 才合拢）。这会导致用户无法判断“路线 A 的 37～63 人日是**替代**原 28C，还是在 28C 之外另增”，也无从比较“采纳 A”与“直接继续 D”的性价比。同时，路线 A 估算下限（37 人日，其中全部回归/审阅修复仅估 8～14 人日）未对照本项目实际 L2 多轮审核历史（28A 6 轮、28B 9 轮、`28C-01` 已至第 4 轮）说明敏感性；`D:\TEmp\HeroKill-28C01` 第 4 轮候选（184/184，待独立复核）的处置也仅笼统提及“复用须经独立复核”。

**最小修正**　在 [PROPOSAL.md](PROPOSAL.md) 与 [VALIDATION.md](HK-CORE-007/VALIDATION.md) 增补“路线 A vs 路线 D（原 28C-01～12）”同口径对比表：
1. 逐项写清两者的架构与顺序差异，明确 `28C-01～12` 哪些产出保留、合并或被替代；
2. 用同一工作包口径给出路线 D 的人日初估区间，明确路线 A 的 37～63 人日属于**替代原 28C 调度重构**而非额外叠加，并在估算说明中注明多轮 L2 审核返工对下限的放大风险；
3. 明确采纳路线 A 后 `D:\TEmp\HeroKill-28C01` 第 4 轮候选的具体处置路径（二选一：先完成第 4 轮独审合入作基线，或仅抽用其目录/写点分析文档后归档该分支）。

### 007-R1-02｜纵切试点门禁第 2 条与 `b5e5d38` 基线现状存在口径冲突（“真实装备 B437、强运”尚未入库）

影响：步骤 3 纵切试点（5～8 人日上限与回退路线 B 的退出判定）。

**事实**　[VALIDATION.md#L136-L137](HK-CORE-007/VALIDATION.md#L136-L137) 要求在 5～8 人日上限内，纵切试点“必须由真实 Battle 行动及提交接口运行**真实装备 B437、强运**、第三方合成监听，包含手牌/装备/判定三区、锁防伤、弃二、重验、一次归零、满/空、窗口取消、全场锚点、子请求、旧令牌、独立 RNG、终局及预算”。独立检索批准基线 `b5e5d38` 的全部已跟踪 `Source/` 与 `Content/` 文件证实：**正式装备 B437（龙鳞刀）在基线中完全不存在**（归属 Step 29K，正式 106 张牌表在 Step 29A 才入库），强运也仅有 Step 28B 的机制级空手钩子（正式英雄技能在 Step 32C）。按字面执行，试点要么被迫提前拉入 29A/29K/32C 正式内容（与 [PROPOSAL.md#L71](PROPOSAL.md#L71)“明确不做”冲突且必然击穿 5～8 人日上限），要么在执行时临时降级为合成夹具而使门禁口径失真。

**最小修正**　修订 [VALIDATION.md#L137](HK-CORE-007/VALIDATION.md#L137) 与 [PROPOSAL.md#L62](PROPOSAL.md#L62)，明确纵切试点的精确定义：
1. 必须走**真实 `FHeroKillBattle` 公开行动/响应提交入口**与**真实牌区/体力/概率/三区弃置与防伤锁机制**，但所装载的 B437 龙鳞刀行为与强运行为使用**最小隔离规则定义**（不引入正式 `Content/GameData` 29K/32C 资产，且绝不充抵 29K/32C 正式对象验收）；
2. 在 5～8 人日预算内明确纵切试点的最小必过子集与量化否决条件（明确哪些边界在试点必证、哪些留待步骤 4 对应切片验证），避免门禁既过载又含糊。

### 007-R1-03｜步骤 4 迁移顺序未将“单一推进循环”置于业务模块迁移之前，且缺少 `HeroKillBattle.h` 行数红线边界

影响：步骤 3～4 实施顺序、混合期架构安全（门禁第 3 条）与工程行数红线（[Rules.md#L57-L61](../.claude/Rules.md#L57-L61)）。

**事实**　[VALIDATION.md#L138](HK-CORE-007/VALIDATION.md#L138) 正确要求混合期“不能形成两套互相嵌套且都会发布事实的调度器”。但 [PROPOSAL.md#L63](PROPOSAL.md#L63) 步骤 4 将迁移排为“状态写点 → 窗口/来源 → 攻击响应、锦囊判定、伤害救援 → 所有技能迁移”，未在迁移任何具体玩法链之前明确先建立“**唯一事件栈推进循环 + 统一帧存储 + 旧处理器单步适配层**”。在旧处理器（`StrikePlay`、`DamagePlay`、`Judgment`、`SkillDamageAndPhaseHooks`）仍各自递归调用 `ResumeTopFrame` 的情况下，若分模块局部迁移而未先收拢推进循环，必然出现新旧两套调度互相嵌套的危险窗口。同时，StaticGuard 实测 [HeroKillBattle.h](../Source/HeroKillCore/Public/Battle/HeroKillBattle.h) 已达 **969 行**（距 1000 行预警仅余 31 行），`HeroKillDelayedPlay.cpp` 935 行、`HeroKillSkillExecutor.cpp` 893 行、`HeroKillSkillEffects.cpp` 840 行；提案称保留 `FHeroKillBattle` 外部入口同时引入统一帧、窗口与桥接接口，却未交代文件拆分边界，实施即会触碰 1000 行红线与 `< 800` 行事件/技能单元设计余量目标。

**最小修正**　调整 [PROPOSAL.md#L63](PROPOSAL.md#L63) 步骤 4 与 [VALIDATION.md#L138](HK-CORE-007/VALIDATION.md#L138)：
1. 将“建立唯一事件栈推进循环 + 统一帧所有权 + 旧业务处理器单步适配（禁旧路径递归推进）”明确排在具体玩法链迁移之前；
2. 明确新调度器、类型化帧栈与全场窗口状态落入 `Source/HeroKillCore/{Public,Private}/Events/` 下独立值类型编译单元，`FHeroKillBattle` 仅以成员组合方式对外保持 API 兼容，同步规划迁出原 6 套并行续体成员以释放 `HeroKillBattle.h` 行数余量。

### 非阻塞备注（不作为打回依据）

- **N01（测试目录洁净）**：若用户采纳路线 A 并启动步骤 2，建议明确 `Source/HeroKillTests/Private/HeroKillArchitectureEvalTest.cpp` 在选型收口后归档或清理（并顺手统一其行尾），避免长期留在 `HeroKillTests` 中混淆 174 项已批准业务回归分母。
- **N02（既有安全门禁承接）**：[DECISIONS.md#L174,L200](DECISIONS.md#L174) 中 `006-05.26` 既定门禁（规则 JSON/牌/技能/辅印拒载测试处理号、Shipping 构建剔除测试注入能力）与性能/10 万次压测基线，应在步骤 2 正式 Plan 修订时显式承接，防止以路线 A 改写 28C 时意外丢失已采纳约束。

## 顺序

建议调整为以下 5 步（明确第 2 轮收敛门、并调整原步骤 4 内依赖次序）：

1. **本案第 2 轮修订与用户裁定**：提案方按 `007-R1-01～03`（并顺带修正 3 处计数/细节偏差）修订 `PROPOSAL.md` 与 `VALIDATION.md` → 独立复核收口 → 用户在路线 A（推荐）、路线 D（原 28C）、路线 B（整核重写）间做最终裁定。
2. **基线冻结、`28C-01` 处置与正式 Plan 修订**：若采纳路线 A，冻结 `b5e5d38` 与 174 项回归，按裁定处置 `D:\TEmp\HeroKill-28C01` 第 4 轮，从 005/006 的 732 行验收与 `006-05.26` 抽取唯一写点与承接映射，产出正式 Plan 修订并独立评审。
3. **隔离分支 B437 纵切试点（5～8 人日上限）**：在独立分支以“真实 `FHeroKillBattle` 公开入口 + 最小隔离规则定义”跑通 B437 三区连续弃置、锁防伤、强运空手补二、窗口取消、全场锚点、子请求与旧令牌、独立 RNG、终局及预算，完成基线差分与余量重估；未达门禁即保存实验并回退基线另审路线 B。
4. **先单一循环、再分批迁移并删除旧推进路径**：先在 `Events/` 独立单元落成“唯一事件栈推进循环 + 类型化帧存储 + 旧处理器单步适配”（守住 `HeroKillBattle.h` `< 1000` 行红线），再按“唯一状态写点 → 全场窗口/来源身份 → 攻击响应/锦囊判定/伤害救援/回合阶段 → 技能与触发”顺序分批迁移并拆除旧旁栈/旧推进入口，每片走 CRDocs L2 独立审核。
5. **收口 13 族原子时刻并恢复 29A～32K、33～39 正式交付**：全部生产入口收敛至唯一调度权威并通过 174 回归与全链路验收后，按既定 005/003 计划推进正式牌、辅印、39 英雄、AI、UI、千局压测与 Win64 离线发行。

## 未核实

- **上游完整构建与运行时**：未在本轮重编 `ocgcore.dll`（核验既有产物 SHA256 并重跑原生 ctypes 探针）或从零重跑 XMage Maven（核验既有 11 份 `surefire-reports` XML 共 124 项 0 错）；未构建 FreeKill Qt6 房间/大厅或 XMage `Mage.Tests` 完整套件。
- **并行工作树**：遵循暂停 28C 指示，未在 `D:\TEmp\HeroKill-28C01` 执行构建或代码复审（仅只读核对其 `CRDocs/STATUS.md`）。
- **性能、内存与产能基准**：尚未实测路线 A 纵切后的同机耗时、峰值内存与 256 根预算实际余量；37～63 与 77～135 人日均无本项目历史人均产能校准，须在步骤 3 试点后实测修订。
- **既有业务未决假设**：146 项 + B202 手游实机复核、B439 逐牌花色点数、B440/441 数值配表与干净机离线演练仍延续既定未决假设，不在架构选型阶段核销。

## 结论

本轮 `L2` 独立审核结论为 **`CHANGES_REQUESTED`**。

提案对 FreeKill、YGOPro Core、XMage 三项候选引擎的源码调研、许可分析与隔离探针均经独立复核属实，**“不直接引入外部引擎（排除 C）、优先局部重构调度核心（路线 A）而非整核重写（路线 B）”的大方向判断扎实可信**。但在交由用户正式拍板并启动下一步之前，存在三项直接影响决策比较与下一步执行边界的实质问题（`007-R1-01` 缺失路线 A 与已采纳 28C/路线 D 的结构及同口径成本对照与 `28C-01` 处置；`007-R1-02` 试点门禁“真实装备 B437、强运”与基线 `b5e5d38` 现状口径冲突；`007-R1-03` 步骤 4 未把单一推进循环前置且缺 `HeroKillBattle.h` 969 行拆分边界），外加 3 处可顺手修正的计数/原型标注细节。

交由提案方按 `007-R1-01～03` 修订进入第 2 轮复核（预计 1 轮可收敛）；用户亦可基于本审核意见直接作出路线裁定并指定下一步动作。
