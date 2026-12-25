// 版权与工程归属：HeroKill
// 职责：声明 M5 主辅印四象限联动运行期组件（原子槽位绑定、确认期等级锁值、同主同名策略隔离、数值/额度费用条件/追加子效果/独立辅印四象限结算与等价换槽不变性）。
// 依赖：仅依赖 UE Core、HKSourceRegistry.h、HKProbabilityRuntime.h、HeroKillSealDefinition.h 与 HeroKillSkillCapabilityQuery.h。零 UObject、零浮点、零 I/O。
// 生命周期边界：纯 C++ 值语义对象，归属单局内核或专项测试夹具，不依赖旧 FHeroKillBattle。

#pragma once

#include "CoreMinimal.h"
#include "Kernel/HKProbabilityRuntime.h"
#include "Kernel/HKSourceRegistry.h"

/** 四象限印记能力分类（S25 正式四象限模型）。 */
enum class EHKSealQuadrant : uint8
{
	NumericParam = 0,          // 象限 1：数值参数修正（距离/目标数/摸牌/伤害等）
	QuotaCostCondition,        // 象限 2：限次、费用或前置条件改写
	AppendedSubEffect,         // 象限 3：附着在宿主技能成功后的追加子效果
	IndependentSupportSeal     // 象限 4：独立辅印来源（拥有独立触发与概率/漏斗）
};

/** 单个槽位绑定声明（1 主印 + N 辅印原子装载）。 */
struct HEROKILLCORE_API FHKSealSlotBinding
{
	int32 SlotIndex = 0;
	bool bIsMainSeal = false;
	FString SealId;
	FString TargetSkillId;
	int32 SealLevel = 1;
	EHKSealQuadrant Quadrant = EHKSealQuadrant::NumericParam;
	EHKSourceMergePolicy SameNamePolicy = EHKSourceMergePolicy::Reject;
	FString StableModifierKey;

	// 数值/额度/费用/追加子效果参数
	int32 NumericDelta = 0;
	int32 ExtraDistance = 0;
	int32 ExtraMaxTargets = 0;
	int32 ExtraLimitPerTurn = 0;
	int32 CostDiscardDelta = 0;
	bool bExemptMandatoryCost = false;
	FString AppendedEffectId;
	int32 AppendedEffectPriority = 0;
	int32 AppendedBudgetCost = 1;

	// 独立辅印概率配置（仅 Quadrant == IndependentSupportSeal 时有效）
	EHKProbHookKind IndependentHookKind = EHKProbHookKind::None;
	EHKProbUnitGranularity IndependentUnitKind = EHKProbUnitGranularity::PerCard;
	int32 IndependentBasePermyriad = 0;
	FString IndependentRequiredEffectiveCardId;

	// 主印单独授技配置（仅 bIsMainSeal && bGrantsActiveSkill 时由主印直接授予主动技能）
	bool bGrantsActiveSkill = false;
	int32 GrantedActiveLimitPerTurn = 1;
	int32 GrantedActiveCostDiscardCount = 0;
	int32 GrantedActiveDrawCount = 1;
	bool bScaleDrawByMainSealLevel = false;
	bool bGrantedActiveSelfTargetOnly = true;
	bool bGrantedActiveMandatory = false;
};

/** 一次宿主技能确认期快照（确认时锁定主印等级与四象限有效修正，不随槽位重排变化）。 */
struct HEROKILLCORE_API FHKSealEffectiveSnapshot
{
	int32 OwnerSeat = INDEX_NONE;
	FString SkillId;
	int32 EffectiveLevel = 1;
	int32 TotalNumericDelta = 0;
	int32 EffectiveExtraDistance = 0;
	int32 EffectiveExtraMaxTargets = 0;
	int32 EffectiveLimitPerTurn = 0;
	int32 EffectiveCostDiscardCount = 0;
	bool bNumericParamConsumed = false;
	TArray<FString> SortedModifierKeys;
	TArray<FString> OrderedAppendedEffectIds;
	TArray<FHKProbSourceSpec> IndependentSources;
	TArray<FString> DiagnosticNotes;
};

