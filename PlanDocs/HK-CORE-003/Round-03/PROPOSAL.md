# 方案提案（PROPOSAL）

- **Topic ID**：`HK-CORE-003`
- **话题名称**：基于 A～E 全组定稿需求的架构升级与 Step 26～39 开发计划重排（106 张固定牌库、39 英雄/55 主印/11 辅印、养成商店经济与 2～7 人战术对战）
- **Round**：第 3 轮（终审轮）
- **Review Tier**：`L2`（中等级）
- **提案方**：Antigravity
- **日期**：2026-12-20 · [第 1 轮快照](../Round-01/STATUS.md) · [第 2 轮快照](../Round-02/STATUS.md)

---

## 要决定的问题

用户已在提交 `4bb82e3`（[需求对齐纪要](../../../.claude/contexts/requirements-2026-12-18.md)）中 100% 完成 `A1～A5`、`B1～B441`、`C1～C9`、`D1～D7`、`E1～E4` 全组需求定稿。经第 1、2 轮 `L2` 独立审核，`003-R1-01`（机制夹具与正式全目录验收解耦）、`003-R1-04`（战绩与发奖共用 `BattleId` 单事务幂等边界）及行数统计口径均已闭合；本终审轮完整收口 `003-R1-02`（Step 27 启动与在途高版本保护全覆盖、版本常量单一真值源及纯 V1 十表旧版夹具隔离）与 `003-R1-03`（Step 28 非穷举多人全链路改造、默认目标废除 `1 - Seat` 及 7 人局贯通用例），锁定以下五项架构与排期决定：

1. **Step 26 首次停点与 Step 27 V1→V2 迁移/版本保护闭环**：先外科式收口工作区挂起的 Step 26 两项恢复路径 P1（`S26-R1-02/03`）并提交，再在 Step 27 统一版本常量单一真值源、按源库版本分表体检、用纯 V1 十表夹具测迁移恢复、动态适配启动与在途全部高版本回归，并建立 `BattleId` 单事务幂等结算发奖入口。
2. **机制夹具验收与正式全目录数据验收解耦**：Step 27 用隔离夹具验机制，Step 30～32 随正式 JSON 登记稳定 ID 并冻结全部主印首版星级，Step 32 补跑 39 人新档与 55 主印 + 11×5 档辅印（共 110 商品）全目录直购联验（排除 5 例原生专属），`DEMO/PENDING` 不计入 Step 38 覆盖率。
3. **`HeroKillCore` 2～7 人全链路改造与配装预览双轨兼容**：Step 28 一次性完成对局、轮转、技能注册与排序、挂起响应、锦囊目标与抵消、装备跨环距离、濒死起点与求药、实体与虚拟转化默认目标及胜负结算的多人全链路改造，重构配装预览消除双席同将静默吞错，保留演示夹具兼容。
4. **106 张正式牌库、技能模块 SRP 拆分、11 辅印、39 英雄与前置双档战术 AI**：保留 `demo_*` 零退化，Step 29 落地 106 牌与 17 装备，Step 30 先拆分 `982/980` 行技能大文件再落地 11 辅印，Step 31～32 落地全部 39 英雄与五大防崩坏特例，Step 33 落地零作弊两档战术 AI（含无头代控真人席验证队友存活时真人阵亡即负）。
5. **6 大主菜单页面版图与千局/打包终验放行门禁**：裁撤玩家菜单「牌组编辑页」与「独立概率实验室 UI 页」（保留无头 10 万次 `5σ` 门禁），落地 6 大入口与 2～7 人环形牌桌（含重启后新局 `BattleId` 防碰撞保护），经 Step 38 千局与四类正式清单 100% 签收及 Step 39 Win64 离线打包端到端验收后放行。

---

## 建议决定

### 1. 总体编号策略、已验收基线保护与正式内容核算节点（`003-R1-01` 已闭合保留）

- **冻结已验收历史编号与演示夹具**：Step 01～25（含 `19A`、`19B`，提交 `9483ed2`，130/130 通过）的勾选记录、提交历史、`CRDocs/archive/` 归档与 `Content/GameData/demo_*.json` 保持 100% 不变。
- **保留 `Step 26 ～ Step 39` 共 14 步两位数字编号与首次停点**：方案获用户 `ADOPTED` 并更新 `.claude/Plan.md` 后，首轮仅执行 **`Step 26` 第 4 轮整改**（写第 4 轮记录前先归档 `CRDocs` 第 1 轮），通过五项门禁后停下交独立复审。
- **机制夹具验收与正式目录联验解耦**：
  1. **Step 27 仅用隔离测试夹具验机制**：使用独立经济夹具验收 V2 建档与迁移、双货币分段升级、升星扣材、唯一实例装卸与元宝拆印回滚、商店直购、结算发奖幂等事务、B30 调试持久化及非法静态引用整批拒载；
  2. **冻结全部待核主印的首版正式星级（本轮拟值待用户随提案采纳）**：无需等待手游实机复测，将纪要中未写死星级的 4 枚主印首版拟值明确锁定为：**时迁【轻敏】1 星、【飞贼】2 星、【神偷】3 星（`B134`）；林冲【豹头】4 星（`B148`）**；小乔【天香】5 星（`B202`）及西施【魅惑】4 星/【沉鱼】3 星、陈圆圆【红颜】3 星/【楚楚】3 星、武松【醉酒】4 星、关羽【单骑】1 星/【补刀】4 星等纪要“暂定”星级，均在 Step 31～32 正式 JSON 中作为首版生效星级冻结落盘（1～3 星进金币商店池，4～5 星进元宝商店池）；
  3. **Step 30～32 登记稳定 ID 并在 Step 32 完成正式全目录联验**：Step 30（11 辅印）、Step 31（前 20 英雄 + 30 主印）、Step 32（后 19 英雄 + 25 主印）逐批落盘并登记四类清单稳定 ID；Step 32 基于正式 `Content/GameData/` 补跑全目录联验——验证真实新档自动拥有全部 **39 名正式英雄（1 星 1 级空配装）**、商店可直购并回读全部 **55 种开放主印 + 11 种辅印各 1～5 星 1 级（共 110 个商品）**，且 **5 例原生专属技能（门神、谪仙、鸩杀、变法、诀别）严格不出现在主印定义与商店目录中**；
  4. **严格核算门禁**：四类清单中状态为 `DEMO` 或 `PENDING` 的条目一律不计入 Step 38 的 `100%` 正式放行覆盖率。

