// 版权与工程归属：HeroKill
// 职责：声明多目标锦囊的正式开打入口、内部抵消续体与结算底牌防误弃收尾。
// 依赖：区域效果、伤害流水线与统一响应类型。抵消响应统一经 FHeroKillBattle::TrySubmitResponse 进入。
// 生命周期边界：一次锦囊的进度记在对局 Trick 续体中，收尾后清除。

#pragma once

#include "CoreMinimal.h"
#include "Events/HeroKillEventTypes.h"

class FHeroKillBattle;
struct FHeroKillCardDefinition;

/**
 * 单个目标上的效果。
 * 职责：说明问完这个目标后，若没被抵消，要对谁做什么。
 * 依赖：无。
 * 生命周期边界：调用期间的临时值。
 */
struct HEROKILLCORE_API FHeroKillTrickTarget
{
	/** 被询问抵消的座位。 */
	int32 Seat = -1;

	/** 0 表示摸牌，1 表示伤害。其他值在开打时拒绝。 */
	uint8 EffectKind = 0;

	/** 摸牌张数或基础伤害。必须大于 0。 */
	int32 Amount = 1;

	/** 效果落到的座位。小于 0 时就是被询问的那个座位。 */
	int32 EffectSeat = -1;
};

/**
 * 多目标锦囊。
 * 职责：过统一行动闸门后按行动者座次逐个询问抵消；死人或终局跳过后续询问；收尾只弃仍留在本事件结算区的底牌。
 * 依赖：FHeroKillBattle、FHeroKillZoneEffects、FHeroKillDamagePlay。
 * 生命周期边界：静态入口，不拥有对局。
 */
class HEROKILLCORE_API FHeroKillTrickPlay
{
private:
	friend class FHeroKillBattle;
	friend class FHeroKillDamagePlay;
	friend class FHeroKillCardPlayDispatcher;
	friend class FHeroKillVirtualCardConvert;
	friend class FHeroKillSkillExecutor;
	friend class FHeroKillBattleTestAccessor;
	friend class FHeroKillOfficialTrickPlay;

	/**
	 * 内部多目标锦囊入口（仅限 FHeroKillCardPlayDispatcher::TryPlayCard 与受控测试夹具调用，严禁绕过定义派发）。
	 * 参数：
	 *   Battle - 当前对局；
	 *   TrickCardId - 行动者手牌中的费用牌，会锁进新事件的结算区；
	 *   Targets - 待询问目标，会按当前行动者座次重排；
	 *   NullifyCardIds - 可以用来抵消的牌种白名单（空表示无牌可抵消，仍可 Resolve）；
	 *   OutError - 失败原因。预检失败时不移牌。
	 * 返回值：费用牌已进结算区，且已向第一个仍合法的目标发出询问（或全部跳过后收尾）时返回 true。
	 */
	static bool TryBegin(
		FHeroKillBattle& Battle,
		int32 TrickCardId,
		const TArray<FHeroKillTrickTarget>& Targets,
		const TArray<FString>& NullifyCardIds,
		FString& OutError);

	/**
	 * 接管已锁入结算区的实体或转化锦囊，沿用现有根事件，不再分配事件号或移动底牌。
	 * 参数：Battle 为当前对局，EventId 为根事件号，BaseCardIds 为原始底牌，Targets 为已校验目标，
	 * NullifyCardIds 为抵消白名单，OutError 接收失败原因。成功挂起或收尾返回真，失败按提交后故障处理。
	 */
	static bool TryBeginLocked(
		FHeroKillBattle& Battle,
		uint64 EventId,
		const TArray<int32>& BaseCardIds,
		const TArray<FHeroKillTrickTarget>& Targets,
		const TArray<FString>& NullifyCardIds,
		FString& OutError,
		const FString& EffectiveCardId = FString(),
		EHeroKillUsageMode UsageMode = EHeroKillUsageMode::Native,
		bool bRecordActivePlay = true);

	/**
	 * 统一执行已锁入结算区的摸牌锦囊（原生、转化、仿用共用）：
	 * 按来源统一判定妙计、按生效牌抵消白名单决定挂起或直结，并在结清后按生效牌名维护主动出牌记录。
	 */
	static bool TryExecuteLockedDrawTrick(
		FHeroKillBattle& Battle,
		uint64 EventId,
		int32 ActorSeat,
		const FHeroKillCardDefinition& EffectiveDef,
		EHeroKillUsageMode UsageMode,
		const TArray<int32>& BaseCardIds,
		int32 EffectSeat,
		int32 DefaultResponderSeat,
		int32 DrawCount,
		bool bRecordActivePlay,
		FString& OutError, bool bFormalNullify = false);

