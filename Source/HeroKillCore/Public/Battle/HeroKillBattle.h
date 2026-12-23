// 版权与工程归属：HeroKill
// 职责：定义双座位对局。负责深拷贝开局、统一行动闸门、防重入响应入口、跨挂起事件预算与异常封口。
// 依赖：卡牌定义、牌表、英雄定义、玩家状态、区域管理器、对局随机流、回合阶段与事件类型。不依赖 HeroKillData。
// 生命周期边界：值类型对局对象。TryStart 失败时不改已有对局；成功后的牌表、卡牌定义与英雄均为内部副本。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillCardDefinition.h"
#include "Decks/HeroKillDeckDefinition.h"
#include "Effects/HeroKillDelayedPlay.h"
#include "Events/HeroKillEventTypes.h"
#include "Events/HeroKillResumeTypes.h"
#include "Events/HeroKillS28BTypes.h"
#include "Heroes/HeroKillHeroDefinition.h"
#include "Players/HeroKillPlayerState.h"
#include "Probability/HeroKillBattleRng.h"
#include "Probability/HeroKillFunnel.h"
#include "Probability/HeroKillPermyriad.h"
#include "Seals/HeroKillSealLoadout.h"
#include "Skills/HeroKillSkillDefinition.h"
#include "Seals/HeroKillSingleHeroLoadout.h"
#include "Skills/HeroKillSkillExecutor.h"
#include "Skills/HeroKillSkillRegistry.h"
#include "Turns/HeroKillTurnPhase.h"

/**
 * 单个座位的开局配置（Step 28：2～7 人双阵营开局入口）。
 */
struct HEROKILLCORE_API FHeroKillBattleSeatConfig
{
	/** 该座位英雄定义。 */
	FHeroKillHeroDefinition Hero;

	/** 该座位所属公开阵营（我方/敌方）。 */
	EHeroKillBattleFaction Faction = EHeroKillBattleFaction::Ally;

	/** 是否为真人座位（最多一名真人）。 */
	bool bIsHuman = false;

	/** 英雄星级（正式模式决定槽位容量）。 */
	int32 HeroStar = 1;

	/** 英雄等级（正式模式限制辅印等级上限）。 */
	int32 HeroLevel = 1;

	/** 该座位开局印槽配装。 */
	TArray<FHeroKillSealSlot> Seals;
};

/**
 * 开局请求。
 * 职责：携带对局 ID、规则与内容版本、最小卡牌定义表、牌表，以及 2～7 座位配置（或兼容双座位演示字段）。
 * 依赖：卡牌定义、牌表定义、英雄定义。
 * 生命周期边界：调用方持有的值。TryStart 只读取它，并在对局内部另存副本。
 */
struct HEROKILLCORE_API FHeroKillBattleStartRequest
{
	/** 对局唯一 ID。必须大于 0。 */
	uint64 BattleId = 0ULL;

	/** 规则集 ID。 */
	FString RuleSetId;

	/** 内容版本号。进入对局时复制，不随局外快照替换而改变。 */
	FString ContentVersion;

	/** 共享牌堆使用的牌表。对局会再复制一份后展开，并按 Deck.bShuffle 决定是否洗牌。 */
	FHeroKillDeckDefinition Deck;

	/**
	 * 核心层最小卡牌静态定义表（CardId -> FHeroKillCardDefinition）。
	 * 开局时深拷贝入局，用于实时派生装备属性与生成共用可救援牌集合。
	 */
	TMap<FString, FHeroKillCardDefinition> CardsById;

	/**
	 * 核心层技能静态定义表（SkillId -> FHeroKillSkillDefinition）。
	 * 开局时深拷贝入局，供 19B 真实双点技能重验只读查询。
	 */
	TMap<FString, FHeroKillSkillDefinition> SkillsById;

	/** 印定义与双方开局配装。开局验收全部槽位后随对局深拷贝。 */
	EHeroKillLoadoutMode LoadoutMode = EHeroKillLoadoutMode::Demo;
	TMap<FString, FHeroKillMainSealDefinition> MainSealsById;
	TMap<FString, FHeroKillSupportSealDefinition> SupportSealsById;
	TArray<FHeroKillSealSlot> Seat0Seals;
	TArray<FHeroKillSealSlot> Seat1Seals;
	int32 Seat0HeroStar = 1;
	int32 Seat0HeroLevel = 1;
	int32 Seat1HeroStar = 1;
	int32 Seat1HeroLevel = 1;

	/** 多人双阵营开局座位配置（2～7 人）；非空时启用团队模式并忽略兼容双座位字段。 */
	TArray<FHeroKillBattleSeatConfig> Seats;

	/** 任意指定先手座位号（团队模式下须满足 0 <= FirstActiveSeat < Seats.Num()）。 */
	int32 FirstActiveSeat = 0;

	/** 座位 0 的英雄定义（兼容双座位演示模式）。 */
	FHeroKillHeroDefinition Seat0Hero;

	/** 座位 1 的英雄定义（兼容双座位演示模式）。 */
	FHeroKillHeroDefinition Seat1Hero;

	/** 本局随机种子。Deck.bShuffle 为 true 时用于开局洗牌，亦用于后续弃牌回收。 */
	uint64 BattleSeed = 0ULL;

	/** 每位开局发放的张数。必须大于 0，且牌堆要够发完。 */
	int32 OpeningCardsPerSeat = 4;

	/** 每回合自动摸牌张数。必须大于 0。 */
	int32 DrawPerTurn = 2;

	/** 满轮平局的轮数上限。缺省 100（JSON 可配）。 */
	int32 MaxRounds = 100;

	/** 单次根操作的跨挂起事件预算上限。缺省 256。 */
	int32 EventStackBudget = 256;

	/**
	 * 手牌上限覆盖。小于 0 表示没有单独配置，上限等于当前体力且不低于 0。
	 */
	int32 HandLimitOverride = -1;
};

/**
 * 进行中的基础进攻续体状态。
 * 职责：集中保存一次杀牌结算挂起期间所需的全部上下文，替代对局上的零散字段。
 * 依赖：UE Core。
 * 生命周期边界：由 FHeroKillBattle 私有持有，进攻收尾后重置。
 */
