// 版权与工程归属：HeroKill
// 职责：声明 M5 统一概率判定与七级漏斗统计运行期组件，复用 FHeroKillProbPipeline、FHeroKillFunnel 与三路 PCG32，集中执行 11 组触发单位与条件门禁。
// 依赖：仅依赖 UE Core、Probability/* 与 HeroKillCardTypes.h。零 UObject、零浮点、零 I/O。
// 生命周期边界：值语义对象，归属单局内核或专项测试，不提前硬编码正式概率表。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillCardAttributes.h"
#include "Probability/HeroKillFunnel.h"
#include "Probability/HeroKillProbPipeline.h"

class FHeroKillBattleRng;

/** 11 组概率/触发契约钩子类型（不绑定具体英雄或正式概率数值）。 */
enum class EHKProbHookKind : uint8
{
	None = 0,
	Precision,         // 精准（命中/强命判定，先于盾）
	RedShield,         // 红杀盾（仅红杀且未被强命/精准屏蔽）
	BlackShield,       // 黑杀盾（仅黑杀且未被强命/精准屏蔽）
	Empower,           // 强化（按张/按杀一次，不按多点伤害重复）
	StrikeGreed,       // 杀之贪（按每次杀伤害目标项）
	Leech,             // 吸血（满血跳过）
	StrikeDisarm,      // 杀之卸（空装跳过，仅杀伤）
	OverlordBow,       // 霸王弓（需目标有马，杀之卸先拆末马后跳过）
	DamageRevenge,     // 伤之仇（仅杀伤，非自伤或按 B274 区分攻受）
	DamageDisarm,      // 伤之卸（伤之仇反死来源后跳过，仅杀伤且来源有装备）
	GroupCardTrigger,  // 群攻按张触发（烽火/万箭原牌各判一次，仿用独立新判）
	LoadoutSkill       // 配装技能自身的发动判定（资格由装配层在抽样前核验）
};

/** 触发统计单位粒度。 */
enum class EHKProbUnitGranularity : uint8
{
	PerCard = 0,
	PerTargetItem,
	PerHit,
	PerDamageEvent,
	PerPointOrder,
	PerResponse
};

/** 单个概率判定来源配置（区分独立辅印与仅修正有效概率的贡献者）。 */
struct HEROKILLCORE_API FHKProbSourceSpec
{
	uint64 SourceInstanceId = 0ULL;
	uint32 SourceGeneration = 1U;
	int32 OwnerSeat = INDEX_NONE;
	FString SkillId;
	int32 Level = 1;
	int32 HandlerIndex = 0;
	EHKProbHookKind HookKind = EHKProbHookKind::None;
	EHKProbUnitGranularity UnitKind = EHKProbUnitGranularity::PerCard;
	FString RequiredEffectiveCardId; // 可选群攻牌种过滤（如 CARD_BEACON_FIRE 与 CARD_ARROW_BARRAGE 严格区分）
	int32 BasePermyriad = 0;
	TArray<FHeroKillProbModifier> Modifiers;
	bool bIsIndependentSupportSeal = false;
	bool bActive = true;
	bool bDisabled = false;
	EHeroKillPermyriadForce Force = EHeroKillPermyriadForce::None;
	int32 ForcedSample = 0;
};

/** 一次概率机会的实时上下文快照（全部在调用随机流前完成资格核验）。 */
struct HEROKILLCORE_API FHKProbOpportunityContext
{
	FString OpportunityKey;
	uint64 UnitId = 0ULL;
	int32 AttackerSeat = INDEX_NONE;
	int32 DefenderSeat = INDEX_NONE;
	EHeroKillCardColor CardColor = EHeroKillCardColor::None;
	bool bIsPreviewOnly = false;
	bool bPlayerDeclined = false;
	bool bConditionFailed = false;
	bool bAlreadyForceHit = false;
	bool bPrecisionSucceeded = false;
	bool bIsStrikeDamage = true;
	bool bIsSelfDamage = false;
	bool bAttackerFullHp = false;
	bool bDefenderHasEquipment = false;
	bool bDefenderHasHorse = false;
	bool bSourceAlive = true;
	bool bSourceHasEquipment = false;
	bool bDeferEffectFinalize = false;
};

/** 单次概率判定的完整对账记录。 */
struct HEROKILLCORE_API FHKProbJudgmentRecord
{
	FString JudgmentKey;
	FString SourceId;
	uint64 SourceInstanceId = 0ULL;
	int32 Level = 1;
	FString UnitLabel;
	int32 FinalThreshold = 0;
	bool bNatural = false;
	bool bForced = false;
	bool bSuccess = false;
	bool bEffectFinalized = false;
	bool bEffectApplied = false;
	TArray<FString> LockedModifierLog; // 判定时锁定的修正流水，换槽或卸印后不再改写
	uint64 SkillDrawsBefore = 0ULL;
	uint64 SkillDrawsAfter = 0ULL;
	EHeroKillFunnelPath FunnelPath = EHeroKillFunnelPath::ConditionSkipped;
};

/** 概率批内单次机会的抽样前额度锁定结果。 */
enum class EHKProbQuotaLockResult : uint8
{
	Denied = 0,         // 来源不可用或额度不足：不抽样、不入自然分母
	ConsumedOnActivate, // 按发动计次：抽样前已实扣，抽样后无需再扣或释放
	ReservedOnSuccess   // 按成功计次：抽样前已逻辑预占，成功后转实扣、自然失败释放预占
};

/**
 * M5 统一概率与漏斗运行期管理器。
 * 职责：对所有概率来源提供唯一资格预检、去重防重掷、定点汇总、三流隔离抽样与七级漏斗入账入口。
 */
