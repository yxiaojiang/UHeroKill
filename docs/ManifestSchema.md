# HeroKill 四类内容清单与静态数据 Schema 规范

> **状态**：Step 02 冻结基线（`formatVersion = 1`）。后续增补正式卡牌、英雄、技能与主辅印数据时，仅在对应数组内追加条目，无需修改顶层 Schema 结构。

## 1. 机制验证与正式放行分开核算原则（硬约束）

1. **双轨核算**：引擎机制验证进度（使用 `dataScope = "DEMO"` 最小演示夹具）与 V1 正式内容放行进度（使用 `dataScope = "OFFICIAL"` 正式清单）严格分开统计。
2. **严禁充抵**：任何状态为 `DEMO`（演示）或 `PENDING`（待定）的条目，**绝不计入** V1 放行所需的四类正式清单 `100%` 自动化用例覆盖率。
3. **条目状态定义**：
   - `DEMO`：仅用于验证引擎机制与回归夹具的演示条目；
   - `PENDING`：已登记待用户确认正式数值、花色点数或规则出处的条目；
   - `APPROVED`：用户已确认正式规则且对应自动化用例全部通过的正式条目。

---

## 2. 四类跟踪清单通用表结构（`docs/Manifests/*.md`）

四类跟踪清单（牌、英雄、技能、主辅印）统一包含以下 7 列：

| 列名 | 含义与约束 |
| :--- | :--- |
| `稳定 ID` | 全局唯一大写下划线标识，禁止跨版本改名（如 `CARD_*`、`HERO_*`、`SKILL_*`、`MSEAL_*`、`SSEAL_*`） |
| `版本号` | 条目规则版本（如 `0.1.0-demo`、`1.0.0`） |
| `规则来源` | 规则出处说明（演示夹具标 `Step02-Demo`；正式条目填用户确认稿件/版本号） |
| `文字说明` | 面向玩家与审核者的简明中文规则描述 |
| `效果处理器引用` | 引用的 `effectHandlerId`（或关联技能 ID）列表，必须能在 `Rules/` 注册表中找到 |
| `适用自动化用例 ID` | 覆盖该条目的 `HeroKill.SXX.*` 自动化测试全路径列表 |
| `当前状态` | `DEMO` / `PENDING` / `APPROVED` |

---

## 3. `Content/GameData/` 顶层 JSON Schema（`formatVersion = 1`）

所有静态只读 JSON 文件置于 `Content/GameData/` 下，并在 `Config/DefaultGame.ini` 中按 `NonUFS`（`GameData`）暂存。每个文件必须包含以下三个顶层元数据字段：

| 字段 | 类型 | 说明 |
| :--- | :--- | :--- |
| `formatVersion` | `int` | 数据格式主版本号，当前冻结为 `1` |
| `contentVersion` | `string` | 内容快照版本号（演示集为 `"0.1.0-demo"`） |
| `dataScope` | `string` | 数据作用域：`"DEMO"` 或 `"OFFICIAL"` |

### 3.1 各子目录文件结构

1. **`Rules/*.json`**（规则与处理器注册表）
   - `ruleSetId`、`maxRounds`（默认 `200`）、`eventStackBudget`、`initialHandSize`、`drawPerTurn`、`probabilityScale`（固定 `10000`）、`relativeModifierMode`（`"AdditiveSum"`）、`allowDiscardRecycle`、`validRanks`（`[1, 13]`）、`suits`（`["Spade","Heart","Club","Diamond"]`）、`effectHandlers[]`（含 `handlerId`、`category`、`description`）。
2. **`Cards/*.json`**（卡牌静态定义）
   - `cards[]`：每项含 `cardId`、`name`、`category`（`Basic`/`Trick`/`Equipment`）、`subCategory`、`timing`、`minTargets`、`maxTargets`、`baseDistance`、`limitPerTurn`、`responseCardIds[]`、`effects[]`（`handlerId` + `params`）、`grantedSkillId`（触发型装备选填）、`enabled`。
