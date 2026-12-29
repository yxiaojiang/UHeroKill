// 版权与工程归属：HeroKill
// 职责：实现独立的全场来源注册表 FHKSourceRegistry（五类来源、稳定 (SourceInstanceId, SourceGeneration)、原子替换、合并贡献者、多重封锁令牌、离场/死亡锚定历史快照、多单位展开与独立全扫对照）。
// 依赖：仅依赖 UE Core、HKAtomicEventModel.h 与 HeroKillSkillCapabilityQuery.h。零 UObject、零浮点、零 I/O。
// 生命周期边界：值语义容器，归属单局内核或单测夹具，不依赖旧 FHeroKillBattle。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillCardAttributes.h"
#include "Kernel/HKAtomicEventModel.h"

/** 全场注册来源五分类（006 28C-03.02）。 */
enum class EHKSourceCategory : uint8
{
	Innate = 0,
	MainSeal,
	Equipment,
	Status,
	IndependentSupportSeal
};

/** 来源能力分道枚举（006 28C-03.09：主动/光环/事件监听/概率修正/附加效果严格分道）。 */
enum class EHKSourceChannel : uint8
{
	EventListener = 0,
	Active,
	Aura,
	ProbModifier,
	AppendedSubEffect
};

/** 同主同名来源冲突策略。 */
enum class EHKSourceMergePolicy : uint8
{
	Reject = 0,
	Merge,
	Independent
};

/**
 * 强类型卡牌功能角色枚举（替代易混淆子串匹配，用于杀/闪/药/无懈/锦囊的精确识别与转化目标校验）。
 */
enum class EHKCardRole : uint8
{
	None = 0,
	Strike,
	Dodge,
	Peach,
	Nullify,
	Trick
};

/**
 * 来源授权用途分类（严格隔离主动杀、借刀、反击、追杀、响应、锦囊、延时与濒死救援，禁止跨用途复用）。
 */
enum class EHKSourceAuthPurpose : uint8
{
	None = 0,
	StrikeActive,        // 主动出杀（含多底牌合杀/转化/零底牌）
	StrikeCollateral,    // 借刀内嵌出杀
	StrikeCounter,       // 反击出杀
	StrikeFollowup,      // 追杀/补刀
	StrikeResponse,      // 响应杀（决斗/烽火）
	DodgeResponse,       // 响应闪（攻击杀/万箭）
	TrickUse,            // 使用普通/群体/特殊锦囊
	DelayedPlace,        // 放置延时锦囊（转化延时）
	DyingRescue,         // 濒死救援（普通/回春/零底牌救援）
	NullifyResponse,     // 无懈可击转化
	SpecialPindian,      // 暗拼点发动机会
	SpecialGongxin,      // 攻心发动机会
	SpecialDirectAssign, // 舍身直接分配发动机会
	ImitateTrick,        // 仿用本人本回合最近结清的群攻
	JudgeModify          // 改判机会（支持同席多来源逐项询问）
};

/** 来源注册规格描述。 */
struct HEROKILLCORE_API FHKSourceRegistrationSpec
{
	int32 OwnerSeat = INDEX_NONE;
	FString SkillId;
	FString HandlerId;
	EHKSourceCategory Category = EHKSourceCategory::Innate;
	EHKSourceChannel Channel = EHKSourceChannel::EventListener;
	EHKSourceMergePolicy SameNamePolicy = EHKSourceMergePolicy::Reject;
	FString ContributorId;
	FString AnchorKey;

	EHKAtomicMoment ListenMoment = EHKAtomicMoment::None;
	int32 ControlledTestKind = 0;
	EHKSubscriptionRelation SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
	EHKEffectTargetRule EffectTargetRule = EHKEffectTargetRule::Self;
	EHKUnitKind UnitKind = EHKUnitKind::PerOpportunity;

