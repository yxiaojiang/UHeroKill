# HK-CORE-007 候选引擎源码研究（第 3 轮）

## 固定版本与环境

三项参考源码树分别为：本地参考工程 `D:\Soft\LanChat\ReceivedFiles\123`（无 `.git` 的本地完整目录快照），以及独立研究目录 `D:\TEmp\HeroKill-ArchitectureReferences` 下的 YGOPro Core、XMage 及参考 FreeKill 仓库（固定 Git 提交）。全部只读研究和本地探针均与 UE 产品构建完全分离。源代码检索覆盖调度、判定、状态操作、触发、请求、用牌响应、生命濒死死亡、回合流程、随机和测试入口。

| 候选 | 来源 / 固定版本 | 语言 / 许可与权属核查事实 | 构建关系 |
| --- | --- | --- | --- |
| 本地参考工程（`123`） | [D:\Soft\LanChat\ReceivedFiles\123](file:///D:/Soft/LanChat/ReceivedFiles/123)（`CMakeLists.txt:8` 标示 `FreeKill 0.5.27`，无 `.git`） | C++/Lua；**顶层无 `LICENSE`、源码无许可头**；第 2 轮独立复核查实其 `lua/server/gamelogic.lua`、`lua/core/trigger_event.lua`、`lua/server/request.lua` 与本地带 GPL v3 `LICENSE` 的参考 FreeKill 仓库（`56655d22bd15fe06fd930519aa8a73e4a6674d9c`）SHA256 完全一致（前缀 `6783FC27`、`D834CFDA`、`B16B07DA`），`gameevent.lua` 与多个 `ltk` 事件文件哈希存在差异 | Qt6/Lua；仅在原目录以独立 Lua 5.4.8 跑模拟宿主探针 |
| YGOPro Core | [2ba354e0741739576b3a87d6cb69ae4599f8389b](https://github.com/Fluorohydride/ygopro-core/tree/2ba354e0741739576b3a87d6cb69ae4599f8389b)（2026-12-20） | C++/Lua，MIT | 独立 Win64 DLL 原生编译与调用 |
| XMage | [1c23f486b8edb0e3be53dee487a7272298dd2767](https://github.com/magefree/mage/tree/1c23f486b8edb0e3be53dee487a7272298dd2767)（2026-12-21） | Java，MIT | Mage 规则核心模块 Maven / JVM |

**许可与借鉴边界说明（第 3 轮校正）**：
- 缺失 `LICENSE` 不能推定独立权属，单纯改写为 C++ 亦不能单独解决源码许可来源问题；[Epic EULA](https://www.unrealengine.com/eula/unreal) 明确将 GPL 列为非兼容许可。
- 因此本案将 `123` 定位为**成熟流程行为规格研究对象**：深入学习其事件父子栈、请求挂起、移牌、回合六阶段、出牌响应、体力濒死与判定等核心战斗控制流程，结合 HeroKill 自身已审规则（B1～B441、005/006）以原生 C++ 独立设计实现与验证；**不以逐文件直译 `123` 源码作为实施前提**，亦不作未经法律审计的“严格净室”法律声明。若日后针对特定文件取得兼容授权，再逐文件记录可迁入范围。MIT 候选同样须遵守对应许可。· [YGOPro 许可](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/LICENSE) · [XMage 许可](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/LICENSE.txt)

## 本地参考工程（`D:\Soft\LanChat\ReceivedFiles\123`）核心战斗机制实查

第 3 轮在原有 4 个核心调度文件基础上，补齐 `ltk/server/events/` 全套核心玩法事件实查（移牌、回合、出牌/响应/生效、生命/伤害/流失/回复、濒死/死亡、判定/改判），逐项固定 HeroKill 适配差异（完整 C++ 目标模块映射见 [KERNEL_DESIGN.md](KERNEL_DESIGN.md#3-123-核心战斗逻辑的-c-迁移与-herokill-规则适配蓝图响应-007-r2-01)）：

| 源码事实（`D:\Soft\LanChat\ReceivedFiles\123`） | HeroKill C++ 借鉴与必须修改的规则差异 |
| --- | --- |
| [gameevent.lua:323–355](file:///D:/Soft/LanChat/ReceivedFiles/123/lua/server/gameevent.lua#L323-L355) 设置 `parent`、跑 `prepare()`、压栈、创建协程 `yield("__newEvent")` 及 `exit/extra_exit`；[gamelogic.lua:135–260](file:///D:/Soft/LanChat/ReceivedFiles/123/lua/server/gamelogic.lua#L135-L260) 驱动事件栈/清理栈与 `killed` 批量标记 | **借鉴**：父子事件树、单调事件号、统一外循环与正常收尾分离。<br>**必改**：Lua 协程改为纯 C++ 值类型帧 + 步骤游标；增加 256 根预算写入前预留；禁 `NoEventDraw`；终局清栈仅做无副作用内部释放，不派 `ClearEvent` 玩法 |
| [request.lua:124–210](file:///D:/Soft/LanChat/ReceivedFiles/123/lua/server/request.lua#L124-L210) 统一请求发送、等待、收回复与测试断点钩子 | **借鉴**：挂起/恢复抽象。<br>**必改**：移除网络/CBOR/定时器/宿主 AI 直调；改为同步唯一活动 `FHKDecisionRequest`（局号/序号/席位/来源事件号/种类/不透明令牌）+ 子返回后必重读局面重签序号与令牌 |
| [trigger_event.lua:77–210](file:///D:/Soft/LanChat/ReceivedFiles/123/lua/core/trigger_event.lua#L77-L210) 全局优先级外循环 + 席位内循环 + `invoked_times[skill.name]`；[trigger.lua:41–116](file:///D:/Soft/LanChat/ReceivedFiles/123/ltk/core/skill_type/trigger.lua#L41-L116) 条件/费用/执行分离 | **借鉴**：条件/询问/费用/执行四段分工。<br>**必改**：外循环改为“明文专项依赖→回合归属席逆时针席优先→同席强制→同席同级可选自选”（B68）；按 `(SourceInstanceId, SourceGeneration)` 计数而非 `skill.name`；补齐 B65/B71/B72 支付取消范围；先问可选再扣费掷骰，移除 `os.getms()` 计时逻辑 |
| [movecard.lua:43–56,128–215](file:///D:/Soft/LanChat/ReceivedFiles/123/ltk/server/events/movecard.lua#L43-L56) `BeforeCardsMove` 后逐条过滤失效项，执行移动与装备 `onUninstall/onInstall` 后触发 `AfterCardsMove` | **借鉴**：移牌前置拦截、提交、装备挂载/卸载与后置触发的清晰四步序。<br>**必改**：严禁逐条静默过滤，复用 `FHeroKillCardZoneManager::MoveCards` 整批原子拒绝；唯一写点产出不可变事实并按批/单牌/空手一次投影 |
| [gameflow.lua:149–328,371–490](file:///D:/Soft/LanChat/ReceivedFiles/123/ltk/server/events/gameflow.lua#L149-L328) `Round → Turn → Phase` 树形嵌套、额外回合队列、阶段表推进与 `Phase:clear` | **借鉴**：轮/回合/阶段作为一等事件帧入栈的统一结构。<br>**必改**：2～7 席双阵营环、任意先手、六阶段实进与跳过区分、B132 过点到期清理、100 轮限（可配）与双空零进展和局、三流 PCG32；移除 `rest`、`faceup` 与 999 轮硬平局 |
| [usecard.lua:170–299,310–383,407–479](file:///D:/Soft/LanChat/ReceivedFiles/123/ltk/server/events/usecard.lua#L170-L299) `UseCard / RespondCard / CardEffect` 三层事件；`UseCard:clear` 和 `RespondCard:clear` 会触发 `CardUseFinished / CardRespondFinished` 并回收结算区牌 | **借鉴**：主动出牌、响应出牌与逐目标牌效果三层拆解。<br>**必改**：保留 `0..N` 底牌与虚拟牌、支付前只读预检、结算区 `EventId` 归属、B76 来源死停与目标转移重算防御/标记；终局清栈禁止执行 `clear` 触发与移牌 |
| [hp.lua:53–159,181–293,349–451](file:///D:/Soft/LanChat/ReceivedFiles/123/ltk/server/events/hp.lua#L53-L159) `Damage / LoseHp / Recover → ChangeHp`；[death.lua:21–60,79–137](file:///D:/Soft/LanChat/ReceivedFiles/123/ltk/server/events/death.lua#L21-L60) `Dying:main` 单次遍历 `getAlivePlayers()`、`Dying:clear` 触发 `AfterDying`、`Death:main` 触发 `BuryVictim` | **借鉴**：体力变化统一收口与伤前修正/伤后分派分层。<br>**必改**：分离伤害/流失/支付三态并复用 `FHeroKillPlayerState`；B81 按回合归属席跳过敌方且整轮实回仍 ≤ 0 重开新一轮（前轮放弃者可再救）；B83/C6 真人阵亡立即终局并截断一切后续（禁 `AfterDying`、禁清区）；非终局死亡先专属后清余牌 |
| [judge.lua:21–123,147–185](file:///D:/Soft/LanChat/ReceivedFiles/123/ltk/server/events/judge.lua#L21-L123) `StartJudge` → 翻牌入结算区 → `AskForRetrial / FinishRetrial` → `FinishJudge` → `clear` 弃置；`changeJudge` 换牌 | **借鉴**：四步判定与改判数据封装。<br>**必改**：延时牌先走无懈链再判；翻前取消原位留置；无牌可判不改判不算失败；按判定者有效花色求值；改判旧牌立弃；最终牌先过取牌窗口再决定去向 |

在 `D:\Soft\LanChat\ReceivedFiles\123` 目录使用独立 Lua 5.4.8 运行模拟宿主探针（第 1 轮与第 2 轮独立审核均已复现，SHA256 `187304e2f9f2d874a1370a69b6e47db47b5b5aecb1873cb3d94d91c69e17eb10`），复现 `FK_NESTED_REQUEST_PASS`（父→子→孙嵌套恢复与逆序清理）、`FK_GLOBAL_PRIORITY_OBSERVED seat2.high,seat6.low,seat4.low`（证伪全局优先级与 B68 冲突）与 `FK_ABORT_CLEANUP_PASS`。此实验未加载完整牌局或 Qt 客户端/服务端，不能替代 HeroKill 玩法回归。

## YGOPro Core（继承第 1 轮固定版本与独立复测证据）

| 源码事实 | HeroKill 适配判断 |
| --- | --- |
| [processor.cpp](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/processor.cpp#L19-L76) 子 processor 插入前部，按 step 运行，有等待/终止状态；[field.h processor_unit](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/field.h#L141) 保存参数及指针 | C++ 值类型事件续体与游标推进模式最直接可借鉴，改为强类型池句柄与稳定事件 ID |
| [field.h](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/field.h#L367) 的 `player[2]`；[common.h](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/common.h#L14) 与 [ocgapi.cpp](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/ocgapi.cpp#L131-L160) 二席硬编码 | 与 2～7 席双阵营环冲突，本机 Release DLL 实测七席插牌仅见 `[5, 5, 0, 0, 0, 0, 0]`，排除直接接入 |
| [effect.h](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/effect.h)、[interpreter.cpp](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/interpreter.cpp) 与 [mtrandom.h](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/mtrandom.h#L114) 单 `mt19937` | 借鉴条件/费用/目标/操作拆解；随机与牌区复用 HeroKill 三流 PCG32 与七区事务 |

## XMage（继承第 1 轮固定版本与独立复测证据）

| 源码事实 | HeroKill 适配判断 |
| --- | --- |
| [GameImpl](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/Mage/src/main/java/mage/game/GameImpl.java#L1850-L1906) 优先权循环与 [APNAP 触发栈](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/Mage/src/main/java/mage/game/GameImpl.java#L2537-L2597) | 多人优先权与 LIFO 栈与本案即时子树先结清、席位优先窗口不同，不可直用 |
| [GameState](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/Mage/src/main/java/mage/game/GameState.java#L1085) 事件替代与 [ContinuousEffects](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/Mage/src/main/java/mage/abilities/effects/ContinuousEffects.java) | 借鉴先拦截替代再提交、持续效果与历史状态查询的分工 |
| [GameStates](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/Mage/src/main/java/mage/game/GameStates.java) 与 [RandomUtil](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/Mage/src/main/java/mage/util/RandomUtil.java#L14) | 全状态深拷贝、JVM 与共享随机不符合 UE 纯 C++ 确定性红线，排除直接接入 |
| [CardTestPlayerAPIImpl](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/Mage.Tests/src/test/java/org/mage/test/serverside/base/impl/CardTestPlayerAPIImpl.java) 脚本化场景测试 | 借鉴其声明式场景预置、应答消费校验与轨迹断言用于 `HeroKillTests` |

## HeroKill 已有调度结构及保留/替代边界

| 现有源代码 | 当前事实 | 路线 B-Clean 处置 |
| --- | --- | --- |
| [HeroKillBattle.h](../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L874)（968 行） | `Strike / Dying / ActiveDamage / Judgment / SkillTrigger / Trick` 各自持有活动对象与旁栈，外加 `EventStack` 与 `SuspendedRequests` | 建设期零修改；仅抽离静态开局配置 DTO 契约，M6 切流后整体拆除 |
| [HeroKillEventStack.cpp](../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L446) 与 [HeroKillEventResumeRouter.cpp](../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L19) | 已有帧类型、父子 ID、游标与 256 预算经验，但业务上下文散落在 Battle 旁栈且终局清理分对象散写 | 在 `Kernel/` 中统一收口为强类型帧池 + 唯一推进循环 + 五段生命周期（`ExitClean / AbortClean`），M6 拆除旧文件 |
| [HeroKillStrikePlay.cpp](../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L571) 与 [HeroKillSkillExecutor.cpp](../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L307) | 伤后靠比对活动 `Dying / SkillTrigger` 事件 ID 推断嵌套变化；触发队列依赖全局单例 | 改为七态显式返回与每帧独立窗口上下文，彻底消除嵌套猜测，M6 拆除旧文件 |
| [HeroKillSingleHeroLoadout.cpp](../../Source/HeroKillCore/Private/Seals/HeroKillSingleHeroLoadout.cpp#L80) 与 [HeroKillSkillEffects.cpp](../../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L689) | Data 单将预览经 `HeroKillSingleHeroLoadout` 调 `DoesSkillConsumeNumericParamForCards` 核验四类数值参数消费 | M2 将该函数抽为中立只读能力查询 `Skills/HeroKillSkillCapabilityQuery.{h,cpp}`，三方共用唯一真值；`HeroKillSingleHeroLoadout` 保留 |
| [HeroKillCardZoneManager.cpp](../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L195) 与 `Players/`、`Probability/`、`Rules/` | 已验收纯值底座（与 `HeroKillData` 等合计 79 文件 / 16,007 行） | **完整保留并直接复用**，由新内核唯一写点包装产出不可变事实 |

## 综合选型依据

三项参考框架的共同结论是：将父子嵌套、交互挂起、前置替代、唯一提交与场景测试收束到少数契约清晰的内核部件，才能避免规则组合爆炸拖垮上层业务。路线 **B-Clean** 保留 HeroKill 已验收的 79 文件 / 16,007 行稳固底座（含 Data、七区原子事务、三路 PCG32 与单将配装校验），深入参考 `123` 六大成熟战斗控制流程并结合 YGOPro 步骤帧与 XMage 替代/脚本测试思想，在独立 `Kernel/` 目录以原生 C++ 按 HeroKill 契约重建战斗内核，并通过 M0 基线复验与 M1 1 周最小骨架试点提前验证可行性。
