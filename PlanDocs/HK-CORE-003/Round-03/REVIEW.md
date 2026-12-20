# HK-CORE-003 第 3 轮独立终审

- **Review Tier**　`L2`（中等级）
- **审核方／日期**　Codex · 2026-12-20
- **结论**　`CONVERGED`。四项意见在方案层面全部闭合，交用户决定是否采纳。

## 本轮核对了什么

对照[第 1 轮审核](../Round-01/REVIEW.md)、[第 2 轮审核](../Round-02/REVIEW.md)及[两轮提案差异基线](../Round-02/PROPOSAL.md)，逐项复核[终审稿](PROPOSAL.md)的决定、实施顺序和验收条件。依据为[已采纳决定](../../DECISIONS.md)、[需求纪要](../../../.claude/contexts/requirements-2026-12-18.md)及[清单规范](../../../docs/ManifestSchema.md)。前两轮各有提案、审核、状态快照，第 2 轮审核快照与交接原稿除链接目标外正文一致。

本机 Windows x64、PowerShell，HEAD `4bb82e3`，含挂起的 Step 26。检索 `Source/HeroKillData` 存储与预览、`Source/HeroKillTests/Private/HeroKillS26*`、`Source/HeroKillCore` 的座位和目标路径。执行 `python -B Tools/Scripts/Ue5Tool.py locate`，定位 UE 5.4.3 至 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，构建脚本、命令行编辑器及 `Engine/Extras/Redist/en-us/UEPrereqSetup_x64.exe` 均存在。

## 属实

### 003-R1-02　补正闭合

[提案 §2.2](PROPOSAL.md#L40) 与 Step 27 已取消行号限制。[内部版本](../../../Source/HeroKillData/Private/Storage/HeroKillStorageInternal.h#L15)将引用[服务公开版本](../../../Source/HeroKillData/Public/Storage/HeroKillStorageService.h#L20)。[启动测试](../../../Source/HeroKillTests/Private/HeroKillS26StorageAndRecoveryTest.cpp#L297)与[在途测试](../../../Source/HeroKillTests/Private/HeroKillS26StorageEdgeAndFaultTest.cpp#L157)均覆盖 SQL、PRAGMA、版本报告与回读断言。验收要求 V2 正常打开、两路均拒 V3，主库数据与备份字节不变。

用 Python SQLite 内存库执行[现有十表 DDL](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp#L243)，预置版本 2 后分别执行两组原始插入语句，均触发 `SchemaVersions.Version` 唯一键冲突。将插入版本改为 3 后，两组均读回最大版本 3。该实验验证了夹具修正方向。

迁移改用不含 V2 表和新增列的独立十表夹具，保留旧方案只读、设置与战绩继承、首次福利一次发放、按源版本验表、仅剩旧快照恢复、迁移失败回读及 V2 缺表拒收。覆盖了上轮指出的混合结构风险。

### 003-R1-03　补正闭合

[提案 §3.1～3.2](PROPOSAL.md#L57) 与 [Step 28](PROPOSAL.md#L112) 将清单改为非穷举，按多人行为验收。逐处核对如下。

| 现有路径 | 终审稿覆盖 |
| --- | --- |
| [响应席](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L427)、[技能注册第 254、391 行](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L254)、[锦囊目标](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L81) | 动态范围检查、跨环排序、多层抵消、合法挂起和恢复 |
| [装备距离](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L237)、[濒死起点](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L308) | 存活环最短距离叠加装备与光环，求药从回合归属者起算，保留 B81 重问与 B132 中途死亡收尾 |
| [实体派发](../../../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp#L195)、[虚拟转化](../../../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp#L603) | 移除固定对席推算，按自益、群体、显式单目标分别处理，非法座位预检拒绝且零副作用 |
| [同将预览](../../../Source/HeroKillData/Private/Storage/HeroKillLoadoutValidator.cpp#L85) | 单将绑定或异将占位，初始化失败显式报错，保留演示同印策略、孤儿诊断和正式独立辅印验收 |

七人全存活时 6 到 2 两向分别为 3、4 步，预期基础距离 3 正确。用例要求同局覆盖 6 发起、2 响应、跨环修正、从 6 求药，另验 -1 和 7 越界。Step 33/38 保留 AI 代控真人席且队友存活时真人阵亡即负。

### 已闭合项保留

- **003-R1-01**　当前仍只有七份演示 JSON。Step 27 以隔离夹具验证机制，Step 30～32 登记稳定 ID，Step 32 用正式数据验 39 人初始空装、55 主印和 11×5 档辅印共 110 商品直购回读及五例专属排除。Step 38 不以 DEMO/PENDING 充抵正式覆盖。轻敏、飞贼、神偷、豹头依次 1、2、3、4 星，仍为待用户采纳的首版拟值。
- **003-R1-04**　[提案 §2.3](PROPOSAL.md#L51) 保留固定掉落、按 BattleId 去重、战绩四表和奖励同事务提交或回滚。Step 27 验失败重试、主库已提交但备份失败、败局和两类平局、模拟隔离，Step 34/37 复用同一入口并补重启防撞号。
- **行数勘误**　按 Git 跟踪及未忽略的 Source、Tools 五类手写文件复算 159 个，换行数加一，最长 993 行，技能注册和执行分别 982、980 行。800 行仍为拆分目标，项目门禁为 1000 预警、1500 上限。

## 不成立或说重了

未发现足以改变实施顺序的事实错误。历史最大局号加一只给出候选值。内存库空表按提案取 1，插入局号 42 后，在未新增战绩时连续查询两次都得到 43。提案已要求子系统单调分配，重启防撞号在单一分配者前提下成立。

## 遗漏

无 L2 阻塞遗漏。以下两项带入实施验收。

- Step 27 按[实际取两处版本最大值的逻辑](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp#L131)同步设置旧夹具的版本表与 user_version，升级前断言实际识别为 0 或 1。同步检查[生产写入字面值](../../../Source/HeroKillData/Private/Storage/HeroKillStorageSchema.cpp#L319)，避免只更新测试。
- Step 34/37 以历史最大号加一为下限，同时推进本次运行已分配的局号。补未结算即重开、旧回调被拒的用例。若允许多个进程同时使用同档，须另验证并发分配冲突处理。

## 顺序

不改。26 恢复整改并停审 → 27 迁移、经济夹具与结算 → 28 多人核心与预览 → 29 固定牌库及装备 → 30 技能拆分与辅印 → 31 前 20 英雄 → 32 后 19 英雄与全目录联验 → 33 AI → 34 子系统、路由与设置 → 35 养成商店及调试 → 36 房间与牌桌 → 37 交互结算回查 → 38 千局与清单签收 → 39 离线发布终验。

## 未核实

重新解析 `AutomationReports/Run_20261217_141231_5020b9/index.json` 为 138/138，同期 `Run_20261217_141150_baf1b7/index.json` 为一项探针五条失败断言。本轮未重编 UE 或重跑无头测试。内存 SQL 未验证正式迁移、文件恢复或并发。多人贯通、发奖、性能与干净机发布仍待实施实测。

## 结论

`CONVERGED`，交用户决定是否采纳。当前只完成方案终审。[Step 26 代码复审](../../../CRDocs/STATUS.md)仍为 `REJECTED`，两项 P1 保持开放。采纳归档与恢复实施分开处理，首次获准实施只做 Step 26 第 4 轮整改，按规则归档第 1 轮后送独立复审。
