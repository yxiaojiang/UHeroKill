# 独立审核记录（REVIEW）· Step 19A 第 2 轮归档

## Step 19A 第 2 轮独立审核

- **结论**　`REJECTED`，`L2`，2026-12-13。`S19A-R1-01`、`S19A-R1-02` 仍为 P1 `OPEN`，`S19A-R1-03` 已 `RESOLVED`。P0、P2 无。
- **复审范围**　`main` 工作区第 2 轮送审改动（`HEAD=f4afc85`，Step 19 代码基线 `e7e213e`）。依据为定稿 §2、Step 19A 验收标准与第 1 轮的恢复条件。 [定稿](../../../PlanDocs/HK-CORE-002/PROPOSAL.md#L40-L86) · [第 2 轮实施记录](IMPLEMENTATION.md)

### S19A-R1-01　普通用药仍可在空定义表下消费非回复牌（P1 `OPEN`）

- **已复核**　伤害、回复、判定、区域和事件收尾的内部写入口已收归私有。现有 `PendingZeroMutationAndFormalRecover` 通过，覆盖响应挂起和错座位时的拒绝，以及有定义的合法药牌一次消费、回血、根帧收尾和下一命令。 [伤害接口](../../../Source/HeroKillCore/Public/Effects/HeroKillDamagePlay.h#L54) · [回归用例](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L106)
- **剩余阻塞**　`TryStart` 仍允许空 `CardsById`。`TryUseRecoverCard` 仅在快照非空时验证实体是否为已启用的回复牌，因此空快照可把任意手牌当药。额外探针使用空定义表正常开局，出牌期以 `CARD_DEMO_STRIKE` 调用正式用药。调用成功，体力由 3 变为 4，移牌序号由 3 变为 5。 [用药预检](../../../Source/HeroKillCore/Private/Effects/HeroKillVitality.cpp#L38) · [探针 `RecoverWithoutDefinition`](../../../AutomationReports/S19A_R2_ReviewerProbes_20261213_220158_643/index.json)
- **恢复条件**　正式用药在分配事件前确认实体具有本局已启用的回复牌定义。空快照、查不到该牌或该牌不具备回复效果时明确拒绝，体力、牌区、事件计数及随机流零变更。保留空定义快照的开局兼容性及正式合法用药正例。

### S19A-R1-02　判定预算已修复，超限诊断仍无法还原实际输入（P1 `OPEN`）

- **已复核**　外层判定阶段先建立根操作。预算 4 时两张延时牌完整结算后归零，预算 2 时第二次翻牌前拦截并保留 6 张摸牌，预算 3 时第二次弃置前拦截。空堆回收也在洗牌抽数前拦截。 [判定推进](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L76) · [回归用例](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L238)
- **剩余阻塞**　`InputSequence` 只记录部分参数。杀省略基础伤害、限次与白名单，锦囊只记目标数量，放置延时牌省略谓词和效果参数，回合弃牌只记数量。超限时又以最后一条输入是否等于根命令决定是否追加根命令，响应已入列时会将原有根命令重复追加。额外探针在相同种子和预算 1 下分别以基础伤害 3 和 4 打出杀，随后通过正式响应放弃防御。两局均在扣血前超限，`InputSequence` 完全相同，且根命令各出现两次，末条为重复的根命令。 [杀命令记录](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L123) · [预算诊断生成](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L125) · [探针 `BudgetDiagnosticInputFidelity`](../../../AutomationReports/S19A_R2_ReviewerProbes_20261213_220158_643/index.json)
- **恢复条件**　记录影响结算的实际输入值，保留真实提交顺序和超限触发输入。根命令与其响应按发生顺序各记录一次，允许两个独立操作合法提交相同参数。补回归确认同种子下不同伤害输入可区分，跨挂起超限时响应位于根命令之后，且保留原有判定预算与移牌、扣血、抽数前置拦截用例。

### S19A-R1-03　延时谓词移牌前预检与部分提交封口（`RESOLVED`）

- `TryPlace` 在开启根操作、分配编号或移牌前拒绝非法谓词及负摸牌数，`TryFlip` 复用同一校验。在独立回归中，默认空谓词和非法花色、颜色、点数均无副作用，下一座位可推进到出牌。夹具另证实判定阶段已翻牌、弃置后再遇到无绑定牌会进入内部故障态并封锁重试。 [延时出牌预检](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L11) · [谓词规则](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L35) · [回归用例](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L386)

### 独立验证

- `Tools\Scripts\BuildEditor.bat` 使用本机源码版 UE 5.4.3（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`），`HeroKillEditor Win64 Development` 返回 `0`。临时探针编译通过，移除后调用引擎 `Build.bat` 加 `-NoUBTMakefiles` 重新链接成功。采用 VS2022 14.38.33145 / MSVC 14.38.33130 / SDK 10.0.19041.0。
- 独立运行 `Tools\Scripts\RunHeadlessTests.bat`，现有 61 项全部通过，失败、漏跑、警告和进行中均为 0，进程退出码为 0。与第 1 轮的 58 项相比，仅新增执行者交接中的 3 项。三份 `Config/*.ini` 的 SHA-256 前后一致。移除探针并重新链接后再跑全量，仍为 61 项全部通过，探针发现数为 0。 [首次报告](../../../AutomationReports/S19A_R2_Reviewer_20261213_220040_027/index.json) · [最终报告](../../../AutomationReports/S19A_R2_Reviewer_Final_20261213_220445_460/index.json)
- 独立探针命令使用 `--filter StartsWith:HeroKill.S19A.R2Reviewer`，两项均因上述断言失败，自动化结束码 `-1`、Windows 脚本退出码 `255`。临时探针源码已移除。最长送审源码为 `HeroKillS19AHardeningTest.cpp`（862 行），两条 Git 差异检查均通过，无构建产物纳入跟踪。 [独立探针报告](../../../AutomationReports/S19A_R2_ReviewerProbes_20261213_220158_643/index.json)
- 证据限于 Windows Editor、Core 无头用例与实际源码。Step 19B、Step 20 及独立发布包维持原验收安排。
