# ProjectMemory — HeroKill

> 跨模块稳定架构、接口和硬约束以 `HK-CORE-001` 和 `HK-CORE-002` 的已采纳决定为准。实际落地进度见开发计划。[已采纳决定](../PlanDocs/DECISIONS.md) · [开发计划](Plan.md)

## 1. 技术栈与工程定位

- **目标形态**：Windows x64 本机离线单人卡牌游戏（V1 为双座位玩家对简单电脑，验证逐牌功能、英雄技能、主辅印联动与触发概率）。
- **引擎与工具链**：强制使用本机已注册源码编译版 **UE 5.4.3**（脚本优先读环境变量 `UE5_ROOT`，未设置时查注册表 `HKCU\Software\Epic Games\Unreal Engine\Builds` 下 GUID `{EE0914CA-4ABD-7312-EF97-09983D199F71}` → `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`；严禁硬编码 `"5.4"`）；编译器为 VS2022 `MSVC 14.38.33130` + WinSDK `10.0.19041.0`。
- **图形与离线分发**：Windows 默认 `D3D11 / PCD3D_SM5`，另烘焙 `D3D12 / PCD3D_SM5` 并提供 `-d3d11` 回退入口；离线包附带 `UEPrereqSetup_x64.exe` 与启动前先决检查。

## 2. 四模块架构与依赖红线

| 模块 | 类型 | 核心职责 | 硬性边界 |
| :--- | :--- | :--- | :--- |
| `Source/HeroKillCore` | `Runtime` | 原生 C++ 规则、七大牌区、事件响应栈、PCG32 随机流、概率与印汇总 | 仅依赖 UE `Core`；**零 `UWorld`/`AActor`/`UUserWidget`/数据库/路径依赖**；**热路径零 `UObject` 分配**；**禁用 GAS（`GameplayAbilities`）** |
| `Source/HeroKillData` | `Runtime` | 版本化 JSON 整批原子校验、只读快照生成、`SQLiteCore` 本地库与一致性备份 | 静态数据置于 `Content/GameData/` 并按 `NonUFS`（`GameData`）暂存；可写数据仅写 `%LOCALAPPDATA%\HeroKill\` |
| `Source/HeroKill` | `Runtime` | 主模块；`UGameInstanceSubsystem` 桥接核心与 UMG/Slate 界面、AI 调度 | UI 与 AI 共用同一请求/提交接口且仅读可见状态；核心绝不反向回调 UI 控件 |
| `Source/HeroKillTests` | `Editor` | `AutomationTest` 无头回归与批量模拟夹具 | 仅 Editor 目标加载，测试注入接口严禁进入正式客户端发布包 |

## 3. 核心业务底层契约

1. **实体守恒与虚拟牌 `0..N` 派生**：
   - 实体牌全局唯一归属于七区之一（摸牌堆、手牌、结算区、装备区、判定区、弃牌堆、移出区），一切移动必经**唯一移牌入口**整批校验原子提交。
   - 虚拟牌引用 `0..N` 个不重复底牌且不入实体总数：`0` 底牌无花色/无色/无点数；`1` 底牌全继承；`2+` 底牌全同花色继承花色、全同色继承红黑、一律无点数（无点数不作 `0` 比较）。
   - 结算收尾仅移动**仍在结算区且归属当前结算 `EventId`** 的底牌；弃牌回收仅重洗弃牌堆，其余五区严格隔离。
   - 判定优先翻摸牌堆原牌顶。摸牌堆空且允许回收时仅重洗弃牌堆再翻牌，双空或禁回收缺牌时返回 `NoJudgmentCard`。
   - 轮末终局优先级：死亡胜负（同死平局） → 双空且整轮无移牌/体力/持续状态变化的 `DrawExhausted` 平局 → 达 `MaxRounds` 的 `DrawRoundLimit` 平局；事件预算超限单列为异常。
2. **多来源技能与主辅印四维联动**：
   - 自带技能、主印、辅印、装备、临时状态共用事件响应栈，按 `阶段 → 显式优先级降序 → 当前行动者起算座次 → 稳定来源键 (Owner, SourceCategory, DefId, StableInstanceId) 升序 → 效果序号` 排序；**出队与等待返回提交前**双重重验存活、在位、未禁用、条件、费用与限次。
   - 回合与整局的技能上限分别按实例重验，零值表示不限，缺省整局上限取零。只有正上限参与已用次数比较。
   - 辅印通过 `Scope + Target + Kind + Parameter + Op + Value + Priority + ModifierId` 支持概率、数值参数、限次/费用/条件、追加子效果四类修正；本套无匹配目标时允许保存并输出 `Inactive: TargetSkillMissing`。
3. **万分比概率与 PCG32 拒绝采样**：
   - 可选技能**先询问是否发动**（放弃不扣费、不扣次、不抽数、不入有效判定分母）。Step 20 已落地：确认预检与续体使用同一条触发器的效果目标；`AfterDealDamage` 只匹配伤害来源，`AfterTakeDamage` 只匹配受伤者；`UsedThisTurn` 在回合结束按重置档清零，`UsedThisMatch` 保留到新局。
   - 阈值汇总与槽位顺序无关：用 `int64` 算 `(b + Σd) × (10000 + Σr) / 10000`（相对项加算，仅除法处远离零四舍五入一次），再过上下限与最高优先级覆盖，最后 `Clamp[0, 10000]`。
   - 采用固定版本纯整数 `PCG32`（洗牌/技能/AI 同种子三流隔离）+ 64 位拒绝采样（`n=10000` 时 `L=4294960000`），禁用 `FRandomStream::RandHelper` 浮点截断。
4. **根操作与响应协议**
   - 玩家与电脑共用正式命令入口。响应绑定对局、请求序号、座位和挂起事件，预检拒绝零变更。提交后若发生不可恢复错误，记录故障并关闭请求和后续操作。
   - 根操作的事件预算贯穿子事件、挂起和恢复。分配事件号时先查预算，结算区牌归属该事件，移牌批次号独立记录。濒死救援集合来自局内卡牌定义快照。暗手牌只公开盲选令牌，提交时按请求打开时的映射复验实体归属和区域。[协议定稿](../PlanDocs/HK-CORE-002/PROPOSAL.md)

## 4. 单步验收五项门禁

每步（含 Step 01）必须同时通过：① 全中文规范注释；② 手写文件 `1000` 行预警 / `1500` 行硬上限；③ `Build.bat` 编译零错误；④ `UnrealEditor-Cmd -NullRHI` 运行 `StartsWith:HeroKill;Quit` 退出码 `0` 且 `index.json` 零失败零漏跑；⑤ `git diff --check` 与 `git diff --cached --check` 通过且无脏生成物。
