// 版权与工程归属：HeroKill
// 职责：声明 Step 20 技能执行器（主动技意图提交、被动强制锁定技自动结算、被动可选先确认与概率判定、计次落账与效果选择）。
// 依赖：UE Core、FHeroKillPermyriad、FHeroKillProbPipeline、FHeroKillSkillRegistry。不创建 UObject。
// 生命周期边界：执行器本身无状态；跨挂起的触发队列续体与执行日志由 FHeroKillBattle 持有。

#pragma once

#include "CoreMinimal.h"
#include "Probability/HeroKillFunnel.h"
#include "Probability/HeroKillPermyriad.h"
#include "Probability/HeroKillProbPipeline.h"
#include "Skills/HeroKillSkillRegistry.h"

class FHeroKillBattle;
struct FHeroKillResponse;

/**
 * 单次技能触发或主动发动的执行记录（Step 20）。
 * 职责：完整记录重验跳过、玩家放弃、确认锁定修正、扣费、计次落账时机、概率判定与效果生效结果，供日志与自动化断言核对。
 * 依赖：EHeroKillSkillTriggerMode。
 * 生命周期边界：值类型，按执行顺序追加至 FHeroKillBattle::SkillExecutionLog。
 */
struct HEROKILLCORE_API FHeroKillSkillExecutionRecord
{
	/** 对应的技能稳定实例 ID。 */
	uint64 StableInstanceId = 0ULL;

	/** 技能定义 ID。 */
	FString DefId;

	/** 持有者座位。 */
	int32 OwnerSeat = -1;

	/** 触发监听时点（主动技为 "ActivePlayPhase"）。 */
	FString ListenTiming;

	/** 发动方式。 */
	EHeroKillSkillTriggerMode TriggerMode = EHeroKillSkillTriggerMode::Active;

	/** 是否在出队或确认重验时被跳过。 */
	bool bSkipped = false;

	/** 跳过原因（未跳过时为空）。 */
	FString SkipReason;

	/** 是否由玩家在「是否发动技能」请求中主动放弃。 */
	bool bDeclined = false;

	/** 是否已确认发动（主动提交 / 强制自动 / 可选确认）。 */
	bool bConfirmed = false;

	/** 确认时锁定的最终万分比阈值。 */
	int32 FinalThreshold = 0;

	/** 确认时锁定的主印授予技能等级，普通技能沿用等级 0。 */
	int32 SkillLevel = 0;

	/** 概率判定是否成功。 */
	bool bRollSuccess = false;

	/** 本次判定是否真实消费了技能随机流。 */
	bool bConsumedSkillStream = false;

	/** 是否为测试夹具强制注入结果（不进入自然触发率分母）。 */
	bool bForcedTest = false;

	/** 派发后续效果/子事件前瞬间，该实例已落账的本回合已用次数。 */
	int32 UsedThisTurnBeforeEffect = 0;

	/** 派发后续效果/子事件前瞬间，该实例已落账的整局已用次数。 */
	int32 UsedThisMatchBeforeEffect = 0;

	/** 最终效果是否已生效。 */
	bool bEffectApplied = false;

	/** 判定成功后目标是否中途失效（后续失效不撤销已完成判定与计次）。 */
	bool bTargetLostAfterRoll = false;

	/** 效果最终作用的目标座位（无目标时为 -1）。 */
	int32 ChosenTargetSeat = -1;

	/** 效果最终选择的分支名（无分支时为空）。 */
	FString ChosenBranch;

	/** 实际支付的费用牌实体 ID 列表。 */
	TArray<int32> PaidCostCardIds;

	/** 确认时锁定的修正流水线日志。 */
	TArray<FString> LockedModifierLog;

	/** 本次随父事件单独压栈执行的辅印追加子效果轨迹（ChildEventId:ParentEventId:SourceKey:ModifierId:HandlerId）。 */
	TArray<FString> ExecutedSubEffectTrace;
};

/**
 * 进行中的技能触发队列续体状态（Step 20）。
 * 职责：在被动可选技能等待确认（SkillConfirm）或判定成功后等待目标/分支选择（SkillEffectTarget）期间保存队列游标与上下文。
 * 依赖：FHeroKillSkillQueue、FHeroKillSkillRecheckContext、FHeroKillProbModifier、FHeroKillSkillExecutionRecord。
 * 生命周期边界：由 FHeroKillBattle 私有持有，整个触发队列收尾后重置。
 */
