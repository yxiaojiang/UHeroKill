// 版权与工程归属：HeroKill
// 职责：固化 Step 28B 第 6 轮三个反例：原生无懈触发响应者妙计、仿用经过原锦囊抵消窗口、主动转化结清后写入有效牌名记录。
// 依赖：HeroKillCore 与 UE AutomationTest。
// 生命周期边界：纯内存隔离夹具，禁止正式英雄 ID。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Misc/AutomationTest.h"

namespace HeroKillS28BR6Internal
{
	FHeroKillHeroDefinition MakeHero(const FString& Id)
	{
		FHeroKillHeroDefinition Hero;
		Hero.HeroId = Id;
		Hero.Name = Id;
		Hero.Gender = EHeroKillGender::Male;
		Hero.MaxHp = 4;
		Hero.InitialHp = 4;
		Hero.MainSealSlotCount = 2;
		Hero.SupportSealSlotCount = 2;
		Hero.bEnabled = true;
		return Hero;
	}

	FHeroKillCardDefinition MakeCard(const FString& Id, EHeroKillCardCategory Cat, const TCHAR* Handler, const TCHAR* Key = nullptr, int32 Val = 0)
	{
		FHeroKillCardDefinition Def;
		Def.CardId = Id;
		Def.Name = Id;
		Def.Category = Cat;
		Def.Timing = TEXT("PlayPhaseOrDying");
		Def.MinTargets = 1;
		Def.MaxTargets = 1;
		Def.LimitPerTurn = 0;
		Def.bEnabled = true;
		FHeroKillEffectSpec Spec;
		Spec.HandlerId = Handler;
		if (Key) Spec.Params.Add(Key, FHeroKillEffectParamValue::MakeInt(Val));
		Def.Effects.Add(Spec);
		return Def;
	}

	FHeroKillSkillDefinition MakeSkill(const FString& Id, EHeroKillSkillTriggerMode Mode, const TCHAR* Handler)
	{
		FHeroKillSkillDefinition Def;
		Def.SkillId = Id;
		Def.Name = Id;
		Def.TriggerMode = Mode;
		Def.SourceCategory = EHeroKillSkillDefSource::Innate;
		Def.TargetRule = TEXT("Self");
		Def.bEnabled = true;
		FHeroKillEffectSpec Spec;
		Spec.HandlerId = Handler;
		Def.Effects.Add(Spec);
		Def.EffectHandlerIds.Add(Handler);
		return Def;
	}

	FHeroKillBattleStartRequest MakeReq(uint64 Id, int32 DrawCount, bool bNullifyWindow, bool bGiveResponderMiaoji)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = Id;
		Req.RuleSetId = TEXT("R1");
		Req.ContentVersion = TEXT("0.2.0");
		Req.BattleSeed = 28026ULL;
		Req.OpeningCardsPerSeat = 3;
		Req.DrawPerTurn = 2;
		Req.HandLimitOverride = 20;
		Req.LoadoutMode = EHeroKillLoadoutMode::Official;