struct FHeroKillStrikeContinuation
{
	bool bActive = false;
	uint64 EventId = 0ULL;
	int32 AttackerSeat = -1;
	int32 DefenderSeat = -1;
	int32 CardId = 0;
	int32 BaseDamage = 1;
	int32 SourceModifier = 0;
	int32 TargetModifier = 0;
	/** 原攻击及其追加攻击共享根操作预算，追加攻击本身不能再次追加。 */
	bool bFollowup = false;
	bool bWasDefended = false;
	bool bAwaitingDamage = false;
	bool bResolvingDamage = false;
	/** 修订版 B76 预留单技能豁免标志：为 true 时发起者阵亡后仍继续追加攻击。 */
	bool bContinueAfterActorDeath = false;
	/** Step 28A：目标标记（转移或接管后必须按新目标重新求值，严禁继承旧结果）。 */
	FHeroKillStrikeTargetMarks TargetMarks;
	/** Step 28A：是否为嵌套攻击（反击/借刀内嵌攻击/重叠两刀第二刀）。 */
	bool bIsNested = false;
	/** Step 28A：嵌套攻击父帧事件号（用于精确恢复外层进攻或借刀帧）。 */
	uint64 ParentContextEventId = 0ULL;
	/** Step 28A：为 true 表示外层防御请求曾让位给子事件，子事件弹出后须重新签发新 RequestSeq。 */
	bool bReopenDefendOnChildReturn = false;
	/** S28A-R1-03：本次攻击有序目标项（同席重叠两刀绝不去重）与已历目标链（防回传）。 */
	TArray<FHeroKillStrikeTargetItem> TargetItems;
	int32 CurrentTargetIndex = 0;
	TArray<int32> VisitedTargetSeats;
	/** Step 28A：本击允许的防御牌白名单。 */
	FString PendingFollowupCardId;
	TArray<FString> ResponseCardIds;
	/** Step 28B：零底牌防具判定进行中，判定返回后按结果决定是否视为防御成功。 */
	bool bAwaitingArmorJudge = false;
	/** Step 28B：本次防御需要的独立闪避次数；连续两闪分属独立请求。 */
	int32 RequiredDefendCount = 1;
	int32 DefendPaidCount = 0;
	/** Step 28B：杀入结算区瞬间锁定的目标，空手派发不得改写。 */
	TArray<int32> LockedTargetSeats;
	/** 生效牌定义 ID（原生与转化杀结清后统一写入主动出牌记录）。 */
	FString EffectiveCardId;
	/** 龙鳞刀等命中免伤标记：为 true 时跳过实际伤害结算。 */
	bool bDamagePrevented = false;

	void Reset()
	{
		bActive = false;
		EventId = 0ULL;
		AttackerSeat = -1;
		DefenderSeat = -1;
		CardId = 0;
		BaseDamage = 1;
		SourceModifier = 0;
		TargetModifier = 0;
		bFollowup = false;
		bWasDefended = false;
		bAwaitingDamage = false;
		bResolvingDamage = false;
		bContinueAfterActorDeath = false;
		TargetMarks.Reset();
		bIsNested = false;
		ParentContextEventId = 0ULL;
		bReopenDefendOnChildReturn = false;
		TargetItems.Reset();
		CurrentTargetIndex = 0;
		VisitedTargetSeats.Reset();
		PendingFollowupCardId.Reset();
		ResponseCardIds.Reset();
		bAwaitingArmorJudge = false;
		RequiredDefendCount = 1;
		DefendPaidCount = 0;
		LockedTargetSeats.Reset();
		EffectiveCardId.Reset();
		bDamagePrevented = false;
	}
};

/**
 * 进行中的濒死求救续体状态。
 * 职责：集中保存濒死座位、询问游标、连续放弃次数及本局共用救援牌名单。
 * 依赖：UE Core。
 * 生命周期边界：由 FHeroKillBattle 私有持有，救回或死亡离场后重置。
 */
struct FHeroKillDyingContinuation
{
	bool bActive = false;
	int32 DamageSourceSeat = -1;
	int32 DyingSeat = -1;
	int32 AskSeat = -1;
	int32 ConsecutivePasses = 0;
	uint64 EventId = 0ULL;
	bool bDamageRootOwned = false;
	uint64 DamageRootEventId = 0ULL;
	/** B81 多人求药：当前轮逆时针询问序、游标、本轮是否实际回复及吕雉鸩杀敌方求药预留钩子。 */
	int32 RoundStartSeat = -1;
	TArray<int32> AskOrder;
	int32 AskIndex = 0;
	bool bHealedThisRound = false;
	bool bAskEnemiesInRange = false;
	/** Step 28B：求药前诀别窗口是否已经询问过。 */
	bool bFarewellAsked = false;
	/** S28A-R1-03 (B289)：true 表示本次濒死由非伤害体力流失（如自减体力）引发，救回后不得派发普通受伤技。 */
	bool bIsHpLoss = false;
	TArray<FString> RescueCardIds;

	void Reset()
	{
		bActive = false;
		DamageSourceSeat = -1;
		DyingSeat = -1;
		AskSeat = -1;
		ConsecutivePasses = 0;
		EventId = 0ULL;
		bDamageRootOwned = false;
		DamageRootEventId = 0ULL;
		RoundStartSeat = -1;
		AskOrder.Reset();
		AskIndex = 0;
		bHealedThisRound = false;
		bAskEnemiesInRange = false;
		bFarewellAsked = false;
		bIsHpLoss = false;
		RescueCardIds.Reset();
	}
};

/**
 * 进行中的多目标锦囊续体状态。
 * 职责：集中保存锦囊底牌、目标列表、游标、抵消白名单及等待伤害状态。
 * 依赖：UE Core。
 * 生命周期边界：由 FHeroKillBattle 私有持有，锦囊收尾后重置。
 */
struct FHeroKillTrickContinuation
{
	bool bActive = false;
	bool bWaitingDamage = false;
	uint64 EventId = 0ULL;
	/** 发起本张锦囊的座位号（用于修订版 B76 中途阵亡即停判断）。 */
	int32 SourceSeat = -1;
	/** 修订版 B76 预留单技能豁免标志：为 true 时发起者中途阵亡仍继续剩余目标。 */
	bool bContinueAfterActorDeath = false;
	/** 原始结算底牌。实体锦囊为一张，转化锦囊为零至多张。 */
	TArray<int32> BaseCardIds;
	int32 Cursor = 0;
	TArray<int32> TargetSeats;
	TArray<int32> EffectSeats;
	TArray<int32> EffectAmounts;
	TArray<uint8> EffectKinds;
	TArray<FString> NullifyCardIds;
	/** 生效牌定义 ID（原生、转化、仿用统一写入，结清记录不依赖物理底牌或易变全局来源）。 */
	FString EffectiveCardId;
	/** 本次锦囊的来源分类。 */
	EHeroKillUsageMode UsageMode = EHeroKillUsageMode::Native;
	/** 结清后是否更新本回合主动出牌记录。 */
	bool bRecordActivePlayOnFinish = true;