	int32 PhaseOrder = 0;
	int32 SpecialDepOrder = 0;
	int32 Priority = 0;
	int32 HandlerIndex = 0;
	int32 LogicalSlotIndex = 0;
	bool bMandatory = false;
	bool bRequiresPayment = false;
	bool bDeathExclusive = false;
	bool bLeaveZoneExclusive = false;
	int32 LimitPerTurn = 0;
	int32 LimitPerMatch = 0;

	// 零底牌与转化能力授权契约（复用注册表实例号与世代，供 M5 统一生命周期承接）
	bool bAllowZeroBacking = false;
	bool bAllowVirtualConvert = false;
	TArray<EHKSourceAuthPurpose> AllowedAuthPurposes;
	TArray<EHKCardRole> AllowedAuthRoles;
	TArray<FString> AllowedEffectiveCardIds;
	uint64 BoundOpportunitySeq = 0ULL;
	int32 BoundTurnNumber = 0; // 回合窗口绑定号，>0 时仅在对应回合内有效
	bool bSingleUseOpportunity = false;
	int32 MaxAssignDrawCount = 0; // 直接分配摸牌上限，>0 时限制单次分配总张数

	// 转化底牌数量与牌面约束（由统一底牌收集器集中校验，杜绝越界多交或非法牌面）
	int32 MinBackingCards = 0;          // >0 时要求至少提交 N 张底牌
	int32 MaxBackingCards = 0;          // >0 时要求至多提交 N 张底牌（转化未显式设置时默认至多 2 张）
	EHeroKillCardSuit RequiredBackingSuit = EHeroKillCardSuit::None;   // 非 None 时每张底牌有效花色须匹配
	EHeroKillCardColor RequiredBackingColor = EHeroKillCardColor::None; // 非 None 时每张底牌有效颜色须匹配
	bool bAllowBackingFromEquipment = true; // false 时禁止从装备区取底牌
};

/** 运行期来源实例状态（稳定 SourceInstanceId + SourceGeneration + 离场/死亡锚定快照）。 */
struct HEROKILLCORE_API FHKSourceInstance
{
	uint64 SourceInstanceId = 0ULL;
	uint32 SourceGeneration = 1U;
	uint64 RegisteredCommitSeq = 0ULL;
	FHKSourceRegistrationSpec Spec;
	TArray<FString> Contributors;
	TSet<FString> DisableTokens;
	bool bActive = true;
	bool bOwnerAlive = true;
	bool bLeaveSnapshotAvailable = false;
	bool bLeaveSnapshotConsumed = false;
	uint64 LeaveSnapshotCommitSeq = 0ULL;
	bool bDeathSnapshotAvailable = false;
	bool bDeathSnapshotConsumed = false;
	uint64 DeathSnapshotCommitSeq = 0ULL;
	int32 UsedThisTurn = 0;
	int32 UsedThisMatch = 0;
};

/** 收集出的监听候选条目（保留三分离结果、多单位展开序号、历史例外标记与排序键）。 */
struct HEROKILLCORE_API FHKCandidateEntry
{
	uint64 SourceInstanceId = 0ULL;
	uint32 SourceGeneration = 0U;
	int32 OwnerSeat = INDEX_NONE;
	FString AnchorKey;
	FString SkillId;
	FString HandlerId;
	int32 HandlerIndex = 0;
	EHKSourceCategory Category = EHKSourceCategory::Innate;
	EHKSubscriptionRelation Relation = EHKSubscriptionRelation::None;
	EHKEffectTargetRule EffectTargetRule = EHKEffectTargetRule::None;
	int32 ResolvedEffectTargetSeat = INDEX_NONE;
	bool bDeferredTargetSelect = false;
	bool bHistoricalDeathException = false;
	bool bHistoricalLeaveException = false;

	int32 PhaseOrder = 0;
	int32 SpecialDepOrder = 0;
	int32 Priority = 0;
	bool bMandatory = false;
	bool bRequiresPayment = false;
	EHKUnitKind UnitKind = EHKUnitKind::PerOpportunity;
	uint64 UnitIndex = 0ULL;
	FHKOpportunityKey OpportunityKey;
};

