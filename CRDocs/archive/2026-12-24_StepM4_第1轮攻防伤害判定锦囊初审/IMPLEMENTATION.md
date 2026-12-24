# 实施与自测记录（IMPLEMENTATION）— Step M4 第 1 轮归档

## 第 1 轮｜Step M4（`HK-CORE-007`｜攻防转移、伤害濒死、四步判定与锦囊全链｜`Review Tier: L2`）

- **日期／分支**：2026-12-23／`codex/architecture-eval`
- **隔离边界守恒**：零修改 `Source/HeroKillCore/Public/Battle/HeroKillBattle.h` 及全部 174 项既有旧批准测试；所有新增战斗逻辑完全隔离在 `Source/HeroKillCore/{Public,Private}/Kernel/`。

### 一、实际新增与拆分文件清单（全部 `< 800` 行）

| 文件路径 | 物理行数 | 职责 |
| :--- | ---: | :--- |
| `Source/HeroKillCore/Public/Kernel/HKBattleFlowTypes.h` | 388 | M4 纯值枚举、业务帧分类、攻防/伤害/判定/锦囊/特殊交互输入、决策载荷与 `FHKFlowDiagnostic` 诊断结构 |
| `Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h` | 417 | `FHKBattleFlowKernel` 统一内核契约（单一帧栈、唯一外循环 `Advance()`、全局唯一请求、类型分池上下文） |
| `Source/HeroKillCore/Private/Kernel/HKBattleFlowKernel.cpp` | 641 | 开局校验、帧栈压弹与池释放、256 根预算预留与故障封口、`M2-D02` 带长度白名单安全转义编码器、唯一推进循环与五元组请求校验 |
| `Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp` | 720 | 事实发布与唯一移牌/摸牌写点包装、顺次三区多弃子帧、三分离全场监听窗、观察者视图与 `#if WITH_DEV_AUTOMATION_TESTS` 受限测试入口 |
| `Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp` | 653 | `28C-08` 攻防命中与目标转移全链（主动/响应/受限额外杀、C01/A01/M01 模拟支付预检、豹头指定快照、门神重叠与沉鱼防循环、B222/B273 重算、强命/精准/无色盾/鱼肠剑、逐次需闪与防具判定、三板斧、追杀/强行命中、B437 防伤双弃、B76/B289/N2 结算区底牌收尾） |
| `Source/HeroKillCore/Private/Kernel/HKVitalityFlow.cpp` | 672 | `28C-09` 伤害/体力流失/体力支付/回复/受检复活统一写点、伤害来源增伤一次、B87 连续转移含转回、共享 `DamageId` 多点投影、B81 非零席多轮求药、求药前诀别、吕雉鸩杀拒转化保留原来源、B83 真人即时终局 `AbortClean` 与非终局先专属后清余牌 |
| `Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp` | 772 | `28C-10` 四步判定（翻前取消、翻牌入结算区、双空 B112 不改判不算失败、逐人改判旧牌离区先等子树、有效花色求值、取牌唯一去向）与延时锦囊生命周期（按生效名禁重、后放先判、先无懈后判定、手捧雷绕场防死循环） |
| `Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp` | 678 | 多层无懈反制链（每层从回合归属席重开清放弃集、奇偶结算、旧层序号拒绝、免疫/鲁莽改写/红颜不可无懈、`M2-D02` 无懈白名单保真）与锦囊全链（无中/单伤/休养全满血禁发/决斗双杀交一/借刀内杀等待不提前收武器清底牌/烽火/万箭/五谷威强优先公开池） |
| `Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp` | 249 | 特殊交互子系统：暗拼点封存同时揭示（平局未赢、盲牌零泄密）、攻心猜色暂存结算区与目标致死安全清理、舍身直接分配（不中转手牌、不计中途空手） |
| `Source/HeroKillTests/Private/HeroKillS28C08StrikeDefenseTest.cpp` | 517 | 逐行覆盖 `HeroKill.S28C08.01` ～ `12`（12 项） |
| `Source/HeroKillTests/Private/HeroKillS28C09DamageDyingTest.cpp` | 465 | 逐行覆盖 `HeroKill.S28C09.01` ～ `12`（12 项，含 `09.02` A～E 五子案） |
| `Source/HeroKillTests/Private/HeroKillS28C10JudgeNullifyTrickTest.cpp` | 522 | 逐行覆盖 `HeroKill.S28C10.01` ～ `12`（12 项） |
| `Source/HeroKillTests/Private/HeroKillM4MigrationRegressionTest.cpp` | 269 | 核销 `M2-D02`、复验 `M2-D03`（`05.16/18/22/23` 真实业务帧混栈、跨帧隔离、终局全栈池槽清零）及 `S12～S22`/`S28` 七人局跨环与有效花色核心回归（4 项） |

### 二、五项硬门禁自测证据

1. **静态红线检查（`Tools/Scripts/StaticGuard.bat`）**：
   - 退出码：`0`
   - 末两行摘要：
     ```text
     [静态红线] 扫描 274 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。
     [静态红线] ERROR 0 / WARN 0 / INFO 38
     [静态红线通过] 无阻断项。
     ```
2. **本机 UE 5.4.3 编译（`Tools/Scripts/BuildEditor.bat`）**：
   - 引擎路径：`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`
   - 工具链：`Visual Studio 2022 14.38.33145` / `Windows 10.0.19041.0 SDK`
   - 目标：`HeroKillEditor Win64 Development`
   - 结果：退出码 `0`，**0 错误、0 警告**。
3. **无头全量自动化回归（`Tools/Scripts/RunHeadlessTests.bat`）**：
   - 报告目录：`AutomationReports/Run_20261223_200427_beb06a/index.json`
   - 统计：**`Tests=335 / Succeeded=335 / Failed=0 / NotRun=0`**（原 295 项基线零缺漏，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`；新增 40 项 M4 用例全部发现并通过）。
4. **Git 洁净门禁**：
   - `git diff --check` 与 `git diff --cached --check` 均退出码 `0` 零报错。
   - 未跟踪文件仅含上述 13 个手写源码/测试文件，无构建脏产物混入。
5. **中文注释契约**：
   - 全部新增手写文件均使用中文注释，类/结构体/公开方法具备契约说明，生产代码注释零审查轮次编号。

### 三、未验证边界与后续承接声明

- 本轮全部为纯内存无头规则与单元测试证据，不代表实机 UI 或 Shipping 打包验收（`M2-D05` 仍由 Step 39 承接）。
- `M2-D02` 与 `M2-D03`（M4 真实业务帧部分）已提供完整自动化核销/复验证据，待独立审核者核准后在 `DEFERRED.md` 标记核销。
- 多来源技能/主辅印四象限联动、等价换槽不变性与完整观察者脱敏混合用例按计划由 **Step M5** 承接；生产入口统一切流、模糊回归直跑新内核与拆旧由 **Step M6** 承接。
