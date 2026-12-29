# Seals 模块上下文

## 2026-12-29 Step M6 切流终审通过

[M5 第 9 轮复评](../../CRDocs/archive/2026-12-26_StepM5_第7至9轮整改与单机口径独立复审通过审核/REVIEW.md) 与 [Step M6 第 4～6 轮终审](../../CRDocs/archive/2026-12-29_StepM6_第4至6轮整改切流与终审通过审核/REVIEW.md) 均已 **`APPROVED`**。旧核（含旧 `HeroKillSealLoadout.cpp` / `HeroKillSealBinding.cpp` / `HeroKillSealRuntime.cpp`）已随 M6 彻底拆除，主辅印装配、绑定与运行时求值现统一收口在 `Kernel/`（`HKLoadoutAssembly`、`HKLoadoutEvaluation`、`HKLoadoutFlow`、`HKSealLinkage`、`HKProbabilityRuntime`、`HKBattleFlowAuditRecords`）及纯值/校验底座 `HeroKillSealDefinition` / `HeroKillSingleHeroLoadout`。117 锁级、118 来源锚点、122/126 嵌套预算、124 前后段（含 `7A` 演示同名辅印）、125 攻防四组合与死亡、127 转化杀距离与目标上限、129 截零、`P02` 放弃/取消/`ConditionSkipped` 漏斗正式落库冷读及 D04 跨层持久化已全部核销。

**009-R2-N2**　同实例跨入口共用额度，按发动、按成功和抽样前锁定分别对照。[两项 P2](../../CRDocs/DEFERRED.md) 未修复。03 待玩家和 AI 接入核目标映射，30F 验正式群攻独立辅印。10 待概率工具维护时核强制成功标记。出现正式影响立即重评。

## 2026-12-20 需求对齐 100% 收口

详见[需求对齐纪要（A～E 全组收官）](requirements-2026-12-18.md)。首版宝具系统正式定稿：
- **槽位与成长**：按英雄星级（1～5 星）最高解锁 **2 主 2 辅**，每位英雄只保留一套实际配装；英雄等级（1～50）仅限制可装辅印等级（已装辅印不可升过持有者等级）。辅印 1～5 星 1 级基础概率依次 `5%/10%/15%/20%/30%`，每级 `+1%`（2～35 级耗金币、36～50 级耗元宝）。
- **主印（55 种）与原生专属（5 例）**：39 名英雄共 60 个独立技能，扣除 **5 例原生专属不开放主印**（秦琼【门神】、李白【谪仙】、吕雉【鸩杀】、商鞅【变法】、虞姬【诀别】）后共 **55 种可装备主印**（固定星级、无等级、禁同名重复与禁重英雄自带技能，跨英雄按实际持有者读取固有属性）。`HK-CORE-003` 已正式采纳首版拟值：**时迁【轻敏】1 星、【飞贼】2 星、【神偷】3 星、林冲【豹头】4 星**（连同 `B202` 天香 5 星及纪要暂定星级在 Step 31～32 正式冻结落盘）。
- **辅印（11 种全部独立可装）**：杀之贪、精准、强化、吸血、杀之卸、伤之仇、伤之卸、黑杀盾、红杀盾、狼烟、万箭均**独立可装备、不依附特定主印**（同种含异星禁叠装，不同种自由叠加独立判定，等价换槽结果零差异；B63 依附联拆机制留作扩展能力）。关键专项已全部落定：精准破双盾、红黑杀盾整张免杀（芦叶枪一红一黑无色杀绕过双盾）、强化原伤 `+1` 不重入杀之贪、吸血仅限攻击杀掉血且满血跳过不判、伤之仇/伤之卸/杀之卸仅限【杀】实际掉血且卸印只弃装备区 1 张牌。
- **库存、商店、预览兼容与实施排期**：真人独占无限背包唯一实例（`HeroEquippedSeals.SealInstanceId UNIQUE` 硬防一印多装；正常模式按被拆宝具 1～5 星收元宝拆印，调试页免费且共用存档）；宝具商店支持全部 55 种主印与 11×5 档辅印（共 110 商品）直购（1～3 星金币、4～5 星元宝）；电脑使用独立虚拟配装并遵循同等合法性校验。按 [HK-CORE-004](../../PlanDocs/HK-CORE-004/STATUS.md)，Step 27 先由 Core 统一单将养成态、正式与演示双模式校验及诊断，预览不启动虚构双人局，Data 另验库存和交易。保留演示同印双槽与孤儿诊断。28～28B 分步拆分技能职责，转移后重算防御与强命标记；30 复核拆分并落地 11 辅印，31～32 以正式英雄和 110 商品联验。下文记录已验收演示基线。

## 已验收基线

