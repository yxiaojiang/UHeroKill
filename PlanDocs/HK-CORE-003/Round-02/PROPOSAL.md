# 方案提案（PROPOSAL）

- **Topic ID**：`HK-CORE-003`
- **话题名称**：基于 A～E 全组定稿需求的架构升级与 Step 26～39 开发计划重排（106 张固定牌库、39 英雄/55 主印/11 辅印、养成商店经济与 2～7 人战术对战）
- **Round**：第 2 轮
- **Review Tier**：`L2`（中等级）
- **提案方**：Antigravity
- **日期**：2026-12-20 · [第 1 轮提案快照](../Round-01/PROPOSAL.md) · [第 1 轮独立审核](../Round-01/REVIEW.md)

---

## 要决定的问题

用户已在提交 `4bb82e3`（[需求对齐纪要](../../../.claude/contexts/requirements-2026-12-18.md)）中 100% 完成 `A1～A5`、`B1～B441`、`C1～C9`、`D1～D7`、`E1～E4` 全组需求定稿。结合第 1 轮 `L2` 独立审核意见（`003-R1-01～04`），在恢复业务编码前须通过 `PlanDocs` 一次性锁定以下五项架构与排期决定：

1. **工作区挂起的 Step 26 收口与 V1→V2 分版本迁移恢复契约**：如何先外科式收口工作区挂起的 Step 26 两项恢复路径 P1（`S26-R1-02/03`），再在 Step 27 安全升级至 `SchemaVersion = 2`，同时明确 V1 旧多套配装/设置/历史战绩的数据去向、按源库版本的分版本表结构体检恢复，以及终局“战绩落库 + 胜利发奖”共用的 `BattleId` 单事务幂等边界？
2. **经济机制夹具验收与正式全目录数据验收的时序解耦**：Step 27 时尚无 39 名英雄与 55+11 宝具正式 JSON，如何划分 Step 27（隔离经济夹具验机制）与 Step 30～32（冻结全部待核主印首版星级、落盘正式数据并补跑 39 人新档与全目录商店直购联验）的职责边界？
3. **`HeroKillCore` 2～7 人双阵营升级、配装预览兼容与技能模块前置拆分**：如何在 Step 28 一次性清扫全仓 9 处双席/模 2 硬编码、解决“全场英雄禁重”对 `HeroKillLoadoutValidator` 旧双同将预览开局的冲击、保留演示夹具 `DuplicatePolicy` 兼容，并在 Step 30 装入 60 个正式技能前完成 `982/980` 行技能大文件的 SRP 拆分？
4. **106 张正式牌库、17 件装备、11 种独立辅印、39 名英雄与前置战术 AI 的分步实施**：如何在保留 `demo_*` 夹具零退化的前提下，分步落地全部正式内容、五大防崩坏特例与零作弊两档战术 AI（含无头模式下 AI 代控真人席验证“队友存活但真人阵亡即负”）？
5. **6 大主菜单界面收口与终验放行门禁**：确认裁撤「牌组编辑页」与「独立概率实验室 UI 页」（保留无头 10 万次 `5σ` 门禁），明确 `DEMO/PENDING` 条目不计入 Step 38 正式清单 100% 签收率，并完成 Win64 独立离线包全链路终验。

---

## 建议决定

### 1. 总体编号策略、已验收基线保护与正式内容核算节点（回应 `003-R1-01`）

- **冻结已验收历史编号与演示夹具**：Step 01～25（含 `19A`、`19B`，提交 `9483ed2`，130/130 通过）的勾选记录、提交历史、`CRDocs/archive/` 归档与 `Content/GameData/demo_*.json` 保持 100% 不变。
- **保留 `Step 26 ～ Step 39` 共 14 步两位数字编号与首次停点**：方案获用户 `ADOPTED` 并更新 `.claude/Plan.md` 后，首轮仅执行 **`Step 26` 第 4 轮整改**（写第 4 轮记录前先归档 `CRDocs` 第 1 轮），通过五项门禁后停下交独立复审。
- **机制夹具验收与正式目录联验解耦（回应 `003-R1-01`）**：
  1. **Step 27 仅用隔离测试夹具验机制**：在正式英雄/宝具 JSON 尚未落盘的 Step 27，使用专用测试夹具验证 V2 建档与迁移、双货币分段升级、升星扣材、唯一实例装卸与元宝拆印回滚、商店直购、结算发奖幂等事务、B30 调试持久化及非法静态引用整批拒载；
  2. **冻结全部待核主印的首版正式星级（消除星级与商店币种缺口）**：无需等待手游实机复测，将纪要中未写死星级的 4 枚主印首版拟值明确锁定为：**时迁【轻敏】1 星、【飞贼】2 星、【神偷】3 星（`B134`）；林冲【豹头】4 星（`B148`）**；小乔【天香】5 星（`B202`）及西施【魅惑】4 星/【沉鱼】3 星、陈圆圆【红颜】3 星/【楚楚】3 星、武松【醉酒】4 星、关羽【单骑】1 星/【补刀】4 星等纪要“暂定”星级，均在 Step 31～32 正式 JSON 中作为首版生效星级冻结落盘（1～3 星进金币商店池，4～5 星进元宝商店池）；
  3. **Step 30～32 随内容登记稳定 ID 并在 Step 32 补跑正式全目录联验**：Step 30（11 辅印）、Step 31（前 20 英雄 + 30 主印）、Step 32（后 19 英雄 + 25 主印）逐批落盘正式 JSON 并登记四类清单稳定 ID；在 **Step 32** 正式数据落齐当步，立即补跑正式 `Content/GameData/` 新档与商店全目录联验——断言真实新档拥有全部 **39 名正式英雄（1 星 1 级空配装）**、商店可直购并持久化回读全部 **55 种开放主印 + 11 种辅印各 1～5 星 1 级（共 55 档辅印商品）**，且 **5 例原生专属技能（门神、谪仙、鸩杀、变法、诀别）严格不出现在主印定义与商店目录中**；
  4. **严格核算门禁**：四类清单中状态为 `DEMO` 或 `PENDING` 的条目一律不计入 Step 38 的 `100%` 正式放行覆盖率。

