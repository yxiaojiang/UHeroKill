# Step 27 第 2 轮独立复审记录（归档副本）

> 本文件完整移自 `CRDocs/REVIEW.md` 第 2 轮段落，仅将相对路径调整为归档目录层级，正文结论、问题 ID 与证据保持原貌。

## Step 27 第 2 轮独立复审（2026-12-20｜Review Tier `L2`｜`REJECTED`）

**5 项 P1 仍为 OPEN（`S27-R1-01`、`02`、`03`、`05`、`06`），`S27-R1-04` 已 RESOLVED，无 P0 或新增问题 ID。** 基线与审核时 HEAD 为 `40f2876`。整改已有实质进展，全部 143 项正式用例在最终独立复跑通过，但四项附加审核探针触发 8 条失败断言。剩余问题仍属第 1 轮已明确的 L2 规则及回归范围。[第 2 轮送审](IMPLEMENTATION.md) · [Step 27 计划](../../../.claude/Plan.md#L241) · [独立探针报告](../../../AutomationReports/Run_20261220_224429_f952bb/index.json)

### S27-R1-01 · P1 · OPEN — 正式开局已修复，绑定诊断仍不一致

- 已通过：真实正式开局接收英雄星级／等级并复用统一校验，五星十级英雄装十级辅印的上轮反例已转正且通过；禁原生专属、跨星同种与旧演示孤儿回归通过。实际辅印修正收集已接入正式星级×等级公式。[正式开局](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L105) · [正式概率](../../../Source/HeroKillCore/Private/Seals/HeroKillSealBinding.cpp#L103) · [正式回归](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L240)
- **残项已复现**：`HeroKill.ReviewS27R2.Binding` 在相同的演示单将/开局快照中，将一枚合法辅印改为 Owner 作用域并绑定已启用的自带技能 `SKILL_INNATE_A`，使用 `NumericParam` 修正 `ReviewNotConsumed`。实际对局开局成功，`GetSealBindingDiagnostics(0)` 返回一条 `Inactive: UnsupportedNumericParam`；Data 单将预览诊断为 0 条，失败 1 条断言。新求值只判断技能 ID/标签存在后即计为激活，未复用实际效果处理器的数值参数消费判定。[单将诊断](../../../Source/HeroKillCore/Private/Seals/HeroKillSingleHeroLoadout.cpp#L118) · [实际诊断](../../../Source/HeroKillCore/Private/Seals/HeroKillSealBinding.cpp#L49)
- **整改验收**：仅在实际可消费条件一致时给出生效结论，保留 `UnsupportedNumericParam` 及主槽/技能启用/孤儿诊断；Target/Global 需体现目标与实际锚定条件，不能仅凭静态定义存在宣称实际触发。补上轮要求的真实 Data 写入、AI、预览、开局四入口及实际无主印辅印的概率修正证据，保留本轮已通过的正式高等级与演示回归。

### S27-R1-02 · P1 · OPEN — 严格配表仍放行重复升星材料

- 已通过：第 1 轮只有一种非法材料、空升级表、负升星费用、非法商品类型的组合负例现被拒载，旧九材料配置保留。独立探针另构造九种材料、两套完整 2～50 级费用、五档拆印费、十二档升星规则、合法商品及奖励档位的有效 JSON，加载成功并真实驱动商店购买成功。
- **残项已复现**：在上述完整 JSON 中仅将君阵营 1→2 星的 `requiredMaterials` 改成同一 `M01` 两条、各需 4 个，加载仍返回成功，随后触发 `S27-R1-03` 的不足材料升星反例。[材料配方解析](../../../Source/HeroKillData/Private/StaticData/HeroKillProgressionJson.cpp#L304) 无重复/合计校验。另经代码核对，升星规则仍未检查完整且唯一的阵营×星级配方、显式 `requiredHeroShards=0` 可通过、阵营与材料归属未核对；空商店/奖励数组及重复、重叠奖励档位仍可被接受，`MinP/MaxP` 未在转为 int32 前核验范围。[配置入口](../../../Source/HeroKillData/Private/StaticData/HeroKillProgressionJson.cpp#L274) · [奖励档位](../../../Source/HeroKillData/Private/StaticData/HeroKillProgressionJson.cpp#L426)
- **整改验收**：同种材料必须拒绝重复或先合并且校验总量，与服务扣除口径一致；保留完整配方、已确定元神数、阵营与引用一致、有效奖励范围/必需配置、无重复的校验。将独立完整 JSON 正例及重复材料、错误元神数、缺配方等单变量负例转正，确认坏表全部保持旧配置。正式商品目录和最终材料数量仍按后续步骤验收。

### S27-R1-03 · P1 · OPEN — 升星材料合计不足仍成功，非法库存引用未收口

- 已通过：零元神升星拒绝、120 元神扣至零、9 星 99 级辅印拒发、缺拆印费拒拆及正常 3 星扣费均通过；装备新实例已增加库存星级与定义一致校验。[本轮正式测试](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L463)
- **残项已复现**：独立 `HeroKill.ReviewS27R2.ConfigEconomy` 使用 `S27-R1-02` 中加载成功的重复材料配方，初始化一星英雄（20 元神）、仅 4 个 `M01`（配方合计要求 8），调用实际 `UpgradeHeroStar` 成功，英雄升至二星、材料变为 0。原应失败、星级维持 1、材料保持 4，三条断言失败。原因是预检逐条对相同库存各比较一次，扣除第二条时 `Quantity >= $c` 不再成立，SQLite 零行更新却被当作成功。[预检与扣材](../../../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp#L439)
- 同一探针以合法 1 星 1 级调用 `DebugGrantSeal(UNKNOWN_SEAL, Support, 1, 1)`，实际成功入库（1 条失败断言）。[共用发印](../../../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp#L146) 只验星级/等级与非空 ID，未核验真实印定义或类别枚举；`UpgradeHeroStar` 依旧直接信任调用方提供的合法阵营，未核验英雄自身阵营。[升星选方](../../../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp#L409) 此外装备和辅印升级的若干查询仍忽略准备/执行失败，可能继续使用空候选或默认等级。
- **整改验收**：配方合计不足时元神、金币、全部材料与星级均零变更；核验实际更新行数和查询错误，使用英雄自身静态归属。发印/购买/装配/调试共享已验证真实静态定义及合法星级类别，阻断未知 ID 和非法枚举。保留本轮通过项，补原要求的余额不足、替换扣费后写入失败回滚、辅印升级和 B30 真实降级/确认重置及重启回读等正式证据。

### S27-R1-04 · P1 · RESOLVED — 模拟局真人存档与局号隔离

- 模拟局现在在进入真实写事务前直接返回隔离结果，`bPrimaryCommitted=false`，无发奖、无真实战绩写入。[隔离入口](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp#L239)
- 正式 S27 同局号测试通过。独立 `HeroKill.ReviewS27R2.Settlement` 额外保存真人主备原始字节，调用模拟胜利后逐字节一致；以同一 ID 提交真人胜利则正常发奖。随后 Defeat、DrawExhausted、DrawRoundLimit 均成功记录且零奖零扣费，钱包金币仅收到真人胜利的 20。该探针最终唯一失败断言属于 `S27-R1-05` 的未知掉印引用。模拟局问题核销，零奖及字节验证作为现有契约继续保留。

### S27-R1-05 · P1 · OPEN — 回滚输出已修复，预固定掉印与引用校验未完成

- 已通过：第二枚掉印受 SQLite 触发器阻断时回滚结果清空实例 ID、`bRewardsApplied=false`，负奖励拒收及重复结算幂等回归通过。[提交后输出](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp#L449) 独立复验主库提交、备份只读发布失败、解锁后同 ID 重试成功刷新备份且没有重复增币；三种非胜利结算同样零奖零扣费。
- **残项已复现**：`HeroKill.ReviewS27R2.Settlement` 在后续真实胜利请求中加入 `UNKNOWN_SEAL`、Support、1 星 1 级掉印，实际结算成功，1 条失败断言。前置校验及公共发印只核对非空和数值范围，不校验已注册定义、类别及星级一致性。[掉印入参校验](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp#L226) 此外 `ComputeDeterministicBattleReward` 以 Hash 派生的结果仅附加 0～9 金币，配置档位无掉印规则，它未生成或固定 `DroppedSeals`；送审测试仍手工附加掉印。赢家和元神英雄对应关系也未被验证。[确定性奖励](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp#L465) · [现有测试](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L514)
- **整改验收**：真实奖励请求必须验证适用的静态印、元神英雄、赢家及局型。按隔离配表和对局外确定性种子一次性生成合法完整奖励包，包括掉印结果（可明确无掉印），重试不重抽；补同种子等包、失败重试全量回滚、备份失败重试及两类平局/败局零奖正式回归。本轮 S27 结算测试虽验证失败输出，却未填充参与者/行动/统计三组数据及全部余额/元神/材料/库存前后值，上一轮正式三种零奖局断言也被移除，须恢复这些覆盖。

### S27-R1-06 · P1 · OPEN — 迁移与 V3 保护正例已补，遗留方案仍可删除及纯 V1 夹具未全量替换

- 已通过：实际正式 S27 迁移用例新增纯 V1 恢复升 V2、触发器阻断迁移后原 V1 可读、两路 V3 拒写及主备字节对比（含养成入口），正式用例复跑通过。[迁移测试](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L294)
- **残项已复现**：`HeroKill.ReviewS27R2.Legacy` 由真正的 V1 双方案夹具迁移至 V2，再调用当前公开 `DeleteLoadout(1)`，实际返回成功，旧方案数由 2 降为 1（2 条失败断言）。原采纳方案的 V1 遗留只读追溯边界仍没有实现。[V1 遗留写入口](../../../Source/HeroKillData/Private/Storage/HeroKillStorageLoadouts.cpp#L247) · [采纳方案](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L103)
- S26 的三处旧版本构造仍各自将当前 V2 库清空 `SchemaVersions`、设置 `user_version=0`，保留 V2 表/列（[迁移快照](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L478)、[混合版本](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L573)、[最新备份占用](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L815)）；S27 新迁移失败测试只复核 MAX 版本，尚未对旧设置、两方案、真实十表及两处版本逐项断言。
- **整改验收**：明确正式迁移历史方案只读与演示兼容写入口的边界，保护历史方案及自定义牌组，并实测读回与拒绝改删。复用纯 V1 十表夹具统一 v0/v1 源库构造，验证源库两处版本、十旧表且无 V2 新表/列，失败后均保持旧内容，保留所有已通过的 V3 主备字节与 S26 备份保护回归。

### 独立复跑五项硬门禁及证据边界

| 门禁 | 独立结果 |
| --- | --- |
| 中文注释 | 复核本轮实际改动及新增的 28 个 Source 手写源码，正文注释均使用中文，保留模块职责与生命周期说明。 |
| 行数 | Git 跟踪及未忽略的 Source/Tools 手写文件共 169 个，最长 992 行（S19A），存储恢复 943 行、S26 边界测试 946 行；达到 1000/1500 行均为 0。 |
| UE 5.4.3 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0，最新目标；使用实际 `Build.bat HeroKillEditor Win64 Development -NoUBTMakefiles` 编译探针及移除探针后重编译/链接均退出 0，无编译警告。UE 5.4.3 `D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，MSVC 14.38.33145，SDK 10.0.19041.0。 |
| 正式全量无头 | 首次 142/143，3 项 S27 全通过；唯一失败为既有 `HeroKill.S19B.Tools.BuildPanelLocalHostGuard` 的 Windows 10053 连接中止，退出 255。[首次报告](../../../AutomationReports/Run_20261220_224136_0d54c1/index.json) 移除临时探针、重链后原样复跑 **143/143**，进程及完成日志退出 0，0 警告、失败、漏跑、进行中；逐名比对第 1 轮独立报告及第 2 轮送审集合完全一致，含 10 项 S26、3 项 S27 和 S19B Fuzz。[最终独立报告](../../../AutomationReports/Run_20261220_224536_02c0dd/index.json) |
| Git | 工作区和暂存区 `git diff --check`、`git diff --cached --check` 均退出 0，新增未跟踪源码无尾随空白，未发现构建脏产物。当前外部未跟踪项 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md` 已保留，属于本次复审范围外文件；现有 LF/CRLF 提示。 |

四个临时 `HeroKill.ReviewS27R2.*` 用例均出现失败，计 8 条失败断言、零警告，退出 255。[完整反例报告](../../../AutomationReports/Run_20261220_224429_f952bb/index.json) 临时审核源码已移除、最终正式测试集合无探针。测试与探针均限于 Windows Editor 无头、Saved 隔离目录，真实 `%LOCALAPPDATA%/HeroKill` 运行前后不存在。未修改业务代码，未提交 Step 27，不进入 Step 28。

### 给执行者的下一份提示词

> 读取 CRDocs，按第 2 轮 L2 REVIEW.md 仅整改 Step 27 仍 OPEN 的 `S27-R1-01`、`02`、`03`、`05`、`06`，保留 `04` 已核销的真人存档隔离。优先修复绑定诊断、完整配表与重复材料合计、真实静态印引用及养成原子扣除、预固定掉印与结算证据、正式迁移遗留只读与纯 V1 夹具。将第二轮八条失败断言、已独立通过的补充场景纳入正式回归并补齐前轮验收，保持原 S01～S26、S19B Fuzz 及本轮已修复路径。复跑五项门禁，更新 IMPLEMENTATION.md 和 STATUS.md 交第 3 轮 L2 独立复审后停下，不进入 Step 28。
