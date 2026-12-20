# HK-CORE-003 第 1 轮独立审核

- **Review Tier**　`L2`（中等级）
- **审核方／日期**　Codex · 2026-12-20
- **结论**　`CHANGES_REQUESTED`，交 Antigravity 修订。保留 Step 26 首次停点和 14 步编号。

## 本轮核对了什么

- **需求与决定**　对照[本轮提案](PROPOSAL.md)、[A～E 纪要](../../../.claude/contexts/requirements-2026-12-18.md)、[已采纳决定](../../DECISIONS.md)、[旧计划](../../../.claude/Plan.md)、[清单规范](../../../docs/ManifestSchema.md)及 [Step 26 复审](../../../CRDocs/REVIEW.md)。范围为 Step 26～39 的依赖、兼容性与验收，不代替代码复审。
- **本机检查**　Windows x64、PowerShell，HEAD 为 `4bb82e3`。检查 Git 工作区、工程依赖、`Content/GameData`、`Source` 下 Core、Data、Tests 的座位、配装、版本及恢复调用点，核对 `Tools/Scripts/RunHeadlessTests.bat` 和 `Ue5Tool.py`。执行 `python -B Tools/Scripts/Ue5Tool.py locate`，注册表定位到 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，版本 5.4.3，构建脚本、命令行编辑器和 `Engine/Extras/Redist/en-us/UEPrereqSetup_x64.exe` 均存在。
- **历史证据**　[Step 25 归档](../../../CRDocs/archive/2026-12-17_Step25_跨来源四象限联动与等价辅槽交换审核/INDEX.md)记录 130/130，收口提交 `9483ed2`。解析本机 `AutomationReports/Run_20261217_141231_5020b9/index.json` 得 138 个不同用例全过，含 S26 八项和 S19B Fuzz。同期 `Run_20261217_141150_baf1b7/index.json` 的独立探针有五条失败断言。两组均为已有报告。

## 属实

