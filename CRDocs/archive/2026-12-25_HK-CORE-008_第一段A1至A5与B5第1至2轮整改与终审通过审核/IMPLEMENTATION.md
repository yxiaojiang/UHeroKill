# HK-CORE-008｜第一段执行记录

## 第 2 轮 · 2026-12-24 · Executor · Review Tier `L2`

本轮基线 `49c6457`，整改起点 `e0ae566`。按[第 1 轮审核](REVIEW.md)整改三项，交独立复核。审查本轮用 `git diff 49c6457 HEAD`，第一段全量用 `git diff e0ae566 HEAD`。

### 反例与对照

先在独立副本 `Temps/HK008` 用固定牌序、黑桃或红桃 5 及原内核重放。修前[断言报告](../Temps/HK008/AutomationReports/redR2b/index.json) 10/13，三组失败，退出 255。修后[专项报告](../Temps/HK008/AutomationReports/greenR2/index.json) 14/14，退出 0。原 10 个 HK008 测试体逐字比对一致，提取[共用夹具](../Source/HeroKillTests/Private/HeroKill008Fixture.h)，新增[四个正式用例](../Source/HeroKillTests/Private/HeroKill008ReviewTest.cpp)。

- **008-R1-01**　`DeathClose` 种子 8102～8105。三席各一牌，席 0 放雷至三血席 1，正常轮转，全部放弃救援。修前雷已弃但 J10 为零。现在先回收再按同一项号发 J10，存活检查只限制后续判定。对照无监听、J10 确认挂起、先置画地再判雷，验 M03 回收一次、J09/J10 同号各一次、仅一张判定、挂起时仍在席 1，恢复后 T11 和过点各一次，轮转到席 2。双席真人死亡保持终局截断。原 `Delayed` 继续验证救回取雷。
- **008-R1-02**　`SkipReason` 种子 8100、8101、8122、8123。席 1 直接预约与黑桃判画地原先均记 `SkipPhase`。现按席和阶段存去重原因，T07 消费时区分 `SkipPhase` 与 `CARD_IMPRISON`，两者重叠依排程顺序合并为 `SkipPhase|CARD_IMPRISON`。验证重复预约、真实确认挂起、连续跳过、轮转，跳过出牌无 T04/T05/T06。`SkipInterrupted` 种子 8124 在 T07 内致死，复活原席后自然轮转，剩余预约不再触发。
- **008-R1-03**　`DelayedBatch` 种子 8110～8115。三席各两张，席 0、1 分别放置延时。修前同名同批迁入席 2 和同名新建绑定均误成功，腾位及互换误拒。现写点先排除所有同批离区项，再逐项计入留存及迁入生效名。冲突整批拒绝，核对有序手牌与判定区、移牌序号、绑定、事实号与来源世代和计次。单张、异名同入、先迁入后移出及同名换位均通过。原 `Binding` 保留同名拒绝与取走解绑。

### 原工程五项门禁

- 新增注释与接口契约使用中文。UE 5.4.3，`D:/Ga/UEEngine/UnrealEngine-5.4.3-release/Engine`，MSVC 14.38.33145（工具目录 14.38.33130），Windows SDK 10.0.19041.0。`Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5` 退出 0，无编译警告。[构建日志](../AutomationReports/HK008_R2_build.log)
- `UnrealEditor-Cmd.exe HeroKill.uproject -DDC=NoZenLocalFallback -NoZenAutoLaunch -NullRHI -NoSound -Unattended -NoSplash -stdout -FullStdOutLogOutput -CrashForUAT "-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit" "-ReportExportPath=D:/TEmp/HeroKill/AutomationReports/HK008_R2"` 退出 0，完成日志正常。[报告](../AutomationReports/HK008_R2/index.json) · [日志](../AutomationReports/HK008_R2.log)。逐名核对第 1 轮 386 项、历史 376 项和迁移表，新增 4 项，390/390 全绿，失败、漏跑、警告均 0，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。
- `Tools/Scripts/StaticGuard.bat` 退出 0，295 个手写文件，最长 993 行。末两行

```text
[静态红线] ERROR 0 / WARN 0 / INFO 40
[静态红线通过] 无阻断项。
```

- `git diff --check`、`git diff --cached --check`、`git status --short -uall` 及两种差异核对。新增文件限夹具头和复审测试，构建产物均在忽略目录。Git 提示用户级 ignore 读取权限与换行转换。
- 范围截至 A4，隔离内核及自动化夹具。第二段 A6、B1/B2、A7 与 M5 待用户另行启动，正式牌库、实机、Shipping 与[延期项](DEFERRED.md)按原口径承接。

---

## 第 1 轮执行记录

2026-12-24 · 第 1 轮 · Executor · Review Tier `L2` · [交接状态](STATUS.md)

## 范围及提交

以 `e0ae566` 为整改起点，业务代码与 `37d3cdf` 一致。按[定稿](../PlanDocs/HK-CORE-008/PROPOSAL.md)及[补充说明](../PlanDocs/HK-CORE-008/SUPPLEMENT.md)执行。第一段按用户指令单独送审，审查差异用 `git diff e0ae566 HEAD`。正向夹具迁移和权限闭合仍归第二段。隔离内核自测，正式 005/006、实机、Shipping、性能和 M5 观察者完整脱敏另验。

