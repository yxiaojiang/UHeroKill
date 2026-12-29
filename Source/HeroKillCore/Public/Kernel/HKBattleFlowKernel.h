// 版权与工程归属：HeroKill
// 职责：声明 Step M4 原生 C++ 全链路战斗内核 FHKBattleFlowKernel，统一承载攻防转移、伤害濒死、四步判定、多层无懈、锦囊与特殊交互帧栈。
// 依赖：UE Core、HKBattleFlowTypes.h、HKWindowScheduler.h、HeroKillCardZoneManager.h、HeroKillPlayerState.h、HeroKillBattleRng.h。
// 生命周期边界：纯 C++ 隔离战斗内核，热路径零 UObject、零浮点、零 I/O，零修改 HeroKillBattle.h 与旧测试。

#pragma once

#include "CoreMinimal.h"
#include "Decks/HeroKillCardZoneManager.h"
#include "Kernel/HKBattleFlowContexts.h"
#include "Kernel/HKBattleFlowTypes.h"
#include "Kernel/HKFramePool.h"
#include "Kernel/HKLoadoutAssembly.h"
#include "Kernel/HKProbabilityRuntime.h"
#include "Kernel/HKSealLinkage.h"
#include "Kernel/HKWindowScheduler.h"
#include "Players/HeroKillPlayerState.h"
#include "Probability/HeroKillBattleRng.h"
#include "Turns/HeroKillTurnPhase.h"

/**
 * M4 统一战斗内核：单一帧栈 + 唯一外层推进循环 Advance() + 全局唯一开放请求。
 */
class HEROKILLCORE_API FHKBattleFlowKernel
{
public:
	/**
	 * 白名单字符串安全编码工具（带长度遍历，完整转义反斜杠、引号与嵌入 U+0000，无截断无碰撞）。
	 * @param FieldPrefix 诊断字段前缀。
	 * @param Whitelist 待编码的原始白名单字符串数组。
	 * @return 安全转义后的确定性诊断文本。
	 */
	static FString EncodeWhitelistForDiagnostic(const FString& FieldPrefix, const TArray<FString>& Whitelist);

	/**
	 * 公开开局入口：校验 2..7 席双阵营、牌表、监听、配装与概率来源合法性并原子提交开局状态。
	 * @param Config 开局配置快照。
	 * @param OutError 失败时输出中文错误原因。
	 * @return 成功返回 true；失败返回 false 且内核状态保持零副作用不变。
	 */
	bool TryStart(const FHKBattleFlowStartConfig& Config, FString& OutError);

	/**
	 * 同局六阶段推进（Start → Judgment → Draw → Play → Discard → End 清理并轮转重置杀额度）。
	 * @param OutError 推进被拒绝或发生故障时输出中文错误原因。
	 * @return 合法推进（含正常挂起等待输入）返回 true；存在阻断或故障返回 false。
	 */
	bool TryAdvancePhase(FString& OutError);

	/**
	 * 出牌阶段主动结束出牌并进入弃牌阶段。
	 * @param Seat 请求结束出牌的席位号（须为当前回合归属席）。
	 * @param OutError 非法时输出中文错误原因（存在活跃帧或开放请求时零副作用拒绝）。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TryEndPlay(int32 Seat, FString& OutError);

	/** 持有者明确要求随结束出牌触发指定强制被动。Seat 为当前席，实例与世代必须匹配该席阶段结束监听。
	 * 预检失败返回 false，OutError 写明原因且不结束出牌；成功沿正常阶段链派发，可能挂起。 */
	bool TryEndPlayWithTrigger(int32 Seat, uint64 SourceInstanceId, uint32 SourceGeneration, FString& OutError);

	/**
	 * 弃牌阶段整批提交超额手牌弃置（经唯一移牌写点，弃空标记排除强运）。
	 * @param Seat 弃牌席位号（须为当前回合归属席且处于弃牌阶段）。
	 * @param EntityCardIds 待弃置的实体牌编号列表（须足额、去重且均位于本人手牌）。
	 * @param OutError 校验失败时输出中文错误原因并保持牌区零变更。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TryDiscardForTurn(int32 Seat, const TArray<int32>& EntityCardIds, FString& OutError);

	/** 只读获取当前全部活跃回合状态列表。 */
	const TArray<FHKFlowTurnStatus>& GetActiveTurnStatuses() const { return ActiveTurnStatuses; }

	/** 汇总 Seat 的生效光环，Excluded 为拟支付实体，非法或亡者席返回零修正。 */
	FHKAuraTotals GetAura(int32 Seat, const TSet<int32>& Excluded = {}) const;
	/** 返回 Seat 当前手牌上限，非法或亡者席返回零。 */
	int32 GetHandLimit(int32 Seat) const;

	/**
	 * 依法绑定或解绑门神保护关系（随指定者死亡或回合到点自动清理）。
	 * @param ProtectorSeat 门神保护者席位号。
	 * @param ProtectedSeat 被保护者席位号（传 INDEX_NONE 表示解除绑定）。
	 * @param BinderSeat 绑定指定者席位号。
	 * @param OutError 席位非法或对局未进行时输出中文错误原因。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TryBindMenShenProtection(int32 ProtectorSeat, int32 ProtectedSeat, int32 BinderSeat, FString& OutError);

	/**
	 * 出牌阶段主动技能入口（统一校验阶段、回合席、开放请求、目标上限、费用归属与唯一额度仲裁）。
	 * @param ActorSeat 发动者席位号。
	 * @param SkillId 目标主动技能定义标识。
	 * @param CostCardIds 支付费用实体牌编号列表（无费用时为空）。
	 * @param TargetSeat 目标席位号（自身目标传 ActorSeat）。
	 * @param OutError 校验失败或强制技能直触拒绝时输出中文错误原因（零副作用）。
	 * @return 成功提交并返回（含挂起或完成）返回 true；拒绝或故障返回 false。
	 */
	bool TryActivateActiveSkill(int32 ActorSeat, const FString& SkillId, const TArray<int32>& CostCardIds, int32 TargetSeat, FString& OutError);
	/** 只读预检、暂存、取消与提交主动技能意图（与 TryActivateActiveSkill 共用同一预检与执行链）。 */
	bool PreviewActiveSkillEligibility(int32 ActorSeat, const FString& SkillId, const TArray<int32>& CostCardIds, int32 TargetSeat, FString& OutError) const;
	bool TrySetActiveSkillIntent(const FHKActiveSkillIntent& Input, FString& OutError);
	bool TryCancelActiveSkillIntent(int32 Seat, FString& OutError);
	bool TryCommitActiveSkillIntent(int32 Seat, FString& OutError);
	const TOptional<FHKActiveSkillIntent>& GetActiveSkillIntent() const { return ActiveSkillIntent; }

	/**
	 * 发起攻击杀（外部仅允许出牌阶段主动杀，受限额外杀由内部规则路径发起；执行模拟支付预检与来源授权校验）。
	 * @param Input 攻击杀提交参数（含底牌、目标与可选转化来源身份）。
	 * @param OutRootEventId 成功时输出本次根事件编号；失败输出 0。
	 * @param OutError 校验失败或发生故障时输出中文错误原因（校验失败零副作用）。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TryBeginStrike(const FHKStrikeActionInput& Input, uint64& OutRootEventId, FString& OutError);

	/**
	 * 只读预检攻击杀意图是否合法（与 TryBeginStrike 共用同一套授权、支付后距离与目标上限判定源）。
	 * @param Input 拟发起的攻击杀输入。
	 * @param OutError 拒绝时输出中文错误原因。
	 * @return 合法返回 true，否则返回 false；全程零写入、零扣牌、零扣次、零抽样。
	 */
	bool PreviewStrikeEligibility(const FHKStrikeActionInput& Input, FString& OutError) const;

	/** 暂存已通过预检的攻击意图 Input，失败写 OutError 并保留原意图。 */
	bool TrySetStrikeIntent(const FHKStrikeActionInput& Input, FString& OutError);
	/** 取消 Seat 的攻击意图，错误席位或无意图返回 false 并写 OutError。 */
	bool TryCancelStrikeIntent(int32 Seat, FString& OutError);
	/** 重新校验并提交 Seat 的意图，成功返回根事件号，失败返回 false、Root 为零并写 OutError。 */
	bool TryCommitStrikeIntent(int32 Seat, uint64& Root, FString& OutError);

