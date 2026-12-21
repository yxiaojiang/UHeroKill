# Step 27 第 3 轮独立复审记录（归档副本）

> 本文件完整移自 `CRDocs/REVIEW.md` 第 3 轮段落，仅将相对路径调整为归档目录层级，正文结论、问题 ID 与证据保持原貌。

## Step 27 第 3 轮独立复审（2026-12-20｜Review Tier `L2`｜`REJECTED`）

**5 项 P1 仍为 OPEN（`S27-R1-01`、`02`、`03`、`05`、`06`），`S27-R1-04` 保持 RESOLVED，无 P0 或新增问题 ID。** 审核时 HEAD 为 Step 26 的 `40f2876`。本轮独立正式回归 143/143 全通过。针对上一轮整改验收边界新增的四项隔离审核探针仍触发 10 条失败断言，属于单将诊断、养成配表与事务、预固定奖励及历史数据只读等已采纳范围。[第 3 轮送审](IMPLEMENTATION.md) · [Step 27 计划](../../../.claude/Plan.md#L241) · [独立反例报告](../../../AutomationReports/Run_20261220_225942_a29bb9/index.json)

### S27-R1-01 · P1 · OPEN — 数值参数消费诊断已修复，跨作用域绑定仍误报激活

- 已通过：第 2 轮 `ReviewNotConsumed` 反例转为正式 S27，预览和实际开局均报告一条 `Inactive: UnsupportedNumericParam`。正式五星十级开局、禁装主印、跨星同种及演示孤儿回归均通过。
- **独立反例**：`HeroKill.ReviewS27R3.Binding` 复用同一已启用技能/印定义和双将夹具，将辅印修正设为 Global、Probability，目标为 `SKILL_MAIN_B`（静态定义存在，但双方均未装备提供该技能的主印）。二星一等级英雄实际开局成功，对局绑定诊断 1 条，Data 单将预览 0 条（1 条失败断言）。[预览跨作用域分支](../../../Source/HeroKillCore/Private/Seals/HeroKillSingleHeroLoadout.cpp#L85) 遍历全局静态定义并把命中计作 Active，而 [实际绑定](../../../Source/HeroKillCore/Private/Seals/HeroKillSealBinding.cpp#L22) 还核验已注册且有效的来源锚点和主槽。Target 同样走该预览分支，未考虑目标上下文。
- **整改验收**：保持共用数值参数消费规则，对缺少实际来源的 Target/Global 提供准确的上下文依赖诊断及结论，不能把全局定义命中等同实际激活。补真实的四入口同夹具正反例（含 Data 持久化写入）以及独立辅印无主印时实际触发并应用正式阈值的证据。当前 L10 用例只断言开局成功及公式静态边界，并未验证效果消费。[现有正式用例](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L240)

### S27-R1-02 · P1 · OPEN — 升星配方完整性与已定元神成本仍可绕过

- 已修复重复材料 ID、同阵营多材料绑定、重复配方、空商店/奖励表、奖励范围重叠等分支。第 3 轮正式重复材料负例本身同时缺完整材料、升级、拆印、商店和奖励表，单独通过不能证明重复材料校验。
- **独立反例**：`HeroKill.ReviewS27R3.Config` 构造合法九材料、两套各 49 项升级费、五档拆印费、十二条阵营×星级配方、与真实定义匹配的三星主印商品、合法奖励档位，成功加载。在此基础上仅删除民阵营 4→5 星配方，加载仍成功，原十二条被替换成十一条（2 条失败断言）；仅把君 1→2 星的 `requiredHeroShards` 从 20 改为 1，仍成功加载（1 条失败断言）。[显式成本只检查正数](../../../Source/HeroKillData/Private/StaticData/HeroKillProgressionJson.cpp#L291) · [配方只检查重复未检查完整](../../../Source/HeroKillData/Private/StaticData/HeroKillProgressionJson.cpp#L355) · [B440 已定元神梯度](../../../.claude/contexts/requirements-2026-12-18.md#L415)。兼容单材料字段分支也没有校验材料阵营，空阵营仍可作为通配配方。
- **整改验收**：按首版已定 20/50/120/250 元神和完整阵营×星级配方核验，所有兼容输入路径使用同一材料归属与合法引用规则。将有效完整 JSON 与单变量缺配方、错元神、重复/错阵营材料、坏掉印候选等回归纳入正式测试，逐项断言旧配置完整。最终正式材料数量仍按后续内容冻结计划验收。

### S27-R1-03 · P1 · OPEN — 合计材料与未知印已加固，真实英雄阵营未接入升星

- 已通过：正式回归确认重复材料合计不足拒升星、星级和材料不变，绑定有效快照时拒发未知印，原元神不足、正常扣元神、拆印费用缺失及一印禁多装回归继续通过。
- **独立反例**：`HeroKill.ReviewS27R3.Economy` 绑定真实静态快照（`HERO_S27_A` 为君），创建一星且持有 20 元神的该英雄，背包只发放臣阵营 1 阶材料 2 个。通过公开 `UpgradeHeroStar(HERO_S27_A, 臣)` 实际升至二星且元神从 20 清零（3 条失败断言）。[升星入口](../../../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp#L460) 仍只校验调用方的合法阵营文本，未读取绑定的英雄定义。
- 静态复核：[发印](../../../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp#L170) 无快照时仅以可直接构造的商店配置代替真实定义；快照分支未拒禁用定义。[辅印升级](../../../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp#L570) 及 [装备候选查询](../../../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp#L625) 仍有查询失败后继续使用默认值或不完整候选的分支。升星合计材料扣除及元神更新的 SQL 执行成功仍未核对实际影响行数。
- **整改验收**：真实英雄静态阵营为权威来源，错误/缺失归属拒绝且金币、元神、全部材料、星级零变更。确保所有发印/购买使用已校验的真实定义或明确验证过的隔离配表，查询或更新失败原子退出。补余额不足、扣费后替换写入失败回滚、辅印 34→35/35→36 与装配等级上限、四五星直购、B30 免费降级卸超等级辅印、确认重置及重启回读。[现有经济回归](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L469) 中四星辅印商品仍指向一星静态定义且未调用该商品购买，确认重置只测试未确认拒绝。

### S27-R1-04 · P1 · RESOLVED — 模拟局真人存档与局号隔离

- 模拟局仍在真实写事务前直接返回隔离结果，本轮正式 S27 同局号模拟/真人结算及三种零奖局回归通过。前轮独立主备字节验证结论保留。[隔离入口](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp#L238)

### S27-R1-05 · P1 · OPEN — 预固定掉印仍无法从 JSON 配置生成，奖励元神英雄未验证

- 已通过：正式未知印掉落拒绝、事务失败输出清空、同 ID 重试/重复结算、败局及两类平局零货币变动。上一轮独立备份失败重试通过结论仍有效。
- **独立反例一**：`HeroKill.ReviewS27R3.Config` 在上述完整有效 JSON 奖励档位中给出唯一合法候选 `candidateDropSealIds=[MSEAL_B]`，成功加载并调用 `ComputeDeterministicBattleReward(2,3,0,...)`，得到 0 枚掉印（1 条失败断言）。[奖励配置加载](../../../Source/HeroKillData/Private/StaticData/HeroKillProgressionJson.cpp#L493) 到加入档位为止从未解析/校验新字段，生成器仅在内存 `CandidateDropSealIds` 非空时挑选且遇未知商品静默不掉。[生成入口](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp#L505) 正式测试仍手动追加两枚掉印，确定性测试仅比较两个默认空数组数量。
- **独立反例二**：`HeroKill.ReviewS27R3.Economy` 在绑定真实静态快照的真人胜利请求中，赢家座位 0、双方为有效英雄，指定 5 元神奖励给 `UNKNOWN_HERO`。实际结算成功（1 条失败断言）。[奖励校验](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp#L205) 仅拒空 ID，[元神写入](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp#L408) 允许直接创建未知英雄档案。赢家与奖励英雄、正式真人胜利身份仍未关联验证。
- **整改验收**：加载、校验候选及奖励配置，生成完整合法预固定包，明确无掉印档位的语义；配置有合法单候选时必须产生相应实例，重复生成结果逐字段一致、失败重试复用原包不重抽。验证真实英雄、赢家、局型以及元神对应关系。正式结算故障用例应真实填充参与者/行动/统计并对四表、钱包、元神、材料、印实例全量核对，补主库提交但备份失败重试，保留三类零奖与模拟隔离。[当前测试](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L570)

### S27-R1-06 · P1 · OPEN — 遗留只读保护可经公开设置入口解除，纯 V1 回归仍缺项

- 已通过：正式纯 V1 双方案迁移、仅剩纯 V1 快照恢复、迁移触发器故障、V3 主备字节及直接拒删历史方案均通过。
- **独立反例**：`HeroKill.ReviewS27R3.Legacy` 以真实纯 V1 双方案库迁移，直接 `DeleteLoadout(1)` 正确拒绝。通过同一服务公开 `SaveSetting("LegacyV1ReadOnly","0")` 后再删方案 1，实际成功（1 条失败断言）。[迁移标记](../../../Source/HeroKillData/Private/Storage/HeroKillStorageProgression.cpp#L157) 放在普通可写 GameSettings；[设置写入](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L550) 不保护内部标记，[删除门禁](../../../Source/HeroKillData/Private/Storage/HeroKillStorageLoadouts.cpp#L265) 只检查该值。正常公开 API 顺序即可解除保护。
- [S26 边界测试](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L478) 的 478、573、815 三处仍在 V2 库删除版本记录构造 v0，保留 V2 结构；[S27 纯 V1 正式测试](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L323) 只查 user_version 及一张新表，迁移失败后只查 MAX(Version)。尚未达到上轮要求的双元数据、完整十旧表/无 V2 列、历史配装及牌组回读、失败后内容完整的证据。
- **整改验收**：保护迁移只读状态不被普通设置覆写，明确正式遗留历史数据与新建演示库的边界，实测原方案拒覆盖/删除及旧自定义牌组回读。统一纯 V1 十表夹具构造 v0/v1，逐项断言源库和迁移失败后两处版本、表列、历史设置/方案/牌组等原始内容；保持全部 S26 和两路 V3 主备原字节保护。

### 独立复核五项硬门禁及证据边界

| 门禁 | 独立结果 |
| --- | --- |
| 中文注释 | 复核本次 31 个改动及新增 Source 手写文件，中文正文注释及核心职责/事务边界说明保留。 |
| 行数 | Source/Tools 跟踪及未忽略手写源码 169 个，最长 992 行（S19A）；S26 边界测试 946 行、存储恢复 943 行、养成服务 833 行，达到 1000/1500 行均为 0。 |
| UE 5.4.3 | `Tools/Scripts/BuildEditor.bat` 退出 0；新增临时探针编译并链接 6/6 动作退出 0；移除后使用实际 `Build.bat HeroKillEditor Win64 Development -NoUBTMakefiles` 编译与重链 5/5 动作退出 0，均无编译警告。引擎 `D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，MSVC 14.38.33145、Windows SDK 10.0.19041.0。 |
| 全量无头 | 初次及移除探针后两次独立 `Tools/Scripts/RunHeadlessTests.bat` 均 **143/143**，进程退出 0、0 警告、失败、漏跑、进行中，含 10 项 S26、3 项 S27 与 S19B Fuzz。与第 2 轮独立及第 3 轮送审用例逐名一致。[首次报告](../../../AutomationReports/Run_20261220_225725_c70855/index.json) · [最终报告](../../../AutomationReports/Run_20261220_230029_2459e8/index.json) |
| Git | 工作区及暂存区 `git diff --check`、`git diff --cached --check` 退出 0；新增未跟踪源码无尾随空白，未发现构建脏产物。原有 LF/CRLF 提示及范围外未跟踪 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md` 保留。 |

独立临时探针 `HeroKill.ReviewS27R3.*` 共 4 项，0 通过、4 失败、10 条失败断言、零警告，Editor 退出 255。[探针报告](../../../AutomationReports/Run_20261220_225942_a29bb9/index.json) 临时源码已移除，重新编译后正式集合无探针。验证限 Windows Editor 无头与 Saved/TempS27Tests 隔离库，运行前后真实 `%LOCALAPPDATA%/HeroKill` 不存在。代码证据与实测反例分别列示，未实测的补充验收仍待完成。未修改业务源码，未提交验收，不进入 Step 28。当前无活动延期项，最近三轮均保留在活动区，第 4 轮前先归档第 1 轮。

### 给执行者的下一份提示词

> 读取 CRDocs，按第 3 轮 L2 REVIEW.md 仅整改 Step 27 仍 OPEN 的 `S27-R1-01`、`02`、`03`、`05`、`06`，保留 `04` 模拟隔离。先按归档规则完整归档第 1 轮，再修正跨作用域实际绑定、完整配方及元神成本、英雄真实阵营、JSON 预固定掉印与赢家/元神英雄校验、迁移只读保护；将本轮十条独立失败断言及缺失的前轮验收证据纳入正式回归，保证既有 S01～S26、S19B Fuzz 及已修复路径。复跑五项硬门禁，更新 IMPLEMENTATION.md 与 STATUS.md 为 READY_FOR_REVIEW，交第 4 轮独立 L2 复审后停下，不进入 Step 28。
