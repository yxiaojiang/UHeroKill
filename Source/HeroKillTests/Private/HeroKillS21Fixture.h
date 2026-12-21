// 版权与工程归属：HeroKill
// 职责：为第 21 步的技能测试提供固定牌序、双座位开局和正式响应入口。
// 依赖：对局与牌面定义。仅供编辑器自动化用例使用，各用例独立持有对局。

#pragma once

#include "Battle/HeroKillBattle.h"
#include "Cards/HeroKillCardAttributes.h"

namespace HeroKillS21TestInternal
{
	inline FHeroKillCardDefinition MakeCardDef(
		const TCHAR* CardId,
		EHeroKillCardCategory Category,
		const TCHAR* SubCategory,
		const TCHAR* Timing,
		const TCHAR* HandlerId,
		const TCHAR* ParamKey = nullptr,
		int32 ParamVal = 0,
		int32 LimitPerTurn = 0,
		const TArray<FString>& ResponseCardIds = {})
	{
		FHeroKillCardDefinition Def;
		Def.CardId = CardId;
		Def.Name = CardId;
		Def.Category = Category;
		Def.SubCategory = SubCategory;
		Def.Timing = Timing;
		Def.MinTargets = (HandlerId == FString(TEXT("EFF_DEAL_DAMAGE"))) ? 1 : 0;
		Def.MaxTargets = 1;
		Def.LimitPerTurn = LimitPerTurn;
		Def.ResponseCardIds = ResponseCardIds;
		Def.bEnabled = true;
		FHeroKillEffectSpec Spec;
		Spec.HandlerId = HandlerId;
		if (ParamKey != nullptr)
		{
			Spec.Params.Add(ParamKey, FHeroKillEffectParamValue::MakeInt(ParamVal));
		}
		Def.Effects.Add(Spec);
		return Def;
	}

	inline FHeroKillBattleStartRequest MakeBaseRequest(
		uint64 BattleId,
		uint64 Seed,
		const TArray<FString>& Seat0Skills,
		const TArray<FString>& Seat1Skills,
		const TMap<FString, FHeroKillSkillDefinition>& SkillsById,
		int32 EventBudget = 256)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = BattleId;
		Req.RuleSetId = TEXT("RULE_S21");
		Req.ContentVersion = TEXT("0.1.0-s21");
		Req.BattleSeed = Seed;
		Req.OpeningCardsPerSeat = 4;
		Req.DrawPerTurn = 2;
		Req.EventStackBudget = EventBudget;
		Req.SkillsById = SkillsById;

