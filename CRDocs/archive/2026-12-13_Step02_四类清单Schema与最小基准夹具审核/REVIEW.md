# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [`archive/INDEX.md`](../INDEX.md)。

## 第 2 轮独立审核 · Step 02（2026-12-13）

- **结论**　`APPROVED`，审核等级 `L1`。`S02-01`、`S02-02`、`S02-03` 均为 `RESOLVED`，无新增问题。
- **审核者与基线**　Codex（Reviewer），`main` / `7987b25` 加送审工作区。按 [Step 02 验收条款](../../../.claude/Plan.md)复核 [第 2 轮整改](IMPLEMENTATION.md#第-2-轮整改记录--step-022026-12-13)。

### S02-01 · P1 · RESOLVED · 必填字段与嵌套卡牌引用已验收

校验在 Editor 测试模块内执行，七类 JSON 按字段检查类型，先收集 `SkillIds` 与 `CardIds` 再校验引用。独立静态核对七类文件的顶层元数据、42 个稳定 ID 与 40 条跨文件引用，均可解析。用本轮隔离编译的二进制复跑两个原始负例。将转化和追击目标改为不存在的卡牌时，分别定位到 `SKILL_DEMO_CONVERT_STRIKE.effects[0].params.VirtualCardId` 和 `SKILL_DEMO_EQUIP_FOLLOWUP.effects[0].params.FollowupCardId`。删除 `CARD_DEMO_STRIKE.name` 时定位到该条目的必填字段。两次用例均为 `Fail`，批处理均退出 `255`。[测试源码](../../../Source/HeroKillTests/Private/HeroKillS02GameDataFixturesTest.cpp) · [悬空引用诊断](../../../AutomationReports/Reviewer_S02_R2_4wdftc8b/DanglingSkillCardRefs.log) · [缺字段诊断](../../../AutomationReports/Reviewer_S02_R2_4wdftc8b/MissingRequiredCardName.log)

### S02-02 · P1 · RESOLVED · 追摸辅印完整表达成功后追加摸一张

四条辅印修正均保留八个外层字段。四个 `kind` 与 Schema 和 Step 23 计划一致，分别为 `Probability`、`NumericParam`、`QuotaCostCondition`、`AppendedSubEffect`。追摸修正目标为 `SKILL_DEMO_SEAL_GRANTED_SHIELD`，子效果明确写入 `OnSuccess`、`EFF_DRAW_CARDS` 与整数 `DrawCount=1`，与清单一致。隔离副本删除摸牌数时返回 `255` 并定位缺失字段。另一轮同时添加第九个外层字段、更换触发时点并把摸牌数改成字符串，三处均报出相应诊断，批处理退出 `255`。[Schema](../../../docs/ManifestSchema.md) · [追摸样例](../../../Content/GameData/Seals/Support/demo_support_seals.json) · [缺参数诊断](../../../AutomationReports/Reviewer_S02_R2_4wdftc8b/MissingSubEffectDrawCount.log) · [结构与类型诊断](../../../AutomationReports/Reviewer_S02_R2_4wdftc8b/InvalidSubEffectTimingTypeAndKey.log)

### S02-03 · P1 · RESOLVED · Step 01 归档证据可直接访问

归档的 `STATUS.md`、`REVIEW.md`、`IMPLEMENTATION.md` 与 `7987b25` 的活动区原文逐份比对。除 `REVIEW.md` 的 37 处与 `IMPLEMENTATION.md` 的 1 处链接重定位外，正文一致，重定位前后的目标相同。包含根索引在内，57 条相对链接均可达，其中 3 个标题锚点均匹配。三轮结论及问题 ID 完整保留。[Step 01 归档](../2026-12-13_Step01_工程骨架与构建面板审核/INDEX.md) · [静态复核结果](../../../AutomationReports/Reviewer_S02_R2_4wdftc8b/StaticReviewSummary.json)

### 独立回归与停止点

| 项目 | 第 2 轮实测结果 |
| --- | --- |
| 编译 | 无项目编译缓存的隔离副本通过 UE 5.4.3 `Build.bat`，VS2022 14.38.33145（MSVC 14.38.33130）、Windows SDK 10.0.19041.0。13/13 个动作完成，0 错误、0 警告、0 替换字符，退出 `0`。[编译日志](../../../AutomationReports/Reviewer_S02_R2_4wdftc8b/BuildEditor.log) |
| 双次无头测试 | 连续从独立进程运行 `RunHeadlessTests.bat`。两次均通过 `HeroKill.S01.CoreLoads`、`HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S02.ManifestAndPackagingConfig`，均记录 `TEST COMPLETE`，各 3 成功、0 失败、0 漏跑，退出 `0`。三份配置 SHA-256 前后相同。[第 1 次报告](../../../AutomationReports/Reviewer_S02_R2_4wdftc8b/Headless1/index.json) · [第 2 次报告](../../../AutomationReports/Reviewer_S02_R2_4wdftc8b/Headless2/index.json) |
| 注释、行数与依赖 | 21 个手写源文件与脚本通过中文注释检查，最大文件为 `HeroKillS02GameDataFixturesTest.cpp` 的 891 行。新增 `Json` 依赖位于 `HeroKillTests`，`HeroKillCore` 仍仅依赖 `Core`。 |
| Git 双检 | 从 HEAD 初始化临时索引和独立对象目录，纳入 6 个已修改文件、17 个未跟踪文件。23 个拟提交文件的 `git diff --check` 与 `git diff --cached --check` 均退出 `0`。实际 `GitDiffCheck.bat` 退出 `0`，真实索引的 SHA-256 和 mtime 一致，暂存区为空，HEAD 未移动。[Git 核查](../../../AutomationReports/Reviewer_S02_R2_4wdftc8b/GitReviewSummary.json) |

**证据边界**　四项负例均在隔离副本运行，真实工作区仅回写审核记录与状态。Step 02 仍待用户验收和核销，送审差异未进入 Step 03。正式内容仍待定稿，`NonUFS` 实际打包产物属 Step 35 验收。

---

## 第 1 轮独立审核 · Step 02（2026-12-13）

- **结论**　`REJECTED`，审核等级 `L1`。P0 0 项，P1 3 项。实际演示数据的 ID 引用全部可解析，编译和两次原样无头测试均通过。阻塞项是自动化门禁漏检必填字段与技能参数引用、追加子效果样例缺少规则参数，以及 Step 01 归档证据链接失效。
- **审核者与基线**　Codex（Reviewer），`main` / `7987b25` 加 Step 02 送审工作区。对照 [Step 02 验收条款](../../../.claude/Plan.md)和[实施记录](IMPLEMENTATION.md)。

### S02-01 · P1 · OPEN · 自动化漏检必填字段和技能中的卡牌引用

Step 02 验收要求验证字段齐全、跨文件引用 ID 一致。`HeroKill.S02.DemoGameDataSchemaAndRefs` 在技能效果循环中只查 `handlerId`，没有读取 `params.VirtualCardId` 或 `params.FollowupCardId`。卡牌循环也没有验证 [Schema](../../../docs/ManifestSchema.md)列为必填的 `name`。在隔离副本分别将转化和追击的目标改为不存在的卡牌、删除 `CARD_DEMO_STRIKE.name`，两次均报告 `Success`、退出 `0`。作为对照，将同一个不存在的 ID 写入 `responseCardIds` 时，用例准确报告失败，批处理退出 `255`。这些是当前夹具的普通编辑错误，会绕过明确的 Step 02 门禁。[测试源码](../../../Source/HeroKillTests/Private/HeroKillS02GameDataFixturesTest.cpp) · [三项负例结果](../../../AutomationReports/Reviewer_S02_R1_pggagpcp/NegativeTestSummary.json)

**最小整改**　针对当前演示 Schema 检查七类文件的必填字段及类型、已使用的嵌套引用，包括上述两条技能到卡牌的引用。复跑这些负例并定位到条目和字段。保持校验在 Editor 测试模块内。

### S02-02 · P1 · OPEN · 追加子效果样例未表达约定的摸牌数

追摸辅印在清单中定义为印盾成功后追加摸 **1** 张牌。实际八字段修正的 `value` 只有处理器 ID `EFF_DRAW_CARDS`，缺少 `DrawCount`。规则注册表将处理器定义为摸指定张数，普通摸牌与限次技能调用该处理器时均显式提供 `DrawCount`，冻结 Schema 也没有为此修正规定默认值。因此追加子效果只有类别和处理器引用，尚无法从演示数据得到清单约定的行为。另有两个 `kind` 值与 Step 23 计划中的 `QuotaCostCondition`、`AppendedSubEffect` 命名不同，冻结时应统一或明确映射。[辅印样例](../../../Content/GameData/Seals/Support/demo_support_seals.json) · [主辅印清单](../../../docs/Manifests/SealsManifest.md) · [规则注册表](../../../Content/GameData/Rules/demo_rules.json) · [冻结 Schema](../../../docs/ManifestSchema.md)

**最小整改**　保留八个外层字段，使追加子效果数据明确表达触发时点、处理器和摸 1 张牌的参数，同步 Schema、清单、夹具及测试断言。

### S02-03 · P1 · OPEN · Step 01 审核证据从归档内不可直达

根索引和归档索引均登记正确。归档的 `STATUS.md`、`REVIEW.md`、`IMPLEMENTATION.md` 逐份与 `7987b25` 的活动区原文比较，全文一致，三轮状态 `REJECTED` → `REJECTED` → `APPROVED` 完整保留。但原文移入两层更深的目录后，归档 `REVIEW.md` 和 `IMPLEMENTATION.md` 仍用旧的相对路径，实测分别有 37 处和 1 处链接目标不存在。比如第 3 轮 Git 证据链接以 `../AutomationReports/` 开头，而报告实际位于工程根目录的 `AutomationReports/`。从活动区原位置解析这些链接时均可达。归档须能追溯逐项证据，当前入口虽可打开，归档后的证据链仍断在文件内。[归档总索引](../INDEX.md) · [Step 01 归档](../2026-12-13_Step01_工程骨架与构建面板审核/INDEX.md) · [链接核查结果](../../../AutomationReports/Reviewer_S02_R1_pggagpcp/StaticReviewSummary.json)

**最小整改**　按归档文件的新位置修正相对路径，逐一复验目标可达，保留原始结论、问题编号和证据正文。

### 独立复核结果

| 项目 | 实测结果 |
| --- | --- |
| 四类跟踪清单 | 卡牌、英雄、技能、主辅印分别登记 10、2、5、5 项，均为统一 7 列。所有条目为 `DEMO`，Schema 与四份清单均明确演示条目不计入正式 100% 覆盖率。 |
| 七类 JSON | 每份均为 `formatVersion=1`、`contentVersion=0.1.0-demo`、`dataScope=DEMO`。有基础、普通锦囊、延时锦囊和装备样例，覆盖攻防回复、摸弃转移、普通及延时判定、纯属性与触发型装备。五项技能覆盖转化、限次、先确认再判定的概率技能、主印授予及装备技能。牌表展开为 24 张，覆盖四花色和全部 10 个牌种。独立静态检查 42 个稳定 ID、40 条跨文件引用，均可解析。四类辅印各有一条八字段修正，样例语义缺项见 `S02-02`。 |
| NonUFS 和模块边界 | `DefaultGame.ini` 在正确配置节声明 `+DirectoriesToAlwaysStageAsNonUFS=(Path="GameData")`。`Json` 仅新增于 `HeroKillTests` 的私有依赖，`HeroKillCore` 构建配置与源码相对 HEAD 无差异，仍仅依赖 `Core`。 |
| 中文注释与行数 | 实查 21 个手写源文件与脚本，注释语言符合要求。最大为 `HeroKillS02GameDataFixturesTest.cpp` 的 469 行，低于 1000/1500 行门槛。 |
| Editor 全量编译 | 隔离副本经 `BuildEditor.bat` 调用 UE 5.4.3 `Build.bat`，VS2022 14.38.33145（MSVC 14.38.33130）、Windows SDK 10.0.19041.0，13/13 个动作完成，0 错误、0 警告、0 替换字符，退出 `0`。[编译日志](../../../AutomationReports/Reviewer_S02_R1_pggagpcp/BuildEditor.log) |
| 两次原样无头测试 | 两次各发现并通过相同 3 项，`HeroKill.S01.CoreLoads`、`HeroKill.S02.DemoGameDataSchemaAndRefs`、`HeroKill.S02.ManifestAndPackagingConfig`。均记录 `TEST COMPLETE` 并退出 `0`，0 失败、0 漏跑，三份配置 SHA-256 一致。门禁漏检见 `S02-01`。[第 1 次报告](../../../AutomationReports/Reviewer_S02_R1_pggagpcp/Headless1/index.json) · [第 2 次报告](../../../AutomationReports/Reviewer_S02_R1_pggagpcp/Headless2/index.json) |
| 全量 Git 检查 | 从 HEAD 初始化临时索引和独立对象目录，确认差异恰含 6 个已修改文件、17 个未跟踪文件，共 23 个拟提交文件。两项 Git 差异检查及实际 `GitDiffCheck.bat` 均退出 `0`，真实索引 SHA-256、mtime 和 HEAD 保持一致，真实暂存区为空。[清单和退出码](../../../AutomationReports/Reviewer_S02_R1_pggagpcp/GitReviewSummary.json) |

**证据边界**　只审核并回写协作记录，负例只修改隔离副本。实际打包后的 `NonUFS` 目录属 Step 35 验收，正式内容仍待用户定稿。Step 02 仍待核销，停在 Step 02。
