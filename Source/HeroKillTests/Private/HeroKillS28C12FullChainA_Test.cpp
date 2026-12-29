// 版权与工程归属：HeroKill
// 职责：逐行核销 HK-CORE-006 Step 28C-12 全链路专项验收前半批（12.01～12.06）：全目录正反样本、首弃无补牌、首弃摸二再弃、强运承接回血、按张与按批分局及多段挂起恢复。
// 依赖：AutomationTest、HKBattleFlowKernel.h、HKAtomicCatalog.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头测试，全部驱动真实生产入口 FHKBattleFlowKernel，零 UObject、零 I/O。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKAtomicCatalog.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28C12A
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeBenchConfig(uint64 Id, int32 SeatCount, int32 DeckCount)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 1;
		Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_28C12A");
		Cfg.Deck.Name = TEXT("28C12 基准轨迹牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < DeckCount; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = (i == 0) ? TEXT("CARD_STRIKE") : TEXT("CARD_OTHER");
			E.Suit = (i % 2 == 0) ? EHeroKillCardSuit::Spade : EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical((i % 13) + 1, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < SeatCount; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4;
			Seat.InitialHp = (s == 2) ? 2 : 4;
			Cfg.Seats.Add(Seat);
		}
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeForceHitByCard = true;
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeEnablePreventReplace = true;
		return Cfg;
	}

	static FHKFlowListenerSpec MakeListener(int32 Seat, const TCHAR* SkillId, EHKAtomicMoment Moment, EHKSubscriptionRelation Rel, EHKFlowListenerAction Act, bool bMandatory, int32 Param = 1)
	{
		FHKFlowListenerSpec Spec;
		Spec.Registration.Category = EHKSourceCategory::Innate;
		Spec.Registration.OwnerSeat = Seat;
		Spec.Registration.SkillId = SkillId;
		Spec.Registration.HandlerId = TEXT("EFF_BENCH");
		Spec.Registration.SubscriptionRelation = Rel;
		Spec.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Spec.Registration.ListenMoment = Moment;
		Spec.Registration.bMandatory = bMandatory;
		Spec.bAskConfirm = !bMandatory;
		Spec.Action = Act;
		Spec.IntParam = Param;
		return Spec;
	}

	// 仅在离线回归报告中记录内部实体与令牌，供两条基准轨迹逐次复核。
	static void RecordBench(FAutomationTestBase& Test, const FHKBattleFlowKernel& K, const TCHAR* Step)
	{
		const auto& Zones = K.GetZones();
		const auto& Open = K.GetOpenRequest();
		const auto& Rng = K.GetRng();
		FString Choices;
		if (K.HasOpenRequest())
		{
			for (const auto& Option : Open.Options) Choices += FString::Printf(TEXT("%llu,"), Option.OpaqueToken);
		}
		const auto Cards = [](const TArray<int32>& Ids)
		{
			return FString::JoinBy(Ids, TEXT(","), [](int32 Id){ return FString::FromInt(Id); });
		};
		Test.AddInfo(FString::Printf(TEXT("%s 号%llu 席%d 选项[%s] 手牌乙[%s] 丙[%s] 弃[%s] 结算[%s] 牌堆[%s] 体力乙%d 丙%d 栈%d 预算%d 三流%llu/%llu/%llu"),
			Step, K.HasOpenRequest() ? Open.RequestSeq : 0ULL, K.HasOpenRequest() ? Open.ResponderSeat : INDEX_NONE, *Choices,
			*Cards(Zones.GetHandCards(1)), *Cards(Zones.GetHandCards(2)), *Cards(Zones.GetDiscardPile()),
			*Cards(Zones.GetSettlementPile()), *Cards(Zones.GetDrawPile()), K.FindPlayer(1)->CurrentHp,
			K.FindPlayer(2) ? K.FindPlayer(2)->CurrentHp : 0, K.GetFrameStackDepth(), K.GetBudget().UsedCount,
			Rng.GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), Rng.GetStreamConsumedDraws(EHeroKillRngStream::Skill),
			Rng.GetStreamConsumedDraws(EHeroKillRngStream::AI)));
	}

	static FHKFlowDecisionSubmission PickFirstToken(const FHKBattleFlowKernel& K)
	{
		FHKFlowDecisionSubmission Sub = HKLoadoutParity::Reply(K, true);
		if (!K.GetOpenRequest().Options.IsEmpty())
		{
			Sub.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
		}
		return Sub;
	}
}

