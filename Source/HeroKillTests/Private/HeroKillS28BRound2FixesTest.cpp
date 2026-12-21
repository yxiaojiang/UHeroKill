// 版权与工程归属：HeroKill
// 职责：固化 Step 28B 第 2 轮五个失败反例，并补齐统一响应、终局诀别、舍身回收与来源分类验收。
// 依赖：HeroKillCore 与 UE AutomationTest。
// 生命周期边界：纯内存隔离夹具，禁止正式英雄 ID。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Decks/HeroKillHandEmptyFacts.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Events/HeroKillObserverView.h"
#include "Misc/AutomationTest.h"
#include "Skills/HeroKillSkillInteraction.h"

namespace HeroKillS28BR2Internal
{
	FHeroKillHeroDefinition MakeHero(const FString& Id, EHeroKillGender Gender = EHeroKillGender::Male)
	{
		FHeroKillHeroDefinition Hero;
		Hero.HeroId = Id;
		Hero.Name = Id;
		Hero.Gender = Gender;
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
		Def.TargetRule = TEXT("Other");
		Def.bEnabled = true;
		FHeroKillEffectSpec Spec;
		Spec.HandlerId = Handler;
		Def.Effects.Add(Spec);
		Def.EffectHandlerIds.Add(Handler);
		return Def;
	}

	FHeroKillBattleStartRequest MakeReq(uint64 Id)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = Id;
		Req.RuleSetId = TEXT("R1");
		Req.ContentVersion = TEXT("0.2.0");
		Req.BattleSeed = 28022ULL;
		Req.OpeningCardsPerSeat = 3;
		Req.DrawPerTurn = 2;
		Req.HandLimitOverride = 10;
		Req.LoadoutMode = EHeroKillLoadoutMode::Official;

