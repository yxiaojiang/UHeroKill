# Step 28C-01 第 1 轮独立审核记录（完整归档）

## Step 28C-01 第 1 轮 · 2026-12-23 · L2 · REJECTED

独立审核只覆盖隔离树 `D:\TEmp\HeroKill-28C01`、分支 `step-28c-01`、批准基线 `b5e5d38`。未改业务代码，未提交 Git，未核销 `.claude/Plan.md`，未启动 28C-02。原工作树 `D:\TEmp\HeroKill` 仍保持 Step 29 混合差异，状态仍为 `BLOCKED`。

结论：`REJECTED`。P0 0 项，P1 OPEN 1 项，P2 OPEN 2 项。定向 10/10 与全量重跑 184/184 不能代替 01.04 / 01.05 对写点完整性的独立核对。

### 隔离核对

| 项 | 独立结果 |
| --- | --- |
| 隔离树 HEAD | `b5e5d38`，候选未提交 |
| `b5e5d38` 与 `e9f2c18` | `Source`/`Content`/`Tools` 树哈希一致：`f6b0b832` / `c80c95dc` / `cb0c347b` |
| 原工作树 | `main` @ `b5e5d38`，仍含 official JSON、OfficialEquipment/TrickPlay、S29 测试；`CRDocs/STATUS.md` 仍为 Step 29 `BLOCKED` |
| 候选禁入项 | 隔离树无 `official_*.json`、无 OfficialEquipment/TrickPlay、无 S29 测试 |
| Step 29 归档 | `CRDocs/archive/2026-12-22_Step29_正式牌库未审BLOCKED保全归档/` 保留 `S29-A01`～`A12` 原号，结论仍为未通过 |
| 越权实现 | `HeroKillCore` 无本步运行期事件类型、全场监听、调度器或业务迁移 |

### S28C01-R1-01 · P1 · OPEN

写点盘点漏登生产入口 `FHeroKillCardZoneManager::DrawCardsToSettlement`。

独立反搜确认：该函数在 `HeroKillDrawRecycle.cpp:193` 实现，经 `DrawPrefixInto` 以 `ReasonTag = Draw` 直调 `MoveCards`，目标区是结算区，不经过手牌，也不走 `MoveCardsWithEquipment`。生产调用点是 `HeroKillSkillInteraction.cpp:175` 的 `TryBeginSheshen`，按掉血点数摸 `LostHp * 2` 张入结算区。头文件写明它与 `DrawCards` 共用回收洗牌规则，但是另一条公开摸牌入口。

候选写点清单把摸牌主入口只写成 `DrawCards`，旁路清单写“均已归属，不是未登记漏口”，但未出现 `DrawCardsToSettlement`。冻结写点表 `HeroKillS28C01WritePointsExpected.cpp` 与 01.05 测试也只核 `W-DRAW` / `W-DRAW-TURN` / `W-DRAW-ZONE` / `W-DRAW-S28B`。01.04 只遍历该冻结表，不会发现漏项。

这与 [28C-01 任务单](../../../PlanDocs/HK-CORE-006/Steps/28C-01.md) “找出每个既有写入点及旁路”以及 01.04 “根命令、恢复、直接效果三路均追到写点”、01.05 “无未归属旁路”不符。舍身摸牌入结算区对应 M18，不能并进普通入手摸牌的 D05/M11。

整改要求：

1. 在写点清单、冻结写点表和差异台账补登 `DrawCardsToSettlement`：路径、符号、提交点 `MoveCards`、旧通知、对应事实（至少 D 族摸牌完成与 M18 结算区暂存），并标明它绕过装备包装、不入手牌。
2. 01.04 或 01.05 增加对该入口的断言：源码能定位 `DrawCardsToSettlement` 与 `TryBeginSheshen` 调用，且该点不得标成恢复发布者。
3. 再反搜 `MoveCards` / `DrawCards*`，确认没有第二条未登记的生产摸牌入口。`DiscardCards` 目前只被 S07 测试调用，可在清单中注明“非对局生产路径”，但不得把舍身结算区摸牌继续漏掉。

