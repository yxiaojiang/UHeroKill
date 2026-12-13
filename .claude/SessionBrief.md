# SessionBrief — HeroKill

- **更新日期**：2026-12-13
- **当前阶段**：**Step 07 已验收闭环**（`7 / 36` 步已完成，`CRDocs` 第 1 轮 `L2` 独立审核 `APPROVED` 且用户已确认验收），下一步是 **Step 08**。
- **代码仓库**：本地 Git 已初始化并关联远程 `https://github.com/yxiaojiang/UHeroKill.git`（Step 01～Step 07 均做带步骤号独立提交）。

## 当前目标

打造 Windows x64 本机离线单人卡牌游戏 `HeroKill`（V1 为双座位玩家对简单电脑），核心目标是高可信地逐张验证牌组卡牌效果、英雄自带技能搭配、主印与辅印跨来源联动以及万分比触发概率，并在脱离开发环境的独立发布包中闭环。完整实施路径固化于 [`Plan.md`](Plan.md) 的**八阶段 36 步详细勾选清单**（100% 覆盖首轮提案的 108 项验收点）。

## 已关闭的风险与里程碑

1. **UE 5.4.3 工具链、骨架与只读 Git 门禁（Step 01）**：源码版 **UE 5.4.3**（注册表 GUID `{EE0914CA-4ABD-7312-EF97-09983D199F71}` → `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 `MSVC 14.38.33130` + WinSDK `10.0.19041.0`）自动定位强校验、最小三模块骨架、构建面板与只读临时索引 Git 门禁均已闭环。
2. **四类清单 Schema 与最小基准演示夹具（Step 02）**：`docs/ManifestSchema.md`、四类 7 列跟踪清单骨架、`Content/GameData/` 七类最小基准 JSON（`formatVersion=1`、`dataScope=DEMO`、统一八字段四类辅印）与 `NonUFS` 暂存配置闭环。
3. **纯 C++ 花色/颜色/点数与卡牌/牌表静态模型（Step 03）**：在 `HeroKillCore`（仍仅依赖 UE `Core`）落地 `EHeroKillCardSuit`/`EHeroKillCardColor`/`FHeroKillCardRank` 以及 `FHeroKillCardDefinition`/`FHeroKillDeckDefinition` 静态模型与自检，双次无头测试 6/6 全绿。
4. **`HeroKillData` 运行时模块与 JSON 整批原子校验（Step 04）**：新增 `HeroKillData`（Runtime，仅依赖 `Core`/`HeroKillCore`/`Json`），落地 `GameData` 防路径穿越解析、规则/卡牌/牌表 JSON 无损数字文本严格整数校验（`StoreNumbersAsStrings`）、区分大小写批次元数据一致性校验、牌表展开分布统计与只读快照原子切换保护；19 项负例与双次无头回归 9/9 全绿。
5. **固定版本纯整数 PCG32 随机源、拒绝采样与三路流隔离（Step 05）**：在 `HeroKillCore` 落地 `FHeroKillPcg32`（`PCG32-XSH-RR-v1`、`uint64` 状态/`uint32` 输出、零浮点、纯 `uint64` 无偏拒绝采样阈值 `L = 2^32 - (2^32 mod n)`）与 `FHeroKillBattleRng`（`Shuffle`/`Skill`/`AI` 三路固定互异流隔离），双次无头回归 12/12 全绿。
6. **实体牌、虚拟牌 `0..N`、七大区域与唯一移牌入口（Step 06）**：在 `HeroKillCore` 落地实体牌严格递增实例 ID、虚拟牌 `0..N` 底牌属性派生、七大区域容器，以及整批校验、失败零变更的唯一移牌入口；同名同花色同点数副本 ID 互异，双次无头回归 15/15 全绿。
7. **洗牌、指定牌序、开局发牌、摸牌与弃牌（Step 07）**：洗牌流对摸牌堆做 Fisher-Yates 纯整数交换，测试态可跳过洗牌并注入指定牌序；按座次开局发牌、从牌顶摸牌、弃置指定实体牌并拦截重复弃置，跨区移动仍走唯一移牌入口。同种子牌序可复现，双次无头回归 19/19 全绿。

## 未关闭风险与待验证项

1. **正式内容清单未定稿**：四类正式清单（牌表分布、英雄、技能、主辅印数值与出处）尚待用户提供或确认；正式数据未齐前先用 Step 02 最小演示夹具推进引擎机制，但演示集绝不充抵 V1 放行所需的 100% 正式覆盖率。
2. **跨末尾弃牌回收与压力回归尚未落地**：摸牌不足时当前只交实有的牌。Step 08 才接入允许回收时仅重洗弃牌堆补摸、禁回收与双空返回码、五区隔离，以及 10 万次守恒和热路径零 `UObject` 压测。
3. **SQLiteCore 与后续持久化尚未实测**：`SQLiteCore` 建表与锁冲突恢复待 Step 26 实测留证。
4. **目标游玩机硬件基线未知**：干净 Windows x64 环境下的 VC++ 运行库先决检查与 `D3D11 / D3D12 SM5` 图形兼容待 Step 27、Step 35 实机演练。

## 关键硬约束与下一步计划

- **硬约束**：每步必须通过「全中文注释 + 单文件 1000 行预警 / 1500 行硬上限 + `Build.bat` 零错误 + `UnrealEditor-Cmd -NullRHI` 自动化全绿 + Git 洁净」五项门禁，并走 `CRDocs` 交接。
- **模块索引**：见 [`contexts/00-index.md`](contexts/00-index.md) 与全局契约 [`ProjectMemory.md`](ProjectMemory.md)。弃牌回收只重洗弃牌堆、其余五区隔离已是稳定契约，本步只刷新现状，不改契约正文。
- **下一步**：启动 `Plan.md` 的 **Step 08**（摸牌堆不足时先抽尽牌顶，允许回收则只把弃牌堆经洗牌流重洗后转入摸牌堆再补摸；禁回收或双空返回实得列表与对应缺牌码；同一进程固定种子混合驱动 10 万次移牌并保持实体牌守恒与热路径 `UObject` 增量为 0）。