	/**
	 * 从当前出牌席手牌装入装备，按已启用定义确定槽位，同槽旧牌整批弃置。
	 * ActorSeat 为行动席，EntityCardId 为手牌实体，OutError 接收拒绝或故障原因。
	 * 成功或挂起返回 true，非法输入写前拒绝，预算故障封口并返回 false。
	 */
	bool TryPlayEquipment(int32 ActorSeat, int32 EntityCardId, FString& OutError);

	/**
	 * 出牌阶段主动使用实体药牌（校验启用与合法回复定义、自身目标、非满血；消费实体产 C03 并回复体力）。
	 * @param ActorSeat 使用者席位号。
	 * @param EntityCardId 手牌中的实体药牌编号。
	 * @param TargetSeats 目标席位列表（须仅含使用者自身）。
	 * @param OutError 校验失败或满血禁用时输出中文错误原因（零副作用）。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TryPlayPeachCard(int32 ActorSeat, int32 EntityCardId, const TArray<int32>& TargetSeats, FString& OutError);

	/**
	 * 出牌阶段主动使用判定摸牌示范牌（消费实体产 C03，执行红色四步判定，成功按牌序摸牌）。
	 * @param ActorSeat 使用者席位号。
	 * @param EntityCardId 手牌中的实体牌编号。
	 * @param TargetSeats 目标席位列表（须仅含使用者自身）。
	 * @param OutRootEventId 成功时输出根事件编号；失败输出 0。
	 * @param OutError 校验失败时输出中文错误原因（零副作用）。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TryPlayJudgmentDrawCard(int32 ActorSeat, int32 EntityCardId, const TArray<int32>& TargetSeats, uint64& OutRootEventId, FString& OutError);

	/**
	 * 放置延时锦囊到目标判定区（校验回合席、出牌阶段、持牌权与同名禁重，转化延时须具备 DelayedPlace 授权）。
	 * @param ActorSeat 放置者席位号。
	 * @param TargetSeat 目标判定区所属席位号。
	 * @param EntityCardId 用于放置的实体牌编号。
	 * @param EffectiveCardId 生效延时牌定义标识。
	 * @param bIsThunder 是否为手捧雷类型（需与牌定义一致）。
	 * @param OutError 校验失败时输出中文错误原因（零副作用）。
	 * @param SourceKey 可选转化来源技能键（原生放置留空）。
	 * @param SourceInstanceId 可选转化来源实例号。
	 * @param SourceGeneration 可选转化来源世代号。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TryPlaceDelayedTrick(int32 ActorSeat, int32 TargetSeat, int32 EntityCardId, const FString& EffectiveCardId, bool bIsThunder, FString& OutError,
		const FString& SourceKey = TEXT(""), uint64 SourceInstanceId = 0ULL, uint32 SourceGeneration = 0U);

	/**
	 * 发起锦囊（普通/群攻/决斗/借刀/五谷/休养，支持多层无懈、免疫、鲁莽改写与规则推导）。
	 * @param Input 锦囊提交参数。
	 * @param OutRootEventId 成功时输出本次根事件编号；失败输出 0。
	 * @param OutError 校验失败或发生故障时输出中文错误原因（校验失败零副作用）。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TryBeginTrick(const FHKTrickActionInput& Input, uint64& OutRootEventId, FString& OutError);

	/**
	 * 发起特殊交互（暗拼点、攻心先猜盲抽、舍身私密暂存直接分配）。
	 * @param Input 特殊交互提交参数（须携带规则签发的当回合单次机会来源与世代）。
	 * @param OutRootEventId 成功时输出本次根事件编号；失败输出 0。
	 * @param OutError 校验失败或缺少单次机会时输出中文错误原因（校验失败零副作用）。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TryBeginSpecialInteraction(const FHKSpecialInteractionInput& Input, uint64& OutRootEventId, FString& OutError);

	/**
	 * 提交全局唯一开放请求应答（校验身份五元组、请求种类与策略门禁，非法零副作用拒绝并保留原 RequestSeq）。
	 * @param Submission 统一决策提交载荷。
	 * @param OutError 校验拒绝或推进故障时输出中文错误原因。
	 * @return 合法受理并完成本次推进返回 true；拒绝或故障返回 false。
	 */
	bool SubmitDecision(const FHKFlowDecisionSubmission& Submission, FString& OutError);

	/**
	 * 唯一外层推进循环：驱动栈顶帧直至挂起、全栈结清、终局或故障封口。
	 * @return 返回七态推进结果之一（Completed / WaitingInput / Terminal / Faulted 等）。
	 */
	EHKStepOutcome Advance();

	/**
	 * 构造面向指定观察席的脱敏视图（涉暗手牌窗口对旁观席隐藏身份与序号；揭示后全席公开拼点/攻心/五谷牌）。
	 * @param ViewerSeat 观察者席位号。
	 * @return 面向该观察席的只读零泄密视图。
	 */
	FHKObserverView BuildObserverView(int32 ViewerSeat) const;

	// 只读状态查询
	bool IsStarted() const { return bStarted; }
	uint64 GetBattleId() const { return BattleId; }
	/** 返回开局时复制的内容版本，未开局时为空。 */
	const FString& GetContentVersion() const { return ContentVersion; }
	int32 GetTurnOwnerSeat() const { return TurnOwnerSeat; }
	EHeroKillTurnPhase GetPhase() const { return CurrentPhase; }
	int32 GetRoundNumber() const { return RoundNumber; }
	int32 GetCompletedRounds() const { return CompletedRounds; }
	int32 GetTurnNumber() const { return TurnNumber; }
	bool WasTurnInterruptedByDeath() const { return bCurrentTurnInterruptedByDeath; }
	EHKBattleOutcome GetOutcome() const { return Outcome; }
	bool HasOpenRequest() const { return OpenRequest.bOpen; }
	const FHKDecisionRequest& GetOpenRequest() const { return OpenRequest; }
	EHKFlowRequestKind GetOpenFlowRequestKind() const { return OpenFlowRequestKind; }
	uint64 GetOpenRequestOwnerEventId() const { return OpenRequest.SourceEventId; }
	uint64 GetTopFrameParentEventId() const { return FrameStack.Num() > 0 ? FrameStack.Last().ParentEventId : 0ULL; }
	int32 GetFrameStackDepth() const { return FrameStack.Num(); }
	int32 GetActiveContextSlotCount() const;
	int32 GetPoolSlotCapacityTotal() const;
	int32 GetPeakActiveContextSlotCount() const;
	SIZE_T GetPoolAllocatedBytes() const;
	const FHKBudgetState& GetBudget() const { return Budget; }
	const FHKFlowDiagnostic& GetDiagnostic() const { return Diagnostic; }
	const FHeroKillCardZoneManager& GetZones() const { return Zones; }
	const FHeroKillBattleRng& GetRng() const { return Rng; }
	const FHKSourceRegistry& GetRegistry() const { return Registry; }
	const FHeroKillPlayerState* FindPlayer(int32 Seat) const { return Players.IsValidIndex(Seat) ? &Players[Seat] : nullptr; }
	const TArray<FHKAtomicFactRecord>& GetPublishedFacts() const { return PublishedFacts; }
	const TArray<FHKAtomicFactRecord>& GetAuditRecords() const { return AuditRecords; }
	int32 CountAuditRecordsByMoment(EHKAtomicMoment Moment) const;
	const TArray<FString>& GetExecutionLog() const { return ExecutionLog; }
	int32 GetStrikesUsedThisTurn() const { return StrikesUsedThisTurn; }
	int32 CountFactsByMoment(EHKAtomicMoment Moment) const;
	EHeroKillCardSuit QueryEffectiveSuit(int32 HolderSeat, const FHeroKillEntityCard& Card) const;