	/** Step 28A：扩展锦囊模式（普通/决斗/借刀/五谷）。 */
	EHeroKillTrickMode Mode = EHeroKillTrickMode::Standard;
	/** Step 28A：是否启用多层无懈反制链（奇数抵消、偶数生效；默认 false 保持旧单层回归兼容）。 */
	bool bEnableMultiLayerNullify = false;
	/** Step 28A：当前目标已叠加的无懈层数。 */
	int32 CurrentNullifyLayer = 0;
	/** Step 28A：决斗双方座位（[0]=发起者，[1]=目标）、各自每轮需求与本轮剩余需出杀数。 */
	int32 DuelSeats[2] = { -1, -1 };
	int32 DuelRequiredStrikes[2] = { 1, 1 };
	int32 DuelRemainingStrikes[2] = { 1, 1 };
	int32 DuelTurnIndex = 1;
	/** S28A-R1-05：多层无懈每目标逆时针询问序、游标及本轮是否有人出牌。 */
	TArray<int32> NullifyAskOrder;
	int32 NullifyAskIndex = 0;
	bool bNullifyPlayedThisRound = false;
	/** Step 28A：决斗或借刀使用的进攻牌 ID 白名单（默认杀）。 */
	TArray<FString> StrikeCardIds;
	/** Step 28A：借刀杀人被指定的受击座位。 */
	int32 BorrowVictimSeat = -1;
	/** Step 28A：借刀等待内嵌攻击子帧结束。 */
	bool bWaitingBorrowAttack = false;
	/** Step 28A：五谷丰登公共亮牌池实体 ID 列表（暂驻本事件结算区）。 */
	TArray<int32> PoolCardIds;
	/** 群体响应锦囊参数：true=需出闪（万箭齐发），false=需出杀（烽火狼烟）；伤害值与当前目标防具判定消耗状态。 */
	bool bAoeIsDodge = false;
	int32 AoeDamage = 1;
	bool bAoeArmorJudgeConsumed = false;
	bool bAoeAwaitingArmorJudge = false;

	void Reset()
	{
		bActive = false;
		bWaitingDamage = false;
		EventId = 0ULL;
		SourceSeat = -1;
		bContinueAfterActorDeath = false;
		BaseCardIds.Reset();
		Cursor = 0;
		TargetSeats.Reset();
		EffectSeats.Reset();
		EffectAmounts.Reset();
		EffectKinds.Reset();
		NullifyCardIds.Reset();
		EffectiveCardId.Reset();
		UsageMode = EHeroKillUsageMode::Native;
		bRecordActivePlayOnFinish = true;
		Mode = EHeroKillTrickMode::Standard;
		bEnableMultiLayerNullify = false;
		CurrentNullifyLayer = 0;
		DuelSeats[0] = -1;
		DuelSeats[1] = -1;
		DuelRequiredStrikes[0] = 1;
		DuelRequiredStrikes[1] = 1;
		DuelRemainingStrikes[0] = 1;
		DuelRemainingStrikes[1] = 1;
		DuelTurnIndex = 1;
		NullifyAskOrder.Reset();
		NullifyAskIndex = 0;
		bNullifyPlayedThisRound = false;
		StrikeCardIds.Reset();
		BorrowVictimSeat = -1;
		bWaitingBorrowAttack = false;
		PoolCardIds.Reset();
		bAoeIsDodge = false;
		AoeDamage = 1;
		bAoeArmorJudgeConsumed = false;
		bAoeAwaitingArmorJudge = false;
	}
};

/**
 * 进行中的目标选牌续体状态（19B：用于弃置/转移目标牌）。
 * 职责：在请求打开时内部锁定暗手牌不透明令牌到真实实体 ID 的映射，防止同槽换牌误选与牌面泄露。
 * 依赖：EHeroKillCardZone 与 FHeroKillSelectCandidate。
 * 生命周期边界：由 FHeroKillBattle 私有持有，选牌结算收尾后重置。
 */
struct FHeroKillSelectTargetContinuation
{
	bool bActive = false;
	bool bTransfer = false;
	uint64 EventId = 0ULL;
	int32 ActorSeat = -1;
	int32 TargetSeat = -1;
	int32 SourceCardId = 0;
	/** 内部锁定的暗手牌映射：HandOpaqueToken -> ExpectedEntityCardId。 */
	TMap<int32, int32> HandTokenToEntityId;
	/** 请求打开时固化的候选列表。 */
	TArray<FHeroKillSelectCandidate> Candidates;

	void Reset()
	{
		bActive = false;
		bTransfer = false;
		EventId = 0ULL;
		ActorSeat = -1;
		TargetSeat = -1;
		SourceCardId = 0;
		HandTokenToEntityId.Reset();
		Candidates.Reset();
	}
};

/**
 * 双座位对局。
 * 职责：维护对局生命周期、唯一行动闸门、统一防重入响应入口、跨挂起操作级事件预算、卡牌定义快照与内部故障封口。
 * 依赖：FHeroKillCardZoneManager、FHeroKillPlayerState、FHeroKillBattleRng、FHeroKillCardDefinition。
 * 生命周期边界：TryStart 失败时不改已有对局；进入内部故障或终局后封锁后续全部命令与响应。
 */
class HEROKILLCORE_API FHeroKillBattle
{
public:
	// =========================================================================
	// 一、对局初始化入口（独立开局校验 + 原子替换，不走回合内行动闸门）
	// =========================================================================

	/**
	 * 用请求创建对局：独立校验双方英雄与参数，深拷贝牌表、卡牌定义与英雄，展开并按 bShuffle 洗牌后按座次发牌。
	 * 参数：
	 *   Request - 开局请求；
	 *   OutError - 失败时的中文原因。失败时本对象保持调用前状态不变。
	 * 返回值：展开、发牌和双方绑定都成功时返回 true。
	 */
	bool TryStart(const FHeroKillBattleStartRequest& Request, FString& OutError);

