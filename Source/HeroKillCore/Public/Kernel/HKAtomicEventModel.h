// 版权与工程归属：HeroKill
// 职责：定义强类型原子事件事实模型、事实参与者/订阅关系/效果目标三分离结构、机会去重键、受检构造器与观察者零泄密投影。
// 依赖：仅依赖 UE Core、HKAtomicCatalog.h、HKPilotRules.h 与 HeroKillRuntimeCards.h。零 UObject、零浮点、零 I/O。
// 生命周期边界：纯 C++ 不可变值类型，发布后内容不可修改，不含任何外部容器引用或 Battle 指针。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillRuntimeCards.h"
#include "Kernel/HKAtomicCatalog.h"
#include "Kernel/HKPilotRules.h"

/**
 * 原子事实判定单位枚举（用于机会键去重与按张/按批/按点/按目标项投影）。
 */
enum class EHKUnitKind : uint8
{
	PerMatch = 0,
	PerRound,
	PerTurn,
	PerPhase,
	PerBatch,
	PerEntity,
	PerCard,
	PerTargetItem,
	PerDamageEvent,
	PerDamagePoint,
	PerRequest,
	PerSourceInstance,
	PerOpportunity
};

/**
 * 来源订阅关系枚举（三分离之二：决定哪些持有者有资格监听该历史事实）。
 */
enum class EHKSubscriptionRelation : uint8
{
	None = 0,
	Actor,          // 仅事实行动者
	Responder,      // 仅事实响应者
	Affected,       // 仅事实原受影响者
	OriginalSource, // 仅伤害原始来源（无源事实不可匹配）
	FinalDamaged,   // 仅最终受伤者（伤害转移后取新受击席）
	Bystander,      // 非攻受双方旁观者
	AnySeat         // 全场任意席（允许第三方自益或延后选人）
};

/**
 * 效果目标规则枚举（三分离之三：决定每个处理项实际作用的对象，绝不反向覆盖历史事实）。
 */
enum class EHKEffectTargetRule : uint8
{
	None = 0,
	Self,               // 技能实例持有者自身
	FactActor,          // 事实行动者
	FactResponder,      // 事实响应者
	FactAffected,       // 事实原受影响者
	FactOriginalSource, // 事实原始来源（无源时跳过）
	FactFinalDamaged,   // 事实最终受伤者
	DeferredSelect      // 延后由持有者选择目标
};

/**
 * 历史事实参与者快照（三分离之一：事实发生时固定，只读不可被效果选人回写）。
 */
struct HEROKILLCORE_API FHKFactParticipants
{
	int32 ActorSeat = INDEX_NONE;
	int32 ResponderSeat = INDEX_NONE;
	int32 AffectedSeat = INDEX_NONE;
	int32 OriginalSourceSeat = INDEX_NONE;
	int32 FinalDamagedSeat = INDEX_NONE;
	int32 TurnOwnerSeat = INDEX_NONE;
	uint64 TargetItemId = 0ULL;
	bool bExplicitSourceless = false;
};

/**
 * 规范机会去重键（对齐 006 GUIDE：局内事实号 + 时刻 + 稳定来源实例与世代 + 处理项 + 判定单位与序号）。
 */
struct HEROKILLCORE_API FHKOpportunityKey
{
	uint64 FactId = 0ULL;
	EHKAtomicMoment Moment = EHKAtomicMoment::None;
	uint64 SourceInstanceId = 0ULL;
	uint32 SourceGeneration = 0U;
	int32 HandlerIndex = 0;
	EHKUnitKind UnitKind = EHKUnitKind::PerOpportunity;
	uint64 UnitIndex = 0ULL;

	bool operator==(const FHKOpportunityKey& Other) const
	{
		return FactId == Other.FactId
			&& Moment == Other.Moment
			&& SourceInstanceId == Other.SourceInstanceId
			&& SourceGeneration == Other.SourceGeneration
			&& HandlerIndex == Other.HandlerIndex
			&& UnitKind == Other.UnitKind
			&& UnitIndex == Other.UnitIndex;
	}
};

