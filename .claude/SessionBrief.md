# SessionBrief — HeroKill

- **更新日期**：2026-12-13
- **当前阶段**：**Step 01 已验收闭环**（`1 / 36` 步已完成，`CRDocs` 第 3 轮 `L1` 独立审核 `APPROVED` 且用户已确认验收），业务规则开发尚未进入 Step 02。
- **代码仓库**：本地 Git 已初始化并关联远程 `https://github.com/yxiaojiang/UHeroKill.git`（Step 01 已做带步骤号独立提交，工作区洁净）。

## 当前目标

打造 Windows x64 本机离线单人卡牌游戏 `HeroKill`（V1 为双座位玩家对简单电脑），核心目标是高可信地逐张验证牌组卡牌效果、英雄自带技能搭配、主印与辅印跨来源联动以及万分比触发概率，并在脱离开发环境的独立发布包中闭环。完整实施路径固化于 [`Plan.md`](Plan.md) 的**八阶段 36 步详细勾选清单**（100% 覆盖首轮提案的 108 项验收点）。

## 已关闭的风险与里程碑

1. **技术栈与本机 UE 5.4.3 工具链闭环**：源码版 **UE 5.4.3**（注册表 GUID `{EE0914CA-4ABD-7312-EF97-09983D199F71}` → `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，配套 VS2022 `MSVC 14.38.33130` + WinSDK `10.0.19041.0`）已由 `Tools/Scripts/Ue5Tool.py` 完成自动定位与版本强校验（绝不静默回退）。
2. **最小三模块骨架与双次无头测试实测通过**：`HeroKill.uproject`（禁用 `AndroidFileServer` 防本机令牌写入）、`HeroKillCore`（纯 C++ 仅依赖 `Core`）、`HeroKill`（Runtime 主模块）与 `HeroKillTests`（Editor 专属，不进正式客户端）已零错误编过并连续两次无头跑通 `HeroKill.S01.CoreLoads`；通过 `-ddc=NoZenLocalFallback` 稳定绕过本机 ZenServer 8558 不可达问题。
3. **构建面板与只读 Git 门禁修复闭环**：修复 `BuildPanelServer.py` 布尔字面量与 UTF-8 管道对齐，编译子进程注入 `VSLANG=1033` 消除完整链接日志乱码，`Ue5Tool.py` 通过临时索引副本 + `git ls-files -z` 实现严格只读、覆盖中文/空格未跟踪路径的 Git 门禁。
4. **开发流轻度优化落盘**：`.claude/Rules.md` 与 `Plan.md` 已补充整阶段归档后折叠细项、单步独立 Git 提交留痕与按任务性质选用 `L1/L2` 审核等级。

## 未关闭风险与待验证项

1. **正式内容清单未定稿**：四类正式清单（牌表分布、英雄、技能、主辅印数值与出处）尚待用户提供或确认；正式数据未齐前先用 Step 02 最小演示夹具推进引擎机制，但演示集绝不充抵 V1 放行所需的 100% 正式覆盖率。
2. **SQLiteCore 与后续业务模块尚未实测**：`HeroKillData` 模块、JSON 原子校验及 `SQLiteCore` 锁冲突恢复待 Step 04 / Step 26 实测留证。
3. **目标游玩机硬件基线未知**：干净 Windows x64 环境下的 VC++ 运行库先决检查与 `D3D11 / D3D12 SM5` 图形兼容待 Step 27、Step 35 实机演练。

## 关键硬约束与下一步计划

- **硬约束**：每步必须通过「全中文注释 + 单文件 1000 行预警 / 1500 行硬上限 + `Build.bat` 零错误 + `UnrealEditor-Cmd -NullRHI` 自动化全绿 + Git 洁净」五项门禁，并走 `CRDocs` 交接。
- **模块索引**：见 [`contexts/00-index.md`](contexts/00-index.md) 与全局契约 [`ProjectMemory.md`](ProjectMemory.md)。
- **下一步**：**等待用户另行授权启动 `Plan.md` 的 Step 02**（冻结四类清单 Schema、最小基准 JSON 与测试夹具）。