	// =========================================================================
	// 二、对外正式命令入口（玩家与 AI 共用，统一过行动闸门或防重入响应预检）
	// =========================================================================

	/**
	 * 沿六阶段顺序前进一步。摸牌阶段自动摸 drawPerTurn 张；出牌阶段必须调用 TryEndPlay；
	 * 弃牌阶段未超限直接进入结束。统一受行动闸门保护（终局、故障、挂起、未清栈或死人一律拒绝）。
	 * 参数：OutError - 失败时的中文原因。
	 * 返回值：阶段已前进返回 true。
	 */
	bool TryAdvancePhase(FString& OutError);

	/**
	 * 当前行动方主动结束出牌，进入弃牌阶段。
	 * 参数：Seat - 声明的行动座位；OutError - 失败时的中文原因。拒绝时不改任何状态。
	 * 返回值：已进入弃牌阶段返回 true。
	 */
	bool TryEndPlay(int32 Seat, FString& OutError);

	/**
	 * 在弃牌阶段弃掉指定手牌。张数必须正好等于超出上限的数量。
	 * 参数：Seat - 当前行动座位；EntityCardIds - 要弃置的实体牌；OutError - 失败时的中文原因。
	 * 返回值：弃牌成功并进入结束阶段返回 true。
	 */
	bool TryDiscardForTurn(int32 Seat, const TArray<int32>& EntityCardIds, FString& OutError);

	/**
	 * 在出牌阶段记下待确认的选牌和目标，不移牌、不扣次、不推随机流。
	 * 参数：Seat、CardEntityId、TargetSeat 见意图字段；OutError 为失败原因。
	 * 返回值：意图已记下返回 true。
	 */
	bool TrySetPlayIntent(int32 Seat, int32 CardEntityId, int32 TargetSeat, FString& OutError);

	/**
	 * 取消当前待确认意图。不移牌、不扣次、不推进随机流。
	 * 参数：Seat - 必须是意图所属座位；OutError - 失败原因。
	 * 返回值：意图已清除返回 true。
	 */
	bool TryCancelPlayIntent(int32 Seat, FString& OutError);

	/**
	 * 正式提交当前待确认出牌意图（19B 统一收口到 FHeroKillCardPlayDispatcher::TryPlayCard）。
	 * 预检或派发失败时保持局面零变更；成功后清空意图并按卡牌定义完成结算或挂起响应。
	 */
	bool TryCommitPlayIntent(int32 Seat, FString& OutError);

	/**
	 * 在出牌阶段记下待确认的主动技能意图（Step 20）：预检条件、限次与费用牌，但不扣费、不计次、不推进随机流。
	 * 参数：Seat - 行动座位；StableInstanceId - 技能实例号；CostEntityCardIds - 拟支付费用牌；TargetSeat - 目标座位（无目标填 -1）；OutError - 失败原因。
	 * 返回值：预检通过并记下意图返回 true。
	 */
	bool TrySetActiveSkillIntent(
		int32 Seat,
		uint64 StableInstanceId,
		const TArray<int32>& CostEntityCardIds,
		int32 TargetSeat,
		FString& OutError);

	/**
	 * 取消当前待确认的主动技能意图（Step 20）：绝不扣费、不计次、不推进随机流。
	 * 参数：Seat - 必须是意图所属座位；OutError - 失败原因。
	 * 返回值：意图已清除返回 true。
	 */
	bool TryCancelActiveSkillIntent(int32 Seat, FString& OutError);

	/**
	 * 正式提交当前待确认的主动技能意图（Step 20）：复验后锁定修正、扣费、按策略落账计次并进入概率判定与结算。
	 * 参数：Seat - 行动座位；OutError - 失败原因。
	 * 返回值：提交成功（结算完成或合法挂起等待后续选择）返回 true。
	 */
	bool TryCommitActiveSkillIntent(int32 Seat, FString& OutError);

	/**
	 * 正式提交当前待确认的主动技能意图（带当前有效概率修正集合重载）。
	 * 职责：出牌阶段复验意图、费用与限次，按传入的当前有效概率修正集合锁定最终阈值并执行扣费、计次与结算。
	 * 参数：
	 *   Seat - 行动座位（必须与待确认意图所属座位一致）；
	 *   Modifiers - 本次发动可见的概率修正集合（在确认瞬间按槽位无关定点流水线锁定）；
	 *   OutError - 预检拒绝、修正冲突或执行失败时的中文原因。
	 * 返回值：提交成功（结算完成或合法挂起等待后续选择）返回 true；预检失败时返回 false 且保持局面零变更。
	 */
	bool TryCommitActiveSkillIntent(int32 Seat, const TArray<FHeroKillProbModifier>& Modifiers, FString& OutError);

	/**
	 * 统一防重入对外响应入口。
	 * 调用方必须显式传入 BattleId、RequestSeq、ResponderSeat、Kind、ChosenAction 与选牌字段。
	 * 先执行只读预检（ValidateDecision），拒绝时保证局面 100% 零变更且可重试；
	 * 预检通过并提交后若续体推进发生不可恢复失败，立即置内部故障封口并终止当前操作。
	 * 参数：Response - 外部提交的响应载荷；OutError - 失败原因。
	 * 返回值：响应成功并完成本步续体推进返回 true。
	 */
	bool TrySubmitResponse(const FHeroKillResponse& Response, FString& OutError);

	// =========================================================================
	// 三、只读查询接口
	// =========================================================================

	/** 获取对局唯一 ID。未开局时为 0。 */
	uint64 GetBattleId() const { return BattleId; }

	/** 获取开局时复制的规则集 ID。 */
	const FString& GetRuleSetId() const { return RuleSetId; }

	/** 获取开局时复制的内容版本。 */
	const FString& GetContentVersion() const { return ContentVersion; }

	/** 获取已结束的回合总数。 */
	int32 GetRoundCount() const { return RoundCount; }

	/** 只读共享牌区。 */
	const FHeroKillCardZoneManager& GetZones() const { return Zones; }

	/** 按座位只读查找玩家（有效范围 0..SeatCount-1）。 */
	const FHeroKillPlayerState* FindPlayer(int32 Seat) const;

	/** 当前总座位数（2..7）。 */
	int32 GetSeatCount() const { return Players.Num(); }

	/** 是否为多人双阵营团队模式。 */
	bool IsTeamBattle() const { return bTeamBattle; }

