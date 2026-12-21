# SessionBrief — HeroKill

更新于 2026-12-21。已采纳 [HK-CORE-004 第 2 轮 L2 定稿](../PlanDocs/HK-CORE-004/STATUS.md)，[PlanDocs](../PlanDocs/STATUS.md) 保持 IDLE。[开发计划](Plan.md) 共九阶段 43 步，**已验收至 Step 28**（第 2 轮 L2 独立复审 `APPROVED`，独立复跑 145/145，含 10 项 `HeroKill.S26.*`、3 项 `HeroKill.S27.*`、2 项 `HeroKill.S28.*` 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`，`S28-R1-01`～`06` 全部核销，无 P0/P1/P2 阻断项）。

## 当前状态与 Step 28 收口

- **独立复审证据**：[独立全量报告 145/145](../AutomationReports/Run_20261221_100247_369761/index.json)（0 失败、0 含警告成功、0 漏跑、0 进行中）；第 2 轮[独立探针 1/1](../AutomationReports/Run_20261221_100220_a88db2/index.json) 覆盖来源死亡停后续目标（B76）、末敌死亡判胜保牌（B83）与二轮救回恢复后续目标（B81）三个锦囊场景。UE 5.4.3 编译与 `-NoUBTMakefiles` 重链均退出 0、零警告。176 个手写源码文件（排除范围外 `Tools/bundle.py`）最长 992 行，无 `>=1000` 行文件。Git 双差异检查通过，运行前后 `%LOCALAPPDATA%\HeroKill` 均不存在。
- **已关闭风险（`S28-R1-01`～`06`）**：
  - `01`：B132 回合归属者非终局阵亡在伤害父事件结清且无栈/无请求/未终局时自动调用 `HandleTurnOwnerDeathCleanup` 清理并移交一次（无提前换席、无正常回合末奖励）。
  - `02`：B83 团队死亡先写死亡态并评估终局，真人阵亡判 `EnemyWin` 或末敌阵亡判 `AllyWin` 时立即关闭请求、跳过 `ClearSeatZones` 保牌并记录中断原因；非终局死亡仍正常清区。
  - `03`：B81 团队救援给药后仍 `<= 0` 时保留当前询问席，支持同人连续两药、主动让过后整轮有回复重开二轮再救及全轮无回复死亡。
  - `04`：旧双席与团队 `Official` 入口一致禁重（保留双席演示兼容），真人必归 `Ally`（保留纯电脑模拟），伤害 `SourceSeat` 与主动技 `TargetSeat` 在副作用前校验座位范围（拒 `7`/`-2`，放行 `-1`）。
  - `05`：七人局转化摸牌无显式目标默认由座位 `0` 响应并正确扣费摸牌；`6→2` 环距叠加武器、坐骑与带状态锚点的被动光环（范围 `3→5`、距离托底 `1`），禁用后精确恢复。
  - `06`：`HeroKillS28MultiplayerCoreTest.cpp` 两处英文阶段说明已改为中文并保留枚举名对照。
- **拆分与验证边界**：原 `HeroKillSkillRegistry.cpp`（981 行）已按生命周期拆为注册/限次封锁/重验排序/内部头 4 个小文件。验证限本机 Windows Editor 无头及纯内存隔离夹具，未接入 UI、正式 106 牌/39 英雄或发布包。当前无活动延期项。
- **历史归档与范围**：Step 27 第 4～6 轮已归档至 `CRDocs/archive/2026-12-21_Step27_第4至6轮整改与终审通过审核/`，Step 28 第 1～2 轮随收口独立提交；外部未跟踪文件 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md` 未纳入提交。

## 下一步计划（开启 Step 28A）

[模块入口](contexts/00-index.md) · [架构契约](ProjectMemory.md) · [玩法定稿](contexts/requirements-2026-12-18.md) · [配装](contexts/seals.md)。保留 Core 纯内存、Data 集中存储、唯一移牌、三路随机与事件预算；演示夹具零退化。

1. **Step 28A**（当前开启）：先归档 Step 28 活动区；将 `HeroKillEventStack.cpp` 的请求预检与按帧恢复路由拆为独立编译单元，拆出攻防命中/目标转移与受伤濒死/摸弃联动；实现基于栈顶 `FrameKind + EventId + ResumeCursor` 的轻量值类型续体恢复、嵌套判定四步流程、延时牌归属与六阶段挂起恢复。
2. **Step 28B**：支付前只读预检、统一 `0..N` 底牌响应、整批移牌空手触发、同级自选顺序与取消语义、观察者脱敏视图。
3. **Step 29～39**：落地 106 牌、17 装备、11 辅印及 39 英雄 60 技能，联验 55 主印、5 专属排除和 110 商品；完成双档 AI、六入口 UI、千局重放、正式清单与 Win64 离线终验。

[未决假设](../PlanDocs/DECISIONS.md#L130) 含 146 项及 B202 实机复核、版本同步、单进程局号和干净机条件。