		Req.CardsById.Add(TEXT("CARD_STRIKE"), MakeCardDef(
			TEXT("CARD_STRIKE"), EHeroKillCardCategory::Basic, TEXT("Strike"), TEXT("PlayPhase"),
			TEXT("EFF_DEAL_DAMAGE"), TEXT("Damage"), 1, 1, { TEXT("CARD_DODGE") }));
		Req.CardsById.Add(TEXT("CARD_DODGE"), MakeCardDef(
			TEXT("CARD_DODGE"), EHeroKillCardCategory::Basic, TEXT("Dodge"), TEXT("Response"),
			TEXT("EFF_NEGATE_ATTACK")));
		Req.CardsById.Add(TEXT("CARD_PEACH"), MakeCardDef(
			TEXT("CARD_PEACH"), EHeroKillCardCategory::Basic, TEXT("Peach"), TEXT("PlayPhaseOrDying"),
			TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1));
		Req.CardsById.Add(TEXT("CARD_DRAW"), MakeCardDef(
			TEXT("CARD_DRAW"), EHeroKillCardCategory::Trick, TEXT("Instant"), TEXT("PlayPhase"),
			TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		Req.CardsById.Add(TEXT("CARD_HORSE_DEF"), MakeCardDef(
			TEXT("CARD_HORSE_DEF"), EHeroKillCardCategory::Equipment, TEXT("DefensiveMount"), TEXT("PlayPhase"),
			TEXT("EFF_STAT_DISTANCE_OFFSET"), TEXT("DistanceDelta"), 1));
		Req.CardsById.Add(TEXT("CARD_WEAPON"), MakeCardDef(
			TEXT("CARD_WEAPON"), EHeroKillCardCategory::Equipment, TEXT("Weapon"), TEXT("PlayPhase"),
			TEXT("EFF_STAT_ATTACK_RANGE"), TEXT("AttackRange"), 2));

		Req.Deck.DeckId = TEXT("DECK_S21");
		Req.Deck.Name = TEXT("演武 S21 牌表");
		Req.Deck.Version = TEXT("0.21.0-test");
		Req.Deck.bShuffle = false;
		Req.Deck.bAllowDiscardRecycle = true;
		Req.Deck.ExpectedTotalCount = 24;
		auto AddCard = [&Req](const TCHAR* CardId, EHeroKillCardSuit Suit, int32 Rank, int32 Copies = 1)
		{
			FHeroKillDeckEntry E;
			E.CardId = CardId;
			E.Suit = Suit;
			FHeroKillCardRank::TryCreatePhysical(Rank, E.Rank);
			E.Count = Copies;
			Req.Deck.Entries.Add(E);
		};
		// 开局 8 张（按座次发牌）+ 牌堆顶 2 张（座位 0 摸牌阶段必摸到梅花武器与方块桃），确保座位 0 含红桃杀、方块桃、黑桃杀、梅花武器。
		AddCard(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 7);
		AddCard(TEXT("CARD_HORSE_DEF"), EHeroKillCardSuit::Heart, 9);
		AddCard(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 8);
		AddCard(TEXT("CARD_PEACH"), EHeroKillCardSuit::Spade, 2);
		AddCard(TEXT("CARD_PEACH"), EHeroKillCardSuit::Diamond, 5);
		AddCard(TEXT("CARD_PEACH"), EHeroKillCardSuit::Diamond, 3);
		AddCard(TEXT("CARD_WEAPON"), EHeroKillCardSuit::Club, 6);
		AddCard(TEXT("CARD_PEACH"), EHeroKillCardSuit::Club, 4);
		// 牌堆余牌（前 2 张由座位 0 摸牌阶段摸起）
		AddCard(TEXT("CARD_WEAPON"), EHeroKillCardSuit::Club, 10, 2);
		AddCard(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10, 4);
		AddCard(TEXT("CARD_DRAW"), EHeroKillCardSuit::Diamond, 11, 4);
		AddCard(TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 12, 4);
		AddCard(TEXT("CARD_PEACH"), EHeroKillCardSuit::Club, 13, 2);

		Req.Seat0Hero.HeroId = TEXT("HERO_S21_0");
		Req.Seat0Hero.Name = TEXT("演武甲");
		Req.Seat0Hero.Faction = TEXT("Demo");
		Req.Seat0Hero.InitialHp = 4;
		Req.Seat0Hero.MaxHp = 4;
		Req.Seat0Hero.InnateSkillIds = Seat0Skills;

		Req.Seat1Hero.HeroId = TEXT("HERO_S21_1");
		Req.Seat1Hero.Name = TEXT("演武乙");
		Req.Seat1Hero.Faction = TEXT("Demo");
		Req.Seat1Hero.InitialHp = 4;
		Req.Seat1Hero.MaxHp = 4;
		Req.Seat1Hero.InnateSkillIds = Seat1Skills;
		return Req;
	}

	inline bool AdvanceToPlay(FHeroKillBattle& Battle, FString& OutError)
	{
		return Battle.TryAdvancePhase(OutError)
			&& Battle.TryAdvancePhase(OutError)
			&& Battle.TryAdvancePhase(OutError);
	}

	inline uint64 FindInstId(const FHeroKillBattle& Battle, int32 Seat, const FString& DefId)
	{
		for (const FHeroKillSkillInstance& Inst : Battle.GetSkillRegistry().GetAllInstances())
		{
			if (Inst.OwnerSeat == Seat && Inst.DefId == DefId)
			{
				return Inst.StableInstanceId;
			}
		}
		return 0ULL;
	}

	inline bool SubmitSimpleResponse(FHeroKillBattle& Battle, const TCHAR* Action, FString& OutError, int32 EntityCardId = 0)
	{
		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		if (Open == nullptr)
		{
			OutError = TEXT("没有挂起请求");
			return false;
		}
		FHeroKillResponse Resp;
		Resp.BattleId = Battle.GetBattleId();
		Resp.RequestSeq = Open->RequestSeq;
		Resp.ResponderSeat = Open->ResponderSeat;
		Resp.Kind = Open->Kind;
		if (Open->Kind == EHeroKillRequestKind::SkillOrderChoice && FString(Action) == TEXT("Activate"))
		{
			Resp.ChosenAction = TEXT("SubmitOrder");
			Resp.OrderedSkillInstanceIds = Open->PendingSkillInstanceIds;
			if (!Battle.TrySubmitResponse(Resp, OutError))
			{
				return false;
			}
			Open = Battle.GetOpenRequest();
			if (Open == nullptr)
			{
				OutError = TEXT("自选顺序后没有后续确认请求");
				return false;
			}
			Resp = FHeroKillResponse();
			Resp.BattleId = Battle.GetBattleId();
			Resp.RequestSeq = Open->RequestSeq;
			Resp.ResponderSeat = Open->ResponderSeat;
			Resp.Kind = Open->Kind;
		}
		Resp.ChosenAction = Action;
		Resp.EntityCardId = EntityCardId;
		return Battle.TrySubmitResponse(Resp, OutError);
	}
}