### 2. 存储收口、V1→V2 分版本迁移恢复与统一结算发奖幂等事务（回应 `003-R1-02`、`003-R1-04`）

1. **Step 26（仅外科式收口挂起的两项恢复路径 P1）**：
   - 不混入 V2 改表；仅修复 `S26-R1-02`（重置归档后新库事务失败时回滚恢复原主库、备份与待恢复标记）与 `S26-R1-03`（支持已校验低版本迁移前快照作为唯一恢复源恢复、迁移并完整回读，保留高版本拒写），补两条回归并通过第 4 轮 `L2` 复审提交。
2. **Step 27 V1 存量数据去向、分版本表校验与 S26 版本断言适配（回应 `003-R1-02`）**：
   - **V2 表结构与独立编译单元**：在新建 `HeroKillStorageProgression.cpp` 与 `HeroKillProgressionService.cpp`（不膨胀 842 行的 `HeroKillStorageService.cpp` 与 821 行的 `HeroKillStorageRecovery.cpp`）中将 `SupportedSchemaVersion` 升至 `2`，新增/扩展：`PlayerProfiles`（增补 `Gold`、`Ingot`、`StarterGrantApplied INTEGER NOT NULL DEFAULT 0`）、`HeroRoster`（`HeroId` 主键、`Star 1..5`、`Level 1..50`、`SoulCount`）、`MaterialInventory`（`MaterialId` 主键、`Count`）、`SealInventory`（`SealInstanceId` 主键、`SealId`、`Category`、`Star 1..5`、`Level 1..50`）、`HeroEquippedSeals`（`(HeroId, SlotCategory, CategorySlotIndex)` 主键 + **`SealInstanceId UNIQUE` 唯一归属约束**）、`RoomPresets`、`BattleParticipants`（`(BattleId, Seat)` 主键），并为 `BattleRecords` `ALTER TABLE` 增补带默认值的多人与奖励摘要列（`ParticipantCount DEFAULT 2`、`WinningTeam DEFAULT ''`、`RewardSettled DEFAULT 0`、`RewardSummaryJson DEFAULT '{}'`）。
   - **V1 旧数据迁移策略（只读保留、零臆造发印、福利单次幂等）**：
     1. **保留 V1 旧表不删除**：迁移保留 `HeroLoadouts`、`LoadoutSeals`、`CustomDecks`、`CustomDeckCards` 表结构与历史行只读可追溯（仅关闭正式业务写入口）；因旧 `LoadoutSeals` 无实例 ID 与星级且允许同将多套方案，**迁移绝不凭空生成 `SealInventory` 实例，也绝不任选一套旧方案塞入 `HeroEquippedSeals`**；
     2. **完整继承 `GameSettings` 与旧 `BattleRecords`**：V1 已存键值设置、`BattleRecords`、`BattleActions`、`SkillStatistics` 原样保留并可在 V2 下正常回读；
     3. **新档启动福利单次幂等**：无论全新建 V2 库还是从 V0/V1 迁移升入 V2，仅在 `PlayerProfiles.StarterGrantApplied == 0` 的同一建库/迁移写事务内按当前静态规则表初始化已启用英雄名册、发放启动货币/默认体验印并置 `StarterGrantApplied = 1`；后续重启或重复 `OpenOrInitialize` 绝不重复赠送。
   - **按源库 `FoundSchemaVersion` 分版本体检与备份校验**：
     - 将 `HeroKillStorageRecovery.cpp:463-484` 固定检查 V1 十表的逻辑升级为分版本表校验 `GetExpectedTablesForVersion(FoundVersion)`：① `FoundVersion > SupportedSchemaVersion (2)` 直接判 `HigherVersion` 拒写；② `FoundVersion <= 1`（含 Step 26 的十表 `v0` 升级夹具、真实 `v1` 主库与 `v1` 迁移前备份快照）校验 **V1 十表齐全**，通过即判 `NeedsUpgrade`（确保仅剩 `v1` 迁移前快照时可通过恢复校验并自动迁移至 `v2`）；③ `FoundVersion == 2` 校验 **V2 全量必需表齐全**（含保留的 V1 十表与全部 V2 新表），缺任意一张 V2 表即判 `ConfirmedCorrupt` 拒收并走备份恢复。
   - **S26 既有版本断言平滑动态化**：保留 `HeroKillS26*` 原测试名称、旧版 `v0` 夹具与高版本保护语义，仅将 `HeroKillS26StorageAndRecoveryTest.cpp:97` 与 `HeroKillS26StorageEdgeAndFaultTest.cpp:156-166, 429` 中代表“当前支持版本”的硬编码 `1` 改为 `FHeroKillStorageService::SupportedSchemaVersion`，代表“未来更高版本”的硬编码 `2` 改为 `SupportedSchemaVersion + 1`。
