# 独立审核记录（REVIEW）

## HK-CORE-008 第一段｜第 2 轮 · 2026-12-25 · L2 · APPROVED

独立复核 `codex/architecture-eval` 的 `49c6457..6edabc0`，对照第一段完整差异 `e0ae566..6edabc0`、[定稿](../PlanDocs/HK-CORE-008/PROPOSAL.md)、[补充说明](../PlanDocs/HK-CORE-008/SUPPLEMENT.md)及[第 2 轮执行记录](IMPLEMENTATION.md)。上轮三项全部核销，本轮无新增问题，P0、P1、P2 未关闭项均为 0。

### 复验结果

沿用第 1 轮隔离副本的[原始探针](../Temps/HK008_R1/Source/HeroKillTests/Private/HeroKill008Test.cpp#L836)，同步本轮五个内核文件并逐个核对文件哈希。UE 5.4.3 副本编译和 `HeroKill.Review008` 运行均退出 0。以下按采集值与[回归断言](../Source/HeroKillTests/Private/HeroKill008ReviewTest.cpp)交叉核对。[探针报告](../AutomationReports/HK008_R2Review_probe/index.json) · [日志](../AutomationReports/HK008_R2Review_probe.log)

- **008-R1-01｜P1 · RESOLVED**　[延时结算](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L343)先回收雷，再清项号并派发 J10，随后检查原主存活。种子 8102 中席 1 死亡，雷已弃，J09/J10 均为事件 29，各一次。T11 一次，轮转至席 2。DeathClose 验证 J10 挂起期间尚未轮转，恢复后只回收与过点一次，旧画地不再判。真人终局截断及救回取雷对照通过。
- **008-R1-02｜P1 · RESOLVED**　[阶段续点](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L306)按席和阶段取出原因后才派发 T07。种子 8100 直接预约记录 `SkipPhase`，8101 画地记录 `CARD_IMPRISON`，各一次。SkipReason 与 SkipInterrupted 验证重复预约去重、合并原因顺序、连续挂起恢复、跳过时无 T04/T05/T06，以及死亡中断后复活轮转无残留。
- **008-R1-03｜P2 · RESOLVED**　[移牌写点](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L72)先排除同批离区项，再校验留存和迁入的生效名。种子 8110 同名双雷迁入被拒，三区数量为 1/1/0，绑定 2，新增事实 0。8111 单张迁入成功，三区为 0/1/1，新增事实 5。DelayedBatch 另验新建同名拒绝、异名同入、腾位和互换，拒绝时区序、绑定、移牌序号、事实号及来源保持一致。

### 独立门禁和范围

- 原工程 UE 5.4.3 Build.bat HeroKillEditor Win64 Development 退出 0，目标已是最新。副本增量构建 11 个动作通过。[原工程构建](../AutomationReports/HK008_R2Review_build.log) · [副本构建](../AutomationReports/HK008_R2Review_probe_build.log)
- UnrealEditor-Cmd.exe 使用 NoZenLocalFallback、NullRHI、NoSound、Unattended、NoSplash，执行 `Automation RunTests StartsWith:HeroKill;Quit`，退出 0，完成日志正常。**390/390**，失败、漏跑、警告均 0，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。逐名核对 376 项历史基线和[迁移表](HK-CORE-008-Baseline.md)，第 1 轮 386 项全保留，新增 DeathClose、SkipReason、SkipInterrupted、DelayedBatch。与本轮送审报告名称一致。原 10 项测试体逐字一致，共用夹具函数移至头文件并改为 inline。[全量报告](../AutomationReports/HK008_R2Review/index.json) · [日志](../AutomationReports/HK008_R2Review.log)
- StaticGuard 退出 0，ERROR 0 / WARN 0 / INFO 40。两段提交差异、工作树与暂存区 diff --check 通过。审核前工作树干净，Git 提示用户级 ignore 读取权限，仓库忽略规则有效。

通过范围为第一段截至 A4 的隔离内核与自动化夹具。第二段 A6、B1/B2、A7 和 M5 待用户分别启动。正式牌库、实机、Shipping 与[延期项](DEFERRED.md)按原计划承接。当前两轮保留在活动区。

---

## HK-CORE-008 第一段｜第 1 轮 · 2026-12-24 · L2 · REJECTED

独立复核 `codex/architecture-eval` 的 `e0ae566..49c6457`，业务基线 `37d3cdf`。按[定稿](../PlanDocs/HK-CORE-008/PROPOSAL.md#L19)、[实施补充](../PlanDocs/HK-CORE-008/SUPPLEMENT.md)及[原子时刻目录](../PlanDocs/HK-CORE-006/CATALOG.md)核对[实施记录](IMPLEMENTATION.md)。第一段截至 A4。P0 0 项，P1 2 项，P2 1 项，均为 OPEN。全量通过，独立探针复现两项关键时序及事实契约缺口。

### 问题与复审条件

**008-R1-01｜P1 · OPEN · A2 雷伤非终局死亡漏发 J10。** [HKDelayedFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L343) 回收雷后先检查原主存活，死亡直接完成帧，跳过第 360～370 行的逐项 J10。目录要求每个已开始的延时项在生效或失效后收尾。现有 [Delayed](../Source/HeroKillTests/Private/HeroKill008Test.cpp#L600) 只覆盖救回和真人终局。

独立副本种子 8102，三席，席 0 真人，敌方席 1、2 存活。席 0 给 3 血席 1 放雷，正常轮转至判定，黑桃 5 命中，全部放弃救援。席 1 死亡，雷已弃，T11 一次，轮转至席 2，J09 事件 29 一次，J10 零次。复审须在非终局完成当前项的收尾事实，保证 J09/J10 同号各一次、雷只回收一次、死亡席不再判下一张、B132 只收尾一次。保留 B83 终局截断及救回取牌，补 J10 监听挂起恢复对照。

**008-R1-02｜P1 · OPEN · A3 跳过原因丢失。** [HKDelayedFlow.cpp](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L334) 和 [HKBattleFlowTurns.cpp](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L20) 都只往[阶段集合](../Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h#L576)写阶段。派发 T07 时[固定写 SkipPhase](../Source/HeroKillCore/Private/Kernel/HKBattleFlowTurns.cpp#L316)。[现有断言](../Source/HeroKillTests/Private/HeroKill008Test.cpp#L308)只判非空。定稿 A3 和目录 T07 要求携带跳过原因。

种子 8100 直接预约席 1 跳出牌，8101 对同席放画地并翻黑桃 5。两局均只发一次 T07，事件分别为 40、47，原因均为 `SkipPhase`。画地的 J09/J10 同号 29，牌已弃。复审须在排程时保留实际原因，T07 可区分画地与直接预约。验同阶段重复排程、挂起、死亡中断和轮转清理，仍只跳一次，不补发 T04/T05/T06。

**008-R1-03｜P2 · OPEN · A1 批量传递绕过同名禁重。** [HKCardMoveWritePoint.cpp](../Source/HeroKillCore/Private/Kernel/HKCardMoveWritePoint.cpp#L56) 只查提交前目标区，忽略同批其他迁入项，新建绑定分支也未在写点校验目标同名。种子 8110，席 0、1 各有一张有效同名雷，席 2 判定区空。一次 CommitMoveBatch 将两张都转至席 2，成功，三区数量由 1/1/0 变成 0/0/2，产生 9 条事实。8111 只转第一张，成功且为 0/1/1。当前 [PassThunder](../Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp#L133) 单张提交，故按写点边界列 P2。

复审按整批预期归属校验有效牌名，冲突整批拒绝，原区序、绑定、事实号和来源保持不变。补同批同名、单张合法、异名及同批移出后迁入的对照，保留已有同名拒绝与解绑断言。

### 独立复核证据

- 原工程 UE 5.4.3，Build.bat HeroKillEditor Win64 Development 退出 0，目标已是最新。[构建日志](../AutomationReports/HK008_R1_build.log)。另在隔离副本从源码编译 42 个动作，MSVC 14.38.33145、SDK 10.0.19041.0，退出 0。[副本构建](../AutomationReports/HK008_R1_probe_build.log)
- UnrealEditor-Cmd.exe 使用 NoZenLocalFallback、NullRHI、NoSound、Unattended 和 NoSplash。先单进程运行 `HeroKill.HK008.ThunderPass` 1/1，再运行 `Automation RunTests StartsWith:HeroKill;Quit`，两次退出 0，完成日志正常。[传雷](../AutomationReports/HK008_R1_Thunder/index.json) · [全量](../AutomationReports/HK008_R1/index.json) · [日志](../AutomationReports/HK008_R1.log)
- 逐名对照[历史基线](../AutomationReports/Run_20261224_161626_e870fc/index.json)和[迁移表](HK-CORE-008-Baseline.md)，376 项一致，新增 HK008 10 项。386 个唯一名称全部成功，失败、漏跑、警告均 0，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。原测试文件无差异。核对 S2 独立提交 `3caf258` 的拆分与[拆后报告](../Temps/HK008/AutomationReports/splitAll/index.json) 379/379，包含全部基线。修前缺键见[执行方日志](../Temps/HK008/crash.log#L825)。
- 核对[判定交付](../Source/HeroKillCore/Private/Kernel/HKJudgmentFlow.cpp#L612)与父帧消费，J03/J07/J08 无监听、实停确认、自动摸牌及嵌套对照通过。雷未中、抵消、双空传递及下家再判通过。拼点建根和签问前重验、错误交牌保留请求通过。画地最终结果、雷伤独立归属及救回只取雷通过。
- 核对[借刀锁定](../Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp#L328)、[应答](../Source/HeroKillCore/Private/Kernel/HKTrickResolve.cpp#L374)和[联合预留](../Source/HeroKillCore/Private/Kernel/HKStrikeFlow.cpp#L252)。四席失马、换武器、禁杀、暗牌对照、支付失距重试及放弃、旧号拒绝通过。两槽恰足时内杀已支付并停在 C03 监听，差一槽时 BudgetExceeded 清栈清问，武器和杀留原区。六阶段续点、连续跳过、到期、A07 内死亡、接管重叠及防伤确认和放弃的逐项断言通过。
- 独立采集探针仅加入忽略目录的[副本测试](../Temps/HK008_R1/Source/HeroKillTests/Private/HeroKill008Test.cpp#L836)，运行 `HeroKill.Review008.Delayed` 和 `HeroKill.Review008.Batch`，退出 0。按事实及牌区实值判定上述问题。[时序报告](../AutomationReports/HK008_R1_probe/index.json) · [批次报告](../AutomationReports/HK008_R1_batch/index.json)
- StaticGuard 退出 0，ERROR 0 / WARN 0 / INFO 40。提交区间、工作树及暂存区 diff --check 通过。审核前工作树干净，Git 提示用户级 ignore 读取权限，仓库忽略规则有效。

### 边界与交接

证据限隔离内核及自动化夹具。A6、B1/B2、A7 待用户另行启动，M5 共同结算和完整脱敏、29D 正式牌库、实机与 Shipping 按原计划复验。[延期项](DEFERRED.md)保持有效。执行者先处理本轮三项并补断言，复跑门禁后交第 2 轮。当前任务仅第 1 轮，[归档索引](archive/INDEX.md)沿用。