class HEROKILLCORE_API FHKProbabilityRuntime
{
public:
	/** 清空全部判定记录、去重表与漏斗统计。 */
	void Reset();

	/** 将单位粒度枚举转换为稳定中文/英文标识。 */
	static FString FormatUnitLabel(EHKProbUnitGranularity UnitKind);

	/** 生成唯一判定键，确保同一来源在同一机会单位内绝不重复掷骰或重复计次。 */
	static FString MakeJudgmentKey(const FHKProbSourceSpec& Spec, const FHKProbOpportunityContext& Ctx);

	/** 生成与发动递增计数解耦的稳定配装机会锚点键（绑定窗口、来源实例、世代、处理项与事实号）。 */
	static FString MakeStableLoadoutOpportunityKey(
		uint64 WindowEventId,
		uint64 SourceInstanceId,
		uint32 SourceGeneration,
		int32 HandlerIndex,
		uint64 FactId);

	/**
	 * 统一资格预检（绝不消耗任何随机流）。
	 * 返回值：true 表示满足实时资格，可进入概率管线；false 时 OutSkipReason 说明跳过原因。
	 */
	static bool CheckEligibility(const FHKProbSourceSpec& Spec, const FHKProbOpportunityContext& Ctx, FString& OutSkipReason);

	/**
	 * 对一组候选来源按稳定业务键排序（严禁依赖注册序或槽位号），逐一执行资格预检、去重防重掷、定点概率管线与漏斗记录。
	 * 参数：Sources - 候选来源集合；Ctx - 实时上下文；Rng - 三路隔离随机管理器；OutNewRecords - 本次新增判定记录。
	 * 返回值：true 表示全部合法来源汇总无冲突；false 表示出现非法修正算子或汇总冲突。
	 */
	bool EvaluateHookBatch(
		const TArray<FHKProbSourceSpec>& Sources,
		const FHKProbOpportunityContext& Ctx,
		FHeroKillBattleRng& Rng,
		TArray<FHKProbJudgmentRecord>& OutNewRecords,
		FString& OutError);

	/**
	 * 带共享额度锁定的批量判定：每条来源通过去重、资格与放弃检查后，在抽样前逐条锁定额度。
	 * 参数：TryLockQuota - 核验并立即扣减该来源额度；返回 false 时该来源不抽样、不入分母、不产生记录。
	 *       其余参数与返回值同上一重载。
	 */
	bool EvaluateHookBatch(
		const TArray<FHKProbSourceSpec>& Sources,
		const FHKProbOpportunityContext& Ctx,
		FHeroKillBattleRng& Rng,
		TFunctionRef<bool(const FHKProbSourceSpec&)> TryLockQuota,
		TArray<FHKProbJudgmentRecord>& OutNewRecords,
		FString& OutError);

	/**
	 * 带二阶段额度协同锁定的批量判定：区分按发动（抽样前实扣）与按成功（抽样前逻辑预占、自然失败释放、成功实扣）。
	 * 参数：TryLockBeforeRoll - 抽样前仲裁并返回锁定状态；FinalizeAfterRoll - 仅对 ReservedOnSuccess 在抽样后转实扣或释放。
	 * 返回值：全部合法来源结算无错返回 true；出现汇总冲突或实扣异常返回 false 并填 OutError。
	 */
	bool EvaluateHookBatch(
		const TArray<FHKProbSourceSpec>& Sources,
		const FHKProbOpportunityContext& Ctx,
		FHeroKillBattleRng& Rng,
		TFunctionRef<EHKProbQuotaLockResult(const FHKProbSourceSpec&)> TryLockBeforeRoll,
		TFunctionRef<bool(const FHKProbSourceSpec&, bool, FString&)> FinalizeAfterRoll,
		TArray<FHKProbJudgmentRecord>& OutNewRecords,
		FString& OutError);

	/**
	 * 挂起恢复后最终确认延迟生效记录（仅允许结清一次；目标仍有效记 NaturalSuccessApplied，失效记 NaturalSuccessTargetLost）。
	 */
	bool FinalizeDeferredEffect(const FString& JudgmentKey, bool bTargetStillValid, FString& OutError);

	/**
	 * 纯记录配装/机会的放弃或条件跳过漏斗（不消耗随机流、不锁额度、按稳定判定键防重）。
	 * 参数：bPlayerDeclined - 合格时是否按玩家放弃/支付取消记账；bOutRecorded - 本次是否实际新增漏斗条目。
	 */
	bool RecordOpportunitySkipOrDecline(
		const FHKProbSourceSpec& Spec,
		const FHKProbOpportunityContext& Ctx,
		bool bPlayerDeclined,
		bool& bOutRecorded,
		int32& OutFinalThreshold,
		FString& OutSkipReason,
		FString& OutError);

	/** 按判定键查找历史记录（用于挂起恢复时查询已锁定的自然判定结果，避免重掷）。 */
	const FHKProbJudgmentRecord* FindRecordByKey(const FString& JudgmentKey) const;

	/** 只读访问全部判定记录。 */
	const TArray<FHKProbJudgmentRecord>& GetRecords() const { return Records; }

	/** 只读访问七级概率漏斗。 */
	const FHeroKillFunnel& GetFunnel() const { return Funnel; }

	/** 格式化自然触发率（零分母沿用 FHeroKillFunnel::FormatNaturalRate 既有展示）。 */
	FString FormatNaturalRate(const FHeroKillFunnelKey& Key) const;

private:
	FHeroKillFunnel Funnel;
	TArray<FHKProbJudgmentRecord> Records;
	TMap<FString, int32> RecordIndexByKey;
	TSet<FString> RecordedSkipOrDeclineKeys;
};
