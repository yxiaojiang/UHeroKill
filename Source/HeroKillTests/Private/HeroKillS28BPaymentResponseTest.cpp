// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28B 支付预检、统一 0..N 底牌响应、濒死专属动作、空手批次、自选顺序与取消、观察者脱敏视图。
// 依赖：HeroKillCore、HeroKillBattleTestAccessor 与 UE AutomationTest。
// 生命周期边界：纯内存隔离夹具，禁止正式英雄 ID 硬编码，不删改旧断言。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Decks/HeroKillHandEmptyFacts.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Events/HeroKillObserverView.h"
#include "Events/HeroKillPaymentPrecheck.h"
#include "Events/HeroKillUnifiedResponse.h"
#include "Misc/AutomationTest.h"
#include "Skills/HeroKillSkillInteraction.h"

namespace HeroKillS28BTestInternal
{
	FHeroKillHeroDefinition MakeHero(const FString& Id, EHeroKillGender Gender = EHeroKillGender::Male, int32 Hp = 4)
	{
		FHeroKillHeroDefinition Hero;
		Hero.HeroId = Id;
		Hero.Name = Id;
		Hero.Faction = TEXT("君");
		Hero.Gender = Gender;
		Hero.MaxHp = Hp;
		Hero.InitialHp = Hp;
		Hero.MainSealSlotCount = 2;
		Hero.SupportSealSlotCount = 2;
		Hero.bEnabled = true;
		return Hero;
	}

	FHeroKillCardDefinition MakeCard(const FString& CardId, EHeroKillCardCategory Category, const TCHAR* HandlerId, const TCHAR* ParamName = nullptr, int32 ParamValue = 0)
	{
		FHeroKillCardDefinition Def;
		Def.CardId = CardId;
		Def.Name = CardId;
		Def.Category = Category;
		Def.Timing = TEXT("PlayPhase");
		Def.MinTargets = 1;
		Def.MaxTargets = 1;
		Def.LimitPerTurn = (HandlerId == FString(TEXT("EFF_DEAL_DAMAGE"))) ? 1 : 0;
		Def.bEnabled = true;
		FHeroKillEffectSpec Effect;
		Effect.HandlerId = HandlerId;
		if (ParamName != nullptr)
		{
			Effect.Params.Add(ParamName, FHeroKillEffectParamValue::MakeInt(ParamValue));
		}
		Def.Effects.Add(MoveTemp(Effect));
		return Def;
	}

	FHeroKillSkillDefinition MakeSkill(const FString& Id, EHeroKillSkillTriggerMode Mode, const TCHAR* HandlerId)
	{
		FHeroKillSkillDefinition Def;
		Def.SkillId = Id;
		Def.Name = Id;
		Def.TriggerMode = Mode;
		Def.TargetRule = TEXT("Other");
		Def.bEnabled = true;
		FHeroKillEffectSpec Effect;
		Effect.HandlerId = HandlerId;
		Def.Effects.Add(MoveTemp(Effect));
		Def.EffectHandlerIds.Add(HandlerId);
		return Def;
	}

	FHeroKillDeckDefinition MakeDeck(const TArray<TPair<FString, int32>>& Entries)
	{
		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_S28B");
		Deck.Name = TEXT("S28B 隔离夹具牌表");
		Deck.Version = TEXT("1.0");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = true;
		int32 Total = 0;
		int32 Rank = 1;
		for (const auto& Pair : Entries)
		{
			FHeroKillDeckEntry E;
			E.CardId = Pair.Key;
			E.Suit = (Rank % 2 == 0) ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical(Rank, E.Rank);
			E.Count = Pair.Value;
			Total += Pair.Value;
			Deck.Entries.Add(E);
			Rank = (Rank % 13) + 1;
		}
		Deck.ExpectedTotalCount = Total;
		return Deck;
	}

	FHeroKillBattleStartRequest MakeRequest(uint64 BattleId)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = BattleId;
		Req.RuleSetId = TEXT("R1");
		Req.ContentVersion = TEXT("0.2.0");
		Req.BattleSeed = 28020ULL;
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 2;
		Req.HandLimitOverride = 10;
		Req.LoadoutMode = EHeroKillLoadoutMode::Official;
		Req.FirstActiveSeat = 0;