	/** 真人控制座位号（无真人时为 -1）。 */
	int32 GetHumanSeat() const { return HumanSeat; }

	/** 开局指定的先手座位号。 */
	int32 GetFirstActiveSeat() const { return FirstActiveSeat; }

	/** 校验座位号是否在当前对局有效范围内。 */
	bool IsValidSeat(int32 Seat) const { return Seat >= 0 && Seat < Players.Num(); }

	/** 从 FromSeat 出发逆时针查找下一名存活座位；全部阵亡时返回 INDEX_NONE。 */
	int32 FindNextAliveSeat(int32 FromSeat) const;

	/** 从 FromSeat 出发逆时针查找默认敌方存活目标（无敌方时回退其他存活座位）。 */
	int32 FindDefaultOpponentSeat(int32 FromSeat) const;

	/** 计算两名存活座位之间的环形最短基础距离（同座为 0，非法或已阵亡返回 INDEX_NONE）。 */
	int32 ComputeBaseRingDistance(int32 ActorSeat, int32 TargetSeat) const;

	/** 判断两座位是否同属一个公开阵营。 */
	bool IsAlliesWith(int32 SeatA, int32 SeatB) const;

	/** 安排指定存活座位跳过下一次完整回合（保留过点到期时钟）。 */
	void ScheduleSkipFullTurn(int32 Seat);

	/** B132：回合归属者中途非终局阵亡后的安全收尾（清回合状态、重置限次并移交下一存活座位）。 */
	bool HandleTurnOwnerDeathCleanup(FString& OutError);

	/** 当前行动座位。未开局时为 -1。 */
	int32 GetActiveSeat() const { return ActiveSeat; }

	/** 当前阶段。 */
	EHeroKillTurnPhase GetPhase() const { return Phase; }

	/** 只读随机流。 */
	const FHeroKillBattleRng& GetRng() const { return Rng; }

	/** 获取本局开局随机种子（供超限诊断复现）。 */
	uint64 GetBattleSeed() const { return BattleSeed; }

	/** 获取预算超限时的诊断快照（未超限时 bValid 为 false）。 */
	const FHeroKillBudgetDiagnostic& GetBudgetDiagnostic() const { return BudgetDiagnostic; }

	/** 只读获取本局已提交的命令与响应输入序列。 */
	const TArray<FString>& GetInputHistory() const { return BattleInputHistory; }

	/** 当前对局结局。None 表示尚未终局。 */
	EHeroKillMatchOutcome GetMatchOutcome() const { return MatchOutcome; }

	/** 双方都完成过的整轮数。 */
	int32 GetCompletedRounds() const { return CompletedRounds; }

	/** 事件栈当前深度。 */
	int32 GetEventCount() const { return EventStack.Num(); }

	/** 当前根操作累计派发事件数（跨挂起持续累计，根操作彻底收尾后归零）。 */
	int32 GetOperationEventCount() const { return OperationEventCount; }

	/** 当前是否存在尚未收尾的根操作。 */
	bool IsOperationActive() const { return bOperationActive; }

	/** 本局单次操作的事件预算上限。 */
	int32 GetEventStackBudget() const { return EventStackBudget; }

	/** 是否已进入不可恢复的内部故障封口状态。 */
	bool IsInternalFaulted() const { return bInternalFaulted; }

	/** 内部故障封口原因。未故障时为空。 */
	const FString& GetInternalFaultReason() const { return InternalFaultReason; }

	/** 按卡牌定义 ID 查询局内深拷贝快照（不存在返回空）。 */
	const FHeroKillCardDefinition* FindCardDefinition(const FString& CardId) const;

	/** 按技能定义 ID 查询局内深拷贝快照（不存在返回空）。 */
	const FHeroKillSkillDefinition* FindSkillDefinition(const FString& SkillId) const;

	/** 更改 Seat 的 Slot（空印 ID 表示卸下）。失败返回 false 并定位 Error，当前配装与计次保持原状。 */
	bool TrySetSealSlot(int32 Seat, const FHeroKillSealSlot& Slot, FHeroKillSealSlotError& Error);

	/** 返回 Seat 当前可保存的槽位选择。不存在的座位返回空列表。 */
	TArray<FHeroKillSealSlot> GetSealLoadout(int32 Seat) const;

	/** 检查 Seat 的装配实例 AnchorId 是否仍在原主槽授予 SkillId。不存在时返回 false。 */
	bool IsMainSealGrantPresent(int32 Seat, uint64 AnchorId, const FString& SkillId) const;

	/** 返回 Seat 未命中有效技能的辅印修正。TargetSeat 为事件目标，缺省时 Target 作用域显示未激活。 */
	TArray<FHeroKillSealBindingDiagnostic> GetSealBindingDiagnostics(int32 Seat, int32 TargetSeat = INDEX_NONE) const;

	/** 将 Instance 的印概率修正追加到 OutModifiers。Target 作用域仅从已锁定的 TargetSeat 获取修正。 */
	void AppendSealProbabilityModifiers(const FHeroKillSkillInstance& Instance, int32 TargetSeat,
		TArray<FHeroKillProbModifier>& OutModifiers) const;

	/**
	 * 实时生成技能实例本次生效的定义副本（依次应用主印等级与辅印数值、限次/费用/条件、追加子效果修正）。
	 * 参数：Instance - 技能实例；BaseDefinition - 基础技能定义；TargetSeat - 已锁定目标座位（无则传 INDEX_NONE）；
	 *       OutEffective - 输出生效定义；TriggerTiming - 可选当前触发时点；bOutTurnLimitZeroed/bOutMatchLimitZeroed - 限次被修正压至 0 标记。
	 * 返回值：主印授予技能等级（非主印来源返回 0）。
	 */
	int32 ResolveEffectiveSkillDefinition(
		const FHeroKillSkillInstance& Instance,
		const FHeroKillSkillDefinition& BaseDefinition,
		int32 TargetSeat,
		FHeroKillSkillDefinition& OutEffective,
		const FString* TriggerTiming = nullptr,
		bool* bOutTurnLimitZeroed = nullptr,
		bool* bOutMatchLimitZeroed = nullptr) const;

	/** 只读获取局内卡牌定义快照表。 */
	const TMap<FString, FHeroKillCardDefinition>& GetCardDefinitions() const { return CardsById; }

