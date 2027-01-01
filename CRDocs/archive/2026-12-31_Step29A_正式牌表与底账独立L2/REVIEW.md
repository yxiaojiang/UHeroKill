# 独立审核记录（REVIEW）

## Step 29A 第 1 轮独立 L2 · 2026-12-31

**APPROVED · 13/13**。在 codex/architecture-eval 的 1662077 加送审工作树复核。正式四表可独立加载，错表拒载时仍可使用旧批次，同面实体可独立移动。未发现本步可达的 P0、P1 或新增 P2，五项门禁通过。按[任务单](../../../PlanDocs/HK-CORE-005/Steps/29A.md)仅核静态数据、牌区与交接，未接入玩家或 AI 对战、费用次数、响应恢复、胜负和存档。

### 逐项反查

行号指向[测试体](../../../Source/HeroKillTests/Private/HeroKillS29ADeckTest.cpp)。独立读取四份 JSON，按 count 展开并与[底账](../../../docs/Manifests/S29ADeckLedger.md)比对。四表归一换行后与 0ea266e 一致。

| 矩阵 | 判定 | 独审证据 |
| --- | --- | --- |
| 29A-01 | 等价 | Entities 214～257，95 条明细展开为连续 1～106，基本、锦囊、装备各 53、36、17，七区守恒。 |
| 29A-02 | 等价 | 232～262，逐张核对明细下标、牌名 ID、花色和点数，♠／♣／♥／♦ 为 26／26／27／27，均在 1～13。♥Q、♦Q 各三，其余各二。仅验暂用表。 |
| 29A-03 | 等价 | 82～87、123～158、215，按定义汇总与按实体计数均为杀 30、闪 15、药 8。 |
| 29A-04 | 等价 | 87～100、267～280，B438 十二项逐名核数。釜底换探囊一份后仍为 106，仅两者失配。 |
| 29A-05 | 等价 | 241～266，15 个装备 ID，九种非马装备加攻防马两类，共 11 类、17 件，六匹马各一、两类各三。 |
| 29A-06 | 等价 | 282～299，实体 2、3 均为 ♠8 杀。先移至席 0，旧来源重移遭拒，堆序、两手与移牌序号不变。另一张移至席 1 后守恒。 |
| 29A-07 | 等价 | AtomicReload 326～376，重复牌与技能、未知授予、未知牌、未知处理器、技能版本或作用域不符分别拒载。逐项核文件、条目、字段及旧快照。 |
| 29A-08 | 等价 | 326～350、377～384、406～410，四表逐一缺失、点数 0／14、份数 0／−1 均无部分结果，旧指针、牌种、总量与授予保留，恢复后换新。 |
| 29A-09 | 等价 | 原名 CountAndSuitDistribution 45～115 保留旧 31 处断言。默认 DEMO 与 OFFICIAL 牌 ID 无交集，正式批次无英雄及主辅印。 |
| 29A-10 | 等价 | [清单](../../../docs/Manifests/CardsManifest.md)逐 ID 核处理器和授予，30 种均为 PENDING。底账关联实体范围、合法、非法、特例及复验步。玩法未完成。 |
| 29A-11 | 等价 | [差异归属](IMPLEMENTATION.md)与跟踪及新增文件一致。请求开关默认全开，正式请求显式关闭三项，Reader 与技能解析共用候选快照。无后步派发、武器效果或旧内核混入。 |
| 29A-12 | 等价 | 161～190、216、372～374、386～405，按 [GUIDE](../../../PlanDocs/HK-CORE-005/GUIDE.md#L54) 独立核七对。鱼肠少授、错挂玉如意、虎符多授均能通过通用解析，由 GrantErrors 精确检出。非 Equipment 或禁用由加载器在 Cards.grantedSkillId 拒载。 |
| 29A-13 | 等价 | 对照 186 项历史报告、0ea266e 三份旧测试及 [TRACE](../../../PlanDocs/HK-CORE-005/TRACE.md)，十二项名称、断言区间与首接步相符。本轮恢复纯数据一项，余十一项按 29C／D／E／G／H／I／K 分别 1／2／1／2／2／1／2 项承接。 |

[加载器](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L94)逐批新建快照，零诊断才返回。[Store](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataStore.cpp#L12)仅在成功且指针有效时替换。[牌区](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L49)按份分号，MoveCards 在写入前校验来源。本步不涉及抽样或挂起。

### 独立门禁

- 改动源码中文注释及接口已核。按执行记录重算 Source 与 GameData JSON 共 301 文件，SHA256 为 261e257a1cc32b3c635b4fe0fde835c52d9a1399abfe7e5091d721433abe885b。
- StaticGuard.bat 退出 0，298 文件最长 990 行，Kernel 81 文件最长 794 行。
  - [静态红线] ERROR 0 / WARN 0 / INFO 15
  - [静态红线通过] 无阻断项。
- BuildEditor.bat 退出 0，UE 5.4.3 位于 D:/Ga/UEEngine/UnrealEngine-5.4.3-release。Win64 Development 返回 Target is up to date，零错零警。工具链据 UBT 编译日志为 VS2022 14.38.33145、SDK 10.0.19041.0，本轮未强制重编。
- RunHeadlessTests.bat 分组复跑 [S29 原名 1/1](../../../AutomationReports/Run_20261231_223037_4044c6/index.json)、[S29A 2/2](../../../AutomationReports/Run_20261231_223155_d092d7/index.json)。[首次全量](../../../AutomationReports/Run_20261231_223051_dda603/index.json)与[最终全量](../../../AutomationReports/Run_20261231_223208_d6a916/index.json)均 545/545，成功名集合相同，警告、失败、未跑、进行中均为 0。最终定向及全量均有 TEST COMPLETE、编辑器与脚本退出 0。
- 对照 215622_4f873d 的 542、113825_bc25cb 的 532、195148_68c677 的 508 均无缺名。174 原名、159 项 S28C、S19B.Fuzz.RandomActionsInvariant、M6.Fuzz、164 项归属、十万守恒、5σ、KP08、M6.Bench 全部成功。相对 542 仅增加上述三项。
- git diff --check 与 git diff --cached --check 均退出 0。未跟踪为四表、一份测试、底账和五份前序归档，无构建产物。

S29-A09 交 29L，S29-A10 待手游逐张核定。保留 C06 未完成及[原延期](DEFERRED.md)，29B 复验 R04。[前序三轮](../../archive/2026-12-31_HK-CORE-012_第4步整体复审与R01补验/INDEX.md)