/** 候选排除诊断条目（用于 03.10/03.11 差分对比）。 */
struct HEROKILLCORE_API FHKCandidateExclusion
{
	uint64 SourceInstanceId = 0ULL;
	uint32 SourceGeneration = 0U;
	int32 OwnerSeat = INDEX_NONE;
	FString SkillId;
	FString Reason;
};

/** 生命周期记录条目（S01～S05/S09 内部审计日志）。 */
struct HEROKILLCORE_API FHKSourceLifecycleRecord
{
	EHKAtomicMoment Moment = EHKAtomicMoment::None;
	uint64 SourceInstanceId = 0ULL;
	uint32 SourceGeneration = 0U;
	int32 OwnerSeat = INDEX_NONE;
	FString Detail;
};

/**
 * 独立全场来源注册表。
 * 职责：维护五类来源实例的对称与原子生命周期、多重封锁令牌、锚定离场/死亡历史快照、多单位展开与独立全扫对照收集。
 */
class HEROKILLCORE_API FHKSourceRegistry
{
public:
	void Reset();

	/** 公开生产注册入口：严格拒绝测试保留处理器/时机/测试事实，拒绝事件监听订阅查/记类时刻。 */
	bool TryRegisterSource(
		const FHKSourceRegistrationSpec& Spec,
		uint64 CurrentCommitSeq,
		uint64& OutInstanceId,
		uint32& OutGeneration,
		FString& OutError);

	/**
	 * 公开生产同槽原子替换入口：先完整预检 NewSpec 与 OwnerSeat/AnchorKey 一致性，
	 * 任一校验失败则零副作用返回 false，旧来源与日志保持原样不变。
	 */
	bool TryReplaceAnchorSource(
		int32 OwnerSeat,
		const FString& AnchorKey,
		const FHKSourceRegistrationSpec& NewSpec,
		uint64 CurrentCommitSeq,
		uint64& OutOldInstanceId,
		uint64& OutNewInstanceId,
		uint32& OutNewGeneration,
		FString& OutError);

#if WITH_DEV_AUTOMATION_TESTS
	/** 受限测试注册入口（仅 WITH_DEV_AUTOMATION_TESTS 可见且强制要求显式令牌）。 */
	bool TryRegisterSourceWithTestPrivilege(
		const FHKSourceRegistrationSpec& Spec,
		const FHKTestPrivilegeToken& Privilege,
		uint64 CurrentCommitSeq,
		uint64& OutInstanceId,
		uint32& OutGeneration,
		FString& OutError);

	/** 受限测试同槽原子替换入口。 */
	bool TryReplaceAnchorSourceWithTestPrivilege(
		int32 OwnerSeat,
		const FString& AnchorKey,
		const FHKSourceRegistrationSpec& NewSpec,
		const FHKTestPrivilegeToken& Privilege,
		uint64 CurrentCommitSeq,
		uint64& OutOldInstanceId,
		uint64& OutNewInstanceId,
		uint32& OutNewGeneration,
		FString& OutError);
#endif

	bool TryRemoveContributor(
		uint64 SourceInstanceId,
		const FString& ContributorId,
		uint64 CurrentCommitSeq,
		bool& bOutDeactivated,
		FString& OutError);

	/** 使指定来源实例失活（机会结束、单次授权消费或外部显式过期时调用，校验实例号与世代）。 */
	bool TryDeactivateSource(
		uint64 SourceInstanceId,
		uint32 ExpectedGeneration,
		uint64 CurrentCommitSeq,
		FString& OutError);

	bool TryAddDisableToken(
		uint64 SourceInstanceId,
		const FString& Token,
		bool& bOutStateChanged,
		FString& OutError);

	bool TryRemoveDisableToken(
		uint64 SourceInstanceId,
		const FString& Token,
		bool& bOutRestored,
		FString& OutError);