Step 23（114/114）、Step 24（121/121）与 Step 25（130/130）均已通过 L2 独立复审、完成独立 Git 提交并归档至 `CRDocs/archive/`。[Step 25 归档](../../CRDocs/archive/2026-12-17_Step25_跨来源四象限联动与等价辅槽交换审核/INDEX.md)

- `HeroKillCore/Public/Seals/` 与 `Private/Seals/` 承载主辅印定义、等级、作用域、来源锚点、槽位装配、绑定诊断与运行时修正解析。
- Step 24 已闭环槽位容量/类别/英雄限制/互斥/同名策略、主印换级确认锁定、孤儿辅印 `Inactive: TargetSkillMissing` 诊断及 `S19B-D01` 双点实时来源校验。
- Step 25 已闭环辅印 `NumericParam`（含 `Distance`/`TargetCount` 及共用处理器消费判定 `DoesEffectConsumeNumericParam`）、`QuotaCostCondition`（限次/费用/条件替换与追加，含正式杀响应强制加费隔离）与 `AppendedSubEffect`（独立父子事件、嵌套挂起延后恢复与跨响应预算）的运行时结算，以及跨来源四象限/阵亡联动与等价辅槽交换不变性（9 项 `HeroKill.S25.*` 全过）。

## Step 26～27 联动接口

- Step 26 持久化 `HeroLoadouts` 与 `LoadoutSeals`（`(LoadoutId, SlotIndex)` 唯一约束）后，回读已存配装方案须重走当前静态数据与 `HeroKillSealLoadout` 校验（英雄、印 ID、等级、互斥及缺失引用精确到槽位，保留原方案供用户修复）。
- Step 27 已落地 `HeroKillSingleHeroLoadout.*`（正式/演示双模式单将校验与独立辅印诊断，供预览/AI/Data 校验/开局四入口复用）、V2 `HeroEquippedSeals.SealInstanceId UNIQUE` 唯一实例装卸、养成经济/商店/B30 调试及双人非模拟 `BattleId` 幂等单事务结算。
- 配装与失效校验仍由 `HeroKillCore/Seals` 与 `HeroKillData` 分工承担，数据库读写与备份恢复严格收口在 `Source/HeroKillData/{Public,Private}/Storage/`。

## 006 原子时刻接入（2026-12-22 已采纳，正式对象后续复验）

28C-03 将主印授予技能、独立辅印、装备与原生/状态统一接入全场事实匹配，持有者、事件参与者、效果目标分开，来源世代与锚点实时重验。28C-04 机会去重、强制/可选顺序独立于装配槽。28C-05 主效果与附加效果都要保存索引、提交与等待状态，子树结清后继续；原 S25 追加子效果及 S21 旧限制累计回归。28C-11 使用共用概率及漏斗机制，仅有效独立机会判定，挂起结果不重掷。正式 11 组 55 档辅印按已采纳 005 Step 30A～30F，55 主印按 31A～32J 实接，32K 验 110 商品与建档回读；映射按 [006](../../PlanDocs/HK-CORE-006/MAPPING.md) 和 [005 TRACE](../../PlanDocs/HK-CORE-005/TRACE.md) 正式复验。30A/31A/32A 预期全集与闭合实际子集分账，31J 冻结前批，32J 核完整 67 技能定义。作用域、等级、绑定、库存及数据职责延续已验收机制。

## 相关入口

- `HeroKillSingleHeroLoadout.*`：正式/演示双模式单将配装校验与跨作用域诊断（Data/Core/预览/AI 共用）。
- `HKLoadoutAssembly.*` / `HKSealLinkage.*`：统一内核候选配装、槽位原子提交、主印等级、来源锚点与孤儿绑定诊断。
- `HKLoadoutEvaluation.*` / `HKLoadoutFlow.*`：只读确定性生效定义求解（`(Priority 降序, SourceKey 升序, ModifierId 升序)`）、三类辅印修正汇总与多窗口运行时结算。
- `HKProbabilityRuntime.*` / `HKBattleFlowAuditRecords.*`：七级概率漏斗、`P02` 放弃/取消/`ConditionSkipped` 记账与战绩落库对齐。
- `HeroKillS24SealLoadoutTest.cpp` / `HeroKillS25CrossSourceAndSwapTest.cpp` / `HeroKillS25SealRuntimeGatesTest.cpp` / `HeroKillM6Batch7AuditTest.cpp`：Step 24/25 与 M6 回归夹具；Step 26 见 `HeroKillS26LoadoutValidationAndManifestTest.cpp`、`HeroKillS26StorageAndRecoveryTest.cpp` 和 `HeroKillS26StorageEdgeAndFaultTest.cpp`；Step 27 见 `HeroKillS27ProgressionAndMigrationTest.cpp` 与 `HeroKillS27EconomyAndSettlementTest.cpp`。
