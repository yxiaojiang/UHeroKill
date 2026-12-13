// 版权与工程归属：HeroKill
// 职责：实现双座位对局的深拷贝开局和按座次发牌。
// 依赖：HeroKillBattle.h。发牌只调用已有的 DealOpeningHands。
// 生命周期边界：失败路径不替换当前对局。成功后牌表、英雄和玩家状态都落在本对象内部。

#include "Battle/HeroKillBattle.h"

namespace HeroKillBattleInternal
{
	/** 用英雄副本填一个座位。体力取定义里的初始值，回合计数保持 0。 */
	FHeroKillPlayerState MakePlayer(int32 Seat, const FHeroKillHeroDefinition& Hero)
	{
		FHeroKillPlayerState Player;
		Player.Seat = Seat;
		Player.Hero = Hero;
		Player.MaxHp = Hero.MaxHp;
		Player.CurrentHp = Hero.InitialHp;
		Player.bAlive = Player.CurrentHp > 0;
		Player.CompletedTurnCount = 0;
		return Player;
	}
}

bool FHeroKillBattle::TryStart(const FHeroKillBattleStartRequest& Request, FString& OutError)
{
	if (Request.BattleId == 0ULL)
	{
		OutError = TEXT("对局 ID 必须大于 0");
		return false;
	}
	if (Request.RuleSetId.IsEmpty() || Request.ContentVersion.IsEmpty())
	{
		OutError = TEXT("规则集 ID 和内容版本不得为空");
		return false;
	}
	if (Request.OpeningCardsPerSeat <= 0)
	{
		OutError = TEXT("开局每位发牌张数必须大于 0");
		return false;
	}

	FString HeroError;
	if (!Request.Seat0Hero.Validate(HeroError) || !Request.Seat1Hero.Validate(HeroError))
	{
		OutError = HeroError;
		return false;
	}

	// 先在临时对局里完成复制、展开和发牌。任一步失败都丢掉临时对象，不碰当前对局。
	FHeroKillBattle Candidate;
	Candidate.BattleId = Request.BattleId;
	Candidate.RuleSetId = Request.RuleSetId;
	Candidate.ContentVersion = Request.ContentVersion;
	if (Request.DrawPerTurn <= 0)
	{
		OutError = TEXT("每回合摸牌张数必须大于 0");
		return false;
	}
	if (Request.MaxRounds <= 0 || Request.EventStackBudget <= 0)
	{
		OutError = TEXT("最大轮数和事件预算都必须为正整数");
		return false;
	}
	if (Request.HandLimitOverride < -1)
	{
		OutError = TEXT("手牌上限覆盖只能是 -1（按体力）或非负整数");
		return false;
	}

	Candidate.RoundCount = 0;
	Candidate.DrawPerTurn = Request.DrawPerTurn;
	Candidate.MaxRounds = Request.MaxRounds;
	Candidate.EventStackBudget = Request.EventStackBudget;
	Candidate.HandLimitOverride = Request.HandLimitOverride;
	Candidate.ActiveSeat = 0;
	Candidate.Phase = EHeroKillTurnPhase::Start;
	Candidate.bDrawConsumedThisTurn = false;
	Candidate.NextActionSeq = 1ULL;
	Candidate.DeckCopy = Request.Deck;
	Candidate.Rng = FHeroKillBattleRng(Request.BattleSeed);
	Candidate.Players.Reset();
	Candidate.Players.Add(HeroKillBattleInternal::MakePlayer(0, Request.Seat0Hero));
	Candidate.Players.Add(HeroKillBattleInternal::MakePlayer(1, Request.Seat1Hero));

	if (!Candidate.Zones.InitializeFromDeck(Candidate.DeckCopy, 2, OutError))
	{
		return false;
	}

	const FHeroKillOpeningDealResult Deal = Candidate.Zones.DealOpeningHands(Request.OpeningCardsPerSeat, Candidate.BattleId);
	if (!Deal.bSuccess)
	{
		OutError = Deal.ErrorReason;
		return false;
	}

	*this = MoveTemp(Candidate);
	OutError.Reset();
	return true;
}

const FHeroKillPlayerState* FHeroKillBattle::FindPlayer(int32 Seat) const
{
	if (Seat < 0 || Seat >= Players.Num())
	{
		return nullptr;
	}
	return &Players[Seat];
}

FHeroKillPlayerState* FHeroKillBattle::FindPlayerMutable(int32 Seat)
{
	if (Seat < 0 || Seat >= Players.Num())
	{
		return nullptr;
	}
	return &Players[Seat];
}