	/**
	 * 基于局内 CardsById 生成共用可救援牌 ID 集合。
	 * 筛选规则：bEnabled == true、Timing 含 "Dying"、且 Effects 含 EFF_HEAL_HP。
	 * 返回值：按字典序排列的可救援卡牌 ID 列表。
	 */
	TArray<FString> GetSharedRescueCardIds() const;

	/**
	 * 从局内 CardsById 解析并校验指定救援牌的回复量（Heal）。
	 * 规则：卡牌必须已启用、Timing 含 "Dying"、含 EFF_HEAL_HP 效果；未显式配置 Heal 时默认为 1；
	 * 显式配置 Heal 时必须为正整数，否则拒绝并写入中文原因。
	 * 参数：CardId - 卡牌定义 ID；OutHealAmount - 输出正整数回复量；OutError - 校验失败原因。
	 * 返回值：校验通过返回 true。
	 */
	bool TryResolveRescueHealAmount(const FString& CardId, int32& OutHealAmount, FString& OutError) const;

	/** 已经派发的「造成/受到伤害后」次数。 */
	int32 GetPostDamageDispatchCount() const { return PostDamageDispatchCount; }

	/** 死亡离场真正写入终局的次数。 */
	int32 GetDeathOutcomeAssignmentCount() const { return DeathOutcomeAssignmentCount; }

	/** 是否仍在濒死求救。 */
	bool IsDying() const { return Dying.bActive; }

	/** 父事件收尾时跳过默认弃置的原因。 */
	const TArray<FString>& GetSettlementSkipNotes() const { return SettlementSkipNotes; }

	/** 多目标流程里被跳过的目标及原因。 */
	const TArray<FString>& GetTrickSkipNotes() const { return TrickSkipNotes; }

	/** 最近一次判定的结局。0 成功，1 失败，2 无牌可翻。 */
	uint8 GetLastJudgmentStatus() const { return LastJudgmentStatus; }

	/** 最近一次无牌可翻的原因。 */
	const FString& GetLastJudgmentReason() const { return LastJudgmentReason; }

	/** 只统计真正判定失败的次数。无牌可翻不加。 */
	int32 GetJudgmentFailureCount() const { return JudgmentFailureCount; }

	/** 本回合判定失效后是否跳过出牌阶段。 */
	bool ShouldSkipPlayThisTurn() const { return bSkipPlayThisTurn; }

	/** 读取栈中指定下标的事件帧，越界返回空。 */
	const FHeroKillEventFrame* GetEventFrame(int32 Index) const;

	/** 当前未完成的决策请求。没有时返回空。 */
	const FHeroKillDecisionRequest* GetOpenRequest() const;

	/** Step 28A：只读获取当前判定区绑定列表（供生效牌名统一禁重与测试断言）。 */
	const TArray<FHeroKillDelayedBinding>& GetDelayedBindings() const { return DelayedBindings; }

	/** Step 28A：只读查询指定技能来源是否因翻前取消被封锁至本回合末。 */
	bool IsJudgmentSourceDisabledThisTurn(int32 Seat, const FString& SourceId) const
	{
		return DisabledJudgmentSourcesThisTurn.Contains(FString::Printf(TEXT("%d:%s"), Seat, *SourceId));
	}

	/** Step 28A：只读获取防具判定被翻前取消的累计次数。 */
	int32 GetArmorJudgeCancelCount() const { return ArmorJudgeCancelCount; }

	/** Step 28A：只读获取当前活动攻击目标标记（B222/B273）。 */
	const FHeroKillStrikeTargetMarks& GetActiveStrikeMarks() const { return Strike.TargetMarks; }

	/** Step 28A：只读获取当前活跃攻击目标座位号（无活动攻击返回 -1）。 */
	int32 GetActiveStrikeDefenderSeat() const { return Strike.bActive ? Strike.DefenderSeat : INDEX_NONE; }

	/** Step 28A：只读获取当前事件栈深度。 */
	int32 GetEventStackDepth() const { return EventStack.Num(); }

	/** Step 28B：本回合已成功提交的主动出杀次数。 */
	int32 GetStrikeUsesThisTurn() const { return StrikeUsesThisTurn; }

	/** Step 28B：只读获取空手事实、交互续体与使用方式等附加状态。 */
	const FHeroKillS28BBattleState& GetS28BState() const { return S28B; }

	/** 只读获取局内技能注册表（Step 20）。 */
	const FHeroKillSkillRegistry& GetSkillRegistry() const { return SkillRegistry; }

	/** 只读获取局内技能七级概率漏斗（Step 20）。 */
	const FHeroKillFunnel& GetSkillFunnel() const { return SkillFunnel; }

	/** 只读获取局内技能自然判定统计（Step 20）。 */
	const FHeroKillNaturalRollStats& GetSkillRollStats() const { return SkillRollStats; }

	/** 只读获取本局技能执行记录列表（Step 20）。 */
	const TArray<FHeroKillSkillExecutionRecord>& GetSkillExecutionLog() const { return SkillExecutionLog; }

	/** 只读获取当前待确认主动技能意图（Step 20）。 */
	const FHeroKillActiveSkillIntent& GetActiveSkillIntent() const { return ActiveSkillIntent; }

	/** 只读获取最近一次转化技生成的虚拟牌快照（Step 21；尚未发生转化时返回空）。 */
	const FHeroKillVirtualCard* GetLastConvertedVirtualCard() const
	{
		return bHasLastConvertedVirtualCard ? &LastConvertedVirtualCard : nullptr;
	}

private:
	/** 按座位取得可修改的玩家状态（仅限内部结算续体与测试夹具调用，严禁对外暴露）。 */
	FHeroKillPlayerState* FindPlayerMutable(int32 Seat);

	/** 手牌上限。未配置覆盖值时等于当前体力且不低于 0。 */
	int32 ResolveHandLimit(const FHeroKillPlayerState& Player) const;

	/** 当前手牌超出上限的张数。未超出时为 0。 */
	int32 CountExcessHandCards(int32 Seat) const;

	/** 结束阶段：清本回合状态与计数；双人局一方已死时立即终局，否则交给存活对手起始阶段。 */
	void FinishTurn();

	/**
	 * 统一顶层行动闸门。
	 * 强制同时满足：未故障、未终局、无挂起请求、事件栈为空、座位为当前行动方、行动方存活、阶段匹配。
	 */
	bool EnsureCanAct(int32 Seat, EHeroKillTurnPhase ExpectedPhase, const TCHAR* ActionName, FString& OutError) const;