	/** 只读读取最近一次攻防/伤害/判定/拼点/五谷结果摘要（便于业务验证与回归断言）。 */
	/** 返回最近一次根操作的虚拟牌快照，未转化时为空，下一根操作清理。 */
	const TOptional<FHeroKillVirtualCard>& GetLastVirtualCard() const { return LastVirtualCard; }
	int32 GetLastAttackId() const { return static_cast<int32>(LastAttackEventId); }
	EHKJudgmentOutcome GetLastJudgmentOutcome() const { return LastJudgmentOutcome; }
	int32 GetLastJudgmentResultCode() const { return static_cast<int32>(LastJudgmentOutcome); }
	int32 GetLastPindianWinnerSeat() const { return LastPindianWinnerSeat; }
	bool WasLastNullifyNegated() const { return bLastNullifyNegated; }
	const TArray<int32>& GetActiveHarvestPool() const { return ActiveHarvestPool; }
	/** 只读查询指定席位本回合是否已排程跳过指定阶段（等价原 ShouldSkipPlayThisTurn 等阶段跳过观察）。 */
	bool IsPhaseScheduledToSkip(int32 Seat, EHeroKillTurnPhase Phase) const
	{
		const TMap<EHeroKillTurnPhase, TArray<FString>>* SeatMap = ScheduledSkipPhases.Find(Seat);
		return SeatMap != nullptr && SeatMap->Contains(Phase);
	}
	/** 只读查询指定席位是否已排程跳过其下一整回合。 */
	bool IsFullTurnScheduledToSkip(int32 Seat) const { return ScheduledSkipFullTurns.Contains(Seat); }

#if WITH_DEV_AUTOMATION_TESTS
	/** 以下为规则内部隔离验证入口，仅自动化测试可见，生产包禁止外部玩家直接触发。 */
	bool ScheduleSkipPhase(int32 Seat, EHeroKillTurnPhase Phase, FString& OutError);
	bool ScheduleSkipFullTurn(int32 Seat, FString& OutError);
	bool TryAddTurnStatus(const FHKFlowTurnStatus& Status, FString& OutError);
	bool TryBeginDamage(const FHKDamageInput& Input, uint64& OutRootEventId, FString& OutError);
	bool TryLoseHp(int32 TargetSeat, int32 Amount, const FString& ReasonTag, FString& OutError);
	bool TryPayHp(int32 ActorSeat, int32 Amount, const FString& ReasonTag, FString& OutError);
	bool TryRecoverHp(int32 TargetSeat, int32 Amount, const FString& ReasonTag, int32& OutActualRecovered, FString& OutError);
	bool TryBeginJudgment(const FHKJudgmentInput& Input, uint64& OutRootEventId, FString& OutError);
	bool TryBeginDelayedJudgmentPhase(int32 OwnerSeat, uint64& OutRootEventId, FString& OutError);

	/** 测试专用延时布场入口：经唯一写点将指定实体牌置入目标判定区并建立延时绑定。 */
	bool TestOnly_PlaceDelayedTrickSetup(int32 OwnerSeat, int32 EntityCardId, const FString& EffectiveCardId, bool bIsThunder, FString& OutError);
	/** 测试专用授权来源注册入口：复用 FHKSourceRegistry 注册零底牌/转化授权来源并返回实例号与世代。 */
	bool TestOnly_RegisterAuthSource(const FHKSourceRegistrationSpec& Spec, uint64& OutSourceId, uint32& OutGeneration, FString& OutError);
	/** 测试专用来源失活入口：使指定实例号与世代失效，用于验证过期与重放拒绝。 */
	bool TestOnly_DeactivateSource(uint64 SourceInstanceId, uint32 ExpectedGeneration, FString& OutError);
	/** 测试专用内部反击机会触发入口：经内部反击路径发起受限反击杀，验证距离豁免与主动额度不变。 */
	bool TestOnly_TriggerCounterStrikeOpportunity(int32 AttackerSeat, int32 TargetSeat, const FString& SourceKey, uint64 SourceInstanceId, uint32 SourceGeneration, uint64& OutRootEventId, FString& OutError);
	/** 测试专用受控白名单出杀入口：仅用于隔离验证响应白名单编码与诊断保真，不开放给正式玩家路径。 */
	bool TestOnly_BeginStrikeWithWhitelist(const FHKStrikeActionInput& Input, uint64& OutRootEventId, FString& OutError);
	/** 测试专用受控白名单锦囊入口：仅用于隔离验证无懈白名单编码与诊断保真，不开放给正式玩家路径。 */
	bool TestOnly_BeginTrickWithWhitelist(const FHKTrickActionInput& Input, uint64& OutRootEventId, FString& OutError);
	/** 测试专用受控攻心入口：仅用于测试构造固定目标手牌验证结算区清理与死后退回。 */
	bool TestOnly_BeginGongxinWithHeldCard(const FHKSpecialInteractionInput& Input, uint64& OutRootEventId, FString& OutError);

	/** 仅测试读取事件、事实、批次、提交、请求、伤害、目标项与令牌的下一编号。 */
	TArray<uint64> TestOnly_GetNextIds() const;
	/** 夹具调整存活席体力上限并同步当前体力，Seat 为席位，NewMax 为正值。无变化返回成功，非法或故障返回 false 并写 OutError。 */
	bool TestOnly_ChangeMaxHp(int32 Seat, int32 NewMax, FString& OutError);
	bool TestOnly_SetSeatHp(int32 Seat, int32 NewHp, FString& OutError);
	bool TestOnly_SetTurnOwnerSeat(int32 Seat, FString& OutError);
	bool TestOnly_SetSeatAliveTransition(int32 Seat, bool bAlive, FString& OutError);
	bool TestOnly_SetMaxRootBudget(int32 NewBudget, FString& OutError);
	bool TestOnly_SetSeatProfile(int32 Seat, const FHKSeatCombatProfile& Profile, FString& OutError);
	bool TestOnly_AddListener(const FHKFlowListenerSpec& Spec, uint64& OutSourceId, FString& OutError);
	/** 在空闲对局以指定原因提交一批合法移牌，驱动正式写点和监听，失败返回错误。 */
	bool TestOnly_CommitMoveBatch(FHKCardMoveWriteInput Move, FHKCardMoveWriteResult& Result, FString& OutError);
	/** 将原根已发布的事实重新递交给正式调度入口，验证同载荷幂等和冲突拒绝。 */
	bool TestOnly_ReplayFact(const FHKAtomicFactRecord& Fact, FString& OutError);
	bool TestOnly_MoveCardDirect(int32 EntityCardId, const FHeroKillCardLocation& ToLoc, FString& OutError);
	bool TestOnly_ForceMarkSeatDeadForTerminal(int32 Seat, FString& OutError);
	bool TestOnly_SetSeatSpecialDeathTransfer(int32 DyingSeat, int32 ReceiverSeat, FString& OutError);
	bool TestOnly_PushFaultProbeFrame(bool bEmptyWaitingInput, FString& OutError);
	int32 TestOnly_GetWindowPoolCapacity() const { return WindowPool.GetSlotCapacity(); }
	int32 TestOnly_GetWindowPoolPeakActive() const { return WindowPool.GetPeakActiveCount(); }
	bool TestOnly_IsPoolSlotValid(EHKFlowFrameKind Kind, int32 PoolIdx, uint32 Generation) const;
	uint64 TestOnly_GetTopProgress() const { return ComputeTopFrameProgressFingerprint(); }
	/** 读取开局解析后的装备规则，供测试查询实际牌面修正，引用随本局有效。 */
	const TMap<FString, FHKCardEquipRuleInfo>& TestOnly_GetEquipRules() const { return EquipRulesByCardId; }
	EHKFlowFrameKind TestOnly_GetTopFrameKind() const { return FrameStack.Num() > 0 ? FrameStack.Last().Kind : EHKFlowFrameKind::None; }
	TArray<EHKFlowFrameKind> TestOnly_GetFrameStackKinds() const;
	/** 返回完整帧栈各层内容摘要（含非顶层帧的步骤、根/父/子事件号与槽位世代），供拒绝前后快照比对。 */
	FString TestOnly_GetFrameStackSnapshot() const;
	/** 读取挂起攻击的目标项和顺次弃置进度。两帧均有效时返回真，否则返回假。 */
	bool TestOnly_GetDiscardProgress(uint64& OutTargetItemId, int32& OutTargetIndex, int32& OutCompleted) const;
	bool TestOnly_HasPendingChildResult() const;
	bool TestOnly_HasPendingContinuations() const;
	bool TestOnly_PushDeathFinalizeForTerminalProbe(int32 DyingSeat, int32 KillerSeat, FString& OutError);
	bool TestOnly_PushLoseHpForTerminalProbe(int32 TargetSeat, FString& OutError);
	bool TestOnly_PushDelayedSettleForTerminalProbe(int32 OwnerSeat, FString& OutError);
	/** 仅下一次配装技能判定使用指定强制结果，记为强制测试，不进自然分母。 */
	void TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce Force) { NextLoadoutRollForce = Force; }
	/** 仅测试：下一次 SubmitDecision 受理并发布事实后、续体推进前注入一次不可恢复故障。 */
	void TestOnly_SetFailAfterDecisionCommit(bool bEnable);
	/** 仅测试：向底层牌区注入一次回收完成但补摸前失败的故障标志。 */
	void TestOnly_SetFailAfterRecycle(bool bEnable);
	void TestOnly_SetFailBeforeDelayedDraw(bool bEnable);
	bool TestOnly_ValidateAndPlaceCustomDelayed(int32 ActorSeat, int32 TargetSeat, int32 EntityCardId, const FHKTestDelayedSpec& Spec, FString& OutError);
	bool TestOnly_AddTempStatusContributor(int32 Seat, const FString& SkillId, const FString& StatusId, EHeroKillSameNameConflictPolicy Policy, int32 BonusBp, uint64& OutSourceId, FString& OutError);
	bool TestOnly_RemoveTempStatusContributor(int32 Seat, const FString& SkillId, const FString& StatusId, FString& OutError);
	void TestOnly_AddEffectiveSuitRule(const FHKEffectiveSuitRule& Rule) { EffectiveSuitRules.Add(Rule); }