		FHeroKillCardDefinition Strike = MakeCard(TEXT("CARD_STRIKE"), EHeroKillCardCategory::Basic, TEXT("EFF_DEAL_DAMAGE"), TEXT("Damage"), 1);
		Strike.ResponseCardIds = { TEXT("CARD_DODGE") };
		Req.CardsById.Add(Strike.CardId, Strike);
		FHeroKillCardDefinition Dodge = MakeCard(TEXT("CARD_DODGE"), EHeroKillCardCategory::Basic, TEXT("EFF_NONE"));
		Dodge.Timing = TEXT("Response");
		Req.CardsById.Add(Dodge.CardId, Dodge);
		Req.CardsById.Add(TEXT("CARD_PEACH"), MakeCard(TEXT("CARD_PEACH"), EHeroKillCardCategory::Basic, TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1));
		FHeroKillCardDefinition Tally = MakeCard(TEXT("CARD_TALLY"), EHeroKillCardCategory::Equipment, TEXT("EFF_STAT_UNLIMITED_STRIKE"));
		Tally.SubCategory = TEXT("Weapon");
		Req.CardsById.Add(Tally.CardId, Tally);
		FHeroKillCardDefinition Armor = MakeCard(TEXT("CARD_ARMOR"), EHeroKillCardCategory::Equipment, TEXT("EFF_NONE"));
		Armor.SubCategory = TEXT("Armor");
		Armor.GrantedSkillId = TEXT("SKILL_R2_ARMOR");
		Req.CardsById.Add(Armor.CardId, Armor);
		FHeroKillCardDefinition Wolf = MakeCard(TEXT("CARD_WOLF"), EHeroKillCardCategory::Equipment, TEXT("EFF_STAT_ATTACK_RANGE"), TEXT("AttackRange"), 3);
		Wolf.SubCategory = TEXT("Weapon");
		Req.CardsById.Add(Wolf.CardId, Wolf);
		Req.CardsById.Add(TEXT("CARD_DUEL"), MakeCard(TEXT("CARD_DUEL"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE")));
		Req.CardsById.Add(TEXT("CARD_HARVEST"), MakeCard(TEXT("CARD_HARVEST"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE")));
		Req.CardsById.Add(TEXT("CARD_DRAW"), MakeCard(TEXT("CARD_DRAW"), EHeroKillCardCategory::Trick, TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));

		Req.SkillsById.Add(TEXT("SKILL_R2_FAREWELL"), MakeSkill(TEXT("SKILL_R2_FAREWELL"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("EFF_DYING_FAREWELL")));
		Req.SkillsById.Add(TEXT("SKILL_R2_REVIVE"), MakeSkill(TEXT("SKILL_R2_REVIVE"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("EFF_DYING_REVIVE")));
		Req.SkillsById.Add(TEXT("SKILL_R2_POISON"), MakeSkill(TEXT("SKILL_R2_POISON"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("EFF_DYING_POISON")));
		Req.SkillsById.Add(TEXT("SKILL_R2_LUCKY"), MakeSkill(TEXT("SKILL_R2_LUCKY"), EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("EFF_HAND_EMPTY_DRAW")));
		Req.SkillsById.Add(TEXT("SKILL_R2_GONGXIN"), MakeSkill(TEXT("SKILL_R2_GONGXIN"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_GONGXIN")));
		Req.SkillsById.Add(TEXT("SKILL_R2_ARMOR"), MakeSkill(TEXT("SKILL_R2_ARMOR"), EHeroKillSkillTriggerMode::Passive, TEXT("EFF_ARMOR_JUDGE"), EHeroKillSkillDefSource::Equipment));
		FHeroKillSkillDefinition DodgeConv = MakeSkill(TEXT("SKILL_R2_DODGECONV"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_VIRTUAL_CARD_CONVERT"));
		DodgeConv.Cost.CardCount = 1;
		DodgeConv.Effects[0].Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DODGE")));
		Req.SkillsById.Add(DodgeConv.SkillId, DodgeConv);
		FHeroKillSkillDefinition DrawConv = MakeSkill(TEXT("SKILL_R2_DRAWCONV"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_VIRTUAL_CARD_CONVERT"));
		DrawConv.Cost.CardCount = 1;
		DrawConv.Effects[0].Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DRAW")));
		Req.SkillsById.Add(DrawConv.SkillId, DrawConv);
		FHeroKillSkillDefinition Spear = MakeSkill(TEXT("SKILL_R2_SPEAR"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_VIRTUAL_CARD_CONVERT"));
		Spear.Cost.CardCount = 2;
		Spear.Effects[0].Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_STRIKE")));
		Req.SkillsById.Add(Spear.SkillId, Spear);
		FHeroKillSkillDefinition TallyConv = MakeSkill(TEXT("SKILL_R2_TALLYCONV"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_VIRTUAL_CARD_CONVERT"));
		TallyConv.Cost.CardCount = 1;
		TallyConv.Effects[0].Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_STRIKE")));
		TallyConv.Effects[0].Params.Add(TEXT("AllowedSourceZones"), FHeroKillEffectParamValue::MakeString(TEXT("Hand,Equipment")));
		Req.SkillsById.Add(TallyConv.SkillId, TallyConv);

		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_R2");
		Deck.Name = TEXT("S28B 第2轮夹具牌表");
		Deck.Version = TEXT("1.0");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = true;
		auto Add = [&Deck](const TCHAR* CardId, int32 Count)
		{
			FHeroKillDeckEntry E;
			E.CardId = CardId;
			E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(5, E.Rank);
			E.Count = Count;
			Deck.Entries.Add(E);
			Deck.ExpectedTotalCount += Count;
		};
		Add(TEXT("CARD_STRIKE"), 20);
		Add(TEXT("CARD_DODGE"), 16);
		Add(TEXT("CARD_PEACH"), 12);
		Add(TEXT("CARD_TALLY"), 2);
		Add(TEXT("CARD_ARMOR"), 2);
		Add(TEXT("CARD_WOLF"), 2);
		Add(TEXT("CARD_DUEL"), 2);
		Add(TEXT("CARD_HARVEST"), 2);
		Add(TEXT("CARD_DRAW"), 8);
		Req.Deck = Deck;

		for (int32 Seat = 0; Seat < 3; ++Seat)
		{
			FHeroKillBattleSeatConfig S;
			S.Hero = MakeHero(FString::Printf(TEXT("H_R2_%d"), Seat), Seat == 1 ? EHeroKillGender::Male : EHeroKillGender::Male);
			S.Faction = (Seat == 2) ? EHeroKillBattleFaction::Enemy : EHeroKillBattleFaction::Ally;
			S.bIsHuman = Seat == 0;
			if (Seat == 0) S.Hero.InnateSkillIds = { TEXT("SKILL_R2_LUCKY"), TEXT("SKILL_R2_GONGXIN"), TEXT("SKILL_R2_TALLYCONV") };
			if (Seat == 1) S.Hero.InnateSkillIds = { TEXT("SKILL_R2_FAREWELL"), TEXT("SKILL_R2_REVIVE"), TEXT("SKILL_R2_DODGECONV"), TEXT("SKILL_R2_DRAWCONV"), TEXT("SKILL_R2_SPEAR"), TEXT("SKILL_R2_LUCKY") };
			if (Seat == 2) S.Hero.InnateSkillIds = { TEXT("SKILL_R2_POISON") };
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
			OutId = FindIn(Battle, Battle.GetZones().GetDiscardPile(), CardId);
			From = FHeroKillCardLocation::MakeDiscardPile();
		}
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
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR2ResponseTest, "HeroKill.S28B.ReviewR2.ResponseArmorConvertDuel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BR2ResponseTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BR2Internal;
	FString Err;

	FHeroKillBattle ArmorBattle;
	if (!TestTrue(TEXT("防具开局"), ArmorBattle.TryStart(MakeReq(28401ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("防具出牌"), EnterPlay(ArmorBattle, Err))) { AddError(Err); return false; }
	int32 ArmorId = 0, StrikeId = 0;
	TestTrue(TEXT("防具入手"), MoveToHand(ArmorBattle, TEXT("CARD_ARMOR"), 1, ArmorId, Err));
	TestTrue(TEXT("装备防具"), FHeroKillBattleTestAccessor::TryArrangeCards(
		ArmorBattle, { ArmorId }, FHeroKillCardLocation::MakeHand(1),
		FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Armor), Err));
	TestTrue(TEXT("准备杀"), MoveToHand(ArmorBattle, TEXT("CARD_STRIKE"), 0, StrikeId, Err));
	TestTrue(TEXT("出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(ArmorBattle, 0, StrikeId, { 1 }, Err));
	FHeroKillResponse FakeArmor = MakeResp(ArmorBattle, TEXT("Defend"));
	FakeArmor.SourceInstanceId = FindInst(ArmorBattle, 1, TEXT("SKILL_R2_FAREWELL"));
	TestFalse(TEXT("反例1：诀别实例不能冒充防具零底牌"), ArmorBattle.TrySubmitResponse(FakeArmor, Err));
	FHeroKillResponse RealArmor = MakeResp(ArmorBattle, TEXT("Defend"));
	RealArmor.SourceInstanceId = FindInst(ArmorBattle, 1, TEXT("SKILL_R2_ARMOR"));
	TestTrue(TEXT("合法防具零底牌可判定"), ArmorBattle.TrySubmitResponse(RealArmor, Err));

	FHeroKillBattle ConvBattle;
	if (!TestTrue(TEXT("转化开局"), ConvBattle.TryStart(MakeReq(28402ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("转化出牌"), EnterPlay(ConvBattle, Err))) { AddError(Err); return false; }
	int32 Strike2 = 0, Base = 0;
	TestTrue(TEXT("杀"), MoveToHand(ConvBattle, TEXT("CARD_STRIKE"), 0, Strike2, Err));
	TestTrue(TEXT("转化底牌"), MoveToHand(ConvBattle, TEXT("CARD_STRIKE"), 1, Base, Err));
	TestTrue(TEXT("出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(ConvBattle, 0, Strike2, { 1 }, Err));
	FHeroKillResponse Conv = MakeResp(ConvBattle, TEXT("Defend"), Base);
	Conv.UsageMode = EHeroKillUsageMode::Convert;
	Conv.SourceInstanceId = FindInst(ConvBattle, 1, TEXT("SKILL_R2_DODGECONV"));
	TestTrue(TEXT("反例2：响应窗口可将手牌转为闪"), ConvBattle.TrySubmitResponse(Conv, Err));
	TestEqual(TEXT("转化防御记为 Convert"), ConvBattle.GetS28BState().LastUsageMode, EHeroKillUsageMode::Convert);
	TestEqual(TEXT("响应杀分类"), ConvBattle.GetS28BState().LastStrikeRole, FString(TEXT("Response")));

	FHeroKillBattle DuelBattle;
	if (!TestTrue(TEXT("决斗开局"), DuelBattle.TryStart(MakeReq(28403ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("决斗出牌"), EnterPlay(DuelBattle, Err))) { AddError(Err); return false; }
	int32 DuelCard = 0, DuelBase = 0, SpearA = 0, SpearB = 0;
	TestTrue(TEXT("决斗入手"), MoveToHand(DuelBattle, TEXT("CARD_DUEL"), 0, DuelCard, Err));
	TestTrue(TEXT("启动决斗"), FHeroKillBattleTestAccessor::TryBeginDuelForTest(
		DuelBattle, DuelCard, 1, { TEXT("CARD_STRIKE") }, 1, 1, Err));
	TestTrue(TEXT("决斗底牌"), MoveToHand(DuelBattle, TEXT("CARD_STRIKE"), 1, DuelBase, Err));
	FHeroKillResponse BadDuel = MakeResp(DuelBattle, TEXT("PlayStrike"), DuelBase);
	BadDuel.UsageMode = EHeroKillUsageMode::Convert;
	BadDuel.SourceInstanceId = FindInst(DuelBattle, 1, TEXT("SKILL_R2_DRAWCONV"));
	TestFalse(TEXT("反例3：决斗拒绝视为摸牌的转化"), DuelBattle.TrySubmitResponse(BadDuel, Err));
	TestTrue(TEXT("决斗请求仍在"), DuelBattle.GetOpenRequest() && DuelBattle.GetOpenRequest()->bOpen);
	TestTrue(TEXT("双底牌A"), MoveToHand(DuelBattle, TEXT("CARD_PEACH"), 1, SpearA, Err));
	TestTrue(TEXT("双底牌B"), MoveToHand(DuelBattle, TEXT("CARD_DRAW"), 1, SpearB, Err));
	FHeroKillResponse Spear = MakeResp(DuelBattle, TEXT("PlayStrike"));
	Spear.EntityCardId = 0;
	Spear.BaseEntityCardIds = { SpearA, SpearB };
	Spear.UsageMode = EHeroKillUsageMode::Convert;
	Spear.SourceInstanceId = FindInst(DuelBattle, 1, TEXT("SKILL_R2_SPEAR"));
	TestTrue(TEXT("芦叶枪双底牌批量支付"), DuelBattle.TrySubmitResponse(Spear, Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR2DyingSheshenTest, "HeroKill.S28B.ReviewR2.FarewellTerminalAndSheshenRecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BR2DyingSheshenTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BR2Internal;
	FString Err;
	FHeroKillBattle Dying;
	FHeroKillBattleStartRequest DyingReq = MakeReq(28404ULL);
	DyingReq.Seats[0].bIsHuman = false;
	DyingReq.Seats[1].bIsHuman = true;
	if (!TestTrue(TEXT("终局开局"), Dying.TryStart(DyingReq, Err))) { AddError(Err); return false; }
	TestTrue(TEXT("真人一血"), FHeroKillBattleTestAccessor::TrySetSeatHp(Dying, 1, 1, Err));
	FHeroKillDamageRequest Dmg;
	Dmg.SourceSeat = 0;
	Dmg.TargetSeat = 1;
	Dmg.BaseDamage = 1;
	TestTrue(TEXT("真人致命伤"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Dying, Dmg, Err));
	TestTrue(TEXT("诀别窗口"), Dying.GetOpenRequest() && Dying.GetOpenRequest()->Kind == EHeroKillRequestKind::DyingFarewell);
	const int32 HandBefore = Dying.GetZones().GetHandCards(1).Num();
	FHeroKillResponse Farewell = MakeResp(Dying, TEXT("Farewell"));
	Farewell.ChosenTargetSeat = 0;
	TestTrue(TEXT("诀别指定男性"), Dying.TrySubmitResponse(Farewell, Err));
	TestEqual(TEXT("反例4：终局胜负只写一次"), Dying.GetDeathOutcomeAssignmentCount(), 1);
	TestTrue(TEXT("终局后无后续询问"), Dying.GetOpenRequest() == nullptr);
	TestEqual(TEXT("终局不移诀别牌"), Dying.GetZones().GetHandCards(1).Num(), HandBefore);

	FHeroKillBattle PoisonBattle;
	FHeroKillBattleStartRequest PoisonReq = MakeReq(28405ULL);
	PoisonReq.FirstActiveSeat = 1;
	if (!TestTrue(TEXT("鸩杀开局"), PoisonBattle.TryStart(PoisonReq, Err))) { AddError(Err); return false; }
	TestTrue(TEXT("座位1一血"), FHeroKillBattleTestAccessor::TrySetSeatHp(PoisonBattle, 1, 1, Err));
	FHeroKillDamageRequest PoisonDmg = Dmg;
	PoisonDmg.BaseDamage = 2;
	TestTrue(TEXT("进入濒死"), FHeroKillBattleTestAccessor::ApplyDamageForTest(PoisonBattle, PoisonDmg, Err));
	if (PoisonBattle.GetOpenRequest() && PoisonBattle.GetOpenRequest()->Kind == EHeroKillRequestKind::DyingFarewell)
	{
		TestTrue(TEXT("放弃诀别"), PoisonBattle.TrySubmitResponse(MakeResp(PoisonBattle, TEXT("Pass")), Err));
	}
	int32 Peach = 0;
	TestTrue(TEXT("准备药"), MoveToHand(PoisonBattle, TEXT("CARD_PEACH"), 1, Peach, Err));
	TestTrue(TEXT("先手座位1必须能回复"), PoisonBattle.GetOpenRequest() && PoisonBattle.GetOpenRequest()->ResponderSeat == 1);
	TestTrue(TEXT("先回复"), PoisonBattle.TrySubmitResponse(MakeResp(PoisonBattle, TEXT("Rescue"), Peach), Err));
	TestEqual(TEXT("回复后体力回到 0"), PoisonBattle.FindPlayer(1)->CurrentHp, 0);
	while (PoisonBattle.GetOpenRequest() && PoisonBattle.GetOpenRequest()->Kind == EHeroKillRequestKind::DyingRescue
		&& PoisonBattle.GetOpenRequest()->ResponderSeat != 2)
	{
		TestTrue(TEXT("放弃续救"), PoisonBattle.TrySubmitResponse(MakeResp(PoisonBattle, TEXT("Pass")), Err));
	}
	TestTrue(TEXT("轮到鸩杀席"), PoisonBattle.GetOpenRequest() && PoisonBattle.GetOpenRequest()->ResponderSeat == 2);
	int32 PoisonPeach = 0;
	TestTrue(TEXT("鸩杀药"), MoveToHand(PoisonBattle, TEXT("CARD_PEACH"), 2, PoisonPeach, Err));
	FHeroKillResponse ConvertPoison = MakeResp(PoisonBattle, TEXT("Poison"), PoisonPeach);
	ConvertPoison.UsageMode = EHeroKillUsageMode::Convert;
	TestFalse(TEXT("B426 拒绝转化药鸩杀"), PoisonBattle.TrySubmitResponse(ConvertPoison, Err));
	TestTrue(TEXT("原生药鸩杀"), PoisonBattle.TrySubmitResponse(MakeResp(PoisonBattle, TEXT("Poison"), PoisonPeach), Err));
	TestFalse(TEXT("已获回复仍被鸩杀打断"), PoisonBattle.IsDying());
	TestFalse(TEXT("鸩杀后死亡"), PoisonBattle.FindPlayer(1)->bAlive);

	FHeroKillBattle Sheshen;
	if (!TestTrue(TEXT("舍身开局"), Sheshen.TryStart(MakeReq(28406ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("舍身出牌"), EnterPlay(Sheshen, Err))) { AddError(Err); return false; }
	TArray<int32> Pile = Sheshen.GetZones().GetDrawPile();
	if (Pile.Num() > 1)
	{
		TArray<int32> ToDiscard;
		for (int32 Index = 1; Index < Pile.Num(); ++Index) ToDiscard.Add(Pile[Index]);
		TestTrue(TEXT("牌堆只留一张"), FHeroKillBattleTestAccessor::TryArrangeCards(
			Sheshen, ToDiscard, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeDiscardPile(), Err));
	}
	const int32 ActorHand = Sheshen.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("反例5：跨回收舍身"), FHeroKillSkillInteraction::TryBeginSheshen(Sheshen, 0, 1, Err));
	TestEqual(TEXT("回收后仍摸满 2 张"), Sheshen.GetS28BState().Interaction.DrawnCardIds.Num(), 2);
	TestEqual(TEXT("舍身不进发动者手牌"), Sheshen.GetZones().GetHandCards(0).Num(), ActorHand);
	TestEqual(TEXT("舍身记为流失"), Sheshen.GetS28BState().LastVitalityKind, FString(TEXT("HpLoss")));
	const uint64 Seq = Sheshen.GetOpenRequest()->RequestSeq;
	FHeroKillResponse Bad = MakeResp(Sheshen, TEXT("Assign"));
	Bad.ChosenTargetSeats = { 1, 7 };
	TestFalse(TEXT("非法分配可重试"), Sheshen.TrySubmitResponse(Bad, Err));
	TestTrue(TEXT("原序号仍在"), Sheshen.GetOpenRequest() && Sheshen.GetOpenRequest()->RequestSeq == Seq);
	FHeroKillResponse Good = MakeResp(Sheshen, TEXT("Assign"));
	Good.ChosenTargetSeats = { 1, 2 };
	TestTrue(TEXT("合法分配"), Sheshen.TrySubmitResponse(Good, Err));
	FString Conserved;
	TestTrue(TEXT("舍身守恒"), Sheshen.GetZones().VerifyConservation(Conserved));
	TestEqual(TEXT("空手强运未因舍身误触"), Sheshen.GetZones().GetHandCards(0).Num(), ActorHand);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR2AcceptanceTest, "HeroKill.S28B.ReviewR2.AcceptanceClassification",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BR2AcceptanceTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BR2Internal;
	FString Err;

	FHeroKillBattle TallyBattle;
	if (!TestTrue(TEXT("虎符开局"), TallyBattle.TryStart(MakeReq(28407ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("虎符出牌"), EnterPlay(TallyBattle, Err))) { AddError(Err); return false; }
	int32 Tally = 0, Strike = 0;
	TestTrue(TEXT("虎符入手"), MoveToHand(TallyBattle, TEXT("CARD_TALLY"), 0, Tally, Err));
	TestTrue(TEXT("装备虎符"), FHeroKillBattleTestAccessor::TryArrangeCards(
		TallyBattle, { Tally }, FHeroKillCardLocation::MakeHand(0),
		FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
	TestTrue(TEXT("第一张杀"), MoveToHand(TallyBattle, TEXT("CARD_STRIKE"), 0, Strike, Err));
	TestTrue(TEXT("无限次出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(TallyBattle, 0, Strike, { 1 }, Err));
	TestTrue(TEXT("放弃防御"), TallyBattle.TrySubmitResponse(MakeResp(TallyBattle, TEXT("Pass")), Err));
	TestEqual(TEXT("攻击杀分类"), TallyBattle.GetS28BState().LastStrikeRole, FString(TEXT("Attack")));
	TestEqual(TEXT("攻击杀造成伤害"), TallyBattle.GetS28BState().LastVitalityKind, FString(TEXT("Damage")));
	TestTrue(TEXT("攻击杀实伤标记"), TallyBattle.GetS28BState().bLastDamageFromAttackStrike);
	const uint64 ConvId = FindInst(TallyBattle, 0, TEXT("SKILL_R2_TALLYCONV"));
	TestFalse(TEXT("实际转化移除唯一虎符后不得再杀"),
		TallyBattle.TrySetActiveSkillIntent(0, ConvId, { Tally }, 1, Err) && TallyBattle.TryCommitActiveSkillIntent(0, Err));

	FHeroKillBattle LuckyBattle;
	if (!TestTrue(TEXT("强运开局"), LuckyBattle.TryStart(MakeReq(28408ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("强运出牌"), EnterPlay(LuckyBattle, Err))) { AddError(Err); return false; }
	int32 StrikeL = 0, DodgeL = 0;
	TestTrue(TEXT("杀"), MoveToHand(LuckyBattle, TEXT("CARD_STRIKE"), 0, StrikeL, Err));
	TArray<int32> DefenderHand = LuckyBattle.GetZones().GetHandCards(1);
	for (const int32 CardId : DefenderHand)
	{
		const FHeroKillEntityCard* Card = LuckyBattle.GetZones().FindEntityCard(CardId);
		if (Card && Card->CardId != TEXT("CARD_DODGE"))
		{
			FHeroKillBattleTestAccessor::TryArrangeCards(
				LuckyBattle, { CardId }, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeDiscardPile(), Err);
		}
	}
	if (FindIn(LuckyBattle, LuckyBattle.GetZones().GetHandCards(1), TEXT("CARD_DODGE")) <= 0)
	{
		TestTrue(TEXT("只留一张闪"), MoveToHand(LuckyBattle, TEXT("CARD_DODGE"), 1, DodgeL, Err));
		TArray<int32> After = LuckyBattle.GetZones().GetHandCards(1);
		for (const int32 CardId : After)
		{
			if (CardId != DodgeL)
			{
				FHeroKillBattleTestAccessor::TryArrangeCards(
					LuckyBattle, { CardId }, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeDiscardPile(), Err);
			}
		}
	}
	else
	{
		DodgeL = FindIn(LuckyBattle, LuckyBattle.GetZones().GetHandCards(1), TEXT("CARD_DODGE"));
		TArray<int32> After = LuckyBattle.GetZones().GetHandCards(1);
		for (const int32 CardId : After)
		{
			if (CardId != DodgeL)
			{
				FHeroKillBattleTestAccessor::TryArrangeCards(
					LuckyBattle, { CardId }, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeDiscardPile(), Err);
			}
		}
	}
	TestEqual(TEXT("防御方仅一张闪"), LuckyBattle.GetZones().GetHandCards(1).Num(), 1);
	TestTrue(TEXT("出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(LuckyBattle, 0, StrikeL, { 1 }, Err));
	FHeroKillBattleTestAccessor::SetRequiredDefendCountForTest(LuckyBattle, 2);
	TestTrue(TEXT("第一闪清空手牌"), LuckyBattle.TrySubmitResponse(MakeResp(LuckyBattle, TEXT("Defend"), DodgeL), Err));
	TestTrue(TEXT("强运补牌后仍待第二闪"), LuckyBattle.GetOpenRequest() && LuckyBattle.GetOpenRequest()->Kind == EHeroKillRequestKind::StrikeDefend);
	TestTrue(TEXT("强运摸到新牌"), LuckyBattle.GetZones().GetHandCards(1).Num() > 0);
	const int32 NewDodge = LuckyBattle.GetZones().GetHandCards(1)[0];
	FHeroKillBattleTestAccessor::TryArrangeCards(
		LuckyBattle, { NewDodge }, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeHand(1), Err);
	int32 ForcedDodge = 0;
	MoveToHand(LuckyBattle, TEXT("CARD_DODGE"), 1, ForcedDodge, Err);
	TestTrue(TEXT("第二闪使用补牌或新闪"), LuckyBattle.TrySubmitResponse(
		MakeResp(LuckyBattle, TEXT("Defend"), ForcedDodge > 0 ? ForcedDodge : LuckyBattle.GetZones().GetHandCards(1)[0]), Err));

	FHeroKillBattle Gongxin;
	if (!TestTrue(TEXT("攻心开局"), Gongxin.TryStart(MakeReq(28409ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("攻心出牌"), EnterPlay(Gongxin, Err))) { AddError(Err); return false; }
	TestTrue(TEXT("目标一血"), FHeroKillBattleTestAccessor::TrySetSeatHp(Gongxin, 1, 1, Err));
	const uint64 GongxinId = FindInst(Gongxin, 0, TEXT("SKILL_R2_GONGXIN"));
	TestTrue(TEXT("攻心意图"), Gongxin.TrySetActiveSkillIntent(0, GongxinId, {}, 1, Err));
	TestTrue(TEXT("提交攻心"), Gongxin.TryCommitActiveSkillIntent(0, Err));
	FHeroKillResponse Guess = MakeResp(Gongxin, TEXT("Guess"));
	Guess.GuessedSuit = EHeroKillCardSuit::Spade;
	TestTrue(TEXT("猜错"), Gongxin.TrySubmitResponse(Guess, Err));
	TestTrue(TEXT("一血猜错必须进入濒死"), Gongxin.IsDying());
	TestTrue(TEXT("濒死者仍存活待救"), Gongxin.FindPlayer(1)->bAlive);
	TestEqual(TEXT("攻心伤害不记攻击杀"), Gongxin.GetS28BState().bLastDamageFromAttackStrike, false);
	TestEqual(TEXT("B388 攻心不记攻击杀"), Gongxin.GetS28BState().LastVitalityKind, FString(TEXT("Damage")));

	FHeroKillBattle Harvest;
	if (!TestTrue(TEXT("五谷开局"), Harvest.TryStart(MakeReq(28410ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("五谷出牌"), EnterPlay(Harvest, Err))) { AddError(Err); return false; }
	int32 HarvestCard = 0;
	TestTrue(TEXT("五谷入手"), MoveToHand(Harvest, TEXT("CARD_HARVEST"), 0, HarvestCard, Err));
	TestTrue(TEXT("启动五谷"), FHeroKillBattleTestAccessor::TryBeginHarvestPoolForTest(Harvest, HarvestCard, { 0, 1, 2 }, 3, Err));
	for (int32 Seat = 0; Seat < 3; ++Seat)
	{
		if (Harvest.GetOpenRequest() && Harvest.GetOpenRequest()->Kind == EHeroKillRequestKind::PoolSelectCard)
		{
			TestTrue(TEXT("逐席选牌"), Harvest.TrySubmitResponse(MakeResp(Harvest, TEXT("Pick"), Harvest.GetOpenRequest()->PoolCardIds[0]), Err));
		}
	}
	FString HarvestConserved;
	TestTrue(TEXT("五谷局守恒"), Harvest.GetZones().VerifyConservation(HarvestConserved));

	FHeroKillBattle WolfBattle;
	if (!TestTrue(TEXT("狼牙开局"), WolfBattle.TryStart(MakeReq(28411ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("狼牙出牌"), EnterPlay(WolfBattle, Err))) { AddError(Err); return false; }
	int32 Wolf = 0, WolfStrike = 0;
	TestTrue(TEXT("狼牙入手"), MoveToHand(WolfBattle, TEXT("CARD_WOLF"), 0, Wolf, Err));
	TestTrue(TEXT("装备狼牙"), FHeroKillBattleTestAccessor::TryArrangeCards(
		WolfBattle, { Wolf }, FHeroKillCardLocation::MakeHand(0),
		FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
	TArray<int32> ActorHand = WolfBattle.GetZones().GetHandCards(0);
	for (const int32 CardId : ActorHand)
	{
		FHeroKillBattleTestAccessor::TryArrangeCards(
			WolfBattle, { CardId }, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeDiscardPile(), Err);
	}
	TestTrue(TEXT("最后一张杀"), MoveToHand(WolfBattle, TEXT("CARD_STRIKE"), 0, WolfStrike, Err));
	TestTrue(TEXT("空手前出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(WolfBattle, 0, WolfStrike, { 1 }, Err));
	TestEqual(TEXT("狼牙锁定目标"), WolfBattle.GetS28BState().LastLockedStrikeTargets.Num(), 1);
	TestEqual(TEXT("锁定目标为原目标"), WolfBattle.GetS28BState().LastLockedStrikeTargets[0], 1);

	FHeroKillBattle ExcludeBattle;
	if (!TestTrue(TEXT("排除开局"), ExcludeBattle.TryStart(MakeReq(28412ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("排除出牌"), EnterPlay(ExcludeBattle, Err))) { AddError(Err); return false; }
	TArray<int32> Give = ExcludeBattle.GetZones().GetHandCards(0);
	TestTrue(TEXT("疏财送空"), FHeroKillBattleTestAccessor::TryMoveCardsWithReasonForTest(
		ExcludeBattle, Give, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeHand(1), TEXT("ShuCaiGive"), Err));
	TestEqual(TEXT("B367 疏财送空不触发强运"), ExcludeBattle.GetZones().GetHandCards(0).Num(), 0);
	TestTrue(TEXT("疏财事实已排除"), ExcludeBattle.GetS28BState().LastHandEmptyFacts.Num() > 0
		&& ExcludeBattle.GetS28BState().LastHandEmptyFacts[0].bExcluded);
	if (ExcludeBattle.GetZones().GetHandCards(1).Num() > 0)
	{
		const int32 YuRenCard = ExcludeBattle.GetZones().GetHandCards(1).Last();
		TestTrue(TEXT("驭人弃置"), FHeroKillBattleTestAccessor::TryMoveCardsWithReasonForTest(
			ExcludeBattle, { YuRenCard }, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeDiscardPile(), TEXT("YuRenDiscard"), Err));
	}
	TestFalse(TEXT("驭人弃空应触发强运，不得排除"), FHeroKillHandEmptyFacts::IsExcludedReason(TEXT("YuRenDiscard"), Err));
	TestTrue(TEXT("图强后续摸牌不重复派发"), FHeroKillHandEmptyFacts::IsExcludedReason(TEXT("TuQiangDraw"), Err));
	TestTrue(TEXT("蝶魂后续摸牌不重复派发"), FHeroKillHandEmptyFacts::IsExcludedReason(TEXT("DieHunDraw"), Err));

	FHeroKillBattle NativeBattle;
	if (!TestTrue(TEXT("原生开局"), NativeBattle.TryStart(MakeReq(28413ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("原生出牌"), EnterPlay(NativeBattle, Err))) { AddError(Err); return false; }
	int32 NativeStrike = 0, NativeDodge = 0;
	TestTrue(TEXT("原生杀"), MoveToHand(NativeBattle, TEXT("CARD_STRIKE"), 0, NativeStrike, Err));
	TestTrue(TEXT("原生闪"), MoveToHand(NativeBattle, TEXT("CARD_DODGE"), 1, NativeDodge, Err));
	TestTrue(TEXT("原生出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(NativeBattle, 0, NativeStrike, { 1 }, Err));
	TestEqual(TEXT("B414 原生使用"), NativeBattle.GetS28BState().LastUsageMode, EHeroKillUsageMode::Native);
	TestTrue(TEXT("统一响应防御"), NativeBattle.TrySubmitResponse(MakeResp(NativeBattle, TEXT("Defend"), NativeDodge), Err));
	TestEqual(TEXT("响应打出"), NativeBattle.GetS28BState().LastUsageMode, EHeroKillUsageMode::Respond);
	return true;
}