	/** 统一顶层行动闸门（不校验特定阶段，仅校验已开局与当前行动方存活等通用条件，用于 TryAdvancePhase）。 */
	bool EnsureCanActCurrentPhase(const TCHAR* ActionName, FString& OutError) const;

	/** 只读响应预检并输出预检确认的使用分类。失败时保证对局零变更。 */
	bool ValidateDecision(const FHeroKillResponse& Response, EHeroKillUsageMode& OutConfirmedUsageMode, FString& OutError) const;

	/** 标记外层根操作开始并记录根命令描述，保证子事件不会提前清零操作预算。 */
	void BeginRootOperation(const FString& RootCommand);

	/**
	 * 记录一条已提交的命令或响应输入，供预算超限诊断复现。
	 * 参数：Entry - 包含影响结算实际参数的输入描述；bIsRootCommand - 是否为当前根操作的根命令提交。
	 */
	void RecordCommittedInput(const FString& Entry, bool bIsRootCommand = false);

	/**
	 * 将字符串数组按实际 FString 长度无歧义序列化为“元素个数:[逐项转义引号]”（如 2:["A","B"]），
	 * 逐字符转义反斜杠、双引号、回车、换行及内嵌零字符（\u0000），
	 * 保留每个元素的准确边界与完整内容，避免白名单输入在超限诊断中发生碰撞或截断。
	 */
	static FString FormatQuotedStringList(const TArray<FString>& Items);

	/** 预检是否还够分配 NeededEvents 个事件；超预算立即置 BudgetExceeded 并封锁后续操作。 */
	bool CheckEventBudget(int32 NeededEvents, FString& OutError);

	/** 统一分配单调递增 EventId 并累计至当前根操作预算。超限时置 BudgetExceeded。 */
	bool TryAllocateEventId(uint64& OutEventId, FString& OutError);

	/** 仅当事件栈为空且无挂起请求、未故障未终局时结束根操作并归零本次操作计数。 */
	void EndRootOperation();

	/** 进入不可恢复的内部故障封口：记录原因、关闭请求、封锁后续操作，绝不伪装成规则平局。 */
	void MarkInternalFault(const FString& Reason);

	/** 延时牌以任意方式离开判定区时，清理其绑定条目，防止同实体回收再贴命中旧绑定。 */
	void CleanupDelayedBinding(int32 EntityCardId);

	/** 挂起栈顶事件并打开带类型与源事件号的决策请求（仅供内部续体与测试夹具调用）。 */
	bool TrySuspendForDecision(
		int32 ResponderSeat,
		EHeroKillRequestKind Kind,
		uint64 SourceEventId,
		const TArray<FString>& AllowedActions,
		FString& OutError);

	/** 在栈顶压入子事件并保存父帧恢复游标（统一走 TryAllocateEventId）。 */
	bool TryPushChildEvent(FString& OutError);

	/** Step 28A：压入带显式 FrameKind 的子事件并记录父帧 WaitingChildEventId。 */
	bool TryPushChildEventWithKind(EHeroKillEventFrameKind Kind, FString& OutError);

	/** 弹出栈顶子事件并恰好恢复父帧游标一次。 */
	bool TryPopChildEvent(FString& OutError);

	/** Step 28A：弹出栈顶子事件并向父帧传递一次性结果码。 */
	bool TryPopChildEventWithOutcome(uint8 OutcomeCode, FString& OutError);

	/** S28A-R1-01：子事件抢占前暂存的父级挂起请求，返回父帧时重新签发新 RequestSeq 恢复。 */
	bool YieldOpenRequestForChild(FString& OutError);

	/** S28A-R1-01：回滚最近一次暂存的父级挂起请求（仅在压入子帧失败时使用）。 */
	void RestoreLastYieldedRequestOnFailure();

	/** S28A-R1-01：按栈顶 FrameKind + EventId + ResumeCursor 统一路由恢复，禁止依赖全局活动标志猜测父流程。 */
	bool ResumeTopFrame(FString& OutError);

	/** 修改指定事件帧恢复游标。 */
	bool TrySetResumeCursor(uint64 EventId, int32 Cursor, FString& OutError);

	/** 供回复效果写入已校验后的新体力并记录轮内进展。 */
	bool ApplyRecoverHp(int32 Seat, int32 NextHp, FString& OutError);

	/** 按死亡、双空无进展、满轮顺序评估终局。预算异常保持原样。 */
	EHeroKillMatchOutcome EvaluateRoundEnd() const;

	// 受控内部友元：仅限结算续体模块与专用测试访问器。
	friend class FHeroKillStrikePlay;
	friend class FHeroKillDamagePlay;
	friend class FHeroKillZoneEffects;
	friend class FHeroKillTrickPlay;
	friend class FHeroKillJudgment;
	friend class FHeroKillDelayedPlay;
	friend class FHeroKillEquipmentPlay;
	friend class FHeroKillVitality;
	friend class FHeroKillCardPlayDispatcher;
	friend class FHeroKillSkillEffects;
	friend class FHeroKillSkillExecutor;
	friend class FHeroKillSkillChain;
	friend class FHeroKillVirtualCardConvert;
	friend class FHeroKillBattleTestAccessor;
	friend class FHeroKillPaymentPrecheck;
	friend class FHeroKillHandEmptyFacts;
	friend class FHeroKillObserverViews;
	friend class FHeroKillSkillInteraction;
	friend class FHeroKillDyingExclusive;
	friend class FHeroKillEffectiveSuit;
	friend class FHeroKillOfficialTrickPlay;
	friend class FHeroKillOfficialEquipment;

