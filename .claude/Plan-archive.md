# 已完成计划归档（HeroKill）

## 2026-12-13 · 方案规划与协作基线初始化

- [x] ~~初始化项目四件套协作规范（`CRDocs/`、`PlanDocs/`、`.claude/`、`Tools/`）。~~（2026-12-13）
- [x] ~~完成首期核心玩法与 UE 5.4.3 开发路线方案论证、两轮 `L2` 独立审核与用户采纳收口（[`PlanDocs/DECISIONS.md`](../PlanDocs/DECISIONS.md) · [`PlanDocs/HK-CORE-001/`](../PlanDocs/HK-CORE-001/STATUS.md)），并落盘八阶段 36 步详细执行清单至 [`Plan.md`](Plan.md)。~~（2026-12-13）

## 2026-12-16 · 第五阶段收口

- [x] ~~第五阶段「对局加固、共用触发入口与全量卡牌收口」（Step 19、19A、19B、20～22）已完成。~~
  - Step 19 完成技能定义加载、多来源注册、稳定排序与出队/确认双点重验，Commit `e7e213e`。
  - Step 19A 完成统一行动响应、跨挂起事件预算、装备派生与异常封口，Commit `6bd1017`。
  - Step 19B 完成数据驱动派发、强类型参数、固定种子回归与安全边界，Commit `039afb6`。
  - Step 20 完成主动/被动/强制/可选发动确认、按发动/按成功计次及回合/整局限次重置，Commit `3a84acc`。
  - Step 21 完成实时光环、底牌转化、父子技能链、同名冲突与预算熔断，Commit `7fa4055`。
  - Step 22 完成触发型装备装卸注销、追击、判定、转化、无视防具、命中弃置，以及演示清单逐牌逐英雄回归，110/110 无头用例通过，Commit `25b4e6e`。

## 2026-12-21 · 第一～四阶段补折叠（Step 01～18，均于 2026-12-13 验收通过）

> 折叠前的完整实施细项与单步验收标准见提交 `d18f28d` 中的 `.claude/Plan.md`。

- [x] ~~第一阶段「UE5 工程骨架、牌组与区域守恒」（Step 01～08）~~
  - Step 01 建立 UE 5.4.3 三模块骨架（`HeroKill` / `HeroKillCore` 仅依赖 Core / `HeroKillTests` 仅 Editor）、修复构建面板并打通无头测试，Commit `7987b25`。
  - Step 02 冻结四类清单 Schema 与 `Content/GameData/` 最小演示 JSON 夹具，Commit `0b8a3eb`。
  - Step 03 定义花色、颜色、点数（无点数不等于 0）与卡牌、牌表静态模型，Commit `41ffaa3`。
  - Step 04 建立 `HeroKillData`，实现 JSON 整批原子校验、路径防穿越与旧快照零污染，Commit `b8a26a6`。
  - Step 05 实现固定版本纯整数 PCG32、无偏拒绝采样与洗牌／技能／AI 三路流隔离，Commit `becb5bd`。
  - Step 06 实现实体牌唯一 ID、虚拟牌 `0..N` 底牌派生、七大区域与唯一移牌入口 `MoveCards`，Commit `6496784`。
  - Step 07 实现洗牌、测试态指定牌序、开局发牌、摸牌与弃牌，Commit `25f5bb5`。
  - Step 08 实现跨牌堆末尾回收、五区隔离与 10 万次移牌守恒压测（热路径 UObject 增量 0），Commit `fb58ac6`。
- [x] ~~第二阶段「对局状态、回合阶段与嵌套事件栈」（Step 09～11）~~
  - Step 09 加载英雄定义并初始化双座位对局，Commit `3edcaa2`。
  - Step 10 实现座次轮转、六阶段状态机、越权零副作用拒绝与回合末清理，Commit `b1ea8b8`。
  - Step 11 实现意图取消零消耗、嵌套事件栈恰好恢复一次、`DrawExhausted` / `DrawRoundLimit` 平局与 `BudgetExceeded` 异常，Commit `142313b`。
- [x] ~~第三阶段「基础逐牌结算」（Step 12～15）~~
  - Step 12 实现目标校验、座次距离与基础攻防闭环，Commit `1071e39`。
  - Step 13 实现回复上限、伤害修正流水线、濒死求救与死亡终局，Commit `67317b0`。
  - Step 14 实现摸弃转移效果、结算区底牌被取走后防误弃、多目标逐一响应与抵消，Commit `cdbfa44`。
  - Step 15 实现判定翻牌（含 `NoJudgmentCard`）、延时牌、纯属性装备子槽替换与基础牌核销，Commit `a4cb8af`。
- [x] ~~第四阶段「万分比概率引擎与统计契约」（Step 16～18）~~
  - Step 16 实现 `0..10000` 万分比阈值、`u < k` 判定、0 与 10000 不消耗随机流及测试态强制结果，Commit `5d0aadc`。
  - Step 17 实现槽位无关 `int64` 定点修正流水线（加算 `Σr`、仅一次远离零舍入、取高／取低／覆盖）与多来源独立判定，Commit `71b4cc5`。
  - Step 18 实现七级概率漏斗、三组各 10 万次 `5σ` 统计回归与同种子复跑零差异，Commit `bc58830`。

## 2026-12-21 · 第六阶段折叠（Step 23～27）

> 折叠前的完整实施细项与单步验收标准见提交 `d18f28d` 中的 `.claude/Plan.md`；各步审核证据见 [`CRDocs/archive/INDEX.md`](../CRDocs/archive/INDEX.md)。

- [x] ~~第六阶段「主印、辅印联动、本地持久化与 V2 养成经济」（Step 23～27）~~
  - Step 23 实现主辅印定义加载、品质等级表与四类修正八元组模型，2026-12-17 第 2 轮 L2 通过，Commit `a01aa19`。
  - Step 24 实现印槽装卸隔离、互斥与适用校验、同名策略及孤儿辅印 `Inactive: TargetSkillMissing`，2026-12-17 第 2 轮 L2 通过（121/121），Commit `96999cb`。
  - Step 25 验证英雄＋主印＋辅印跨来源四象限联动与等价辅槽交换零差异，2026-12-17 第 3 轮 L2 通过（130/130），Commit `9483ed2`。
  - Step 26 收口 V1 SQLiteCore 十表、备份恢复与全量配装回归，2026-12-20 第 6 轮 L2 通过（140/140），Commit `40f2876`。
  - Step 27 完成单将双模式配装、V1→V2 分版本迁移、隔离夹具经济／商店／调试服务与 `BattleId` 幂等结算，2026-12-21 第 6 轮 L2 通过（143/143），Commit `5395e9c`。
