// 版权与工程归属：HeroKill
// 职责：固化 Step 28B 第 4 轮反例：双闪防具独立机会、支付体力下限、妙计使用者与时点、仿用实际消费与结算。
// 依赖：HeroKillCore 与 UE AutomationTest。
// 生命周期边界：纯内存隔离夹具，禁止正式英雄 ID。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Effects/HeroKillJudgment.h"
#include "Misc/AutomationTest.h"

namespace HeroKillS28BR4Internal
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
		Def.LimitPerTurn = (FCString::Strcmp(Handler, TEXT("EFF_DEAL_DAMAGE")) == 0) ? 1 : 0;
		Def.bEnabled = true;
		FHeroKillEffectSpec Spec;
		Spec.HandlerId = Handler;
		if (Key) Spec.Params.Add(Key, FHeroKillEffectParamValue::MakeInt(Val));
		Def.Effects.Add(Spec);
		return Def;
	}

	FHeroKillSkillDefinition MakeSkill(const FString& Id, EHeroKillSkillTriggerMode Mode, const TCHAR* Handler, EHeroKillSkillDefSource Source = EHeroKillSkillDefSource::Innate)
	{
		FHeroKillSkillDefinition Def;
		Def.SkillId = Id;
		Def.Name = Id;
		Def.TriggerMode = Mode;
		Def.SourceCategory = Source;
		Def.TargetRule = TEXT("Self");
		Def.bEnabled = true;
		FHeroKillEffectSpec Spec;
		Spec.HandlerId = Handler;
		Def.Effects.Add(Spec);
		Def.EffectHandlerIds.Add(Handler);
		return Def;
	}

	FHeroKillBattleStartRequest MakeReq(uint64 Id, EHeroKillCardSuit Suit)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = Id;
		Req.RuleSetId = TEXT("R1");
		Req.ContentVersion = TEXT("0.2.0");
		Req.BattleSeed = 28024ULL;
		Req.OpeningCardsPerSeat = 3;
		Req.DrawPerTurn = 2;
		Req.HandLimitOverride = 10;
		Req.LoadoutMode = EHeroKillLoadoutMode::Official;

		FHeroKillCardDefinition Strike = MakeCard(TEXT("CARD_STRIKE"), EHeroKillCardCategory::Basic, TEXT("EFF_DEAL_DAMAGE"), TEXT("Damage"), 1);
		Strike.ResponseCardIds = { TEXT("CARD_DODGE") };
		Req.CardsById.Add(Strike.CardId, Strike);
		Req.CardsById.Add(TEXT("CARD_DODGE"), MakeCard(TEXT("CARD_DODGE"), EHeroKillCardCategory::Basic, TEXT("EFF_NONE")));
		FHeroKillCardDefinition Armor = MakeCard(TEXT("CARD_ARMOR"), EHeroKillCardCategory::Equipment, TEXT("EFF_NONE"));
		Armor.SubCategory = TEXT("Armor");
		Armor.GrantedSkillId = TEXT("SKILL_R4_ARMOR");
		Req.CardsById.Add(Armor.CardId, Armor);
		FHeroKillCardDefinition Draw = MakeCard(TEXT("CARD_DRAW"), EHeroKillCardCategory::Trick, TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1);
		Draw.SubCategory = TEXT("Instant");
		Draw.MinTargets = 0;
		Req.CardsById.Add(Draw.CardId, Draw);
		Req.CardsById.Add(TEXT("CARD_PEACH"), MakeCard(TEXT("CARD_PEACH"), EHeroKillCardCategory::Basic, TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1));

		Req.SkillsById.Add(TEXT("SKILL_R4_ARMOR"), MakeSkill(TEXT("SKILL_R4_ARMOR"), EHeroKillSkillTriggerMode::Passive, TEXT("EFF_ARMOR_JUDGE"), EHeroKillSkillDefSource::Equipment));
		Req.SkillsById.Add(TEXT("SKILL_R4_MIAOJI"), MakeSkill(TEXT("SKILL_R4_MIAOJI"), EHeroKillSkillTriggerMode::Passive, TEXT("EFF_MIAOJI_NATIVE")));
		FHeroKillSkillDefinition Pay = MakeSkill(TEXT("SKILL_R4_PAYHP"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_PAY_HP"));
		Req.SkillsById.Add(Pay.SkillId, Pay);
		FHeroKillSkillDefinition Imitate = MakeSkill(TEXT("SKILL_R4_IMITATE"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_JIANXIONG_IMITATE"));
		Imitate.Cost.CardCount = 1;
		Imitate.LimitPerTurn = 1;
		Req.SkillsById.Add(Imitate.SkillId, Imitate);

		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_R4");
		Deck.Name = TEXT("S28B 第4轮夹具牌表");
		Deck.Version = TEXT("1.0");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = true;
		auto Add = [&](const TCHAR* CardId, int32 Count)
		{
			FHeroKillDeckEntry E;
			E.CardId = CardId;
			E.Suit = Suit;
			FHeroKillCardRank::TryCreatePhysical(5, E.Rank);
			E.Count = Count;
			Deck.Entries.Add(E);
			Deck.ExpectedTotalCount += Count;
		};
		Add(TEXT("CARD_STRIKE"), 16);
		Add(TEXT("CARD_DODGE"), 12);
		Add(TEXT("CARD_ARMOR"), 2);
		Add(TEXT("CARD_DRAW"), 12);
		Add(TEXT("CARD_PEACH"), 8);
		Req.Deck = Deck;

		for (int32 Seat = 0; Seat < 3; ++Seat)
		{
			FHeroKillBattleSeatConfig S;
			S.Hero = MakeHero(FString::Printf(TEXT("H_R4_%d"), Seat));
			S.Faction = (Seat == 2) ? EHeroKillBattleFaction::Enemy : EHeroKillBattleFaction::Ally;
			S.bIsHuman = Seat == 0;
			if (Seat == 0) S.Hero.InnateSkillIds = { TEXT("SKILL_R4_MIAOJI"), TEXT("SKILL_R4_PAYHP"), TEXT("SKILL_R4_IMITATE") };
			if (Seat == 1) S.Hero.InnateSkillIds = { TEXT("SKILL_R4_MIAOJI") };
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

	bool DrainJudgment(FHeroKillBattle& Battle, FString& Err)
	{
		for (int32 Guard = 0; Guard < 16; ++Guard)
		{
			const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
			if (Open == nullptr) return true;
			if (Open->Kind != EHeroKillRequestKind::JudgmentBeforeCancel && Open->Kind != EHeroKillRequestKind::JudgmentModify)
			{
				return true;
			}
			if (!Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err)) return false;
		}
		return false;
	}

	bool EquipArmor(FHeroKillBattle& Battle, FString& Err)
	{
		int32 ArmorId = 0;
		return MoveToHand(Battle, TEXT("CARD_ARMOR"), 1, ArmorId, Err)
			&& FHeroKillBattleTestAccessor::TryArrangeCards(
				Battle, { ArmorId }, FHeroKillCardLocation::MakeHand(1),
				FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Armor), Err);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR4ArmorOpportunityTest, "HeroKill.S28B.ReviewR4.ArmorIndependentDodgeOpportunity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BR4ArmorOpportunityTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BR4Internal;
	FString Err;
	FHeroKillBattle Battle;
	if (!TestTrue(TEXT("红桃开局"), Battle.TryStart(MakeReq(28601ULL, EHeroKillCardSuit::Heart), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
	TestTrue(TEXT("装备防具"), EquipArmor(Battle, Err));
	int32 StrikeId = 0;
	TestTrue(TEXT("杀"), MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, StrikeId, Err));
	TestTrue(TEXT("出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, StrikeId, { 1 }, Err));
	FHeroKillBattleTestAccessor::SetRequiredDefendCountForTest(Battle, 2);
	FHeroKillResponse First = MakeResp(Battle, TEXT("Defend"));
	First.SourceInstanceId = FindInst(Battle, 1, TEXT("SKILL_R4_ARMOR"));
	TestTrue(TEXT("第一闪防具判定"), Battle.TrySubmitResponse(First, Err));
	TestTrue(TEXT("放行第一判"), DrainJudgment(Battle, Err));
	TestEqual(TEXT("红桃判定成功"), Battle.GetLastJudgmentStatus(), static_cast<uint8>(EHeroKillJudgmentStatus::Success));
	TestTrue(TEXT("进入第二闪"), Battle.GetOpenRequest() && Battle.GetOpenRequest()->Kind == EHeroKillRequestKind::StrikeDefend);
	FHeroKillResponse Second = MakeResp(Battle, TEXT("Defend"));
	Second.SourceInstanceId = FindInst(Battle, 1, TEXT("SKILL_R4_ARMOR"));
	TestTrue(TEXT("第二闪可再次防具判定"), Battle.TrySubmitResponse(Second, Err));
	TestTrue(TEXT("放行第二判"), DrainJudgment(Battle, Err));
	TestFalse(TEXT("双判成功后进攻结束"), Battle.GetOpenRequest() && Battle.GetOpenRequest()->Kind == EHeroKillRequestKind::StrikeDefend);

	FHeroKillBattle FailThenDodge;
	if (!TestTrue(TEXT("黑桃开局"), FailThenDodge.TryStart(MakeReq(28602ULL, EHeroKillCardSuit::Spade), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(FailThenDodge, Err))) { AddError(Err); return false; }
	TestTrue(TEXT("装备防具"), EquipArmor(FailThenDodge, Err));
	int32 Strike2 = 0, Dodge = 0;
	TestTrue(TEXT("杀"), MoveToHand(FailThenDodge, TEXT("CARD_STRIKE"), 0, Strike2, Err));
	TestTrue(TEXT("闪"), MoveToHand(FailThenDodge, TEXT("CARD_DODGE"), 1, Dodge, Err));
	TestTrue(TEXT("出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(FailThenDodge, 0, Strike2, { 1 }, Err));
	FHeroKillBattleTestAccessor::SetRequiredDefendCountForTest(FailThenDodge, 2);
	FHeroKillResponse FailArmor = MakeResp(FailThenDodge, TEXT("Defend"));
	FailArmor.SourceInstanceId = FindInst(FailThenDodge, 1, TEXT("SKILL_R4_ARMOR"));
	TestTrue(TEXT("第一机会判定"), FailThenDodge.TrySubmitResponse(FailArmor, Err));
	TestTrue(TEXT("放行失败判定"), DrainJudgment(FailThenDodge, Err));
	TestTrue(TEXT("失败后仍待防御"), FailThenDodge.GetOpenRequest() && FailThenDodge.GetOpenRequest()->Kind == EHeroKillRequestKind::StrikeDefend);
	FHeroKillResponse Retry = MakeResp(FailThenDodge, TEXT("Defend"));
	Retry.SourceInstanceId = FindInst(FailThenDodge, 1, TEXT("SKILL_R4_ARMOR"));
	TestFalse(TEXT("失败后同一机会不可重判"), FailThenDodge.TrySubmitResponse(Retry, Err));
	TestTrue(TEXT("改交实体闪"), FailThenDodge.TrySubmitResponse(MakeResp(FailThenDodge, TEXT("Defend"), Dodge), Err));
	TestTrue(TEXT("进入第二闪"), FailThenDodge.GetOpenRequest() && FailThenDodge.GetOpenRequest()->Kind == EHeroKillRequestKind::StrikeDefend);
	FHeroKillResponse SecondChance = MakeResp(FailThenDodge, TEXT("Defend"));
	SecondChance.SourceInstanceId = FindInst(FailThenDodge, 1, TEXT("SKILL_R4_ARMOR"));
	TestTrue(TEXT("第二机会可再判定"), FailThenDodge.TrySubmitResponse(SecondChance, Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR4PayMiaojiImitateTest, "HeroKill.S28B.ReviewR4.PayHpMiaojiImitateSettlement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BR4PayMiaojiImitateTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BR4Internal;
	FString Err;

	FHeroKillBattle PayBattle;
	if (!TestTrue(TEXT("支付开局"), PayBattle.TryStart(MakeReq(28603ULL, EHeroKillCardSuit::Heart), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(PayBattle, Err))) { AddError(Err); return false; }
	const uint64 PayId = FindInst(PayBattle, 0, TEXT("SKILL_R4_PAYHP"));
	TestTrue(TEXT("压到 1 血"), FHeroKillBattleTestAccessor::TrySetSeatHp(PayBattle, 0, 1, Err));
	TestTrue(TEXT("1 血意图"), PayBattle.TrySetActiveSkillIntent(0, PayId, {}, 0, Err));
	TestFalse(TEXT("1 血支付拒绝"), PayBattle.TryCommitActiveSkillIntent(0, Err));
	TestEqual(TEXT("拒绝后体力不变"), PayBattle.FindPlayer(0)->CurrentHp, 1);
	TestTrue(TEXT("压到 2 血"), FHeroKillBattleTestAccessor::TrySetSeatHp(PayBattle, 0, 2, Err));
	TestTrue(TEXT("2 血意图"), PayBattle.TrySetActiveSkillIntent(0, PayId, {}, 0, Err));
	TestTrue(TEXT("2 血支付成功"), PayBattle.TryCommitActiveSkillIntent(0, Err));
	TestEqual(TEXT("支付后剩 1 血"), PayBattle.FindPlayer(0)->CurrentHp, 1);
	TestEqual(TEXT("支付分类"), PayBattle.GetS28BState().LastVitalityKind, FString(TEXT("PayHp")));
	TestFalse(TEXT("成功后意图不可重放"), PayBattle.TryCommitActiveSkillIntent(0, Err));

	FHeroKillBattle Miaoji;
	if (!TestTrue(TEXT("妙计开局"), Miaoji.TryStart(MakeReq(28604ULL, EHeroKillCardSuit::Heart), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(Miaoji, Err))) { AddError(Err); return false; }
	const int32 Seat1Before = Miaoji.GetZones().GetHandCards(1).Num();
	int32 DrawCard = 0, TopMark = 0;
	TestTrue(TEXT("原生锦囊"), MoveToHand(Miaoji, TEXT("CARD_DRAW"), 0, DrawCard, Err));
	TestTrue(TEXT("标记牌顶"), MoveToHand(Miaoji, TEXT("CARD_PEACH"), 0, TopMark, Err));
	TestTrue(TEXT("桃放到牌顶"), FHeroKillBattleTestAccessor::TryMoveCardsWithReasonForTest(
		Miaoji, { TopMark }, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeDrawPile(), TEXT("ArrangeTop"), Err));
	TestTrue(TEXT("打出原生锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(Miaoji, 0, DrawCard, {}, Err));
	TestTrue(TEXT("妙计已触发"), Miaoji.GetS28BState().bLastMiaojiTriggered);
	TestEqual(TEXT("妙计只给使用者"), Miaoji.GetS28BState().LastMiaojiSeat, 0);
	TestTrue(TEXT("使用者拿到牌顶桃"), Miaoji.GetZones().GetHandCards(0).Contains(TopMark));
	TestEqual(TEXT("其他妙计持有者手牌不变"), Miaoji.GetZones().GetHandCards(1).Num(), Seat1Before);

	FHeroKillBattle ImitateBattle;
	if (!TestTrue(TEXT("仿用开局"), ImitateBattle.TryStart(MakeReq(28605ULL, EHeroKillCardSuit::Heart), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(ImitateBattle, Err))) { AddError(Err); return false; }
	const uint64 ImitateId = FindInst(ImitateBattle, 0, TEXT("SKILL_R4_IMITATE"));
	int32 EarlyBase = 0;
	TestTrue(TEXT("无记录底牌"), MoveToHand(ImitateBattle, TEXT("CARD_PEACH"), 0, EarlyBase, Err));
	TestTrue(TEXT("无记录意图"), ImitateBattle.TrySetActiveSkillIntent(0, ImitateId, { EarlyBase }, 0, Err));
	TestFalse(TEXT("无可仿记录拒绝"), ImitateBattle.TryCommitActiveSkillIntent(0, Err));
	TestTrue(TEXT("取消意图"), ImitateBattle.TryCancelActiveSkillIntent(0, Err));

	int32 NativeDraw = 0;
	TestTrue(TEXT("先打原生锦囊"), MoveToHand(ImitateBattle, TEXT("CARD_DRAW"), 0, NativeDraw, Err));
	TestTrue(TEXT("原生结算"), FHeroKillCardPlayDispatcher::TryPlayCard(ImitateBattle, 0, NativeDraw, {}, Err));
	int32 ImitateBase = 0;
	TestTrue(TEXT("仿用新底牌"), MoveToHand(ImitateBattle, TEXT("CARD_PEACH"), 0, ImitateBase, Err));
	const int32 HandBefore = ImitateBattle.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("仿用意意图"), ImitateBattle.TrySetActiveSkillIntent(0, ImitateId, { ImitateBase }, 0, Err));
	TestTrue(TEXT("提交仿用"), ImitateBattle.TryCommitActiveSkillIntent(0, Err));
	TestFalse(TEXT("仿用底牌已离开手牌"), ImitateBattle.GetZones().GetHandCards(0).Contains(ImitateBase));
	TestTrue(TEXT("仿用底牌进入弃牌堆"), ImitateBattle.GetZones().GetDiscardPile().Contains(ImitateBase));
	TestEqual(TEXT("仿用记为 Imitate"), ImitateBattle.GetS28BState().LastUsageMode, EHeroKillUsageMode::Imitate);
	TestTrue(TEXT("仿用触发妙计"), ImitateBattle.GetS28BState().bLastMiaojiTriggered);
	TestFalse(TEXT("旧意图重投失败"), ImitateBattle.TryCommitActiveSkillIntent(0, Err));
	TestTrue(TEXT("重投不增牌"), ImitateBattle.GetZones().GetHandCards(0).Num() != HandBefore + 3);
	FString Conserved;
	TestTrue(TEXT("仿用后守恒"), ImitateBattle.GetZones().VerifyConservation(Conserved));
	return true;
}
