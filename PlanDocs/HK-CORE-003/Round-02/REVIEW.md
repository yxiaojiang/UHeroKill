# HK-CORE-003 第 2 轮独立复审

- **Review Tier**　`L2`（中等级）
- **审核方／日期**　Codex · 2026-12-20
- **结论**　`CHANGES_REQUESTED`。四项中两项方案已闭合，两项需补正。保留 Step 26 首次停点和 14 步编号。

## 本轮核对了什么

对照[第 1 轮审核](../Round-01/REVIEW.md)、[第 1 轮提案](../Round-01/PROPOSAL.md)与[第 2 轮提案](PROPOSAL.md)逐项检查正文、顺序及验收。第 1 轮审核快照与原稿去除链接目标后正文一致。依据为[已采纳决定](../../DECISIONS.md)、[需求纪要](../../../.claude/contexts/requirements-2026-12-18.md)的 B81、B132、B134、B148、C6、D6/D7、E4 及[清单规范](../../../docs/ManifestSchema.md)。

本机 Windows x64、PowerShell，HEAD `4bb82e3`，含挂起的 Step 26。检索 `Source/HeroKillCore` 座位校验、循环、默认目标及距离，核查 `Source/HeroKillData` 存储与预览、`Source/HeroKillTests/Private/HeroKillS26*` 版本及配装断言。执行 `python -B Tools/Scripts/Ue5Tool.py locate` 定位 UE 5.4.3 于 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，构建脚本、命令行编辑器和 `Engine/Extras/Redist/en-us/UEPrereqSetup_x64.exe` 存在。

## 属实

| 上轮编号 | 复核结果 | 第 2 轮处理及依据 |
| --- | --- | --- |
| `003-R1-01` | 方案已闭合 | 建议决定 §1 和 Step 27/30～32/38 已分开机制与内容验收。当前仅七份演示 JSON。Step 27 用隔离夹具，Step 32 验 39 人初始空装、55 主印和 11×5 档辅印共 110 个商品的直购回读，排除五例专属。演示及待定项不抵正式覆盖。轻敏、飞贼、神偷、豹头依次 1、2、3、4 星均为本轮拟值，待用户采纳。 |
| `003-R1-02` | 部分闭合 | §2.2 和 Step 27 已明确旧方案只读保留、设置战绩继承、一次福利、按源版本验表及六类迁移恢复回归。限定修改的测试行遗漏启动时高版本保护，详见下文。 |
| `003-R1-03` | 部分闭合 | §3.1～3.3 已处理[同将预览](../../../Source/HeroKillData/Private/Storage/HeroKillLoadoutValidator.cpp#L85)、失败显式诊断、演示同印策略及独立辅印。Step 28 补非零先手、末席排序、B81/B132，Step 33/38 补代控真人席。双席清单仍遗漏关键入口。 |
| `003-R1-04` | 方案已闭合 | §2.3 与 Step 27/37 已统一结算入口。按 BattleId 去重、固定掉落、战绩四表与经济变动同事务，涵盖失败重试、主库已提交但备份失败、败局和两种平局、模拟隔离。与[现有战绩主键](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp#L251)相容。 |

行数勘误已核实。按 Git 跟踪和未忽略的 `Source/`、`Tools/` 五类手写源码换行数加一复算 159 个文件，最长 993 行，技能注册与执行分别 982、980 行。前十项吻合，800 行为内部目标。

## 不成立或说重了

**003-R1-02｜Step 27 只改 §2.2 列出的行仍会破坏 S26。** [启动拒写测试第 297～323 行](../../../Source/HeroKillTests/Private/HeroKillS26StorageAndRecoveryTest.cpp#L297)另有一次写死的未来版本插入、`user_version` 赋值、发现版本、支持版本和回读最大版本断言。提案第 48 行的“仅将”排除了这一段。

本轮用 Python SQLite 内存库执行[实际建表语句](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp#L243)，预置版本 2 模拟 V2 已登记，再执行上述测试第 302 行原 SQL，返回 `UNIQUE constraint failed: SchemaVersions.Version`，最高版本仍为 2。该用例无法构造高版本库。

最小修正为取消行号白名单，覆盖启动和在途两组测试的 SQL、PRAGMA 与断言。[内部版本](../../../Source/HeroKillData/Private/Storage/HeroKillStorageInternal.h#L15)与[公开版本](../../../Source/HeroKillData/Public/Storage/HeroKillStorageService.h#L20)统一取值。保留真实旧版夹具，[现有 v0 模拟](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L389)由当前库降元数据生成，升版后需避免将已含 V2 列的库当作原十表夹具。验收须证明 V2 正常打开、两条路径均拒 V3 且数据和备份不变。

## 遗漏

**003-R1-03｜Step 28 的“全仓 9 处”不能作为完整清单。** 除提案列出的遍历、轮转和胜负外，以下路径会直接影响正常多人局。

- [挂起请求](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L427)拒绝 0、1 以外的响应席。[技能注册](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L254)第 254、391 行和[锦囊目标](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L81)也限定两席。[濒死起点](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L308)会把座位 2～6 的回合归属者改成 0。
- [装备距离](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L237)固定基础距离 1，且座位 2～6 会跳过武器、坐骑和光环修正。[实体牌派发](../../../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp#L195)与[虚拟转化](../../../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp#L603)的默认目标仍用 `1 - Seat`，座位 2 走该分支会得到 -1。

最小修正为把九处改成非穷举清单，将上述入口同归 Step 28，按座位范围和具体效果选择目标，保留演示兼容。增加七人局座位 6 发起、座位 2 可响应的贯通用例，校验技能注册、锦囊目标、挂起恢复、跨环距离与装备修正、求药从 6 起算。覆盖实体和转化默认目标，断言非法座位拒绝且零副作用。

## 顺序

不改。26 两项恢复整改并停审 → 27 迁移、版本回归、经济夹具与结算 → 28 多人全链路及预览 → 29 固定牌库和装备 → 30 技能拆分与辅印 → 31 前 20 英雄 → 32 后 19 英雄及全目录联验 → 33 AI → 34 子系统与路由 → 35 养成商店及调试 → 36 房间与牌桌 → 37 交互结算回查 → 38 千局与正式清单 → 39 离线打包终验。

## 未核实

本轮解析 `AutomationReports/Run_20261217_141231_5020b9/index.json` 为 138/138，同期 `Run_20261217_141150_baf1b7/index.json` 为一项探针五条失败断言，与 [CRDocs](../../../CRDocs/REVIEW.md) 一致。未重编 UE 或重跑无头测试。内存 SQL 仅验证版本碰撞，V2、多人局、发奖及发布包仍待实施验证。

非阻塞建议：Step 34/37 复用旧计划的新局唯一 ID 契约，补重启后新局不与 V1 历史 BattleId 相撞的回归，避免把新局误作旧请求。

## 结论

`CHANGES_REQUESTED`。请提案方保存第 2 轮快照，沿用原编号补正 `003-R1-02`、`003-R1-03`，交第 3 轮 L2 终审。两项均可在计划中明确，无需提前编码。用户采纳前继续冻结业务源码与执行计划。