- **Step 26 应先收口**。[重置尾部](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp#L840)直接返回新库初始化结果。[备份创建](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L531)可接受预期旧版，但恢复候选及临时副本在第 729、743 行均要求 `Valid`。两项 P1 与探针相符。赞同先归档 CRDocs 第 1 轮，只修 `S26-R1-02/03` 并补两条回归，独立复审后再升版。
- **改造方向有依据**。[开局与配印数组](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L59)、[轮末判断](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L107)限双座位。[英雄定义](../../../Source/HeroKillCore/Public/Heroes/HeroKillHeroDefinition.h)缺性别，[品质表](../../../Source/HeroKillCore/Private/Seals/HeroKillSealDefinition.cpp#L66)上限为 3/5/7/10，[主印冲突检查](../../../Source/HeroKillCore/Private/Seals/HeroKillSealLoadout.cpp#L101)只比较其他主印。赞同保留演示夹具、AI 先于牌桌、六入口及无头概率门禁。B438 的 53+36+17 与 B439 的 26+26+27+27 均为 106。

## 不成立或说重了

**003-R1-01｜Step 27 的全目录验收早于正式数据。** 当前只有七份 `demo_*.json`。[整批加载器](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L37)分别读取英雄、技能和印。提案要求 Step 27 初始化 39 英雄并加载 55+11 商店，正式定义却在 Step 30～32 才落盘。纪要 B134、B148 仍写星级待核，D7 又以星级决定币种。需求收官不能证明每个商品已有可用参数。

最小修正为 Step 27 用隔离夹具验收建档、交易、调试和非法引用整批拒绝。Step 30～32 随内容登记稳定 ID，Step 32 补正式新档 39 人一星一级空装、55 主印及 11 种辅印各五星档的全量直购与回读，排除五例专属。列明待核星级的首版拟值及确认节点，DEMO/PENDING 不计入 Step 38。无需等待手游复测。

**非阻塞勘误**　扫描 Git 跟踪及未忽略的 `Source/`、`Tools/` 五类手写源码共 159 个。按换行数加一计编辑器末行，最长 993，Registry/Executor 为 982/980，提案按内容行计少一。拆分合理，低于 800 行是提案目标，项目门禁仍为 1000 预警、1500 上限。

## 遗漏

**003-R1-02｜Step 27 缺 V1 数据去向与分版本恢复验收。** 本轮从 [V1 DDL](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp#L243) 提取十条建表语句，在 Python SQLite 3.50.4 内存库执行，同一 HeroId 写入两个不同 LoadoutId 均成功。槽表只有方案、槽号、类别、分类槽号、印 ID 和等级，无法还原唯一实例和星级。[体检](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L463)还在判定升级前固定检查 V1 十表。直接替换必需表集合可能把健康 V1 判坏，沿用旧集合又无法验证 V2 新表。

建议保留旧方案只读可追溯，不凭空发印或任选一套，明确设置、旧战绩及首次福利的迁移策略。按源版本验证主库和备份。用真实 V1 结构测双方案升级、仅剩 V1 快照恢复、迁移中途失败原档可读、重启不重复赠送、V2 缺表拒收和更高版本拒写。[S26 版本断言](../../../Source/HeroKillTests/Private/HeroKillS26StorageAndRecoveryTest.cpp#L97)写死 1，[在途升版测试](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L158)以 2 代表未来版本，第 429 行仍断言升至 1。保留旧版夹具，活动版本断言改用当前版及当前版加一，保留原测试名和保护语义。

**003-R1-03｜Step 27～28 的禁重规则会影响旧预览和多人结算。** [配装预览](../../../Source/HeroKillData/Private/Storage/HeroKillLoadoutValidator.cpp#L85)把同一英雄放到两席，只在开局成功时填诊断。全场禁重后可能静默返回空诊断，违反 [S26 孤儿断言](../../../Source/HeroKillTests/Private/HeroKillS26LoadoutValidationAndManifestTest.cpp#L339)。同文件第 265～270 行还要求演示策略允许同印双槽。明确正式与演示规则入口，预览复用绑定逻辑或构造合法异将，初始化失败须可见。验证正式重复拒绝、独立辅印无主印可生效及演示诊断保留。

Step 28 同步处理 [技能排序与遍历](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L30)的模 2 和第 109 行两席循环、[辅印](../../../Source/HeroKillCore/Private/Seals/HeroKillSealRuntime.cpp#L37)、[技能效果](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L287)、[伤害](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L201)及[胜负](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L878)，不能等 Step 30。用非零先手、末席触发、回合归属者中途死亡但未终局、B81 有回复再问一圈验证顺序和轮数。Step 33/38 另保留 AI 代控真人席的场景，验证队友仍在时真人阵亡即负。

**003-R1-04｜Step 27、37 的发奖和战绩缺共用提交边界。** 提案分别写胜利发奖和历史幂等。若奖励先提交、历史写入失败，重试仍可能发两次。Step 27 定义以 BattleId 去重的结算事务，Step 37 接入同一入口，战绩、参与者、行动、统计、余额、材料、元神和掉印一起提交或回滚。固定一次掉落结果，重试不得重抽。验证重复回调、写入中途失败后重试、主库已提交但备份失败、重启回查均只记一局且只发一次。按 D6/D7 验证败局无奖、两种平局无奖无扣费，模拟局隔离真人存档。

## 顺序

保留编号，调整验收归属。26 两项恢复修复并停审 → 27 分版本迁移、夹具经济与结算事务 → 28 多人核心及预览兼容 → 29 固定牌库与装备 → 30 技能拆分和辅印 → 31 前 20 英雄 → 32 后 19 英雄及正式建档、全目录联验 → 33 双档 AI 与代控完赛 → 34 子系统、路由与设置 → 35 养成、仓库商店与调试 → 36 房间及牌桌 → 37 交互、战报与结算回查 → 38 千局、重放和四清单签收 → 39 离线打包与端到端验收。

## 未核实

本轮做了源码、脚本、文件与历史报告核对及内存 SQL 验证，未重编 UE、重跑无头或故障探针，未访问真实玩家库。V2 迁移、正式数值、千局耗时、窗口与干净机发布包均待后续实测。实机差异能否仅改 JSON 取决于是否改变事件时序。

## 结论

`CHANGES_REQUESTED`。四项均影响正常路径或可重复验收。提案方保留第 1 轮快照后，逐项回应并提交第 2 轮 L2。用户明确采纳前继续冻结业务源码和执行计划。
