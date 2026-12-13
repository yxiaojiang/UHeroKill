// 版权与工程归属：HeroKill
// 职责：定义双座位对局。双方共用一副牌，各自持有独立的英雄快照和玩家状态。
// 依赖：英雄定义、玩家状态、区域管理器、对局随机流。不依赖 HeroKillData，也不推进回合阶段。
// 生命周期边界：值类型对局对象。TryStart 成功后，内部副本与调用方之后对请求的修改互不影响。

#pragma once

#include "CoreMinimal.h"
#include "Decks/HeroKillDeckDefinition.h"
#include "Heroes/HeroKillHeroDefinition.h"
#include "Players/HeroKillPlayerState.h"
#include "Probability/HeroKillBattleRng.h"
#include "Turns/HeroKillTurnPhase.h"
#include "Events/HeroKillEventTypes.h"
#include "Effects/HeroKillDelayedPlay.h"

/**
 * 开局请求。
 * 职责：携带对局 ID、规则与内容版本，以及即将被深拷贝的牌表和双方英雄。
 * 依赖：牌表定义、英雄定义。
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

	/** 共享牌堆使用的牌表。对局会再复制一份后展开。 */
	FHeroKillDeckDefinition Deck;

	/** 座位 0 的英雄定义。 */
	FHeroKillHeroDefinition Seat0Hero;

	/** 座位 1 的英雄定义。 */
	FHeroKillHeroDefinition Seat1Hero;

	/** 本局随机种子。洗牌流留给后续回收，开局发牌本身不洗牌。 */
	uint64 BattleSeed = 0ULL;

	/** 每位开局发放的张数。必须大于 0，且牌堆要够发完。与规则里的 initialHandSize 是同一个数，由调用方抄入。 */
	int32 OpeningCardsPerSeat = 4;

	/** 每回合自动摸牌张数。必须大于 0，与规则 JSON 的 drawPerTurn 是同一个数。 */
	int32 DrawPerTurn = 2;

	/** 满轮平局的轮数上限。缺省 200，与演示规则和计划默认值相同。 */
	int32 MaxRounds = 200;

	/** 单次操作的事件预算。缺省 256，与演示规则和计划默认值相同。 */
	int32 EventStackBudget = 256;

	/**
	 * 手牌上限覆盖。小于 0 表示没有单独配置，上限等于当前体力且不低于 0。
	 * 冻结规则文件没有手牌上限字段，所以缺省走体力，不另造一个默认张数。
	 */
	int32 HandLimitOverride = -1;
};

/**
 * 双座位对局。
 * 职责：保存对局 ID、版本、共享牌区、随机流和两名玩家的独立状态。
 * 依赖：FHeroKillCardZoneManager、FHeroKillPlayerState、FHeroKillBattleRng。
 * 生命周期边界：TryStart 失败时不改已有对局。成功后的英雄与牌表都是内部副本。
 */
class HEROKILLCORE_API FHeroKillBattle
{
public:
	/**
	 * 用请求创建对局：校验双方英雄，深拷贝牌表和英雄，展开共享牌堆，再按座次发牌。
	 * 参数：
	 *   Request - 开局请求；
	 *   OutError - 失败时的中文原因。失败时本对象保持调用前的状态。
	 * 返回值：展开、发牌和双方绑定都成功时返回 true。
	 */
	bool TryStart(const FHeroKillBattleStartRequest& Request, FString& OutError);

	/** 获取对局唯一 ID。未开局时为 0。 */
	uint64 GetBattleId() const { return BattleId; }

	/** 获取开局时复制的规则集 ID。 */
	const FString& GetRuleSetId() const { return RuleSetId; }

	/** 获取开局时复制的内容版本。 */
	const FString& GetContentVersion() const { return ContentVersion; }

	/** 获取整局计数。本步保持创建时的 0，不因发牌而增加。 */
	int32 GetRoundCount() const { return RoundCount; }

	/** 只读共享牌区。 */
	const FHeroKillCardZoneManager& GetZones() const { return Zones; }

	/**
	 * 按座位查找玩家。
	 * 参数：Seat - 只接受 0 或 1。
	 * 返回值：找到返回指针，否则返回空。
	 */
	const FHeroKillPlayerState* FindPlayer(int32 Seat) const;