	/**
	 * 内部按事件号收尾底牌（仅限锦囊续体与测试夹具调用）。
	 * 参数：Battle - 当前对局；EventId - 归属事件号；OriginalBaseCardIds - 开打时锁进结算区的实体牌；OutError - 失败原因。
	 * 返回值：仍在该事件结算区的牌进入弃牌堆；已离开结算区的牌不被抢回并记录跳过原因。
	 */
	static bool TryFinishSettlement(
		FHeroKillBattle& Battle,
		uint64 EventId,
		const TArray<int32>& OriginalBaseCardIds,
		FString& OutError);

	/** 由 FHeroKillBattle::TrySubmitResponse 在预检通过并关闭请求后调用的抵消续体。 */
	static bool ContinueAfterResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError);

	/** 伤害引起的濒死已经结束后，继续问下一个目标（若已终局则直接收尾，不再发起询问）。 */
	static bool ContinueAfterDamage(FHeroKillBattle& Battle, FString& OutError);

	/** 从当前游标起询问下一个存活目标；若已终局或无剩余目标则立即收尾。 */
	static bool AskOrFinish(FHeroKillBattle& Battle, FString& OutError);

	/** 为正式特殊锦囊的当前目标启动无懈环；失败原因写入 OutError。 */
	static bool StartSpecialNullify(FHeroKillBattle& Battle, FString& OutError);
	/** 无懈环结束后按结果恢复特殊锦囊；失败原因写入 OutError。 */
	static bool ContinueSpecialAfterNullify(FHeroKillBattle& Battle, bool bCanceled, FString& OutError);

	/** Step 28A：启用多层无懈反制链的多目标锦囊入口（奇数抵消、偶数生效）。 */
	static bool TryBeginMultiLayerNullify(
		FHeroKillBattle& Battle,
		int32 TrickCardId,
		const TArray<FHeroKillTrickTarget>& Targets,
		const TArray<FString>& NullifyCardIds,
		FString& OutError);

	/** Step 28A：决斗轮询（双方交替出杀，各自维护剩余需出杀数）。 */
	static bool TryBeginDuel(
		FHeroKillBattle& Battle,
		int32 TrickCardId,
		int32 TargetSeat,
		const TArray<FString>& StrikeCardIds,
		int32 InitiatorNeedStrikes,
		int32 TargetNeedStrikes,
		FString& OutError, bool bFormalNullify = false);
	static bool ContinueAfterDuelResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError);

	/** Step 28A：借刀杀人内嵌攻击（目标可对受害者发起嵌套进攻，或放弃并交出武器）。 */
	static bool TryBeginBorrowKnife(
		FHeroKillBattle& Battle,
		int32 TrickCardId,
		int32 HolderSeat,
		int32 VictimSeat,
		const TArray<FString>& StrikeCardIds,
		FString& OutError, bool bFormalNullify = false);
	static bool ContinueAfterBorrowResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError);
	static bool ContinueBorrowAfterEmbeddedAttack(FHeroKillBattle& Battle, uint8 ChildOutcome, FString& OutError);

	/** Step 28A：五谷丰登公共亮牌池逐人选取，收尾弃置剩余池牌。 */
	static bool TryBeginHarvestPool(
		FHeroKillBattle& Battle,
		int32 TrickCardId,
		const TArray<int32>& TargetSeats,
		int32 PoolCount,
		FString& OutError, bool bFormalNullify = false);
	static bool ContinueAfterPoolSelectResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError);
	/** 五谷按当前游标推进，等待无懈或选牌；OutError 接收失败原因。 */
	static bool AdvanceHarvest(FHeroKillBattle& Battle, FString& OutError);

	/** 只弃仍在本事件结算区的费用牌，然后弹出锦囊帧并清空续体。 */
	static bool FinishTrick(FHeroKillBattle& Battle, FString& OutError);

	/** Step 28A：统一移动锦囊相关卡牌（含装备离区同步注销）。 */
	static bool MoveTrickCard(
		FHeroKillBattle& Battle,
		int32 EntityCardId,
		const FHeroKillCardLocation& From,
		const FHeroKillCardLocation& To,
		uint64 EventId,
		const TCHAR* Reason,
		FString& OutError);
};