### S28C01-R1-02 · P2 · OPEN

01.07 五档展开断言过弱。`HeroKillS28C01MappingTest.cpp:86-89` 构造 `SUP_<组键>_S<星>` 后只断言字符串以 `SUP_` 开头，该条件恒真。11 组与展开计数 55 有断言，但没有核对该命名格式本身。正式辅印定义留给 30A，本步至少应断言展开 ID 等于约定格式，并保持“不假设同组双装”。

### S28C01-R1-03 · P2 · OPEN

01.04 / 01.05 主要核冻结表内已登记项，没有从 `MoveCards` 反搜未登记入口。`RootResumeAndDirectEffect` 用 `Symbol` 或 `CommitSymbol` 任一命中即过。这使 R1-01 这类漏项可以在 10/10 下通过。整改 R1-01 时应同时补一条反搜或等价完整性断言。

### 01.01～01.10 独立核对

测试数量 10 不能代替下表。独立期望来自测试模块冻结表，审核方另用 `CATALOG.md` / `MAPPING.md` / `TRACE.md` 对照，未读取未审 official JSON，也未从运行期注册表回填。

| 行号 | 测试名 | 断言位置 | 独立结果 | 未验证边界 |
| --- | --- | --- | --- | --- |
| 01.01 | `HeroKill.S28C01.Catalog.CompleteAndMissingId` | `HeroKillS28C01CatalogTest.cpp:44-57`，缺项 `HeroKillS28C01Validate.cpp:73-80` | 通过。冻结表 164 项，13 族，前 40 / 后 104 / 查 6 / 记 14；编号、类别、单位与 CATALOG 一致。删 G04 后按编号报错 | 无运行期目录枚举 |
| 01.02 | `HeroKill.S28C01.Catalog.DuplicateUnitAndDanglingRef` | `HeroKillS28C01CatalogTest.cpp:70-90` | 通过。同号不后写覆盖；悬空 `Z99` 定位对象。60 技能时刻引用与 MAPPING 一致 | 无运行期订阅解析 |
| 01.03 | `HeroKill.S28C01.Catalog.FourCategoryDispatchDuty` | `HeroKillS28C01CatalogTest.cpp:108-166` | 通过。前后 144 有派发职责，查记 20 零发动。旧零伤分支 `DamagePlay.cpp:357` 只作旧路径记录 | 未接通全场监听 |
| 01.04 | `HeroKill.S28C01.WritePoints.RootResumeAndDirectEffect` | `HeroKillS28C01CatalogTest.cpp:179-215` | 不通过。已登记的根命令、恢复、直接效果能定位；5 个恢复点均未标唯一发布者。漏登 `DrawCardsToSettlement`，见 R1-01 | 恢复尚未迁入统一调度 |
| 01.05 | `HeroKill.S28C01.WritePoints.DrawDealReplaceDeathClear` | `HeroKillS28C01CatalogTest.cpp:228-265` | 不通过。直接摸 `DrawCards`、发牌、装备替换、死亡清区四条已登记路径属实；舍身 `DrawCardsToSettlement` 是未归属摸牌旁路，见 R1-01 | 06/07 统一采集仍未做 |
| 01.06 | `HeroKill.S28C01.Mapping.HeroesSkillsAndGrantFlags` | `HeroKillS28C01MappingTest.cpp:28-64` | 通过。39 人 60 技能、55 可授、5 禁授，名单与 MAPPING 一致。禁授五人无主印正例 | 正式英雄留给 31A/32A |
| 01.07 | `HeroKill.S28C01.Mapping.SupportSealFiveStarsEach` | `HeroKillS28C01MappingTest.cpp:78-97` | 计数通过：11 组、组键不重复、展开 55。五档 ID 断言过弱，见 R1-02 | 正式辅印留给 30A |
| 01.08 | `HeroKill.S28C01.Mapping.DeckDefinitionsAndEquipment` | `HeroKillS28C01MappingTest.cpp:111-138` | 通过。30 种 106 张、装备 15 种 17 件、授予技能 7 项，与 MAPPING 及 005 七装备名单一致 | 未装载 official JSON；B439 逐张点数仍待实机 |
| 01.09 | `HeroKill.S28C01.Mapping.ReviveUndertakeAndGainHealAreFixtures` | `HeroKillS28C01MappingTest.cpp:151-185` | 通过。L12 标夹具，首验 28C-09，复验 28C-12；承接/获牌回血未写入正式技能或牌定义 | 夹具轨迹留给 28C-12 |
| 01.10 | `HeroKill.S28C01.Trace.OldThirtyRequirementsOwned` | `HeroKillS28C01MappingTest.cpp:198-222` | 通过。旧 005 `28C-01`～`28C-30` 主责与 TRACE 一致，再验点均为 12.12。旧 `28C-01` 主责是 06.01，不是本步 01.01 | 旧 30 行业务复验留给 06～12 |