### 2. 存储收口、V1→V2 分版本迁移恢复与统一结算发奖幂等事务（回应并收口 `003-R1-02`，保留 `003-R1-04`）

1. **Step 26（仅外科式收口挂起的两项恢复路径 P1）**：
   - 不混入 V2 改表；仅修复 `S26-R1-02`（重置归档后新库事务失败时回滚恢复原主库、备份与待恢复标记）与 `S26-R1-03`（支持已校验低版本迁移前快照作为唯一恢复源恢复、迁移并完整回读，保留高版本拒写），补两条回归并通过第 4 轮 `L2` 复审提交。
2. **Step 27 V1 存量数据去向、单一版本常量、纯旧版夹具与全覆盖高版本回归（回应 `003-R1-02`）**：
   - **单一版本真值源与 V2 表结构**：统一 [`HeroKillStorageInternal.h:15`](../../../Source/HeroKillData/Private/Storage/HeroKillStorageInternal.h#L15) 的 `CurrentSchemaVersion` 直接引用 [`HeroKillStorageService.h:20`](../../../Source/HeroKillData/Public/Storage/HeroKillStorageService.h#L20) 的 `FHeroKillStorageService::SupportedSchemaVersion`（在 Step 27 统一升为 `2`，杜绝两处常量漂移）。在新建独立编译单元 `HeroKillStorageProgression.cpp` 与 `HeroKillProgressionService.cpp`（不膨胀 842 行的 `HeroKillStorageService.cpp` 与 821 行的 `HeroKillStorageRecovery.cpp`）中新增/扩展：`PlayerProfiles`（增补 `Gold`、`Ingot`、`StarterGrantApplied INTEGER NOT NULL DEFAULT 0`）、`HeroRoster`（`HeroId` 主键、`Star 1..5`、`Level 1..50`、`SoulCount`）、`MaterialInventory`（`MaterialId` 主键、`Count`）、`SealInventory`（`SealInstanceId` 主键、`SealId`、`Category`、`Star 1..5`、`Level 1..50`）、`HeroEquippedSeals`（`(HeroId, SlotCategory, CategorySlotIndex)` 主键 + **`SealInstanceId UNIQUE` 唯一归属约束**）、`RoomPresets`、`BattleParticipants`（`(BattleId, Seat)` 主键），并为 `BattleRecords` `ALTER TABLE` 增补带安全默认值的多人与奖励摘要列（`ParticipantCount DEFAULT 2`、`WinningTeam DEFAULT ''`、`RewardSettled DEFAULT 0`、`RewardSummaryJson DEFAULT '{}'`）。
   - **V1 旧数据迁移策略（只读保留、零臆造发印、福利单次幂等）**：
     1. **保留 V1 旧表不删除**：迁移保留 `HeroLoadouts`、`LoadoutSeals`、`CustomDecks`、`CustomDeckCards` 表结构与历史行只读可追溯（停用正式业务写入口）；绝不从无实例 ID 与星级的旧多套 `HeroLoadouts` 凭空发放 `SealInventory` 实例，也绝不任选一套塞入 `HeroEquippedSeals`；
     2. **完整继承 `GameSettings` 与旧 `BattleRecords`**：V1 已存键值设置、`BattleRecords`、`BattleActions`、`SkillStatistics` 原样保留并可在 V2 下正常回读；
     3. **新档启动福利单次幂等**：无论全新建 V2 库还是从 V0/V1 迁移升入 V2，仅在 `PlayerProfiles.StarterGrantApplied == 0` 的同一建库/迁移写事务内初始化英雄名册、发放启动货币/默认体验印并置 `StarterGrantApplied = 1`；重启或重复 `OpenOrInitialize` 绝不重复赠送。
   - **按源库 `FoundSchemaVersion` 分版本体检与纯旧版夹具隔离**：
     - 将 `HeroKillStorageRecovery.cpp:463-484` 升级为 `GetExpectedTablesForVersion(FoundVersion)` 分版本表校验：① `FoundVersion > SupportedSchemaVersion (2)` 直接判 `HigherVersion` 拒写；② `FoundVersion <= 1` 校验 **V1 十表齐全**，通过即判 `NeedsUpgrade`（允许仅剩 V1 迁移前快照时恢复并自动升至 V2）；③ `FoundVersion == 2` 校验 **V2 全量必需表齐全**（含保留的 V1 十表与全部 V2 新表），缺任一 V2 表即判 `ConfirmedCorrupt` 拒收并走备份恢复。
     - **纯 V1 十表旧版夹具（修正第 2 轮 `HeroKillS26StorageEdgeAndFaultTest.cpp:389` 夹具污染风险）**：Step 27 升版后，凡测试 `v0 → v2` 或 `v1 → v2` 迁移及迁移前快照恢复的用例，均改为调用**独立的纯 V1 十表建库辅助函数**（仅创建原 V1 十张表、绝不包含任何 V2 新表或 V2 新增列），再按需置 `user_version = 0` 或 `1`，避免把“当前 V2 库降元数据”的混合库误当原十表旧库测试。
   - **全量动态化 S26 启动与在途两组高版本测试（取消行号白名单）**：
     - 取消第 2 轮的行号白名单限制，全面覆盖 `HeroKillS26StorageAndRecoveryTest.cpp`（含启动建库版本断言与第 297～324 行启动高版本拒写测试的 `INSERT INTO SchemaVersions`、`SetUserVersion`、`FoundSchemaVersion`、`SupportedSchemaVersion` 与回读 `MAX(Version)` 断言）以及 `HeroKillS26StorageEdgeAndFaultTest.cpp`（含在途升版拒写测试与迁移升级目标版本断言）的全部 SQL、`PRAGMA` 与断言——统一按 `CurrentVer = FHeroKillStorageService::SupportedSchemaVersion`（2）与 `FutureVer = CurrentVer + 1`（3）构造与校验，保留原用例名称、保护语义与独立纯旧版夹具，实证 **V2 正常打开、启动与在途两条路径均拒绝 V3 且主库数据与备份字节均不变**。
3. **终局“战绩落库 + 胜利发奖”共用 `BattleId` 单事务幂等契约与重启防撞号（`003-R1-04` 已闭合保留 + 采纳非阻塞建议）**：
   - 在 **Step 27** 定义并实现唯一终局持久化入口 `SettleAndRecordBattleOutcome`（Step 34/37 统一复用，严禁拆为两笔事务）：① 入库前由对局外确定性派生种子（`Hash(BattleId, BattleSeed)`，不触碰局内三流）一次性固定奖励包与掉印结果，重试绝不重抽；② 同一 `BEGIN IMMEDIATE` 事务内按 `BattleRecords(BattleId)` 幂等去重，不存在则同事务原子写入战绩四表并（仅限非模拟正式局真人方获胜时）更新余额、元神、材料与掉落宝具实例，任一失败全量回滚；③ 主库已提交而备份失败时，重试命中 `BattleId` 幂等分支绝不发双份奖；④ 严格执行 `D6/D7`（败局零奖、两类平局零奖零扣费、模拟局隔离真人存档）。
   - **重启后新局 `BattleId` 唯一防撞号（采纳第 2 轮非阻塞建议）**：在 Step 27 提供 `QueryNextBattleId()`（取 `MAX(BattleRecords.BattleId) + 1`，空库为 `1`），由 Step 34/37 的 `UHeroKillSessionSubsystem` 在启动与每次开新局时单调递增分配，并在 Step 37 补一条“重启后新局 `BattleId` 不与历史 V1/V2 战绩主键相撞”回归，避免新局误命中历史幂等记录或被当作旧局请求。

### 3. 配装预览双轨兼容、`HeroKillCore` 2～7 人全链路改造与技能模块拆分（回应并收口 `003-R1-03`）

1. **配装校验/预览重构与“演示策略 vs 正式规则”双轨兼容（Step 27～28）**：
   - 重构 `HeroKillLoadoutValidator.cpp:74-110`，消除把同一 `Hero` 填入 `Seat0/Seat1` 导致的禁重碰撞：改为调用单角色配装绑定诊断纯函数或注入合成异将 `__PREVIEW_OPPONENT_HERO__`，**且任何预览初始化失败必须显式输出错误码与原因，严禁静默返回空诊断**；
   - 保留底层 `EHeroKillSameNameConflictPolicy`（`Reject / Merge / Independent`）与 `EHeroKillSealQuality` 演示分支，确保 `S24/S26`（含同印双槽策略与孤儿诊断 `Inactive: TargetSkillMissing`）100% 通过；正式 55 主印与 11 辅印统一采用 `DuplicatePolicy = Reject` + 同种跨星辅印共用 `ExclusiveGroup` + 主印授予技能禁重英雄 `InnateSkillIds` + 英雄星级槽位与等级上限校验，并验证 11 种正式独立辅印无需主印直接激活生效（`B434`）。
2. **Step 28 多人全链路升级（明确为非穷举清单，以全仓无任何双席截断或 `1 - Seat` 残留为验收标准，回应 `003-R1-03`）**：
   - 本步一次性完成 `HeroKillCore` 全链路从 2 座位升级至动态 `SeatCount (2..7)` 逆时针环形语义（保留双座位默认兼容构造供既有 `S09～S26` 零退化通过），**重点涵盖以下非穷举关键入口及全仓同类座位校验与遍历点**：
     1. **开局、座位数组与轮转**：`HeroKillBattle.h:59-66, 702`、`HeroKillBattle.cpp:59, 87-88, 107` 与 `HeroKillTurnFlow.cpp:107-133`——支持 `2..7` 座位、我/敌双公开阵营皆有人、正式局全场 `HeroId` 禁重、任意合法先手 `FirstActiveSeat`、逆时针跳过死者轮转、全体存活各完一回合计 1 次 `CompletedRounds`（默认 `MaxRounds = 100`）与 `B132` 回合归属者中途非终局死亡收尾；
     2. **挂起请求与恢复校验**：[`HeroKillEventStack.cpp:427`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L427)——将 `ResponderSeat != 0 && ResponderSeat != 1` 升级为 `Battle.IsValidSeat(ResponderSeat)`（`0 <= ResponderSeat < SeatCount`），允许座位 `2..6` 合法挂起与提交响应，并对非法越界座位预检拒绝且零副作用；
     3. **技能注册、触发排序与合法目标收集**：[`HeroKillSkillRegistry.cpp:30, 109, 254, 391`](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L30)、[`HeroKillSealRuntime.cpp:37`](../../../Source/HeroKillCore/Private/Seals/HeroKillSealRuntime.cpp#L37) 与 [`HeroKillSkillEffects.cpp:287`](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L287)——全部座位校验升级为 `0 <= Seat < SeatCount`，逆时针排序改为 `(Seat - ActiveSeat + SeatCount) % SeatCount`，存活目标扫描遍历全部座位；
     4. **锦囊目标校验与多层逆时针抵消链**：[`HeroKillTrickPlay.cpp:81, 162-164`](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L81)——目标席校验升级为 `IsValidSeat(Target.Seat)`，抵消询问升级为 `B105～B107` 多层逆时针完整一圈无人新增【无懈可击】才收束；
     5. **装备与光环跨环距离**：[`HeroKillEquipmentPlay.cpp:237-255`](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L237)——将 `ActorSeat == 0 || ActorSeat == 1` 升级为 `IsValidSeat` 校验，用真实**存活环形最短路径基础距离**替换写死的 `BaseDistance = 1`，确保座位 `2..6` 正常应用武器攻击范围、攻防坐骑与被动距离/范围光环修正（他人间下限 `1`）；
     6. **濒死起点、求药轮询与阵营胜负**：[`HeroKillDamagePlay.cpp:201, 308, 366, 388`](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L201) 与 [`HeroKillEventStack.cpp:318-325, 878-897`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L878) / `HeroKillEventTypes.h:254-257, 329-332`——濒死求药起点直接取合法 `Battle.ActiveSeat`（严禁把座位 `2..6` 回退成 `0`），按逆时针环形求药（默认跳过敌方座位，预留吕雉【鸩杀】破例钩子；落实 `B81` 整轮有回复仍 `≤ 0` 重开新一轮），预算诊断升级为动态座位快照，胜负判定落实“**真人席阵亡立即判我方负并中止一切剩余效果（含死亡专属移牌，B83/C6）**”与“任一阵营全灭判另一方胜”（双座位无阵营演示模式兼容映射 `Seat0Win/Seat1Win/TieDeath`）；
     7. **实体牌派发与虚拟转化默认目标（废除 `1 - Seat`）**：[`HeroKillCardPlayDispatcher.cpp:195`](../../../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp#L195) 与 [`HeroKillVirtualCardConvert.cpp:603`](../../../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp#L603)——彻底移除 `1 - Seat` 硬编码（防止座位 `≥ 2` 得出负数 `-1`）；按具体卡牌/效果规则与座位范围确定目标（无目标自益牌如【无中生有】效果席为 `Seat` 自身，群体锦囊展开全部合法存活目标，单目标牌要求显式指定合法目标座位，可抵消锦囊的抵消询问统一自回合归属者起逆时针覆盖全部存活座位；双人演示无目标抵消用例保持行为兼容）；越界/非法目标座位一律预检拒绝且零副作用；
     8. **全局中断与状态时钟**：同步落实**修订版 B76（攻击/多目标发起者中途阵亡即停，预留单技能豁免标志供荆轲 1 血绝击）**、伤害/体力流失/支付体力三态分离、蓄谋跳整回合与“直到指定角色下回合开始”过点到期时钟及 `B65/B71` 取消边界。
   - **Step 28 必测七人局贯通回归用例**：除非零先手、末席跨环排序、`B132` 回合归属者中途非终局死亡与 `B81` 二轮求药外，新增**七人局（座位 `0..6`）由座位 `6` 发起、座位 `2` 响应的完整贯通用例**——同局验证座位 `6/2` 技能注册、锦囊合法目标、挂起请求与座位 `2` 提交恢复、跨环距离（座位 `6` 到 `2` 存活环形基础距离为 `3`）叠加武器/坐骑/光环修正、濒死求药严格自座位 `6` 起逆时针轮询；另补实体牌与虚拟转化牌默认目标及非法座位（如 `-1`、`7`）零副作用拒绝回归。
3. **Step 30 技能模块前置 SRP 拆分与 Step 33～39 推进路线**：
   - **Step 30** 先将 `HeroKillSkillRegistry.cpp`（982 行）与 `HeroKillSkillExecutor.cpp`（980 行）按注册限次、转化与花色光环、攻防命中与目标转移、主动交互技、受伤濒死与摸弃联动拆分为 5 组高内聚编译单元（内部余量目标 `< 800` 行，项目硬门禁 `1000` 预警 / `1500` 上限），再落地 11 种正式独立辅印；
   - **Step 33 / Step 38** 落地零作弊两档战术 AI 并保留**无头 AI 代控真人席（`bIsHuman = true`）**测试场景，验证队友存活时真人阵亡立即判我方失败终局（`C6`）；**Step 34～37** 落地 6 大主菜单页面、2～7 人环形牌桌与复用 `SettleAndRecordBattleOutcome` 的结算战绩回查；**Step 38～39** 完成千局压测、四类正式清单 100% 签收与 Win64 独立离线包终验。

---

## 证据

1. **Git、引擎环境与测试报告基线事实**：
   - `HEAD` 为 `4bb82e3`，最近已验收代码基线为 Step 25 提交 `9483ed2`（130/130 通过）。本机注册表定位源码版 UE 5.4.3（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，`Build.bat`、`UnrealEditor-Cmd.exe`、`UEPrereqSetup_x64.exe` 均存在）。
   - 工作区挂起的 Step 26 报告 `AutomationReports/Run_20261217_141231_5020b9/index.json` 为 138/138 全过；隔离探针 `Run_20261217_141150_baf1b7/index.json` 复现 `S26-R1-02`（[`HeroKillStorageService.cpp:785, 840`](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L785)）与 `S26-R1-03`（[`HeroKillStorageRecovery.cpp:524, 723-743`](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L524)）5 条失败断言。
2. **第 1、2 轮审核指出的全部源码事实（均已逐行实查确认）**：
   - **存储版本常量、测试与旧版夹具**：[`HeroKillStorageInternal.h:15`](../../../Source/HeroKillData/Private/Storage/HeroKillStorageInternal.h#L15) 与 [`HeroKillStorageService.h:20`](../../../Source/HeroKillData/Public/Storage/HeroKillStorageService.h#L20) 重复定义了版本号 `1`；[`HeroKillS26StorageAndRecoveryTest.cpp:97, 297-324`](../../../Source/HeroKillTests/Private/HeroKillS26StorageAndRecoveryTest.cpp#L297) 与 [`HeroKillS26StorageEdgeAndFaultTest.cpp:156-166, 389-403, 429`](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L389) 含启动与在途两组写死版本号 `1/2` 的测试，且第 389 行由当前库降元数据模拟 `v0`；[`HeroKillStorageRecovery.cpp:463-484`](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L463) 固定检查 V1 十表。
   - **多人关键入口与预览隐患**：[`HeroKillLoadoutValidator.cpp:85-86, 110`](../../../Source/HeroKillData/Private/Storage/HeroKillLoadoutValidator.cpp#L85) 双席同将预览且静默吞错；[`HeroKillEventStack.cpp:427`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L427) 拒绝 0/1 以外响应席；[`HeroKillSkillRegistry.cpp:30, 109, 254, 391`](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L30)、[`HeroKillTrickPlay.cpp:81, 162-164`](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L81)、[`HeroKillDamagePlay.cpp:201, 308, 366, 388`](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L308)、[`HeroKillEquipmentPlay.cpp:237-255`](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L237)、[`HeroKillCardPlayDispatcher.cpp:195`](../../../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp#L195) 与 [`HeroKillVirtualCardConvert.cpp:603`](../../../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp#L603) 均存在两席限定、固定基础距离 1 或 `1 - Seat` 默认目标。
3. **单文件行数精确核查（按换行符数 `+1` 编辑器末行口径，159 个手写源码文件）**：
   - 全仓最长前 10 文件依次为：`HeroKillS19ARegressionTest.cpp`（993 行）、`HeroKillSkillRegistry.cpp`（982 行）、`HeroKillSkillExecutor.cpp`（980 行）、`HeroKillS19BFuzzTest.cpp`（950 行）、`HeroKillEventStack.cpp`（910 行）、`HeroKillS02GameDataFixturesTest.cpp`（892 行）、`HeroKillS25SealRuntimeGatesTest.cpp`（867 行）、`HeroKillS19AHardeningTest.cpp`（863 行）、`HeroKillStorageService.cpp`（842 行）、`HeroKillStorageRecovery.cpp`（821 行），达 `1000` 预警或 `1500` 硬上限为 `0`。

---

## 未核实

1. **手游实机复核清单（146 项 + `B202`）对事件时序的潜在影响**：首版已按用户确认口径及本提案第 1 节锁定的首版星级/配表定稿，无需等待手游实测即可实施；未来若复核发现纯数值/星级/牌面差异仅调 JSON 即可，若涉及事件时序差异则同步微调对应处理器并补回归。
2. **V2 迁移实机耗时、7 人局 39 英雄千局压测耗时与内存峰值**：待 Step 27、Step 33 与 Step 38 实编译运行留证。
3. **桌面窗口多分辨率/DPI 渲染与干净 Windows x64 机器离线演练**：待 Step 34～37 与 Step 39 实机验证（无独立干净物理机/虚拟机时如实记入 `CRDocs/DEFERRED.md`）。

---

## 建议顺序

保留已验收的 **Step 01～25（含 19A、19B）** 不变，后续按以下 **14 步（Step 26 ～ Step 39）** 推进（**首次获准实施仅执行 Step 26，测完即停待审**）：

### 第六阶段（续）：持久化地基收口、分版本迁移与夹具经济/结算事务（Step 26 ～ Step 27）

- **Step 26｜收口挂起的 `SQLiteCore` 存储地基两项 P1 与第 4 轮 L2 复审（Review Tier: `L2`）**
  - 先按 `CRDocs` 规则归档 Step 26 第 1 轮记录；仅外科式修复 `S26-R1-02` 与 `S26-R1-03`，将两条探针反例转正纳入 `HeroKill.S26.*`，通过第 4 轮 `L2` 复审后独立提交并停下候审。
- **Step 27｜V1→V2 分版本数据库迁移、全覆盖版本回归、隔离夹具经济/商店/调试服务与 `BattleId` 幂等结算发奖事务（Review Tier: `L2`）**
  - 统一 `CurrentSchemaVersion = FHeroKillStorageService::SupportedSchemaVersion (2)` 单一真值源；扩展英雄性别/阵营、主印 `Star (1..5)` 与 `bInnateExclusive`、辅印 `1..5 星 × 1..50 级` 阈值公式、星级槽位/等级上限/主印禁重自带技能/辅印跨星禁叠装校验及经济配表 JSON 加载（非法引用整批拒载且旧快照不变）。
  - 在独立编译单元实现 V2 迁移与 `GetExpectedTablesForVersion` 分版本体检恢复（只读保留 V1 旧表不臆造发印、保留 `GameSettings` 与旧战绩、`StarterGrantApplied` 单次幂等、提供 `QueryNextBattleId()`）；全面动态化 `HeroKillS26*` 启动与在途两组高版本测试的 SQL、`PRAGMA` 与断言（`SupportedSchemaVersion` / `+1`），并用**纯 V1 十表建库夹具**（不含任何 V2 新表/列）覆盖 `v0/v1 → v2` 迁移、仅剩 V1 快照恢复、迁移失败原档可读、重启不重发、V2 缺表拒收、启动与在途均拒 V3 且数据和备份不变；实现隔离夹具驱动的养成/拆印/商店/虚拟配装/B30 调试与 `SettleAndRecordBattleOutcome` 单事务幂等结算（含失败重试、主库已提交但备份失败、败局与两类平局零奖零扣费、模拟局隔离存档），通过 `HeroKill.S27.*`。

### 第七阶段：多人全链路核心、106 张正式牌库、39 英雄全目录联验与战术 AI（Step 28 ～ Step 33）

- **Step 28｜扩展 `HeroKillCore` 至 2～7 人双阵营全链路、多人响应/距离/默认目标改造与配装预览双轨兼容（Review Tier: `L2`）**
  - 按非穷举清单彻底清扫全仓双席/模 2/固定距离 1/`1 - Seat` 默认目标假设（涵盖对局开局、轮转与 `CompletedRounds`、挂起响应席校验、技能注册与排序、锦囊目标与多层抵消、存活环形最短距离与装备光环、濒死起点与 `B81` 轮询、实体与虚拟转化默认目标、阵营胜负与真人即死终局、修订版 B76、三态体力变化、跨回合过点时钟与 `B65/B71` 取消边界）；重构 `HeroKillLoadoutValidator` 消除双席同将预览静默吞错，保留演示 `DuplicatePolicy` 与 `S24/S26` 孤儿诊断兼容。
  - `HeroKill.S28.*` 必测：**七人局（座位 `0..6`）座位 `6` 发起、座位 `2` 可响应的完整贯通用例**（技能注册、锦囊目标、挂起恢复、跨环距离与装备/光环修正、求药自座位 `6` 起算）、实体与转化默认目标及非法座位（`-1`/`7`）零副作用拒绝、非零先手、末席跨环排序、`B132` 回合归属者中途非终局死亡、`B81` 二轮求药、正式禁重与独立辅印无主印生效。
- **Step 29｜落盘 106 张正式实体牌表（`♠26/♣26/♥27/♦27`）、12 种锦囊与 17 件装备完整机制（Review Tier: `L2`）**
  - 落盘正式 106 张牌表（基本 53 + 锦囊 36 + 装备 17，保留 `demo_*`）并登记 `CardsManifest.md`；核销全部 3 基本牌、12 锦囊（含借刀夺武、五谷钩子、休养全满血禁发、手捧雷黑桃 `2～9` 及绕场无合法接收者留回原主且本判定阶段停手）与 11 种共 17 件装备（玉如意逐独立闪判 1 次、芦叶枪一红一黑=无色杀、虎符模拟移出验次、鱼肠剑、龙鳞刀、盘龙棍、博浪锤禁弃自身、狼牙棒空手锁目标、霸王弓拆实体马、攻防坐骑），通过 `HeroKill.S29.*`。
- **Step 30｜技能子系统防超限（SRP）模块化拆分与 11 种正式独立辅印全量落地（Review Tier: `L2`）**
  - 按五大职责拆分 `HeroKillSkillRegistry.cpp`（982 行）与 `HeroKillSkillExecutor.cpp`（980 行）（内部目标 `< 800` 行）；落盘并登记全部 11 种正式独立辅印（精准破双盾、红/黑杀盾整张免杀且无色杀跳过、强化原伤 `+1` 不重入杀之贪、杀之贪、吸血仅攻击杀掉血且满血跳过、杀之卸/伤之卸/伤之仇仅限【杀】实际伤且卸印只弃装备区 1 张、狼烟/万箭整张威力 `+1`），通过 `HeroKill.S30.*`。
- **Step 31｜正式落地第 01～20 名英雄（时迁至铁木真：32 技能 / 30 主印 + 2 原生专属）（Review Tier: `L2`）**
  - 落盘并登记前 20 名英雄、32 技能与 30 种主印（含时迁轻敏 1/飞贼 2/神偷 3 星、林冲豹头 4 星、小乔天香 5 星冻结值，秦琼【门神】与李白【谪仙】原生专属，荆轲 `B289` 1 血绝击特例），通过 `HeroKill.S31.*`。
- **Step 32｜正式落地第 21～39 名英雄（张飞至扁鹊：28 技能 / 25 主印 + 3 原生专属）、五大全局特例与正式新档/全目录商店联验（Review Tier: `L2`）**
  - 落盘并登记后 19 名英雄、28 技能与 25 种主印（吕雉【鸩杀】、商鞅【变法】、虞姬【诀别】原生专属）；核销五大防崩坏特例（5 原生专属禁主印、B76 死停+绝击、B414 奸雄唯一触发妙计、B367 疏财空手禁强运、B426 吕雉回春禁毒）；补跑基于正式 `Content/GameData/` 的 39 人 1 星 1 级空配装新档初始化、55 主印 + 11×5 档辅印（110 商品）直购回读及 5 例专属排除联验，通过 `HeroKill.S32.*`。
- **Step 33｜实现零作弊两档战术启发式 AI（简单 / 标准）与代控真人席多人完赛验证（Review Tier: `L2`）**
  - 构建物理隔离暗牌与牌堆顶的 `FHeroKillAiVisibleView`，实现仅消费 `AI` 随机流的简单/标准两档认阵营启发式决策器；无头验证 AI 代控真人席在队友存活时真人阵亡立即判负（`C6`）与 2～7 人全池自动完赛，通过 `HeroKill.S33.*`。

### 第八阶段：UE5 桌面养成与多人对战界面（UMG / Slate）（Step 34 ～ Step 37）

- **Step 34｜搭建 `UHeroKillSessionSubsystem` 全链路桥接、D3D11/D3D12 兼容、主菜单 6 大路由与游戏设置页（Review Tier: `L2`）**
  - 配置双 RHI、中文字体与 DPI 缩放；建立统一托管正式快照、V2 存档、基于 `QueryNextBattleId()` 单调递增的 `BattleId` 分配器与 AI 倍速调度的 `UHeroKillSessionSubsystem`；落地主菜单 6 大路由与设置持久化，通过 `HeroKill.S34.*` 与有窗口实机核验。
- **Step 35｜实现「英雄养成与配印（B61）」「仓库与宝具商店」「开发调试台（B30）」三大局外页面（Review Tier: `L2`）**
  - 完成 39 英雄全字段/元神材料缺口/星级槽位/概率与冲突展示、升级升星、拆卸元宝费确认与原子装卸替换、无限背包归属筛选、110 商品金币/元宝直购及 B30 开发调试台界面，通过 `HeroKill.S35.*`。
- **Step 36｜实现「2～7 人战前配置房间（含 C9 快捷预设与 E3 折叠种子）」与环形牌桌暗牌脱敏全局视图（Review Tier: `L2`）**
  - 完成 1 真人 + 1～6 电脑战前房间（阵营、英雄禁重、AI 难度与虚拟配印、一键预设与上局记忆、折叠种子框）及 2～7 人环形牌桌（友/敌电脑暗手牌严格全隐藏），通过 `HeroKill.S36.*`。
- **Step 37｜实现局内完整交互、实时中文战报、AI 倍速、复用唯一幂等事务的终局结算回查与「战绩统计页」（Review Tier: `L2`）**
  - 打通目标高亮、防连点确认、暗拼点/猜花色/五谷选牌/舍身分配面板、`1x / 2x / 瞬时` 倍速与脱敏实时中文战报树；终局复用 Step 27 `SettleAndRecordBattleOutcome` 唯一幂等事务，补重启后新局 `BattleId` 不与 V1/V2 历史记录相撞回归及战绩统计回查页，通过 `HeroKill.S37.*`。

### 第九阶段：千局压测、正式清单 100% 签收与 Win64 离线发布（Step 38 ～ Step 39）

- **Step 38｜执行 1000 局 2～7 人（含 AI 代控真人席）全英雄/全印压测、确定性重放与四类正式清单 100% 签收（Review Tier: `L2`）**
  - 固定种子集连续驱动 `1,000` 局 2～7 人不对称阵营（含 AI 代控真人席）自动对局（`0` 崩溃、`0` `BudgetExceeded`、`0` 泄漏，抽样重放 100% 逐事件一致）；严格排除 `DEMO/PENDING` 条目，核验四类正式清单（106 牌、39 英雄、60 技能、55 主印 + 11 辅印）自动化覆盖率 100% 零失败，输出签收报告。
- **Step 39｜执行 UE5 Win64 `BuildCookRun` 独立打包、干净环境离线故障演练与端到端玩家闭环终验（Review Tier: `L2`）**
  - 产出排除 `HeroKillTests`、带 `NonUFS` `GameData/`、`UEPrereqSetup_x64.exe` 与启动前自检及 `-d3d11` 入口的 Win64 独立目录包；执行 L2 离线故障演练并脱离编辑器走通「新档初始化 → 商店购印与升星升级配印 → 2～7 人指定种子对战 → 获胜幂等发奖落库 → 重启回查存档与战绩统计」全链路终验。

---

## 明确不做

1. **不做玩家菜单内的「自定义牌组编辑页」与「独立概率模拟实验室 UI 页」**（保留 `HeroKillTests` 无头 10 万次 `5σ` 统计门禁）。
2. **不向开放主印池或商店放入 5 例原生专属技能的主印**（门神、谪仙、鸩杀、变法、诀别），**也不将 `DEMO/PENDING` 条目充抵 Step 38 正式 100% 覆盖率**。
3. **不在 V1→V2 迁移时从旧 `HeroLoadouts` 凭空臆造宝具实例或任选配装，也不把终局发奖与战绩落库拆成两笔独立事务**。
4. **首版不做闯关大地图、抽卡卡池、碎片合成、万能元神消耗界面、联网账号内购与断局续玩**。
5. **不引入 GAS 或庞大第三方库，不在 `HeroKillCore` 引入 `UObject`/`UWorld`/SQLite/路径依赖，不新建 `Utils`/`Helper` 垃圾桶类伪拆分大文件**。

---

## 对上一轮审核的处理

### 第 1 轮已闭合项（完整保留）
- **`003-R1-01`（机制与正式全目录验收解耦及 4 枚待核主印首版拟值）— 已闭合保留**（见「建议决定 1」与「建议顺序 Step 27 / 30～32 / 38」）。
- **`003-R1-04`（战绩落库与胜利发奖共用 `BattleId` 单事务幂等入口）— 已闭合保留**（见「建议决定 2.3」与「建议顺序 Step 27 / 37」）。
- **行数勘误（159 文件按换行符数 `+1` 编辑器末行口径）— 已闭合保留**（见「证据 3」）。

### 第 2 轮残余意见逐条补正
1. **`003-R1-02`（Step 27 启动与在途高版本测试漏改、版本常量双定义及纯 V1 夹具边界）— 采纳**
   - **依据**：实查确认 [`HeroKillS26StorageAndRecoveryTest.cpp:297-324`](../../../Source/HeroKillTests/Private/HeroKillS26StorageAndRecoveryTest.cpp#L297) 另有写死版本 `2` 的启动高版本测试（在 V2 已登记时执行原 SQL 会触发主键冲突 `UNIQUE constraint failed`），[`HeroKillStorageInternal.h:15`](../../../Source/HeroKillData/Private/Storage/HeroKillStorageInternal.h#L15) 与 [`HeroKillStorageService.h:20`](../../../Source/HeroKillData/Public/Storage/HeroKillStorageService.h#L20) 重复定义了版本号，且 [`HeroKillS26StorageEdgeAndFaultTest.cpp:389`](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L389) 由当前库降元数据模拟 `v0` 在升 V2 后会混入 V2 新表。
   - **提案改动位置**：在「建议决定 2.2」、「证据 2」与「建议顺序 Step 27」取消行号白名单，要求全量动态化启动与在途两组高版本测试的 SQL、`PRAGMA` 与断言（`SupportedSchemaVersion` 与 `+1`）；令 `HeroKillStorageInternal::CurrentSchemaVersion` 统一引用 `FHeroKillStorageService::SupportedSchemaVersion`；明确旧版迁移夹具须由**独立的纯 V1 十表建库助手**生成（不含任何 V2 新表/列），验收实证 V2 正常打开、启动与在途两条路径均拒 V3 且主库数据与备份字节不变。
2. **`003-R1-03`（Step 28 非穷举全链路多人入口补全、默认目标废除 `1 - Seat` 及七人局贯通用例）— 采纳**
   - **依据**：实查确认 [`HeroKillEventStack.cpp:427`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L427)、[`HeroKillSkillRegistry.cpp:254, 391`](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L254)、[`HeroKillTrickPlay.cpp:81`](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L81)、[`HeroKillDamagePlay.cpp:308`](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L308)、[`HeroKillEquipmentPlay.cpp:237-255`](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L237)、[`HeroKillCardPlayDispatcher.cpp:195`](../../../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp#L195) 与 [`HeroKillVirtualCardConvert.cpp:603`](../../../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp#L603) 均会阻断座位 `2..6` 正常参与多人对局或产出非法 `-1` 目标。
   - **提案改动位置**：在「建议决定 3.2」、「证据 2」与「建议顺序 Step 28」将“全仓 9 处”改为**非穷举清扫清单**，把上述全部挂起响应、技能注册、锦囊目标、濒死起点、装备跨环距离及实体/转化默认目标（废除 `1 - Seat`）统一纳入 Step 28；新增**七人局（座位 `0..6`）由座位 `6` 发起、座位 `2` 响应的完整贯通用例**（覆盖技能注册、锦囊目标、挂起恢复、跨环距离与装备/光环修正、求药自座位 `6` 起算），并覆盖实体与转化默认目标及非法座位（`-1`/`7`）零副作用拒绝。
3. **非阻塞建议（重启后新局 `BattleId` 不与历史 V1/V2 战绩主键相撞）— 采纳**
   - **依据**：`SettleAndRecordBattleOutcome` 按 `BattleId` 幂等去重，若重启后 `BattleId` 从 `1` 重新分配会撞上历史记录导致新局被误判已结算。
   - **提案改动位置**：在「建议决定 2.3」与「建议顺序 Step 27 / 34 / 37」新增 `QueryNextBattleId()`（取 `MAX(BattleId) + 1`）并由子系统单调递增分配，在 Step 37 补重启防撞号回归。
