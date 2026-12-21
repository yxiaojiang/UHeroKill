// 版权与工程归属：HeroKill
// 职责：固化 Step 28B 第 5 轮反例：仿用记录跨回合与装备占位、按原牌参数结算、抵消路径妙计与仿用记录。
// 依赖：HeroKillCore 与 UE AutomationTest。
// 生命周期边界：纯内存隔离夹具，禁止正式英雄 ID。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Misc/AutomationTest.h"
#include "Probability/HeroKillBattleRng.h"

namespace HeroKillS28BR5Internal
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

	FHeroKillBattleStartRequest MakeReq(uint64 Id, int32 DrawCount, bool bNullifyWindow)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = Id;
		Req.RuleSetId = TEXT("R1");
		Req.ContentVersion = TEXT("0.2.0");
		Req.BattleSeed = 28025ULL;
		Req.OpeningCardsPerSeat = 3;
		Req.DrawPerTurn = 2;
		Req.HandLimitOverride = 20;
		Req.LoadoutMode = EHeroKillLoadoutMode::Official;

		FHeroKillCardDefinition Strike = MakeCard(TEXT("CARD_STRIKE"), EHeroKillCardCategory::Basic, TEXT("EFF_DEAL_DAMAGE"), TEXT("Damage"), 1);
		Strike.ResponseCardIds = { TEXT("CARD_DODGE") };
		Req.CardsById.Add(Strike.CardId, Strike);
		Req.CardsById.Add(TEXT("CARD_DODGE"), MakeCard(TEXT("CARD_DODGE"), EHeroKillCardCategory::Basic, TEXT("EFF_NONE")));
		FHeroKillCardDefinition Armor = MakeCard(TEXT("CARD_ARMOR"), EHeroKillCardCategory::Equipment, TEXT("EFF_NONE"));
		Armor.SubCategory = TEXT("Armor");
		Armor.MinTargets = 0;
		Armor.MaxTargets = 0;
		Req.CardsById.Add(Armor.CardId, Armor);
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

		Req.SkillsById.Add(TEXT("SKILL_R5_MIAOJI"), MakeSkill(TEXT("SKILL_R5_MIAOJI"), EHeroKillSkillTriggerMode::Passive, TEXT("EFF_MIAOJI_NATIVE")));
		FHeroKillSkillDefinition Imitate = MakeSkill(TEXT("SKILL_R5_IMITATE"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_JIANXIONG_IMITATE"));
		Imitate.Cost.CardCount = 1;
		Imitate.LimitPerTurn = 1;
		Req.SkillsById.Add(Imitate.SkillId, Imitate);
		FHeroKillSkillDefinition DrawConv = MakeSkill(TEXT("SKILL_R5_DRAWCONV"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_VIRTUAL_CARD_CONVERT"));
		DrawConv.Cost.CardCount = 1;
		DrawConv.Effects[0].Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DRAW")));
		Req.SkillsById.Add(DrawConv.SkillId, DrawConv);

		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_R5");
		Deck.Name = TEXT("S28B 第5轮夹具牌表");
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
		Add(TEXT("CARD_ARMOR"), 2);
		Add(TEXT("CARD_DRAW"), 16);
		Add(TEXT("CARD_PEACH"), 10);
		Add(TEXT("CARD_NULLIFY"), 6);
		Req.Deck = Deck;

		for (int32 Seat = 0; Seat < 3; ++Seat)
		{
			FHeroKillBattleSeatConfig S;
			S.Hero = MakeHero(FString::Printf(TEXT("H_R5_%d"), Seat));
			S.Faction = (Seat == 2) ? EHeroKillBattleFaction::Enemy : EHeroKillBattleFaction::Ally;
			S.bIsHuman = Seat == 0;
			if (Seat == 0)
			{
				S.Hero.InnateSkillIds = { TEXT("SKILL_R5_MIAOJI"), TEXT("SKILL_R5_IMITATE"), TEXT("SKILL_R5_DRAWCONV") };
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
		for (int32 Id : Zone)
		{
			const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(Id);
			if (Card && Card->CardId == CardId) return Id;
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

	FHeroKillResponse MakeResp(const FHeroKillBattle& Battle, const TCHAR* Action, int32 Card = 0)
	{
		FHeroKillResponse R;
		if (const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest())
		{
			R.BattleId = Open->BattleId;
			R.RequestSeq = Open->RequestSeq;
			R.ResponderSeat = Open->ResponderSeat;
			R.Kind = Open->Kind;
		}
		R.ChosenAction = Action;
		R.EntityCardId = Card;
		return R;
	}

	uint64 FindInst(const FHeroKillBattle& Battle, int32 Seat, const FString& DefId)
	{
		for (const FHeroKillSkillInstance& Inst : Battle.GetSkillRegistry().GetAllInstances())
		{
			if (Inst.OwnerSeat == Seat && Inst.DefId == DefId) return Inst.StableInstanceId;
		}
		return 0;
	}

	int32 UsedThisTurn(const FHeroKillBattle& Battle, uint64 InstanceId)
	{
		const FHeroKillSkillInstance* Inst = Battle.GetSkillRegistry().Find(InstanceId);
		return Inst ? Inst->UsedThisTurn : -1;
	}

	bool DrainNullify(FHeroKillBattle& Battle, const TCHAR* Action, int32 Card, FString& Err)
	{
		int32 Guard = 0;
		while (Battle.GetOpenRequest() && Battle.GetOpenRequest()->Kind == EHeroKillRequestKind::TrickNullify && Guard < 8)
		{
			if (!Battle.TrySubmitResponse(MakeResp(Battle, Action, Card), Err)) return false;
			++Guard;
			Card = 0;
			Action = TEXT("Resolve");
		}
		return Battle.GetOpenRequest() == nullptr;
	}

	bool AdvanceOtherSeatsThenSelfPlay(FHeroKillBattle& Battle, FString& Err)
	{
		const int32 Self = 0;
		if (!Battle.TryEndPlay(Self, Err)) return false;
		for (int32 Guard = 0; Guard < 24; ++Guard)
		{
			if (Battle.GetActiveSeat() == Self && Battle.GetPhase() == EHeroKillTurnPhase::Play && Battle.GetRoundCount() > 0)
			{
				return true;
			}
			if (Battle.GetPhase() == EHeroKillTurnPhase::Play)
			{
				if (!Battle.TryEndPlay(Battle.GetActiveSeat(), Err)) return false;
			}
			else if (!Battle.TryAdvancePhase(Err))
			{
				return false;
			}
		}
		Err = TEXT("未能轮转到本人下一回合出牌阶段");
		return false;
	}

	struct FRejectSnap
	{
		TArray<int32> Hand;
		TArray<int32> Discard;
		int32 Used = 0;
		uint64 ShuffleDraws = 0;
		uint64 SkillDraws = 0;
		uint64 AiDraws = 0;
	};

	FRejectSnap Capture(const FHeroKillBattle& Battle, uint64 ImitateId)
	{
		FRejectSnap Snap;
		Snap.Hand = Battle.GetZones().GetHandCards(0);
		Snap.Discard = Battle.GetZones().GetDiscardPile();
		Snap.Used = UsedThisTurn(Battle, ImitateId);
		Snap.ShuffleDraws = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		Snap.SkillDraws = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		Snap.AiDraws = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);
		return Snap;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR5ImitateRecordTest, "HeroKill.S28B.ReviewR5.ImitateRecordParamsAndNullify",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BR5ImitateRecordTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BR5Internal;
	FString Err;

	FHeroKillBattle EquipBattle;
	if (!TestTrue(TEXT("装备占位开局"), EquipBattle.TryStart(MakeReq(28701ULL, 1, false), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(EquipBattle, Err))) { AddError(Err); return false; }
	int32 NativeDraw = 0, Armor = 0, Peach = 0;
	TestTrue(TEXT("原生锦囊"), MoveToHand(EquipBattle, TEXT("CARD_DRAW"), 0, NativeDraw, Err));
	TestTrue(TEXT("打出锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(EquipBattle, 0, NativeDraw, {}, Err));
	TestTrue(TEXT("装备"), MoveToHand(EquipBattle, TEXT("CARD_ARMOR"), 0, Armor, Err));
	TestTrue(TEXT("装备结清"), FHeroKillCardPlayDispatcher::TryPlayCard(EquipBattle, 0, Armor, {}, Err));
	TestTrue(TEXT("仿用底牌"), MoveToHand(EquipBattle, TEXT("CARD_PEACH"), 0, Peach, Err));
	const uint64 EquipImitate = FindInst(EquipBattle, 0, TEXT("SKILL_R5_IMITATE"));
	const FRejectSnap EquipBefore = Capture(EquipBattle, EquipImitate);
	TestTrue(TEXT("装备后意图"), EquipBattle.TrySetActiveSkillIntent(0, EquipImitate, { Peach }, 0, Err));
	TestFalse(TEXT("装备占位禁止仿用"), EquipBattle.TryCommitActiveSkillIntent(0, Err));
	TestTrue(TEXT("装备拒绝后取消意图"), EquipBattle.TryCancelActiveSkillIntent(0, Err));
	const FRejectSnap EquipAfter = Capture(EquipBattle, EquipImitate);
	TestEqual(TEXT("装备拒绝不改手牌张数"), EquipAfter.Hand.Num(), EquipBefore.Hand.Num());
	TestTrue(TEXT("装备拒绝底牌仍在手"), EquipAfter.Hand.Contains(Peach));
	TestEqual(TEXT("装备拒绝次数不变"), EquipAfter.Used, EquipBefore.Used);
	TestEqual(TEXT("装备拒绝洗牌流不变"), EquipAfter.ShuffleDraws, EquipBefore.ShuffleDraws);
	TestEqual(TEXT("装备拒绝技能流不变"), EquipAfter.SkillDraws, EquipBefore.SkillDraws);

	FHeroKillBattle TurnBattle;
	if (!TestTrue(TEXT("跨回合开局"), TurnBattle.TryStart(MakeReq(28702ULL, 1, false), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(TurnBattle, Err))) { AddError(Err); return false; }
	int32 TurnDraw = 0;
	TestTrue(TEXT("跨回合锦囊"), MoveToHand(TurnBattle, TEXT("CARD_DRAW"), 0, TurnDraw, Err));
	TestTrue(TEXT("跨回合打出"), FHeroKillCardPlayDispatcher::TryPlayCard(TurnBattle, 0, TurnDraw, {}, Err));
	TestTrue(TEXT("轮转到下一回合出牌"), AdvanceOtherSeatsThenSelfPlay(TurnBattle, Err));
	int32 TurnPeach = 0;
	TestTrue(TEXT("下回合底牌"), MoveToHand(TurnBattle, TEXT("CARD_PEACH"), 0, TurnPeach, Err));
	const uint64 TurnImitate = FindInst(TurnBattle, 0, TEXT("SKILL_R5_IMITATE"));
	const FRejectSnap TurnBefore = Capture(TurnBattle, TurnImitate);
	TestTrue(TEXT("下回合意图"), TurnBattle.TrySetActiveSkillIntent(0, TurnImitate, { TurnPeach }, 0, Err));
	TestFalse(TEXT("跨回合记录失效"), TurnBattle.TryCommitActiveSkillIntent(0, Err));
	TestTrue(TEXT("跨回合拒绝后取消意图"), TurnBattle.TryCancelActiveSkillIntent(0, Err));
	const FRejectSnap TurnAfter = Capture(TurnBattle, TurnImitate);
	TestTrue(TEXT("跨回合拒绝底牌仍在手"), TurnAfter.Hand.Contains(TurnPeach));
	TestEqual(TEXT("跨回合拒绝次数不变"), TurnAfter.Used, TurnBefore.Used);
	TestEqual(TEXT("跨回合拒绝洗牌流不变"), TurnAfter.ShuffleDraws, TurnBefore.ShuffleDraws);
	TestEqual(TEXT("跨回合拒绝技能流不变"), TurnAfter.SkillDraws, TurnBefore.SkillDraws);

	FHeroKillBattle ParamBattle;
	if (!TestTrue(TEXT("参数开局"), ParamBattle.TryStart(MakeReq(28703ULL, 2, false), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(ParamBattle, Err))) { AddError(Err); return false; }
	int32 ParamDraw = 0;
	TestTrue(TEXT("双摸锦囊"), MoveToHand(ParamBattle, TEXT("CARD_DRAW"), 0, ParamDraw, Err));
	TestTrue(TEXT("打出双摸锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(ParamBattle, 0, ParamDraw, {}, Err));
	int32 ParamPeach = 0;
	TestTrue(TEXT("参数仿用底牌"), MoveToHand(ParamBattle, TEXT("CARD_PEACH"), 0, ParamPeach, Err));
	const int32 HandBeforeImitate = ParamBattle.GetZones().GetHandCards(0).Num();
	const TArray<int32> Seat1Before = ParamBattle.GetZones().GetHandCards(1);
	const uint64 ParamImitate = FindInst(ParamBattle, 0, TEXT("SKILL_R5_IMITATE"));
	TestTrue(TEXT("参数意图"), ParamBattle.TrySetActiveSkillIntent(0, ParamImitate, { ParamPeach }, 0, Err));
	TestTrue(TEXT("提交参数仿用"), ParamBattle.TryCommitActiveSkillIntent(0, Err));
	TestEqual(TEXT("支付1、妙计1、锦囊2"), ParamBattle.GetZones().GetHandCards(0).Num(), HandBeforeImitate - 1 + 1 + 2);
	TestFalse(TEXT("仿用底牌离手"), ParamBattle.GetZones().GetHandCards(0).Contains(ParamPeach));
	TestTrue(TEXT("仿用底牌入弃牌堆"), ParamBattle.GetZones().GetDiscardPile().Contains(ParamPeach));
	TestEqual(TEXT("其他座位手牌不变"), ParamBattle.GetZones().GetHandCards(1).Num(), Seat1Before.Num());
	TestEqual(TEXT("仿用计次一次"), UsedThisTurn(ParamBattle, ParamImitate), 1);
	TestTrue(TEXT("参数仿用妙计"), ParamBattle.GetS28BState().bLastMiaojiTriggered);
	FString Conserved;
	TestTrue(TEXT("参数仿用守恒"), ParamBattle.GetZones().VerifyConservation(Conserved));

	FHeroKillBattle ResolveBattle;
	if (!TestTrue(TEXT("无人抵消开局"), ResolveBattle.TryStart(MakeReq(28704ULL, 1, true), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(ResolveBattle, Err))) { AddError(Err); return false; }
	int32 ResolveDraw = 0;
	TestTrue(TEXT("可抵消锦囊"), MoveToHand(ResolveBattle, TEXT("CARD_DRAW"), 0, ResolveDraw, Err));
	const int32 ResolveHandBefore = ResolveBattle.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("打出可抵消锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(ResolveBattle, 0, ResolveDraw, {}, Err));
	TestTrue(TEXT("妙计在询问前已触发"), ResolveBattle.GetS28BState().bLastMiaojiTriggered);
	TestTrue(TEXT("全部放行"), DrainNullify(ResolveBattle, TEXT("Resolve"), 0, Err));
	TestEqual(TEXT("无人抵消后手牌=原-1+妙计1+锦囊1"), ResolveBattle.GetZones().GetHandCards(0).Num(), ResolveHandBefore - 1 + 1 + 1);
	TestEqual(TEXT("结清后写入主动记录"), ResolveBattle.GetS28BState().LastActivePlayCardId, FString(TEXT("CARD_DRAW")));
	int32 ResolvePeach = 0;
	TestTrue(TEXT("放行后仿用底牌"), MoveToHand(ResolveBattle, TEXT("CARD_PEACH"), 0, ResolvePeach, Err));
	const uint64 ResolveImitate = FindInst(ResolveBattle, 0, TEXT("SKILL_R5_IMITATE"));
	TestTrue(TEXT("放行后仿用意意图"), ResolveBattle.TrySetActiveSkillIntent(0, ResolveImitate, { ResolvePeach }, 0, Err));
	TestTrue(TEXT("放行后仿用成功"), ResolveBattle.TryCommitActiveSkillIntent(0, Err));

	FHeroKillBattle NullifyBattle;
	if (!TestTrue(TEXT("实际抵消开局"), NullifyBattle.TryStart(MakeReq(28705ULL, 1, true), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(NullifyBattle, Err))) { AddError(Err); return false; }
	int32 NullifyDraw = 0, NullifyCard = 0;
	TestTrue(TEXT("待抵消锦囊"), MoveToHand(NullifyBattle, TEXT("CARD_DRAW"), 0, NullifyDraw, Err));
	TestTrue(TEXT("打出待抵消锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(NullifyBattle, 0, NullifyDraw, {}, Err));
	TestTrue(TEXT("抵消前妙计已触发"), NullifyBattle.GetS28BState().bLastMiaojiTriggered);
	const int32 Responder = NullifyBattle.GetOpenRequest() ? NullifyBattle.GetOpenRequest()->ResponderSeat : -1;
	TestTrue(TEXT("响应者合法"), NullifyBattle.IsValidSeat(Responder));
	TestTrue(TEXT("无懈入手"), MoveToHand(NullifyBattle, TEXT("CARD_NULLIFY"), Responder, NullifyCard, Err));
	TestTrue(TEXT("实际抵消"), DrainNullify(NullifyBattle, TEXT("Nullify"), NullifyCard, Err));
	TestEqual(TEXT("抵消后仍保留主动记录"), NullifyBattle.GetS28BState().LastActivePlayCardId, FString(TEXT("CARD_DRAW")));
	int32 NullifyPeach = 0;
	TestTrue(TEXT("抵消后仿用底牌"), MoveToHand(NullifyBattle, TEXT("CARD_PEACH"), 0, NullifyPeach, Err));
	const uint64 NullifyImitate = FindInst(NullifyBattle, 0, TEXT("SKILL_R5_IMITATE"));
	TestTrue(TEXT("抵消后仿用意意图"), NullifyBattle.TrySetActiveSkillIntent(0, NullifyImitate, { NullifyPeach }, 0, Err));
	TestTrue(TEXT("被无懈抵消仍可仿"), NullifyBattle.TryCommitActiveSkillIntent(0, Err));

	FHeroKillBattle ConvBattle;
	if (!TestTrue(TEXT("转化开局"), ConvBattle.TryStart(MakeReq(28706ULL, 1, false), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(ConvBattle, Err))) { AddError(Err); return false; }
	int32 ConvBase = 0;
	TestTrue(TEXT("转化底牌"), MoveToHand(ConvBattle, TEXT("CARD_STRIKE"), 0, ConvBase, Err));
	const uint64 DrawConv = FindInst(ConvBattle, 0, TEXT("SKILL_R5_DRAWCONV"));
	TestTrue(TEXT("转化意图"), ConvBattle.TrySetActiveSkillIntent(0, DrawConv, { ConvBase }, 0, Err));
	TestTrue(TEXT("提交转化"), ConvBattle.TryCommitActiveSkillIntent(0, Err));
	TestEqual(TEXT("转化来源"), ConvBattle.GetS28BState().LastUsageMode, EHeroKillUsageMode::Convert);
	TestFalse(TEXT("转化不触发妙计"), ConvBattle.GetS28BState().bLastMiaojiTriggered);
	TestTrue(TEXT("转化守恒"), ConvBattle.GetZones().VerifyConservation(Conserved));
	return true;
}
