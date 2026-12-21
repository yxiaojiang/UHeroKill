# Step 28B 实施与自测记录（IMPLEMENTATION）

> 基线提交 `d18f28d`（Step 28A）。本步 Review Tier 为 `L2`。执行者不得自行批准。

## 第 2 轮整改送审（2026-12-21｜Review Tier `L2`）

### 一、按 S28B-R1-01～08 的整改

| 问题 | 整改 | 反例回归 |
| --- | --- | --- |
| S28B-R1-01 | 支付预检用 `ResolveEffectiveStrikeLimitIgnoring` 与模拟排除装备后的光环，不再读回已拟移走的虎符。 | `HeroKill.S28B.Review.PaymentSimulatedTally`：保留虎符、移除唯一来源、失败零变更。 |
| S28B-R1-02 | 防御/决斗按窗口核验转化实例、区域、张数与视为牌；零底牌要求在装防具来源；决斗批量消费底牌；连续两闪分属独立请求。 | `HeroKill.S28B.Review.UnifiedResponseWindows`。 |
| S28B-R1-03 | 拼点提交日志隐藏实体号；揭示结果写入 `LastRevealedPindianCardIds`；`VerifyNoHiddenLeak` 检查战报。 | `HeroKill.S28B.Review.PindianLeakDyingOrder` 与既有观察者用例。 |
| S28B-R1-04 | 自选顺序排列与舍身分配前移到预检；拼点/攻心手牌检查前移到开根操作之前。非法提交不封口、原请求可重试。 | `HeroKill.S28B.Review.InteractionRetryAndOrder`。 |
| S28B-R1-05 | 濒死询问按回合归属者环形重建；敌方仅鸩杀且当场重核射程；鸩杀强制死亡优先于 B81；诀别先判定终局再移牌。 | 同上濒死段。 |
| S28B-R1-06 | 攻心在猜测前冻结暗牌，猜错走伤害/濒死后再归还；舍身从牌堆直接进入结算区，不经过发动者手牌。 | 交互重试用例与既有舍身/攻心观察者用例。 |
| S28B-R1-07 | 自选顺序按机会、持有者与同级组记录进度；同名独立实例也进入选序。S24 旧断言保留，测试夹具在 `Activate` 前自动提交当前稳定顺序。 | 交互重试用例；S24 旧用例仍通过。 |
| S28B-R1-08 | 补齐上述反例，并覆盖五谷逐席选牌与公开池、疏财/舍身排除原因。 | 新增 4 项 `HeroKill.S28B.Review.*`。 |

### 二、自测证据

| 门禁 | 自测结果与证据 |
| --- | --- |
| 静态红线 | `Tools/Scripts/StaticGuard.bat` 退出 0。末两行：`[静态红线] 扫描 203 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。` 与 `[静态红线] ERROR 0 / WARN 0 / INFO 37`。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0，未见编译警告。引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 MSVC 14.38.33130，WinSDK 10.0.19041.0。 |
| 无头回归 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0。报告 [`AutomationReports/Run_20261221_153204_7bec1f/index.json`](../../../AutomationReports/Run_20261221_153204_7bec1f/index.json)：发现 161、成功 161、失败 0、未跑 0。含 7 项 `HeroKill.S28B.*`、既有 S24/S25/S28/S28A 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。 |
| Git 检查 | 工作区与缓存区 `git diff --check` 退出 0。未跟踪外部文件 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md` 不纳入本步。 |

### 三、验证边界

- 限本机 Windows Editor 无头与纯内存隔离夹具。未验 UI、正式 106 牌/39 英雄或发布包。
- 狼牙棒锁目标、正式装备与完整英雄技能仍留给 Step 29。
- 执行者未自行批准。待第 2 轮 `L2` 独立复审。