/**
 * M5 主辅印四象限联动运行期管理器。
 * 职责：把单将配装/多来源印记统一注册进 FHKSourceRegistry，提供原子换槽、确认期快照、追加子效果有序执行与等价换槽不变性保障。
 */
class HEROKILLCORE_API FHKSealLinkageRuntime
{
public:
	/** 重置全部槽位绑定与诊断。 */
	void Reset();

	/**
	 * 为指定席位原子装载主辅印槽位并同步注册至 FHKSourceRegistry。
	 * 任一槽位冲突（如重复主印、Reject 策略同名冲突、非法等级 <= 0）时整批拒绝且零副作用。
	 */
	bool TryBindSeatLoadoutAtomic(
		int32 OwnerSeat,
		const TArray<FHKSealSlotBinding>& Bindings,
		FHKSourceRegistry& Registry,
		uint64& InOutCommitSeq,
		FString& OutError);

	/**
	 * 交换指定席位的两个等价辅印槽位（仅改变 SlotIndex，业务稳定键与结算序列必须 100% 不变）。
	 */
	bool TrySwapSupportSlots(int32 OwnerSeat, int32 SlotA, int32 SlotB, FString& OutError);

	/**
	 * 按稳定业务键汇总指定席位、指定宿主技能的有效四象限快照（确认时调用以锁定主印等级与修正）。
	 * 参数：BaseLimitPerTurn / BaseCostDiscardCount / bIsMandatorySkill - 宿主技能基础契约。
	 */
	FHKSealEffectiveSnapshot ResolveEffectiveSnapshot(
		int32 OwnerSeat,
		const FString& SkillId,
		int32 BaseLimitPerTurn,
		int32 BaseCostDiscardCount,
		bool bIsMandatorySkill,
		const FHKSourceRegistry& Registry) const;

	/**
	 * 按预算与稳定顺序执行追加子效果（遇到目标阵亡或预算不足时立即按契约终止并留证）。
	 */
	bool ExecuteAppendedSubEffects(
		const FHKSealEffectiveSnapshot& Snapshot,
		int32& InOutRemainingBudget,
		bool bTargetStillAlive,
		TArray<FString>& OutExecutedEffects,
		FString& OutStopReason) const;

	/** 只读获取指定席位当前绑定列表。 */
	const TArray<FHKSealSlotBinding>* FindSeatBindings(int32 OwnerSeat) const;

	/** 只读获取指定席位的孤儿辅印诊断（目标宿主技能/主印缺失时记录 InactiveOrphan）。 */
	TArray<FString> GetSeatOrphanDiagnostics(int32 OwnerSeat, const FHKSourceRegistry& Registry) const;

	/** 判断两组概率钩子是否属于同一冲突组键（群攻钩子按不同显式牌种独立区分）。 */
	static bool AreProbHooksConflicting(
		EHKProbHookKind HookA,
		const FString& CardA,
		EHKProbHookKind HookB,
		const FString& CardB);

	/** 查找指定席位由活跃且未封锁主印直接授予的主动技能绑定及注册表实例号。 */
	bool TryFindGrantedMainSealActiveSkill(
		int32 OwnerSeat,
		const FString& SkillId,
		const FHKSourceRegistry& Registry,
		FHKSealSlotBinding& OutBinding,
		uint64& OutSourceInstanceId) const;

	/** 收集指定席位全部活跃且未被封锁的独立辅印概率来源（供战斗实时接入 FHKProbabilityRuntime）。 */
	void CollectActiveIndependentProbSources(
		int32 OwnerSeat,
		const FHKSourceRegistry& Registry,
		TArray<FHKProbSourceSpec>& OutSources) const;

private:
	struct FSeatSlotRecord
	{
		FHKSealSlotBinding Binding;
		uint64 SourceInstanceId = 0ULL;
		uint32 SourceGeneration = 0U;
		FString ContributorId;
		bool bMergedIntoExisting = false;
	};

	TMap<int32, TArray<FHKSealSlotBinding>> BindingsBySeat;
	TMap<int32, TArray<FSeatSlotRecord>> RecordsBySeat;
};