- `73a2a5c` 固定[376 项基线及迁移表](HK-CORE-008-Baseline.md)，保护判定帧输出，延时实体随写点迁移，拼点双席预检及封存重验。
- `3caf258` 仅移动攻击目标及锦囊应答至 HKStrikeResolve.cpp、HKTrickResolve.cpp。副本拆后 379/379，含全部 376 项。
- 本轮末次提交覆盖 B5 至 A4 和补充反例。借刀保存关系和原武器，公开资格决定省问。共用攻击只读预检和联合预留，成功才消费父问。T07 先登记续点，B132 走中断清理。画地只按最终未中排程，雷伤在冻结前绑定独立结算事件。逐项记录防御、询问和命中进度。

## 复现与自测

独立副本 `Temps/HK008` 从当前工作树复制。用户提供的 Round6 探针保留，改写为 [带断言的用例](../Source/HeroKillTests/Private/HeroKill008Test.cpp)。独立进程筛选 `HeroKill.HK008.ThunderPass`，修前退出 3，`Map.h:672 Pair != nullptr`，栈指向 `HKDelayedFlow.cpp:341`。修后纳入全量。副本第一次全量缺 docs、Tools 与 PlanDocs，补齐后逐名复验。Zen 缓存不可用，改用引擎内置 NoZenLocalFallback。

| 用例后缀 | 固定种子、起手与操作 | 失败证据与修后断言 |
| --- | --- | --- |
| JudgmentReturn | 6300～6302，双席各一张，黑桃5，席0放雷，席1同名阻挡 | J03取消、J07/J08确认或强制摸牌对照无监听。修前命中体力仍4，修后1，核对签问及去向 |
| ThunderPass、Binding | 6100～6102、6800，三席各一张 | 未中、无懈、双空传递，再判与禁重。写点同名拒绝保留绑定，改投第三席，取走解绑 |
| Pindian | 6030～6035，三席各一张 | 空手、死亡、同席和越界曾建根，修后零写，错误交牌保留原问，正向双方暗选 |
| Collateral | 6400～6414，四席各四张，U0、A1、B3 | 初始超距、自指曾放行，失马、替换、禁杀曾误问。核对父子支付、武器去向、伤害次数、原问重试、旧号拒绝、暗牌对照及 C03 联合预留两槽和差一槽 |
| Skip | 6500～6507，双席各六张 | 修前跳过后仍停原阶段，修后 T07 挂起恢复直达下一阶段或收尾，连续跳过及状态到期 |
| Delayed | 6001～6007、6600～6601，双席各一张 | 修前缺 J09/J10、画地未跳、雷先弃。修后逐项同号，红桃、改判、双空、取消和抵消不误跳。濒死救回后只取雷，终局停止 |
| TargetItems | 6010～6013，三席各两张，席0双目标强命 | 修前首项防伤后次项漏问、A07死亡后漏发。修后独立目标项、放弃、接管重叠、一次支付 |
| NestedJudgment、EdgeCases | 6700～6702、6900～6901、6910、6920 | 双闪防具只抵一次，传雷留回与免疫，T07 内死亡中断，内外反向判定 |

可重试拒绝对比有序牌区、结算归属、体力、来源与计次、三条 PCG32 流、预算、请求和下一编号。已提交后失效按原因收尾。副本失败记录见 `Temps/HK008/AutomationReports/{redJ2,redP,redB,checkB}` 和 `Temps/HK008/crash.log`。

## 原工程门禁

- UE 5.4.3，`D:/Ga/UEEngine/UnrealEngine-5.4.3-release/Engine`，MSVC 14.38.33145（工具目录 14.38.33130），Windows SDK 10.0.19041.0。Build.bat HeroKillEditor Win64 Development -Project=D:/TEmp/HeroKill/HeroKill.uproject -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5，退出 0，无编译警告。[构建日志](../AutomationReports/HK008_build.log)
- UnrealEditor-Cmd.exe HeroKill.uproject -DDC=NoZenLocalFallback -NoZenAutoLaunch -NullRHI -NoSound -Unattended -NoSplash -stdout -FullStdOutLogOutput -CrashForUAT "-ExecCmds=Automation RunTests HeroKill;Quit" "-ReportExportPath=D:/TEmp/HeroKill/AutomationReports/HK008_A4"。退出 0，完成日志正常，[index.json](../AutomationReports/HK008_A4/index.json) 386 个唯一名称，376 旧项 + 10 新项，失败、漏跑、警告均 0，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。
- StaticGuard 退出 0，末两行摘要

```text
[静态红线] ERROR 0 / WARN 0 / INFO 40
[静态红线通过] 无阻断项。
```

- `git diff --check`、`git diff --cached --check`、`git status --short -uall` 及两种差异核对。构建产物和实验副本均在忽略目录。Git 提示用户级 ignore 读取权限和换行转换，仓库忽略规则有效。