FORCEINLINE uint32 GetTypeHash(const FHKOpportunityKey& Key)
{
	uint32 Hash = GetTypeHash(Key.FactId);
	Hash = HashCombine(Hash, GetTypeHash(static_cast<uint16>(Key.Moment)));
	Hash = HashCombine(Hash, GetTypeHash(Key.SourceInstanceId));
	Hash = HashCombine(Hash, GetTypeHash(Key.SourceGeneration));
	Hash = HashCombine(Hash, GetTypeHash(Key.HandlerIndex));
	Hash = HashCombine(Hash, GetTypeHash(static_cast<uint8>(Key.UnitKind)));
	Hash = HashCombine(Hash, GetTypeHash(Key.UnitIndex));
	return Hash;
}

/**
 * 强类型不可变原子事实记录（纯值类型，零外部指针）。
 */
struct HEROKILLCORE_API FHKAtomicFactRecord
{
	uint64 BattleId = 0ULL;
	uint64 RootEventId = 0ULL;
	uint64 ParentEventId = 0ULL;
	uint64 EventId = 0ULL;
	uint64 CommitSeq = 0ULL;
	uint64 FactId = 0ULL;
	uint64 LogicalCardId = 0ULL;
	uint64 BusinessBatchId = 0ULL;
	uint64 TargetItemId = 0ULL;
	uint64 RequestSeq = 0ULL;
	uint64 DamageId = 0ULL;

	EHKAtomicMoment Moment = EHKAtomicMoment::None;
	EHKAtomicFamily Family = EHKAtomicFamily::None;
	EHKAtomicCategory Category = EHKAtomicCategory::Record;
	EHKUnitKind UnitKind = EHKUnitKind::PerOpportunity;
	uint64 UnitIndex = 0ULL;

	FHKFactParticipants Participants;

	// 族内值载荷（按语义填充，绝不靠零值猜类型）
	TArray<int32> EntityCardIds;
	TArray<int32> BackingCardIds;
	EHeroKillCardZone FromZone = EHeroKillCardZone::DrawPile;
	EHeroKillCardZone ToZone = EHeroKillCardZone::DiscardPile;
	int32 FromOwnerSeat = INDEX_NONE;
	int32 ToOwnerSeat = INDEX_NONE;
	int32 PrevCount = 0;
	int32 NewCount = 0;
	int32 Amount = 0;
	uint64 SkillSourceId = 0; // 发动来源与稳定的机会序号分离
	int32 RecoveryHpLimit = 0; // H14 发布时的体力上限
	TArray<int32> PointIndices;
	FString EffectiveCardId;
	FString ReasonTag;
	bool bIsVirtualCard = false;
	bool bIsImitation = false; // 仿用保留虚拟牌性质，独立于转化资格。
	bool bIsPublicCard = true;
	bool bFrozen = false;

	// 隔离受控测试载荷（仅在 TestControlledFact 且具备测试许可时使用，范围 1..16）
	int32 ControlledTestKind = 0;
	int32 ControlledIntTag = 0;

	/** 导出稳定字段规范字符串，不含任何指针或内存地址。 */
	FString ToCanonicalString() const;

	/** 比较所有事实身份和载荷字段，用于同号重投的一致性校验。 */
	bool HasSamePayload(const FHKAtomicFactRecord& Other) const;
};

/**
 * 面向观察者裁剪后的脱敏事实投影（不含盲选底层实体 ID、暗牌顺序与令牌映射）。
 */
struct HEROKILLCORE_API FHKMaskedFactView
{
	uint64 FactId = 0ULL;
	uint64 EventId = 0ULL;
	EHKAtomicMoment Moment = EHKAtomicMoment::None;
	int32 ViewerSeat = INDEX_NONE;
	int32 CardCount = 0;
	TArray<int32> VisibleEntityCardIds;
	FString PublicSummary;
};

/**
 * 发布后严格只读的不可变原子事实封装（外部无法直接改写历史参与者或载荷字段）。
 */
struct HEROKILLCORE_API FHKFrozenAtomicFact
{
public:
	FHKFrozenAtomicFact() = default;