目录快照、分类计数、对象映射、夹具边界和旧 30 行归属本身成立。阻断点是写点完整性，不是目录缺项。

### 独立门禁

均在 `D:\TEmp\HeroKill-28C01` 执行。

1. **StaticGuard**　退出码 0。末两行：`扫描 217 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。` / `ERROR 0 / WARN 0 / INFO 38`
2. **UE 5.4.3 编译**　引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，Windows SDK 10.0.19041.0。审核中曾误用 `-Rebuild` 清掉编辑器二进制，已按授权补编引擎与项目，2713 动作，退出码 0，未见 `warning C`。随后 `.\Tools\Scripts\BuildEditor.bat` 退出码 0，`Target is up to date`。
3. **定向**　[Run_20261223_090127_70f208](../../../AutomationReports/Run_20261223_090127_70f208/index.json) 退出码 0，10/10。
4. **全量**　首次 [Run_20261223_090252_16b2c6](../../../AutomationReports/Run_20261223_090252_16b2c6/index.json) 183/184，唯一失败 `HeroKill.S19B.Tools.BuildPanelLocalHostGuard`，`WinError 10053`。本步未改该测试或构建面板。立即重跑 [Run_20261223_090337_2ff1e9](../../../AutomationReports/Run_20261223_090337_2ff1e9/index.json) 退出码 0，184/184，失败 0，漏跑 0。名称集 = 28B 的 174 旧名 + 本步 10 名，含 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。该 Host 失败判定为环境抖动，与 2026-12-21 同类记录一致，不是本步回归。
5. **Git**　`git diff --check` 与 `git diff --cached --check` 退出码 0。未跟踪仅为 28C-01 测试/文档与 Step 29 归档。`Binaries/`、`Intermediate/`、`Saved/`、`AutomationReports/` 未纳入候选。

执行者报告 `Run_20261222_170200_6f851d` / `Run_20261222_170251_acbae6` 只作对照，本轮不以那些报告代替独立复跑。

### 证据边界

- 未验运行期事件类型、全场监听、调度器、业务迁移。
- 未验正式英雄、技能、主辅印、106 张牌真实来源。
- 未验 UI、Shipping 剔除或发布包。
- Step 29 仍为 `BLOCKED`，本轮不核销 `S29-A01`～`A12`。
- `APPROVED` 尚未给出。通过前不提交、不核销 Plan、不启动 28C-02。

### 下一步

执行者只修本轮 OPEN 项，尤其是 `S28C01-R1-01`。修完后更新 `IMPLEMENTATION.md`，将 `STATUS.md` 置回 `READY_FOR_REVIEW`。不要自行写 `APPROVED`。