	void MarkOwnerDead(int32 OwnerSeat, uint64 CurrentCommitSeq);
	void MarkHistoricalSnapshotConsumed(uint64 SourceInstanceId, bool bDeathSnapshot);
	bool HasAvailableQuota(uint64 SourceInstanceId) const;
	bool TryConsumeQuota(uint64 SourceInstanceId, FString& OutError);
	/** 按主辅印修正后的有效回合限次消耗额度（EffectiveLimitPerTurn <= 0 时沿用来源自身 LimitPerTurn）。 */
	bool TryConsumeQuotaWithLimit(uint64 SourceInstanceId, int32 EffectiveLimitPerTurn, FString& OutError);
	/**
	 * 按统一仲裁口径消耗来源额度（完整校验有效回合上限、整局上限、压零标记与重置时点）。
	 * 参数：SourceInstanceId - 来源实例号；TurnCap/MatchCap - 有效上限（<=0 且未压零表示不限次）；
	 *       bTurnZeroed/bMatchZeroed - 有限上限被压至 0 标记；bMatchResetTiming - 回合窗口是否按整局计次核算。
	 * 返回值：核验通过并扣次返回 true；额度不足或实例不存在返回 false 且零写入。
	 */
	bool TryConsumeQuotaWithPolicy(
		uint64 SourceInstanceId,
		int32 TurnCap,
		bool bTurnZeroed,
		int32 MatchCap,
		bool bMatchZeroed,
		bool bMatchResetTiming,
		FString& OutError);
	void ResetTurnQuotas();

	/** 主收集入口（支持按点/按实体/按批/按目标项展开机会键）。 */
	void CollectCandidates(
		const FHKAtomicFactRecord& Fact,
		int32 SeatCount,
		TArray<FHKCandidateEntry>& OutCandidates,
		TArray<FHKCandidateExclusion>& OutExclusions) const;

	/** 独立按座位 0..SeatCount-1 逐席全扫参考收集器（不复用主收集辅助函数，用于 03.10/11 真正独立差分验真）。 */
	void CollectCandidatesReferenceFullScan(
		const FHKAtomicFactRecord& Fact,
		int32 SeatCount,
		TArray<FHKCandidateEntry>& OutCandidates,
		TArray<FHKCandidateExclusion>& OutExclusions) const;

	/** 针对单次提交包内的多个事实投影，在首个子效果执行前一次性冻结全部历史候选（确保同包新来源绝不追认）。 */
	void FreezePackageCandidates(
		const TArray<FHKAtomicFactRecord>& PackageProjections,
		int32 SeatCount,
		TArray<TArray<FHKCandidateEntry>>& OutPerProjectionCandidates) const;

	const FHKSourceInstance* FindInstance(uint64 SourceInstanceId) const;
	const TArray<FHKSourceInstance>& GetAllInstances() const { return Instances; }
	const TArray<FHKSourceLifecycleRecord>& GetLifecycleLog() const { return LifecycleLog; }

private:
	bool ValidateRegistrationSpec(
		const FHKSourceRegistrationSpec& Spec,
		bool bAllowTestPrivilege,
		FString& OutError) const;
	bool TryRegisterInternal(
		const FHKSourceRegistrationSpec& Spec,
		bool bAllowTestPrivilege,
		uint64 CurrentCommitSeq,
		uint64& OutInstanceId,
		uint32& OutGeneration,
		FString& OutError);
	bool TryReplaceAnchorInternal(
		int32 OwnerSeat,
		const FString& AnchorKey,
		const FHKSourceRegistrationSpec& NewSpec,
		bool bAllowTestPrivilege,
		uint64 CurrentCommitSeq,
		uint64& OutOldInstanceId,
		uint64& OutNewInstanceId,
		uint32& OutNewGeneration,
		FString& OutError);
	bool EvaluateInstanceForFact(
		const FHKSourceInstance& Inst,
		const FHKAtomicFactRecord& Fact,
		TArray<FHKCandidateEntry>& OutExpandedCandidates,
		FString& OutExclusionReason) const;

	uint64 NextInstanceId = 1ULL;
	TMap<FString, uint32> AnchorGenerationMap;
	TArray<FHKSourceInstance> Instances;
	TArray<FHKSourceLifecycleRecord> LifecycleLog;
};