struct FHeroKillSkillTriggerContinuation
{
	/** 是否处于活跃技能触发队列或主动技后续选择中。 */
	bool bActive = false;

	/** true 表示本次触发由空栈开启根事件；false 表示在已有父事件上压入子事件。 */
	bool bOwnsRootEvent = false;

	/** 本次技能执行绑定的事件帧 ID。 */
	uint64 EventId = 0ULL;

	/** 触发监听时点名（主动技为 "ActivePlayPhase"）。 */
	FString ListenTiming;

	/** 排序后的候选触发队列。 */
	FHeroKillSkillQueue Queue;

	/** 当前处理到的队列下标。 */
	int32 Cursor = 0;

	/** 触发时传入的目标与事件上下文。 */
	bool bHasBaseTargetSeat = false;
	int32 BaseTargetSeat = -1;
	uint64 BaseContextEventId = 0ULL;

	/** 本次触发周期传入的概率修正列表（确认发动瞬间按当时有效集合锁定）。 */
	TArray<FHeroKillProbModifier> Modifiers;

	/** true 表示当前挂起等待 SkillConfirm；false 表示不处于确认等待。 */
	bool bWaitingConfirm = false;

	/** true 表示当前挂起等待 SkillEffectTarget（判定已成功、计次已落账）。 */
	bool bWaitingEffectTarget = false;

	/** true 表示本次 SkillEffectTarget 开放了目标座位选择；false 表示目标已锁定。 */
	bool bWaitingTargetSelection = false;

	/** true 表示本次 SkillEffectTarget 开放了效果分支选择；false 表示无分支选择。 */
	bool bWaitingBranchSelection = false;

	/** true 表示本次技能触发由濒死救回后的伤害后事件发起，收尾时须接续完成伤害父事件。 */
	bool bResumeDamageParentOnFinish = false;
	bool bResumeDamageRootOwned = false;
	uint64 ResumeDamageRootEventId = 0ULL;

	/** true 表示本次嵌套触发复用了父事件帧（用于同事件去重验证），收尾时不弹出父事件帧（Step 21）。 */
	bool bReusedParentEventFrame = false;

	/** true 表示子技能队列曾挂起等待外部响应，子队列异步收尾后须自动恢复本父续体（Step 21）。 */
	bool bResumeParentOnChildFinish = false;

	/** S28A-R1-01：true 表示本队列启动在“已让位外层 SkillConfirm”的嵌套业务帧之上，异步收尾弹回外层后须继续恢复栈顶嵌套帧。 */
	bool bResumeOuterFrameOnFinish = false;

	/** 当前正在执行中的技能实例号（供嵌套子链校验 ReentryPolicy::Deny 使用，Step 21）。 */
	uint64 ExecutingInstanceId = 0ULL;

	/** 当前等待目标/分支选择时暂存的执行记录（已含锁定阈值、扣费、计次与判定结果）。 */
	FHeroKillSkillExecutionRecord PendingEffectRecord;

	/** 等待目标或分支选择时锁定的技能定义，避免挂起期间换印改写已确认效果。 */
	TOptional<FHeroKillSkillDefinition> PendingEffectDefinition;

	/** true 表示因嵌套子时点挂起，当前技能的辅印追加子效果延后至子时点弹栈恢复后执行（Step 25）。 */
	bool bHasPendingAppendedEffects = false;

	/** 延后执行的辅印追加子效果快照（挂起瞬间锁定，避免挂起期间换印改写）。 */
	TArray<FHeroKillSealAppendedRuntimeEffect> PendingAppendedEffects;

	/** 对应主技能执行记录在 SkillExecutionLog 中的下标，用于恢复后回写子效果轨迹与生效标记。 */
	int32 PendingAppendedLogIndex = INDEX_NONE;

	/** 延后追加子效果的作用目标座位与分支名。 */
	int32 PendingAppendedTargetSeat = -1;
	FString PendingAppendedChosenBranch;

	/** 延后写入七级漏斗所需的键与强制测试标记。 */
	FHeroKillFunnelKey PendingAppendedFunnelKey;
	bool bPendingAppendedForcedTest = false;

	/** Step 28B：当前机会中已被 Cancel 关闭的可选技能持有者座位。 */
	TSet<int32> CancelledOptionalOwners;

