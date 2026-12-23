# HK-CORE-007 候选引擎源码研究（第 1 轮）

## 固定版本与环境

三个源码树均位于独立目录 `D:\TEmp\HeroKill-ArchitectureReferences`。只读研究和本地探针使用下表固定 Git 提交，保持与 UE 产品构建分离。源代码检索覆盖调度、判定、状态操作、触发、请求、随机和测试入口。

| 候选 | 固定提交 | 语言/许可 | 构建关系 |
| --- | --- | --- | --- |
| FreeKill | [56655d22bd15fe06fd930519aa8a73e4a6674d9c](https://github.com/Qsgs-Fans/FreeKill/tree/56655d22bd15fe06fd930519aa8a73e4a6674d9c)（2026-12-22） | C++/Lua，GPL-3.0-or-later | Qt6/Lua；仅运行原始 Lua 调度模块及模拟宿主 |
| YGOPro Core | [2ba354e0741739576b3a87d6cb69ae4599f8389b](https://github.com/Fluorohydride/ygopro-core/tree/2ba354e0741739576b3a87d6cb69ae4599f8389b)（2026-12-20） | C++/Lua，MIT | 独立 Win64 DLL 原生编译与调用 |
| XMage | [1c23f486b8edb0e3be53dee487a7272298dd2767](https://github.com/magefree/mage/tree/1c23f486b8edb0e3be53dee487a7272298dd2767)（2026-12-21） | Java，MIT | Mage 规则核心模块 Maven / JVM |

FreeKill 许可须与 Unreal Engine EULA 的 Non-Compatible Licenses 条款一并考虑。GPL 项目直接结合入当前 UE 产品不列为可采纳路线，外置进程的具体法律和分发边界如未来考虑需专门评审。MIT 候选仍需遵守其许可及第三方依赖许可。 [Epic EULA §6(c)](https://www.unrealengine.com/eula/unreal) · [FreeKill 许可](https://github.com/Qsgs-Fans/FreeKill/blob/56655d22bd15fe06fd930519aa8a73e4a6674d9c/LICENSE) · [YGOPro 许可](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/LICENSE) · [XMage 许可](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/LICENSE.txt)

## FreeKill

| 源码事实 | HeroKill 适配判断 |
| --- | --- |
| [GameEvent](https://github.com/Qsgs-Fans/FreeKill/blob/56655d22bd15fe06fd930519aa8a73e4a6674d9c/lua/server/gameevent.lua#L325-L356) 为事件设 parent 并创建协程，yield 新事件，处理执行和关闭。 [GameLogic](https://github.com/Qsgs-Fans/FreeKill/blob/56655d22bd15fe06fd930519aa8a73e4a6674d9c/lua/server/gamelogic.lua#L135-L253) 管理事件栈、清理栈和请求恢复。 | 最贴近嵌套技能的子树先结算模式。用纯 C++ 帧保存阶段和状态，显式定义根预算、终局和挂起有效性。 |
| [TriggerEvent](https://github.com/Qsgs-Fans/FreeKill/blob/56655d22bd15fe06fd930519aa8a73e4a6674d9c/lua/core/trigger_event.lua#L77-L206) 全局优先级外循环、席位内循环；按 skill.name 跟踪次数并重筛。 [TriggerSkill](https://github.com/Qsgs-Fans/FreeKill/blob/56655d22bd15fe06fd930519aa8a73e4a6674d9c/ltk/core/skill_type/trigger.lua#L43-L118) 条件/费用/执行分阶段。 | HeroKill 全场窗口需从指定锚点先排席再排同席；来源 ID 含独立贡献者、世代、冻结历史与重验。直接复用会改变合法顺序。 |
| [MoveCard](https://github.com/Qsgs-Fans/FreeKill/blob/56655d22bd15fe06fd930519aa8a73e4a6674d9c/ltk/server/events/movecard.lua#L45-L58) 预移动处理后过滤无效条目；[提交和后事件](https://github.com/Qsgs-Fans/FreeKill/blob/56655d22bd15fe06fd930519aa8a73e4a6674d9c/ltk/server/events/movecard.lua#L165-L213) 含装备能力处理及通知。 | 牌事务必须维持已审的全批原子拒绝；按移动原因生成唯一事实，随后按规则产生按牌、按批和手牌归零窗口。 |
| [Request](https://github.com/Qsgs-Fans/FreeKill/blob/56655d22bd15fe06fd930519aa8a73e4a6674d9c/lua/server/request.lua#L124-L203) 请求发送、等待、收回复；[测试](https://github.com/Qsgs-Fans/FreeKill/blob/56655d22bd15fe06fd930519aa8a73e4a6674d9c/test/lua/server/gameevent.lua#L8-L104) 核心事件测试。 | 可借鉴请求生命周期，仍需项目的不透明令牌、AI 可见视图与固定种子。 |

实测原始 GameEvent、GameLogic、TriggerEvent（宿主 mock）能在父→子→孙三级链中暂停，恢复后从孙到父依次清理。实际触发顺序为 seat2.high、seat6.low、seat4.low，印证全局优先级与本项目 seat-first 的区别。中止自己的帧仍清理。此实验未加载真实牌或完整服务器。

## YGOPro Core

| 源码事实 | HeroKill 适配判断 |
| --- | --- |
| [processor.cpp](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/processor.cpp#L19-L76) 子 processor 插入前部，按 step 运行，有等待/终止状态；[field.h processor_unit](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/field.h#L141) 保存参数及指针。 | C++ 事件续体适配最自然，建议用有类型数据及稳定 ID 约束帧内部参数。 |
| [field.h](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/field.h#L367) 的 player[2]；[common.h](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/common.h#L14) 检查两名玩家；[API](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/ocgapi.cpp#L131-L160) 检查席位、创建卡、开始/处理决斗。 | 实际 2～7 席、环、两军、多人死亡/濒死会贯穿其核心假设。无法仅靠 API 适配。 |
| [effect.h](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/effect.h) 和 [interpreter.cpp](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/interpreter.cpp) 表达效果条件、费用、目标、操作、次数及 Lua 回调；[mtrandom.h](https://github.com/Fluorohydride/ygopro-core/blob/2ba354e0741739576b3a87d6cb69ae4599f8389b/mtrandom.h#L114) 使用 mt19937。 | 拆分规则原语值得借鉴，现有牌堆、来源、概率统计、三随机流和响应时点仍要自建/复用。 |

原始代码在本机编译为 Release Win64 DLL，Python ctypes 调用合成卡数据库：尝试七席插牌后查询只见 [5,5,0,0,0,0,0]。两席从闲置等待、链响应等待到下一席闲置等待可恢复；同种子重复两次消息哈希相同。这证明原生处理和两席限制，无法证明 HeroKill 所需三流独立随机及全场顺序。

## XMage

| 源码事实 | HeroKill 适配判断 |
| --- | --- |
| [GameImpl](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/Mage/src/main/java/mage/game/GameImpl.java#L1850-L1906) 优先权循环；[状态检查及触发](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/Mage/src/main/java/mage/game/GameImpl.java#L2537-L2597) APNAP 处理待触发、进入栈。 | 多人规则框架有参考价值；优先权和待触发 LIFO 需改为本项目立即完成子树与环席窗口。 |
| [GameState](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/Mage/src/main/java/mage/game/GameState.java#L1085) 事件替代与同时事件；[ContinuousEffects](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/Mage/src/main/java/mage/abilities/effects/ContinuousEffects.java) 管理持续/替代效果。 | 借鉴先拦截再提交、替代事件身份、查询历史状态的明确分工。事件事实、装备世代、锁定目标按本项目契约实现。 |
| [GameStates](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/Mage/src/main/java/mage/game/GameStates.java) 历史状态；[RandomUtil](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/Mage/src/main/java/mage/util/RandomUtil.java#L14) 共享 Java Random。 | 历史和快照设计有价值；全状态复制、JVM 及共享随机不能直接满足当前纯 C++ 确定性约束。 |
| [CardTestPlayerAPIImpl](https://github.com/magefree/mage/blob/1c23f486b8edb0e3be53dee487a7272298dd2767/Mage.Tests/src/test/java/org/mage/test/serverside/base/impl/CardTestPlayerAPIImpl.java) 脚本化测试、预置场景、未使用行动断言。 | 推荐把相同实践用于 UE 自动化（固定脚本输入、检查每个响应消耗、断言完整事件轨迹）。 |

核心构建执行结果见 [验证记录](VALIDATION.md)。Java 多人代码事实仅证明一般性玩家结构，七席应用、完整万智牌规则、客户端及服务均不在实测内。

## HeroKill 已有调度结构及重构边界

项目并非毫无基础。批准版本已有 EventStack、类型标记、父子 ID、恢复游标、统一恢复路由、请求序号、故障预算及三个随机流。真正需收敛的是帧数据与玩法推进/事实发布的所有权。以下是实际抽查点：

| 现有源代码 | 当前事实 | 建议保留/修改 |
| --- | --- | --- |
| [HeroKillEventStack.cpp](../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L446) | TryPushChildEventWithKind 创建 ID、父 ID、保存父游标；TryPopChildEventWithOutcome 校验父子身份并恢复 | 保留 ID/校验及异常诊断；把每个事件私有执行上下文放进所属帧 |
| [HeroKillBattle.h](../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L874) | Strike、Dying、Damage、Judgment、SkillTrigger 分别有活动对象和多套暂存栈，同时存在总 EventStack 与 SuspendedRequests | 将并行的续体归属集中到一套帧实例；业务模块负责自己的阶段处理，唯一循环负责推进 |
| [HeroKillEventResumeRouter.cpp](../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L19) | ResumeTopFrame 已基于 FrameKind/ID/游标恢复；终局分支按不同活动对象分别收尾 | 沿用入口及终局提交语义，收敛各类型上下文生命周期，加上统一终局清理契约 |
| [HeroKillSkillExecutor.cpp](../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L307) | LaunchTriggerQueue 管理独立活动队列；AdvanceTriggerQueue 按来源重新校验 | 复用注册表及重验条件，队列归属于对应机会帧，移除跨帧全局活动推断 |
| [HeroKillStrikePlay.cpp](../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L571) | 伤害后通过比较活动的 Dying/SkillTrigger 事件 ID 判是否进入新续体；708、800 行的触发后逻辑也做类似推断 | 事件明确返回完成/已压入子帧/等待输入/终局/异常状态，避免向其他执行器猜测嵌套变化 |
| [HeroKillCardZoneManager.cpp](../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L195) | MoveCards 是实际牌区事务入口 | 保留事务与实体 ID，使提交回执在单一责任位置产生事实，而非调用者重复推断 |

这些是维护风险和改造机会的源码证据，现有 174 项批准回归仍全部通过。本案尚未证明原调度存在某一特定未修复运行缺陷，也未把所有复杂性归因于架构。路线 A 以真实 B437 纵切判断能否在不降低已审覆盖的情况下减少跨续体协调责任。

## 综合选型依据

三者均将重复规则基础放在通用引擎中，并将互动等待、条件检查与具体效果解耦。复杂度来自规则组合和语义本身，现有项目分布式的事件发布/恢复责任增加了维护负担。解决方向应把该复杂度集中到少数具有显式契约的内核部件，基于真实轨迹和独立回归验收。FreeKill 的生存期与多席、YGOPro 的 C++ 帧、XMage 的替代/状态检查/场景测试分别可借鉴；所有代码均须遵守 HeroKill 已定的玩法与工程边界。
