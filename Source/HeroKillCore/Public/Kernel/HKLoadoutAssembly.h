// 版权与工程归属：HeroKill
// 职责：声明配装装配层，把英雄自带技能、主印授予与辅印修正统一转成来源注册表实例，并按需求出技能的唯一有效定义与绑定诊断。
// 依赖：UE Core、HKSourceRegistry.h、HeroKillSingleHeroLoadout.h 与 HeroKillProbPipeline.h。
// 生命周期边界：值语义对象，归属单局内核；只读静态定义，不抽随机数、不移动卡牌，换槽先写副本再整体提交。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillCardDefinition.h"
#include "Heroes/HeroKillHeroDefinition.h"
#include "Kernel/HKSourceRegistry.h"
#include "Probability/HeroKillProbPipeline.h"
#include "Seals/HeroKillSingleHeroLoadout.h"
#include "Skills/HeroKillSkillDefinition.h"

/** 配装求值需要的全部静态定义，开局复制入局后只读。 */
struct HEROKILLCORE_API FHKLoadoutCatalog
{
	TMap<FString, FHeroKillCardDefinition> CardsById;
	TMap<FString, FHeroKillSkillDefinition> SkillsById;
	TMap<FString, FHeroKillMainSealDefinition> MainSealsById;
	TMap<FString, FHeroKillSupportSealDefinition> SupportSealsById;
};

/** 单席配装选择。英雄体力不在这里生效，席位体力仍以开局席位配置为准。 */
struct HEROKILLCORE_API FHKSeatLoadoutConfig
{
	EHeroKillLoadoutMode Mode = EHeroKillLoadoutMode::Demo;
	FHeroKillHeroDefinition Hero;
	int32 HeroStar = 1;
	int32 HeroLevel = 1;
	TArray<FHeroKillSealSlot> Slots;
};

/** 技能实例的一个贡献来源：英雄自带，或某个主印槽的授予。 */
struct HEROKILLCORE_API FHKLoadoutContributor
{
	bool bInnate = false;
	int32 MainSlotIndex = INDEX_NONE;
	FString ContributorId;
};

/** 由配装生成的技能实例，与注册表来源一一对应。 */
struct HEROKILLCORE_API FHKLoadoutSkillInstance
{
	int32 OwnerSeat = INDEX_NONE;
	FString SkillId;
	uint64 SourceInstanceId = 0ULL;
	uint32 SourceGeneration = 0U;
	TArray<FHKLoadoutContributor> Contributors;
};

/** 某个技能实例针对某个事件目标求出的唯一有效定义；确认时整份锁定，费用、阈值与收益都取自它。 */
struct HEROKILLCORE_API FHKEffectiveSkill
{
	int32 OwnerSeat = INDEX_NONE;
	int32 TargetSeat = INDEX_NONE;
	uint64 SourceInstanceId = 0ULL;
	uint32 SourceGeneration = 0U;
	FHeroKillSkillDefinition Definition;
	int32 SkillLevel = 0;
	TArray<FHeroKillProbModifier> ProbModifiers;
	bool bTurnLimitZeroed = false;  // 有限回合限次被减到 0，按耗尽处理，不是不限次
	bool bMatchLimitZeroed = false; // 有限整局限次被减到 0，按耗尽处理，不是不限次

	/** 发动时需要玩家选出的牌张总数。 */
	int32 GetTotalCostCount() const { return Definition.Cost.CardCount + Definition.Cost.DiscardCount; }

	/** 效果落点：无目标规则或本次没有事件目标时落在持有者自身。 */
	int32 GetEffectSeat() const
	{
		return (Definition.TargetRule == TEXT("None") || TargetSeat == INDEX_NONE) ? OwnerSeat : TargetSeat;
	}
};

/** 判定成功后待执行的一条效果；主效果在前，辅印追加效果在后。 */
struct HEROKILLCORE_API FHKLoadoutEffectItem
{
	FHeroKillEffectSpec Effect;
	int32 OwnerSeat = INDEX_NONE;
	int32 EffectSeat = INDEX_NONE;
	FString SkillId;
	bool bAppended = false;
	FString SourceKey;
	FString ModifierId;
};

/**
 * 配装运行期。
 * 职责：维护各席印槽与技能实例，按真实装配身份匹配辅印修正，输出有效定义与孤儿诊断。
 */
class HEROKILLCORE_API FHKLoadoutRuntime
{
public:
	/** 席位存活查询，由内核提供。 */
	using FIsSeatAlive = TFunctionRef<bool(int32)>;

	void Reset();

	/**
	 * 按开局配置校验并注册全部席位的技能来源。
	 * 参数：InCatalog - 静态定义；InSeats - 按席配装；SeatCount - 席位数；InOutRegistry/InOutCommitSeq - 写入的注册表与提交序号。
	 * 返回值：全部成功返回 true；失败时调用方应丢弃传入的注册表副本。
	 */
	bool TryInitialize(
		const FHKLoadoutCatalog& InCatalog,
		const TMap<int32, FHKSeatLoadoutConfig>& InSeats,
		int32 SeatCount,
		FHKSourceRegistry& InOutRegistry,
		uint64& InOutCommitSeq,
		FString& OutError);