	/** 重置续体全部字段。 */
	void Reset()
	{
		bActive = false;
		bOwnsRootEvent = false;
		EventId = 0ULL;
		ListenTiming.Reset();
		Queue = FHeroKillSkillQueue();
		Cursor = 0;
		bHasBaseTargetSeat = false;
		BaseTargetSeat = -1;
		BaseContextEventId = 0ULL;
		Modifiers.Reset();
		bWaitingConfirm = false;
		bWaitingEffectTarget = false;
		bWaitingTargetSelection = false;
		bWaitingBranchSelection = false;
		bResumeDamageParentOnFinish = false;
		bResumeDamageRootOwned = false;
		ResumeDamageRootEventId = 0ULL;
		bReusedParentEventFrame = false;
		bResumeParentOnChildFinish = false;
		bResumeOuterFrameOnFinish = false;
		ExecutingInstanceId = 0ULL;
		PendingEffectRecord = FHeroKillSkillExecutionRecord();
		PendingEffectDefinition.Reset();
		bHasPendingAppendedEffects = false;
		PendingAppendedEffects.Reset();
		PendingAppendedLogIndex = INDEX_NONE;
		PendingAppendedTargetSeat = -1;
		PendingAppendedChosenBranch.Reset();
		PendingAppendedFunnelKey = FHeroKillFunnelKey();
		bPendingAppendedForcedTest = false;
		CancelledOptionalOwners.Reset();
	}
};

/**
 * 技能发动与触发执行器（Step 20）。
 * 职责：
 *   1. 主动技能：出牌阶段提交前取消零损耗，正式提交后扣费、计次、判定并执行效果；
 *   2. 被动强制技能（锁定技）：仅监听事件与条件匹配时自动入队结算，绝不弹确认提示；
 *   3. 被动可选技能（含概率可选技）：先发出 SkillConfirm 询问，放弃不扣费/不计次/不抽数/不入分母；
 *      确认且复验通过后锁定修正并扣费，按发动或按成功在派发子事件前落账计次，判定成功后再请求目标或分支选择。
 * 依赖：FHeroKillBattle（友元）、FHeroKillProbPipeline、FHeroKillPermyriad、FHeroKillFunnel。
 * 生命周期边界：纯静态无状态入口；续体状态存放在 FHeroKillBattle 内部。
 */
class HEROKILLCORE_API FHeroKillSkillExecutor
{
public:
	/**
	 * 委托技能效果模块只读校验处理器、发动方式与效果顺序。
	 * 参数：Def - 技能定义；OutError - 空列表、处理器未实现或组合不支持时的中文原因。
	 * 返回值：全部可执行返回 true；否则返回 false 且不消耗任何费用、次数或随机数。
	 */
	static bool ValidateExecutableEffects(const FHeroKillSkillDefinition& Def, FString& OutError);

	/**
	 * 只读校验费用牌列表是否满足技能定义（张数、去重、在持有者手牌区、可选颜色门槛）。
	 * 参数：Battle - 当前对局；OwnerSeat - 持有者座位；Def - 技能定义；CostEntityCardIds - 提交的费用牌；OutError - 失败原因。
	 * 返回值：全部满足返回 true；失败时零变更。
	 */
	static bool ValidateSkillCostCards(
		const FHeroKillBattle& Battle,
		int32 OwnerSeat,
		const FHeroKillSkillDefinition& Def,
		const TArray<int32>& CostEntityCardIds,
		FString& OutError);

	/**
	 * 派发指定监听时点的全部被动触发技能（强制锁定技自动结算，可选技挂起等待 SkillConfirm）。
	 * 参数：
	 *   Battle - 目标对局；
	 *   TimingName - 监听时点名称（仅匹配 Def.ListenTiming == TimingName 的技能）；
	 *   bHasTargetSeat / TargetSeat - 事件自带的技能效果目标上下文（无目标时 bHasTargetSeat = false）；
	 *   Modifiers - 本次触发可见的概率修正集合；
	 *   OutError - 失败原因。
	 * 返回值：执行完成或合法挂起等待外部响应返回 true；预算超限、不支持的强制技费用或参数非法返回 false。
	 */
	static bool TryTriggerTiming(
		FHeroKillBattle& Battle,
		const FString& TimingName,
		bool bHasTargetSeat,
		int32 TargetSeat,
		const TArray<FHeroKillProbModifier>& Modifiers,
		FString& OutError);

