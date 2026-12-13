# SessionBrief — HeroKill

- **更新日期**：2026-12-13
- **当前阶段**：方案已采纳收口（`PlanDocs/HK-CORE-001` 为 `ADOPTED`，顶层 `PlanDocs/STATUS.md` 已恢复 `IDLE`），业务代码尚未动工（`0 / 36` 步已完成）。
- **代码仓库**：本地 Git 已初始化并推送至远程 `https://github.com/yxiaojiang/UHeroKill.git`。

## 当前目标

打造 Windows x64 本机离线单人游玩的卡牌游戏 `HeroKill`（V1 为双座位玩家对简单电脑），核心目标是高可信地逐张验证牌组卡牌效果、英雄自带技能搭配、主印与辅印跨来源联动以及万分比触发概率，并在脱离开发环境的独立发布包中闭环。完整实施路径已固化为 [`Plan.md`](Plan.md) 中的**八阶段 36 步详细勾选清单**（100% 覆盖首轮提案的 108 项验收点，每完成验收一步即勾选并划掉一项）。

## 已关闭的设计风险

1. **技术栈与本机引擎绑定明确**：按用户硬约束全面采用 **UE5**，核实本机无启动器版 `"5.4"`，实际可用引擎为源码编译版 **UE 5.4.3**（注册表 `HKCU\Software\Epic Games\Unreal Engine\Builds` 键 `{EE0914CA-4ABD-7312-EF97-09983D199F71}` → `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`），配套 VS2022 `MSVC 14.38.33130` 与 WinSDK `10.0.19041.0` 已就位。
2. **核心性能与确定性隔离**：确立 `HeroKillCore` 纯原生 C++ 边界（仅依赖 UE `Core`，热路径零 `UObject` 分配、不依赖 `UWorld`/`UUserWidget`、禁用 GAS），规避 10 万次压测与 1000 局模拟时的 GC 瓶颈；随机源禁用 `FRandomStream` 浮点截断，采用纯整数 `PCG32` 三流隔离加 64 位无偏拒绝采样。
3. **概率剧透与槽位顺序矛盾消除**：可选技能统一先询问玩家是否发动（放弃不扣费、不扣次、不抽数、不进有效判定分母）；多枚修正采用 `int64` 定点公式 `(b + Σd) × (10000 + Σr) / 10000` 单次远离零四舍五入，保证任意交换辅印槽位结果恒定。
4. **移牌守恒与主辅印四维契约闭环**：明确 `0..N` 底牌虚拟牌花色颜色点数派生、结算收尾仅处理仍在结算区且归属本事件的底牌、五区回收隔离与 `DrawExhausted`/`DrawRoundLimit` 平局；辅印覆盖概率、数值、限次费用条件、追加子效果四类修正，并对无匹配目标输出 `Inactive: TargetSkillMissing` 诊断。

## 未关闭风险与待验证项

1. **现有构建面板脚本缺陷待 Step 01 修复**：`Tools/Scripts/BuildPanelServer.py` 第 37、40 行存在小写 `false` 导致加载抛 `NameError`，且批处理日志编码需与 UTF-8 对齐，已在 Step 01 列明修复与复测。
2. **本机首次 UBT 编译与无头自动化测试未实跑**：`.uproject` 与模块尚未创建，实际编译耗时、`StartsWith:HeroKill;Quit` 报告 `index.json` 导出及 `SQLiteCore` 锁冲突恢复需在实施期实测留证。
3. **正式内容清单未定稿**：四类正式清单（牌表分布、英雄、技能、主辅印数值与出处）尚待用户提供或确认；正式数据未齐前先用 Step 02 最小演示夹具推进引擎机制，但演示集绝不充抵 V1 放行所需的 100% 正式覆盖率。
4. **目标游玩机硬件基线未知**：干净 Windows x64 环境下的 VC++ 运行库先决检查与 `D3D11 / D3D12 SM5` 图形兼容待 Step 27、Step 35 实机演练。

## 关键硬约束与下一步计划

- **硬约束**：每步必须通过「全中文注释 + 单文件 1000 行预警 / 1500 行硬上限 + `Build.bat` 零错误 + `UnrealEditor-Cmd -NullRHI` 自动化全绿 + `git diff --check`」五项门禁，并走 `CRDocs` 代码审查交接。
- **模块索引**：见 [`contexts/00-index.md`](contexts/00-index.md) 与全局契约 [`ProjectMemory.md`](ProjectMemory.md)。
- **下一步**：等待用户下达启动第 01 步指令。**首次获准开发时严格仅执行 `Plan.md` 的 Step 01**（修复 `BuildPanelServer.py`、封装 UE 5.4.3 脚本、建立最小 `HeroKill.uproject` 与 `HeroKill`/`HeroKillCore`/`HeroKillTests` 三模块、通过编译及连续两次无头 `HeroKill.S01.CoreLoads` 测试），**测完立即停下交用户验收，严禁提前进入 Step 02**。
