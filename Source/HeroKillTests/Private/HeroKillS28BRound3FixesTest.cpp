// 版权与工程归属：HeroKill
// 职责：固化 Step 28B 第 3 轮反例：防具判定失败、转化颜色限制、舍身双堆耗尽、驭人强运、狼牙多目标与来源分类。
// 依赖：HeroKillCore 与 UE AutomationTest。
// 生命周期边界：纯内存隔离夹具，禁止正式英雄 ID。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Effects/HeroKillJudgment.h"
#include "Misc/AutomationTest.h"
#include "Skills/HeroKillSkillInteraction.h"

namespace HeroKillS28BR3Internal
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

	FHeroKillBattleStartRequest MakeReq(uint64 Id, EHeroKillCardSuit Suit = EHeroKillCardSuit::Heart)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = Id;
		Req.RuleSetId = TEXT("R1");
		Req.ContentVersion = TEXT("0.2.0");
		Req.BattleSeed = 28023ULL;
		Req.OpeningCardsPerSeat = 3;
		Req.DrawPerTurn = 2;
		Req.HandLimitOverride = 10;
		Req.LoadoutMode = EHeroKillLoadoutMode::Official;

		FHeroKillCardDefinition Strike = MakeCard(TEXT("CARD_STRIKE"), EHeroKillCardCategory::Basic, TEXT("EFF_DEAL_DAMAGE"), TEXT("Damage"), 1);
		Strike.ResponseCardIds = { TEXT("CARD_DODGE") };
		Req.CardsById.Add(Strike.CardId, Strike);
		Req.CardsById.Add(TEXT("CARD_DODGE"), MakeCard(TEXT("CARD_DODGE"), EHeroKillCardCategory::Basic, TEXT("EFF_NONE")));
		Req.CardsById.Add(TEXT("CARD_PEACH"), MakeCard(TEXT("CARD_PEACH"), EHeroKillCardCategory::Basic, TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1));
		FHeroKillCardDefinition Armor = MakeCard(TEXT("CARD_ARMOR"), EHeroKillCardCategory::Equipment, TEXT("EFF_NONE"));
		Armor.SubCategory = TEXT("Armor");
		Armor.GrantedSkillId = TEXT("SKILL_R3_ARMOR");
		Req.CardsById.Add(Armor.CardId, Armor);
		FHeroKillCardDefinition Wolf = MakeCard(TEXT("CARD_WOLF"), EHeroKillCardCategory::Equipment, TEXT("EFF_STAT_EMPTY_HAND_MULTI"));
		Wolf.SubCategory = TEXT("Weapon");
		Wolf.Effects[0].Params.Add(TEXT("MaxTargets"), FHeroKillEffectParamValue::MakeInt(3));
		Req.CardsById.Add(Wolf.CardId, Wolf);
		FHeroKillCardDefinition Draw = MakeCard(TEXT("CARD_DRAW"), EHeroKillCardCategory::Trick, TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1);
		Draw.SubCategory = TEXT("Instant");
		Draw.MinTargets = 0;
		Req.CardsById.Add(Draw.CardId, Draw);

		Req.SkillsById.Add(TEXT("SKILL_R3_ARMOR"), MakeSkill(TEXT("SKILL_R3_ARMOR"), EHeroKillSkillTriggerMode::Passive, TEXT("EFF_ARMOR_JUDGE"), EHeroKillSkillDefSource::Equipment));
		Req.SkillsById.Add(TEXT("SKILL_R3_FAREWELL"), MakeSkill(TEXT("SKILL_R3_FAREWELL"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("EFF_DYING_FAREWELL")));
		Req.SkillsById.Add(TEXT("SKILL_R3_LUCKY"), MakeSkill(TEXT("SKILL_R3_LUCKY"), EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("EFF_HAND_EMPTY_DRAW")));
		Req.SkillsById.Add(TEXT("SKILL_R3_MIAOJI"), MakeSkill(TEXT("SKILL_R3_MIAOJI"), EHeroKillSkillTriggerMode::Passive, TEXT("EFF_MIAOJI_NATIVE")));
		Req.SkillsById.Add(TEXT("SKILL_R3_PAYHP"), MakeSkill(TEXT("SKILL_R3_PAYHP"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_PAY_HP")));
		FHeroKillSkillDefinition Imitate = MakeSkill(TEXT("SKILL_R3_IMITATE"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_JIANXIONG_IMITATE"));
		Imitate.Cost.CardCount = 1;
		Req.SkillsById.Add(Imitate.SkillId, Imitate);
		FHeroKillSkillDefinition DodgeConv = MakeSkill(TEXT("SKILL_R3_DODGECONV"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_VIRTUAL_CARD_CONVERT"));
		DodgeConv.Cost.CardCount = 1;
		DodgeConv.Cost.bHasRequiredColor = true;
		DodgeConv.Cost.RequiredColor = EHeroKillCardColor::Black;
		DodgeConv.Effects[0].Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DODGE")));
		Req.SkillsById.Add(DodgeConv.SkillId, DodgeConv);
		FHeroKillSkillDefinition DrawConv = MakeSkill(TEXT("SKILL_R3_DRAWCONV"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_VIRTUAL_CARD_CONVERT"));
		DrawConv.Cost.CardCount = 1;
		DrawConv.Effects[0].Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DRAW")));
		Req.SkillsById.Add(DrawConv.SkillId, DrawConv);

		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_R3");
		Deck.Name = TEXT("S28B 第3轮夹具牌表");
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
		Add(TEXT("CARD_STRIKE"), 20);
		Add(TEXT("CARD_DODGE"), 16);
		Add(TEXT("CARD_PEACH"), 10);
		Add(TEXT("CARD_ARMOR"), 2);
		Add(TEXT("CARD_WOLF"), 2);
		Add(TEXT("CARD_DRAW"), 10);
		Req.Deck = Deck;

		for (int32 Seat = 0; Seat < 3; ++Seat)
		{
			FHeroKillBattleSeatConfig S;
			S.Hero = MakeHero(FString::Printf(TEXT("H_R3_%d"), Seat));
			S.Faction = (Seat == 2) ? EHeroKillBattleFaction::Enemy : EHeroKillBattleFaction::Ally;
			S.bIsHuman = Seat == 0;
			if (Seat == 0) S.Hero.InnateSkillIds = { TEXT("SKILL_R3_LUCKY"), TEXT("SKILL_R3_MIAOJI"), TEXT("SKILL_R3_PAYHP"), TEXT("SKILL_R3_IMITATE"), TEXT("SKILL_R3_DRAWCONV") };
			if (Seat == 1) S.Hero.InnateSkillIds = { TEXT("SKILL_R3_FAREWELL"), TEXT("SKILL_R3_DODGECONV"), TEXT("SKILL_R3_LUCKY") };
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
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR3ArmorConvertTest, "HeroKill.S28B.ReviewR3.ArmorFailAndConvertColor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BR3ArmorConvertTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BR3Internal;
	FString Err;
	FHeroKillBattle Battle;
	if (!TestTrue(TEXT("黑桃开局"), Battle.TryStart(MakeReq(28501ULL, EHeroKillCardSuit::Spade), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
	int32 ArmorId = 0, StrikeId = 0;
	TestTrue(TEXT("防具"), MoveToHand(Battle, TEXT("CARD_ARMOR"), 1, ArmorId, Err));
	TestTrue(TEXT("装备防具"), FHeroKillBattleTestAccessor::TryArrangeCards(
		Battle, { ArmorId }, FHeroKillCardLocation::MakeHand(1),
		FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Armor), Err));
	TestTrue(TEXT("杀"), MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, StrikeId, Err));
	TestTrue(TEXT("出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, StrikeId, { 1 }, Err));
	FHeroKillResponse Armor = MakeResp(Battle, TEXT("Defend"));
	Armor.SourceInstanceId = FindInst(Battle, 1, TEXT("SKILL_R3_ARMOR"));
	TestTrue(TEXT("启动防具判定"), Battle.TrySubmitResponse(Armor, Err));
	TestTrue(TEXT("放行判定"), DrainJudgment(Battle, Err));
	TestEqual(TEXT("黑桃判定失败"), Battle.GetLastJudgmentStatus(), static_cast<uint8>(EHeroKillJudgmentStatus::Fail));
	TestTrue(TEXT("判定失败后恢复防御窗口"), Battle.GetOpenRequest() && Battle.GetOpenRequest()->Kind == EHeroKillRequestKind::StrikeDefend);
	FHeroKillResponse RetryArmor = MakeResp(Battle, TEXT("Defend"));
	RetryArmor.SourceInstanceId = FindInst(Battle, 1, TEXT("SKILL_R3_ARMOR"));
	TestFalse(TEXT("同一机会不可重判"), Battle.TrySubmitResponse(RetryArmor, Err));
	TestTrue(TEXT("失败后仍可交闪或放弃"), Battle.GetOpenRequest() && Battle.GetOpenRequest()->bOpen);
	TestTrue(TEXT("放弃防御"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));

	FHeroKillBattle Conv;
	if (!TestTrue(TEXT("转化开局"), Conv.TryStart(MakeReq(28502ULL, EHeroKillCardSuit::Heart), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("转化出牌"), EnterPlay(Conv, Err))) { AddError(Err); return false; }
	int32 Strike2 = 0, RedBase = 0;
	TestTrue(TEXT("杀"), MoveToHand(Conv, TEXT("CARD_STRIKE"), 0, Strike2, Err));
	TestTrue(TEXT("红桃底牌"), MoveToHand(Conv, TEXT("CARD_STRIKE"), 1, RedBase, Err));
	TestTrue(TEXT("出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Conv, 0, Strike2, { 1 }, Err));
	const uint64 Seq = Conv.GetOpenRequest()->RequestSeq;
	FHeroKillResponse Bad = MakeResp(Conv, TEXT("Defend"), RedBase);
	Bad.UsageMode = EHeroKillUsageMode::Convert;
	Bad.SourceInstanceId = FindInst(Conv, 1, TEXT("SKILL_R3_DODGECONV"));
	TestFalse(TEXT("红桃不能满足黑色转化"), Conv.TrySubmitResponse(Bad, Err));
	TestTrue(TEXT("非法转化后原序号可重试"), Conv.GetOpenRequest() && Conv.GetOpenRequest()->RequestSeq == Seq);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR3SheshenEmptyTest, "HeroKill.S28B.ReviewR3.SheshenExhaustedNoFault",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BR3SheshenEmptyTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BR3Internal;
	FString Err;
	FHeroKillBattle Battle;
	if (!TestTrue(TEXT("开局"), Battle.TryStart(MakeReq(28503ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
	TArray<int32> Pile = Battle.GetZones().GetDrawPile();
	if (Pile.Num() > 0)
	{
		TestTrue(TEXT("摸牌堆全部移到座位2"), FHeroKillBattleTestAccessor::TryArrangeCards(
			Battle, Pile, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(2), Err));
	}
	TestEqual(TEXT("弃牌堆为空"), Battle.GetZones().GetDiscardPile().Num(), 0);
	TestTrue(TEXT("双堆耗尽舍身"), FHeroKillSkillInteraction::TryBeginSheshen(Battle, 0, 1, Err));
	TestFalse(TEXT("零张摸牌不故障"), Battle.IsInternalFaulted());
	TestTrue(TEXT("零张摸牌不挂起分配"), Battle.GetOpenRequest() == nullptr);
	FString Conserved;
	TestTrue(TEXT("守恒"), Battle.GetZones().VerifyConservation(Conserved));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR3AcceptanceTest, "HeroKill.S28B.ReviewR3.YuRenWolfMiaojiPayHp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BR3AcceptanceTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BR3Internal;
	FString Err;

	FHeroKillBattle YuRen;
	if (!TestTrue(TEXT("驭人开局"), YuRen.TryStart(MakeReq(28504ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("驭人出牌"), EnterPlay(YuRen, Err))) { AddError(Err); return false; }
	TArray<int32> Hand0 = YuRen.GetZones().GetHandCards(0);
	TestTrue(TEXT("驭人整批弃空"), FHeroKillBattleTestAccessor::TryMoveCardsWithReasonForTest(
		YuRen, Hand0, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeDiscardPile(), TEXT("YuRenDiscard"), Err));
	TestEqual(TEXT("驭人弃空后强运恰好摸 2"), YuRen.GetZones().GetHandCards(0).Num(), 2);
	TArray<int32> AfterLucky = YuRen.GetZones().GetHandCards(0);
	TestTrue(TEXT("图强后续摸牌"), FHeroKillBattleTestAccessor::TryMoveCardsWithReasonForTest(
		YuRen, AfterLucky, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeDiscardPile(), TEXT("TuQiangDraw"), Err));
	TestEqual(TEXT("图强原因不重复派发强运"), YuRen.GetZones().GetHandCards(0).Num(), 0);

	FHeroKillBattle Wolf;
	if (!TestTrue(TEXT("狼牙开局"), Wolf.TryStart(MakeReq(28505ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("狼牙出牌"), EnterPlay(Wolf, Err))) { AddError(Err); return false; }
	int32 WolfId = 0, WolfStrike = 0;
	TestTrue(TEXT("狼牙入手"), MoveToHand(Wolf, TEXT("CARD_WOLF"), 0, WolfId, Err));
	TestTrue(TEXT("装备狼牙"), FHeroKillBattleTestAccessor::TryArrangeCards(
		Wolf, { WolfId }, FHeroKillCardLocation::MakeHand(0),
		FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
	TArray<int32> ActorHand = Wolf.GetZones().GetHandCards(0);
	if (ActorHand.Num() > 0)
	{
		TestTrue(TEXT("疏财式清空以避免强运干扰狼牙空手判定"), FHeroKillBattleTestAccessor::TryMoveCardsWithReasonForTest(
			Wolf, ActorHand, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeHand(1), TEXT("ShuCaiGive"), Err));
	}
	TestTrue(TEXT("最后一张杀"), MoveToHand(Wolf, TEXT("CARD_STRIKE"), 0, WolfStrike, Err));
	TestEqual(TEXT("出杀前仅一张手牌"), Wolf.GetZones().GetHandCards(0).Num(), 1);
	if (!TestTrue(TEXT("空手多目标出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Wolf, 0, WolfStrike, { 1, 2 }, Err)))
	{
		AddError(Err);
		return false;
	}
	TestEqual(TEXT("狼牙锁定两个目标"), Wolf.GetS28BState().LastLockedStrikeTargets.Num(), 2);
	TestTrue(TEXT("强运后仍结算锁定目标"), Wolf.GetOpenRequest() && Wolf.GetOpenRequest()->Kind == EHeroKillRequestKind::StrikeDefend);

	FHeroKillBattle Lucky;
	if (!TestTrue(TEXT("强运开局"), Lucky.TryStart(MakeReq(28506ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("强运出牌"), EnterPlay(Lucky, Err))) { AddError(Err); return false; }
	int32 StrikeL = 0, DodgeL = 0, TopDodge = 0;
	TestTrue(TEXT("杀"), MoveToHand(Lucky, TEXT("CARD_STRIKE"), 0, StrikeL, Err));
	TestTrue(TEXT("仅留一闪"), MoveToHand(Lucky, TEXT("CARD_DODGE"), 1, DodgeL, Err));
	TArray<int32> DefHand = Lucky.GetZones().GetHandCards(1);
	for (const int32 CardId : DefHand)
	{
		if (CardId != DodgeL)
		{
			FHeroKillBattleTestAccessor::TryArrangeCards(
				Lucky, { CardId }, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeDiscardPile(), Err);
		}
	}
	TestTrue(TEXT("牌顶闪"), MoveToHand(Lucky, TEXT("CARD_DODGE"), 0, TopDodge, Err));
	TestTrue(TEXT("闪放到牌顶"), FHeroKillBattleTestAccessor::TryMoveCardsWithReasonForTest(
		Lucky, { TopDodge }, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeDrawPile(), TEXT("ArrangeTop"), Err));
	TestTrue(TEXT("出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Lucky, 0, StrikeL, { 1 }, Err));
	FHeroKillBattleTestAccessor::SetRequiredDefendCountForTest(Lucky, 2);
	TestTrue(TEXT("第一闪"), Lucky.TrySubmitResponse(MakeResp(Lucky, TEXT("Defend"), DodgeL), Err));
	TestTrue(TEXT("强运摸到牌顶闪"), Lucky.GetZones().GetHandCards(1).Contains(TopDodge));
	TestTrue(TEXT("第二闪使用强运摸到的牌"), Lucky.TrySubmitResponse(MakeResp(Lucky, TEXT("Defend"), TopDodge), Err));

	FHeroKillBattle Native;
	if (!TestTrue(TEXT("妙计开局"), Native.TryStart(MakeReq(28507ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("妙计出牌"), EnterPlay(Native, Err))) { AddError(Err); return false; }
	int32 DrawCard = 0;
	TestTrue(TEXT("原生锦囊"), MoveToHand(Native, TEXT("CARD_DRAW"), 0, DrawCard, Err));
	const int32 HandBeforeNative = Native.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("打出原生非延时锦囊"), FHeroKillCardPlayDispatcher::TryPlayCard(Native, 0, DrawCard, {}, Err));
	TestEqual(TEXT("B414 原生"), Native.GetS28BState().LastUsageMode, EHeroKillUsageMode::Native);
	TestTrue(TEXT("原生锦囊触发妙计"), Native.GetS28BState().bLastMiaojiTriggered);
	(void)HandBeforeNative;

	int32 ConvBase = 0;
	TestTrue(TEXT("转化底牌"), MoveToHand(Native, TEXT("CARD_STRIKE"), 0, ConvBase, Err));
	const uint64 DrawConv = FindInst(Native, 0, TEXT("SKILL_R3_DRAWCONV"));
	TestTrue(TEXT("转化锦囊意图"), Native.TrySetActiveSkillIntent(0, DrawConv, { ConvBase }, 0, Err));
	TestTrue(TEXT("提交转化锦囊"), Native.TryCommitActiveSkillIntent(0, Err));
	TestEqual(TEXT("B414 转化"), Native.GetS28BState().LastUsageMode, EHeroKillUsageMode::Convert);
	TestFalse(TEXT("普通转化不触发妙计"), Native.GetS28BState().bLastMiaojiTriggered);
	while (Native.GetOpenRequest() != nullptr)
	{
		TestTrue(TEXT("排空转化后挂起"), Native.TrySubmitResponse(MakeResp(Native, TEXT("Pass")), Err));
	}

	int32 ImitateCard = 0;
	TestTrue(TEXT("仿用底牌"), MoveToHand(Native, TEXT("CARD_DRAW"), 0, ImitateCard, Err));
	const uint64 ImitateId = FindInst(Native, 0, TEXT("SKILL_R3_IMITATE"));
	if (!TestTrue(TEXT("仿用意图"), Native.TrySetActiveSkillIntent(0, ImitateId, { ImitateCard }, 0, Err)))
	{
		AddError(Err);
		return false;
	}
	if (!TestTrue(TEXT("提交仿用"), Native.TryCommitActiveSkillIntent(0, Err)))
	{
		AddError(Err);
		return false;
	}
	TestEqual(TEXT("B414 仿用"), Native.GetS28BState().LastUsageMode, EHeroKillUsageMode::Imitate);
	TestTrue(TEXT("奸雄仿用触发妙计"), Native.GetS28BState().bLastMiaojiTriggered);

	const uint64 PayId = FindInst(Native, 0, TEXT("SKILL_R3_PAYHP"));
	const int32 HpBefore = Native.FindPlayer(0)->CurrentHp;
	TestTrue(TEXT("支付体力意图"), Native.TrySetActiveSkillIntent(0, PayId, {}, 0, Err));
	TestTrue(TEXT("支付体力"), Native.TryCommitActiveSkillIntent(0, Err));
	TestEqual(TEXT("支付体力分类"), Native.GetS28BState().LastVitalityKind, FString(TEXT("PayHp")));
	TestEqual(TEXT("支付后体力减 1"), Native.FindPlayer(0)->CurrentHp, HpBefore - 1);
	return true;
}