	/**
	 * 正式伤害后被动技能派发入口：严格区分造成伤害角色（AfterDealDamage）与受到伤害角色（AfterTakeDamage），
	 * 并为每条监听技能独立解析效果目标；收集前先执行资格重验，隔离单个不可执行监听者，无合格监听者时零事件分配。
	 * 参数：
	 *   Battle - 目标对局；
	 *   DamageSourceSeat - 造成伤害的座位（无来源伤害为 -1）；
	 *   DamageTargetSeat - 受到伤害的座位；
	 *   Modifiers - 本次伤害后触发可见的概率修正集合；
	 *   OutError - 失败原因（例如确有合格监听者但超出事件预算）。
	 * 返回值：派发完成或合法挂起等待外部响应返回 true；状态异常或预算超限返回 false。
	 */
	static bool TryDispatchPostDamage(
		FHeroKillBattle& Battle,
		int32 DamageSourceSeat,
		int32 DamageTargetSeat,
		const TArray<FHeroKillProbModifier>& Modifiers,
		FString& OutError);

private:
	friend class FHeroKillSkillInteraction;

	/** 由 FHeroKillBattle::TryCommitActiveSkillIntent 调用，执行主动技能提交。 */
	static bool TryCommitActiveSkill(
		FHeroKillBattle& Battle,
		int32 Seat,
		const TArray<FHeroKillProbModifier>& Modifiers,
		FString& OutError);

	/**
	 * 从当前触发队列的指定下标构造统一的重验上下文（供 ValidateDecision 预检、出队重验与确认后重验共用，杜绝目标上下文分叉）。
	 * 参数：Battle - 当前对局；TriggerIndex - 触发队列下标；OutContext - 输出的实时重验上下文。
	 * 返回值：下标有效时返回 true 并填充 OutContext；越界返回 false。
	 */
	static bool TryBuildTriggerRecheckContext(
		const FHeroKillBattle& Battle,
		int32 TriggerIndex,
		FHeroKillSkillRecheckContext& OutContext);

	/** 由 FHeroKillBattle::TrySubmitResponse 调用，处理 SkillConfirm 响应。 */
	static bool ContinueAfterConfirmResponse(
		FHeroKillBattle& Battle,
		const FHeroKillResponse& Response,
		FString& OutError);

	/** 由 FHeroKillBattle::TrySubmitResponse 调用，处理 SkillEffectTarget 响应。 */
	static bool ContinueAfterTargetResponse(
		FHeroKillBattle& Battle,
		const FHeroKillResponse& Response,
		FString& OutError);

	/** 分配根/子事件帧、装载续体状态并启动触发队列推进。 */
	static bool LaunchTriggerQueue(
		FHeroKillBattle& Battle,
		const FString& SummaryTiming,
		FHeroKillSkillQueue&& Queue,
		bool bHasBaseTargetSeat,
		int32 BaseTargetSeat,
		const TArray<FHeroKillProbModifier>& Modifiers,
		FString& OutError);

	/** 推进触发队列直至遇到挂起请求或全部完成收尾。 */
	static bool AdvanceTriggerQueue(FHeroKillBattle& Battle, FString& OutError);

	/** 执行已确认（主动提交 / 强制自动 / 可选确认）的一条技能：锁修正 -> 扣费 -> 计次 -> 判定 -> 效果或挂起选目标。 */
	static bool ExecuteConfirmedSkill(
		FHeroKillBattle& Battle,
		const FHeroKillSkillInstance& Instance,
		const FHeroKillSkillDefinition& Def,
		const FString& ListenTiming,
		uint64 EventId,
		const TArray<int32>& CostEntityCardIds,
		bool bHasPreboundTarget,
		int32 PreboundTargetSeat,
		const TArray<FHeroKillProbModifier>& Modifiers,
		bool& bOutSuspendedForChoice,
		FString& OutError);

	/** 收尾当前技能触发续体：弹出事件帧并在需要时恢复伤害父事件或结束根操作。 */
	static bool FinishSkillTriggerContinuation(FHeroKillBattle& Battle, FString& OutError);

	friend class FHeroKillBattle;
	friend class FHeroKillSkillChain;
};
