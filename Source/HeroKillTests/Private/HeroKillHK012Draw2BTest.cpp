// 版权与工程归属：HeroKill
// 职责：HK-CORE-012 2B 专项正反例（其余 8 处摸牌入口 D04 挂起与回执闭环、012-R3-N1 先于 S08 恢复、成功计次预占与同来源嵌套竞争、杀之贪等待抽空、两段式舍身待分配 D04 与五谷/舍身无普通 D05）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，不触碰正式牌/将/印资产。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HK012Draw2BTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeBaseConfig(uint64 Id, int32 OpeningCards, int32 DeckCount, bool bStartInPlay, bool bAllowRecycle = true)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = OpeningCards;
		Cfg.bStartInPlayPhase = bStartInPlay;
		Cfg.BaseDrawPerTurn = 2;
		Cfg.Deck.DeckId = TEXT("DECK_HK012_2B");
		Cfg.Deck.Name = TEXT("HK012 2B 摸牌入口夹具");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = bAllowRecycle;
		for (int32 i = 0; i < DeckCount; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = TEXT("CARD_OTHER");
			E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < 2; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4;
			Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}

	static FHKFlowListenerSpec MakeD04Hold(int32 OwnerSeat, const FString& SkillId)
	{
		FHKFlowListenerSpec Spec;
		Spec.Registration.Category = EHKSourceCategory::Innate;
		Spec.Registration.OwnerSeat = OwnerSeat;
		Spec.Registration.SkillId = SkillId;
		Spec.Registration.HandlerId = TEXT("EFF_PROBE");
		Spec.Registration.ListenMoment = EHKAtomicMoment::D04;
		Spec.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Spec.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Spec.Registration.bMandatory = false;
		Spec.bAskConfirm = true;
		Spec.Action = EHKFlowListenerAction::SuspendConfirmOnly;
		return Spec;
	}

	static FHKFlowListenerSpec MakeDrawListener(int32 OwnerSeat, const FString& SkillId, EHKAtomicMoment Moment, bool bCountOnSuccessOnly, int32 LimitPerTurn, bool bAskConfirm)
	{
		FHKFlowListenerSpec Spec;
		Spec.Registration.Category = EHKSourceCategory::Innate;
		Spec.Registration.OwnerSeat = OwnerSeat;
		Spec.Registration.SkillId = SkillId;
		Spec.Registration.HandlerId = TEXT("EFF_DRAW");
		Spec.Registration.ListenMoment = Moment;
		Spec.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Spec.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Spec.Registration.bMandatory = !bAskConfirm;
		Spec.Registration.LimitPerTurn = LimitPerTurn;
		Spec.bAskConfirm = bAskConfirm;
		Spec.bCountOnSuccessOnly = bCountOnSuccessOnly;
		Spec.Action = EHKFlowListenerAction::DrawCards;
		Spec.IntParam = 1;
		return Spec;
	}

	static bool AdvanceFromStartToDraw(FHKBattleFlowKernel& K, FString& Err)
	{
		while (K.GetPhase() == EHeroKillTurnPhase::Start && !K.HasOpenRequest() && K.GetOutcome() == EHKBattleOutcome::InProgress)
		{
			if (!K.TryAdvancePhase(Err)) return false;
		}
		return K.GetPhase() == EHeroKillTurnPhase::Judgment;
	}

	static const FHKSourceInstance* FindSourceBySkill(const FHKBattleFlowKernel& K, const FString& SkillId)
	{
		for (const FHKSourceInstance& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.Spec.SkillId == SkillId) return &Inst;
		}
		return nullptr;
	}

	static int32 CountMoment(const TArray<FHKAtomicFactRecord>& Facts, EHKAtomicMoment Moment)
	{
		int32 Count = 0;
		for (const auto& F : Facts) if (F.Moment == Moment) ++Count;
		return Count;
	}

	static const FHKAtomicFactRecord* FindLastFact(const TArray<FHKAtomicFactRecord>& Facts, EHKAtomicMoment Moment)
	{
		for (int32 i = Facts.Num() - 1; i >= 0; --i)
		{
			if (Facts[i].Moment == Moment) return &Facts[i];
		}
		return nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK012ListenerDraw2BTest, "HeroKill.HK012.2B.ListenerDrawReceiptAndQuotaContention", HK012Draw2BTests::Flags)