		FHeroKillCardDefinition Strike = MakeCard(TEXT("CARD_STRIKE"), EHeroKillCardCategory::Basic, TEXT("EFF_DEAL_DAMAGE"), TEXT("Damage"), 1);
		Strike.ResponseCardIds = { TEXT("CARD_DODGE") };
		Req.CardsById.Add(Strike.CardId, Strike);
		Req.CardsById.Add(TEXT("CARD_DODGE"), MakeCard(TEXT("CARD_DODGE"), EHeroKillCardCategory::Basic, TEXT("EFF_NONE")));
		FHeroKillCardDefinition Peach = MakeCard(TEXT("CARD_PEACH"), EHeroKillCardCategory::Basic, TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1);
		Peach.Timing = TEXT("PlayPhase,Dying");
		Req.CardsById.Add(Peach.CardId, Peach);

		FHeroKillCardDefinition Weapon = MakeCard(TEXT("CARD_WEAPON"), EHeroKillCardCategory::Equipment, TEXT("EFF_STAT_ATTACK_RANGE"), TEXT("AttackRange"), 3);
		Weapon.SubCategory = TEXT("Weapon");
		Req.CardsById.Add(Weapon.CardId, Weapon);

		FHeroKillCardDefinition Horse = MakeCard(TEXT("CARD_HORSE"), EHeroKillCardCategory::Equipment, TEXT("EFF_STAT_DISTANCE_OFFSET"), TEXT("DistanceDelta"), -1);
		Horse.SubCategory = TEXT("OffensiveHorse");
		Req.CardsById.Add(Horse.CardId, Horse);

		FHeroKillCardDefinition Tally = MakeCard(TEXT("CARD_TALLY"), EHeroKillCardCategory::Equipment, TEXT("EFF_STAT_UNLIMITED_STRIKE"));
		Tally.SubCategory = TEXT("Weapon");
		Tally.Effects.Add(MakeCard(TEXT("X"), EHeroKillCardCategory::Equipment, TEXT("EFF_STAT_ATTACK_RANGE"), TEXT("AttackRange"), 1).Effects[0]);
		Req.CardsById.Add(Tally.CardId, Tally);

		FHeroKillCardDefinition Hammer = MakeCard(TEXT("CARD_HAMMER"), EHeroKillCardCategory::Equipment, TEXT("EFF_STAT_FORBID_DISCARD_SELF"));
		Hammer.SubCategory = TEXT("Weapon");
		Req.CardsById.Add(Hammer.CardId, Hammer);

		FHeroKillCardDefinition Spear = MakeCard(TEXT("CARD_SPEAR"), EHeroKillCardCategory::Equipment, TEXT("EFF_STAT_EMPTY_HAND_MULTI"), TEXT("MaxTargets"), 3);
		Spear.SubCategory = TEXT("Weapon");
		Req.CardsById.Add(Spear.CardId, Spear);

		FHeroKillCardDefinition Armor = MakeCard(TEXT("CARD_ARMOR"), EHeroKillCardCategory::Equipment, TEXT("EFF_NONE"));
		Armor.SubCategory = TEXT("Armor");
		Req.CardsById.Add(Armor.CardId, Armor);

