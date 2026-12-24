# HK-CORE-008｜第一段执行记录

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