#endif

	/**
	 * 统一来源多令牌封锁入口：对指定来源附加封锁令牌，跨监听、权限与四象限同步生效。
	 * @param SourceInstanceId 目标来源实例号。
	 * @param Token 封锁原因令牌（非空；同一令牌幂等）。
	 * @param OutError 来源不存在或令牌为空时输出中文错误原因。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TryDisableSourceByToken(uint64 SourceInstanceId, const FString& Token, FString& OutError);

	/**
	 * 统一来源多令牌解封入口：移除指定封锁令牌，全部令牌清空后恢复生效。
	 * @param SourceInstanceId 目标来源实例号。
	 * @param Token 待移除的封锁令牌。
	 * @param OutError 来源不存在或令牌非法时输出中文错误原因。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TryEnableSourceByToken(uint64 SourceInstanceId, const FString& Token, FString& OutError);

	/**
	 * 为指定席位原子装载或替换手工主辅印配装（与正式配装按席双向写前互斥，失败零副作用）。
	 * @param OwnerSeat 目标席位号。
	 * @param Bindings 待装载的主辅印槽位绑定数组。
	 * @param OutError 席位越界、与正式配装冲突或绑定非法时输出中文错误原因。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TryBindSeatSealLoadout(int32 OwnerSeat, const TArray<FHKSealSlotBinding>& Bindings, FString& OutError);

	/**
	 * 交换指定席位两个等价辅印槽位（仅变更槽位号，业务修正键与结算序保持完全不变；与正式配装互斥）。
	 * @param OwnerSeat 目标席位号。
	 * @param SlotA 辅印槽位 A。
	 * @param SlotB 辅印槽位 B。
	 * @param OutError 槽位非法或与正式配装冲突时输出中文错误原因（零副作用）。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TrySwapSeatSupportSlots(int32 OwnerSeat, int32 SlotA, int32 SlotB, FString& OutError);

	/**
	 * 修改指定席位的一个正式印槽（空印 ID 表示卸下，同印改等级沿用原技能实例与计次；与手工主辅印互斥）。
	 * 允许在请求挂起时调用：待确认技能按新配装重算，已锁定技能不受影响；失败时零副作用。
	 * @param Seat 目标席位号。
	 * @param Slot 新的槽位配置。
	 * @param OutSlotError 失败时输出结构化槽位错误（含 ConflictingSlot 冲突槽回指）。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TrySetSeatLoadoutSlot(int32 Seat, const FHeroKillSealSlot& Slot, FHeroKillSealSlotError& OutSlotError);
	/** TrySetSeatLoadoutSlot 文本错误重载：失败时将结构化错误原因写入 OutError。 */
	bool TrySetSeatLoadoutSlot(int32 Seat, const FHeroKillSealSlot& Slot, FString& OutError);

	/**
	 * 整席原子替换正式印槽（规则与单槽修改一致，与手工主辅印互斥，失败零副作用）。
	 * @param Seat 目标席位号。
	 * @param Slots 新的完整印槽列表。
	 * @param OutSlotError 失败时输出结构化槽位错误与冲突槽回指。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TrySetSeatLoadoutSlots(int32 Seat, const TArray<FHeroKillSealSlot>& Slots, FHeroKillSealSlotError& OutSlotError);
	/** TrySetSeatLoadoutSlots 文本错误重载：失败时将结构化错误原因写入 OutError。 */
	bool TrySetSeatLoadoutSlots(int32 Seat, const TArray<FHeroKillSealSlot>& Slots, FString& OutError);

	/**
	 * 按当前来源与指定事件目标生成本席正式辅印绑定诊断。
	 * @param Seat 查询席位号。
	 * @param TargetSeat 可选事件目标席位号；INDEX_NONE 表示无事件目标。
	 * @return 与单将校验口径一致的辅印绑定诊断列表。
	 */
	TArray<FHeroKillSealBindingDiagnostic> GetSeatLoadoutDiagnostics(int32 Seat, int32 TargetSeat = INDEX_NONE) const;

	/**
	 * 只读访问正式配装运行期状态（含各席当前槽位、有效来源与静态目录）。
	 * @return FHKLoadoutRuntime 只读常量引用。
	 */
	const FHKLoadoutRuntime& GetLoadoutRuntime() const { return LoadoutRuntime; }

	/**
	 * 按稳定业务键汇总指定席位宿主技能的手工四象限有效快照（确认期锁值）。
	 * @param OwnerSeat 宿主技能所属席位号。
	 * @param SkillId 宿主技能标识。
	 * @param BaseLimitPerTurn 基础每回合次数上限。
	 * @param BaseCostDiscardCount 基础弃牌费用张数。
	 * @param bIsMandatorySkill 是否为强制触发技能。
	 * @return 汇总后的只读四象限有效快照。
	 */
	FHKSealEffectiveSnapshot ResolveSeatSkillSnapshot(
		int32 OwnerSeat,
		const FString& SkillId,
		int32 BaseLimitPerTurn,
		int32 BaseCostDiscardCount,
		bool bIsMandatorySkill) const;

	/**
	 * 注册并绑定战斗运行期概率来源至 FHKSourceRegistry（支持同实例跨通道共享唯一额度仲裁、封锁与换代）。
	 * @param Spec 概率来源配置（含钩子类型、判定单位、基础万分比与可选已有来源实例/世代）。
	 * @param OutSourceInstanceId 成功时输出绑定的来源实例号；失败输出 0。
	 * @param OutGeneration 成功时输出绑定的来源世代号；失败输出 0。
	 * @param OutError 参数非法、同组重复或来源校验失败时输出中文错误原因（零副作用）。
	 * @return 成功返回 true，否则返回 false。
	 */
	bool TryRegisterCombatProbSource(
		const FHKProbSourceSpec& Spec,
		uint64& OutSourceInstanceId,
		uint32& OutGeneration,
		FString& OutError);

	/** 只读读取最近一次战斗内追加子效果实际执行列表与中止原因（供预算/阵亡截断对账）。 */
	const TArray<FString>& GetLastAppendedEffectsExecuted() const { return LastAppendedEffectsExecuted; }
	const FString& GetLastAppendedEffectsStopReason() const { return LastAppendedEffectsStopReason; }

	/**
	 * 纯值派生指定席位对某原始花色的有效花色（结合活跃 EffectiveSuitRules 与席位光环，不改实体原牌面）。
	 * @param RawSuit 实体牌原始花色。
	 * @param Seat 当前持有者或判定者席位号。
	 * @return 派生后的有效花色。
	 */
	EHeroKillCardSuit ResolveEffectiveSuitForSeat(EHeroKillCardSuit RawSuit, int32 Seat) const;

	/** 只读/可变访问 M5 统一概率与漏斗运行期。 */
	const FHKProbabilityRuntime& GetProbabilityRuntime() const { return ProbRuntime; }
	FHKProbabilityRuntime& GetMutableProbabilityRuntime() { return ProbRuntime; }

	/** 只读/可变访问 M5 主辅印四象限联动运行期。 */
	const FHKSealLinkageRuntime& GetSealLinkage() const { return SealLinkage; }
	FHKSealLinkageRuntime& GetMutableSealLinkage() { return SealLinkage; }

	/** 只读/可变访问三路隔离随机管理器。 */
	const FHeroKillBattleRng& GetBattleRng() const { return Rng; }
	FHeroKillBattleRng& GetMutableBattleRng() { return Rng; }