	/**
	 * 按座位取得可修改的玩家状态，用于改体力和持续状态。
	 * 参数：Seat - 只接受 0 或 1。
	 * 返回值：找到返回指针，否则返回空。不会返回另一座位的对象。
	 */
	FHeroKillPlayerState* FindPlayerMutable(int32 Seat);

	/** 当前行动座位。未开局时为 -1。 */
	int32 GetActiveSeat() const { return ActiveSeat; }

	/** 当前阶段。 */
	EHeroKillTurnPhase GetPhase() const { return Phase; }

	/**
	 * 沿六阶段顺序前进一步。摸牌阶段的进入会自动摸 drawPerTurn 张，且本阶段只摸这一次。
	 * 出牌阶段不能靠本函数离开，必须由当前行动方调用 TryEndPlay。
	 * 弃牌阶段未超限时直接进入结束；仍超限时拒绝且不改牌。
	 * 参数：OutError - 失败时的中文原因。
	 * 返回值：阶段已前进返回 true。
	 */
	bool TryAdvancePhase(FString& OutError);

	/**
	 * 当前行动方从手牌打出一张牌，进入结算区。
	 * 参数：
	 *   Seat - 声明的行动座位；
	 *   EntityCardId - 必须仍在该座位手牌中的实体牌；
	 *   OutError - 失败时的中文原因。失败时阶段、手牌和计数都不变。
	 * 返回值：移牌成功返回 true。
	 */
	bool TryPlayFromHand(int32 Seat, int32 EntityCardId, FString& OutError);

	/**
	 * 当前行动方主动结束出牌，进入弃牌阶段。
	 * 参数：
	 *   Seat - 声明的行动座位；
	 *   OutError - 座位或阶段不对时的中文原因。拒绝时不改任何状态。
	 * 返回值：已进入弃牌阶段返回 true。
	 */
	bool TryEndPlay(int32 Seat, FString& OutError);

	/**
	 * 在弃牌阶段弃掉指定手牌。张数必须正好等于超出上限的数量。
	 * 参数：
	 *   Seat - 当前行动座位；
	 *   EntityCardIds - 要弃置的实体牌；
	 *   OutError - 失败时的中文原因。失败时弃牌堆和阶段都不变。
	 * 返回值：弃牌成功并进入结束阶段返回 true。
	 */
	bool TryDiscardForTurn(int32 Seat, const TArray<int32>& EntityCardIds, FString& OutError);

	/** 只读随机流，用来核对取消意图时三路消费都没有增加。 */
	const FHeroKillBattleRng& GetRng() const { return Rng; }

	/** 当前轮末结局。None 表示还没终局。 */
	EHeroKillMatchOutcome GetMatchOutcome() const { return MatchOutcome; }

	/** 双方都完成过的轮数。一个座位结束回合不会使它增加。 */
	int32 GetCompletedRounds() const { return CompletedRounds; }

	/** 事件栈深度。 */
	int32 GetEventCount() const { return EventStack.Num(); }

	/** 已经派发的「造成/受到伤害后」次数。最终伤害为 0 或人已死亡时不加。 */
	int32 GetPostDamageDispatchCount() const { return PostDamageDispatchCount; }

	/** 死亡离场真正写入终局的次数。已经有结局时不再增加。 */
	int32 GetDeathOutcomeAssignmentCount() const { return DeathOutcomeAssignmentCount; }

	/** 是否仍在濒死求救。救回或死亡离场后为 false。 */
	bool IsDying() const { return bDyingActive; }

	/** 父事件收尾时跳过默认弃置的原因。牌还在结算区时为空。 */
	const TArray<FString>& GetSettlementSkipNotes() const { return SettlementSkipNotes; }

	/** 多目标流程里被跳过的目标及原因。 */
	const TArray<FString>& GetTrickSkipNotes() const { return TrickSkipNotes; }

	/** 最近一次判定的结局。0 成功，1 失败，2 无牌可翻。 */
	uint8 GetLastJudgmentStatus() const { return LastJudgmentStatus; }

	/** 最近一次无牌可翻的原因。生效或失效时为空。 */
	const FString& GetLastJudgmentReason() const { return LastJudgmentReason; }

	/** 只统计真正判定失败的次数。无牌可翻不加。 */
	int32 GetJudgmentFailureCount() const { return JudgmentFailureCount; }

	/** 本回合判定失效后是否跳过出牌阶段。 */
	bool ShouldSkipPlayThisTurn() const { return bSkipPlayThisTurn; }

