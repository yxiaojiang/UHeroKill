# HK-CORE-007 战斗内核 C++ 架构设计、123 机制迁移映射与 1 周试点规格（第 3 轮）

本文件定义**路线 B-Clean（留底座、参考成熟机制、以 HeroKill 契约实现原生 C++ 战斗内核）**的参考与权属红线、精确源码边界、`D:\Soft\LanChat\ReceivedFiles\123` 核心战斗逻辑的 C++ 迁移与规则适配蓝图、五大核心构件，以及采纳后 **M0 基线复验 + M1 1 周（5～8 人日）最小骨架试点**的可执行验收与止损门禁。

## 1. 参考边界、工程硬红线与权属合规

1. **参考机制与许可/权属边界（响应 `007-R2-01`）**：
   - **已核实源码与权属事实**：本地参考工程 `D:\Soft\LanChat\ReceivedFiles\123`（`CMakeLists.txt:8` 标示 `FreeKill 0.5.27`，无 `.git`）根目录缺失 `LICENSE` 与源码许可头；经独立 SHA256 核验，其 `lua/server/gamelogic.lua`、`lua/core/trigger_event.lua`、`lua/server/request.lua` 与本地带 GPL v3 `LICENSE` 的参考 FreeKill 仓库（`56655d22bd15fe06fd930519aa8a73e4a6674d9c`）完全字节一致（SHA256 前缀 `6783FC27`、`D834CFDA`、`B16B07DA`），`gameevent.lua` 与多个 `ltk` 事件文件存在差异。缺失 `LICENSE` 不能推定独立权属，且仅转换编程语言不能单独解决许可来源问题；[Epic EULA](https://www.unrealengine.com/eula/unreal) 明确将 GPL 列为非兼容许可。
   - **本阶段落地策略**：遵循用户“深入借鉴 `123` 核心战斗逻辑、优先用原生 C++ 表达成熟机制、避免无谓从零设计”的指示，本案采用**可追溯行为规格映射 + HeroKill 原生 C++ 实现**——吸收 `123`（父子事件树/清栈/请求挂起/出牌响应/体力濒死/判定流程）、YGOPro Core（纯 C++ 强类型步骤状态机帧）与 XMage（先替代再提交、状态检查、脚本化测试）的成熟流程架构，全部按 HeroKill 已采纳玩法契约（A～E、B1～B441、005/006）以纯 C++ 独立表达与轨迹验证；**不将上游 Lua 源码逐文件直译作为 M1 前置条件**，亦不宣称未经法律审计的“绝对严格净室”结论。若日后取得覆盖具体上游文件的兼容授权，再逐文件登记可迁入范围。
   - **优先复用项目既有纯逻辑**：基线 HeroKill 自身已经过审验的牌区原子事务、概率/万分比/三流 PCG32、合法性查询、单将配装参数消费、距离与有效花色规则，经依赖核查后优先抽取或直接复用，绝不重复造轮子。
2. **HeroKillCore 纯内存与确定性红线**：仅依赖 UE `Core`；热路径零 `UObject` 分配；纯整数运算（无浮点）；禁文件 I/O、系统时间与非 PCG32 随机源；洗牌 / 技能 / AI 三流严格隔离。
3. **反上帝类与单文件行数红线**：新内核代码集中于独立目录 `Source/HeroKillCore/{Public,Private}/Kernel/`，按生命周期与单一职责拆分为高内聚小单元，设计目标单文件 `< 800` 行，严守 `1000` 行预警 / `1500` 行硬上限；M1～M5 隔离建设期**零修改** 968 行的 `HeroKillBattle.h`，全程不引入生产期新旧双调度器互调。
4. **安全测试注入边界（继承 `006-05.26`，自 M1 起落地）**：受控测试事实、最小隔离规则定义注入与受限测试访问器严格隔离在 `#if WITH_DEV_AUTOMATION_TESTS` 守卫内，测试许可仅由受限构造器显式授予，不得由 JSON、普通开局或全局测试状态推导。自 M1 起公开生产入口 `TryStart` 即拒绝测试保留处理号；M2 补齐正式/演示 JSON、技能/主辅印/装备/规则 `effectHandlers` 与牌引用的全拒绝测试，Shipping 构建验证剔除测试注入能力（当步环境不足记 CRDocs 由 Step 39 核销）。

## 2. 精确源码切分与解耦边界（基线 `b5e5d38`，逐文件闭合）

经基线 `git ls-files Source` 逐文件物理行统计（`.h/.cpp/.cs`，含注释与空行）及头文件 `#include` 实查，`HeroKillData`（35 文件 9,663 行）仅直接包含 9 个 Core 底座头文件（`Cards/HeroKillCard{Attributes,Definition}.h`、`Decks/HeroKillDeckDefinition.h`、`Heroes/HeroKillHeroDefinition.h`、`Probability/HeroKillPermyriad.h`、`Seals/HeroKill{SealDefinition,SealLoadout,SingleHeroLoadout}.h`、`Skills/HeroKillSkillDefinition.h`），**对旧战斗调度零直接 include**，但存在一条跨层传递依赖与测试联验边界：
- **传递依赖**：`Seals/HeroKillSingleHeroLoadout.cpp:80` 调用旧 `Skills/HeroKillSkillEffects.cpp:689` 的 `FHeroKillSkillEffects::DoesSkillConsumeNumericParamForCards`；
- **跨层测试联验**：`HeroKillS26LoadoutValidationAndManifestTest.cpp:333,349` 与 `HeroKillS27ProgressionAndMigrationTest.cpp:78,108,149,164,208` 构造真实 `FHeroKillBattle` 校验单将预览与开局一致性。

精确归属与行数闭合如下（与 [VALIDATION.md](VALIDATION.md#现有规模及成本基础) 100% 同口径）：

| 归类 | 精确源码范围 | 文件数 | 行数 | 处置策略与解耦边界 |
| --- | --- | ---: | ---: | --- |
| **完整保留：Data 层** | `Source/HeroKillData/`（全量） | 35 | 9,663 | **保持原 API 与存档实现**。JSON 整批校验、SQLite V1→V2、坏库恢复、唯一实例背包、商店与 `BattleId` 幂等结算零改写；涉及配装预览与开局一致性的跨层联调于 M2/M5/M6 接入新内核验真 |
| **完整保留：Core 纯值底座** | `HeroKillCore.Build.cs`(1/27)、Core 根 `Health/Module`(4/127)、`Cards/`(6/1,194)、`Decks/` 除 `HandEmptyFacts`(5/1,667)、`Heroes/`(2/173)、`Players/`(2/201)、`Probability/`(10/1,464)、`Rules/`(2/164)、`Seals/HeroKillSealDefinition.{h,cpp}` + `SealLoadout.h`(3/356)、`Skills/HeroKillSkillDefinition.h`(1/213)、`Turns/HeroKillTurnPhase.h`(1/38) | 37 | 5,624 | **完整保留并直接复用**。复用七牌区原子移牌 `FHeroKillCardZoneManager::MoveCards`、结算区归属查询、`FHeroKillPlayerState` 负血写入、PCG32 三流、万分比、距离/基础战斗规则、牌/英雄/技能/印静态定义与六阶段枚举 |
| **保留并抽离唯一能力真值** | `Seals/HeroKillSingleHeroLoadout.{h,cpp}` | 2 | 581 | **保留**。在 M2 将 `HeroKillSkillEffects.cpp:689` 的 `DoesSkillConsumeNumericParamForCards` 抽离为中立只读模块 `Skills/HeroKillSkillCapabilityQuery.{h,cpp}`（带 `CardsById` 与 `FHeroKillSkillDefinition` 上下文），完整保留 `TargetCount`（`TargetRule != "None"`）、`DrawCount / Heal / DamageDelta`（对应 handler）及 `Distance / AttackRange`（`EFF_VIRTUAL_CARD_CONVERT` 的 `VirtualCardId` 存在且首效果为 `EFF_DEAL_DAMAGE`）四类判定，严禁降级为普通 handler 白名单；由旧执行器（隔离期）、单将配装校验、新内核三方共用唯一真值 |
| **隔离替代（可抽取纯规则）：旧战斗实现** | `Battle/`(4/2,477)、`Events/`(12/3,630)、`Effects/`(21/7,005)、`Skills/` 除 `SkillDefinition.h`(21/6,309)、`Turns/HeroKillTurnFlow.cpp`(1/485)、`Decks/HeroKillHandEmptyFacts.{h,cpp}`(2/167)、`Seals/HeroKillSeal{Binding,Loadout,Runtime}.cpp`(3/807) | 64 | 20,880 | **建设期原样不动**；在独立 `Kernel/` 目录重写单一调度器与业务帧。经依赖核查后，可从旧模块抽离无 `FHeroKillBattle` 耦合的纯值/纯规则复用（见下表），其余旧调度成员与 6 套旁栈在 M6 全量等价通过并切流后整块拆除 |
| **完整保留：工程壳与构建目标** | `Source/HeroKill/`(3/75)、`Source/HeroKill*.Target.cs`(2/64) | 5 | 139 | **完整保留** |
| **测试分层继承（基线 174 项）** | `Source/HeroKillTests/`（已跟踪 59 文件，含 53 测试 `.cpp` + 1 模块 `.cpp` + 3 夹具 `.h` + 1 模块 `.h` + 1 `.Build.cs`） | 59 | 25,969 | 精确分为 **46 项纯底座/数据/工具测试**（原样保留）+ **5 项跨层配装/注册测试**（M2/M5/M6 双层继承）+ **123 项战斗测试**（M2～M5 按域逐步迁入新入口对照验证，M6 全量补齐切流）；详见 [VALIDATION.md](VALIDATION.md#批准基线-174-项逐类迁移映射与发现口径) |
| **全仓 `Source/` 合计** | `HeroKillCore` 39 保留(6,205) + 64 替代(20,880) = 103(27,085)；非测试保留合计 79(16,007) | **202** | **62,856** | **逐文件算术完全闭合** |

### 既有旧战斗模块中的“可抽取纯规则 vs 淘汰旧调度成员”清单（响应 `007-R2-04`）

| 旧模块 | 可抽取复用的纯值/纯规则（去 `FHeroKillBattle` 耦合） | 明确淘汰的旧调度成员（M6 切流拆除） |
| --- | --- | --- |
| `Battle/`（4 文件 2,477 行） | 座位开局静态 DTO（`FHeroKillBattleSeatConfig`、`FHeroKillBattleStartRequest` 静态配置契约，由新内核提供兼容适配入口） | `FHeroKillBattle` 968 行上帝结构、6 套活动单例与并行旁栈（`Strike/Dying/Trick/ActiveDamage/Judgment/SkillTrigger`）、旧 `HeroKillBattleTestAccessor` |
| `Turns/`（2 文件 523 行） | `HeroKillTurnPhase.h`（38 行六阶段枚举，已列入保留底座） | `HeroKillTurnFlow.cpp`（485 行，直接读写旧 Battle 字段），M3 由新 `Kernel` 轮/回合/阶段帧替代 |
| `Skills/`（22 文件 6,522 行） | `HeroKillSkillDefinition.h`（已保留）；`DoesSkillConsumeNumericParamForCards` 抽为中立能力查询（M2）；`HeroKillEffectiveSuit` 有效花色纯派生规则（M4/M5）；`FHeroKillSkillContributor` 与 `EHeroKillSkillInstanceSource` 多来源贡献者值语义（M2/M5） | 旧 `HeroKillSkillRegistry.cpp`（耦合 `FHeroKillBattle`）、`SkillExecutor`、`SkillEffects`、`SkillChain`、`SkillInteraction`、`SkillRecheckAndQueue`、`VirtualCardConvert` 等 21 文件（6,309 行） |
| `Seals/`（8 文件 1,744 行） | `SealDefinition`、`SealLoadout.h`、`SingleHeroLoadout`（5 文件 937 行，已保留）；纯槽位容量/冲突校验规则与单将校验共享 | `SealBinding.cpp`、`SealLoadout.cpp`、`SealRuntime.cpp`（3 文件 807 行，绑定旧 Battle 执行期） |
| `Decks/HandEmptyFacts`、`Events/`、`Effects/` | 牌区与概率底座已全保留；旧效果中的纯合法性/费用/目标距离计算核查后按需抽为无状态函数 | `HandEmptyFacts`（由新移牌唯一写点直出投影）、全部旧 `Events/`（12 文件）与 `Effects/`（21 文件）续体和递归恢复入口 |

## 3. `123` 核心战斗逻辑的 C++ 迁移与 HeroKill 规则适配蓝图（响应 `007-R2-01`）

下表以 `D:\Soft\LanChat\ReceivedFiles\123` 实查源码为行为规格参照，将六大成熟战斗机制逐一映射到新 C++ 内核目标模块、交付里程碑、必须按 HeroKill 已采纳规则修改的不兼容行为与对应验收口径：

| 123 实际入口（行为参照） | 可借鉴的成熟机制 | 必须按 HeroKill 规则修改的不兼容行为 | 目标 C++ 模块（`Kernel/`）与里程碑 | 对应验收口径 |
| --- | --- | --- | --- | --- |
| `lua/server/gameevent.lua:323–355`<br>`lua/server/gamelogic.lua:135–260`<br>`lua/server/request.lua:124–210` | 事件父子栈（`parent`、单调 `id`、`event_recorder`）、统一调度外循环、`exit/extra_exit` 正常收尾与 `killed` 中断标记、请求挂起/等待/恢复模型 | 1. Lua 协程改为纯 C++ 值类型事件帧 + 按类型分池上下文 + `Step` 游标，零堆多态、热路径零 `UObject`；<br>2. 废除 `123` 的 `NoEventDraw` 与联网/定时器/CBOR 轮询；改用全局唯一活动 `FHKDecisionRequest`（局号/序号/席位/来源事件号/种类/不透明令牌），每次子帧返回重开必重读局面并重签序号与全套令牌；<br>3. 落地默认 256 根预算及写入前预留（`006 28C-05-E`），超限置 `BudgetExceeded` 诊断而非平局；<br>4. 严格分离正常退出清理 `ExitClean` 与中断/终局内部释放 `AbortClean`——终局只释放内部帧/请求/待消费结果，禁止像 `123` `ClearEvent` 那样再派玩法 | `HKEventFrame.h`<br>`HKFramePools.h`<br>`HKCombatKernel.{h,cpp}`<br>`HKRequestRouter.{h,cpp}`<br>**M1（骨架）→ M2（全目录）** | M1 `KP-01,05,06,07,08`；006 `28C-01/02/05` |
| `lua/core/trigger_event.lua:77–210`<br>`ltk/core/skill_type/trigger.lua:41–116` | 事件驱动触发管线：`triggerable` 筛查 → `cost` 询问与付费 → `use` 执行 → `trigger_break` 打断；条件/费用/效果职责清晰分层 | 1. **废除全局优先级外循环**（探针已实证其先触发远席高优，与 B68 冲突），严格执行：**明文专项依赖 → 回合归属席起逆时针存活席 → 同席强制技稳定序 → 同席同级可选技由持有者自选（禁按槽位）**；<br>2. **废除 `skill.name` 单名计数**，改为 `(SourceInstanceId, SourceGeneration)` 区分原生/主印/独立辅印/装备/状态，出队与确认双点重验；<br>3. 补齐 B65/B71/B72 取消范围（单项放弃 vs 进支付后取消仅关本人本机会剩余可选，不关强制项、他人或子机会）；<br>4. 严格**先询问可选发动、确认后再锁修正扣费与掷概率**（放弃零消耗），移除 `trigger.lua:62` `os.getms()` 计时判断 | `HKTriggerWindow.{h,cpp}`<br>`HKSourceRegistry.{h,cpp}`<br>`HKSkillCapabilityQuery.{h,cpp}`<br>**M1（最小窗）→ M2（全场注册）→ M5（多来源联动）** | M1 `KP-02,04`；006 `28C-03/04/11`；S19/S20/S21/S24/S25 |
| `ltk/server/events/movecard.lua:43–56,128–215`<br>`ltk/server/events/gameflow.lua:149–328,371–490` | 移牌前后时机（`BeforeCardsMove / AfterCardsMove`）、装备安装/卸载生命周期挂钩；`Round → Turn → Phase` 树形回合与额外回合结构 | 1. **禁止照搬 `movecard.lua` 逐条静默过滤无效项**：必须直接经已验收 `FHeroKillCardZoneManager::MoveCards` 执行**整批原子提交/拒绝**，提交后由唯一写点产出不可变事实，精确投影按批、按单牌、整批一次空手与装备来源撤回重验；<br>2. 按 HeroKill 规则实现 2～7 席双阵营环、任意 `FirstActiveSeat`、六阶段实进/跳过、B132 回合归属者非终局死亡过点清理、100 轮限（JSON 可配）与双空零进展和局、三路独立 PCG32；移除 `123` 的 `rest` 休整、`faceup` 翻面与 999 轮硬平局 | `HKCardMoveWritePoint.{h,cpp}`<br>`HKTurnPhaseFrames.{h,cpp}`<br>**M1（移牌写点）→ M2（13 族事实）→ M3（回合六阶段与预检）** | M1 `KP-01,03`；006 `28C-06/07`；S09/S10/S28/S28A |
| `ltk/server/events/usecard.lua:170–299,310–383,407–479` | `UseCard / RespondCard / CardEffect` 三层清晰职责边界（前置拦截 → 移入结算区 → 声明与指定目标 → 逐目标生效与打消 → 收尾） | 1. 保留 `0..N` 实体底牌与虚拟牌转化、支付前只读模拟预检（28B）、结算区 `EventId` 归属（已被技能取走之底牌不误弃）；<br>2. 落实修订版 B76 发起者中途死亡止后续目标（预留 B289 单技能豁免）、目标转移/接管后重算防御、强命与标记（B222/B273）；<br>3. **关键修改**：`123` 的 `UseCard:clear` 与 `RespondCard:clear` 会触发 `CardUseFinished / CardRespondFinished` 并移牌；HeroKill 将正常收尾（`ExitClean` 允许结清合法非终局收尾子树）与终局/中止（`AbortClean` 禁派玩法、禁移牌）彻底分离 | `HKCardPlayFrames.{h,cpp}`<br>`HKStrikeAndTrickFrames.{h,cpp}`<br>`HKPrecheckService.{h,cpp}`<br>**M3（出牌/预检）→ M4（攻防/锦囊全链）** | 006 `28C-08/10`；S12/S14/S19B/S22/S28A/S28B |
| `ltk/server/events/hp.lua:53–159,181–293,349–451`<br>`ltk/server/events/death.lua:21–60,79–137` | `Damage / LoseHp / Recover → ChangeHp → Dying → Death` 分层子事件链、伤前拦截/修正与伤后分派结构 | 1. 严格分离**伤害 / 体力流失 / 支付体力**三态，直接复用 `FHeroKillPlayerState` 负血写入；不照搬三国杀铁索连环 `chained` 与 `shield`；<br>2. **关键修改（B81 濒死）**：`123` `Dying:main` 仅单轮遍历 `getAlivePlayers()`；HeroKill 须从回合归属席起逆时针跳过敌方（预留吕雉鸩杀破例），整轮存在实际回复且仍 `≤ 0` 时重开新一轮，使前轮放弃盟友获得再救机会；<br>3. **关键修改（B83/C6 终局）**：`123` `Dying:clear` 中断后仍发 `AfterDying`、`Death` 仍跑 `BuryVictim`；HeroKill 真人席阵亡立即判负并全栈 `AbortClean` 截断一切后续（含死亡清区、禁发 `AfterDying`）；非终局死亡先专属移牌再清余牌 | `HKVitalityWritePoint.{h,cpp}`<br>`HKDamageDyingFrames.{h,cpp}`<br>**M1（最小伤害/濒死/终局）→ M4（完整生命与死亡链）** | M1 `KP-06`；006 `28C-09`；S13/S19A/S28/S28A/S28B |
| `ltk/server/events/judge.lua:21–123,147–185` | 四步判定骨架（开判 → 翻牌入结算区 → 逐人改判 → 结算与回收）及 `changeJudge` 换牌接口 | 1. 延时牌先走完整无懈可击奇偶链，再进四步判定；<br>2. 支持翻前取消（延时牌原位留置、区别于技能本回合封锁与防具仅本次禁重判）；<br>3. **无牌可判不触发改判、不算失败**（传递型仍尝试传递）；<br>4. 按实际判定者有效花色求值（不改原牌面），改判旧牌立弃（除明文交换技）；最终牌先过取牌窗口，已被取得则不再弃置或传递 | `HKJudgmentFrames.{h,cpp}`<br>`HKDelayedCardFrames.{h,cpp}`<br>**M4（判定与延时全链）** | 006 `28C-10`；S15/S19A/S28A/S28B |

## 4. 新战斗内核五大核心构件

每个构件均以 HeroKill 纯 C++ 值类型在 `Source/HeroKillCore/{Public,Private}/Kernel/` 内落地：

### 构件 1：强类型事件帧栈、类型分池与五段生命周期
- **结构**：单一 `TArray<FHKEventFrame> FrameStack`（值类型）配按类型分池的局部上下文槽（`TArray<FHKWindowContext>`、`TArray<FHKStrikeContext>`、`TArray<FHKDamageContext>`、`TArray<FHKDyingContext>` 等），帧仅持池句柄与世代号，彻底消除 `HeroKillBattle.h` 的 6 套全局单例与旁栈。
- **帧头不变量**：`RootEventId`、`ParentEventId`、`EventId`（单调递增）、`EHKFrameKind`、`uint16 Step`、`bool bExitCleaned`、`FHKChildResult PendingChildResult`（校验子号与归属、消费一次即清零）。
- **五段生命周期**：`Enter` → `Step` → `OnChildReturn` → `ExitClean`（正常退出收尾：允许结清规则规定的非终局合法收尾子树，例如仍归属本 `EventId` 的结算区底牌回收，结清后再弹栈） / `AbortClean`（终局或规则中止清理：纯内部释放本帧池槽、待消费结果与关联请求状态，**严禁派生任何新玩法事件、发触发窗口或移动牌区**）。

### 构件 2：唯一外层推进循环（Single Advancement Loop）
- **唯一推进权**：全对局仅存在一个 `FHKCombatKernel::Advance()` 外循环驱动栈顶帧。任何业务处理器、技能或窗口禁止递归调用推进循环或越级恢复父帧。
- **七态单步返回值**（每步必须明确返回其一）：
  1. `Progressed`：本帧 `Step` 游标或内部阶段**必须发生实质变化**；若返回 `Progressed` 但帧标识与游标未推进，或无开放请求且无进展，外循环立即置 `Faulted` 并封口，杜绝原地死循环；
  2. `PushedChild`：已压入子帧并保存父续点，下一拍仅推进新栈顶子帧；
  3. `WaitingInput`：已签发全局唯一活动请求，立刻挂起交回控制权；
  4. `Completed`：执行 `ExitClean`（若产生合法收尾子帧则先结清），弹栈并向父帧写入一次 `PendingChildResult`；
  5. `Aborted`：按规则中止，执行无副作用 `AbortClean` 弹栈并通知父帧；
  6. `Terminal`：冻结胜负与终局原因，立即撤销开放请求，自顶向下逆序对全栈执行无副作用 `AbortClean` 并释放全部上下文池槽；
  7. `Faulted`：封口并输出完整诊断（`BattleSeed`、`RootEventId / ParentEventId / EventId`、最后来源、剩余/已用预算、当前帧种类与 `Step`、原因码）。

### 构件 3：四段式原子时刻与全场席位优先窗口
严格区分四类语义，禁止把前置查询、替代、提交与后置监听混为无差别事件广播：
1. **前置替代/拦截窗（`Before / Replace`）**：状态变更前按规则序询问合法替代/拦截（如 B437 龙鳞刀确认锁防伤、判定翻前取消、伤害转移/修正）。
2. **唯一状态写点原子提交（`Commit`）**：移牌统一经 `FHeroKillCardZoneManager::MoveCards`，生命统一经生命写点，限次与状态经统一写点；**写入前先完成全量合法性预检与根预算必需空间预留**，失败零副作用且不产生任何事实或扣费。
3. **不可变历史事实（`Fact`）**：仅由唯一写点在提交成功后产出带 `EventId / BatchId` 的不可变事实记录，按规则投影为按批、按单牌、按持有者空手一次、按伤害笔/点等精确观察单位。
4. **全场后置监听窗（`After / Window`）**：按“事实参与者 / 订阅关系 / 效果目标”三分离匹配全场在位来源；排序严格为：**明文专项依赖 → 回合归属席起逆时针存活席 → 同席强制技按稳定优先级 → 同席同级可选技由持有者自选（禁按槽位）**。每个机会帧独立持有：
   - 冻结候选的 `(SourceInstanceId, SourceGeneration)` 与出队/确认双点重验（存活、在位、未封锁、条件、费用、限次）；
   - 本机会单项放弃与“进入支付选牌后取消（B65/B71/B72）”终态（仅关本人本机会剩余可选，不影响强制项、他人或子机会）；
   - 严格**先询问可选发动，确认后再锁修正扣费与掷概率**（放弃、无效、重复与等待零随机消耗、不入自然分母）。

### 构件 4：带身份唯一请求与观察者零泄密投影
- 全局最多一笔开放请求 `FHKDecisionRequest`（`BattleId / RequestSeq / ResponderSeat / SourceEventId / FrameKind / RequestKind / OpaqueTokens`）。
- 外部提交统一经 `SubmitDecision(...)` 同时校验：对局号、请求序号、应答席、请求种类、来源帧归属、令牌有效性及实时合法性；任意不匹配（含错请求种类、旧序号配新令牌、新序号配旧令牌、重复提交）均**零副作用拒绝并保持原开放请求不变**（状态、费用、限次、三流 RNG、预算均不变）。
- 任意子帧返回后，若父帧重开选择（如首弃后重查三区再弃第二张、或让位后恢复），必须重读当前真实牌区/局面并签发全新 `RequestSeq` 与全套新 `OpaqueTokens`；同一实体离开又返回后按当前真实状态合法分配新令牌；若实时候选集合为空，按该动作规则合法关闭（绝不发空请求或伪造主动放弃）。
- `BuildObserverView(ViewerSeat)` 与可见轨迹/战报面向真人 UI 与 AI 严格一致：非应答席不可见他人暗手牌及盲选底层实体 ID。

### 构件 5：256 根预算预留契约、即时终局与脚本化测试工具
- **256 根预算计费与预留契约（对齐 `006 28C-05-E`）**：
  - 单次根操作默认上限 **256**（跨挂起持续累计，等待绝不重置，严禁为过测私自调大默认值）；
  - **计入规则**：根操作启动计入初始根事件；此后每成功压入一个独立新业务事件帧或独立新子事实包帧计 **1** 次；同一事实包的多视角投影、候选遍历、双点重验、请求重开/换令牌、父帧恢复与同事件号复用均计 **0** 次；
  - **写入前预留**：在执行状态写点提交前，先按本次必须产生的帧/事实包数量预留预算，实际压入时核销该预留（检查与分配绝不双扣，预检失败零扣减）；若剩余额度不足以容纳本次必需事实帧，**在状态写入前原子拒绝并置 `BudgetExceeded` 诊断**，确保零部分提交、零丢失必需事实。
- **即时终局（B83/C6）**：真人席阵亡立即判我方失败、冻结胜负与牌区，全栈逆序 `AbortClean`；非终局任一阵营全灭立即判胜负并同理冻结。
- **脚本化场景测试工具（借鉴 XMage `CardTestPlayerAPIImpl`）**：在 `HeroKillTests` 中提供声明式脚本驱动（预置 2～7 席状态与牌堆顶序、声明应答脚本、自动断言无未消费多余指令、稳定字段规范轨迹比对与同种子回放）。

## 5. M0 前置基线复验与 M1 1 周（5～8 人日）最小骨架试点规格（响应 `007-R2-02/03/05`）

### M0｜前置基线恢复短门禁（启动 M1 计时前必过）
- **背景**：第 2 轮独立复核两次全量无头执行（`Run_20261223_113025_6fe102`、`Run_20261223_113110_7db37c`）均出现同一失败：`HeroKill.S19B.Tools.BuildPanelLocalHostGuard`（176/177，Python 3.13 读取错端口 `POST /api/run` 响应时 `WinError 10053`）。
- **门禁要求**：
  1. 独立诊断本机回环拒绝响应根因（优先排查 `BuildPanelServer.py:222` 未读取 POST 体即返回 403 并关连接的候选原因或本机网络组件），如需修复工具脚本须走独立 CRDocs（`L1`）审查并更新批准基线；
  2. 原四项 Host 断言（`200 / 200 / 403 / 403`）全部保留，严禁删除失败用例或把环境失败计为通过；
  3. 归档并移出第 1 轮选型原型 `HeroKillArchitectureEvalTest.cpp`（3 项）出测试发现范围（保留 R1 证据文档与报告），使批准基线发现目录精确锁定为 **174 个既有 `fullTestPath`**；
  4. 取得**全新 174/174 全绿**（含 `HeroKill.S19B.Tools.BuildPanelLocalHostGuard` 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`）且 `StaticGuard` 0 错 0 警的独立报告后，方可开启 M1 的 **5～8 有效人日**计时。

### M1｜1 周（5～8 人日）最小骨架试点边界
- **工作量上限**：**5～8 有效人日**（不含 M0 短门禁与等待用户决策的自然日；到 8 人日上限无论是否收敛均立即停手评估 Go/No-Go）。
- **零破坏隔离**：全部新代码位于 `Source/HeroKillCore/{Public,Private}/Kernel/` 与 `Source/HeroKillTests/Private/HeroKillKernelPilotTest.cpp`；不修改既有生产代码（含 968 行 `HeroKillBattle.h`）与 174 项既有测试。
- **真实生产入口 + 通用路径驱动**：必须走新内核公开生产入口 `TryStart / SubmitAction / SubmitDecision / BuildObserverView`，复用真实底座原语（`FHeroKillCardZoneManager`、`FHeroKillPlayerState`、`FHeroKillBattleRng`、`FHeroKillPermyriad`），借助 `123` 已验证的父子帧/请求/体力链流程规格用原生 C++ 搭建；夹具**只提供初态、经受限测试许可注入的最小隔离规则定义与合法应答**，禁止按预期顺序硬编码 B437 剧本，不提前写入正式 29K/32C `Content/GameData` 资产、绝不充抵正式验收。

### 试点 8 项必过验收组（`HeroKill.KernelPilot.KP01.*` ～ `KP08.*`，组内可拆多子用例逐名追踪）

| 验收组 | 场景、对照与负例 | 必须观察到的可执行硬指标与拒绝口径 |
| --- | --- | --- |
| **KP-01** | **B437 龙鳞刀三区连环嵌套（通用路径 + 两个对照）**：<br>① 主链：7 席局，攻击命中前置替代窗确认锁防伤 → 首弃目标最后 1 张手牌 → 空手触发强运补 2 → 第三方承接弃牌并触发概率回复挂起 → 恢复后重查手牌/装备/判定三区再弃第 2 张 → 第二弃子树结清；<br>② **移除第三方订阅对照**；<br>③ **仅 1 张牌且补牌失败（补 0 张）边界** | ① 全部经 `TryStart / SubmitAction / SubmitDecision`、通用候选匹配、唯一状态写点与子帧压栈驱动（非硬编码剧本）；<br>② B437 确认后原攻击伤害强制锁定为 0，且严禁在首弃后按初始牌数提前结束；<br>③ 首弃后第二弃前完整结清补 2、承接与回复子树，第二弃重读包含新摸手牌与现有装备/判定牌的实时三区候选并签发新 `RequestSeq` 与全套新令牌；第二弃子树未结清前父攻击不退出；<br>④ 移除第三方订阅后，其承接/回复后代自然消失且主链仍正确结清；<br>⑤ 仅 1 张牌且补牌失败时，第二弃因实时三区为空按规则合法结束（零空请求、零报错）；全程牌区守恒、根父子 ID 闭合 |
| **KP-02** | **可选技“先询问后掷骰”、无偏拒绝采样区分与零重抽**：KP-01 第三方概率回复分别走“确认发动”“放弃发动”“无效/重复提交”及确认前多次调用 `Advance()` | ① 放弃、无效提交、重复提交与等待期间 `SkillStream` 原始抽数增量均为 **0**、`NaturalRollStats.Attempts` 增量均为 **0**；<br>② 有效确认分支以确定种子与真实 PCG32 消耗轨迹同时记录**逻辑判定次数（`Attempts == 1`）**与**底层无偏拒绝采样产生的原始抽数轨迹**（不将通用有效判定误写为无条件恰耗 1 个原始 u32），且挂起等待期间绝不重抽 |
| **KP-03** | **整批原子拒绝与单批空手**：重复实体 ID 弃牌批次 vs 合法整批弃空 2 张手牌（均走真实移牌写点与通用触发路径） | ① 非法批次经 `MoveCards` 整批原子拒绝：零移牌、零事实产出、零监听窗、零预算扣减；<br>② 合法整批弃空 2 张仅发布 1 次空手投影事实，强运仅触发补 1 次（2 张） |
| **KP-04** | **席位优先、强制先于可选、同席自选与取消范围（B65/B68/B71/B72）**：回合归属席 6，席 5 挂高优先监听、席 6 挂低优先监听；同席有 1 强制 + 2 同级可选，其中 1 可选进入支付后取消 | ① 席 6 先于席 5；<br>② 同席强制技先于可选技，同级可选技弹出持有者自选顺序（禁按槽位）；<br>③ 进入支付后取消仅关闭本人本机会剩余可选，不影响同席强制项、其他席位及子机会 |
| **KP-05** | **请求全维拒绝、实体离区重返、实时空集、零泄密与安全注入门禁**：<br>① 错局号、错席、错 `RequestKind`、`OldSeq + NewToken`、`NewSeq + OldToken`、子请求激活期答父请求；<br>② 同一实体离区后再回到合法区；<br>③ 恢复时实时候选集合变空；<br>④ 非响应席读 `BuildObserverView` 及可见轨迹/战报；<br>⑤ 普通 `TryStart` 传入测试保留处理号 | ① 全部非法输入零副作用拒绝并保留原开放请求，牌区、体力、费用、限次、三流 RNG、预算全部不变；<br>② 同一实体离区重返后按实时集合分配新令牌并可合法选中；<br>③ 实时候选变空按动作规则合法关闭，零空请求、不伪造主动放弃；<br>④ 非响应席视图、可见轨迹与战报均零泄露他人暗牌与盲选底层实体 ID；<br>⑤ 普通开局拒绝最小隔离/测试保留处理号（仅受限测试构造器在 `#if WITH_DEV_AUTOMATION_TESTS` 下允许） |
| **KP-06** | **非零回合归属席 B81 多轮救援、B83 终局截断与正常/中止清理分离**：<br>① 救援链：非零回合归属席发起，跳过敌方，目标跌至 -1，第 1 轮某盟友放弃、另一盟友实回 1 点仍为 0，第 2 轮前次放弃盟友获新机会救回至 1 并恢复父伤后；<br>② 终局链：真人席拒绝救援阵亡；<br>③ 正常 `ExitClean` 收尾子树 vs 中止/终局 `AbortClean` 对照 | ① 救援顺序严格自非零回合归属席逆时针跳过敌方，第 1 轮实回仍 ≤ 0 正确重开第 2 轮并允许第 1 轮放弃者再救；脱险后恢复父伤后窗；<br>② 真人阵亡立即置终局，释放全部在途请求、帧上下文池槽与待消费结果，冻结牌区与胜负，不触发死亡清区与 `AfterDying`；<br>③ 正常退出允许合法非终局收尾子树在退帧前结清，终局/中止清理严禁派生任何新玩法 |
| **KP-07** | **256 根预算写入前预留、恰足/缺一对照与原地停滞故障封口**：<br>① 真实写点处在剩余预算恰足（`Remaining == Required`）与缺一（`Remaining == Required - 1`）对照；<br>② 同包多投影、重验与请求重开零增扣；<br>③ 跨多次挂起累计不重置；<br>④ 构造“无开放请求但单步未推进游标/状态”故障 | ① 恰足正常提交并结清；缺一在**状态写入前原子拒绝**，置 `BudgetExceeded`（非平局），零部分提交、零遗失必需事实、检查与分配不双扣，附完整因果诊断（种子/根父子号/来源/额度/阶段）；<br>② 多投影、重验、请求重开零额外扣减；<br>③ 无请求且无实质进展的单步立即封口为 `Faulted` 并产出诊断 |
| **KP-08** | **规范轨迹确定性、等价换槽、同机性能基准与零回归门禁**：<br>① 同种子两遍运行 + 监听者反序注册 + 等价槽位交换；<br>② `StaticGuard` 与行数核验；<br>③ 逐名对比全量自动化报告；<br>④ 同机固定场景基准统计 | ① 规范轨迹采用**稳定业务字段序列化**（剔除内存地址与非业务容器顺序），同种子与反序注册轨迹、三流及终态一致；等价换槽断言**语义与三流消耗一致**（不苛求不同实例/槽 ID 原始内存逐字节相同）；<br>② `StaticGuard` 0 错 0 警，`Kernel/` 单文件全部 `< 800` 行、`HeroKillBattle.h` 零改动；<br>③ 自动化报告逐名核对：批准基线 174 项全部发现且 0 失败 + 本试点全部声明用例发现且 0 失败、0 漏跑；<br>④ 产出同机固定场景基准数据（见下节阈值），完成 M2～M6 人日重估 |

### 同机基准统计口径与 Go / No-Go 量化止损门禁

- **同机固定基准统计项**（在 M1 收口时于同一开发机固定迭代次数采样，同时输出批准基线可比场景如 `S08/S15/S19B.Fuzz` 与新增 `KP-01 B437` 绝对值）：
  1. 单局/千次场景平均与 P95 耗时；
  2. 进程峰值工作集内存（确认无随事件数线性泄漏）与热路径零 `UObject` 计数；
  3. 最大事件帧栈深度与单根操作峰值预算消耗（验证 256 上限真实余量）；
  4. 三路 PCG32 消耗对账。
- **建议量化阈值（于 M1 开工时由用户确认或调整）**：
  - 可比场景（如 S15 非触发示范卡 / 基础移牌链）新内核单次耗时不高于旧批准基线的 `1.25x`（或绝对均值 `< 5 ms`/局）；
  - KP-01 B437 全链单次耗时 `< 5 ms`、峰值帧深 `<= 16`、单根操作峰值预算 `<= 64 / 256`（留足 ≥ 75% 余量）；
  - 全部 `Kernel/` 单文件 `< 800` 行，M1 后重估 M2～M6 剩余有效人日上限不超过用户可接受窗口（初始参照 `55～102` 人日，以 M1 实测速率校准）。
- **Go 条件**：5～8 有效人日内通过全部 KP-01～KP-08 独立 L2 复核、基准数据满足上述确认阈值且重估剩余成本获用户批准 → 进入 M2。
- **No-Go 止损条件**：任一触发即停——① 超 8 有效人日仍未闭环 KP-01～KP-08；② 未通过零回归或 `StaticGuard` 硬门禁；③ 实测性能退化、帧复杂度或重估剩余成本超出用户可接受范围。触发 No-Go 后冻结并归档 `Kernel/` 试点分支，退回已批准基线 `b5e5d38` 评估路线 A（局部重构）或恢复原 28C。
