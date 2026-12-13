# SessionBrief — HeroKill

- **更新日期**：2026-12-13
- **当前阶段**：**Step 02 已验收闭环**（`2 / 36` 步已完成，`CRDocs` 第 2 轮 `L1` 独立审核 `APPROVED` 且用户已确认验收），即将进入 **Step 03**。
- **代码仓库**：本地 Git 已初始化并关联远程 `https://github.com/yxiaojiang/UHeroKill.git`（Step 01、Step 02 均已做带步骤号独立提交）。

## 当前目标

打造 Windows x64 本机离线单人卡牌游戏 `HeroKill`（V1 为双座位玩家对简单电脑），核心目标是高可信地逐张验证牌组卡牌效果、英雄自带技能搭配、主印与辅印跨来源联动以及万分比触发概率，并在脱离开发环境的独立发布包中闭环。完整实施路径固化于 [`Plan.md`](Plan.md) 的**八阶段 36 步详细勾选清单**（100% 覆盖首轮提案的 108 项验收点）。

## 已关闭的风险与里程碑

1. **技术栈与本机 UE 5.4.3 工具链闭环（Step 01）**：源码版 **UE 5.4.3**（注册表 GUID `{EE0914CA-4ABD-7312-EF97-09983D199F71}` → `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，配套 VS2022 `MSVC 14.38.33130` + WinSDK `10.0.19041.0`）已由 `Tools/Scripts/Ue5Tool.py` 完成自动定位与版本强校验（绝不静默回退）。
2. **最小三模块骨架与构建/只读 Git 门禁闭环（Step 01）**：`HeroKill.uproject`、`HeroKillCore`（纯 C++ 仅依赖 `Core`）、`HeroKill`（Runtime）与 `HeroKillTests`（Editor 专属）已闭环；`BuildPanelServer.py`、`Ue5Tool.py` 与只读临时索引 Git 门禁均已实测通过。
3. **四类清单 Schema 冻结与最小基准演示夹具闭环（Step 02）**：`docs/ManifestSchema.md` 与四类 7 列跟踪清单骨架落盘，明确 `DEMO` 与 `OFFICIAL` 双轨核算；`Content/GameData/` 七类最小基准 JSON（`formatVersion=1`、`contentVersion=0.1.0-demo`、`dataScope=DEMO`，含统一八字段四类辅印 `Probability`/`NumericParam`/`QuotaCostCondition`/`AppendedSubEffect`）与 `Config/DefaultGame.ini` 的 `NonUFS` 暂存配置落盘；`HeroKill.S02.*` 严格校验必填字段、类型与跨文件引用并通过隔离负例与双次无头测试。

## 未关闭风险与待验证项

1. **正式内容清单未定稿**：四类正式清单（牌表分布、英雄、技能、主辅印数值与出处）尚待用户提供或确认；正式数据未齐前先用 Step 02 最小演示夹具推进引擎机制，但演示集绝不充抵 V1 放行所需的 100% 正式覆盖率。
2. **SQLiteCore 与后续业务模块尚未实测**：`HeroKillData` 模块、JSON 原子校验及 `SQLiteCore` 锁冲突恢复待 Step 04 / Step 26 实测留证。
3. **目标游玩机硬件基线未知**：干净 Windows x64 环境下的 VC++ 运行库先决检查与 `D3D11 / D3D12 SM5` 图形兼容待 Step 27、Step 35 实机演练。

## 关键硬约束与下一步计划

- **硬约束**：每步必须通过「全中文注释 + 单文件 1000 行预警 / 1500 行硬上限 + `Build.bat` 零错误 + `UnrealEditor-Cmd -NullRHI` 自动化全绿 + Git 洁净」五项门禁，并走 `CRDocs` 交接。
- **模块索引**：见 [`contexts/00-index.md`](contexts/00-index.md) 与全局契约 [`ProjectMemory.md`](ProjectMemory.md)。
- **下一步**：启动 `Plan.md` 的 **Step 03**（在 `HeroKillCore` 定义花色、颜色、点数与卡牌/牌表静态纯 C++ 模型并补齐 `HeroKill.S03.*` 自动化测试）。