	/**
	 * 读取栈中的事件帧。
	 * 参数：Index - 从栈底数起的下标。
	 * 返回值：越界时返回空。
	 */
	const FHeroKillEventFrame* GetEventFrame(int32 Index) const;

	/** 当前未完成的决策请求。没有时返回空。 */
	const FHeroKillDecisionRequest* GetOpenRequest() const;

	/**
	 * 在出牌阶段记下选牌和目标，但不移牌。
	 * 参数：Seat、CardEntityId、TargetSeat 见意图字段；OutError 为失败原因。
	 * 返回值：意图已记下返回 true。
	 */
	bool TrySetPlayIntent(int32 Seat, int32 CardEntityId, int32 TargetSeat, FString& OutError);

	/**
	 * 取消当前意图。
	 * 参数：Seat - 必须是意图所属座位；OutError - 失败原因。
	 * 返回值：意图已清除返回 true。不移牌、不扣次、不推进随机流。
	 */
	bool TryCancelPlayIntent(int32 Seat, FString& OutError);

	/**
	 * 正式提交意图：分配事件号后入栈，再把手牌移入结算区。
	 * 参数：Seat - 意图所属座位；OutError - 失败原因。失败时栈和牌都不变。
	 * 返回值：事件已入栈且牌已移动返回 true。
	 */
	bool TryCommitPlayIntent(int32 Seat, FString& OutError);

	/**
	 * 挂起栈顶事件并向指定座位发出决策请求。
	 * 参数：ResponderSeat - 响应座位；AllowedActions - 允许的动作；OutError - 失败原因。
	 * 返回值：请求已打开返回 true。
	 */
	bool TrySuspendForDecision(int32 ResponderSeat, const TArray<FString>& AllowedActions, FString& OutError);

	/**
	 * 提交对当前请求的响应。
	 * 参数：BattleId、RequestSeq、ResponderSeat 必须与未完成请求一致；ChosenAction 必须在允许列表里。
	 * 返回值：核验通过并关闭请求返回 true。重复、过期、错座位或旧对局号都返回 false，且不改栈。
	 */
	bool TrySubmitDecision(uint64 BattleId, uint64 RequestSeq, int32 ResponderSeat, const FString& ChosenAction, FString& OutError);

	/**
	 * 在栈顶压入子事件，并记住父帧当时的恢复游标。
	 * 参数：OutError - 没有父帧或已暂停时的原因。
	 * 返回值：子事件已入栈返回 true。
	 */
	bool TryPushChildEvent(FString& OutError);

	/**
	 * 弹出栈顶子事件，并把父帧游标恢复成压栈时保存的值。同一子事件不会被第二次恢复。
	 * 参数：OutError - 栈顶不是可弹出的子事件时的原因。
	 * 返回值：已弹出并恢复一次返回 true。
	 */
	bool TryPopChildEvent(FString& OutError);

	/**
	 * 改指定事件帧的恢复游标，供测试在子事件未出栈时把父游标改掉。
	 * 参数：EventId - 目标事件；Cursor - 新游标；OutError - 找不到事件时的原因。
	 * 返回值：已写入返回 true。
	 */
	bool TrySetResumeCursor(uint64 EventId, int32 Cursor, FString& OutError);

	/**
	 * 修改座位体力。实际变化会计入本轮进展。
	 * 参数：Seat、NewHp、OutError 与玩家体力接口相同。
	 * 返回值：写入成功返回 true。
	 */
	bool TrySetSeatHp(int32 Seat, int32 NewHp, FString& OutError);

	/**
	 * 给座位加一条持续状态。新增或叠层会计入本轮进展。
	 * 参数：bExpiresAtTurnEnd 为 true 时只活到该座位的结束阶段。
	 * 返回值：写入成功返回 true。
	 */
	bool TryAddSeatStatus(int32 Seat, const FString& StatusId, int32 StackCount, bool bExpiresAtTurnEnd, FString& OutError);

	/**
	 * 把本轮进展标记清掉，表示从现在起观察下一轮有没有实质变化。
	 * 参数：无。
	 * 返回值：无。
	 */
	void BeginRoundProgressWindow();

	/**
	 * 在一次操作里连续派发若干事件。超过预算时暂停并标成 BudgetExceeded，不改成平局。
	 * 参数：EventCount - 想派发的事件数；OutError - 超预算或已暂停时的原因。
	 * 返回值：全部派发成功返回 true。
	 */
	bool TryDispatchEvents(int32 EventCount, FString& OutError);