// 12.01：全目录正反样本 — 无未分配项，查记不能触发，前后无来源可零候选
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C12_01_Test, "HeroKill.S28C12.01.FullCatalogPositiveNegativeAndZeroCandidate", HeroKillS28C12A::Flags)
bool FHeroKillS28C12_01_Test::RunTest(const FString& Parameters)
{
	const TArray<FHKAtomicMomentDescriptor>& All = FHKAtomicCatalog::GetAllEntries();
	TestEqual(TEXT("全目录精确 164 项"), All.Num(), 164);

	int32 QueryOrRecordCount = 0;
	int32 DispatchableCount = 0;
	FHKSourceRegistry Reg;
	for (const FHKAtomicMomentDescriptor& Desc : All)
	{
		TestFalse(TEXT("无未分配写点归属"), Desc.WritePointOwner.IsEmpty());
		TestTrue(TEXT("无历史未落实 PlannedFor 状态"),
			Desc.WritePointStatus == EHKWritePointStatus::ImplementedInKernel || Desc.WritePointStatus == EHKWritePointStatus::FixtureOnly);
		if (!Desc.HasDispatchResponsibility())
		{
			++QueryOrRecordCount;
			FHKSourceRegistrationSpec BadSpec;
			BadSpec.OwnerSeat = 0;
			BadSpec.SkillId = FString::Printf(TEXT("BAD_%s"), *Desc.Code);
			BadSpec.HandlerId = TEXT("EFF_TEST");
			BadSpec.Category = EHKSourceCategory::Innate;
			BadSpec.ListenMoment = Desc.Moment;
			uint64 Sid = 0ULL; uint32 Gen = 0U; FString Err;
			TestFalse(FString::Printf(TEXT("查/记时刻 %s 禁止订阅"), *Desc.Code), Reg.TryRegisterSource(BadSpec, 1ULL, Sid, Gen, Err));
		}
		else
		{
			++DispatchableCount;
			// 正例校验：每个前/后派发时刻均可合法注册监听来源
			FHKSourceRegistrationSpec GoodSpec;
			GoodSpec.OwnerSeat = 0;
			GoodSpec.SkillId = FString::Printf(TEXT("OK_%s"), *Desc.Code);
			GoodSpec.HandlerId = TEXT("EFF_TEST");
			GoodSpec.Category = EHKSourceCategory::Innate;
			GoodSpec.ListenMoment = Desc.Moment;
			uint64 Sid = 0ULL; uint32 Gen = 0U; FString Err;
			TestTrue(FString::Printf(TEXT("前/后派发时刻 %s 允许注册监听"), *Desc.Code), Reg.TryRegisterSource(GoodSpec, 1ULL, Sid, Gen, Err));
		}
	}
	TestTrue(TEXT("查/记与前/后均非空且闭合 164"), QueryOrRecordCount > 0 && DispatchableCount > 0 && QueryOrRecordCount + DispatchableCount == 164);

	using namespace HeroKillS28C12A;
	{
		auto Cfg = MakeBenchConfig(12013ULL, 4, 12);
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeEnablePreventReplace = false;
		Cfg.SeatProfiles.FindOrAdd(2).bHasMenShenTakeover = true;
		Cfg.SeatProfiles.FindOrAdd(2).bHasChenYuTransfer = true;
		Cfg.Listeners.Add(MakeListener(1, TEXT("SK_ORIGINAL"), EHKAtomicMoment::A03,
			EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, false));
		Cfg.Listeners.Add(MakeListener(2, TEXT("SK_PROTECT"), EHKAtomicMoment::A03,
			EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, false));
		Cfg.Listeners.Add(MakeListener(2, TEXT("SK_TRANSFER"), EHKAtomicMoment::A04,
			EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, false));
		FHKBattleFlowKernel Battle;
		FString Error;
		if (!TestTrue(TEXT("接管局开局"), Battle.TryStart(Cfg, Error))) return false;
		if (!TestTrue(TEXT("门神保护席1"), Battle.TryBindMenShenProtection(2, 1, 0, Error))) return false;
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 0;
		Strike.BackingCardIds = {Battle.GetZones().GetHandCards(0)[0]};
		Strike.TargetSeats = {1};
		uint64 Root = 0;
		if (!TestTrue(TEXT("出杀"), Battle.TryBeginStrike(Strike, Root, Error))) return false;
		TestEqual(TEXT("接管者先收到目标监听"), Battle.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		if (Battle.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
		{
			TestEqual(TEXT("接管者为席2"), Battle.GetOpenRequest().ResponderSeat, 2);
			TestTrue(TEXT("接管确认"), Battle.SubmitDecision(HKLoadoutParity::Reply(Battle, true), Error));
		}
		if (!TestEqual(TEXT("转移前监听"), Battle.GetOpenRequest().PromptKey, FString(TEXT("SK_TRANSFER")))) return false;
		const auto BeforeTransfer = HKLoadoutParity::Reply(Battle, false);
		TestTrue(TEXT("放弃转移前摸牌"), Battle.SubmitDecision(BeforeTransfer, Error));
		TestFalse(TEXT("旧转移前请求拒绝"), Battle.SubmitDecision(BeforeTransfer, Error));
		if (!TestEqual(TEXT("确认后进入沉鱼"), Battle.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeTargetTransfer)) return false;
		auto Transfer = HKLoadoutParity::Reply(Battle, true);
		Transfer.ChosenTargetSeat = 3;
		Transfer.ChosenEntityCardId = Battle.GetZones().GetHandCards(2)[0];
		TestTrue(TEXT("沉鱼转移"), Battle.SubmitDecision(Transfer, Error));
		TArray<int32> Targets;
		uint64 Item = 0;
		for (const auto& Fact : Battle.GetPublishedFacts())
		{
			if (Fact.Moment != EHKAtomicMoment::A03) continue;
			if (Targets.IsEmpty()) Item = Fact.Participants.TargetItemId;
			TestEqual(TEXT("接管转移沿用原项"), Fact.Participants.TargetItemId, Item);
			Targets.Add(Fact.Participants.AffectedSeat);
		}
		TestEqual(TEXT("保护先于目标监听，接管与转移各指定一次"), Targets, TArray<int32>({2, 3}));
		TestEqual(TEXT("两次防御前检查"), Battle.CountFactsByMoment(EHKAtomicMoment::A04), 2);
		TestEqual(TEXT("目标改变两次"), Battle.CountFactsByMoment(EHKAtomicMoment::A05), 2);
		TestEqual(TEXT("原目标未发动监听"), Battle.GetZones().GetHandCards(1).Num(), 1);
		TestEqual(TEXT("接管只摸一次，转移只付一次"), Battle.GetZones().GetHandCards(2).Num(), 1);
		TestEqual(TEXT("仅最终目标受伤"), Battle.FindPlayer(3)->CurrentHp, 3);
		TestTrue(TEXT("转移结清守恒"), !Battle.HasOpenRequest() && Battle.GetZones().VerifyConservation(Error));
	}
	{
		for (bool bExpired : {false, true})
		{
			auto Cfg = MakeBenchConfig(12015ULL, 3, 9);
			Cfg.SeatProfiles.FindOrAdd(2).bHasMenShenTakeover = true;
			Cfg.SeatProfiles.FindOrAdd(0).bStrikeEnablePreventReplace = false;
			Cfg.Listeners.Add(MakeListener(1, TEXT("SK_UNPROTECTED"), EHKAtomicMoment::A03,
				EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, false));
			FHKBattleFlowKernel Battle; FString Error;
			if (!TestTrue(TEXT("无保护局开局"), Battle.TryStart(Cfg, Error))) return false;
			if (bExpired)
			{
				TestTrue(TEXT("先建立保护"), Battle.TryBindMenShenProtection(2, 1, 0, Error));
				TestTrue(TEXT("接管者离场使保护失效"), Battle.TestOnly_SetSeatAliveTransition(2, false, Error));
			}
			FHKStrikeActionInput Strike;
			Strike.AttackerSeat = 0;
			Strike.BackingCardIds = {Battle.GetZones().GetHandCards(0)[0]};
			Strike.TargetSeats = {1};
			uint64 Root = 0;
			if (!TestTrue(TEXT("无保护出杀"), Battle.TryBeginStrike(Strike, Root, Error))) return false;
			if (!TestEqual(TEXT("无保护时原目标可响应"), Battle.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm)) return false;
			TestEqual(TEXT("原目标席位"), Battle.GetOpenRequest().ResponderSeat, 1);
			TestTrue(TEXT("原目标放弃"), Battle.SubmitDecision(HKLoadoutParity::Reply(Battle, false), Error));
			TestEqual(TEXT("无保护目标只指定一次"), Battle.CountFactsByMoment(EHKAtomicMoment::A03), 1);
			TestEqual(TEXT("无保护不改变目标"), Battle.CountFactsByMoment(EHKAtomicMoment::A05), 0);
			TestTrue(TEXT("无保护结清守恒"), !Battle.HasOpenRequest() && Battle.GetZones().VerifyConservation(Error));
		}
	}
	{
		auto Cfg = MakeBenchConfig(12014ULL, 3, 9);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_SAVAGE");
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_POWER"), EHKAtomicMoment::N05,
			EHKSubscriptionRelation::Actor, EHKFlowListenerAction::DrawCards, false));
		Cfg.Listeners.Add(MakeListener(1, TEXT("SK_REVIEW"), EHKAtomicMoment::N01,
			EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, false));
		FHKBattleFlowKernel Battle;
		FString Error;
		if (!TestTrue(TEXT("锦囊局开局"), Battle.TryStart(Cfg, Error))) return false;
		FHKTrickActionInput Trick;
		Trick.ActorSeat = 0;
		Trick.Kind = EHKTrickKind::GroupSavage;
		Trick.EffectiveCardId = TEXT("CARD_SAVAGE");
		Trick.BackingCardIds = {Battle.GetZones().GetHandCards(0)[0]};
		Trick.TargetSeats = {1, 2};
		uint64 Root = 0;
		if (!TestTrue(TEXT("群体锦囊"), Battle.TryBeginTrick(Trick, Root, Error))) return false;
		if (!TestEqual(TEXT("先锁群攻威力"), Battle.GetOpenRequest().PromptKey, FString(TEXT("SK_POWER")))) return false;
		TestEqual(TEXT("锁定前未审查目标"), Battle.CountFactsByMoment(EHKAtomicMoment::N01), 0);
		TestTrue(TEXT("放弃威力监听"), Battle.SubmitDecision(HKLoadoutParity::Reply(Battle, false), Error));
		if (!TestEqual(TEXT("首项审查挂起"), Battle.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm)) return false;
		const auto Confirm = HKLoadoutParity::Reply(Battle, true);
		TestTrue(TEXT("首项确认"), Battle.SubmitDecision(Confirm, Error));
		TestEqual(TEXT("首项响应前未提前审查次项"), Battle.CountFactsByMoment(EHKAtomicMoment::N01), 1);
		TestFalse(TEXT("旧确认不可重入"), Battle.SubmitDecision(Confirm, Error));
		for (int32 i = 0; i < 16 && Battle.HasOpenRequest(); ++i)
		{
			if (!TestTrue(TEXT("逐项放弃响应"), Battle.SubmitDecision(HKLoadoutParity::Reply(Battle, false), Error))) return false;
		}
		TestEqual(TEXT("群攻威力只锁一次"), Battle.CountFactsByMoment(EHKAtomicMoment::N05), 1);
		TestEqual(TEXT("每项受效一次"), Battle.CountFactsByMoment(EHKAtomicMoment::N06), 2);
		TestEqual(TEXT("每项响应一次"), Battle.CountFactsByMoment(EHKAtomicMoment::N07), 2);
		TestEqual(TEXT("每项审查一次"), Battle.CountFactsByMoment(EHKAtomicMoment::N01), 2);
		TestEqual(TEXT("两项各自关闭无懈链"), Battle.CountFactsByMoment(EHKAtomicMoment::N04), 2);
		TestEqual(TEXT("只有首项命中监听"), Battle.GetZones().GetHandCards(1).Num(), 2);
		TestTrue(TEXT("锦囊结清守恒"), !Battle.HasOpenRequest() && Battle.GetZones().VerifyConservation(Error));
	}

	{
		auto Cfg = MakeBenchConfig(12016, 2, 8);
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_MAX"), EHKAtomicMoment::H16,
			EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, false));
		FHKBattleFlowKernel Battle;
		FString Error;
		if (!TestTrue(TEXT("上限夹具开局"), Battle.TryStart(Cfg, Error))) return false;
		TestTrue(TEXT("同值静默"), Battle.TestOnly_ChangeMaxHp(0, 4, Error));
		TestFalse(TEXT("非法上限拒绝"), Battle.TestOnly_ChangeMaxHp(0, 0, Error));
		TestEqual(TEXT("无变化不发布"), Battle.CountFactsByMoment(EHKAtomicMoment::H16), 0);
		TestTrue(TEXT("降低上限"), Battle.TestOnly_ChangeMaxHp(0, 3, Error));
		TestEqual(TEXT("上限查询同步"), Battle.FindPlayer(0)->MaxHp, 3);
		TestEqual(TEXT("当前体力同步"), Battle.FindPlayer(0)->CurrentHp, 3);
		if (!TestTrue(TEXT("上限变化触发监听"), Battle.HasOpenRequest())) return false;
		TestTrue(TEXT("确认摸牌"), Battle.SubmitDecision(HKLoadoutParity::Reply(Battle, true), Error));
		TestEqual(TEXT("只摸一次"), Battle.GetZones().GetHandCards(0).Num(), 2);
		TestEqual(TEXT("只发布一次"), Battle.CountFactsByMoment(EHKAtomicMoment::H16), 1);
	}
	{
		auto Cfg = MakeBenchConfig(12017, 2, 10);
		Cfg.SeatProfiles.Reset();
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_READY"), EHKAtomicMoment::C02,
			EHKSubscriptionRelation::Actor, EHKFlowListenerAction::DrawCards, false));
		Cfg.Listeners.Add(MakeListener(1, TEXT("SK_RESPONSE"), EHKAtomicMoment::C04,
			EHKSubscriptionRelation::Responder, EHKFlowListenerAction::DrawCards, false));
		FHKBattleFlowKernel Battle;
		FString Error;
		if (!TestTrue(TEXT("用牌前与响应前开局"), Battle.TryStart(Cfg, Error))) return false;
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 0;
		Strike.BackingCardIds = {1};
		Strike.TargetSeats = {0};
		uint64 Root = 0;
		TestFalse(TEXT("非法目标拒绝"), Battle.TryBeginStrike(Strike, Root, Error));
		TestEqual(TEXT("非法用牌不派发"), Battle.CountFactsByMoment(EHKAtomicMoment::C02), 0);
		Strike.TargetSeats = {1};
		if (!TestTrue(TEXT("合法用牌"), Battle.TryBeginStrike(Strike, Root, Error))) return false;
		if (!TestEqual(TEXT("用牌前挂起"), Battle.GetOpenRequest().PromptKey, FString(TEXT("SK_READY")))) return false;
		const auto* Original = Battle.GetPublishedFacts().FindByPredicate([](const auto& F){return F.Moment == EHKAtomicMoment::C02;});
		if (!TestNotNull(TEXT("已发布的用牌前事实"), Original)) return false;
		auto Replay = *Original;
		const auto Used = Battle.GetBudget().UsedCount;
		const auto Depth = Battle.GetFrameStackDepth();
		const auto Seq = Battle.GetOpenRequest().RequestSeq;
		TestTrue(TEXT("同事实重入幂等"), Battle.TestOnly_ReplayFact(Replay, Error));
		++Replay.Amount;
		TestFalse(TEXT("同号异载荷拒绝"), Battle.TestOnly_ReplayFact(Replay, Error));
		TestEqual(TEXT("不追加预算"), Battle.GetBudget().UsedCount, Used);
		TestEqual(TEXT("不压入子帧"), Battle.GetFrameStackDepth(), Depth);
		TestEqual(TEXT("保持当前请求"), Battle.GetOpenRequest().RequestSeq, Seq);
		TestTrue(TEXT("未支付手牌与次数"), Battle.GetZones().GetHandCards(0).Contains(1) && !Battle.GetStrikesUsedThisTurn());
		const auto First = HKLoadoutParity::Reply(Battle, true);
		if (!TestTrue(TEXT("确认用牌前摸牌"), Battle.SubmitDecision(First, Error))) return false;
		TestFalse(TEXT("原请求不能重复提交"), Battle.SubmitDecision(First, Error));
		if (!TestEqual(TEXT("响应前挂起"), Battle.GetOpenRequest().PromptKey, FString(TEXT("SK_RESPONSE")))) return false;
		TestEqual(TEXT("同根只扣一次"), Battle.GetStrikesUsedThisTurn(), 1);
		TestEqual(TEXT("同一根事件"), Battle.GetBudget().ActiveRootEventId, Root);
		TestTrue(TEXT("底牌仍在结算区"), Battle.GetZones().GetSettlementPile().Contains(1));
		TestTrue(TEXT("确认响应前摸牌"), Battle.SubmitDecision(HKLoadoutParity::Reply(Battle, true), Error));
		TestEqual(TEXT("再问防御"), Battle.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestTrue(TEXT("放弃防御"), Battle.SubmitDecision(HKLoadoutParity::Reply(Battle, false), Error));
		--Replay.Amount;
		const auto After = Battle.GetZones().GetHandCards(0);
		TestTrue(TEXT("结清后重投仍幂等"), Battle.TestOnly_ReplayFact(Replay, Error));
		TestEqual(TEXT("不重复摸牌"), Battle.GetZones().GetHandCards(0), After);
		TestEqual(TEXT("每次只派一次用牌前"), Battle.CountFactsByMoment(EHKAtomicMoment::C02), 1);
		TestEqual(TEXT("每次只派一次响应前"), Battle.CountFactsByMoment(EHKAtomicMoment::C04), 1);
		TestEqual(TEXT("两次技能发动"), Battle.CountFactsByMoment(EHKAtomicMoment::S07), 2);
		TestEqual(TEXT("两次技能结清"), Battle.CountFactsByMoment(EHKAtomicMoment::S08), 2);
		TestEqual(TEXT("实伤一次"), Battle.FindPlayer(1)->CurrentHp, 3);
		TestTrue(TEXT("清栈守恒"), !Battle.HasOpenRequest() && !Battle.GetFrameStackDepth() && Battle.GetZones().VerifyConservation(Error));
	}
	{
		auto Cfg = MakeBenchConfig(12018, 2, 8);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_PEACH");
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_PEACH")).Heal = 1;
		Cfg.Seats[0].InitialHp = 3;
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_HEAL"), EHKAtomicMoment::H14,
			EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, false));
		FHKBattleFlowKernel Battle;
		FString Error;
		if (!TestTrue(TEXT("回复前开局"), Battle.TryStart(Cfg, Error))) return false;
		if (!TestTrue(TEXT("用药"), Battle.TryPlayPeachCard(0, 1, {0}, Error))) return false;
		if (!TestEqual(TEXT("回复前挂起"), Battle.GetOpenRequest().PromptKey, FString(TEXT("SK_HEAL")))) return false;
		TestEqual(TEXT("挂起未回血"), Battle.FindPlayer(0)->CurrentHp, 3);
		TestEqual(TEXT("未产生实际回血"), Battle.CountFactsByMoment(EHKAtomicMoment::H15), 0);
		const auto* Attempt = Battle.GetPublishedFacts().FindByPredicate([](const auto& Fact){return Fact.Moment == EHKAtomicMoment::H14;});
		TestTrue(TEXT("拟回复和上限"), Attempt && Attempt->Amount == 1 && Attempt->RecoveryHpLimit == 4);
		TestTrue(TEXT("恢复用药"), Battle.SubmitDecision(HKLoadoutParity::Reply(Battle, true), Error));
		TestEqual(TEXT("回满"), Battle.FindPlayer(0)->CurrentHp, 4);
		TestEqual(TEXT("实际回复一次"), Battle.CountFactsByMoment(EHKAtomicMoment::H15), 1);
		TestTrue(TEXT("用药结清"), !Battle.HasOpenRequest() && Battle.GetZones().GetDiscardPile().Contains(1));
	}
	{
		auto Cfg = MakeBenchConfig(12019, 2, 8);
		FHKActiveSkillSpec Active;
		Active.SkillId = TEXT("SK_ACTIVE");
		Active.OwnerSeat = 0;
		Cfg.ActiveSkills.Add(Active);
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_BEFORE"), EHKAtomicMoment::S06,
			EHKSubscriptionRelation::Actor, EHKFlowListenerAction::DrawCards, false));
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_STARTED"), EHKAtomicMoment::S07,
			EHKSubscriptionRelation::Actor, EHKFlowListenerAction::DrawCards, false));
		for (bool bLoseCost : {false, true})
		{
			FHKBattleFlowKernel Battle;
			FString Error;
			if (!TestTrue(TEXT("主动技开局"), Battle.TryStart(Cfg, Error))) return false;
			TestFalse(TEXT("缺费不触发"), Battle.TryActivateActiveSkill(0, Active.SkillId, {}, 0, Error));
			TestEqual(TEXT("非法意图无事实"), Battle.CountFactsByMoment(EHKAtomicMoment::S06), 0);
			if (!TestTrue(TEXT("合法意图"), Battle.TryActivateActiveSkill(0, Active.SkillId, {1}, 0, Error))) return false;
			if (!TestEqual(TEXT("发动前先问"), Battle.GetOpenRequest().PromptKey, FString(TEXT("SK_BEFORE")))) return false;
			const uint64 Root = Battle.GetBudget().ActiveRootEventId;
			TestTrue(TEXT("未支付"), Battle.GetZones().GetHandCards(0).Contains(1));
			if (bLoseCost) TestTrue(TEXT("挂起期间移走费用牌"), Battle.TestOnly_MoveCardDirect(1, FHeroKillCardLocation::MakeDiscardPile(), Error));
			if (!TestTrue(TEXT("放弃前置监听"), Battle.SubmitDecision(HKLoadoutParity::Reply(Battle, false), Error))) return false;
			TestEqual(TEXT("仍在本根"), Battle.GetBudget().ActiveRootEventId, Root);
			TestEqual(TEXT("只发布一次发动前"), Battle.CountFactsByMoment(EHKAtomicMoment::S06), 1);
			if (!bLoseCost)
			{
				if (!TestEqual(TEXT("成立后先问"), Battle.GetOpenRequest().PromptKey, FString(TEXT("SK_STARTED")))) return false;
				TestEqual(TEXT("本体未摸牌"), Battle.GetZones().GetHandCards(0).Num(), 0);
				TestEqual(TEXT("本体未结清"), Battle.CountFactsByMoment(EHKAtomicMoment::S08), 0);
				TestTrue(TEXT("恢复主动技"), Battle.SubmitDecision(HKLoadoutParity::Reply(Battle, false), Error));
			}
			TestEqual(TEXT("是否执行本体"), Battle.GetZones().GetHandCards(0).Num(), bLoseCost ? 0 : 2);
			TestEqual(TEXT("是否成立"), Battle.CountFactsByMoment(EHKAtomicMoment::S07), bLoseCost ? 0 : 1);
			TestEqual(TEXT("是否结清"), Battle.CountFactsByMoment(EHKAtomicMoment::S08), bLoseCost ? 0 : 1);
			TestTrue(TEXT("无残留预算和请求"), !Battle.HasOpenRequest() && Battle.GetBudget().ReservedCount == 0);
			TestTrue(TEXT("守恒"), Battle.GetZones().VerifyConservation(Error));
		}
	}
	{
		auto Cfg = MakeBenchConfig(12020, 3, 8);
		Cfg.SeatProfiles.Reset();
		Cfg.Listeners.Add(MakeListener(1, TEXT("SK_DEATH"), EHKAtomicMoment::C04,
			EHKSubscriptionRelation::Responder, EHKFlowListenerAction::DrawCards, false));
		FHKBattleFlowKernel Battle;
		FString Error;
		if (!TestTrue(TEXT("应答席失效开局"), Battle.TryStart(Cfg, Error))) return false;
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 0;
		Strike.TargetSeats = {1};
		Strike.BackingCardIds = {1};
		uint64 Root = 0;
		if (!TestTrue(TEXT("出杀进入响应前"), Battle.TryBeginStrike(Strike, Root, Error))) return false;
		if (!TestEqual(TEXT("先问响应前技能"), Battle.GetOpenRequest().PromptKey, FString(TEXT("SK_DEATH")))) return false;
		TestTrue(TEXT("挂起期间应答者离场"), Battle.TestOnly_SetSeatAliveTransition(1, false, Error));
		TestTrue(TEXT("结束原询问"), Battle.SubmitDecision(HKLoadoutParity::Reply(Battle, false), Error));
		TestFalse(TEXT("失效席不再询问"), Battle.HasOpenRequest());
		TestEqual(TEXT("无实伤"), Battle.CountFactsByMoment(EHKAtomicMoment::H07), 0);
		TestTrue(TEXT("合法收尾"), Battle.GetZones().GetDiscardPile().Contains(1) && Battle.GetFrameStackDepth() == 0);
	}
	// 无监听来源时前后时刻候选严格为零，正常操作平滑结清
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("无监听开局"), K.TryStart(HeroKillS28C12A::MakeBenchConfig(1201ULL, 2, 6), Err))) return false;
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("无监听出杀"), K.TryBeginStrike(In, Ev, Err));
	TestTrue(TEXT("放弃防伤"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestFalse(TEXT("无来源零候选直接结清"), K.HasOpenRequest());
	TestEqual(TEXT("目标扣 1 血"), K.FindPlayer(1)->CurrentHp, 3);
	// 验证实际派发事实均带单调唯一 FactId 且防重复触发
	TSet<uint64> SeenFactIds;
	for (const FHKAtomicFactRecord& F : K.GetPublishedFacts())
	{
		TestFalse(TEXT("派发事实 FactId 唯一不重复"), SeenFactIds.Contains(F.FactId));
		SeenFactIds.Add(F.FactId);
	}
	TestTrue(TEXT("真实出杀已派发 A02/A03/H08 事实"),
		K.CountFactsByMoment(EHKAtomicMoment::A02) >= 1
		&& K.CountFactsByMoment(EHKAtomicMoment::A03) >= 1
		&& K.CountFactsByMoment(EHKAtomicMoment::H08) >= 1);
	TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));

	// 正例实际派发 + 同 FactId 防重复证据：挂 H08 监听后真实出杀仅触发 1 次
	{
		FHKBattleFlowStartConfig CfgDisp = HeroKillS28C12A::MakeBenchConfig(12012ULL, 2, 6);
		CfgDisp.Listeners.Add(HeroKillS28C12A::MakeListener(0, TEXT("SK_1201_H08_ONCE"), EHKAtomicMoment::H08, EHKSubscriptionRelation::OriginalSource, EHKFlowListenerAction::DrawCards, true, 1));
		FHKBattleFlowKernel K2;
		if (!TestTrue(TEXT("派发正例开局"), K2.TryStart(CfgDisp, Err))) return false;
		const int32 Hand0Before = K2.GetZones().GetHandCards(0).Num();
		FHKStrikeActionInput In2; In2.AttackerSeat = 0; In2.BackingCardIds = { K2.GetZones().GetHandCards(0)[0] }; In2.TargetSeats = { 1 };
		uint64 Ev2 = 0ULL;
		TestTrue(TEXT("派发正例出杀"), K2.TryBeginStrike(In2, Ev2, Err));
		TestTrue(TEXT("放弃防伤"), K2.SubmitDecision(HKLoadoutParity::Reply(K2, false), Err));
		TestFalse(TEXT("结清"), K2.HasOpenRequest());
		// 出杀耗 1 张 + H08 摸 1 张 => 手牌净不变，证明恰触发 1 次无重复
		TestEqual(TEXT("H08 同 FactId 仅触发 1 次防重复"), K2.GetZones().GetHandCards(0).Num(), Hand0Before);
		TestTrue(TEXT("实体守恒"), K2.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 12.02：一手 A 首弃，无补牌 — 确认防伤后弃一，等所有机会完才结束，零伤
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C12_02_Test, "HeroKill.S28C12.02.SingleHandFirstDiscardNoRefillZeroDamage", HeroKillS28C12A::Flags)
bool FHeroKillS28C12_02_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C12A;
	FHKBattleFlowStartConfig Cfg = MakeBenchConfig(1202ULL, 3, 5);
	// 席 2 监听弃牌可选摸牌，确认窗结清前不允许攻击帧退出
	Cfg.Listeners.Add(MakeListener(2, TEXT("SK_1202_WAIT"), EHKAtomicMoment::M08, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::DrawCards, false, 1));
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;

	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("出杀命中问防伤"), K.TryBeginStrike(In, Ev, Err));
	TestTrue(TEXT("确认防伤"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestEqual(TEXT("进入首弃选牌"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::SequentialDiscardSelect);
	TestTrue(TEXT("首弃唯一手牌 A"), K.SubmitDecision(PickFirstToken(K), Err));
	TestEqual(TEXT("等待弃牌机会结清前不结束"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
	TestTrue(TEXT("结束弃牌监听机会"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestFalse(TEXT("三区为空无第二问并结清"), K.HasOpenRequest());
	TestEqual(TEXT("席 1 零伤"), K.FindPlayer(1)->CurrentHp, 4);
	TestEqual(TEXT("席 1 手牌为 0"), K.GetZones().GetHandCards(1).Num(), 0);
	TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

// 12.03：一手 A 首弃，摸 B 和 C — 第二问两枚新盲令牌，弃后余一，零伤
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C12_03_Test, "HeroKill.S28C12.03.FirstDiscardRefillsTwoSecondAskTwoNewTokens", HeroKillS28C12A::Flags)
bool FHeroKillS28C12_03_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C12A;
	FHKBattleFlowStartConfig Cfg = MakeBenchConfig(1203ULL, 2, 6);
	Cfg.Listeners.Add(MakeListener(1, TEXT("SK_1203_LUCKY"), EHKAtomicMoment::M07, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, true, 2));
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;

	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	const auto InitialRng = K.GetRng();
	RecordBench(*this, K, TEXT("开局"));
	TestTrue(TEXT("出杀"), K.TryBeginStrike(In, Ev, Err));
	RecordBench(*this, K, TEXT("出杀"));
	TestTrue(TEXT("确认防伤"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	RecordBench(*this, K, TEXT("确认防伤"));
	const uint64 Seq1 = K.GetOpenRequest().RequestSeq;
	const uint64 Tok1 = K.GetOpenRequest().Options[0].OpaqueToken;
	const int32 OrigA = K.GetZones().GetHandCards(1)[0];
	const int32 TopB = K.GetZones().GetDrawPile().Num() >= 1 ? K.GetZones().GetDrawPile()[0] : FHeroKillEntityCard::InvalidEntityCardId;
	const int32 TopC = K.GetZones().GetDrawPile().Num() >= 2 ? K.GetZones().GetDrawPile()[1] : FHeroKillEntityCard::InvalidEntityCardId;
	TestEqual(TEXT("暗手牌选项不暴露实体编号"), K.GetOpenRequest().Options[0].PublicEntityCardId, FHeroKillEntityCard::InvalidEntityCardId);
	TestTrue(TEXT("首弃 A 触发强运摸 B/C"), K.SubmitDecision(PickFirstToken(K), Err));

	TestEqual(TEXT("进入第二弃"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::SequentialDiscardSelect);
	RecordBench(*this, K, TEXT("首弃与补摸"));
	const uint64 Seq2 = K.GetOpenRequest().RequestSeq;
	TestTrue(TEXT("第二弃换新 RequestSeq"), Seq2 > Seq1);
	TestEqual(TEXT("第二弃恰好 2 枚新盲令牌"), K.GetOpenRequest().Options.Num(), 2);
	TestEqual(TEXT("第二问选项 0 仍为暗手牌盲令牌"), K.GetOpenRequest().Options[0].PublicEntityCardId, FHeroKillEntityCard::InvalidEntityCardId);
	TestEqual(TEXT("第二问选项 1 仍为暗手牌盲令牌"), K.GetOpenRequest().Options[1].PublicEntityCardId, FHeroKillEntityCard::InvalidEntityCardId);
	TestTrue(TEXT("新令牌与首弃令牌不复用"), K.GetOpenRequest().Options[0].OpaqueToken != Tok1 && K.GetOpenRequest().Options[1].OpaqueToken != Tok1);
	TestTrue(TEXT("席 1 新手牌严格为牌顶实体 B 与 C 且不含原牌 A"),
		K.GetZones().GetHandCards(1).Num() == 2
		&& K.GetZones().GetHandCards(1).Contains(TopB)
		&& K.GetZones().GetHandCards(1).Contains(TopC)
		&& !K.GetZones().GetHandCards(1).Contains(OrigA));
	// 旧令牌提交必须零突变拒绝并严格保持提交前保存的 Seq2
	const uint64 MoveSeqBeforeStale = K.GetZones().GetLastMoveSeq();
	FHKFlowDecisionSubmission StaleTok = HKLoadoutParity::Reply(K, true); StaleTok.ChosenToken = Tok1;
	TestFalse(TEXT("旧令牌拒绝且不消费第二问"), K.SubmitDecision(StaleTok, Err));
	TestEqual(TEXT("拒绝后仍停在提交前保存的第二弃原序号 Seq2"), K.GetOpenRequest().RequestSeq, Seq2);
	TestEqual(TEXT("旧令牌拒绝后零移牌"), K.GetZones().GetLastMoveSeq(), MoveSeqBeforeStale);
	TestTrue(TEXT("弃置其一"), K.SubmitDecision(PickFirstToken(K), Err));
	RecordBench(*this, K, TEXT("次弃结清"));
	TestEqual(TEXT("防伤后无普通伤害"), K.CountFactsByMoment(EHKAtomicMoment::H01), 0);
	TestEqual(TEXT("两次弃牌"), K.CountFactsByMoment(EHKAtomicMoment::M08), 2);
	TestFalse(TEXT("第二弃后正常结清"), K.HasOpenRequest());
	TestEqual(TEXT("席 1 余 1 手牌"), K.GetZones().GetHandCards(1).Num(), 1);
	TestEqual(TEXT("席 1 零伤"), K.FindPlayer(1)->CurrentHp, 4);
	TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
		TestEqual(TEXT("基准轨迹不消耗随机流"), K.GetRng().GetStreamConsumedDraws(Stream), InitialRng.GetStreamConsumedDraws(Stream));
	return true;
}

// 12.04：强运后承接 A，只有承接获得回血 — 回复一次，回复子树结束才有第二问
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C12_04_Test, "HeroKill.S28C12.04.LuckyInheritThenSingleRecoverBeforeSecondAsk", HeroKillS28C12A::Flags)
bool FHeroKillS28C12_04_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C12A;
	FHKBattleFlowStartConfig Cfg = MakeBenchConfig(1204ULL, 3, 8);
	Cfg.Listeners.Add(MakeListener(1, TEXT("SK_1204_LUCKY"), EHKAtomicMoment::M07, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, true, 2));
	Cfg.Listeners.Add(MakeListener(2, TEXT("SK_1204_INHERIT"), EHKAtomicMoment::M08, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::InheritDiscardedCards, true, 1));
	Cfg.Listeners.Add(MakeListener(2, TEXT("SK_1204_HEAL_ON_GET"), EHKAtomicMoment::M11, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::RecoverHp, true, 1));

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 Seat2HpBefore = K.FindPlayer(2)->CurrentHp;
	const int32 OrigA = K.GetZones().GetHandCards(1)[0];

	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("出杀"), K.TryBeginStrike(In, Ev, Err));
	TestTrue(TEXT("确认防伤"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestTrue(TEXT("首弃 A"), K.SubmitDecision(PickFirstToken(K), Err));

	// 进入第二问时，席 2 承接 A 的实体归属与回复子树必须已全部结清
	TestEqual(TEXT("进入第二问"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::SequentialDiscardSelect);
	TestTrue(TEXT("席 2 真实承接原实体牌 A"), K.GetZones().GetHandCards(2).Contains(OrigA));
	TestFalse(TEXT("弃牌堆已无原实体牌 A"), K.GetZones().GetDiscardPile().Contains(OrigA));
	TestEqual(TEXT("席 2 在第二问前已回复恰好 1 次"), K.FindPlayer(2)->CurrentHp, Seat2HpBefore + 1);
	TestEqual(TEXT("H15 实际回复恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::H15), 1);
	TestTrue(TEXT("发布 M08 弃牌、M07 空手与 M11 获牌事实"),
		K.CountFactsByMoment(EHKAtomicMoment::M08) >= 1 && K.CountFactsByMoment(EHKAtomicMoment::M07) >= 1 && K.CountFactsByMoment(EHKAtomicMoment::M11) >= 3);
	TestTrue(TEXT("提交第二弃"), K.SubmitDecision(PickFirstToken(K), Err));
	TestFalse(TEXT("最终结清"), K.HasOpenRequest());
	TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

// 12.05：所有实际获得均回血，分两局 — 第二问前按张（M11）三次、按批（M12）两次，不混算
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C12_05_Test, "HeroKill.S28C12.05.AllAcquireRecoverPerCardThreeVsPerBatchTwo", HeroKillS28C12A::Flags)
bool FHeroKillS28C12_05_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C12A;
	auto RunMode = [&](EHKAtomicMoment AcquireMoment, int32 ExpectedHealsBeforeSecondAsk)
	{
		FHKBattleFlowStartConfig Cfg = MakeBenchConfig(AcquireMoment == EHKAtomicMoment::M11 ? 12051ULL : 12052ULL, 3, 8);
		Cfg.Seats[2].MaxHp = 10; Cfg.Seats[2].InitialHp = 1;
		Cfg.Listeners.Add(MakeListener(1, TEXT("SK_1205_LUCKY"), EHKAtomicMoment::M07, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, true, 2));
		Cfg.Listeners.Add(MakeListener(2, TEXT("SK_1205_INHERIT"), EHKAtomicMoment::M08, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::InheritDiscardedCards, true, 1));
		// 全场任意席位获得牌均触发席 2 回复 1 点：强运摸 2 张（1 批 2 张）+ 承接 1 张（1 批 1 张）=> 按张 3 次，按批 2 次
		Cfg.Listeners.Add(MakeListener(2, TEXT("SK_1205_HEAL_ALL"), AcquireMoment, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::RecoverHp, true, 1));

		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("出杀"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("确认防伤"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
		TestTrue(TEXT("首弃 A"), K.SubmitDecision(PickFirstToken(K), Err));
		TestEqual(TEXT("停在第二弃"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::SequentialDiscardSelect);
		TestEqual(AcquireMoment == EHKAtomicMoment::M11 ? TEXT("按张 M11 第二问前回复 3 次") : TEXT("按批 M12 第二问前回复 2 次"),
			K.FindPlayer(2)->CurrentHp - 1, ExpectedHealsBeforeSecondAsk);
		TestEqual(TEXT("逐牌 M11 事实严格 3 条（强运2张+承接1张）"), K.CountFactsByMoment(EHKAtomicMoment::M11), 3);
		TestEqual(TEXT("逐批 M12 事实严格 2 条（强运1批+承接1批）"), K.CountFactsByMoment(EHKAtomicMoment::M12), 2);
		TestTrue(TEXT("完成第二弃"), K.SubmitDecision(PickFirstToken(K), Err));
		TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
		return true;
	};
	return RunMode(EHKAtomicMoment::M11, 3) && RunMode(EHKAtomicMoment::M12, 2);
}

// 12.06：承接和回血各等待，第二弃再等待 — 父游标不动，重开换号，最后无第三问
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C12_06_Test, "HeroKill.S28C12.06.MultiSuspendInheritHealAndSecondDiscardNoThirdAsk", HeroKillS28C12A::Flags)
bool FHeroKillS28C12_06_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C12A;
	FHKBattleFlowStartConfig Cfg = MakeBenchConfig(1206ULL, 3, 8);
	Cfg.Listeners.Add(MakeListener(1, TEXT("SK_1206_LUCKY"), EHKAtomicMoment::M07, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, true, 2));
	Cfg.Listeners.Add(MakeListener(2, TEXT("SK_1206_INHERIT_OPT"), EHKAtomicMoment::M08, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::InheritDiscardedCards, false, 1));
	Cfg.Listeners.Add(MakeListener(2, TEXT("SK_1206_HEAL_OPT"), EHKAtomicMoment::M11, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::RecoverHp, false, 1));

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	const auto InitialRng = K.GetRng();
	RecordBench(*this, K, TEXT("开局"));
	TestTrue(TEXT("出杀"), K.TryBeginStrike(In, Ev, Err));
	RecordBench(*this, K, TEXT("出杀"));
	TestTrue(TEXT("确认防伤"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	uint64 FirstItem = 0;
	auto CheckProgress = [&](int32 Expected)
	{
		uint64 Item = 0;
		int32 Index = -1, Count = -1;
		if (!TestTrue(TEXT("攻击和顺次弃置父帧仍在栈中"), K.TestOnly_GetDiscardProgress(Item, Index, Count))) return;
		if (Expected == 0) FirstItem = Item;
		TestEqual(TEXT("目标项未切换"), Item, FirstItem);
		TestEqual(TEXT("父攻击仍在首项"), Index, 0);
		TestEqual(TEXT("已弃张数符合当前等待点"), Count, Expected);
	};
	RecordBench(*this, K, TEXT("确认防伤"));
	CheckProgress(0);
	const uint64 SeqAsk1 = K.GetOpenRequest().RequestSeq;
	TestTrue(TEXT("首弃 A"), K.SubmitDecision(PickFirstToken(K), Err));

	RecordBench(*this, K, TEXT("等待承接"));
	// 等待 1：席 2 承接可选确认（子挂起期间父游标与等待层冻结，错答父序号零突变拒绝）
	TestEqual(TEXT("承接前已补摸二张"), K.GetZones().GetHandCards(1), (TArray<int32>{4, 5}));
	TestEqual(TEXT("承接前不提前取牌"), K.GetZones().GetHandCards(2), TArray<int32>{3});
	TestEqual(TEXT("等待 1 为承接询问"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
	{
		CheckProgress(1);
		const uint64 CurWaitSeq = K.GetOpenRequest().RequestSeq;
		const TArray<EHKFlowFrameKind> StackPre = K.TestOnly_GetFrameStackKinds();
		const int32 Seat1HandPre = K.GetZones().GetHandCards(1).Num();
		const int32 Seat2HpPre = K.FindPlayer(2)->CurrentHp;
		FHKFlowDecisionSubmission BadParent = HKLoadoutParity::Reply(K, true);
		BadParent.RequestSeq = SeqAsk1; // 旧父序号
		const uint64 SeqPre = K.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("子挂起期错答父旧序号拒绝"), K.SubmitDecision(BadParent, Err));
		TestEqual(TEXT("拒绝后零移牌"), K.GetZones().GetLastMoveSeq(), SeqPre);
		TestEqual(TEXT("拒绝后等待序号不变"), K.GetOpenRequest().RequestSeq, CurWaitSeq);
		CheckProgress(1);
		TestEqual(TEXT("拒绝后帧栈层次冻结不变"), K.TestOnly_GetFrameStackKinds(), StackPre);
		TestEqual(TEXT("拒绝后席 1 手牌数不变"), K.GetZones().GetHandCards(1).Num(), Seat1HandPre);
		TestEqual(TEXT("拒绝后席 2 体力不变"), K.FindPlayer(2)->CurrentHp, Seat2HpPre);
	}
	TestTrue(TEXT("确认承接"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	RecordBench(*this, K, TEXT("等待回复"));
	// 等待 2：席 2 获得后回复可选确认
	TestEqual(TEXT("等待 2 为回复询问"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
	CheckProgress(1);
	TestTrue(TEXT("确认回复"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestEqual(TEXT("回复生效后席 2 体力 +1"), K.FindPlayer(2)->CurrentHp, 3);

	RecordBench(*this, K, TEXT("重开次弃"));
	// 重开第二弃换号
	TestEqual(TEXT("重开第二弃"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::SequentialDiscardSelect);
	const uint64 SeqAsk2 = K.GetOpenRequest().RequestSeq;
	TestTrue(TEXT("第二弃换新请求号"), SeqAsk2 > SeqAsk1);
	CheckProgress(1);
	TestTrue(TEXT("提交第二弃"), K.SubmitDecision(PickFirstToken(K), Err));

	RecordBench(*this, K, TEXT("等待次弃承接"));
	// 等待 3：第二弃再次触发席 2 承接询问（选择放弃），之后无第三问
	TestEqual(TEXT("第二弃再等待承接"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
	CheckProgress(2);
	TestTrue(TEXT("放弃第二弃承接"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	RecordBench(*this, K, TEXT("次弃放弃承接"));
	TestFalse(TEXT("严格无第三弃询问且完全结清"), K.HasOpenRequest());
	TestEqual(TEXT("防伤后无普通伤害"), K.CountFactsByMoment(EHKAtomicMoment::H01), 0);
	TestEqual(TEXT("承接只回复一次"), K.CountFactsByMoment(EHKAtomicMoment::H15), 1);
	TestEqual(TEXT("第二弃未再补摸"), K.GetZones().GetHandCards(1).Num(), 1);
	TestTrue(TEXT("丙只承接首弃实体"), K.GetZones().GetHandCards(2).Contains(2) && K.GetZones().GetHandCards(2).Num() == 2);
	TestEqual(TEXT("无残留帧"), K.GetFrameStackDepth(), 0);
	TestEqual(TEXT("席 1 零伤"), K.FindPlayer(1)->CurrentHp, 4);
	TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
		TestEqual(TEXT("基准轨迹不消耗随机流"), K.GetRng().GetStreamConsumedDraws(Stream), InitialRng.GetStreamConsumedDraws(Stream));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