3. **终局“战绩落库 + 胜利发奖”共用 `BattleId` 单事务幂等契约（回应 `003-R1-04`）**：
   - 在 **Step 27** 定义并实现唯一终局持久化入口 `SettleAndRecordBattleOutcome`（**Step 34/37 子系统与结算 UI 统一调用此入口，严禁拆分“先发奖、后记战绩”两笔事务**）：
     1. **单次固定掉落计算**：由对局外的确定性结算派生种子（如 `Hash(BattleId, BattleSeed)`，不触碰局内洗牌/技能/AI 三流）在入库前一次性算出固定的奖励包（金币、元宝、元神、材料与掉落宝具明细）；重试提交同一结算请求时绝不重新抽签；
     2. **单事务同生共死与 `BattleId` 幂等去重**：在同一 `BEGIN IMMEDIATE` 写事务内先按主键查询 `BattleRecords(BattleId)`——若该 `BattleId` 已存在，直接读取并返回已持久化的奖励摘要（零余额/库存变更，幂等成功）；若不存在，则在同一事务内原子写入 `BattleRecords`（含奖励摘要 JSON）、`BattleParticipants`、`BattleActions`、`SkillStatistics`，且**仅当本局为正式对局（`bIsSimulation == false`）且真人所在我方获胜**时，同步累加 `PlayerProfiles` 余额、`HeroRoster` 元神、`MaterialInventory` 材料并向 `SealInventory` 插入掉落实例——**任一语句失败则整笔事务（战绩与奖励）全量回滚**；
     3. **主库已提交与备份失败分离安全**：若主库该结算事务已提交而随后刷新 `Backups\` 失败，返回 `bPrimaryCommitted = true, bBackupSucceeded = false`；调用方或重启后再次触发该 `BattleId` 结算时，事务内命中 `BattleId` 已存在幂等分支，保证绝不发双份奖。严格执行 `D6/D7`：我方战败零奖励，`DrawExhausted` 与 `DrawRoundLimit` 两类平局零奖励零扣费，无头压测/模拟演练局（`bIsSimulation = true`）物理隔离不写玩家档案。

### 3. 配装预览双轨兼容、`HeroKillCore` 全量双席清扫与技能模块拆分（回应 `003-R1-03`）

1. **配装校验/预览重构与“演示策略 vs 正式规则”双轨兼容（Step 27～28，回应 `003-R1-03`）**：
   - **修复 `HeroKillLoadoutValidator` 双席同将预览隐患**：重构 `HeroKillLoadoutValidator.cpp:74-110`，不再将待测英雄同时赋给 `Seat0` 与 `Seat1`（避免 Step 28 开启全场英雄禁重后 `PreviewBattle.TryStart` 失败并静默返回空 `BindingDiagnostics`）；改为提取共用单角色配装绑定诊断纯函数（或为预览对局注入独立合成占位对手 `__PREVIEW_OPPONENT_HERO__`），**且任何预览初始化失败必须显式写入结构化错误码与原因，严禁静默吞错返回空诊断**。
   - **保留演示 `DuplicatePolicy` 与收紧正式配装规则并行不悖**：
     - 核心引擎继续保留 `EHeroKillSameNameConflictPolicy`（`Reject / Merge / Independent`）及旧 `EHeroKillSealQuality` 分支，确保 `HeroKillS24SealLoadoutTest` 与 `HeroKillS26LoadoutValidationAndManifestTest.cpp:265-270, 339`（演示同印双槽策略与孤儿辅印 `Inactive: TargetSkillMissing` 诊断）原样 100% 通过；
     - 核心 `TrySetSealSlot` 与 `HeroKillLoadoutValidator` 增补：① 星级槽位容量与英雄等级上限校验（高于英雄等级的辅印禁装、已装辅印禁升超英雄等级）；② `bInnateExclusive` 原生专属禁装校验；③ 主印授予技能与 `Hero.InnateSkillIds` 重名拒绝（当 `DuplicatePolicy == Reject` 时拦截，不影响无重名的演示夹具）；④ 正式 55 主印与 11 辅印在静态数据中统一采用 `DuplicatePolicy = Reject`，同种不同星辅印共用同一 `ExclusiveGroup` 禁止跨星叠装，且 11 种正式独立辅印无需装备特定主印即可直接激活生效（`B434`）。
2. **Step 28 一次性清扫全仓 9 处双席/模 2 硬编码（绝不拖延至 Step 30，回应 `003-R1-03`）**：
   - 本轮全仓核查确认，Step 28 必须在同一批次内同步将以下全部双席假设升级为动态 `SeatCount (2..7)` 逆时针环形语义（并为 `S09～S26` 提供双座位默认兼容构造）：
     1. `HeroKillBattle.h:59-66, 702` 与 `HeroKillBattle.cpp:59, 87-88, 107`：`Seat0/Seat1` 字段与 `EquippedSeals[2]` 改为动态 `Seats` 数组（校验 `2..7` 人、我/敌双阵营皆有人、正式局全场 `HeroId` 禁重、任意合法 `FirstActiveSeat`）；
     2. `HeroKillTurnFlow.cpp:107-133`：改为逆时针跳过已死亡座位切换 `ActiveSeat`，以本轮全体存活座位各走完一个正常回合（含蓄谋整回合跳过过点）计 1 次 `CompletedRounds`（默认 `MaxRounds = 100`），并按 `B132` 处理当前回合归属者中途非终局阵亡时的原座起算结清与轮转衔接；
     3. `HeroKillSkillRegistry.cpp:30, 109`：触发器逆时针座次距离从 `(Seat - ActiveSeat + 2) % 2` 升级为 `(Seat - ActiveSeat + SeatCount) % SeatCount`，延迟目标存活扫描从 `Seat < 2` 升级为 `Seat < SeatCount`；
     4. `HeroKillSealRuntime.cpp:37` 与 `HeroKillSkillEffects.cpp:287`：`COND_TARGET_LEGAL` 与 `CollectAllowedTargetSeats` 扫描范围从 `Seat < 2` 升级为 `Seat < SeatCount`；
     5. `HeroKillDamagePlay.cpp:201, 366, 388`：死亡终局检查与濒死求药游标从 `% 2` 升级为自当前回合归属者起逆时针环形求药（默认跳过敌方座位，预留吕雉【鸩杀】攻击范围内敌方濒死破例询问；严格落实 `B81` 整轮有实际回复仍 `≤ 0` 时重开新一轮求药，允许前轮放弃过的友方再次施救）；
     6. `HeroKillTrickPlay.cpp:162-164`：锦囊抵消询问从 `Step < 2` 升级为 `B105～B107` 多层逆时针完整一圈无人新增【无懈可击】方才收束；
     7. `HeroKillEventStack.cpp:318-325, 878-897` 与 `HeroKillEventTypes.h:254-257, 329-332`：预算诊断升级为动态座位快照，胜负结算升级为“**真人席阵亡立即判我方负并中止一切剩余效果（含诀别等死亡专属移牌，B83/C6）**”与“任一阵营全灭判另一方胜”（双座位无阵营演示模式下兼容映射原 `Seat0Win/Seat1Win/TieDeath`）；
     8. 同步在 Step 28 落实**存活环形最短路径基础距离**、**修订版 B76（攻击/多目标发起者中途阵亡立即终止后续未结算目标，预留单技能豁免标志供荆轲 1 血绝击使用）**、伤害/体力流失/支付体力三态分离、跨回合“直到指定角色下回合开始”过点到期时钟及 `B65/B71` 取消询问边界。
3. **Step 30 技能模块前置 SRP 拆分与 Step 33～39 AI/UI/终验路线**：
   - **Step 30** 先将 `HeroKillSkillRegistry.cpp`（982 行）与 `HeroKillSkillExecutor.cpp`（980 行）按注册限次、转化与花色光环、攻防命中与目标转移、主动交互技、受伤濒死与摸弃联动拆分为 5 组高内聚编译单元（内部设计余量目标 `< 800` 行，严守工程 `1000` 行预警 / `1500` 行硬上限门禁），再落地 11 种正式独立辅印；
   - **Step 33** 落地零作弊简单/标准两档认阵营启发式 AI，并在无头测试中支持**由 AI 代控真人标记席（`bIsHuman = true`）**，以便在 Step 33 与 Step 38 千局压测中自动化验证“友方队友仍存活但真人席阵亡时立即判我方失败终局”（`C6`）；
   - **Step 34～37** 落地 `UHeroKillSessionSubsystem`、6 大主菜单页面与 2～7 人环形牌桌（Step 37 直接复用 Step 27 的 `SettleAndRecordBattleOutcome` 唯一幂等事务入口完成终局战绩与发奖落库）；**Step 38～39** 完成千局压测、四类正式清单 100% 签收与 Win64 独立离线包终验。

---

## 证据

1. **Git、引擎环境与测试报告基线事实**：
   - `HEAD` 为 `4bb82e3`，最近已验收代码基线为 Step 25 提交 `9483ed2`（130/130 通过）。本机注册表 GUID `{EE0914CA-4ABD-7312-EF97-09983D199F71}` 解析至源码版 UE 5.4.3（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，含 `Build.bat`、`UnrealEditor-Cmd.exe` 与 `Engine/Extras/Redist/en-us/UEPrereqSetup_x64.exe`）。
   - 工作区未提交的 Step 26 现有报告 `AutomationReports/Run_20261217_141231_5020b9/index.json` 为 138/138 全过，隔离探针 `Run_20261217_141150_baf1b7/index.json` 复现 `S26-R1-02`（[`HeroKillStorageService.cpp:785, 840`](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L785)）与 `S26-R1-03`（[`HeroKillStorageRecovery.cpp:524, 723-743`](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L524)）共 5 条失败断言。
2. **第 1 轮审核指出的四类源码耦合证据（均已独立复核确认）**：
   - **静态加载与星级依赖**：`Content/GameData/` 当前仅含 7 份 `demo_*.json`，[`HeroKillGameDataLoader.cpp:37`](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L37) 整批校验英雄/技能/印交叉引用；纪要中仅时迁三印（`B134`）与林冲豹头印（`B148`）未写具体星级数字（其余均已有明确或暂定星级），本轮已在「建议决定 1」补齐冻结。
   - **V1 表体检与 S26 版本硬编码**：[`HeroKillStorageSchema.cpp:243-254`](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp#L243) 允许同一 `HeroId` 存多套无星级/无实例 ID 的 `HeroLoadouts`；[`HeroKillStorageRecovery.cpp:463-484`](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L463) 在返回 `NeedsUpgrade` 前写死校验 `GetExpectedV1Tables()`；[`HeroKillS26StorageAndRecoveryTest.cpp:97`](../../../Source/HeroKillTests/Private/HeroKillS26StorageAndRecoveryTest.cpp#L97) 与 [`HeroKillS26StorageEdgeAndFaultTest.cpp:156-166, 429`](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L156) 写死了版本号 `1` 与 `2`。
   - **预览双同将与全仓双席硬编码清单**：[`HeroKillLoadoutValidator.cpp:85-86, 110`](../../../Source/HeroKillData/Private/Storage/HeroKillLoadoutValidator.cpp#L85) 将同一 `Hero` 放入 `Seat0/Seat1` 且仅在 `TryStart` 成功时收集诊断；[`HeroKillS26LoadoutValidationAndManifestTest.cpp:265-270, 339`](../../../Source/HeroKillTests/Private/HeroKillS26LoadoutValidationAndManifestTest.cpp#L265) 依赖演示同印策略与孤儿诊断；`HeroKillCore` 双席/模 2 硬编码精确分布于 `HeroKillBattle.h/.cpp`、`HeroKillTurnFlow.cpp:107-133`、`HeroKillSkillRegistry.cpp:30,109`、`HeroKillSealRuntime.cpp:37`、`HeroKillSkillEffects.cpp:287`、`HeroKillDamagePlay.cpp:201,366,388`、`HeroKillTrickPlay.cpp:162-164`、`HeroKillEventStack.cpp:318-325,878-897` 及 `HeroKillEventTypes.h:254-257,329-332`。
3. **单文件行数精确核查（按换行符数 `+1` 编辑器末行口径，扫描 Git 跟踪及未忽略的 `Source/`、`Tools/` 五类手写源码共 159 个文件）**：
   - 全仓最长前 10 文件依次为：`HeroKillS19ARegressionTest.cpp`（**993 行**）、`HeroKillSkillRegistry.cpp`（**982 行**）、`HeroKillSkillExecutor.cpp`（**980 行**）、`HeroKillS19BFuzzTest.cpp`（**950 行**）、`HeroKillEventStack.cpp`（**910 行**）、`HeroKillS02GameDataFixturesTest.cpp`（892 行）、`HeroKillS25SealRuntimeGatesTest.cpp`（867 行）、`HeroKillS19AHardeningTest.cpp`（863 行）、`HeroKillStorageService.cpp`（**842 行**）、`HeroKillStorageRecovery.cpp`（**821 行**），目前达 `1000` 预警或 `1500` 硬上限的文件数为 `0`；提案将新拆分单元控制在 `< 800` 行为内部安全余量目标，项目门禁仍为 `1000` 行预警、`1500` 行硬上限。

---

## 未核实

1. **手游实机复核清单（146 项 + `B202`）对事件时序的潜在影响**：首版已按用户确认口径及本提案第 1 节锁定的首版星级/配表全部定稿，无需等待手游实测即可实施；未来若实机复核仅涉及数值/星级/花色点数，改 JSON 即可生效；若个别技能涉及触发时机或事件顺序差异，则需同步微调对应技能处理器参数或逻辑并补回归。
2. **V2 迁移实机耗时、7 人局 39 英雄千局无头压测耗时与内存峰值**：待 Step 27、Step 33 与 Step 38 实编译运行留证。
3. **桌面窗口多分辨率/DPI 渲染与干净 Windows x64 机器离线演练**：待 Step 34～37 与 Step 39 实机验证（无独立干净物理机/虚拟机时按规如实记入 `CRDocs/DEFERRED.md`）。

---

## 建议顺序

保留已验收的 **Step 01～25（含 19A、19B）** 不变，后续按以下 **14 步（Step 26 ～ Step 39）** 推进（**首次获准实施仅执行 Step 26，测完即停待审**）：

### 第六阶段（续）：持久化地基收口、分版本迁移与夹具经济/结算事务（Step 26 ～ Step 27）

- **Step 26｜收口挂起的 `SQLiteCore` 存储地基两项 P1 与第 4 轮 L2 复审（Review Tier: `L2`）**
  - 先按 `CRDocs` 规则归档 Step 26 第 1 轮记录；仅外科式修复 `S26-R1-02`（重置归档后建新库失败回滚原主库/备份/标记）与 `S26-R1-03`（恢复候选与临时副本校验接纳预期低版本迁移前快照，支持恢复+迁移+原数据回读），将两条探针反例转正纳入 `HeroKill.S26.*`，通过第 4 轮 `L2` 复审后独立提交并停下候审。
- **Step 27｜V1→V2 分版本数据库迁移、隔离夹具经济/商店/调试服务与 `BattleId` 幂等结算发奖事务（Review Tier: `L2`）**
  - 扩展英雄性别/阵营、主印 `Star (1..5)` 与 `bInnateExclusive`、辅印 `1..5 星 × 1..50 级` 万分比等级公式、星级槽位/等级上限/主印禁重自带技能/辅印跨星禁同种叠装校验及养成经济规则表 JSON 加载（非法引用整批拒载且旧快照不变）。
  - 在独立编译单元实现 `SchemaVersion = 2` 迁移与 `GetExpectedTablesForVersion` 分版本体检恢复（只读保留 V1 旧表不臆造发印、完整保留 `GameSettings` 与旧战绩、`StarterGrantApplied` 保证新档福利单次幂等，同步将 `HeroKillS26*` 当前版/未来版断言动态化为 `SupportedSchemaVersion` / `+1`）；实现**隔离测试夹具驱动**的升级升星、元宝拆印替换、商店直购、电脑虚拟配装校验、B30 调试持久化，以及**战绩+参与者+行动+统计+货币/材料/元神/固定掉印共用的 `BattleId` 单事务幂等结算入口 `SettleAndRecordBattleOutcome`**。
  - `HeroKill.S27.*` 必测：真实 V1 同将双方案库升 V2、仅剩 V1 迁移前快照恢复升 V2、迁移中途失败原 V1 可读、重启不重复发福利、V2 缺表拒收、V3 高版本拒写、结算重复回调/中途失败重试/主库已提交但备份失败重试均只记一局只发一次固定奖励、败局与两类平局零奖励零扣费、模拟局隔离玩家存档。

### 第七阶段：多人规则核心、106 张正式牌库、39 英雄全目录联验与战术 AI（Step 28 ～ Step 33）

- **Step 28｜扩展 `HeroKillCore` 至 2～7 人双阵营环形对局、全仓双席清扫与配装预览双轨兼容（Review Tier: `L2`）**
  - 一次性清扫全仓 9 处双席/模 2 硬编码（覆盖 `HeroKillBattle`、`TurnFlow`、`SkillRegistry`、`SealRuntime`、`SkillEffects`、`DamagePlay`、`TrickPlay`、`EventStack/EventTypes`），支持 `2..7` 座位、我/敌双阵营、正式局全场英雄禁重、任意指定先手、逆时针存活轮转（全体存活各完一回合计 1 轮，默认 `MaxRounds = 100`）、存活环形最短基础距离、真人阵亡立即判负中止一切后续（含死亡专属移牌）、濒死逆时针跳过敌方与 `B81` 有回复重问新一圈、多层无懈反制、**修订版 B76 攻击者阵亡即停**、三态体力变化分离、蓄谋跳整回合与过点到期时钟及 `B65/B71` 取消边界。
  - 同步升级 `HeroKillLoadoutValidator` 为单将绑定/异将占位预览（初始化失败显式报错，绝不静默返回空诊断），保留演示 `DuplicatePolicy` 与 `S24/S26` 孤儿诊断绿灯；`HeroKill.S28.*` 专项验证非零先手、末席跨环触发排序、`B132` 回合归属者中途非终局死亡收尾与轮数、`B81` 二轮求药、正式重复拒绝及独立辅印无主印生效。
- **Step 29｜落盘 106 张正式实体牌表（`♠26/♣26/♥27/♦27`）、12 种锦囊与 17 件装备完整机制（Review Tier: `L2`）**
  - 落盘正式 106 张牌表（基本 53 + 锦囊 36 + 装备 17，保留 `demo_*`）并登记 `CardsManifest.md`；完整实现并核销全部 3 基本牌、12 锦囊（含借刀夺武、五谷亮牌钩子、休养全满血禁发、手捧雷黑桃 `2～9` 无来源伤及绕场无人可接留回原主且本判定阶段停手防死循环）与 11 种共 17 件装备（玉如意逐独立闪请求判 1 次、芦叶枪 2 手牌转杀且**一红一黑=无色杀**、虎符模拟移出验次、鱼肠剑无视防具、龙鳞刀免伤弃三区至多 2 张、盘龙棍完全闪避单目标追杀、博浪锤禁弃自身充抵 2 牌强命、狼牙棒出杀离手空手锁 `1～3` 目标、霸王弓杀伤拆实体马、攻防坐骑），通过 `HeroKill.S29.*`。
- **Step 30｜技能子系统防超限（SRP）模块化拆分与 11 种正式独立辅印全量落地（Review Tier: `L2`）**
  - 将 `HeroKillSkillRegistry.cpp`（982 行）与 `HeroKillSkillExecutor.cpp`（980 行）按注册限次、转化与花色光环、攻防命中与目标转移、主动交互技、受伤濒死与摸弃联动拆分为 5 组高内聚编译单元（目标 `< 800` 行）；落盘并登记全部 11 种正式独立辅印（精准破双盾、红/黑杀盾整张免杀且无色杀跳过、强化原伤 `+1` 不重入杀之贪、杀之贪、吸血仅攻击杀掉血且满血跳过、杀之卸/伤之卸/伤之仇仅限【杀】实际伤且卸印只弃装备区 1 张、狼烟/万箭整张威力 `+1`），通过 `HeroKill.S30.*`。
- **Step 31｜正式落地第 01～20 名英雄（时迁至铁木真：32 技能 / 30 主印 + 2 原生专属）（Review Tier: `L2`）**
  - 落盘并登记时迁（轻敏 1 星/飞贼 2 星/神偷 3 星）、林冲（豹头 4 星）、任桓之、褒姒、小乔（国色 4 星/天香 5 星）、曹操、西施、陈圆圆、武松、关羽、李世民、李逵、秦琼（【门神】原生专属）、项羽、荆轲（含 `B289` 1 血绝击特例）、李白（【谪仙】原生专属）、李自成、赵匡胤、岳飞、铁木真共 20 名英雄、32 技能与 30 种主印，跑通 `HeroKill.S31.*` 单项与跨角联动回归。
- **Step 32｜正式落地第 21～39 名英雄（张飞至扁鹊：28 技能 / 25 主印 + 3 原生专属）、五大全局特例与正式新档/全目录商店联验（Review Tier: `L2`）**
  - 落盘并登记张飞、刘彻、朱元璋、程咬金、嬴政、陈胜、宋江、慕容、勾践、韩信、吕雉（【鸩杀】原生专属）、澹台名、刘邦、李师师、商鞅（【变法】原生专属）、诸葛亮、虞姬（【诀别】原生专属）、杨延昭、扁鹊共 19 名英雄、28 技能与 25 种主印；核销五大防崩坏特例（5 原生专属禁主印、B76 死停+绝击特例、B414 奸雄仿非延时锦囊唯一触发妙计、B367 疏财空手禁强运、B426 吕雉装回春禁红牌发鸩杀）；**同步基于正式 `Content/GameData/` 补跑真实新档 39 人 1 星 1 级空配装初始化、55 主印 + 11 辅印各 5 星档全量商店直购回读及 5 例专属排除联验**，通过 `HeroKill.S32.*`。
- **Step 33｜实现零作弊两档战术启发式 AI（简单 / 标准）与代控真人席多人完赛验证（Review Tier: `L2`）**
  - 构建物理隔离暗牌与牌堆顶的 `FHeroKillAiVisibleView`，实现仅消费 `AI` 随机流的简单/标准两档认阵营启发式决策器（集火敌方、优先救真人队友、核算群伤净损益、适配 39 英雄技能与防循环停手保护）；支持无头模式下由 AI 代控 `bIsHuman = true` 席位，专项验证**友方队友仍存活但真人席阵亡时立即判我方失败终局**及 2～7 人全池自动完赛，通过 `HeroKill.S33.*`。

### 第八阶段：UE5 桌面养成与多人对战界面（UMG / Slate）（Step 34 ～ Step 37）

- **Step 34｜搭建 `UHeroKillSessionSubsystem` 全链路桥接、D3D11/D3D12 兼容、主菜单 6 大路由与游戏设置页（Review Tier: `L2`）**
  - 配置默认 `D3D11 / SM5` 与 `D3D12 / SM5` 双烘焙、`-d3d11`/`-d3d12` 启动入口、中文字体与 DPI 缩放；建立统一托管正式静态快照、V2 存档、多人对局与 AI 倍速调度的 `UHeroKillSessionSubsystem`（切局作废旧 `BattleId` 令牌）；落地主菜单 **6 大正式路由**与设置页持久化，通过 `HeroKill.S34.*` 与有窗口实机核验。
- **Step 35｜实现「英雄养成与配印（B61）」「仓库与宝具商店」「开发调试台（B30）」三大局外页面（Review Tier: `L2`）**
  - 完成 39 英雄全字段/元神材料缺口/星级槽位/概率与冲突展示、升级升星、拆卸元宝费确认与原子装卸替换、无限背包归属筛选、55 主印 + 11 辅印各星档金币/元宝直购，以及 B30 开发调试台全部免费持久化操作界面，通过 `HeroKill.S35.*`。
- **Step 36｜实现「2～7 人战前配置房间（含 C9 快捷预设与 E3 折叠种子）」与环形牌桌暗牌脱敏全局视图（Review Tier: `L2`）**
  - 完成 1 真人 + 1～6 电脑战前房间（阵营、英雄禁重、AI 难度与虚拟配印、一键预设与上局记忆、折叠种子框）及 2～7 人环形牌桌控件（无色/有色虚拟牌展示、多手牌自适应、友/敌电脑暗手牌严格全隐藏），通过 `HeroKill.S36.*`。
- **Step 37｜实现局内完整交互、实时中文战报、AI 倍速、复用唯一幂等事务的终局结算回查与「战绩统计页」（Review Tier: `L2`）**
  - 打通目标高亮与禁选原因、防连点确认区、暗拼点/猜花色/五谷选牌/舍身分配交互面板、`1x / 2x / 瞬时` 倍速、右侧脱敏实时中文战报树；终局直接接入 Step 27 的 `SettleAndRecordBattleOutcome` 唯一幂等事务完成奖励入账与战绩落库，实现战绩与七级漏斗触发率回查页，通过 `HeroKill.S37.*`。

### 第九阶段：千局压测、正式清单 100% 签收与 Win64 离线发布（Step 38 ～ Step 39）

- **Step 38｜执行 1000 局 2～7 人（含 AI 代控真人席）全英雄/全印压测、确定性重放与四类正式清单 100% 签收（Review Tier: `L2`）**
  - 固定种子集连续驱动 `1,000` 局 2～7 人不对称阵营（含 AI 代控真人席验证真人即死判负及全员胜负/平局路径）自动对局（`0` 崩溃、`0` `BudgetExceeded`、`0` `UObject`/内存泄漏，抽样重放 100% 逐事件一致）；严格排除 `DEMO/PENDING` 条目，核验四类正式清单（**106 张牌、39 名英雄、60 个技能、55 主印 + 11 辅印**）自动化覆盖率均达 `100%` 且零失败，输出正式签收报告。
- **Step 39｜执行 UE5 Win64 `BuildCookRun` 独立打包、干净环境离线故障演练与端到端玩家闭环终验（Review Tier: `L2`）**
  - 产出排除 `HeroKillTests`、带 `NonUFS` `GameData/` 散文件 JSON、`UEPrereqSetup_x64.exe` 与启动前自检及 `-d3d11` 入口的 Win64 独立目录包；执行 L2 离线故障演练（缺运行库引导、双 RHI 启动、抽单份 JSON 报错恢复、锁冲突与坏库备份恢复）；脱离编辑器走通「新档初始化 → 商店购印与升星升级配印（含元宝拆印与调试台校验）→ 2～7 人指定种子对战 → 获胜幂等发奖落库 → 重启回查存档与战绩统计」全链路终验。

---

## 明确不做

1. **不做玩家菜单内的「自定义牌组编辑页」与「独立概率模拟实验室 UI 页」**（保留 `HeroKillTests` 无头 10 万次 `5σ` 统计门禁）。
2. **不向开放主印池或商店放入 5 例原生专属技能的主印**（门神、谪仙、鸩杀、变法、诀别严格锁定原生专属），**也不将 `DEMO/PENDING` 条目充抵 Step 38 正式 100% 覆盖率**。
3. **不在 V1→V2 迁移时从无星级/无实例的旧 `HeroLoadouts` 中凭空臆造宝具实例或任选一套作为新配装，也不把终局发奖与战绩落库拆成两笔独立事务**。
4. **首版不做闯关大地图、抽卡卡池、碎片合成、万能元神消耗界面、联网账号内购与断局续玩**。
5. **不引入 GAS 或庞大第三方库，不在 `HeroKillCore` 引入 `UObject`/`UWorld`/SQLite/路径依赖，不新建 `Utils`/`Helper` 垃圾桶类伪拆分大文件**。

---

## 对上一轮审核的处理

1. **`003-R1-01`（Step 27 的全目录验收早于正式数据及待核星级缺口）— 采纳**
   - **依据**：Step 27 时尚无 39 英雄与 55+11 宝具正式 JSON，在 Step 27 验收正式全目录存在依赖倒置；且商店币种（`D7`）与拆印费依赖全部主印具备明确星级。
   - **提案改动位置**：在「建议决定 1」与「建议顺序 Step 27 / Step 31 / Step 32 / Step 38」将 Step 27 明确限定为隔离测试夹具验机制；补齐锁定未写死星级的 4 枚主印首版拟值（时迁轻敏 1 星/飞贼 2 星/神偷 3 星、林冲豹头 4 星）及全部暂定星级的 Step 31～32 冻结节点；在 Step 32 增加基于正式 `Content/GameData/` 的 39 人新档、55 主印 + 11×5 星辅印全目录直购回读及 5 例专属排除联验；明确 `DEMO/PENDING` 不计入 Step 38。
2. **`003-R1-02`（Step 27 缺 V1 数据去向、分版本恢复与 S26 版本断言适配）— 采纳**
   - **依据**：旧 `LoadoutSeals` 无实例与星级且允许同将多套，直接替换表检查集合还会把健康 V1 库或 V1 迁移前快照误判为损坏，且 `S26` 测试写死了版本号 `1` 与 `2`。
   - **提案改动位置**：在「建议决定 2.2」、「证据 2」与「建议顺序 Step 27」明确只读保留 V1 旧表不删、绝不凭空发印或任选配装、原样保留 `GameSettings` 与旧战绩、以 `StarterGrantApplied` 保证新档福利单次幂等；将恢复体检升级为 `GetExpectedTablesForVersion(FoundVersion)` 分版本验表，覆盖双方案 V1 升 V2、仅剩 V1 快照恢复、迁移失败原档可读、重启不重发、V2 缺表拒收与 V3 拒写六类回归；同步将 `HeroKillS26*` 当前版/未来版断言改为 `SupportedSchemaVersion` 与 `+1`。
3. **`003-R1-03`（禁重规则对旧配装预览的冲击与全仓双席/模 2 清扫时点）— 采纳**
   - **依据**：`HeroKillLoadoutValidator.cpp:85-86` 双席同将开局在全场英雄禁重后会静默丢诊断；且 `SkillRegistry`、`SealRuntime`、`SkillEffects`、`DamagePlay`、`TrickPlay`、`EventStack` 的 `% 2` 与 `Seat < 2` 若留到 Step 30 会使 Step 28 多人结算失真。
   - **提案改动位置**：在「建议决定 3.1～3.2」、「证据 2」与「建议顺序 Step 28 / Step 33 / Step 38」重构配装预览为单将绑定或异将占位且初始化失败显式报错，保留引擎演示 `DuplicatePolicy` 兼容同时落实正式禁重与独立辅印无主印激活验收；将全仓 9 处双席/模 2 改造全部收归 **Step 28** 一次性清扫，补齐非零先手、末席跨环、`B132` 回合归属者中途死亡、`B81` 二轮求药回归，并在 Step 33/38 增加无头 AI 代控真人席验证队友存活时真人阵亡即负。
4. **`003-R1-04`（发奖与战绩落库缺少共用幂等事务边界）— 采纳**
   - **依据**：发奖与战绩若分两次提交，中途失败重试会导致重复发奖或重抽掉落。
   - **提案改动位置**：在「建议决定 2.3」、「明确不做 3」与「建议顺序 Step 27 / Step 37」定义以 `BattleId` 去重的唯一单事务结算入口 `SettleAndRecordBattleOutcome`（预固定单次掉落结果，战绩四表与余额/材料/元神/掉印同提交或同回滚，Step 37 直接复用），补齐重复回调、中途失败重试、主库已提交但备份失败重试、败局与两类平局零奖零扣费、模拟局隔离存档全套验证。
5. **非阻塞勘误（单文件行数按编辑器末行 `+1` 统计与门禁表述）— 采纳**
   - **依据**：按换行符数 `+1` 计编辑器末行与 IDE 行号严格一致。
   - **提案改动位置**：在「证据 3」与「建议决定 3.3」更正 159 个手写文件末行统计（最长 993 行，`Registry/Executor` 为 982/980 行），并明确 `< 800` 行为内部拆分余量目标，`1000` 预警 / `1500` 硬上限为工程门禁。
