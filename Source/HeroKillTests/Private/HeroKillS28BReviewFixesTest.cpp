// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28B 第 1 轮审核反例：模拟支付读回、统一响应能力、拼点脱敏、非法交互重试、濒死顺序、攻心舍身牌区与自选顺序分组。
// 依赖：HeroKillCore 与 UE AutomationTest。
// 生命周期边界：纯内存隔离夹具，禁止正式英雄 ID。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Decks/HeroKillHandEmptyFacts.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Events/HeroKillObserverView.h"
#include "Events/HeroKillPaymentPrecheck.h"
#include "Misc/AutomationTest.h"
#include "Skills/HeroKillSkillExecutor.h"
#include "Skills/HeroKillSkillInteraction.h"

namespace HeroKillS28BFixInternal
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

	FHeroKillSkillDefinition MakeSkill(const FString& Id, EHeroKillSkillTriggerMode Mode, const TCHAR* Handler)
	{
		FHeroKillSkillDefinition Def;
		Def.SkillId = Id;
		Def.Name = Id;
		Def.TriggerMode = Mode;
		Def.TargetRule = TEXT("Other");
		Def.bEnabled = true;
		FHeroKillEffectSpec Spec;
		Spec.HandlerId = Handler;
		Def.Effects.Add(Spec);
		Def.EffectHandlerIds.Add(Handler);
		return Def;
	}

	FHeroKillBattleStartRequest MakeReq(uint64 Id, int32 Seats = 3)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = Id;
		Req.RuleSetId = TEXT("R1");
		Req.ContentVersion = TEXT("0.2.0");
		Req.BattleSeed = 28021ULL;
		Req.OpeningCardsPerSeat = 3;
		Req.DrawPerTurn = 2;
		Req.HandLimitOverride = 10;
		Req.LoadoutMode = EHeroKillLoadoutMode::Official;

		FHeroKillCardDefinition Strike = MakeCard(TEXT("CARD_STRIKE"), EHeroKillCardCategory::Basic, TEXT("EFF_DEAL_DAMAGE"), TEXT("Damage"), 1);
		Strike.ResponseCardIds = { TEXT("CARD_DODGE") };
		Req.CardsById.Add(Strike.CardId, Strike);
		Req.CardsById.Add(TEXT("CARD_DODGE"), MakeCard(TEXT("CARD_DODGE"), EHeroKillCardCategory::Basic, TEXT("EFF_NONE")));
		FHeroKillCardDefinition Peach = MakeCard(TEXT("CARD_PEACH"), EHeroKillCardCategory::Basic, TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1);
		Req.CardsById.Add(Peach.CardId, Peach);
		FHeroKillCardDefinition Tally = MakeCard(TEXT("CARD_TALLY"), EHeroKillCardCategory::Equipment, TEXT("EFF_STAT_UNLIMITED_STRIKE"));
		Tally.SubCategory = TEXT("Weapon");
		Req.CardsById.Add(Tally.CardId, Tally);
		FHeroKillCardDefinition Weapon = MakeCard(TEXT("CARD_WEAPON"), EHeroKillCardCategory::Equipment, TEXT("EFF_STAT_ATTACK_RANGE"), TEXT("AttackRange"), 3);
		Weapon.SubCategory = TEXT("Weapon");
		Req.CardsById.Add(Weapon.CardId, Weapon);
		FHeroKillCardDefinition Armor = MakeCard(TEXT("CARD_ARMOR"), EHeroKillCardCategory::Equipment, TEXT("EFF_NONE"));
		Armor.SubCategory = TEXT("Armor");
		Req.CardsById.Add(Armor.CardId, Armor);
		Req.CardsById.Add(TEXT("CARD_DUEL"), MakeCard(TEXT("CARD_DUEL"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE")));
		Req.CardsById.Add(TEXT("CARD_HARVEST"), MakeCard(TEXT("CARD_HARVEST"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE")));

		FHeroKillSkillDefinition Farewell = MakeSkill(TEXT("SKILL_FIX_FAREWELL"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("EFF_DYING_FAREWELL"));
		Req.SkillsById.Add(Farewell.SkillId, Farewell);
		Req.SkillsById.Add(TEXT("SKILL_FIX_REVIVE"), MakeSkill(TEXT("SKILL_FIX_REVIVE"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("EFF_DYING_REVIVE")));
		Req.SkillsById.Add(TEXT("SKILL_FIX_POISON"), MakeSkill(TEXT("SKILL_FIX_POISON"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("EFF_DYING_POISON")));
		Req.SkillsById.Add(TEXT("SKILL_FIX_LUCKY"), MakeSkill(TEXT("SKILL_FIX_LUCKY"), EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("EFF_HAND_EMPTY_DRAW")));
		Req.SkillsById.Add(TEXT("SKILL_FIX_PINDIAN"), MakeSkill(TEXT("SKILL_FIX_PINDIAN"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_PINDIAN")));
		Req.SkillsById.Add(TEXT("SKILL_FIX_GONGXIN"), MakeSkill(TEXT("SKILL_FIX_GONGXIN"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_GONGXIN")));
		FHeroKillSkillDefinition DodgeConv = MakeSkill(TEXT("SKILL_FIX_DODGECONV"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_VIRTUAL_CARD_CONVERT"));
		DodgeConv.Cost.CardCount = 1;
		DodgeConv.Effects[0].Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DODGE")));
		Req.SkillsById.Add(DodgeConv.SkillId, DodgeConv);
		FHeroKillSkillDefinition OptA = MakeSkill(TEXT("SKILL_FIX_OPTA"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("EFF_DRAW_CARDS"));
		OptA.ListenTiming = TEXT("PlayPhaseStart");
		OptA.TargetRule = TEXT("Self");
		OptA.bAskBeforeRoll = true;
		Req.SkillsById.Add(OptA.SkillId, OptA);
		FHeroKillSkillDefinition OptB = MakeSkill(TEXT("SKILL_FIX_OPTB"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("EFF_DRAW_CARDS"));
		OptB.ListenTiming = TEXT("PlayPhaseStart");
		OptB.TargetRule = TEXT("Self");
		OptB.bAskBeforeRoll = true;
		Req.SkillsById.Add(OptB.SkillId, OptB);

		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_FIX");
		Deck.Name = TEXT("S28B 整改夹具牌表");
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
		Add(TEXT("CARD_STRIKE"), 24);
		Add(TEXT("CARD_DODGE"), 20);
		Add(TEXT("CARD_PEACH"), 16);
		Add(TEXT("CARD_TALLY"), 4);
		Add(TEXT("CARD_WEAPON"), 4);
		Add(TEXT("CARD_ARMOR"), 4);
		Add(TEXT("CARD_DUEL"), 2);
		Add(TEXT("CARD_HARVEST"), 2);
		Req.Deck = Deck;

		for (int32 Seat = 0; Seat < Seats; ++Seat)
		{
			FHeroKillBattleSeatConfig S;
			S.Hero = MakeHero(FString::Printf(TEXT("H_FIX_%d"), Seat), (Seat % 2 == 1) ? EHeroKillGender::Female : EHeroKillGender::Male);
			S.Faction = (Seat == Seats - 1) ? EHeroKillBattleFaction::Enemy : EHeroKillBattleFaction::Ally;
			S.bIsHuman = Seat == 0;
			if (Seat == 0) S.Hero.InnateSkillIds = { TEXT("SKILL_FIX_LUCKY"), TEXT("SKILL_FIX_PINDIAN"), TEXT("SKILL_FIX_GONGXIN"), TEXT("SKILL_FIX_OPTA"), TEXT("SKILL_FIX_OPTB") };
			if (Seat == 1)
			{
				S.Hero.Gender = EHeroKillGender::Male;
				S.Hero.InnateSkillIds = { TEXT("SKILL_FIX_FAREWELL"), TEXT("SKILL_FIX_REVIVE"), TEXT("SKILL_FIX_DODGECONV"), TEXT("SKILL_FIX_OPTA"), TEXT("SKILL_FIX_OPTB") };
			}
			if (Seat == Seats - 1) S.Hero.InnateSkillIds = { TEXT("SKILL_FIX_POISON") };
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BFixPaymentTest, "HeroKill.S28B.Review.PaymentSimulatedTally",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BFixPaymentTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BFixInternal;
	FHeroKillBattle Battle;
	FString Err;
	if (!TestTrue(TEXT("开局"), Battle.TryStart(MakeReq(28301ULL, 7), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
	int32 Tally = 0, Strike = 0;
	TestTrue(TEXT("虎符入手"), MoveToHand(Battle, TEXT("CARD_TALLY"), 0, Tally, Err));
	TestTrue(TEXT("装备虎符"), FHeroKillBattleTestAccessor::TryArrangeCards(
		Battle, { Tally }, FHeroKillCardLocation::MakeHand(0),
		FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
	TestTrue(TEXT("准备杀"), MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Strike, Err));
	TestTrue(TEXT("第一次出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, Strike, { 1 }, Err));
	TestTrue(TEXT("目标放弃"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
	TestEqual(TEXT("已用 1 次"), Battle.GetStrikeUsesThisTurn(), 1);

	FHeroKillSimulatedPayment Keep;
	Keep.ActorSeat = 0;
	Keep.TargetSeats = { 1 };
	Keep.TreatedAsCardId = TEXT("CARD_STRIKE");
	Keep.bCountsAsActiveStrike = true;
	TestTrue(TEXT("保留虎符仍可再杀"), FHeroKillPaymentPrecheck::Validate(Battle, Keep, Err));

	FHeroKillSimulatedPayment Remove = Keep;
	Remove.CardIds = { Tally };
	Remove.UsageMode = EHeroKillUsageMode::Convert;
	TestFalse(TEXT("移除唯一虎符后不得再杀"), FHeroKillPaymentPrecheck::Validate(Battle, Remove, Err));

	int32 Strike2 = 0;
	TestTrue(TEXT("再取杀"), MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Strike2, Err));
	const int32 HandBefore = Battle.GetZones().GetHandCards(0).Num();
	TestFalse(TEXT("真实提交失败"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, Tally, { 1 }, Err));
	TestEqual(TEXT("失败零变更"), Battle.GetZones().GetHandCards(0).Num(), HandBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BFixResponseTest, "HeroKill.S28B.Review.UnifiedResponseWindows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BFixResponseTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BFixInternal;
	FHeroKillBattle Battle;
	FString Err;
	if (!TestTrue(TEXT("开局"), Battle.TryStart(MakeReq(28302ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
	int32 Strike = 0, Dodge = 0;
	TestTrue(TEXT("杀"), MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Strike, Err));
	TestTrue(TEXT("闪"), MoveToHand(Battle, TEXT("CARD_DODGE"), 1, Dodge, Err));
	TestTrue(TEXT("出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, Strike, { 1 }, Err));

	FHeroKillResponse Fake = MakeResp(Battle, TEXT("Defend"), Strike);
	Fake.UsageMode = EHeroKillUsageMode::Convert;
	Fake.SourceInstanceId = FindInst(Battle, 1, TEXT("SKILL_FIX_FAREWELL"));
	TestFalse(TEXT("诀别实例不能转化防御"), Battle.TrySubmitResponse(Fake, Err));
	TestTrue(TEXT("失败后请求仍在"), Battle.GetOpenRequest() && Battle.GetOpenRequest()->bOpen);

	FHeroKillResponse Zero = MakeResp(Battle, TEXT("Defend"));
	Zero.SourceInstanceId = FindInst(Battle, 1, TEXT("SKILL_FIX_FAREWELL"));
	TestFalse(TEXT("无防具零底牌拒绝"), Battle.TrySubmitResponse(Zero, Err));

	FHeroKillBattleTestAccessor::SetRequiredDefendCountForTest(Battle, 2);
	TestTrue(TEXT("第一闪"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Defend"), Dodge), Err));
	TestTrue(TEXT("第二闪独立窗口"), Battle.GetOpenRequest() && Battle.GetOpenRequest()->Kind == EHeroKillRequestKind::StrikeDefend);
	int32 Dodge2 = 0;
	TestTrue(TEXT("第二张闪"), MoveToHand(Battle, TEXT("CARD_DODGE"), 1, Dodge2, Err));
	TestTrue(TEXT("第二闪完成防御"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Defend"), Dodge2), Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BFixPindianDyingTest, "HeroKill.S28B.Review.PindianLeakDyingOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BFixPindianDyingTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BFixInternal;
	FHeroKillBattle Battle;
	FString Err;
	if (!TestTrue(TEXT("开局"), Battle.TryStart(MakeReq(28303ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }
	const uint64 Pindian = FindInst(Battle, 0, TEXT("SKILL_FIX_PINDIAN"));
	if (!TestTrue(TEXT("拼点意图"), Battle.TrySetActiveSkillIntent(0, Pindian, {}, 1, Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("提交拼点"), Battle.TryCommitActiveSkillIntent(0, Err))) { AddError(Err); return false; }
	if (Battle.GetZones().GetHandCards(0).Num() <= 0) { AddError(TEXT("拼点发动者无手牌")); return false; }
	const int32 SealCard = Battle.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("首次封存"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Seal"), SealCard), Err));
	FHeroKillObserverView View1 = FHeroKillObserverViews::Build(Battle, 1);
	FString Leak;
	TestTrue(TEXT("首次封存后无日志泄露"), FHeroKillObserverViews::VerifyNoHiddenLeak(Battle, View1, Leak));
	for (const FString& Line : View1.VisibleLog)
	{
		TestFalse(TEXT("战报不含封存实体号"), Line.Contains(FString::Printf(TEXT("Card=%d"), SealCard)));
	}
	const int32 Seal2 = Battle.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("对方封存"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Seal"), Seal2), Err));
	FHeroKillObserverView View2 = FHeroKillObserverViews::Build(Battle, 2);
	TestEqual(TEXT("揭示后公开两张拼点牌"), View2.RevealedPindianCardIds.Num(), 2);

	FHeroKillBattle Dying;
	FHeroKillBattleStartRequest DyingReq = MakeReq(28304ULL);
	DyingReq.FirstActiveSeat = 2;
	if (!TestTrue(TEXT("濒死开局"), Dying.TryStart(DyingReq, Err))) { AddError(Err); return false; }
	TestTrue(TEXT("座位1一血"), FHeroKillBattleTestAccessor::TrySetSeatHp(Dying, 1, 1, Err));
	FHeroKillDamageRequest Dmg;
	Dmg.SourceSeat = 0;
	Dmg.TargetSeat = 1;
	Dmg.BaseDamage = 1;
	TestTrue(TEXT("进入濒死"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Dying, Dmg, Err));
	TestTrue(TEXT("先诀别"), Dying.GetOpenRequest() && Dying.GetOpenRequest()->Kind == EHeroKillRequestKind::DyingFarewell);
	TestTrue(TEXT("放弃诀别"), Dying.TrySubmitResponse(MakeResp(Dying, TEXT("Pass")), Err));
	TestTrue(TEXT("求药按环形从回合归属者开始"), Dying.GetOpenRequest() && Dying.GetOpenRequest()->ResponderSeat == 2);
	TestTrue(TEXT("敌方席无普通救援"), Dying.GetOpenRequest() && !Dying.GetOpenRequest()->AllowedActions.Contains(TEXT("Rescue")));
	TestTrue(TEXT("敌方席可鸩杀"), Dying.GetOpenRequest() && Dying.GetOpenRequest()->AllowedActions.Contains(TEXT("Poison")));
	int32 Peach = 0;
	TestTrue(TEXT("准备药"), MoveToHand(Dying, TEXT("CARD_PEACH"), 2, Peach, Err));
	FHeroKillResponse Poison = MakeResp(Dying, TEXT("Poison"), Peach);
	TestTrue(TEXT("鸩杀立即死亡"), Dying.TrySubmitResponse(Poison, Err));
	TestFalse(TEXT("鸩杀后不再求药"), Dying.IsDying());
	TestFalse(TEXT("濒死者已死亡"), Dying.FindPlayer(1)->bAlive);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BFixInteractionOrderTest, "HeroKill.S28B.Review.InteractionRetryAndOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BFixInteractionOrderTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BFixInternal;
	FHeroKillBattle Battle;
	FString Err;
	if (!TestTrue(TEXT("开局"), Battle.TryStart(MakeReq(28305ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("出牌"), EnterPlay(Battle, Err))) { AddError(Err); return false; }

	const int32 ActorHand = Battle.GetZones().GetHandCards(0).Num();
	if (!TestTrue(TEXT("舍身"), FHeroKillSkillInteraction::TryBeginSheshen(Battle, 0, 1, Err)))
	{
		AddError(Err);
		return false;
	}
	if (!TestNotNull(TEXT("舍身分配请求"), Battle.GetOpenRequest()))
	{
		return false;
	}
	const uint64 Seq = Battle.GetOpenRequest()->RequestSeq;
	FHeroKillResponse Bad = MakeResp(Battle, TEXT("Assign"));
	Bad.ChosenTargetSeats = { 1, 7 };
	TestFalse(TEXT("非法分配拒绝"), Battle.TrySubmitResponse(Bad, Err));
	TestFalse(TEXT("非法分配不封口"), Battle.IsInternalFaulted());
	TestTrue(TEXT("原请求可重试"), Battle.GetOpenRequest() && Battle.GetOpenRequest()->RequestSeq == Seq);
	FHeroKillResponse Good = MakeResp(Battle, TEXT("Assign"));
	Good.ChosenTargetSeats = { 1, 2 };
	TestTrue(TEXT("合法分配"), Battle.TrySubmitResponse(Good, Err));
	TestEqual(TEXT("舍身不改发动者手牌数"), Battle.GetZones().GetHandCards(0).Num(), ActorHand);

	FHeroKillBattle Gongxin;
	TestTrue(TEXT("攻心开局"), Gongxin.TryStart(MakeReq(28306ULL), Err));
	TestTrue(TEXT("攻心出牌"), EnterPlay(Gongxin, Err));
	TestTrue(TEXT("目标一血"), FHeroKillBattleTestAccessor::TrySetSeatHp(Gongxin, 1, 1, Err));
	const uint64 GongxinId = FindInst(Gongxin, 0, TEXT("SKILL_FIX_GONGXIN"));
	TestTrue(TEXT("攻心意图"), Gongxin.TrySetActiveSkillIntent(0, GongxinId, {}, 1, Err));
	TestTrue(TEXT("提交攻心"), Gongxin.TryCommitActiveSkillIntent(0, Err));
	TestTrue(TEXT("猜测前已冻结"), Gongxin.GetS28BState().Interaction.RevealedCardId > 0);
	FHeroKillObserverView GuessView = FHeroKillObserverViews::Build(Gongxin, 2);
	TestEqual(TEXT("猜测前不公开冻结牌"), GuessView.GongxinSettlementCardId, 0);
	FHeroKillResponse Guess = MakeResp(Gongxin, TEXT("Guess"));
	Guess.GuessedSuit = EHeroKillCardSuit::Spade;
	TestTrue(TEXT("猜错走伤害"), Gongxin.TrySubmitResponse(Guess, Err));
	TestTrue(TEXT("一血猜错必须进入濒死"), Gongxin.IsDying());
	TestTrue(TEXT("濒死者仍存活待救"), Gongxin.FindPlayer(1)->bAlive);

	FHeroKillBattle OrderBattle;
	TestTrue(TEXT("顺序开局"), OrderBattle.TryStart(MakeReq(28307ULL), Err));
	TestTrue(TEXT("触发同级可选"), FHeroKillSkillExecutor::TryTriggerTiming(OrderBattle, TEXT("PlayPhaseStart"), true, 0, {}, Err));
	TestTrue(TEXT("先出自选顺序"), OrderBattle.GetOpenRequest() && OrderBattle.GetOpenRequest()->Kind == EHeroKillRequestKind::SkillOrderChoice);
	FHeroKillResponse Order = MakeResp(OrderBattle, TEXT("SubmitOrder"));
	Order.OrderedSkillInstanceIds = OrderBattle.GetOpenRequest()->PendingSkillInstanceIds;
	if (Order.OrderedSkillInstanceIds.Num() >= 2)
	{
		Order.OrderedSkillInstanceIds.Swap(0, 1);
	}
	TestTrue(TEXT("提交自选顺序"), OrderBattle.TrySubmitResponse(Order, Err));
	TestTrue(TEXT("随后确认窗口"), OrderBattle.GetOpenRequest() && OrderBattle.GetOpenRequest()->Kind == EHeroKillRequestKind::SkillConfirm);
	TestTrue(TEXT("放弃本项"), OrderBattle.TrySubmitResponse(MakeResp(OrderBattle, TEXT("Decline")), Err));

	FString Exclude;
	TestTrue(TEXT("疏财排除"), FHeroKillHandEmptyFacts::IsExcludedReason(TEXT("ShuCaiGive"), Exclude));
	TestTrue(TEXT("舍身直接分配排除"), FHeroKillHandEmptyFacts::IsExcludedReason(TEXT("SheshenDraw"), Exclude));

	FHeroKillBattle Harvest;
	if (!TestTrue(TEXT("五谷开局"), Harvest.TryStart(MakeReq(28308ULL), Err))) { AddError(Err); return false; }
	if (!TestTrue(TEXT("五谷出牌"), EnterPlay(Harvest, Err))) { AddError(Err); return false; }
	int32 HarvestCard = 0;
	TestTrue(TEXT("五谷入手"), MoveToHand(Harvest, TEXT("CARD_HARVEST"), 0, HarvestCard, Err));
	TestTrue(TEXT("启动五谷"), FHeroKillBattleTestAccessor::TryBeginHarvestPoolForTest(Harvest, HarvestCard, { 0, 1, 2 }, 3, Err));
	for (int32 Seat = 0; Seat < 3; ++Seat)
	{
		FHeroKillObserverView View = FHeroKillObserverViews::Build(Harvest, Seat);
		TestTrue(TEXT("五谷亮牌池对各席公开"), View.PublicPoolCardIds.Num() > 0);
		FString Leak;
		TestTrue(TEXT("五谷观察者无暗手泄露"), FHeroKillObserverViews::VerifyNoHiddenLeak(Harvest, View, Leak));
		if (Harvest.GetOpenRequest() && Harvest.GetOpenRequest()->Kind == EHeroKillRequestKind::PoolSelectCard)
		{
			const int32 Pick = Harvest.GetOpenRequest()->PoolCardIds[0];
			TestTrue(TEXT("逐席选牌"), Harvest.TrySubmitResponse(MakeResp(Harvest, TEXT("Pick"), Pick), Err));
		}
	}

	FString Conserved;
	TestTrue(TEXT("五谷局守恒"), Harvest.GetZones().VerifyConservation(Conserved));
	return true;
}