	uint64 BattleId = 0ULL;
	uint64 BattleSeed = 0ULL;
	FString RuleSetId;
	FString ContentVersion;
	int32 RoundCount = 0;
	int32 DrawPerTurn = 2;
	int32 HandLimitOverride = -1;
	int32 ActiveSeat = -1;
	int32 MaxRounds = 200;
	int32 EventStackBudget = 256;
	int32 CompletedRounds = 0;
	EHeroKillTurnPhase Phase = EHeroKillTurnPhase::None;
	EHeroKillMatchOutcome MatchOutcome = EHeroKillMatchOutcome::None;
	bool bInternalFaulted = false;
	FString InternalFaultReason;
	EHeroKillFaultInjectionPoint FaultInjection = EHeroKillFaultInjectionPoint::None;
	bool bDrawConsumedThisTurn = false;
	bool bRoundProgress = false;
	bool bOperationActive = false;
	int32 OperationEventCount = 0;
	FString CurrentOperationRootCommand;
	bool bCurrentRootCommandRecorded = false;
	TArray<uint64> CurrentOperationEventChain;
	TArray<FString> CurrentOperationTriggerTrace;
	TArray<FString> CurrentOperationInputs;
	TArray<FString> BattleInputHistory;
	FHeroKillBudgetDiagnostic BudgetDiagnostic;
	int32 StrikeUsesThisTurn = 0;
	int32 PostDamageDispatchCount = 0;
	int32 DeathOutcomeAssignmentCount = 0;
	FHeroKillStrikeContinuation Strike;
	TArray<FHeroKillStrikeContinuation> SuspendedStrikes;
	FHeroKillDyingContinuation Dying;
	TArray<FHeroKillDyingContinuation> SuspendedDyings;
	FHeroKillDeferredSkillDamage DeferredSkillDamage;
	FHeroKillTrickContinuation Trick;
	TArray<FHeroKillTrickContinuation> SuspendedTricks;
	FHeroKillDamageContinuation ActiveDamage;
	TArray<FHeroKillDamageContinuation> SuspendedDamages;
	FHeroKillJudgmentContinuation Judgment;
	TArray<FHeroKillJudgmentContinuation> SuspendedJudgments;
	FHeroKillDelayedActiveContinuation DelayedActive;
	FHeroKillTurnPhaseContinuation TurnPhaseCont;
	FHeroKillPhaseHookConfig PhaseHookConfig;
	FHeroKillSelectTargetContinuation SelectTarget;
	TArray<FString> TrickSkipNotes;
	TArray<FString> SettlementSkipNotes;
	/** Step 28A：本回合被翻前取消封锁的技能来源键（Format: "Seat:SourceId"），回合末清理。 */
	TSet<FString> DisabledJudgmentSourcesThisTurn;
	/** Step 28A：本防御机会已因翻前取消消耗的防具判定次数记录。 */
	int32 ArmorJudgeCancelCount = 0;
	TArray<FHeroKillDelayedBinding> DelayedBindings;
	TArray<int32> SettledDelayedIds;
	bool bSkipPlayThisTurn = false;
	uint8 LastJudgmentStatus = 0;
	int32 JudgmentFailureCount = 0;
	FString LastJudgmentReason;
	uint64 NextMoveBatchSeq = 1ULL;
	uint64 NextEventId = 1ULL;
	uint64 NextRequestSeq = 1ULL;
	FHeroKillPlayIntent PlayIntent;
	FHeroKillActiveSkillIntent ActiveSkillIntent;
	FHeroKillSkillTriggerContinuation SkillTrigger;
	TArray<FHeroKillSkillTriggerContinuation> ParentSkillTriggerStack;
	TSet<FString> TriggeredSkillDedupKeys;
	bool bHasLastConvertedVirtualCard = false;
	FHeroKillVirtualCard LastConvertedVirtualCard;
	FHeroKillSkillRegistry SkillRegistry;
	FHeroKillFunnel SkillFunnel;
	FHeroKillNaturalRollStats SkillRollStats;
	TArray<FHeroKillSkillExecutionRecord> SkillExecutionLog;
#if WITH_DEV_AUTOMATION_TESTS
	bool bHasTestSkillRollOverride = false;
	EHeroKillPermyriadForce TestSkillRollForce = EHeroKillPermyriadForce::None;
	int32 TestSkillRollSample = 0;
#endif
	FHeroKillDecisionRequest OpenRequest;
	TArray<FHeroKillDecisionRequest> SuspendedRequests;
	TArray<FHeroKillEventFrame> EventStack;
	TMap<FString, FHeroKillCardDefinition> CardsById;
	TMap<FString, FHeroKillSkillDefinition> SkillsById;

	/** 局内槽位持有真实来源身份和对应的注册表贡献者。 */
	struct FEquippedSeal
	{
		FHeroKillSealSlot Slot;
		uint64 AnchorId = 0;
		TMap<uint64, uint64> Grants;
	};
	bool MatchesSealModifier(int32 SealSeat, const FHeroKillSealModifierDefinition& Modifier,
		const FHeroKillSkillInstance& Instance, int32 TargetSeat) const;

	/** 对 InOutDefinition 应用 Instance 的在位主印等级参数，返回授予技能等级，无在位主印时返回 0。 */
	int32 ApplyMainSealSkillLevel(const FHeroKillSkillInstance& Instance, FHeroKillSkillDefinition& InOutDefinition) const;
	struct FBoundSealModifier
	{
		FString SourceKey;
		FHeroKillSealModifierDefinition Modifier;
		int32 Level = 0;
	};
	EHeroKillLoadoutMode LoadoutMode = EHeroKillLoadoutMode::Demo;
	bool bTeamBattle = false;
	int32 HumanSeat = -1;
	int32 FirstActiveSeat = 0;
	TSet<int32> CompletedRoundSeats;
	TArray<int32> SeatHeroStars;
	TArray<int32> SeatHeroLevels;
	TArray<FBoundSealModifier> CollectSealModifiers(const FHeroKillSkillInstance& Instance, int32 TargetSeat) const;
	TMap<FString, FHeroKillMainSealDefinition> MainSealsById;
	TMap<FString, FHeroKillSupportSealDefinition> SupportSealsById;
	TArray<TArray<FEquippedSeal>> EquippedSeals;
	uint64 NextSealAnchorId = 1;
	FHeroKillDeckDefinition DeckCopy;
	/** 提交可能涉及装备的移牌批次。失败返回诊断，牌区和技能注册表均保持原状。成功后记录空手事实。 */
	FHeroKillCardMoveResult MoveCardsWithEquipment(const FHeroKillCardMoveBatchRequest& Request);

	/** Step 28B：摸牌并在空手事实之后供强运、谪仙等入口复用。 */
	bool DrawCardsForS28B(int32 Seat, int32 Count, uint64 BatchEventId, FString& OutError);

	FHeroKillS28BBattleState S28B;

	FHeroKillCardZoneManager Zones;
	FHeroKillBattleRng Rng;
	TArray<FHeroKillPlayerState> Players;
};