	/**
	 * 整席替换印槽。只改动发生变化的主槽：同槽同印改等级沿用原实例与计次，换印或卸印撤销对应贡献。
	 * 返回值：失败返回 false，本对象、注册表与提交序号均不变。
	 */
	bool TrySetSlots(
		int32 Seat,
		const TArray<FHeroKillSealSlot>& NewSlots,
		FHKSourceRegistry& InOutRegistry,
		uint64& InOutCommitSeq,
		FString& OutError);

	const FHKSeatLoadoutConfig* FindSeat(int32 Seat) const { return Seats.Find(Seat); }
	const TArray<FHKLoadoutSkillInstance>& GetSkills() const { return Skills; }
	const FHKLoadoutSkillInstance* FindSkill(uint64 SourceInstanceId) const;
	const FHeroKillSkillDefinition* FindSkillDefinition(const FString& SkillId) const { return Catalog.SkillsById.Find(SkillId); }

	/** 查找本席可主动发动的同名技能；有多个独立实例时取本回合使用次数最少的，仍相同则取先装配的。 */
	const FHKLoadoutSkillInstance* FindActiveModeSkill(int32 Seat, const FString& SkillId, const FHKSourceRegistry& Registry) const;

	/**
	 * 求技能对指定事件目标的有效定义（主印等级、四类辅印修正、追加效果全部落地）。
	 * 参数：TargetSeat - 事件目标，INDEX_NONE 表示没有；IsAlive - 席位存活查询。
	 * 返回值：来源不属于配装、已失活或被封锁时返回 false。
	 */
	bool ResolveEffectiveSkill(
		uint64 SourceInstanceId,
		int32 TargetSeat,
		const FHKSourceRegistry& Registry,
		FIsSeatAlive IsAlive,
		FHKEffectiveSkill& OutEffective) const;

	/** 判断单个条件谓词对有效定义是否成立；未知条件一律不成立。 */
	bool EvaluateCondition(const FHKEffectiveSkill& Effective, const FString& ConditionId, const FHKSourceRegistry& Registry, FIsSeatAlive IsAlive) const;

	/** 发动前校验主效果与追加效果的参数和支持范围；ListenMoment 为触发时刻，主动技能传 None。 */
	static bool ValidateEffects(const FHKEffectiveSkill& Effective, EHKAtomicMoment ListenMoment, FString& OutError);

	/** 按当前有效来源生成本席辅印诊断：阵亡席位辅印失活、没有匹配技能，或匹配了但没有效果读取该数值参数。 */
	TArray<FHeroKillSealBindingDiagnostic> GetBindingDiagnostics(int32 Seat, int32 TargetSeat, const FHKSourceRegistry& Registry, FIsSeatAlive IsAlive) const;

private:
	/** 已匹配技能并套用等级参数的一条辅印修正。 */
	struct FBoundModifier
	{
		FString SourceKey;
		int32 Level = 0;
		FHeroKillSealModifierDefinition Modifier;
	};

	bool ValidateSlots(const FHKSeatLoadoutConfig& Config, FString& OutError) const;
	bool RegisterGrant(
		int32 Seat,
		const FHeroKillSkillDefinition& Def,
		EHeroKillSameNameConflictPolicy Policy,
		int32 MainSlotIndex,
		const FString& SealId,
		FHKSourceRegistry& InOutRegistry,
		uint64 CommitSeq,
		FString& OutError);
	bool RegisterMainSeal(int32 Seat, const FHeroKillSealSlot& Slot, FHKSourceRegistry& InOutRegistry, uint64 CommitSeq, FString& OutError);
	bool ConfigureConvert(const FHeroKillSkillDefinition& Def, FHKSourceRegistrationSpec& OutSpec, FString& OutError) const;
	bool MatchesModifier(int32 SealSeat, const FHeroKillSealModifierDefinition& Modifier, const FHKLoadoutSkillInstance& Skill, int32 TargetSeat, const FHKSourceRegistry& Registry, FIsSeatAlive IsAlive) const;
	int32 ApplyMainSealLevel(const FHKLoadoutSkillInstance& Skill, FHeroKillSkillDefinition& InOutDef) const;
	TArray<FBoundModifier> CollectModifiers(const FHKLoadoutSkillInstance& Skill, int32 TargetSeat, const FHKSourceRegistry& Registry, FIsSeatAlive IsAlive) const;

	FHKLoadoutCatalog Catalog;
	TMap<int32, FHKSeatLoadoutConfig> Seats;
	TArray<FHKLoadoutSkillInstance> Skills;
};