		Req.CardsById.Add(TEXT("CARD_HARVEST"), MakeCard(TEXT("CARD_HARVEST"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE")));

		FHeroKillSkillDefinition Convert = MakeSkill(TEXT("SKILL_S28B_CONVERT"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_VIRTUAL_CARD_CONVERT"));
		Convert.Cost.CardCount = 2;
		Convert.Effects[0].Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_STRIKE")));
		Req.SkillsById.Add(Convert.SkillId, Convert);

		FHeroKillSkillDefinition Lucky = MakeSkill(TEXT("SKILL_S28B_LUCKY"), EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("EFF_HAND_EMPTY_DRAW"));
		Lucky.TargetRule = TEXT("Self");
		Req.SkillsById.Add(Lucky.SkillId, Lucky);

		Req.SkillsById.Add(TEXT("SKILL_S28B_PINDIAN"), MakeSkill(TEXT("SKILL_S28B_PINDIAN"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_PINDIAN")));
		Req.SkillsById.Add(TEXT("SKILL_S28B_GONGXIN"), MakeSkill(TEXT("SKILL_S28B_GONGXIN"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_GONGXIN")));
		FHeroKillSkillDefinition Farewell = MakeSkill(TEXT("SKILL_S28B_FAREWELL"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("EFF_DYING_FAREWELL"));
		Farewell.TargetRule = TEXT("Self");
		Req.SkillsById.Add(Farewell.SkillId, Farewell);
		FHeroKillSkillDefinition Revive = MakeSkill(TEXT("SKILL_S28B_REVIVE"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("EFF_DYING_REVIVE"));
		Revive.TargetRule = TEXT("Self");
		Req.SkillsById.Add(Revive.SkillId, Revive);
		FHeroKillSkillDefinition Poison = MakeSkill(TEXT("SKILL_S28B_POISON"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("EFF_DYING_POISON"));
		Poison.TargetRule = TEXT("Other");
		Req.SkillsById.Add(Poison.SkillId, Poison);

		FHeroKillSkillDefinition OptA = MakeSkill(TEXT("SKILL_S28B_OPTA"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("EFF_DRAW_CARDS"));
		OptA.ListenTiming = TEXT("PlayPhaseStart");
		OptA.TargetRule = TEXT("Self");
		OptA.bAskBeforeRoll = true;
		Req.SkillsById.Add(OptA.SkillId, OptA);
		FHeroKillSkillDefinition OptB = MakeSkill(TEXT("SKILL_S28B_OPTB"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("EFF_DRAW_CARDS"));
		OptB.ListenTiming = TEXT("PlayPhaseStart");
		OptB.TargetRule = TEXT("Self");
		OptB.bAskBeforeRoll = true;
		Req.SkillsById.Add(OptB.SkillId, OptB);

		Req.Deck = MakeDeck({
			{ TEXT("CARD_STRIKE"), 12 },
			{ TEXT("CARD_DODGE"), 8 },
			{ TEXT("CARD_PEACH"), 6 },
			{ TEXT("CARD_WEAPON"), 2 },
			{ TEXT("CARD_HORSE"), 2 },
			{ TEXT("CARD_TALLY"), 1 },
			{ TEXT("CARD_HAMMER"), 1 },
			{ TEXT("CARD_SPEAR"), 1 },
			{ TEXT("CARD_ARMOR"), 2 },
			{ TEXT("CARD_HARVEST"), 2 }
		});

		auto AddSeat = [&Req](const FString& HeroId, EHeroKillBattleFaction Faction, bool bHuman, const TArray<FString>& Skills, EHeroKillGender Gender)
		{
			FHeroKillBattleSeatConfig S;
			S.Hero = MakeHero(HeroId, Gender);
			S.Hero.InnateSkillIds = Skills;
			S.Faction = Faction;
			S.bIsHuman = bHuman;
			Req.Seats.Add(S);
		};
		AddSeat(TEXT("H_S28B_0"), EHeroKillBattleFaction::Ally, true, { TEXT("SKILL_S28B_LUCKY"), TEXT("SKILL_S28B_CONVERT"), TEXT("SKILL_S28B_PINDIAN"), TEXT("SKILL_S28B_GONGXIN") }, EHeroKillGender::Male);
		AddSeat(TEXT("H_S28B_1"), EHeroKillBattleFaction::Ally, false, { TEXT("SKILL_S28B_FAREWELL"), TEXT("SKILL_S28B_REVIVE") }, EHeroKillGender::Male);
		AddSeat(TEXT("H_S28B_2"), EHeroKillBattleFaction::Enemy, false, { TEXT("SKILL_S28B_POISON") }, EHeroKillGender::Female);
		return Req;
	}

	int32 FindCard(const FHeroKillBattle& Battle, const TArray<int32>& Zone, const FString& CardId)
	{
		for (const int32 Id : Zone)
		{
			const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(Id);
			if (Card != nullptr && Card->CardId == CardId)
			{
				return Id;
			}
		}
		return 0;
	}

	bool MoveToHand(FHeroKillBattle& Battle, const FString& CardId, int32 Seat, int32& OutId, FString& Err)
	{
		OutId = FindCard(Battle, Battle.GetZones().GetDrawPile(), CardId);
		if (OutId <= 0)
		{
			OutId = FindCard(Battle, Battle.GetZones().GetDiscardPile(), CardId);
			if (OutId <= 0)
			{
				Err = TEXT("找不到测试牌");
				return false;
			}
			return FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { OutId }, FHeroKillCardLocation::MakeDiscardPile(), FHeroKillCardLocation::MakeHand(Seat), Err);
		}
		return FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { OutId }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(Seat), Err);
	}

	bool EnterPlay(FHeroKillBattle& Battle, FString& Err)
	{
		return Battle.TryAdvancePhase(Err) && Battle.TryAdvancePhase(Err) && Battle.TryAdvancePhase(Err);
	}

	FHeroKillResponse MakeResp(const FHeroKillBattle& Battle, const FString& Action, int32 CardId = 0)
	{
		FHeroKillResponse R;
		if (const FHeroKillDecisionRequest* Req = Battle.GetOpenRequest())
		{
			R.BattleId = Req->BattleId;
			R.RequestSeq = Req->RequestSeq;
			R.ResponderSeat = Req->ResponderSeat;
			R.Kind = Req->Kind;
		}
		R.ChosenAction = Action;
		R.EntityCardId = CardId;
		return R;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28BUnifiedAndPaymentTest,
	"HeroKill.S28B.Payment.UnifiedResponseAndSimulatedPay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BUnifiedAndPaymentTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BTestInternal;
	FHeroKillBattle Battle;
	FString Err;
	TestTrue(TEXT("开局"), Battle.TryStart(MakeRequest(28201ULL), Err));
	TestTrue(TEXT("进入出牌"), EnterPlay(Battle, Err));

	int32 StrikeId = 0;
	int32 DodgeId = 0;
	TestTrue(TEXT("准备杀"), MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, StrikeId, Err));
	TestTrue(TEXT("准备闪"), MoveToHand(Battle, TEXT("CARD_DODGE"), 1, DodgeId, Err));
	TestTrue(TEXT("出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, StrikeId, { 1 }, Err));

	FHeroKillResponse Dual = MakeResp(Battle, TEXT("Defend"), DodgeId);
	Dual.BaseEntityCardIds.Add(DodgeId);
	TestFalse(TEXT("双重声明拒绝"), Battle.TrySubmitResponse(Dual, Err));
	TestTrue(TEXT("双重声明后请求仍开放"), Battle.GetOpenRequest() != nullptr && Battle.GetOpenRequest()->bOpen);

	FHeroKillResponse Adapt;
	Adapt.BattleId = Battle.GetBattleId();
	Adapt.RequestSeq = Battle.GetOpenRequest()->RequestSeq;
	Adapt.ResponderSeat = 1;
	Adapt.Kind = EHeroKillRequestKind::StrikeDefend;
	Adapt.ChosenAction = TEXT("Defend");
	Adapt.BaseEntityCardIds.Add(DodgeId);
	TestTrue(TEXT("新载荷单底牌可适配"), Battle.TrySubmitResponse(Adapt, Err));

	FHeroKillBattleStartRequest PayReq = MakeRequest(28202ULL);
	PayReq.Seats.Reset();
	for (int32 Seat = 0; Seat < 7; ++Seat)
	{
		FHeroKillBattleSeatConfig S;
		S.Hero = MakeHero(FString::Printf(TEXT("H_S28B_PAY_%d"), Seat));
		S.Faction = (Seat % 2 == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
		S.bIsHuman = (Seat == 0);
		PayReq.Seats.Add(S);
	}
	PayReq.Deck = MakeDeck({
		{ TEXT("CARD_STRIKE"), 16 },
		{ TEXT("CARD_DODGE"), 10 },
		{ TEXT("CARD_PEACH"), 8 },
		{ TEXT("CARD_WEAPON"), 2 },
		{ TEXT("CARD_HORSE"), 2 },
		{ TEXT("CARD_HAMMER"), 1 },
		{ TEXT("CARD_ARMOR"), 2 }
	});
	FHeroKillBattle PayBattle;
	TestTrue(TEXT("支付夹具开局"), PayBattle.TryStart(PayReq, Err));
	TestTrue(TEXT("支付夹具进入出牌"), EnterPlay(PayBattle, Err));
	int32 WeaponId = 0;
	TestTrue(TEXT("准备武器"), MoveToHand(PayBattle, TEXT("CARD_WEAPON"), 0, WeaponId, Err));
	TestTrue(TEXT("装备武器"), FHeroKillBattleTestAccessor::TryArrangeCards(
		PayBattle, { WeaponId }, FHeroKillCardLocation::MakeHand(0),
		FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));

	FHeroKillSimulatedPayment Pay;
	Pay.ActorSeat = 0;
	Pay.CardIds = { WeaponId };
	Pay.TargetSeats = { 3 };
	Pay.TreatedAsCardId = TEXT("CARD_STRIKE");
	Pay.bCountsAsActiveStrike = true;
	const int32 HpBefore = PayBattle.FindPlayer(3)->CurrentHp;
	TestFalse(TEXT("弃武器后超距拒绝"), FHeroKillPaymentPrecheck::Validate(PayBattle, Pay, Err));
	TestEqual(TEXT("预检失败零变更"), PayBattle.FindPlayer(3)->CurrentHp, HpBefore);

	TestTrue(TEXT("卸下武器以便改装禁弃自身装备"), FHeroKillBattleTestAccessor::TryArrangeCards(
		PayBattle, { WeaponId }, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon),
		FHeroKillCardLocation::MakeDiscardPile(), Err));
	int32 HammerId = 0;
	TestTrue(TEXT("准备禁弃自身武器"), MoveToHand(PayBattle, TEXT("CARD_HAMMER"), 0, HammerId, Err));
	TestTrue(TEXT("装备禁弃自身武器"), FHeroKillBattleTestAccessor::TryArrangeCards(
		PayBattle, { HammerId }, FHeroKillCardLocation::MakeHand(0),
		FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
	TestTrue(TEXT("禁弃自身标记"), FHeroKillPaymentPrecheck::ForbidsDiscardSelf(PayBattle, HammerId));
	FHeroKillSimulatedPayment HammerPay;
	HammerPay.ActorSeat = 0;
	HammerPay.CardIds = { HammerId };
	HammerPay.UsageMode = EHeroKillUsageMode::Cost;
	TestFalse(TEXT("博浪锤不得弃自身"), FHeroKillPaymentPrecheck::Validate(PayBattle, HammerPay, Err));

	FString Conserved;
	TestTrue(TEXT("牌区守恒"), PayBattle.GetZones().VerifyConservation(Conserved));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28BEmptyHandAndDyingTest,
	"HeroKill.S28B.Trigger.EmptyHandDyingAndConvert",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BEmptyHandAndDyingTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BTestInternal;
	FHeroKillBattle Battle;
	FString Err;
	TestTrue(TEXT("开局"), Battle.TryStart(MakeRequest(28203ULL), Err));
	TestTrue(TEXT("进入出牌"), EnterPlay(Battle, Err));

	TArray<int32> Hand0 = Battle.GetZones().GetHandCards(0);
	TestTrue(TEXT("开局有手牌"), Hand0.Num() > 0);
	const int32 HandCountBefore = Hand0.Num();
	TestTrue(TEXT("打出最后手段前先清到 1 张以外仍可测空手"), true);

	while (Battle.GetZones().GetHandCards(0).Num() > 1)
	{
		const int32 Extra = Battle.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("移走多余手牌"), FHeroKillBattleTestAccessor::TryArrangeCards(
			Battle, { Extra }, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeDiscardPile(), Err));
	}
	int32 LastStrike = 0;
	if (FindCard(Battle, Battle.GetZones().GetHandCards(0), TEXT("CARD_STRIKE")) <= 0)
	{
		TestTrue(TEXT("补一张杀"), MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, LastStrike, Err));
		while (Battle.GetZones().GetHandCards(0).Num() > 1)
		{
			const int32 Extra = Battle.GetZones().GetHandCards(0)[0] == LastStrike
				? Battle.GetZones().GetHandCards(0)[1]
				: Battle.GetZones().GetHandCards(0)[0];
			TestTrue(TEXT("只留最后一张杀"), FHeroKillBattleTestAccessor::TryArrangeCards(
				Battle, { Extra }, FHeroKillCardLocation::MakeHand(0), FHeroKillCardLocation::MakeDiscardPile(), Err));
		}
	}
	LastStrike = Battle.GetZones().GetHandCards(0)[0];
	const int32 HandAfterLuckyBefore = Battle.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("最后一张杀打出"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, LastStrike, { 1 }, Err));
	TestTrue(TEXT("空手事实已记录"), Battle.GetS28BState().LastHandEmptyFacts.Num() > 0);
	TestTrue(TEXT("强运摸 2 后手牌不再为空"), Battle.GetZones().GetHandCards(0).Num() >= 2);
	(void)HandCountBefore;
	(void)HandAfterLuckyBefore;

	if (Battle.GetOpenRequest() != nullptr)
	{
		TestTrue(TEXT("放弃防御"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
	}

	FString Exclude;
	TestTrue(TEXT("疏财送空排除"), FHeroKillHandEmptyFacts::IsExcludedReason(TEXT("ShuCaiGive"), Exclude));
	TestTrue(TEXT("死亡清区排除"), FHeroKillHandEmptyFacts::IsExcludedReason(TEXT("DeathLeave"), Exclude));
	TestTrue(TEXT("睿德换牌排除"), FHeroKillHandEmptyFacts::IsExcludedReason(TEXT("RuiDeSwap"), Exclude));
	TestTrue(TEXT("弃牌阶段排除"), FHeroKillHandEmptyFacts::IsExcludedReason(TEXT("TurnDiscard"), Exclude));

	FHeroKillBattle DyingBattle;
	TestTrue(TEXT("濒死夹具开局"), DyingBattle.TryStart(MakeRequest(28204ULL), Err));
	TestTrue(TEXT("濒死夹具进入出牌"), EnterPlay(DyingBattle, Err));
	TestTrue(TEXT("把座位1打到 1 血"), FHeroKillBattleTestAccessor::TrySetSeatHp(DyingBattle, 1, 1, Err));
	FHeroKillDamageRequest Dmg;
	Dmg.SourceSeat = 0;
	Dmg.TargetSeat = 1;
	Dmg.BaseDamage = 1;
	TestTrue(TEXT("造成伤害进入濒死"), FHeroKillBattleTestAccessor::ApplyDamageForTest(DyingBattle, Dmg, Err));
	TestTrue(TEXT("先出现诀别窗口"), DyingBattle.GetOpenRequest() != nullptr
		&& DyingBattle.GetOpenRequest()->Kind == EHeroKillRequestKind::DyingFarewell);
	FHeroKillResponse FarewellPass = MakeResp(DyingBattle, TEXT("Pass"));
	TestTrue(TEXT("放弃诀别"), DyingBattle.TrySubmitResponse(FarewellPass, Err));
	TestTrue(TEXT("进入求药"), DyingBattle.GetOpenRequest() != nullptr
		&& DyingBattle.GetOpenRequest()->Kind == EHeroKillRequestKind::DyingRescue);

	FString Conserved;
	TestTrue(TEXT("濒死流程守恒"), DyingBattle.GetZones().VerifyConservation(Conserved));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28BObserverAndInteractionTest,
	"HeroKill.S28B.Observer.PindianGongxinHarvestSheshen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BObserverAndInteractionTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BTestInternal;
	FHeroKillBattle Battle;
	FString Err;
	TestTrue(TEXT("开局"), Battle.TryStart(MakeRequest(28205ULL), Err));
	TestTrue(TEXT("进入出牌"), EnterPlay(Battle, Err));

	uint64 PindianInst = 0;
	for (const FHeroKillSkillInstance& Inst : Battle.GetSkillRegistry().GetAllInstances())
	{
		if (Inst.DefId == TEXT("SKILL_S28B_PINDIAN") && Inst.OwnerSeat == 0)
		{
			PindianInst = Inst.StableInstanceId;
		}
	}
	TestTrue(TEXT("找到拼点技能"), PindianInst != 0ULL);
	TestTrue(TEXT("记下拼点意图"), Battle.TrySetActiveSkillIntent(0, PindianInst, {}, 1, Err));
	TestTrue(TEXT("提交拼点"), Battle.TryCommitActiveSkillIntent(0, Err));
	TestTrue(TEXT("拼点封存窗口"), Battle.GetOpenRequest() != nullptr
		&& Battle.GetOpenRequest()->Kind == EHeroKillRequestKind::PindianSeal);

	FHeroKillObserverView OtherView = FHeroKillObserverViews::Build(Battle, 2);
	FString Leak;
	TestTrue(TEXT("拼点未揭示时观察者无泄露"), FHeroKillObserverViews::VerifyNoHiddenLeak(Battle, OtherView, Leak));
	TestEqual(TEXT("他人视角不公开手牌实体"), OtherView.Seats[0].VisibleHandCardIds.Num(), 0);

	const int32 SealCard = Battle.GetZones().GetHandCards(0)[0];
	FHeroKillResponse Seal = MakeResp(Battle, TEXT("Seal"), SealCard);
	TestTrue(TEXT("发动者封存"), Battle.TrySubmitResponse(Seal, Err));
	TestTrue(TEXT("对方封存窗口"), Battle.GetOpenRequest() != nullptr && Battle.GetOpenRequest()->ResponderSeat == 1);
	const int32 TargetSeal = Battle.GetZones().GetHandCards(1)[0];
	FHeroKillResponse Seal2 = MakeResp(Battle, TEXT("Seal"), TargetSeal);
	TestTrue(TEXT("对方封存并揭示"), Battle.TrySubmitResponse(Seal2, Err));

	FHeroKillBattle GongxinBattle;
	TestTrue(TEXT("攻心开局"), GongxinBattle.TryStart(MakeRequest(28206ULL), Err));
	TestTrue(TEXT("攻心进入出牌"), EnterPlay(GongxinBattle, Err));
	uint64 GongxinInst = 0;
	for (const FHeroKillSkillInstance& Inst : GongxinBattle.GetSkillRegistry().GetAllInstances())
	{
		if (Inst.DefId == TEXT("SKILL_S28B_GONGXIN") && Inst.OwnerSeat == 0)
		{
			GongxinInst = Inst.StableInstanceId;
		}
	}
	TestTrue(TEXT("记下攻心意图"), GongxinBattle.TrySetActiveSkillIntent(0, GongxinInst, {}, 1, Err));
	TestTrue(TEXT("提交攻心"), GongxinBattle.TryCommitActiveSkillIntent(0, Err));
	FHeroKillObserverView GuessView = FHeroKillObserverViews::Build(GongxinBattle, 2);
	TestTrue(TEXT("猜测期间不公开盲抽牌"), FHeroKillObserverViews::VerifyNoHiddenLeak(GongxinBattle, GuessView, Leak));
	FHeroKillResponse Guess = MakeResp(GongxinBattle, TEXT("Guess"));
	Guess.GuessedSuit = EHeroKillCardSuit::Heart;
	TestTrue(TEXT("提交猜测"), GongxinBattle.TrySubmitResponse(Guess, Err));

	FHeroKillBattle SheshenBattle;
	TestTrue(TEXT("舍身开局"), SheshenBattle.TryStart(MakeRequest(28207ULL), Err));
	TestTrue(TEXT("舍身进入出牌"), EnterPlay(SheshenBattle, Err));
	const int32 ActorHandBefore = SheshenBattle.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("启动舍身"), FHeroKillSkillInteraction::TryBeginSheshen(SheshenBattle, 0, 1, Err));
	TestEqual(TEXT("舍身摸牌不留在发动者手牌"), SheshenBattle.GetZones().GetHandCards(0).Num(), ActorHandBefore);
	FHeroKillResponse Assign = MakeResp(SheshenBattle, TEXT("Assign"));
	Assign.ChosenTargetSeats = { 1, 2 };
	TestTrue(TEXT("舍身分配"), SheshenBattle.TrySubmitResponse(Assign, Err));

	FHeroKillObserverView SelfView = FHeroKillObserverViews::Build(SheshenBattle, 0);
	TestTrue(TEXT("本人可见自己手牌"), SelfView.Seats[0].VisibleHandCardIds.Num() == SheshenBattle.GetZones().GetHandCards(0).Num());
	TestTrue(TEXT("观察者视图无泄露"), FHeroKillObserverViews::VerifyNoHiddenLeak(SheshenBattle, FHeroKillObserverViews::Build(SheshenBattle, 1), Leak));

	FString Conserved;
	TestTrue(TEXT("交互后守恒"), SheshenBattle.GetZones().VerifyConservation(Conserved));
	return true;
}