bool FHK012ListenerDraw2BTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 监听摸牌等待 D04 时不提前发 S08（012-R3-N1），实得后 S08=1 且成功计次扣 1
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2BTests::MakeBaseConfig(20001ULL, 1, 8, false);
		Cfg.Listeners.Add(HK012Draw2BTests::MakeDrawListener(0, TEXT("SK_2B_L_DRAW"), EHKAtomicMoment::T04, true, 1, false));
		Cfg.Listeners.Add(HK012Draw2BTests::MakeD04Hold(1, TEXT("SK_2B_D04_HOLD")));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("监听摸牌正例开局"), K.TryStart(Cfg, Err))) return false;
		const int32 PileBefore = K.GetZones().GetDrawPile().Num();
		TestTrue(TEXT("推进至T04触发监听摸牌并挂起D04"), K.TryAdvancePhase(Err) && K.HasOpenRequest());
		TestEqual(TEXT("D04等待时尚未发S08"), K.CountFactsByMoment(EHKAtomicMoment::S08), 0);
		TestEqual(TEXT("D04等待时尚未发D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
		TestEqual(TEXT("D04等待时牌堆未减"), K.GetZones().GetDrawPile().Num(), PileBefore);
		TestTrue(TEXT("释放D04后结清"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && !K.HasOpenRequest());
		const FHKAtomicFactRecord* S08 = HK012Draw2BTests::FindLastFact(K.GetPublishedFacts(), EHKAtomicMoment::S08);
		TestTrue(TEXT("实得后发S08且Amount=1"), S08 && S08->Amount == 1);
		const FHKSourceInstance* Src = HK012Draw2BTests::FindSourceBySkill(K, TEXT("SK_2B_L_DRAW"));
		TestTrue(TEXT("实得后成功计次扣1"), Src && Src->UsedThisTurn == 1);
	}

	// 2. 双空零张：D04 恢复后零实摸、S08=0、成功计次释放不扣额度
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2BTests::MakeBaseConfig(20002ULL, 1, 2, false);
		Cfg.Listeners.Add(HK012Draw2BTests::MakeDrawListener(0, TEXT("SK_2B_L_EMPTY"), EHKAtomicMoment::T04, true, 1, false));
		Cfg.Listeners.Add(HK012Draw2BTests::MakeD04Hold(1, TEXT("SK_2B_D04_EMPTY")));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("监听双空开局"), K.TryStart(Cfg, Err))) return false;
		TestTrue(TEXT("推进触发监听双空并挂起D04"), K.TryAdvancePhase(Err) && K.HasOpenRequest());
		TestEqual(TEXT("双空D04等待时尚未发S08"), K.CountFactsByMoment(EHKAtomicMoment::S08), 0);
		TestTrue(TEXT("释放D04后双空结清无故障"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && K.GetOutcome() == EHKBattleOutcome::InProgress && !K.HasOpenRequest());
		const FHKAtomicFactRecord* S08 = HK012Draw2BTests::FindLastFact(K.GetPublishedFacts(), EHKAtomicMoment::S08);
		TestTrue(TEXT("双空零张发S08且Amount=0"), S08 && S08->Amount == 0);
		const FHKSourceInstance* Src = HK012Draw2BTests::FindSourceBySkill(K, TEXT("SK_2B_L_EMPTY"));
		TestTrue(TEXT("双空零张释放预占不扣额度"), Src && Src->UsedThisTurn == 0);
	}

	// 3. 同来源最后一次额度嵌套竞争：监听 D04 再发起摸牌产生嵌套 D04，预占拦截自身重入
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2BTests::MakeBaseConfig(20003ULL, 1, 10, false);
		Cfg.Listeners.Add(HK012Draw2BTests::MakeDrawListener(0, TEXT("SK_2B_D04_RECURSE"), EHKAtomicMoment::D04, true, 1, false));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("同源嵌套竞争开局"), K.TryStart(Cfg, Err))) return false;
		if (!TestTrue(TEXT("推进至摸牌"), HK012Draw2BTests::AdvanceFromStartToDraw(K, Err))) return false;
		const int32 Hand0Before = K.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("正常摸2加监听摸1无递归失控"), K.TryAdvancePhase(Err) && K.GetOutcome() == EHKBattleOutcome::InProgress && !K.HasOpenRequest());
		TestEqual(TEXT("共实摸3张（正常2+监听1）"), K.GetZones().GetHandCards(0).Num() - Hand0Before, 3);
		TestEqual(TEXT("仅发动1次S07"), K.CountFactsByMoment(EHKAtomicMoment::S07), 1);
		TestEqual(TEXT("仅结清1次S08"), K.CountFactsByMoment(EHKAtomicMoment::S08), 1);
		const FHKSourceInstance* Src = HK012Draw2BTests::FindSourceBySkill(K, TEXT("SK_2B_D04_RECURSE"));
		TestTrue(TEXT("同源最后额度恰扣1次"), Src && Src->UsedThisTurn == 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK012Greed2BTest, "HeroKill.HK012.2B.GreedDeferredFinalizeOnEmptyDuringD04", HK012Draw2BTests::Flags)
