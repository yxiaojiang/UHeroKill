# Seals 模块上下文

## 2026-12-19 需求对齐

详见[对话纪要 B1～B127](requirements-2026-12-18.md)。新需求按英雄星级解锁两主两辅，每个英雄只有一套实际配装。主印按技能独立定义、固定稀有度且无等级，辅印允许独立触发或依附技能。按实际持有者检查属性，禁止同名重复，等价换槽不影响结果。对每个来源单独核对时机、条件与判定单位。下文描述已验收的演示机制，正式需求及背包归属仍待实施。B63～B64 要求缺依附禁装，失去唯一依附经确认联拆并分别收费，已装辅印不可升级超过持有者等级。旧未激活诊断仅为机制基线。B89 强化性质、B99 防具次数等仍待核。下一轮从 B128 继续。

## 已验收基线

Step 23（114/114）、Step 24（121/121）与 Step 25（130/130）均已通过 L2 独立复审、完成独立 Git 提交并归档至 `CRDocs/archive/`。[Step 25 归档](../../CRDocs/archive/2026-12-17_Step25_跨来源四象限联动与等价辅槽交换审核/INDEX.md)

- `HeroKillCore/Public/Seals/` 与 `Private/Seals/` 承载主辅印定义、等级、作用域、来源锚点、槽位装配、绑定诊断与运行时修正解析。
- Step 24 已闭环槽位容量/类别/英雄限制/互斥/同名策略、主印换级确认锁定、孤儿辅印 `Inactive: TargetSkillMissing` 诊断及 `S19B-D01` 双点实时来源校验。
- Step 25 已闭环辅印 `NumericParam`（含 `Distance`/`TargetCount` 及共用处理器消费判定 `DoesEffectConsumeNumericParam`）、`QuotaCostCondition`（限次/费用/条件替换与追加，含正式杀响应强制加费隔离）与 `AppendedSubEffect`（独立父子事件、嵌套挂起延后恢复与跨响应预算）的运行时结算，以及跨来源四象限/阵亡联动与等价辅槽交换不变性（9 项 `HeroKill.S25.*` 全过）。

## Step 26 联动接口

- Step 26 持久化 `HeroLoadouts` 与 `LoadoutSeals`（`(LoadoutId, SlotIndex)` 唯一约束）后，回读已存配装方案须重走当前静态数据与 `HeroKillSealLoadout` 校验（英雄、印 ID、等级、互斥及缺失引用精确到槽位，保留原方案供用户修复）。
- 配装与失效校验仍由 `HeroKillCore/Seals` 与 `HeroKillData` 分工承担，数据库读写与备份恢复严格收口在 `Source/HeroKillData/{Public,Private}/Storage/`。

## 相关入口

- `HeroKillSealLoadout.*`：候选配装、槽位原子提交、主印等级与来源锚点。
- `HeroKillSealBinding.cpp`：技能 ID/标签/主槽绑定、作用域匹配、诊断与概率修正收集。
- `HeroKillSealRuntime.cpp`：只读确定性生效定义求解（`(Priority 降序, SourceKey 升序, ModifierId 升序)`）与三类辅印修正汇总。
- `HeroKillS24SealLoadoutTest.cpp` / `HeroKillS25CrossSourceAndSwapTest.cpp` / `HeroKillS25SealRuntimeGatesTest.cpp`：Step 24/25 回归夹具；Step 26 全量配装与存储回归优先置于 `HeroKillS26StorageAndLoadoutTest.cpp`（按单文件行数约束拆分）。
