// 版权与工程归属：HeroKill
// 职责：固化 Step 28B 第 7 轮两个反例：无来源 Convert 不可绕过原生无懈妙计、主动杀与主动药等非锦囊结清后不可回溯仿用旧锦囊。
// 依赖：HeroKillCore 与 UE AutomationTest。
// 生命周期边界：纯内存隔离夹具，禁止正式英雄 ID。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Misc/AutomationTest.h"

namespace HeroKillS28BR7Internal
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
		Req.BattleSeed = 28027ULL;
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
		FHeroKillCardDefinition Peach = MakeCard(TEXT("CARD_PEACH"), EHeroKillCardCategory::Basic, TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1);
		Peach.MinTargets = 0;
		Req.CardsById.Add(Peach.CardId, Peach);
		Req.CardsById.Add(TEXT("CARD_NULLIFY"), MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE")));

		Req.SkillsById.Add(TEXT("SKILL_R7_MIAOJI"), MakeSkill(TEXT("SKILL_R7_MIAOJI"), EHeroKillSkillTriggerMode::Passive, TEXT("EFF_MIAOJI_NATIVE")));
		FHeroKillSkillDefinition Imitate = MakeSkill(TEXT("SKILL_R7_IMITATE"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_JIANXIONG_IMITATE"));
		Imitate.Cost.CardCount = 1;
		Imitate.LimitPerTurn = 1;
		Req.SkillsById.Add(Imitate.SkillId, Imitate);
		Req.SkillsById.Add(TEXT("SKILL_R7_PAYHP"), MakeSkill(TEXT("SKILL_R7_PAYHP"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_PAY_HP")));

		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_R7");
		Deck.Name = TEXT("S28B 第7轮夹具牌表");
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
			S.Hero = MakeHero(FString::Printf(TEXT("H_R7_%d"), Seat));
			S.Faction = (Seat == 2) ? EHeroKillBattleFaction::Enemy : EHeroKillBattleFaction::Ally;
			S.bIsHuman = Seat == 0;
			if (Seat == 0)
			{
				S.Hero.InnateSkillIds = { TEXT("SKILL_R7_MIAOJI"), TEXT("SKILL_R7_IMITATE"), TEXT("SKILL_R7_PAYHP") };
			}
			else if (bGiveResponderMiaoji && Seat == 2)
			{
				S.Hero.InnateSkillIds = { TEXT("SKILL_R7_MIAOJI") };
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

	int32 UsedThisTurn(const FHeroKillBattle& Battle, uint64 InstanceId)
	{
		const FHeroKillSkillInstance* Inst = Battle.GetSkillRegistry().Find(InstanceId);
		return Inst ? Inst->UsedThisTurn : -1;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28BR7NullifyGuardAndActiveRecordTest,
	"HeroKill.S28B.ReviewR7.NullifySourceGuardAndNonTrickActiveRecord",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS28BR7NullifyGuardAndActiveRecordTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BR7Internal;
	FString Err;
	FString Conserved;

	// 反例 1：原生无懈不可用无来源的 Convert 标签绕过妙计；非法组合在支付前零副作用拒绝，原序号重试合法原生无懈仍恰好补摸 1 张。
	{
		FHeroKillBattle Battle;
		if (!TestTrue(TEXT("反例1开局"), Battle.TryStart(MakeReq(28971ULL, 1, true, true), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例1进入出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
		int32 DrawCard = 0;
		TestTrue(TEXT("反例1锦囊入手"), MoveToHand(Battle, TEXT("CARD_DRAW"), 0, DrawCard, Err));
		TestTrue(TEXT("反例1打出可抵消锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, DrawCard, {}, Err));
		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("反例1打开抵消窗口"), Open)) return false;
		const uint64 OrigSeq = Open->RequestSeq;
		const int32 Responder = Open->ResponderSeat;
		TestEqual(TEXT("反例1响应席为2"), Responder, 2);

		int32 NullifyCard = 0;
		TestTrue(TEXT("反例1无懈入手"), MoveToHand(Battle, TEXT("CARD_NULLIFY"), Responder, NullifyCard, Err));
		TestEqual(TEXT("反例1响应前4张"), Battle.GetZones().GetHandCards(Responder).Num(), 4);

		FHeroKillResponse ForgedConvert;
		ForgedConvert.BattleId = Open->BattleId;
		ForgedConvert.RequestSeq = Open->RequestSeq;
		ForgedConvert.ResponderSeat = Responder;
		ForgedConvert.Kind = Open->Kind;
		ForgedConvert.ChosenAction = TEXT("Nullify");
		ForgedConvert.EntityCardId = NullifyCard;
		ForgedConvert.UsageMode = EHeroKillUsageMode::Convert;
		ForgedConvert.SourceInstanceId = 0ULL;
		TestFalse(TEXT("反例1无来源Convert无懈被拒绝"), Battle.TrySubmitResponse(ForgedConvert, Err));
		if (!TestNotNull(TEXT("反例1拒绝后窗口保持打开"), Battle.GetOpenRequest())) return false;
		TestEqual(TEXT("反例1拒绝后原序号保留"), Battle.GetOpenRequest()->RequestSeq, OrigSeq);
		TestEqual(TEXT("反例1拒绝后手牌数不变"), Battle.GetZones().GetHandCards(Responder).Num(), 4);
		TestTrue(TEXT("反例1拒绝后无懈仍在手"), Battle.GetZones().GetHandCards(Responder).Contains(NullifyCard));
		TestFalse(TEXT("反例1拒绝后无懈未进弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(NullifyCard));

		FHeroKillResponse ValidNative = ForgedConvert;
		ValidNative.UsageMode = EHeroKillUsageMode::Native;
		TestTrue(TEXT("反例1合法原生无懈成功"), Battle.TrySubmitResponse(ValidNative, Err));
		TestNull(TEXT("反例1合法无懈后窗口关闭"), Battle.GetOpenRequest());
		TestEqual(TEXT("反例1原生无懈付1补1仍为4张"), Battle.GetZones().GetHandCards(Responder).Num(), 4);
		TestTrue(TEXT("反例1响应者妙计触发"), Battle.GetS28BState().bLastMiaojiTriggered);
		TestEqual(TEXT("反例1妙计归属响应者"), Battle.GetS28BState().LastMiaojiSeat, Responder);
		TestEqual(TEXT("反例1妙计恰好1次"), Battle.GetS28BState().LastMiaojiDrawCount, 1);
		TestEqual(TEXT("反例1不覆盖0号主动记录"), Battle.GetS28BState().LastActivePlayCardId, FString(TEXT("CARD_DRAW")));
		TestTrue(TEXT("反例1守恒"), Battle.GetZones().VerifyConservation(Conserved));
	}

	// 反例 2A：主动杀结清后更新最近主动记录，不可回溯仿用更早的锦囊；扣费前零副作用拒绝。
	{
		FHeroKillBattle Battle;
		if (!TestTrue(TEXT("反例2A开局"), Battle.TryStart(MakeReq(28972ULL, 1, false, true), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例2A进入出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
		int32 DrawCard = 0, StrikeCard = 0, PeachCard = 0;
		TestTrue(TEXT("反例2A锦囊入手"), MoveToHand(Battle, TEXT("CARD_DRAW"), 0, DrawCard, Err));
		TestTrue(TEXT("反例2A先结清锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, DrawCard, {}, Err));
		TestEqual(TEXT("反例2A锦囊后记录为CARD_DRAW"), Battle.GetS28BState().LastActivePlayCardId, FString(TEXT("CARD_DRAW")));

		TestTrue(TEXT("反例2A杀入手"), MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, StrikeCard, Err));
		TestTrue(TEXT("反例2A对1号出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, StrikeCard, { 1 }, Err));
		const FHeroKillDecisionRequest* DefOpen = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("反例2A打开防御窗口"), DefOpen)) return false;
		FHeroKillResponse PassResp;
		PassResp.BattleId = DefOpen->BattleId;
		PassResp.RequestSeq = DefOpen->RequestSeq;
		PassResp.ResponderSeat = DefOpen->ResponderSeat;
		PassResp.Kind = DefOpen->Kind;
		PassResp.ChosenAction = TEXT("Pass");
		TestTrue(TEXT("反例2A1号放弃防御"), Battle.TrySubmitResponse(PassResp, Err));
		TestNull(TEXT("反例2A杀结清后无挂起"), Battle.GetOpenRequest());
		TestEqual(TEXT("反例2A主动杀结清更新记录为CARD_STRIKE"), Battle.GetS28BState().LastActivePlayCardId, FString(TEXT("CARD_STRIKE")));
		TestEqual(TEXT("反例2A记录归属0号"), Battle.GetS28BState().LastActivePlaySeat, 0);

		TestTrue(TEXT("反例2A仿用底牌入手"), MoveToHand(Battle, TEXT("CARD_PEACH"), 0, PeachCard, Err));
		const uint64 ImitateInst = FindInst(Battle, 0, TEXT("SKILL_R7_IMITATE"));
		const int32 HandBefore = Battle.GetZones().GetHandCards(0).Num();
		const int32 DiscardBefore = Battle.GetZones().GetDiscardPile().Num();
		TestTrue(TEXT("反例2A设仿用意图"), Battle.TrySetActiveSkillIntent(0, ImitateInst, { PeachCard }, 0, Err));
		TestFalse(TEXT("反例2A主动杀后仿用被拒且不回溯旧锦囊"), Battle.TryCommitActiveSkillIntent(0, Err));
		TestEqual(TEXT("反例2A拒绝后手牌数不变"), Battle.GetZones().GetHandCards(0).Num(), HandBefore);
		TestTrue(TEXT("反例2A拒绝后底牌仍在手"), Battle.GetZones().GetHandCards(0).Contains(PeachCard));
		TestEqual(TEXT("反例2A拒绝后弃牌堆不变"), Battle.GetZones().GetDiscardPile().Num(), DiscardBefore);
		TestEqual(TEXT("反例2A拒绝后次数未扣"), UsedThisTurn(Battle, ImitateInst), 0);
		TestTrue(TEXT("反例2A守恒"), Battle.GetZones().VerifyConservation(Conserved));
	}

	// 反例 2B：出牌阶段主动用药结清后同样更新最近主动记录，不可回溯仿用更早的锦囊。
	{
		FHeroKillBattle Battle;
		if (!TestTrue(TEXT("反例2B开局"), Battle.TryStart(MakeReq(28973ULL, 1, false, false), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例2B进入出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
		int32 DrawCard = 0, HealPeach = 0, CostPeach = 0;
		TestTrue(TEXT("反例2B锦囊入手"), MoveToHand(Battle, TEXT("CARD_DRAW"), 0, DrawCard, Err));
		TestTrue(TEXT("反例2B先结清锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, DrawCard, {}, Err));
		TestEqual(TEXT("反例2B锦囊后记录为CARD_DRAW"), Battle.GetS28BState().LastActivePlayCardId, FString(TEXT("CARD_DRAW")));

		const uint64 PayHpInst = FindInst(Battle, 0, TEXT("SKILL_R7_PAYHP"));
		TestTrue(TEXT("反例2B支付体力降血"), Battle.TrySetActiveSkillIntent(0, PayHpInst, {}, 0, Err) && Battle.TryCommitActiveSkillIntent(0, Err));
		TestTrue(TEXT("反例2B药入手"), MoveToHand(Battle, TEXT("CARD_PEACH"), 0, HealPeach, Err));
		TestTrue(TEXT("反例2B主动用药回复"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, HealPeach, {}, Err));
		TestEqual(TEXT("反例2B主动用药结清更新记录为CARD_PEACH"), Battle.GetS28BState().LastActivePlayCardId, FString(TEXT("CARD_PEACH")));

		TestTrue(TEXT("反例2B仿用底牌入手"), MoveToHand(Battle, TEXT("CARD_PEACH"), 0, CostPeach, Err));
		const uint64 ImitateInst = FindInst(Battle, 0, TEXT("SKILL_R7_IMITATE"));
		const int32 HandBefore = Battle.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("反例2B设仿用意图"), Battle.TrySetActiveSkillIntent(0, ImitateInst, { CostPeach }, 0, Err));
		TestFalse(TEXT("反例2B主动用药后仿用被拒且不回溯旧锦囊"), Battle.TryCommitActiveSkillIntent(0, Err));
		TestEqual(TEXT("反例2B拒绝后手牌数不变"), Battle.GetZones().GetHandCards(0).Num(), HandBefore);
		TestEqual(TEXT("反例2B拒绝后次数未扣"), UsedThisTurn(Battle, ImitateInst), 0);
		TestTrue(TEXT("反例2B守恒"), Battle.GetZones().VerifyConservation(Conserved));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28BR7DelayedMiaojiImitateTargetTest,
	"HeroKill.S28B.ReviewR7.DelayedRecordExtendedMiaojiAndImitateTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS28BR7DelayedMiaojiImitateTargetTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BR7Internal;
	FString Err;
	FString Conserved;

	auto MakeExtReq = [&](uint64 Id, int32 DrawMaxTargets)
	{
		FHeroKillBattleStartRequest Req = MakeReq(Id, 2, false, false);
		if (FHeroKillCardDefinition* DrawDef = Req.CardsById.Find(TEXT("CARD_DRAW")))
		{
			DrawDef->MinTargets = 0;
			DrawDef->MaxTargets = DrawMaxTargets;
		}
		FHeroKillCardDefinition DelaySkip = MakeCard(TEXT("CARD_DELAY_SKIP"), EHeroKillCardCategory::Trick, TEXT("EFF_DELAY_JUDGMENT_SKIP_PLAY"));
		DelaySkip.SubCategory = TEXT("Delayed");
		DelaySkip.MinTargets = 1;
		DelaySkip.MaxTargets = 1;
		DelaySkip.Effects[0].Params.Add(TEXT("SafeSuit"), FHeroKillEffectParamValue::MakeString(TEXT("Heart")));
		Req.CardsById.Add(DelaySkip.CardId, DelaySkip);

		FHeroKillCardDefinition Dismantle = MakeCard(TEXT("CARD_DISMANTLE"), EHeroKillCardCategory::Trick, TEXT("EFF_DISCARD_TARGET_CARD"), TEXT("Count"), 1);
		Dismantle.SubCategory = TEXT("Instant");
		Req.CardsById.Add(Dismantle.CardId, Dismantle);

		FHeroKillCardDefinition Duel = MakeCard(TEXT("CARD_DUEL"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE"));
		Duel.SubCategory = TEXT("Instant");
		Req.CardsById.Add(Duel.CardId, Duel);

		FHeroKillCardDefinition Borrow = MakeCard(TEXT("CARD_BORROW"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE"));
		Borrow.SubCategory = TEXT("Instant");
		Req.CardsById.Add(Borrow.CardId, Borrow);

		FHeroKillCardDefinition Harvest = MakeCard(TEXT("CARD_HARVEST"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE"));
		Harvest.SubCategory = TEXT("Instant");
		Req.CardsById.Add(Harvest.CardId, Harvest);

		auto AddDeck = [&](const TCHAR* CardId, int32 Count)
		{
			FHeroKillDeckEntry E;
			E.CardId = CardId;
			E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(5, E.Rank);
			E.Count = Count;
			Req.Deck.Entries.Add(E);
			Req.Deck.ExpectedTotalCount += Count;
		};
		AddDeck(TEXT("CARD_DELAY_SKIP"), 2);
		AddDeck(TEXT("CARD_DISMANTLE"), 2);
		AddDeck(TEXT("CARD_DUEL"), 2);
		AddDeck(TEXT("CARD_BORROW"), 2);
		AddDeck(TEXT("CARD_HARVEST"), 2);
		return Req;
	};

	// 反例 A：先结清 CARD_DRAW，再主动打出延时锦囊挂入判定区，验证记录更新为延时锦囊牌名且随后仿用扣费扣次前零副作用被拒。
	{
		FHeroKillBattle Battle;
		if (!TestTrue(TEXT("反例A开局"), Battle.TryStart(MakeExtReq(28981ULL, 1), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例A进入出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
		int32 DrawCard = 0, DelayCard = 0, CostPeach = 0;
		TestTrue(TEXT("反例A锦囊入手"), MoveToHand(Battle, TEXT("CARD_DRAW"), 0, DrawCard, Err));
		TestTrue(TEXT("反例A先结清锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, DrawCard, {}, Err));
		TestEqual(TEXT("反例A锦囊后记录为CARD_DRAW"), Battle.GetS28BState().LastActivePlayCardId, FString(TEXT("CARD_DRAW")));

		TestTrue(TEXT("反例A延时锦囊入手"), MoveToHand(Battle, TEXT("CARD_DELAY_SKIP"), 0, DelayCard, Err));
		TestTrue(TEXT("反例A主动挂入延时锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, DelayCard, { 1 }, Err));
		TestEqual(TEXT("反例A延时牌更新最近主动记录"), Battle.GetS28BState().LastActivePlayCardId, FString(TEXT("CARD_DELAY_SKIP")));
		TestEqual(TEXT("反例A记录归属0号"), Battle.GetS28BState().LastActivePlaySeat, 0);

		TestTrue(TEXT("反例A仿用底牌入手"), MoveToHand(Battle, TEXT("CARD_PEACH"), 0, CostPeach, Err));
		const uint64 ImitateInst = FindInst(Battle, 0, TEXT("SKILL_R7_IMITATE"));
		const int32 HandBefore = Battle.GetZones().GetHandCards(0).Num();
		const int32 DiscardBefore = Battle.GetZones().GetDiscardPile().Num();
		TestTrue(TEXT("反例A设仿用意图"), Battle.TrySetActiveSkillIntent(0, ImitateInst, { CostPeach }, 0, Err));
		TestFalse(TEXT("反例A延时牌后仿用被拒且不回溯CARD_DRAW"), Battle.TryCommitActiveSkillIntent(0, Err));
		TestEqual(TEXT("反例A拒绝后手牌数不变"), Battle.GetZones().GetHandCards(0).Num(), HandBefore);
		TestTrue(TEXT("反例A拒绝后底牌仍在手"), Battle.GetZones().GetHandCards(0).Contains(CostPeach));
		TestEqual(TEXT("反例A拒绝后弃牌堆不变"), Battle.GetZones().GetDiscardPile().Num(), DiscardBefore);
		TestEqual(TEXT("反例A拒绝后次数未扣"), UsedThisTurn(Battle, ImitateInst), 0);
		TestTrue(TEXT("反例A守恒"), Battle.GetZones().VerifyConservation(Conserved));
	}

	// 反例 B：装有妙计的行动席打出原生过拆、决斗、借刀、五谷后，均触发妙计 1 次且补摸 1 张牌。
	{
		// B1. 过拆
		FHeroKillBattle DismantleBattle;
		if (!TestTrue(TEXT("反例B1开局"), DismantleBattle.TryStart(MakeExtReq(28982ULL, 1), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例B1进入出牌"), EnterPlay(DismantleBattle, Err))) { AddError(Err); return false; }
		int32 DismantleCard = 0;
		TestTrue(TEXT("反例B1过拆入手"), MoveToHand(DismantleBattle, TEXT("CARD_DISMANTLE"), 0, DismantleCard, Err));
		const int32 HandBefore = DismantleBattle.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("反例B1打出过拆"), FHeroKillCardPlayDispatcher::TryPlayCard(DismantleBattle, 0, DismantleCard, { 1 }, Err));
		TestTrue(TEXT("反例B1过拆触发妙计"), DismantleBattle.GetS28BState().bLastMiaojiTriggered);
		TestEqual(TEXT("反例B1妙计归属0号"), DismantleBattle.GetS28BState().LastMiaojiSeat, 0);
		TestEqual(TEXT("反例B1妙计恰好1次"), DismantleBattle.GetS28BState().LastMiaojiDrawCount, 1);
		TestEqual(TEXT("反例B1过拆付1补1手牌数持平"), DismantleBattle.GetZones().GetHandCards(0).Num(), HandBefore);
		TestTrue(TEXT("反例B1守恒"), DismantleBattle.GetZones().VerifyConservation(Conserved));

		// B2. 决斗
		FHeroKillBattle DuelBattle;
		if (!TestTrue(TEXT("反例B2开局"), DuelBattle.TryStart(MakeExtReq(28983ULL, 1), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例B2进入出牌"), EnterPlay(DuelBattle, Err))) { AddError(Err); return false; }
		int32 DuelCard = 0;
		TestTrue(TEXT("反例B2决斗入手"), MoveToHand(DuelBattle, TEXT("CARD_DUEL"), 0, DuelCard, Err));
		const int32 DuelHandBefore = DuelBattle.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("反例B2发起决斗"), FHeroKillBattleTestAccessor::TryBeginDuelForTest(DuelBattle, DuelCard, 1, { TEXT("CARD_STRIKE") }, 1, 1, Err));
		TestTrue(TEXT("反例B2决斗触发妙计"), DuelBattle.GetS28BState().bLastMiaojiTriggered);
		TestEqual(TEXT("反例B2妙计归属0号"), DuelBattle.GetS28BState().LastMiaojiSeat, 0);
		TestEqual(TEXT("反例B2妙计恰好1次"), DuelBattle.GetS28BState().LastMiaojiDrawCount, 1);
		TestEqual(TEXT("反例B2决斗付1补1手牌数持平"), DuelBattle.GetZones().GetHandCards(0).Num(), DuelHandBefore);
		TestTrue(TEXT("反例B2守恒"), DuelBattle.GetZones().VerifyConservation(Conserved));

		// B3. 借刀
		FHeroKillBattle BorrowBattle;
		if (!TestTrue(TEXT("反例B3开局"), BorrowBattle.TryStart(MakeExtReq(28984ULL, 1), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例B3进入出牌"), EnterPlay(BorrowBattle, Err))) { AddError(Err); return false; }
		int32 BorrowCard = 0;
		TestTrue(TEXT("反例B3借刀入手"), MoveToHand(BorrowBattle, TEXT("CARD_BORROW"), 0, BorrowCard, Err));
		const int32 BorrowHandBefore = BorrowBattle.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("反例B3发起借刀"), FHeroKillBattleTestAccessor::TryBeginBorrowKnifeForTest(BorrowBattle, BorrowCard, 1, 2, { TEXT("CARD_STRIKE") }, Err));
		TestTrue(TEXT("反例B3借刀触发妙计"), BorrowBattle.GetS28BState().bLastMiaojiTriggered);
		TestEqual(TEXT("反例B3妙计归属0号"), BorrowBattle.GetS28BState().LastMiaojiSeat, 0);
		TestEqual(TEXT("反例B3妙计恰好1次"), BorrowBattle.GetS28BState().LastMiaojiDrawCount, 1);
		TestEqual(TEXT("反例B3借刀付1补1手牌数持平"), BorrowBattle.GetZones().GetHandCards(0).Num(), BorrowHandBefore);
		TestTrue(TEXT("反例B3守恒"), BorrowBattle.GetZones().VerifyConservation(Conserved));

		// B4. 五谷
		FHeroKillBattle HarvestBattle;
		if (!TestTrue(TEXT("反例B4开局"), HarvestBattle.TryStart(MakeExtReq(28985ULL, 1), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例B4进入出牌"), EnterPlay(HarvestBattle, Err))) { AddError(Err); return false; }
		int32 HarvestCard = 0;
		TestTrue(TEXT("反例B4五谷入手"), MoveToHand(HarvestBattle, TEXT("CARD_HARVEST"), 0, HarvestCard, Err));
		const int32 HarvestHandBefore = HarvestBattle.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("反例B4发起五谷"), FHeroKillBattleTestAccessor::TryBeginHarvestPoolForTest(HarvestBattle, HarvestCard, { 0, 1, 2 }, 3, Err));
		TestTrue(TEXT("反例B4五谷触发妙计"), HarvestBattle.GetS28BState().bLastMiaojiTriggered);
		TestEqual(TEXT("反例B4妙计归属0号"), HarvestBattle.GetS28BState().LastMiaojiSeat, 0);
		TestEqual(TEXT("反例B4妙计恰好1次"), HarvestBattle.GetS28BState().LastMiaojiDrawCount, 1);
		TestEqual(TEXT("反例B4五谷付1补1手牌数持平"), HarvestBattle.GetZones().GetHandCards(0).Num(), HarvestHandBefore);
		TestTrue(TEXT("反例B4守恒"), HarvestBattle.GetZones().VerifyConservation(Conserved));
	}

	// 反例 C：结清 MaxTargets == 0 的自用摸牌锦囊后，传 TargetSeat = 1 提交仿用，在扣费扣次前零副作用拒绝。
	{
		FHeroKillBattleStartRequest ReqC = MakeExtReq(28986ULL, 0);
		ReqC.SkillsById.FindChecked(TEXT("SKILL_R7_IMITATE")).TargetRule = TEXT("Other");
		FHeroKillBattle Battle;
		if (!TestTrue(TEXT("反例C开局"), Battle.TryStart(ReqC, Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例C进入出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
		int32 DrawCard = 0, CostPeach = 0;
		TestTrue(TEXT("反例C自用摸牌锦囊入手"), MoveToHand(Battle, TEXT("CARD_DRAW"), 0, DrawCard, Err));
		TestTrue(TEXT("反例C结清自用摸牌锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, DrawCard, {}, Err));
		TestEqual(TEXT("反例C记录为CARD_DRAW"), Battle.GetS28BState().LastActivePlayCardId, FString(TEXT("CARD_DRAW")));

		TestTrue(TEXT("反例C仿用底牌入手"), MoveToHand(Battle, TEXT("CARD_PEACH"), 0, CostPeach, Err));
		const uint64 ImitateInst = FindInst(Battle, 0, TEXT("SKILL_R7_IMITATE"));
		const int32 Seat0Before = Battle.GetZones().GetHandCards(0).Num();
		const int32 Seat1Before = Battle.GetZones().GetHandCards(1).Num();
		const int32 DiscardBefore = Battle.GetZones().GetDiscardPile().Num();
		TestTrue(TEXT("反例C设非法他席目标意图"), Battle.TrySetActiveSkillIntent(0, ImitateInst, { CostPeach }, 1, Err));
		TestFalse(TEXT("反例C自用锦囊传TargetSeat=1仿用被拒"), Battle.TryCommitActiveSkillIntent(0, Err));
		TestEqual(TEXT("反例C1号手牌不变"), Battle.GetZones().GetHandCards(1).Num(), Seat1Before);
		TestEqual(TEXT("反例C0号手牌不变"), Battle.GetZones().GetHandCards(0).Num(), Seat0Before);
		TestTrue(TEXT("反例C0号底牌仍在手"), Battle.GetZones().GetHandCards(0).Contains(CostPeach));
		TestEqual(TEXT("反例C弃牌堆不变"), Battle.GetZones().GetDiscardPile().Num(), DiscardBefore);
		TestEqual(TEXT("反例C仿用次数未扣"), UsedThisTurn(Battle, ImitateInst), 0);
		TestTrue(TEXT("反例C守恒"), Battle.GetZones().VerifyConservation(Conserved));
	}

	return true;
}