private:
	using EFlowTurnResumeStep = EHKFlowTurnResumeStep;
	using EFlowPeachResumeStep = EHKFlowPeachResumeStep;
	using EFlowJudgmentDrawResumeStep = EHKFlowJudgmentDrawResumeStep;
	using FFlowFrame = FHKFlowFrame;

	using FStrikeContext = FHKStrikeContext;
	using FDamageContext = FHKDamageContext;
	using FDyingContext = FHKDyingContext;
	using FDeathContext = FHKDeathContext;
	using FJudgmentContext = FHKJudgmentContext;
	using FDelayedSettleContext = FHKDelayedSettleContext;
	using FTrickContext = FHKTrickContext;
	using FNullifyContext = FHKNullifyContext;
	using FSeqDiscardContext = FHKSeqDiscardContext;
	using FWindowContext = FHKWindowContext;
	using FSpecialInterContext = FHKSpecialInterContext;

	// 核心调度与工具方法（HKBattleFlowKernel.cpp）
	bool IsExternalMutationBlocked(FString& OutError) const;
	bool IsFrameAlive(int32 FrameIdx, uint64 ExpectedEventId) const;
	bool HasPushedChildAbove(int32 FrameIdx, uint64 ExpectedEventId) const;
	uint64 ComputeTopFrameProgressFingerprint() const;
	void ResetDiagnosticAndCommand(const FString& CommandStr, const TArray<FString>& Inputs);
	void AppendDiagnosticInput(const FString& StepInput);
	bool TryReserveBudgetSlots(int32 Slots, const FString& SourceTag, FString& OutError);
	void ReleaseReservedBudgetSlots(int32 Slots);
	void ConsumeReservedBudgetSlots(int32 Slots);
	bool TryReserveAndConsumeBudget(int32 Slots, const FString& SourceTag, FString& OutError);
	bool CanSeatPayDiscardCost(int32 Seat, int32 RequiredCount = 1) const;
	int32 GetEffectiveListenerCostCount(const FHKFlowListenerSpec& Spec, const FHKSourceInstance& Inst, const FHKAtomicFactRecord& Fact) const;
	/** 强制监听的有效选牌费用大于 0 时返回 true 并给出原因；收集、重验与执行共用这一处判断。 */
	bool IsMandatoryListenerBlockedByCost(const FHKFlowListenerSpec& Spec, const FHKSourceInstance& Inst, const FHKAtomicFactRecord& Fact, FString& OutReason) const;
	void LogIsolatedListener(const FHKSourceInstance& Inst, const FHKAtomicFactRecord& Fact, const FString& Reason);
	void LogIsolatedCandidate(const FHKCandidateEntry& Entry, const FHKAtomicFactRecord& Fact, const FString& Reason);
	/** 单一锚点与额度重验函数：核对席位/锚点键/实例号/世代、封锁与额度，出队/确认/费用后恢复共用。 */
	bool RevalidateListenerAnchorAndQuota(const FHKCandidateEntry& Entry, const FHKAtomicFactRecord& Fact, const FHKEffectiveSkill* LockedOverride, bool bCheckMandatoryAndCost, bool& bOutTransientShortage, FString& OutReason) const;
	bool IsListenerCandidateCurrentlyExecutable(const FHKCandidateEntry& Entry, const FHKAtomicFactRecord& Fact, bool& bOutTransientShortage, FString& OutReason) const;
	bool HasAnyListenerForMoment(EHKAtomicMoment Moment) const;
	bool HasAnyListenerForAnyMoment(const TArray<EHKAtomicMoment>& Moments) const;
	bool HasAnyExecutableListenerForProjections(const TArray<FHKAtomicFactRecord>& Projections) const;
	void CollectFilteredCandidatesForFact(const FHKAtomicFactRecord& Fact, TArray<FHKCandidateEntry>& OutFiltered, TArray<TPair<uint64, FString>>* OutIsolated = nullptr) const;
	bool PreviewCardMoveNeedsWindow(const FHKCardMoveWriteInput& Input, bool bPushWindow, bool& bOutNeedsWindow, FString& OutError) const;
	bool PreviewDrawNeedsWindow(const FHKDrawWriteInput& Input, bool bPushWindow, bool& bOutNeedsWindow, FString& OutError) const;
	bool HasPendingRootContinuation() const
	{
		return PendingActiveSource != 0 || bPendingActiveSkillDraw
			|| PendingActiveSkillAppendedCursor < PendingActiveSkillSnap.OrderedAppendedEffectIds.Num()
			|| PeachResumeStep != EFlowPeachResumeStep::None
			|| JudgmentDrawResumeStep != EFlowJudgmentDrawResumeStep::None;
	}
	bool BeginStrikeInternal(const FHKStrikeActionInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError,
		FTrickContext* PendingCollateral = nullptr, uint64 TrustedOpportunitySeq = 0ULL, bool bSkipAuthQuotaCheck = false);
	bool ValidateStrikePrecheck(const FHKStrikeActionInput& Input, bool bInternalCall, bool bAllowCollateralOpenReq,
		uint64 TrustedOpportunitySeq, bool bSkipAuthQuotaCheck, FString& OutStrikeDefKey, uint64& OutMatchedAuthId,
		FHKSeatActionModifiers& OutMods, FString& OutError) const;
	bool BeginTrickInternal(const FHKTrickActionInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError);
	bool BeginSpecialInteractionInternal(const FHKSpecialInteractionInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError);
	void ExpireSpecialInteractionOpportunities();
	static bool HasExplicitSourceFields(const FHKFlowDecisionSubmission& Sub, bool bIgnoreActionKey = false);
	/** 统一决策提交策略门禁：按请求种类写前校验转化标志、特化标志与来源字段一致性。 */
	static bool ValidateDecisionSubmissionPolicy(const FHKFlowDecisionSubmission& Sub, FString& OutError, bool bAllowExplicitJudgeSource = false);
	/** 统一装备监听生命周期同步：装备入槽自动绑定监听与新世代，离槽/替换注销旧实例。 */
	bool SyncEquipmentListenersForCardMove(const FHKCardMoveWriteInput& Input, FHKSourceRegistry& Sources,
		TMap<int32, TArray<uint64>>& Bound, TMap<uint64, FHKFlowListenerSpec>& Listeners, uint64& Seq, FString& OutError) const;
	/** 统一授权底牌约束校验（数量上下限、装备区许可、有效花色与颜色），供主动转化与响应收集共用。 */
	bool ValidateAuthorizedBackingCardConstraints(int32 Seat, uint64 MatchedAuthSourceId, const TArray<const FHeroKillEntityCard*>& BackingCards, FString& OutError, int32 ScopeSeat = INDEX_NONE) const;
	/** 统一响应底牌收集与授权预检：禁双报、原生仅收单实体牌，授权转化支持单/多底牌整批原子校验。 */
	bool TryCollectAuthorizedResponseBackingCards(int32 Seat, const FHKFlowDecisionSubmission& Sub, EHKCardRole RequiredRole, EHKSourceAuthPurpose Purpose, const FString& EffectiveCardId, bool bAllowEquipmentOnConvert, TArray<const FHeroKillEntityCard*>& OutCards, uint64& OutMatchedAuthId, FString& OutError, uint64 ExplicitOpportunitySeq = 0ULL, const TArray<FString>* OptionalNativeWhitelist = nullptr) const;
	bool TryResolveDelayedCardDefinition(const FString& CardId, bool& bOutIsThunder) const;
	bool BeginDamageInternal(const FHKDamageInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError);
	bool LoseHpInternal(int32 TargetSeat, int32 Amount, const FString& ReasonTag, bool bInternalCall, FString& OutError);
	bool BeginJudgmentInternal(const FHKJudgmentInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError);
	bool BeginDelayedJudgmentPhaseInternal(int32 OwnerSeat, bool bInternalCall, uint64& OutRootEventId, FString& OutError);
	bool CommitRecovery(int32 TargetSeat, int32 Amount, const FString& ReasonTag, uint64 ParentEventId, int32& OutActualRecovered, FString& OutError);
	bool ExecuteRecoverHpInCurrentRoot(int32 TargetSeat, int32 Amount, const FString& ReasonTag, uint64 ParentEventId, int32& OutActualRecovered, FString& OutError);
	bool BeginFreshRootScope(const FString& CommandStr, const TArray<FString>& Inputs, bool bChargeInitialRootBudget, FString& OutError, bool bMarkTurnLifecycle = false);
	void PumpTurnLifecycle();
	void FinishInterruptedTurnIfIdle();
	void RotateToNextAliveTurnOwner();
	void ClearMenShenBindingsForSeat(int32 Seat);
	void CleanupDeadSeatFromRound(int32 DeadSeat);
	void ClearAllPendingContinuations();
	void SealFault(EHKFaultCode Code, const FString& LastSource, const FString& Reason);
	bool PushFrame(EHKFlowFrameKind Kind, uint64 ParentEventId, int32 PoolIdx, uint32 PoolGen, bool bChargeBudget, uint64& OutEventId, FString& OutError, bool bUseReservedSlot = false, bool bUseCurrentRootAsEventId = false);
	void ReleasePoolSlot(EHKFlowFrameKind Kind, int32 PoolIdx, uint32 PoolGen);
	void AbortAllFramesForTerminal(EHKBattleOutcome NewOutcome);
	bool CheckAndTriggerImmediateTerminal();
	EHKStepOutcome OpenResponseRequest(uint64 SourceEventId, int32 Seat, EHKFlowRequestKind Kind, const FString& Key, TArray<FHKRequestOption> Options = {});
	bool PublishActionPreflight(EHKAtomicMoment Moment, int32 Actor, int32 Target, const FString& Key,
		TFunction<bool(FHKBattleFlowKernel&, FString&)> Resume, bool& bDeferred, FString& Error);
	bool PublishSkillMoment(EHKAtomicMoment Moment, int32 Actor, int32 Target, uint64 SourceId,
		const FString& Skill, uint64 Parent, int32 Result, FString& Error);
	void OpenFlowRequest(uint64 SourceEventId, int32 ResponderSeat, EHKFlowRequestKind FlowKind, bool bCanDecline, const FString& PromptKey, TArray<FHKRequestOption> Options);
	void RecordRequestMoment(EHKAtomicMoment Moment, uint64 SourceEventId, uint64 RequestSeq, int32 ResponderSeat, EHKFlowRequestKind FlowKind, const FString& Tag);
	void RecordControlMoment(EHKAtomicMoment Moment, uint64 EventId, uint64 ParentEventId, int32 FrameKind, uint64 UnitIdx, const FString& Tag);
	void RecordLoadoutConfirmOutcome(const FHKCandidateEntry& Cand, const FHKAtomicFactRecord& Fact, uint64 WindowEventId, bool bPlayerDeclined, bool bCancelPayment);
	bool PublishAndPushWindow(const TArray<FHKAtomicFactRecord>& Projections, uint64 ParentEventId, bool bChargeBudget, FString& OutError, bool bUseReservedSlot = false, const TArray<TArray<FHKCandidateEntry>>* FrozenCandidates = nullptr);
	bool PublishSingleFact(EHKAtomicMoment Moment, EHKUnitKind UnitKind, uint64 UnitIndex, const FHKFactParticipants& Participants, int32 Amount, const FString& ReasonTag, uint64 FactParentEventId, uint64 ExplicitEventId, uint64 ExplicitDamageId, bool bPushWindow, bool bChargeBudget, FString& OutError, bool bUseReservedSlot = false, uint64 ExplicitWindowParentEventId = 0ULL);
	bool RecycleSettlementCardsForEvent(uint64 OwnerEventId, int32 ActorSeat, FString& OutError, bool bPushWindow = true);
	bool CommitCardMove(FHKCardMoveWriteInput Input, bool bPushWindow, FHKCardMoveWriteResult& OutResult, FString& OutError, bool bUsePreReservedSlot = false);
	bool CommitDrawCards(FHKDrawWriteInput Input, bool bPushWindow, FHKCardMoveWriteResult& OutResult, FString& OutError);
	EHKCardRole ResolveNativeCardRole(const FString& CardId) const;
	bool ValidateSourceAuthorization(int32 Seat, const FString& SourceKey, uint64 SourceInstanceId, uint32 SourceGeneration, EHKSourceAuthPurpose Purpose, EHKCardRole RequiredRole, const FString& EffectiveCardId, bool bIsZeroBacking, uint64 CurrentOpportunitySeq, uint64* OutMatchedInstanceId = nullptr, bool bCheckQuota = true, int32 ScopeSeat = INDEX_NONE) const;
	void ConsumeSourceAuthorization(uint64 SourceInstanceId, bool bQuotaHandledByListener = false, int32 ScopeSeat = INDEX_NONE);
	bool IsConvertSourceAuthorizedForRole(int32 Seat, const FString& SourceKey, EHKCardRole RequiredRole, EHKSourceAuthPurpose Purpose = EHKSourceAuthPurpose::None, uint64 SourceInstanceId = 0ULL, uint32 SourceGeneration = 0U, const FString& EffectiveCardId = TEXT(""), uint64* OutMatchedInstanceId = nullptr, uint64 ExplicitOpportunitySeq = 0ULL, int32 ScopeSeat = INDEX_NONE) const;
	bool IsCardAuthorizedForRole(int32 Seat, const FHeroKillEntityCard& Card, EHKCardRole RequiredRole, const FString& SourceKey, bool bUseVirtualConvert, EHKSourceAuthPurpose Purpose = EHKSourceAuthPurpose::None, uint64 SourceInstanceId = 0ULL, uint32 SourceGeneration = 0U, const FString& EffectiveCardId = TEXT(""), uint64* OutMatchedInstanceId = nullptr, uint64 ExplicitOpportunitySeq = 0ULL, int32 ScopeSeat = INDEX_NONE) const;
	static bool IsSupportedListenerAction(EHKFlowListenerAction Action, bool bAllowTestConfirmOnly, FString& OutError);
	/** 监听注册统一校验：动作受支持，且伤害修正只能订阅 H02。 */
	static bool ValidateListenerSpec(const FHKFlowListenerSpec& Spec, bool bAllowTestConfirmOnly, FString& OutError);
	int32 ComputeDuelRequiredSlash(int32 OpponentSeat) const;
	bool CanSeatLvZhiPoisonKill(int32 ResponderSeat, int32 DyingSeat) const;
	bool CanSeatNormalRescue(int32 ResponderSeat, int32 DyingSeat) const;
	int32 GetSeatOffsetOrder(int32 StartSeat, int32 Offset) const;
	bool IsSeatAlive(int32 Seat) const;
	FHKSeatCombatProfile GetProfile(int32 Seat) const;

	// 各子系统帧步进与决策处理（按帧索引访问，禁止跨扩容持有栈或池元素引用）
	EHKStepOutcome StepStrikeFrame(int32 FrameIdx);
	bool HandleStrikeDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);
	void LockStrikeTargetSnapshots(FStrikeContext& Ctx);
	void EvaluateStrikeTargetDefenseMarks(FStrikeContext& Ctx, FHKStrikeTargetItem& Item);

	EHKStepOutcome StepDamageFrame(int32 FrameIdx);
	/** 把修正量加到 H02 事实所属、尚未扣血的那笔伤害上；找不到对应伤害帧返回 false。 */
	bool ApplyPendingDamageDelta(const FHKAtomicFactRecord& Fact, int32 Delta, const FString& SkillId);
	bool HandleDamageDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);
	EHKStepOutcome StepDyingFrame(int32 FrameIdx);
	bool HandleDyingDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);
	EHKStepOutcome StepDeathFrame(int32 FrameIdx);

	EHKStepOutcome StepJudgmentFrame(int32 FrameIdx);
	bool HandleJudgmentDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);
	bool PublishDelayedMoment(const FDelayedSettleContext& Ctx, EHKAtomicMoment Moment, uint64 FrameEvent, uint64 ItemEvent);
	bool PassThunder(FDelayedSettleContext& Ctx, uint64 EventId);
	EHKStepOutcome StepDelayedSettleFrame(int32 FrameIdx);

	bool IsInAttackRange(int32 Holder, int32 Victim, const TSet<int32>& Excluded) const;
	bool IsCollateralStillValid(const FTrickContext& Ctx) const;
	bool FinishCollateral(FTrickContext& Ctx, int32 FrameIdx, bool bYield, FString& OutError);
	EHKStepOutcome StepTrickFrame(int32 FrameIdx);
	bool HandleTrickDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);
	EHKStepOutcome StepNullifyFrame(int32 FrameIdx);
	bool HandleNullifyDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);

	EHKStepOutcome StepSeqDiscardFrame(int32 FrameIdx);
	bool HandleSeqDiscardDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);
	EHKStepOutcome StepWindowFrame(int32 FrameIdx);
	bool HandleWindowDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);
	bool ExecuteWindowListenerAction(const FHKCandidateEntry& Cand, const FHKFlowListenerSpec& Spec, const FHKAtomicFactRecord& Fact, uint64 WindowEventId);
	static uint64 ResolveSettlementOwnerEventId(const FHKAtomicFactRecord& Fact);

	bool CanStartPindian(const FHKSpecialInteractionInput& Input) const;
	EHKStepOutcome StepSpecialInterFrame(int32 FrameIdx);
	bool HandleSpecialInterDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);

	// 多来源四象限与统一概率运行期战斗接入助手（HKBattleFlowSealsAndProb / HKBattleFlowCombatProb / HKBattleFlowQuotaAndModifiers）
	bool InitializeStartSealsAndProb(const FHKBattleFlowStartConfig& Config, int32 LocalSeatCount, FHKSourceRegistry& LocalRegistry, const FHKLoadoutRuntime& LocalLoadout, const TMap<uint64, FHKFlowListenerSpec>& LocalListeners, uint64& InOutLocalCommitSeq, FHKSealLinkageRuntime& OutLocalSealLinkage, TArray<FHKProbSourceSpec>& OutLocalProbSources, FString& OutError) const;
	bool PrepareOpeningStateAndFacts(const FHKBattleFlowStartConfig& Config, const TArray<FHeroKillPlayerState>& LocalPlayers, FHeroKillCardZoneManager& LocalZones, FHKSourceRegistry& LocalRegistry, uint64& InOutLocalCommitSeq, uint64& InOutLocalNextFactId, TMap<FString, FHKActiveSkillSpec>& OutActiveSkills, TMap<FString, uint64>& OutActiveSkillSourceIds, TArray<FHKAtomicFactRecord>& OutOpeningFacts, FString& OutError) const;
	bool TryBindAndValidateProbSource(const FHKProbSourceSpec& Spec, int32 LocalSeatCount, FHKSourceRegistry& TargetRegistry, const FHKLoadoutRuntime& TargetLoadout, const FHKSealLinkageRuntime& TargetSealLinkage, const TMap<uint64, FHKFlowListenerSpec>& TargetListeners, FHKLoadoutRuntime::FIsSeatAlive IsAlive, uint64& InOutCommitSeq, const TArray<FHKProbSourceSpec>& ExistingSources, FHKProbSourceSpec& OutBound, FString& OutError) const;
	static FHKSourceQuotaPolicy ResolveSourceQuotaPolicyWithState(const FHKSourceInstance& Inst, const FHKSourceRegistry& TargetRegistry, const FHKLoadoutRuntime& TargetLoadout, const FHKSealLinkageRuntime& TargetSealLinkage, const TMap<uint64, FHKFlowListenerSpec>& TargetListeners, FHKLoadoutRuntime::FIsSeatAlive IsAlive, const FHKEffectiveSkill* LockedOverride = nullptr, int32 TargetSeat = INDEX_NONE);
	FHKSourceQuotaPolicy ResolveSourceQuotaPolicy(const FHKSourceInstance& Inst, const FHKEffectiveSkill* LockedOverride = nullptr, int32 TargetSeat = INDEX_NONE) const;
	static bool HasAvailableQuotaForPolicy(const FHKSourceInstance& Inst, const FHKSourceQuotaPolicy& Policy, int32 PendingReservedCount = 0);
	bool HasAvailableQuotaWithSeals(const FHKSourceInstance& Inst, const FHKEffectiveSkill* LockedOverride = nullptr, int32 TargetSeat = INDEX_NONE) const;
	/** 按唯一额度仲裁层核验来源在位、世代、封锁与有效额度并立即实扣一次；失败返回 false 且零写入。 */
	bool TryConsumeSourceQuotaUnified(uint64 SourceInstanceId, uint32 SourceGeneration, FString& OutError, const FHKEffectiveSkill* LockedOverride = nullptr, int32 TargetSeat = INDEX_NONE, bool bAllowHistoricalSnapshot = false);
	EHKProbQuotaLockResult TryLockProbQuotaBeforeRoll(const FHKProbSourceSpec& Spec, const FHKEffectiveSkill* LockedOverride = nullptr, int32 TargetSeat = INDEX_NONE);
	bool FinalizeProbQuotaAfterRoll(const FHKProbSourceSpec& Spec, bool bSuccess, FString& OutError, const FHKEffectiveSkill* LockedOverride = nullptr, int32 TargetSeat = INDEX_NONE);
	/** 统一支付后动作修正视图：为出杀、锦囊、主动技能与转化授权提供一致的距离、目标数与限次修正。 */
	FHKSeatActionModifiers ResolveSeatActionModifiers(int32 ActorSeat, const FString& ActionSkillKey, uint64 SourceInstanceId, int32 TargetSeat, const TSet<int32>& ExcludedCardIds) const;
	void CollectActiveProbSourcesForHooks(const TArray<EHKProbHookKind>& Hooks, int32 AttackerSeat, int32 DefenderSeat, TArray<FHKProbSourceSpec>& OutSources) const;
	bool EvaluateCombatProbBatchWithQuota(const TArray<FHKProbSourceSpec>& BatchSources, const FHKProbOpportunityContext& ProbCtx, const TCHAR* FaultTag, TArray<FHKProbJudgmentRecord>& OutNewRecs);
	bool EvaluateCombatStrikeDefenseProb(FStrikeContext& Ctx, FHKStrikeTargetItem& Item, uint64 StrikeEventId);
	bool EvaluateCombatStrikeEmpowerProb(FStrikeContext& Ctx, FHKStrikeTargetItem& Item, uint64 StrikeEventId, int32& OutEmpowerBonus);
	bool EvaluateCombatPostDamageProb(int32 FrameIdx, int32 PoolIdx, uint32 PoolGen, uint64 DamageEventId, bool& bOutPushedChild);
	bool EvaluateCombatGroupTrickProb(FTrickContext& Ctx, uint64 TrickEventId);
	bool ExecuteNextAppendedSubEffectInBattle(const FHKSealEffectiveSnapshot& Snap, int32& InOutCursor, int32 ActorSeat, int32 TargetSeat, uint64 ParentEventId, bool& bOutPushedChild, FString& OutStopReason);
	bool HasAnyNullifyAuthSource(int32 Seat) const;

	// 配装技能装配、确认锁定与效果队列（HKLoadoutFlow / HKActiveSkillFlow）
	bool InitializeStartLoadouts(const FHKBattleFlowStartConfig& Config, FHKSourceRegistry& LocalRegistry, uint64& InOutLocalCommitSeq, TMap<uint64, FHKFlowListenerSpec>& InOutListeners, FHKLoadoutRuntime& OutRuntime, FString& OutError) const;
	static bool SyncLoadoutListeners(const FHKLoadoutRuntime& Runtime, const FHKSourceRegistry& SourceRegistry, TMap<uint64, FHKFlowListenerSpec>& InOutListeners, FString& OutError);
	/** 解析配装技能对指定目标的有效定义，并核验在位、目标规则、条件、效果、额度；失败时给出原因且无副作用。 */
	bool EvaluateLoadoutSkill(const FHKSourceInstance& Inst, int32 TargetSeat, FHKEffectiveSkill& OutEffective, FString& OutReason) const;
	bool EvaluateLoadoutTrigger(const FHKSourceInstance& Inst, const FHKAtomicFactRecord& Fact, FHKEffectiveSkill& OutEffective, FString& OutReason) const;
	bool ValidateLoadoutCostCards(int32 Seat, const FHeroKillSkillDefinition& Def, const TArray<int32>& CardIds, FString& OutError) const;
	/** 非配装转化来源直接放行；配装转化要求底牌数等于有效费用，且不带追加效果。 */
	bool ValidateLoadoutConvert(const FHKSourceInstance& Inst, int32 BackingCount, FString& OutError, int32 ScopeSeat) const;
	bool BeginLoadoutTrigger(const FHKCandidateEntry& Cand, const FHKAtomicFactRecord& Fact, uint64 WindowEventId);
	bool ExecuteLockedLoadoutSkill(uint64 WindowEventId);
	bool RunLoadoutEffects(uint64 WindowEventId);
	void FinishLoadoutEffects(FWindowContext& Window);
	bool TryActivateLoadoutSkill(int32 ActorSeat, const FHKSourceInstance& Inst, const TArray<int32>& CostCardIds, int32 TargetSeat, FString& OutError);
	bool IsSecretHandRequestKind(EHKFlowRequestKind Kind) const;

	// 成员状态
	bool bStarted = false;
	uint64 BattleId = 0ULL;
	uint64 BattleSeed = 0ULL;
	FString ContentVersion;
	int32 SeatCount = 2;
	int32 FirstActiveSeat = 0;
	int32 TurnOwnerSeat = 0;
	EHeroKillTurnPhase CurrentPhase = EHeroKillTurnPhase::Play;
	int32 BaseDrawPerTurn = 2;
	int32 MaxRounds = 100;
	int32 RoundNumber = 1;
	int32 CompletedRounds = 0;
	int32 TurnNumber = 1;
	// 仅根用牌结清后可仿用，响应不覆盖，下一张主动牌占位。
	TOptional<FHKStrikeActionInput> StrikeIntent;
	TOptional<FHKActiveSkillIntent> ActiveSkillIntent;
	TOptional<FHeroKillVirtualCard> LastVirtualCard;
	FString LastSettledGroupCard;
	int32 LastGroupTurn = INDEX_NONE;
	int32 LastGroupActor = INDEX_NONE;
	int32 StrikesUsedThisTurn = 0;
	bool bCurrentTurnInterruptedByDeath = false;
	bool bInTurnLifecycleRoot = false;
	bool bAnyProgressThisRound = false;
	bool bPendingDrawReplaced = false;
	int32 PendingDrawModifierDelta = 0;
	EFlowTurnResumeStep TurnResumeStep = EFlowTurnResumeStep::None;
	EHeroKillTurnPhase PendingPhaseTarget = EHeroKillTurnPhase::Start;
	int32 PendingRoundStartSeat = INDEX_NONE;
	TArray<FHKFlowTurnStatus> ActiveTurnStatuses;
	// 每席同一阶段只跳一次，按排程顺序保留不同原因。
	TMap<int32, TMap<EHeroKillTurnPhase, TArray<FString>>> ScheduledSkipPhases;
	TSet<int32> ScheduledSkipFullTurns;
	TSet<int32> PendingSeatsThisRound;
	EHKBattleOutcome Outcome = EHKBattleOutcome::InProgress;

	uint64 NextEventId = 1ULL;
	uint64 NextFactId = 1ULL;
	TMap<uint64, int32> DispatchedFactIndices;
	uint64 NextBatchId = 1ULL;
	uint64 NextCommitSeq = 1ULL;
	uint64 NextRequestSeq = 1ULL;
	uint64 NextPrivateRequestSeq = 1000001ULL;
	uint64 NextDamageId = 1ULL;
	uint64 NextTargetItemId = 1ULL;
	uint64 NextOpaqueToken = 9001ULL;
	uint64 NextPrivateOpaqueToken = 10000001ULL;
	uint64 CurrentRootEventId = 0ULL;
	uint64 LastAttackEventId = 0ULL;
	EHKJudgmentOutcome LastJudgmentOutcome = EHKJudgmentOutcome::Unmatched;
	int32 LastPindianWinnerSeat = INDEX_NONE;
	TArray<int32> LastRevealedPindianCardIds;
	int32 LastRevealedGongxinCardId = FHeroKillEntityCard::InvalidEntityCardId;
	bool bLastNullifyNegated = false;

	FHeroKillCardZoneManager Zones;
	FHeroKillBattleRng Rng;
	TArray<FHeroKillPlayerState> Players;
	FHKSourceRegistry Registry;
	TMap<FString, FHKCardEquipRuleInfo> EquipRulesByCardId;
	TMap<FString, FHKCardEffectParamOverride> CardEffectParamsByCardId;
	TMap<FString, FHKActiveSkillSpec> ActiveSkillsByKey;
	TMap<FString, uint64> ActiveSkillSourceIdsByKey;
	bool bResumingAction = false;
	bool bResumingOpportunity = false;
	bool bPendingActiveSkillStart = false;
	uint64 PendingActiveSource = 0;
	bool bPendingActiveSkillDraw = false;
	int32 PendingActiveSkillActor = INDEX_NONE;
	int32 PendingActiveSkillTarget = INDEX_NONE;
	int32 PendingActiveSkillDrawCount = 0;
	FString PendingActiveSkillId;
	EFlowPeachResumeStep PeachResumeStep = EFlowPeachResumeStep::None;
	int32 PendingPeachActorSeat = INDEX_NONE;
	int32 PendingPeachHealAmount = 0;
	uint64 PendingPeachUseEventId = 0ULL;
	FString PendingPeachReasonTag;
	EFlowJudgmentDrawResumeStep JudgmentDrawResumeStep = EFlowJudgmentDrawResumeStep::None;
	int32 PendingJudgmentDrawActorSeat = INDEX_NONE;
	int32 PendingJudgmentDrawCount = 0;
	uint64 PendingJudgmentDrawUseEventId = 0ULL;
	FString PendingJudgmentDrawReasonTag;
	TMap<int32, FHKSeatCombatProfile> SeatProfiles;
	TMap<uint64, FHKFlowListenerSpec> ListenersBySourceId;
	TMap<FString, TArray<FHKFlowListenerSpec>> EquipListenersByCardId;
	TMap<int32, TArray<uint64>> EquipBoundSourceIdsByEntityId;
	TArray<FHKEffectiveSuitRule> EffectiveSuitRules;
	FHKProbabilityRuntime ProbRuntime;
	FHKSealLinkageRuntime SealLinkage;
	FHKLoadoutRuntime LoadoutRuntime;
	EHeroKillPermyriadForce NextLoadoutRollForce = EHeroKillPermyriadForce::None;
