# Step 27 第 1 轮独立复审记录（归档副本）

> 本文件完整移自 `CRDocs/REVIEW.md` 第 1 轮段落，仅将相对路径调整为归档目录层级，正文结论、问题 ID 与证据保持原貌。

## Step 27 第 1 轮独立复审（2026-12-20｜Review Tier `L2`｜`REJECTED`）

**6 项 P1／OPEN，无 P0。** 业务基线及审核时 HEAD 为 `40f2876`。送审的 143 项全量回归独立复跑通过；附加的 5 项隔离审核探针发现 10 条业务保护断言失败。纯 V1 快照恢复与迁移失败回滚探针通过。本轮阻断项均属于已采纳 Step 27 的规则、持久化或明确回归验收范围。[Step 27 计划](../../../.claude/Plan.md#L241) · [HK-CORE-004 定稿](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L98) · [第 1 轮送审](IMPLEMENTATION.md) · [独立反例报告](../../../AutomationReports/Run_20261220_222707_2fa6e5/index.json)

### S27-R1-01 · P1 · OPEN — 单将正式预检与实际开局、绑定结论未统一

- `FHeroKillSingleHeroLoadoutValidator::Validate` 已被 Data 写入及 AI 校验复用，但 `FHeroKillBattle::TryStart` 的请求没有正式／演示模式和实际星级／等级，仍经旧 `TrySetSealSlot` 读取静态英雄槽位和旧品质等级表。正式辅印公式仅在独立静态函数与测试中调用，生产开局和辅印修正收集仍取旧等级表。[开局入口](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L105) · [旧装配校验](../../../Source/HeroKillCore/Private/Seals/HeroKillSealLoadout.cpp#L31) · [修正收集](../../../Source/HeroKillCore/Private/Seals/HeroKillSealBinding.cpp#L93)
- 独立 `HeroKill.ReviewS27.Loadout` 用送审合法单将夹具、最小合法牌表，先证实空配装可开局。五星十级英雄装一枚十级辅印，正式 AI 预检返回合法，实际 `TryStart` 报“等级 10 不在合法范围 1..3 内”。跨入口一致性失败。静态审查同时确认新绑定诊断不核对 `TargetMainSlotIndex`、失效的技能定义及 `UnsupportedNumericParam`，且正式模式将 `Target/Global` 修正直接计为激活；旧运行时仍按实际技能锚点与效果参数消费判定。不能以活动计数代替生效证据。[新单将绑定](../../../Source/HeroKillCore/Private/Seals/HeroKillSingleHeroLoadout.cpp#L31) · [旧绑定诊断](../../../Source/HeroKillCore/Private/Seals/HeroKillSealBinding.cpp#L49)
- **整改验收**　以真实公开预览、开局、Data 装配写入和 AI 四入口使用同一单将规则及养成参数，补正式有效/无效配装正反例、低星槽位、高等级辅印、同种跨星及专属禁装、实际独立辅印作用与阈值回归。同步保留演示等级、同名策略、主槽绑定、孤儿及不支持参数诊断。预览失败明确返回原因，避免再建虚构对局。清理主印头文件中无实现的辅印公式声明。[公开定义](../../../Source/HeroKillCore/Public/Seals/HeroKillSealDefinition.h#L178)

### S27-R1-02 · P1 · OPEN — 经济配表不完整或非法字段可替换旧配置

- [配表解析](../../../Source/HeroKillData/Private/StaticData/HeroKillProgressionJson.cpp#L114) 仅在部分字段检查错误。材料条目对象错误直接跳过，缺失或错误的阵营/阶级未拒；升级表可为空、重复目标由 `TMap::Add` 覆盖，拆印费／升星／商品／奖励数组允许缺失或跳过非法对象。升星数量、费用、星级顺序、奖励范围及负数未被完整核验，商品 `itemType` 非 MainSeal/SupportSeal 时绕过引用检查。`ReadStrictInt64` 也未做无损整数和范围校验即转换。
- 独立 `HeroKill.ReviewS27.Config` 在已有九材料配置上加载一份仅含一种 `faction=BAD,tier=99` 材料、两张空升级表、`requiredMaterialCount=-2,goldCost=-1` 升星条目，以及 `itemType=BadType,itemId=UNKNOWN` 商品的 JSON（提供了实际主辅印定义映射）。加载返回成功，旧九种材料被覆盖为一种，触发 2 条失败断言。当前正式测试仅检验未知材料引用这一类负例。[送审用例](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L313)
- **整改验收**　沿用现有严格整数读取与整批诊断/快照切换方式，验九种材料、两套完整 2～50 级费用、完整 1～5 星拆印费、升星配方及各商品/奖励档位结构、重复键、类型、范围、负值、阵营和静态引用（含原生专属排除及商品星级与定义一致）。用有效隔离 JSON 驱动服务跑通，逐项坏表替换断言旧配置保持完整。正式全目录及最终数值仍按后续步骤冻结。

### S27-R1-03 · P1 · OPEN — 养成与库存变更绕过元神、合法性及拆印费用

- [升星事务](../../../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp#L404) 只读取调用方传入的阵营，扣一项材料和金币后升星，未读取或扣除对应英雄元神，也无多个材料的配方模型；阵营为空可选择任意匹配规则。已采纳 B23/B440 明确升星消耗对应英雄元神 20/50/120/250 及材料。[需求](../../../.claude/contexts/requirements-2026-12-18.md#L25) · [配方模型](../../../Source/HeroKillData/Public/StaticData/HeroKillProgressionConfig.h#L33)
- [印实例入库](../../../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp#L146) 未验证类别、星级、等级或合法引用，B30 直接调用；装配候选只传 `SealId/Level`，忽略库存星级与定义一致性，商品定价星级与实际定义可不一致（送审夹具四星商品指向一星定义）。普通拆印和替换在费用项缺失时跳过扣费，部分候选查询失败仍继续处理。[调试发印](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp#L125) · [装配/替换](../../../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp#L542) · [普通拆印](../../../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp#L647)
- 独立 `HeroKill.ReviewS27.Economy` 证实：拥有足够金币和材料但元神为 0 的一星英雄成功升为二星；B30 可以生成九星九十九级辅印；已成功装备三星主印后去掉该星拆印费配置，普通拆印仍返回成功。共 4 条失败断言。B30 重置仅在待审测试中验证未确认路径，降级卸超等级辅印及免费持久化的完整证据仍缺。
- **整改验收**　按英雄自身归属及配方原子检查、扣除元神与全部材料，缺一项零变更；所有发印、商店、装备、升级和调试使用统一合法输入，查询或费用缺失时明确失败。按实例真实星级计费并确保静态定义与实际配装一致。覆盖余额不足、扣费后写失败与替换回滚、辅印双货币升级和超英雄等级、B30 免费降星/降级自动卸印、合法发放元神/材料/印实例、确认重置及重启回读；UI 层批量操作留在其既定步骤，但底层原子服务需足以支撑调试契约。

### S27-R1-04 · P1 · OPEN — 模拟局写入真人库并占用真人局号

- [终局入口](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp#L175) 总是用当前 `Storage` 的主库，`bIsSimulation` 仅屏蔽奖励并作为 `BattleRecords` 字段。幂等检查按 `BattleId` 在同一表运行，模拟局、真人局没有存档隔离机制。[幂等检查](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp#L191) · [已采纳结算契约](../../../PlanDocs/HK-CORE-003/PROPOSAL.md#L52)
- 独立 `HeroKill.ReviewS27.Economy` 对同一隔离的真人档案调用 `BattleId=100,Outcome=Victory,bIsSimulation=true`，奖励确实为零，但真人战绩数由 0 增为 1。再以该 ID 提交非模拟胜利，直接命中已结算分支，真人未发奖。两条失败断言。待审用例仅查 `!bRewardsApplied`，还把模拟局记录成功作为断言，没有核对真人存档或局号隔离。[现有测试](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L416)
- **整改验收**　在服务边界确保模拟局不写入真人战绩、库存、余额和主备文件，不污染真人局号；需要模拟战绩时明确由独立隔离存储承载。验证模拟与真人相同局号互不阻断，败局及两类平局仍零奖零扣费。

### S27-R1-05 · P1 · OPEN — 终局回滚仍返回已发放的实例 ID，奖励输入边界不足

- `SettleAndRecordBattleOutcome` 在事务内直接累计 `Out.GrantedSealInstanceIds`，并在提交之前写 `bRewardsApplied`，外层返回前未按 `bPrimaryCommitted` 清理失败输出。独立 `HeroKill.ReviewS27.Settlement` 以完整四表记录和奖励请求、两个预固定掉印，使用 SQLite 触发器阻断第二个掉印插入。事务失败后战绩四表、钱包、元神、材料、印库存均正确回滚，但结果仍带一个实际不存在的发放实例 ID（预期 0，实际 1）。[输出路径](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp#L363)
- [奖励路径](../../../Source/HeroKillData/Private/Storage/HeroKillBattleSettlement.cpp#L207) 直接信任 `Outcome` 文本及请求内奖励数值与掉印字段；正负货币混合时可扣除一类余额，缺失元神英雄 ID 可留下奖励元数据却未发放，非法材料/印引用未拒。配表的 `PowerDiffRewards` 未进入预固定奖励生成链，目前只有调用方构造的奖励包和字段，没有已采纳的对局外 `Hash(BattleId, BattleSeed)` 确定性预固定入口或验收证据。[奖励模型](../../../Source/HeroKillData/Public/Storage/HeroKillProgressionService.h#L95) · [定稿](../../../PlanDocs/HK-CORE-003/PROPOSAL.md#L52)
- **已通过的子路径**　移除上述故障触发器并将最新备份设只读，真实结算的主库成功、备份失败被分别报告；解除只读后同一 ID 重试成功刷新备份且未重复发奖，四张战绩表各一条、元神 7、材料 2、掉印 2、金币只加 100。这个行为继续保留。
- **整改验收**　只有主库实际提交时才暴露对应发放结果，回滚输出清空；用合法且不可变的预固定奖励包与已验证静态配置收口奖励输入、赢家、局型和非负数校验，预计算与重试不消费局内三路随机、不重抽掉落。把末尾掉印失败、四表及所有奖励回滚、备份失败后的幂等重试、负值/非法引用与零奖局完整断言纳入 S27。

### S27-R1-06 · P1 · OPEN — 迁移及保护验收证据缺项

- V2 分版本体检与事务迁移的关键实现和纯 V1 双方案正例已通过，十六表结构、V1 旧设置/战绩保留、`QueryNextBattleId=42`、重启福利不重发与 V2 缺表拒收均通过。独立 `HeroKill.ReviewS27.Migration` 还以现有独立纯 V1 建库夹具验证两项遗漏场景：①正常迁移后删除 V2 最新备份、截断主库，仅剩真 V1 快照时成功恢复 V2，`Theme=OldV1`、两方案保留；②给纯 V1 库添加 `BEFORE INSERT` 触发器阻止登记版本 2，迁移失败后直接只读打开旧库，版本仍为 1、十张旧业务表及两方案完整。两条机制实测通过。[独立探针报告](../../../AutomationReports/Run_20261220_222707_2fa6e5/index.json)
- 送审正式 S27 迁移用例未覆盖以上两条，也未先断言源库两处版本及纯十表；S26 迁移类用例仍先用当前服务新建 V2 库再删除版本记录、设置 v0，没有换成真正的 V1 十表夹具（保留了 V2 表/列）。高版本回归已动态化且通过，启动高版本只断言版本值，在途回归校对备份字节但没有校对主库字节，尚未完整达到 Step 27 的两路 V3 主备字节不变的验收口径。[正式迁移用例](../../../Source/HeroKillTests/Private/HeroKillS27ProgressionAndMigrationTest.cpp#L247) · [S26 旧版本构造](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L466) · [启动 V3](../../../Source/HeroKillTests/Private/HeroKillS26StorageAndRecoveryTest.cpp#L294) · [在途 V3](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L140)
- 已采纳方案要求迁移后的旧配装和自定义牌组只读可追溯，现有 `SaveLoadout/DeleteLoadout` 仍可写入 V2 内 V1 遗留表，无明确的正式遗留与演示兼容边界。需在保留 S26 演示回归的前提下明确正式迁移档的历史数据读取边界及回归。[V1 写入口](../../../Source/HeroKillData/Private/Storage/HeroKillStorageLoadouts.cpp#L18) · [采纳方案](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L103)
- **整改验收**　将上述已通过的两项独立迁移探针转正，复用纯 V1 DDL 夹具构造 v0/v1（含旧表真实数据），先验两处元数据及无 V2 表/列，完整覆盖迁移失败与恢复、主备字节保护及新增养成写入口的在途 V3 拒写。保留全部 S26 混合高版本及目标体检失败保护，不以简单修改 V2 元数据充抵 V1 迁移覆盖。

### 独立证据与五项硬门禁

| 门禁 | 独立复核结果 |
| --- | --- |
| 中文注释 | 复核本次 24 个新增或改动手写源码，正文注释使用中文，核心模块、故障与事务边界均有说明。 |
| 行数 | Git 跟踪及未忽略的 Source/Tools 手写源码共 168 个，最长 992 行（S19A），存储恢复 943 行、S26 边界测试 946 行，达到 1000/1500 行均为 0。 |
| UE 5.4.3 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0（最新目标），另以实际 `Build.bat HeroKillEditor Win64 Development -NoUBTMakefiles` 编译临时探针、移除后重新编译并链接 Tests，均退出 0、零编译警告。引擎 `D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，VS 2022 MSVC 14.38.33145，SDK 10.0.19041.0。 |
| 全量无头 | 原送审及移除临时探针后两次独立 `Tools/Scripts/RunHeadlessTests.bat` 均为 **143/143**，进程与完成日志均退出 0，零警告、失败、漏跑、进行中。逐名核对 Step 26 的 140 项无缺失，仅新增三项 S27，与送审用例集合一致；含 10 项 S26 与 S19B Fuzz。[首次报告](../../../AutomationReports/Run_20261220_222245_b5d27b/index.json) · [清理探针后报告](../../../AutomationReports/Run_20261220_222848_cf2a53/index.json) |
| Git | 工作区及暂存区 `git diff --check`、`git diff --cached --check` 均退出 0；9 个未跟踪新增源码无尾随空白，Git 未跟踪清单无构建脏产物。最终状态另出现 `.claude.zip`、`Source.zip` 两个未跟踪压缩文件，均非本次审核产出，保留原文件，后续提交需甄别。已有 LF/CRLF 转换提示。 |

上述全量通过反映既有正式用例本身通过。独立附加 `HeroKill.ReviewS27.*` 共 5 项，1 通过、4 失败、10 条失败断言，进程退出 255、0 警告；[第一次 3 项探针](../../../AutomationReports/Run_20261220_222525_58ea0f/index.json) 及[完整 5 项探针](../../../AutomationReports/Run_20261220_222707_2fa6e5/index.json) 证据均保留，临时测试源码已移除。按 L2 验收尺度，核心负例未闭合，不能批准 Step 27。

验证仅限本机 Windows Editor 无头，测试与探针使用 Saved 隔离目录、实际 SQLite 事务及触发器/文件只读故障，运行前后真实 `%LOCALAPPDATA%/HeroKill` 均不存在。本轮未修改业务代码、不提交验收，不进入 Step 28。后续多人/正式内容/UI 与独立发布包按计划实施。

### 给执行者的下一份提示词

> 读取 CRDocs，按第 1 轮 L2 REVIEW.md 仅整改 Step 27 的 `S27-R1-01`～`S27-R1-06`。先收口正式／演示单将四入口一致性与实际辅印绑定，再补严格经济配表、元神与多材料升星、库存/拆印/调试合法性；落实模拟局真人存档隔离、终局提交结果与预固定奖励包、真实纯 V1 迁移回归及 V3 主备字节保护。将独立反例和已通过的补充探针转为正式 S27 回归，保留全部 S26 与 S19B Fuzz，用 Saved 隔离目录复跑五项硬门禁，更新 IMPLEMENTATION.md 和 STATUS.md 为 READY_FOR_REVIEW，交第 2 轮独立 L2 复审后停下，不进入 Step 28。