bool FHK012Greed2BTest::RunTest(const FString& Parameters)
{
	auto RunGreedCase = [this](const TCHAR* Label, uint64 BattleId, bool bEmptyDeckDuringWait) -> bool
	{
		FString Err;
		FHKBattleFlowStartConfig Cfg = HK012Draw2BTests::MakeBaseConfig(BattleId, 1, 4, true, false);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
		Cfg.Listeners.Add(HK012Draw2BTests::MakeD04Hold(1, TEXT("SK_2B_GREED_D04")));
		FHKSealSlotBinding Greed;
		Greed.SlotIndex = 1;
		Greed.SealId = TEXT("SEAL_GREED_2B");
		Greed.TargetSkillId = TEXT("CARD_STRIKE");
		Greed.Quadrant = EHKSealQuadrant::IndependentSupportSeal;
		Greed.IndependentHookKind = EHKProbHookKind::StrikeGreed;
		Greed.IndependentUnitKind = EHKProbUnitGranularity::PerTargetItem;
		Greed.IndependentBasePermyriad = 9999;
		Cfg.SeatSealLoadouts.Add(0, { Greed });

		FHKBattleFlowKernel K;
		if (!TestTrue(*FString::Printf(TEXT("%s_开局"), Label), K.TryStart(Cfg, Err))) return false;
		const int32 StrikeCard = K.GetZones().GetHandCards(0)[0];
		FHKStrikeActionInput SIn;
		SIn.AttackerSeat = 0; SIn.BackingCardIds = { StrikeCard }; SIn.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(*FString::Printf(TEXT("%s_出杀命中"), Label), K.TryBeginStrike(SIn, Ev, Err) && K.HasOpenRequest());
		TestTrue(*FString::Printf(TEXT("%s_席1不闪进入杀之贪D04挂起"), Label), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && K.HasOpenRequest());
		TestEqual(*FString::Printf(TEXT("%s_D04挂起于窗口确认"), Label), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);

		bool bFoundUnfinalized = false;
		for (const auto& R : K.GetProbabilityRuntime().GetRecords())
		{
			if (R.SourceId == TEXT("SEAL_GREED_2B") && R.bSuccess && !R.bEffectFinalized) bFoundUnfinalized = true;
		}
		TestTrue(*FString::Printf(TEXT("%s_D04等待期间杀之贪尚未Finalize"), Label), bFoundUnfinalized);

		if (bEmptyDeckDuringWait)
		{
			while (!K.GetZones().GetDrawPile().IsEmpty())
			{
				TestTrue(TEXT("抽空牌堆移入手牌"), K.TestOnly_MoveCardDirect(K.GetZones().GetDrawPile()[0], FHeroKillCardLocation::MakeHand(1), Err));
			}
		}
		const int32 Hand0Before = K.GetZones().GetHandCards(0).Num();
		TestTrue(*FString::Printf(TEXT("%s_释放D04结清"), Label), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && !K.HasOpenRequest());
		TestEqual(*FString::Printf(TEXT("%s_实得张数符合预期"), Label), K.GetZones().GetHandCards(0).Num() - Hand0Before, bEmptyDeckDuringWait ? 0 : 1);

		bool bFinalizedAsExpected = false;
		for (const auto& R : K.GetProbabilityRuntime().GetRecords())
		{
			if (R.SourceId == TEXT("SEAL_GREED_2B") && R.bEffectFinalized && R.bEffectApplied == !bEmptyDeckDuringWait)
			{
				bFinalizedAsExpected = true;
			}
		}
		TestTrue(*FString::Printf(TEXT("%s_P04结清结果匹配真实回执"), Label), bFinalizedAsExpected);
		return true;
	};

	RunGreedCase(TEXT("杀之贪有牌"), 20011ULL, false);
	RunGreedCase(TEXT("杀之贪等待抽空"), 20012ULL, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK012OtherSites2BTest, "HeroKill.HK012.2B.LoadoutActiveAppendedJudgmentDelayed", HK012Draw2BTests::Flags)
bool FHK012OtherSites2BTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 普通主动技摸牌：D04 等待时无 S08，释放后摸 2 张发 S08
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2BTests::MakeBaseConfig(20021ULL, 1, 8, true);
		Cfg.Listeners.Add(HK012Draw2BTests::MakeD04Hold(1, TEXT("SK_2B_ACT_D04")));
		FHKActiveSkillSpec Act; Act.SkillId = TEXT("SK_2B_ACT"); Act.OwnerSeat = 0; Act.LimitPerTurn = 1; Act.CostDiscardCount = 1; Act.DrawCount = 2; Act.bMandatory = false;
		Cfg.ActiveSkills.Add(Act);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("主动技开局"), K.TryStart(Cfg, Err))) return false;
		const int32 CostId = K.GetZones().GetHandCards(0)[0];
		const int32 PileBefore = K.GetZones().GetDrawPile().Num();
		TestTrue(TEXT("发动主动技并挂起D04"), K.TryActivateActiveSkill(0, TEXT("SK_2B_ACT"), { CostId }, 0, Err) && K.HasOpenRequest());
		if (!Err.IsEmpty()) AddError(Err);
		TestEqual(TEXT("主动技D04等待时已有S07"), K.CountFactsByMoment(EHKAtomicMoment::S07), 1);
		TestEqual(TEXT("主动技D04等待时无S08"), K.CountFactsByMoment(EHKAtomicMoment::S08), 0);
		TestEqual(TEXT("主动技D04等待时牌堆未减"), K.GetZones().GetDrawPile().Num(), PileBefore);
		TestTrue(TEXT("释放D04完成主动技"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && !K.HasOpenRequest());
		TestEqual(TEXT("主动技实摸2张"), PileBefore - K.GetZones().GetDrawPile().Num(), 2);
		TestEqual(TEXT("主动技完成后发S08"), K.CountFactsByMoment(EHKAtomicMoment::S08), 1);
	}

	// 2. 攻击杀末尾追加 APPEND_DRAW_1：D04 等待不漏消费，释放后摸 1 并结清目标
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2BTests::MakeBaseConfig(20022ULL, 1, 8, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
		Cfg.Listeners.Add(HK012Draw2BTests::MakeD04Hold(1, TEXT("SK_2B_APP_D04")));
		FHKSealSlotBinding AppDraw; AppDraw.SlotIndex = 1; AppDraw.SealId = TEXT("SEAL_2B_APP_DRAW"); AppDraw.TargetSkillId = TEXT("CARD_STRIKE"); AppDraw.Quadrant = EHKSealQuadrant::AppendedSubEffect; AppDraw.AppendedEffectId = TEXT("APPEND_DRAW_1");
		Cfg.SeatSealLoadouts.Add(0, { AppDraw });
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("追加摸牌开局"), K.TryStart(Cfg, Err))) return false;
		const int32 StrikeCard = K.GetZones().GetHandCards(0)[0];
		FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.BackingCardIds = { StrikeCard }; SIn.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("出杀挂闪"), K.TryBeginStrike(SIn, Ev, Err));
		const int32 PileBefore = K.GetZones().GetDrawPile().Num();
		TestTrue(TEXT("席1不闪进入APPEND_DRAW的D04挂起"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && K.HasOpenRequest());
		TestEqual(TEXT("追加摸D04等待时牌堆未减"), K.GetZones().GetDrawPile().Num(), PileBefore);
		TestTrue(TEXT("追加摸D04期间栈含StrikeAttack"), K.TestOnly_GetFrameStackKinds().Contains(EHKFlowFrameKind::StrikeAttack));
		TestTrue(TEXT("释放D04完成追加摸与攻击帧"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && !K.HasOpenRequest() && K.GetFrameStackDepth() == 0);
		TestEqual(TEXT("追加摸实得1张"), PileBefore - K.GetZones().GetDrawPile().Num(), 1);
	}

	// 3. 配装 EFF_DRAW_CARDS：D04 等待时无 S08，释放后摸 1 发 S08=1
	{
		using namespace HKLoadoutParity;
		const TCHAR* H08Id = TEXT("SK_2B_LOADOUT_DRAW");
		TMap<FString, FHeroKillSkillDefinition> Skills;
		Skills.Add(H08Id, MakeSkill(H08Id, EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("AfterDealDamage"), TEXT("Self"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1)));
		const FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(20023ULL, 20023ULL, { H08Id }, {}, Skills);
		FHKBattleFlowStartConfig Cfg = MakeConfig(Req, true);
		Cfg.Listeners.Add(HK012Draw2BTests::MakeD04Hold(1, TEXT("SK_2B_LD_D04")));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("配装摸牌开局"), K.TryStart(Cfg, Err))) return false;
		const int32 PileBefore = K.GetZones().GetDrawPile().Num();
		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.Category = EHKDamageCategory::Strike; Dmg.BaseAmount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("造成伤害触发配装摸牌挂起D04"), K.TryBeginDamage(Dmg, Ev, Err) && K.HasOpenRequest());
		TestEqual(TEXT("配装D04等待时尚未发S08"), K.CountFactsByMoment(EHKAtomicMoment::S08), 0);
		TestEqual(TEXT("配装D04等待时牌堆未减"), K.GetZones().GetDrawPile().Num(), PileBefore);
		TestTrue(TEXT("释放D04完成配装摸牌"), K.SubmitDecision(Reply(K, false), Err) && !K.HasOpenRequest());
		TestEqual(TEXT("配装实摸1张"), PileBefore - K.GetZones().GetDrawPile().Num(), 1);
		const FHKAtomicFactRecord* S08 = HK012Draw2BTests::FindLastFact(K.GetPublishedFacts(), EHKAtomicMoment::S08);
		TestTrue(TEXT("配装完成后S08=1"), S08 && S08->Amount == 1);
	}

	// 4. 判中补摸与自定义延时补摸：均须在 D04 挂起，释放后实摸收尾
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2BTests::MakeBaseConfig(20024ULL, 1, 8, true);
		Cfg.Listeners.Add(HK012Draw2BTests::MakeD04Hold(1, TEXT("SK_2B_JUDGE_D04")));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("判中补摸开局"), K.TryStart(Cfg, Err))) return false;
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.RequiredColor = EHeroKillCardColor::Red; JIn.DrawOnMatchCount = 1; JIn.ReasonTag = TEXT("JudgeDraw2B");
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起判中补摸并挂起D04"), K.TryBeginJudgment(JIn, Ev, Err) && K.HasOpenRequest());
		TestTrue(TEXT("判中D04等待期间帧栈>=2"), K.GetFrameStackDepth() >= 2);
		const int32 PileBefore = K.GetZones().GetDrawPile().Num();
		TestTrue(TEXT("释放D04完成判中补摸"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && !K.HasOpenRequest());
		TestEqual(TEXT("判中补摸实得1张"), PileBefore - K.GetZones().GetDrawPile().Num(), 1);
	}
	{
		FHKBattleFlowStartConfig Cfg = HK012Draw2BTests::MakeBaseConfig(20025ULL, 1, 8, true);
		Cfg.Listeners.Add(HK012Draw2BTests::MakeD04Hold(0, TEXT("SK_2B_DELAY_D04")));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("延时补摸开局"), K.TryStart(Cfg, Err))) return false;
		const int32 DelayedCard = K.GetZones().GetHandCards(0)[0];
		FHKTestDelayedSpec Spec; Spec.EffectiveCardId = TEXT("CARD_TEST_DRAW_DELAY"); Spec.bHasSuit = true; Spec.MatchSuit = EHeroKillCardSuit::Heart; Spec.DrawOnSuccess = 1;
		if (!TestTrue(TEXT("放置自定义补摸延时到席1"), K.TestOnly_ValidateAndPlaceCustomDelayed(0, 1, DelayedCard, Spec, Err))) return false;
		if (!TestTrue(TEXT("轮转至席1起始阶段"), K.TryEndPlay(0, Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err))) return false;
		TestTrue(TEXT("延时判定推进"), K.TryAdvancePhase(Err));
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("跳过延时无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestTrue(TEXT("延时判定命中并挂起D04"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("延时牌已离判定区"), K.GetZones().GetJudgmentCards(1).Num(), 0);
		const int32 PileBefore = K.GetZones().GetDrawPile().Num();
		TestTrue(TEXT("释放D04完成延时补摸"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && !K.HasOpenRequest());
		TestEqual(TEXT("延时补摸实得1张"), PileBefore - K.GetZones().GetDrawPile().Num(), 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK012DirectAssignAndHarvest2BTest, "HeroKill.HK012.2B.DirectAssignTwoStageAndHarvestNoD05", HK012Draw2BTests::Flags)
bool FHK012DirectAssignAndHarvest2BTest::RunTest(const FString& Parameters)
{
	auto RunAssign = [this](const TCHAR* Label, uint64 BattleId, const TArray<int32>& Targets, int32 ExpectedM12, int32 DeckCount) -> bool
	{
		FString Err;
		FHKBattleFlowStartConfig Cfg = HK012Draw2BTests::MakeBaseConfig(BattleId, 1, DeckCount, true, false);
		Cfg.Listeners.Add(HK012Draw2BTests::MakeD04Hold(1, TEXT("SK_2B_ASSIGN_D04")));
		FHKSourceRegistrationSpec Auth;
		Auth.Category = EHKSourceCategory::Innate; Auth.OwnerSeat = 0; Auth.SkillId = TEXT("SK_ASSIGN_2B"); Auth.HandlerId = TEXT("AUTH_ASSIGN"); Auth.Channel = EHKSourceChannel::Active;
		Auth.bAllowZeroBacking = true; Auth.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialDirectAssign }; Auth.bSingleUseOpportunity = true; Auth.MaxAssignDrawCount = 2;
		Cfg.AuthSources.Add(Auth);

		FHKBattleFlowKernel K;
		if (!TestTrue(*FString::Printf(TEXT("%s_开局"), Label), K.TryStart(Cfg, Err))) return false;
		FHKSpecialInteractionInput In; In.Kind = EHKSpecialInteractionKind::DirectAssignDraw; In.ActorSeat = 0; In.DrawCount = 2; In.SourceKey = TEXT("SK_ASSIGN_2B");
		for (const auto& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.bActive && Inst.Spec.SkillId == TEXT("SK_ASSIGN_2B")) { In.SourceInstanceId = Inst.SourceInstanceId; In.SourceGeneration = Inst.SourceGeneration; break; }
		}
		uint64 Ev = 0ULL;
		TestTrue(*FString::Printf(TEXT("%s_发起舍身先挂D04"), Label), K.TryBeginSpecialInteraction(In, Ev, Err) && K.HasOpenRequest());
		TestEqual(*FString::Printf(TEXT("%s_挂起为D04确认而非分配选择"), Label), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		const FHKAtomicFactRecord* FD04 = HK012Draw2BTests::FindLastFact(K.GetPublishedFacts(), EHKAtomicMoment::D04);
		TestTrue(*FString::Printf(TEXT("%s_D04标记待分配INDEX_NONE"), Label), FD04 && FD04->Participants.AffectedSeat == INDEX_NONE);
		TestEqual(*FString::Printf(TEXT("%s_D04等待时无S16"), Label), K.CountFactsByMoment(EHKAtomicMoment::S16), 0);
		TestEqual(*FString::Printf(TEXT("%s_D04等待时无D05"), Label), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
		TestEqual(*FString::Printf(TEXT("%s_D04等待时无M11"), Label), K.CountFactsByMoment(EHKAtomicMoment::M11), 0);

		const bool bEmpty = (DeckCount <= 2);
		TestTrue(*FString::Printf(TEXT("%s_释放D04"), Label), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		if (bEmpty)
		{
			TestFalse(*FString::Printf(TEXT("%s_双空无挂起"), Label), K.HasOpenRequest());
			TestEqual(*FString::Printf(TEXT("%s_双空无S16"), Label), K.CountFactsByMoment(EHKAtomicMoment::S16), 0);
			TestEqual(*FString::Printf(TEXT("%s_双空无S17"), Label), K.CountFactsByMoment(EHKAtomicMoment::S17), 0);
			TestEqual(*FString::Printf(TEXT("%s_双空无D05"), Label), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
			TestFalse(*FString::Printf(TEXT("%s_双空无残留续点"), Label), K.TestOnly_HasPendingContinuations());
			return true;
		}
		TestEqual(*FString::Printf(TEXT("%s_暂存后挂起DirectAssignSelect"), Label), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DirectAssignSelect);
		TestEqual(*FString::Printf(TEXT("%s_暂存阶段零D05"), Label), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
		TestEqual(*FString::Printf(TEXT("%s_暂存阶段零M11"), Label), K.CountFactsByMoment(EHKAtomicMoment::M11), 0);
		TestEqual(*FString::Printf(TEXT("%s_暂存阶段零M12"), Label), K.CountFactsByMoment(EHKAtomicMoment::M12), 0);
		TestEqual(*FString::Printf(TEXT("%s_暂存阶段S16恰1次"), Label), K.CountFactsByMoment(EHKAtomicMoment::S16), 1);

		FHKFlowDecisionSubmission Sub = HKLoadoutParity::Reply(K, true);
		Sub.ChosenTargetSeats = Targets;
		TestTrue(*FString::Printf(TEXT("%s_提交分配"), Label), K.SubmitDecision(Sub, Err) && !K.HasOpenRequest());
		TestEqual(*FString::Printf(TEXT("%s_交付阶段仍零D05"), Label), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
		TestEqual(*FString::Printf(TEXT("%s_M11共2条"), Label), K.CountFactsByMoment(EHKAtomicMoment::M11), 2);
		TestEqual(*FString::Printf(TEXT("%s_M12符合分席数"), Label), K.CountFactsByMoment(EHKAtomicMoment::M12), ExpectedM12);
		TestEqual(*FString::Printf(TEXT("%s_S17恰1次"), Label), K.CountFactsByMoment(EHKAtomicMoment::S17), 1);
		return true;
	};

	RunAssign(TEXT("舍身异席"), 20031ULL, { 0, 1 }, 2, 8);
	RunAssign(TEXT("舍身同席"), 20032ULL, { 1, 1 }, 1, 8);
	RunAssign(TEXT("舍身双空"), 20033ULL, {}, 0, 2);

	// 五谷丰登公开亮池：绝不发普通 D04/D05
	{
		FString Err;
		FHKBattleFlowStartConfig Cfg = HK012Draw2BTests::MakeBaseConfig(20034ULL, 1, 8, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_HARVEST");
		Cfg.Listeners.Add(HK012Draw2BTests::MakeD04Hold(0, TEXT("SK_2B_HARV_D04")));
		FHKFlowListenerSpec D05Hold = HK012Draw2BTests::MakeD04Hold(0, TEXT("SK_2B_HARV_D05"));
		D05Hold.Registration.ListenMoment = EHKAtomicMoment::D05;
		Cfg.Listeners.Add(D05Hold);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("五谷开局"), K.TryStart(Cfg, Err))) return false;
		const int32 HarvestCard = K.GetZones().GetHandCards(0)[0];
		FHKTrickActionInput HIn; HIn.ActorSeat = 0; HIn.Kind = EHKTrickKind::Harvest; HIn.EffectiveCardId = TEXT("CARD_HARVEST"); HIn.BackingCardIds = { HarvestCard }; HIn.TargetSeats = { 0, 1 }; HIn.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起五谷"), K.TryBeginTrick(HIn, Ev, Err));
		TestEqual(TEXT("五谷公开池零D04"), K.CountFactsByMoment(EHKAtomicMoment::D04), 0);
		TestEqual(TEXT("五谷公开池零D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), 0);
		TestEqual(TEXT("五谷发N12亮池"), K.CountFactsByMoment(EHKAtomicMoment::N12), 1);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
