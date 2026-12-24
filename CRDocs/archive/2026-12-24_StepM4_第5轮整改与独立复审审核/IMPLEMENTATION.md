# 实施与自测记录（IMPLEMENTATION｜第 5 轮归档完整正文）

## 第 5 轮｜Step M4 整改交接（`HK-CORE-007`｜R4 OPEN 残余收口，交接独立 L2 复审）

- **本轮边界**：仅处理 `M4-R1-01/02/04/05/07/08/09` 的具体残余；`M4-R1-03/06` 已核销项、全部既有通过用例和 `M2-D03` 已通过证据保持不变；不进入 M5，不写入 `APPROVED`。
- **三项独立反例**：新增 [`HeroKillM4ReviewR4Test.cpp`](../../../Source/HeroKillTests/Private/HeroKillM4ReviewR4Test.cpp)，分别固化 `HeroKill.M4.ReviewR4.CardIdentity`、`DrawTarget`、`MenShenBinder`，每案独立开局并断言拒绝后的牌区、体力、帧栈或合法绑定边界。
- **R4-01/02/05**：阶段事实的父链改用当前根事件；锦囊单底牌未经转化授权必须与 `EffectiveCardId` 精确一致，未知牌名不再默认通过；`NormalDraw` 只能行动席自摸两张；门神绑定必须由存活的当前行动席在出牌阶段发起。
- **R4-04/07**：判定翻牌先按 J04 事实做预算预检，改判移牌、回收、取判定牌和借刀取武器走实际移牌监听；新增可消费预留槽参数，联合预留不再先释放再重复收费；`TryPayHp`/`TryRecoverHp` 先按完整事实投影匹配监听并在开放请求期间拒绝外部绕过调用。
- **R4-08/09**：正式 53 项逐名有效断言独立登记在 [`M4_MIGRATION_53.md`](../../M4_MIGRATION_53.md)；补齐 M2-D02 杀分支紧预算合法交闪与嵌入零字符拒绝的对等断言。M2-D02/D03 仍保持 `DEFERRED`，本轮只补证据，不提前核销。
- **第 2 轮归档**：已在本轮送审前完整归档至 [`archive/2026-12-24_StepM4_第2轮整改与独立复审审核/INDEX.md`](../2026-12-24_StepM4_第2轮整改与独立复审审核/INDEX.md)，并更新 [`archive/INDEX.md`](../INDEX.md)。

### 本轮五项硬门禁

已完成并登记：静态红线扫描 281 个手写文件（ERROR 0/WARN 0）、UE 5.4.3 编译退出码 0、独立全量无头自动化 346/346 成功、`git diff --check` 与 `git diff --cached --check` 零报错、构建脏产物与既有用例守恒检查通过。全量报告为 [`Run_20261224_093056_75ac8d/index.json`](../../../AutomationReports/Run_20261224_093056_75ac8d/index.json)；状态仅置 `READY_FOR_REVIEW`，交接独立 L2 复审。