3. **`Decks/*.json`**（牌表分布）
   - `decks[]`：每项含 `deckId`、`name`、`version`、`shuffle`、`allowDiscardRecycle`、`expectedTotalCount`、`entries[]`（`cardId`、`suit`、`rank` `1..13`、`count > 0`）。
4. **`Skills/*.json`**（多来源技能定义）
   - `skills[]`：每项含 `skillId`、`name`、`sourceCategory`（`Innate`/`MainSeal`/`Equipment`）、`triggerMode`（`Active`/`OptionalTrigger`/`MandatoryTrigger`/`Passive`）、`askBeforeRoll`、`baseProbBp`（`0..10000`）、`limitPerTurn`、`cost`、`effects[]`（`handlerId` + `params`）、`enabled`。可选 `tags[]` 声明供辅印匹配的非空、不重复标签。
5. **`Heroes/*.json`**（英雄基础定义）
   - `heroes[]`：每项含 `heroId`、`name`、`maxHp`、`initialHp`、`innateSkillIds[]`、`enabled`。
6. **`Seals/Main/*.json`**（主印定义）
   - `mainSeals[]`：每项含 `sealId`、`name`、`quality`（`Common`/`Rare`/`Epic`/`Legendary`）、`level`、`maxLevel`、`bindingScope`、`applicableHeroIds[]`、`excludedHeroIds[]`、`grantedSkillIds[]`、`duplicatePolicy`（`Reject`/`Merge`/`Independent`）、`exclusiveGroup`、`levels[]`、`enabled`；`levels[]` 必须覆盖品质最低级至 `maxLevel` 的连续整数等级。`levels[].skillLevels` 的键必须属于本印的 `grantedSkillIds`。
7. **`Seals/Support/*.json`**（辅印四类修正定义）
   - `supportSeals[]`：每项含 `sealId`、`name`、`quality`、`level`、`maxLevel`、`bindingScope`、`applicableHeroIds[]`、`excludedHeroIds[]`、`duplicatePolicy`（`Reject`/`Merge`/`Independent`）、`exclusiveGroup`、`levels[]`、`enabled`、`modifiers[]`。主辅印的英雄白/黑名单均须引用本批英雄定义，等级表加载后按等级升序保存。
   - 每条修正含 `modifierId`、`scope`、`target`、`kind`（`Probability` / `NumericParam` / `QuotaCostCondition` / `AppendedSubEffect`）、`parameter`、`op`、`value` 和 `priority`。目标填写已定义的 `skillId`，或用 `Tag:<标签>` 引用技能的 `tags[]`。`OwnerMainSeal` 可以加填从 0 开始的 `mainSlotIndex`，限定在对应主槽授予的技能。
   - `Target` 从判定前锁定的目标座位读取辅印，再按当前发动技能的 ID 或标签匹配。没有锁定座位时，该作用域在结算与诊断预览中均未激活。
   - 辅印等级值优先以 `modifierId` 为键。同一参数只出现一条修正时，可以回退到参数名或基础概率固定增量的 `BonusBp`。
   - `Probability` 允许 `AddBp`、`AddRelativeBp`、`ClampMin`、`ClampMax`、`Override`，值为整数。`NumericParam` 允许整数 `Add`。
   - `QuotaCostCondition` 允许整数 `Add`，也允许 `AppendCondition` 与 `ReplaceCondition`。条件操作的 `value` 为已注册谓词 ID 字符串。
   - `AppendedSubEffect` 允许 `AppendEffect`，`value` 必须为子效果对象，明确声明触发时点 `triggerTiming`、已注册处理器 `handlerId` 与参数对象 `params`（例如追摸 1 张牌写为 `{"triggerTiming": "OnSuccess", "handlerId": "EFF_DRAW_CARDS", "params": {"DrawCount": 1}}`）。