		FHeroKillCardDefinition Strike = MakeCard(TEXT("CARD_STRIKE"), EHeroKillCardCategory::Basic, TEXT("EFF_DEAL_DAMAGE"), TEXT("Damage"), 1);
		Strike.ResponseCardIds = { TEXT("CARD_DODGE") };
		Req.CardsById.Add(Strike.CardId, Strike);
		Req.CardsById.Add(TEXT("CARD_DODGE"), MakeCard(TEXT("CARD_DODGE"), EHeroKillCardCategory::Basic, TEXT("EFF_NONE")));
		FHeroKillCardDefinition Draw = MakeCard(TEXT("CARD_DRAW"), EHeroKillCardCategory::Trick, TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), DrawCount);
		Draw.SubCategory = TEXT("Instant");
		Draw.MinTargets = 0;
		if (bNullifyWindow)
		{
			Draw.ResponseCardIds = { TEXT("CARD_NULLIFY") };
		}
		Req.CardsById.Add(Draw.CardId, Draw);
		Req.CardsById.Add(TEXT("CARD_PEACH"), MakeCard(TEXT("CARD_PEACH"), EHeroKillCardCategory::Basic, TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1));
		Req.CardsById.Add(TEXT("CARD_NULLIFY"), MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE")));

		Req.SkillsById.Add(TEXT("SKILL_R6_MIAOJI"), MakeSkill(TEXT("SKILL_R6_MIAOJI"), EHeroKillSkillTriggerMode::Passive, TEXT("EFF_MIAOJI_NATIVE")));
		FHeroKillSkillDefinition Imitate = MakeSkill(TEXT("SKILL_R6_IMITATE"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_JIANXIONG_IMITATE"));
		Imitate.Cost.CardCount = 1;
		Imitate.LimitPerTurn = 1;
		Req.SkillsById.Add(Imitate.SkillId, Imitate);
		FHeroKillSkillDefinition DrawConv = MakeSkill(TEXT("SKILL_R6_DRAWCONV"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_VIRTUAL_CARD_CONVERT"));
		DrawConv.Cost.CardCount = 1;
		DrawConv.Effects[0].Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DRAW")));
		Req.SkillsById.Add(DrawConv.SkillId, DrawConv);

		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_R6");
		Deck.Name = TEXT("S28B 第6轮夹具牌表");
		Deck.Version = TEXT("1.0");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = true;
		auto Add = [&](const TCHAR* CardId, int32 Count)
		{
			FHeroKillDeckEntry E;
			E.CardId = CardId;
			E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(5, E.Rank);
			E.Count = Count;
			Deck.Entries.Add(E);
			Deck.ExpectedTotalCount += Count;
		};
		Add(TEXT("CARD_STRIKE"), 16);
		Add(TEXT("CARD_DODGE"), 8);
		Add(TEXT("CARD_DRAW"), 16);
		Add(TEXT("CARD_PEACH"), 12);
		Add(TEXT("CARD_NULLIFY"), 8);
		Req.Deck = Deck;

		for (int32 Seat = 0; Seat < 3; ++Seat)
		{
			FHeroKillBattleSeatConfig S;
			S.Hero = MakeHero(FString::Printf(TEXT("H_R6_%d"), Seat));
			S.Faction = (Seat == 2) ? EHeroKillBattleFaction::Enemy : EHeroKillBattleFaction::Ally;
			S.bIsHuman = Seat == 0;
			if (Seat == 0)
			{
				S.Hero.InnateSkillIds = { TEXT("SKILL_R6_MIAOJI"), TEXT("SKILL_R6_IMITATE"), TEXT("SKILL_R6_DRAWCONV") };
			}
			else if (bGiveResponderMiaoji && Seat == 2)
			{
				S.Hero.InnateSkillIds = { TEXT("SKILL_R6_MIAOJI") };
			}
			Req.Seats.Add(S);
		}
		return Req;
	}

	bool EnterPlay(FHeroKillBattle& Battle, FString& Err)
	{
		return Battle.TryAdvancePhase(Err) && Battle.TryAdvancePhase(Err) && Battle.TryAdvancePhase(Err);
	}

	int32 FindIn(const FHeroKillBattle& Battle, const TArray<int32>& Zone, const FString& CardId)
	{
		for (const int32 Id : Zone)
		{
			const FHeroKillEntityCard* C = Battle.GetZones().FindEntityCard(Id);
			if (C != nullptr && C->CardId == CardId) return Id;
		}
		return 0;
	}

	bool MoveToHand(FHeroKillBattle& Battle, const FString& CardId, int32 Seat, int32& OutId, FString& Err)
	{
		OutId = FindIn(Battle, Battle.GetZones().GetDrawPile(), CardId);
		FHeroKillCardLocation From = FHeroKillCardLocation::MakeDrawPile();
		if (OutId <= 0)
		{
			for (int32 Other = 0; Other < Battle.GetSeatCount(); ++Other)
			{
				OutId = FindIn(Battle, Battle.GetZones().GetHandCards(Other), CardId);
				if (OutId > 0) { From = FHeroKillCardLocation::MakeHand(Other); break; }
			}
		}
		return OutId > 0 && FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { OutId }, From, FHeroKillCardLocation::MakeHand(Seat), Err);
	}

	uint64 FindInst(const FHeroKillBattle& Battle, int32 Seat, const FString& SkillId)
	{
		for (const FHeroKillSkillInstance& Inst : Battle.GetSkillRegistry().GetAllInstances())
		{
			if (Inst.OwnerSeat == Seat && Inst.DefId == SkillId) return Inst.StableInstanceId;
		}
		return 0ULL;
	}

	bool SubmitNullify(FHeroKillBattle& Battle, const TCHAR* Action, int32 CardId, FString& Err)
	{
		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		if (Open == nullptr || Open->Kind != EHeroKillRequestKind::TrickNullify)
		{
			Err = TEXT("未处于 TrickNullify 挂起窗口");
			return false;
		}
		FHeroKillResponse R;
		R.BattleId = Open->BattleId;
		R.RequestSeq = Open->RequestSeq;
		R.ResponderSeat = Open->ResponderSeat;
		R.Kind = Open->Kind;
		R.ChosenAction = Action;
		R.EntityCardId = CardId;
		return Battle.TrySubmitResponse(R, Err);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28BR6UnifiedTrickSettlementTest,
	"HeroKill.S28B.ReviewR6.UnifiedTrickSettlementAndRecord",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS28BR6UnifiedTrickSettlementTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BR6Internal;
	FString Err;
	FString Conserved;

	// 反例 1：回合外原生无懈触发响应者妙计恰好一次，且不覆盖行动方主动出牌记录。
	{
		FHeroKillBattle Battle;
		if (!TestTrue(TEXT("反例1开局"), Battle.TryStart(MakeReq(28801ULL, 1, true, true), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例1进入出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
		int32 DrawCard = 0;
		TestTrue(TEXT("反例1摸牌锦囊入手"), MoveToHand(Battle, TEXT("CARD_DRAW"), 0, DrawCard, Err));
		TestTrue(TEXT("反例1打出可抵消锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, DrawCard, {}, Err));
		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("反例1挂起抵消窗口"), Open)) return false;
		TestEqual(TEXT("反例1窗口类型"), Open->Kind, EHeroKillRequestKind::TrickNullify);
		const int32 Responder = Open->ResponderSeat;
		TestEqual(TEXT("反例1非行动席响应"), Responder, 2);
		TestEqual(TEXT("反例1仍处0号回合"), Battle.GetActiveSeat(), 0);
		TestTrue(TEXT("反例1行动方先触发妙计"), Battle.GetS28BState().bLastMiaojiTriggered);
		TestEqual(TEXT("反例1行动方妙计归属"), Battle.GetS28BState().LastMiaojiSeat, 0);

		int32 NullifyCard = 0;
		TestTrue(TEXT("反例1无懈入手"), MoveToHand(Battle, TEXT("CARD_NULLIFY"), Responder, NullifyCard, Err));
		const int32 ResponderHandBefore = Battle.GetZones().GetHandCards(Responder).Num();
		TestEqual(TEXT("反例1响应前4张"), ResponderHandBefore, 4);
		TestTrue(TEXT("反例1提交原生无懈"), SubmitNullify(Battle, TEXT("Nullify"), NullifyCard, Err));
		TestNull(TEXT("反例1无懈后窗口关闭"), Battle.GetOpenRequest());
		TestEqual(TEXT("反例1响应者支付1并妙计补1仍为4张"), Battle.GetZones().GetHandCards(Responder).Num(), 4);
		TestTrue(TEXT("反例1响应者妙计触发"), Battle.GetS28BState().bLastMiaojiTriggered);
		TestEqual(TEXT("反例1响应者妙计归属"), Battle.GetS28BState().LastMiaojiSeat, Responder);
		TestEqual(TEXT("反例1响应者妙计恰好1次"), Battle.GetS28BState().LastMiaojiDrawCount, 1);
		TestTrue(TEXT("反例1无懈入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(NullifyCard));
		TestTrue(TEXT("反例1原锦囊入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(DrawCard));
		TestEqual(TEXT("反例1主动记录不被无懈覆盖_牌名"), Battle.GetS28BState().LastActivePlayCardId, FString(TEXT("CARD_DRAW")));
		TestEqual(TEXT("反例1主动记录不被无懈覆盖_座位"), Battle.GetS28BState().LastActivePlaySeat, 0);
		TestFalse(TEXT("反例1主动记录非装备"), Battle.GetS28BState().bLastActivePlayWasEquipment);
		TestTrue(TEXT("反例1守恒"), Battle.GetZones().VerifyConservation(Conserved));
	}

	// 反例 2A：仿用可抵消锦囊时进入抵消窗口，放行后分别结算妙计(+1)与本体(DrawCount=2)，独立新事件与底牌，限次1。
	{
		FHeroKillBattle Battle;
		if (!TestTrue(TEXT("反例2A开局"), Battle.TryStart(MakeReq(28802ULL, 2, true, false), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例2A进入出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
		int32 DrawCard = 0;
		TestTrue(TEXT("反例2A原锦囊入手"), MoveToHand(Battle, TEXT("CARD_DRAW"), 0, DrawCard, Err));
		TestTrue(TEXT("反例2A打出原锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, DrawCard, {}, Err));
		const FHeroKillDecisionRequest* OrigOpen = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("反例2A原锦囊挂起"), OrigOpen)) return false;
		const uint64 OrigEventId = OrigOpen->SourceEventId;
		const int32 Responder = OrigOpen->ResponderSeat;
		int32 Nullify1 = 0;
		TestTrue(TEXT("反例2A首张无懈入手"), MoveToHand(Battle, TEXT("CARD_NULLIFY"), Responder, Nullify1, Err));
		TestTrue(TEXT("反例2A抵消原锦囊"), SubmitNullify(Battle, TEXT("Nullify"), Nullify1, Err));

		int32 PeachCard = 0;
		TestTrue(TEXT("反例2A仿用底牌入手"), MoveToHand(Battle, TEXT("CARD_PEACH"), 0, PeachCard, Err));
		const int32 HandBeforeImitate = Battle.GetZones().GetHandCards(0).Num();
		const uint64 ImitateInst = FindInst(Battle, 0, TEXT("SKILL_R6_IMITATE"));
		TestTrue(TEXT("反例2A设仿用意图"), Battle.TrySetActiveSkillIntent(0, ImitateInst, { PeachCard }, 0, Err));
		TestTrue(TEXT("反例2A提交仿用"), Battle.TryCommitActiveSkillIntent(0, Err));

		const FHeroKillDecisionRequest* ImitateOpen = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("反例2A仿用必须打开抵消窗口"), ImitateOpen)) return false;
		TestEqual(TEXT("反例2A窗口为TrickNullify"), ImitateOpen->Kind, EHeroKillRequestKind::TrickNullify);
		TestNotEqual(TEXT("反例2A形成独立新事件"), ImitateOpen->SourceEventId, OrigEventId);
		const FHeroKillEntityCard* BaseInSettle = Battle.GetZones().FindEntityCard(PeachCard);
		TestTrue(TEXT("反例2A新底牌锁入新事件结算区"),
			BaseInSettle != nullptr && BaseInSettle->Location == FHeroKillCardLocation::MakeSettlement(ImitateOpen->SourceEventId));
		TestEqual(TEXT("反例2A来源为仿用"), Battle.GetS28BState().LastUsageMode, EHeroKillUsageMode::Imitate);
		TestTrue(TEXT("反例2A询问前妙计已触发"), Battle.GetS28BState().bLastMiaojiTriggered);
		TestEqual(TEXT("反例2A询问前仅获妙计1张不含本体"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeImitate);

		TestTrue(TEXT("反例2A放行仿用锦囊"), SubmitNullify(Battle, TEXT("Resolve"), 0, Err));
		TestNull(TEXT("反例2A放行后窗口关闭"), Battle.GetOpenRequest());
		TestEqual(TEXT("反例2A放行后获得本体2张"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeImitate + 2);
		TestTrue(TEXT("反例2A底牌结清入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(PeachCard));

		int32 SecondPeach = 0;
		TestTrue(TEXT("反例2A二次仿用测试牌"), MoveToHand(Battle, TEXT("CARD_PEACH"), 0, SecondPeach, Err));
		TestFalse(TEXT("反例2A每回合限1次禁再仿"),
			Battle.TrySetActiveSkillIntent(0, ImitateInst, { SecondPeach }, 0, Err)
			&& Battle.TryCommitActiveSkillIntent(0, Err));
		TestTrue(TEXT("反例2A守恒"), Battle.GetZones().VerifyConservation(Conserved));
	}

	// 反例 2B：仿用可抵消锦囊被无懈抵消后，妙计保留、本体不生效、底牌不退费、次数不退还。
	{
		FHeroKillBattle Battle;
		if (!TestTrue(TEXT("反例2B开局"), Battle.TryStart(MakeReq(28803ULL, 2, true, false), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例2B进入出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
		int32 DrawCard = 0;
		TestTrue(TEXT("反例2B原锦囊入手"), MoveToHand(Battle, TEXT("CARD_DRAW"), 0, DrawCard, Err));
		TestTrue(TEXT("反例2B打出原锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, DrawCard, {}, Err));
		const int32 Responder = Battle.GetOpenRequest() ? Battle.GetOpenRequest()->ResponderSeat : -1;
		int32 Nullify1 = 0;
		TestTrue(TEXT("反例2B首张无懈入手"), MoveToHand(Battle, TEXT("CARD_NULLIFY"), Responder, Nullify1, Err));
		TestTrue(TEXT("反例2B抵消原锦囊"), SubmitNullify(Battle, TEXT("Nullify"), Nullify1, Err));

		int32 PeachCard = 0;
		TestTrue(TEXT("反例2B仿用底牌入手"), MoveToHand(Battle, TEXT("CARD_PEACH"), 0, PeachCard, Err));
		const int32 HandBeforeImitate = Battle.GetZones().GetHandCards(0).Num();
		const uint64 ImitateInst = FindInst(Battle, 0, TEXT("SKILL_R6_IMITATE"));
		TestTrue(TEXT("反例2B设仿用意图"), Battle.TrySetActiveSkillIntent(0, ImitateInst, { PeachCard }, 0, Err));
		TestTrue(TEXT("反例2B提交仿用"), Battle.TryCommitActiveSkillIntent(0, Err));
		if (!TestNotNull(TEXT("反例2B仿用挂起抵消窗口"), Battle.GetOpenRequest())) return false;

		int32 Nullify2 = 0;
		TestTrue(TEXT("反例2B次张无懈入手"), MoveToHand(Battle, TEXT("CARD_NULLIFY"), Responder, Nullify2, Err));
		TestTrue(TEXT("反例2B抵消仿用锦囊"), SubmitNullify(Battle, TEXT("Nullify"), Nullify2, Err));
		TestNull(TEXT("反例2B抵消后窗口关闭"), Battle.GetOpenRequest());
		TestEqual(TEXT("反例2B抵消后仅保留妙计1张无本体摸牌"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeImitate);
		TestTrue(TEXT("反例2B仿用底牌入弃牌堆不退费"), Battle.GetZones().GetDiscardPile().Contains(PeachCard));
		TestFalse(TEXT("反例2B仿用底牌不在手牌"), Battle.GetZones().GetHandCards(0).Contains(PeachCard));

		int32 RetryPeach = 0;
		TestTrue(TEXT("反例2B重投测试牌"), MoveToHand(Battle, TEXT("CARD_PEACH"), 0, RetryPeach, Err));
		TestFalse(TEXT("反例2B抵消后次数不退还"),
			Battle.TrySetActiveSkillIntent(0, ImitateInst, { RetryPeach }, 0, Err)
			&& Battle.TryCommitActiveSkillIntent(0, Err));
		TestTrue(TEXT("反例2B被拒牌仍在手"), Battle.GetZones().GetHandCards(0).Contains(RetryPeach));
		TestTrue(TEXT("反例2B守恒"), Battle.GetZones().VerifyConservation(Conserved));
	}

	// 反例 3A：直结主动转化结清后写入有效牌名记录；转化时不触发妙计，后续合法仿用触发一次。
	{
		FHeroKillBattle Battle;
		if (!TestTrue(TEXT("反例3A开局"), Battle.TryStart(MakeReq(28804ULL, 2, false, false), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例3A进入出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
		int32 StrikeBase = 0;
		TestTrue(TEXT("反例3A转化底牌入手"), MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, StrikeBase, Err));
		const int32 HandBeforeConv = Battle.GetZones().GetHandCards(0).Num();
		const uint64 ConvInst = FindInst(Battle, 0, TEXT("SKILL_R6_DRAWCONV"));
		TestTrue(TEXT("反例3A设转化意图"), Battle.TrySetActiveSkillIntent(0, ConvInst, { StrikeBase }, 0, Err));
		TestTrue(TEXT("反例3A提交转化"), Battle.TryCommitActiveSkillIntent(0, Err));
		TestEqual(TEXT("反例3A转化来源"), Battle.GetS28BState().LastUsageMode, EHeroKillUsageMode::Convert);
		TestFalse(TEXT("反例3A转化不触发妙计"), Battle.GetS28BState().bLastMiaojiTriggered);
		TestEqual(TEXT("反例3A转化仅获本体2张无妙计"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeConv - 1 + 2);
		TestEqual(TEXT("反例3A写入有效牌名CARD_DRAW"), Battle.GetS28BState().LastActivePlayCardId, FString(TEXT("CARD_DRAW")));
		TestEqual(TEXT("反例3A记录归属0号"), Battle.GetS28BState().LastActivePlaySeat, 0);

		int32 ImitateBase = 0;
		TestTrue(TEXT("反例3A仿用底牌入手"), MoveToHand(Battle, TEXT("CARD_PEACH"), 0, ImitateBase, Err));
		const int32 HandBeforeImitate = Battle.GetZones().GetHandCards(0).Num();
		const uint64 ImitateInst = FindInst(Battle, 0, TEXT("SKILL_R6_IMITATE"));
		TestTrue(TEXT("反例3A设仿用意图"), Battle.TrySetActiveSkillIntent(0, ImitateInst, { ImitateBase }, 0, Err));
		TestTrue(TEXT("反例3A仿用转化结清的锦囊"), Battle.TryCommitActiveSkillIntent(0, Err));
		TestEqual(TEXT("反例3A仿用来源"), Battle.GetS28BState().LastUsageMode, EHeroKillUsageMode::Imitate);
		TestTrue(TEXT("反例3A仿用触发妙计"), Battle.GetS28BState().bLastMiaojiTriggered);
		TestEqual(TEXT("反例3A仿用妙计归属0号"), Battle.GetS28BState().LastMiaojiSeat, 0);
		TestEqual(TEXT("反例3A仿用妙计恰好1次"), Battle.GetS28BState().LastMiaojiDrawCount, 1);
		TestEqual(TEXT("反例3A仿用付1摸妙计1加本体2"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeImitate - 1 + 1 + 2);
		TestTrue(TEXT("反例3A守恒"), Battle.GetZones().VerifyConservation(Conserved));
	}

	// 反例 3B：可抵消主动转化挂起结清（即使被无懈）同样写入有效牌名记录，后续仿用正常走抵消窗口并触发妙计一次。
	{
		FHeroKillBattle Battle;
		if (!TestTrue(TEXT("反例3B开局"), Battle.TryStart(MakeReq(28805ULL, 2, true, false), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例3B进入出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
		int32 StrikeBase = 0;
		TestTrue(TEXT("反例3B转化底牌入手"), MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, StrikeBase, Err));
		const uint64 ConvInst = FindInst(Battle, 0, TEXT("SKILL_R6_DRAWCONV"));
		TestTrue(TEXT("反例3B设转化意图"), Battle.TrySetActiveSkillIntent(0, ConvInst, { StrikeBase }, 0, Err));
		TestTrue(TEXT("反例3B提交转化"), Battle.TryCommitActiveSkillIntent(0, Err));
		if (!TestNotNull(TEXT("反例3B转化挂起抵消窗口"), Battle.GetOpenRequest())) return false;
		TestFalse(TEXT("反例3B转化不触发妙计"), Battle.GetS28BState().bLastMiaojiTriggered);

		const int32 Responder = Battle.GetOpenRequest()->ResponderSeat;
		int32 NullifyCard = 0;
		TestTrue(TEXT("反例3B无懈入手"), MoveToHand(Battle, TEXT("CARD_NULLIFY"), Responder, NullifyCard, Err));
		TestTrue(TEXT("反例3B抵消转化锦囊"), SubmitNullify(Battle, TEXT("Nullify"), NullifyCard, Err));
		TestEqual(TEXT("反例3B挂起转化结清写入CARD_DRAW"), Battle.GetS28BState().LastActivePlayCardId, FString(TEXT("CARD_DRAW")));
		TestEqual(TEXT("反例3B记录归属0号"), Battle.GetS28BState().LastActivePlaySeat, 0);

		int32 ImitateBase = 0;
		TestTrue(TEXT("反例3B仿用底牌入手"), MoveToHand(Battle, TEXT("CARD_PEACH"), 0, ImitateBase, Err));
		const int32 HandBeforeImitate = Battle.GetZones().GetHandCards(0).Num();
		const uint64 ImitateInst = FindInst(Battle, 0, TEXT("SKILL_R6_IMITATE"));
		TestTrue(TEXT("反例3B设仿用意图"), Battle.TrySetActiveSkillIntent(0, ImitateInst, { ImitateBase }, 0, Err));
		TestTrue(TEXT("反例3B提交仿用"), Battle.TryCommitActiveSkillIntent(0, Err));
		if (!TestNotNull(TEXT("反例3B仿用进入抵消窗口"), Battle.GetOpenRequest())) return false;
		TestTrue(TEXT("反例3B仿用触发妙计"), Battle.GetS28BState().bLastMiaojiTriggered);
		TestEqual(TEXT("反例3B仿用妙计恰好1次"), Battle.GetS28BState().LastMiaojiDrawCount, 1);
		TestTrue(TEXT("反例3B放行仿用"), SubmitNullify(Battle, TEXT("Resolve"), 0, Err));
		TestEqual(TEXT("反例3B放行后获妙计1加本体2"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeImitate + 2);
		TestTrue(TEXT("反例3B守恒"), Battle.GetZones().VerifyConservation(Conserved));
	}

	return true;
}