#if WITH_DEV_AUTOMATION_TESTS
	bool bTestFailAfterDecisionCommit = false;
	bool bTestFailBeforeDelayedDraw = false;
#endif
	TMap<uint64, int32> PendingOnSuccessQuotaReservations; // 按成功计次来源在抽样前的逻辑预占数
	TArray<FHKProbSourceSpec> RegisteredProbSources;
	TArray<FString> LastAppendedEffectsExecuted;
	FString LastAppendedEffectsStopReason;
	FHKSealEffectiveSnapshot PendingActiveSkillSnap;
	int32 PendingActiveSkillAppendedCursor = 0;
	TArray<FHKSpecialDepEdge> SpecialDependencies;
	TMap<FString, int32> SpecialDepOrderBySkillId;
	TMap<int32, uint64> EquipEntityToSourceId;
	TMap<int32, FHKDelayedCardBinding> DelayedBindings;
	TMap<int32, int32> SpecialDeathTransferTargetBySeat;
	TMap<FHKOpportunityKey, EHKOpportunityStatus> GlobalOpportunityStates;
	TArray<int32> ActiveHarvestPool;

	TArray<FFlowFrame> FrameStack;
	THKFrameContextPool<FStrikeContext> StrikePool;
	THKFrameContextPool<FDamageContext> DamagePool;
	THKFrameContextPool<FDyingContext> DyingPool;
	THKFrameContextPool<FDeathContext> DeathPool;
	THKFrameContextPool<FJudgmentContext> JudgmentPool;
	THKFrameContextPool<FDelayedSettleContext> DelayedPool;
	THKFrameContextPool<FTrickContext> TrickPool;
	THKFrameContextPool<FNullifyContext> NullifyPool;
	THKFrameContextPool<FSeqDiscardContext> SeqDiscardPool;
	THKFrameContextPool<FWindowContext> WindowPool;
	THKFrameContextPool<FSpecialInterContext> SpecialInterPool;

	FHKDecisionRequest OpenRequest;
	EHKFlowRequestKind OpenFlowRequestKind = EHKFlowRequestKind::None;
	uint64 LastCompletedRootEventId = 0ULL;
	uint64 LastClosedRequestSeq = 0ULL;
	FHKBudgetState Budget;
	FHKFlowDiagnostic Diagnostic;
	TArray<FHKAtomicFactRecord> PublishedFacts;
	TArray<FHKAtomicFactRecord> AuditRecords;
	uint64 NextAuditFactId = 1ULL;
	TArray<FString> ExecutionLog;
};