	/**
	 * 把若干牌从声明的来源挪到目标。不记入本轮进展，供终局夹具在开窗前摆牌。
	 * 参数：EntityCardIds、From、To 交给唯一移牌入口；OutError 为失败原因。
	 * 返回值：整批移牌成功返回 true。
	 */
	bool TryArrangeCards(
		const TArray<int32>& EntityCardIds,
		const FHeroKillCardLocation& From,
		const FHeroKillCardLocation& To,
		FString& OutError);

private:
	/** 手牌上限。未配置覆盖值时等于当前体力，并且不会低于 0。 */
	int32 ResolveHandLimit(const FHeroKillPlayerState& Player) const;

	/** 当前手牌超出上限的张数。未超出时为 0。 */
	int32 CountExcessHandCards(int32 Seat) const;

	/** 结束阶段：清本回合状态、回合计数归零、整局计数保留，然后交给另一座位的起始阶段。 */
	void FinishTurn();

	/** 座位和阶段都符合才返回 true。失败时写出原因，不改状态。 */
	bool EnsureActivePlay(int32 Seat, EHeroKillTurnPhase ExpectedPhase, const TCHAR* ActionName, FString& OutError) const;

	/** 事件栈已空时按死亡、双空无进展、满轮的顺序给出结局。预算异常保持原样。 */
	EHeroKillMatchOutcome EvaluateRoundEnd() const;

	friend class FHeroKillStrikePlay;
	friend class FHeroKillDamagePlay;
	friend class FHeroKillZoneEffects;
	friend class FHeroKillTrickPlay;
	friend class FHeroKillJudgment;
	friend class FHeroKillDelayedPlay;
	friend class FHeroKillEquipmentPlay;

	uint64 BattleId = 0ULL;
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
	bool bDrawConsumedThisTurn = false;
	bool bRoundProgress = false;
	int32 StrikeUsesThisTurn = 0;
	bool bStrikeActive = false;
	uint64 StrikeEventId = 0ULL;
	int32 StrikeAttackerSeat = -1;
	int32 StrikeDefenderSeat = -1;
	int32 StrikeCardId = 0;
	int32 StrikeBaseDamage = 1;
	int32 StrikeSourceModifier = 0;
	int32 StrikeTargetModifier = 0;
	TArray<FString> StrikeResponseCardIds;
	TArray<FString> StrikeRescueCardIds;
	bool bDyingActive = false;
	int32 DyingSeat = -1;
	int32 DyingAskSeat = -1;
	int32 DyingConsecutivePasses = 0;
	int32 PostDamageDispatchCount = 0;
	int32 DeathOutcomeAssignmentCount = 0;
	uint64 DyingEventId = 0ULL;
	bool bDamageRootOwned = false;
	uint64 DamageRootEventId = 0ULL;
	bool bTrickActive = false;
	bool bTrickWaitingDamage = false;
	uint64 TrickEventId = 0ULL;
	int32 TrickCardId = 0;
	int32 TrickCursor = 0;
	TArray<int32> TrickTargetSeats;
	TArray<int32> TrickEffectSeats;
	TArray<int32> TrickEffectAmounts;
	TArray<uint8> TrickEffectKinds;
	TArray<FString> TrickNullifyCardIds;
	TArray<FString> TrickSkipNotes;
	TArray<FString> SettlementSkipNotes;
	TArray<FHeroKillDelayedBinding> DelayedBindings;
	TArray<int32> SettledDelayedIds;
	bool bSkipPlayThisTurn = false;
	int32 SeatAttackRange[2] = { 1, 1 };
	int32 SeatOffensiveMod[2] = { 0, 0 };
	int32 SeatDefensiveMod[2] = { 0, 0 };
	uint8 LastJudgmentStatus = 0;
	int32 JudgmentFailureCount = 0;
	FString LastJudgmentReason;
	uint64 NextActionSeq = 1ULL;
	uint64 NextEventId = 1ULL;
	uint64 NextRequestSeq = 1ULL;
	FHeroKillPlayIntent PlayIntent;
	FHeroKillDecisionRequest OpenRequest;
	TArray<FHeroKillEventFrame> EventStack;
	FHeroKillDeckDefinition DeckCopy;
	FHeroKillCardZoneManager Zones;
	FHeroKillBattleRng Rng;
	TArray<FHeroKillPlayerState> Players;
};