	bool IsValid() const { return bValid && Record.bFrozen; }
	const FHKAtomicFactRecord& Get() const { return Record; }
	const FHKFactParticipants& GetParticipants() const { return Record.Participants; }
	EHKAtomicMoment GetMoment() const { return Record.Moment; }
	uint64 GetFactId() const { return Record.FactId; }
	uint64 GetEventId() const { return Record.EventId; }

private:
	friend class FHKAtomicFactBuilder;
	explicit FHKFrozenAtomicFact(FHKAtomicFactRecord&& InRecord)
		: bValid(InRecord.bFrozen), Record(MoveTemp(InRecord)) {}

	bool bValid = false;
	FHKAtomicFactRecord Record;
};

/**
 * 强类型原子事实受检构造器与三分离查询工具。
 */
class HEROKILLCORE_API FHKAtomicFactBuilder
{
public:
	static constexpr int32 MinControlledTestKind = 1;
	static constexpr int32 MaxControlledTestKind = 16;

	/**
	 * 构造并冻结一条合法业务原子事实（严格拒绝 TestControlledFact、缺必需来源、重复实体、负实回与源/目的坏归属）。
	 */
	static bool TryBuildBusinessFact(
		const FHKAtomicFactRecord& Draft,
		FHKAtomicFactRecord& OutFrozen,
		FString& OutError);

	/**
	 * 构造并返回不可变封装对象 FHKFrozenAtomicFact（发布后历史不可篡改）。
	 */
	static bool TryFreezeBusinessFact(
		const FHKAtomicFactRecord& Draft,
		FHKFrozenAtomicFact& OutFrozen,
		FString& OutError);

	/**
	 * 按监听声明的判定单位（按点/按实体/按批/按目标项/按笔伤害）展开事实对应的全部判定单位序号。
	 */
	static void ExpandUnitIndicesForFact(
		const FHKAtomicFactRecord& Fact,
		EHKUnitKind RequestedUnitKind,
		TArray<uint64>& OutUnitIndices);

	/**
	 * 为单笔多点实伤构造共享同一 DamageId 的 H07/H08/H09/H10 与按点投影列表。
	 */
	static bool TryBuildMultiPointDamageProjections(
		uint64 BattleId,
		uint64 RootEventId,
		uint64 ParentEventId,
		uint64 EventId,
		uint64 DamageId,
		uint64 BaseFactId,
		const FHKFactParticipants& Participants,
		int32 DamageAmount,
		TArray<FHKAtomicFactRecord>& OutProjections,
		FString& OutError);

	/**
	 * 判断持有者座位在给定订阅关系下是否匹配该历史事实。
	 */
	static bool DoesOwnerMatchSubscription(
		const FHKFactParticipants& Participants,
		int32 OwnerSeat,
		EHKSubscriptionRelation Relation);

	/**
	 * 按三分离规则解析处理项的效果目标座位；绝不修改历史事实参与者。
	 * 返回值：解析成功或合法延后返回 true；若依赖缺失来源（如无源伤害取 FactOriginalSource）返回 false。
	 */
	static bool TryResolveEffectTarget(
		const FHKFactParticipants& Participants,
		int32 OwnerSeat,
		EHKEffectTargetRule Rule,
		int32& OutTargetSeat,
		bool& bOutDeferredSelect);

	/**
	 * 按观察者席位生成零泄密脱敏事实投影。
	 */
	static FHKMaskedFactView ProjectForObserver(
		const FHKAtomicFactRecord& Fact,
		int32 ViewerSeat);

#if WITH_DEV_AUTOMATION_TESTS
	/**
	 * 受限测试受控事实构造器（严格隔离于 WITH_DEV_AUTOMATION_TESTS 且要求显式许可令牌与 TestKind 1..16）。
	 */
	static bool TryBuildControlledTestFact(
		const FHKTestPrivilegeToken& Privilege,
		int32 TestKind,
		int32 IntTag,
		uint64 BattleId,
		uint64 RootEventId,
		uint64 ParentEventId,
		uint64 EventId,
		uint64 FactId,
		const FHKFactParticipants& Participants,
		FHKAtomicFactRecord& OutFrozen,
		FString& OutError);
#endif
};
