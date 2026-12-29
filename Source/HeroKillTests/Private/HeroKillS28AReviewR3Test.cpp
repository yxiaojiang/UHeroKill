// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28A R3 回归 2 项（嵌套濒死终局与伤后反击、追杀子帧与 B274/B76/B289/B132）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，2 项原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28AR3Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 Seats = 3)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S28A_R3"); Cfg.Deck.Name = TEXT("S28A R3 牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 24; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = (i % 3 == 0) ? TEXT("CARD_STRIKE") : (i % 3 == 1 ? TEXT("CARD_DODGE") : TEXT("CARD_STRIKE"));
			E.Suit = EHeroKillCardSuit::Heart; FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1; Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28AR3NestedDyingAndCounterTest, "HeroKill.S28A.ReviewR3.NestedDyingTerminalAndAfterDamageCounter", HeroKillS28AR3Tests::Flags)
bool FHeroKillS28AR3NestedDyingAndCounterTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 原反击致终局与反击命中/落空两支。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28AR3Tests::MakeConfig(2831ULL, 2);
		Cfg.Seats[0].InitialHp = 1;
		FHKFlowListenerSpec Counter;
		Counter.Registration.Category = EHKSourceCategory::Innate; Counter.Registration.OwnerSeat = 1;
		Counter.Registration.SkillId = TEXT("SK_R3_CNT"); Counter.Registration.HandlerId = TEXT("EFF_COUNTER");
		Counter.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		Counter.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource;
		Counter.Registration.ListenMoment = EHKAtomicMoment::H09; Counter.Registration.bMandatory = true;
		Counter.Action = EHKFlowListenerAction::CounterStrikeBack;
		Cfg.Listeners.Add(Counter);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("出杀"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("放弃闪触发嵌套反击杀并致席0终局"), HKLoadoutParity::DeclineAll(K, Err));
		TestEqual(TEXT("席0阵亡触发终局"), K.GetOutcome(), EHKBattleOutcome::EnemyWin);
		TestTrue(TEXT("B83 保留原杀"), K.GetZones().GetSettlementCardsByEvent(Ev).Contains(In.BackingCardIds[0]));
		TestEqual(TEXT("只写一次胜负"), K.CountFactsByMoment(EHKAtomicMoment::G07), 1);
		TestEqual(TEXT("终局无待答"), K.GetFrameStackDepth(), 0);
		for (bool bDodge : {true, false})
		{
			auto Config = Cfg;
			Config.Deck.Entries[2].CardId = bDodge ? TEXT("CARD_DODGE") : TEXT("CARD_PEACH");
			Config.CardEffectParamsByCardId.FindOrAdd(TEXT("CARD_PEACH")).Heal = 1;
			FHKBattleFlowKernel B;
			if (!TestTrue(TEXT("反击局"), B.TryStart(Config, Err) && B.TryBeginStrike(In, Ev, Err)
				&& B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err))) return false;
			if (!TestTrue(TEXT("反击挂起"), B.HasOpenRequest() && B.GetOpenRequest().ResponderSeat == 0
				&& B.GetOpenFlowRequestKind() == EHKFlowRequestKind::StrikeDodge)) return false;
			auto Reply = HKLoadoutParity::Reply(B, bDodge);
			if (bDodge) Reply.ChosenEntityCardId = 3;
			if (!TestTrue(TEXT("反击响应"), B.SubmitDecision(Reply, Err))) return false;
			if (!bDodge)
			{
				if (!TestTrue(TEXT("嵌套救援"), B.HasOpenRequest() && B.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue)) return false;
				auto Rescue = HKLoadoutParity::Reply(B, true);
				Rescue.ChosenEntityCardId = 3;
				TestTrue(TEXT("自救成功"), B.SubmitDecision(Rescue, Err));
			}
			TestEqual(TEXT("救回或闪避后存活"), B.FindPlayer(0)->CurrentHp, 1);
			TestEqual(TEXT("原攻击一次结清"), B.CountFactsByMoment(EHKAtomicMoment::A17), 2);
			TestTrue(TEXT("无重复结算"), B.GetZones().GetSettlementPile().IsEmpty() && !B.HasOpenRequest());
			TestTrue(TEXT("反击守恒"), B.GetZones().VerifyConservation(Err));
		}
		TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 2. K16/K18 嵌套濒死致真人终局：跳过死人救援席或内层真人死亡立即 EnemyWin、B83 保牌、栈清空。
	for (bool bOuterHuman : {true, false})
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28AR3Tests::MakeConfig(bOuterHuman ? 28311ULL : 28312ULL, 3);
		Cfg.Seats[1].Faction = EHeroKillBattleFaction::Ally;
		Cfg.Seats[0].InitialHp = 1;
		Cfg.Seats[1].InitialHp = 1;
		Cfg.Seats[2].InitialHp = 1;
		// 在外层濒死进入求药时（L02）触发嵌套致命伤：K16 打死救援席 1，K18 直接打死真人席 0。
		FHKFlowListenerSpec NestKill;
		NestKill.Registration.OwnerSeat = 2; NestKill.Registration.SkillId = TEXT("SK_NEST_DYING_KILL");
		NestKill.Registration.HandlerId = TEXT("EFF_KILL"); NestKill.Registration.ListenMoment = EHKAtomicMoment::L02;
		NestKill.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		NestKill.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		NestKill.Registration.bMandatory = true; NestKill.Registration.LimitPerTurn = 1;
		NestKill.Action = EHKFlowListenerAction::DealSkillDamage; NestKill.IntParam = 1;
		Cfg.Listeners.Add(NestKill);
		// 改由目标席（席 1 或席 0）作为 EffectTargetRule=Self 承伤以精确命中目标席。
		Cfg.Listeners.Last().Registration.OwnerSeat = bOuterHuman ? 1 : 0;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("嵌套濒死局开局"), K.TryStart(Cfg, Err))) return false;
		const int32 Hand0Before = K.GetZones().GetHandCards(0).Num();
		FHKDamageInput Dmg; Dmg.SourceSeat = bOuterHuman ? 2 : 0; Dmg.TargetSeat = bOuterHuman ? 0 : 2; Dmg.BaseAmount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("外层濒死触发内层濒死并结清"), K.TryBeginDamage(Dmg, Ev, Err) && HKLoadoutParity::DeclineAll(K, Err));
		TestEqual(TEXT("真人死亡判 EnemyWin"), K.GetOutcome(), EHKBattleOutcome::EnemyWin);
		TestFalse(TEXT("真人死亡后无濒死求药"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue);
		TestFalse(TEXT("真人席 0 已阵亡"), K.FindPlayer(0)->bAlive);
		if (bOuterHuman) TestFalse(TEXT("K16 救援席 1 已阵亡"), K.FindPlayer(1)->bAlive);
		TestEqual(TEXT("B83 保留真人手牌"), K.GetZones().GetHandCards(0).Num(), Hand0Before);
		TestEqual(TEXT("栈彻底清空"), K.GetFrameStackDepth(), 0);
		TestFalse(TEXT("无残留请求"), K.HasOpenRequest());
		TestTrue(TEXT("嵌套濒死守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 3. 求药前（转伤尚未扣血）与求药中（已扣血至 0）区分 + 伤后反击、双方受伤技重签与补刀顺序。
	{
		FHKBattleFlowStartConfig PCfg = HeroKillS28AR3Tests::MakeConfig(28313ULL, 3);
		PCfg.Seats[2].InitialHp = 2;
		FHKBattleFlowKernel P;
		if (!TestTrue(TEXT("求药前/中区分开局"), P.TryStart(PCfg, Err))) return false;
		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 2; Dmg.BaseAmount = 2; Dmg.AllowedTransferTargets = { 1, 2 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起扣血前转伤"), P.TryBeginDamage(Dmg, Ev, Err));
		TestEqual(TEXT("求药前为 DamageTransferChoice"), P.GetOpenFlowRequestKind(), EHKFlowRequestKind::DamageTransferChoice);
		TestEqual(TEXT("尚未扣血保持 2 血"), P.FindPlayer(2)->CurrentHp, 2);
		TestTrue(TEXT("放弃转伤进入求药中"), P.SubmitDecision(HKLoadoutParity::Reply(P, false), Err));
		TestEqual(TEXT("进入 DyingRescue"), P.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
		TestEqual(TEXT("已扣血至 0"), P.FindPlayer(2)->CurrentHp, 0);

		// 双方均持受伤技 + 席 2 反击（命中与闪避两支）+ 席 1 回合外补刀（反击先结，恢复后原目标受伤技与补刀顺次结清，原伤不重扣）。
		for (bool bCounterHit : { true, false })
		{
			FHKBattleFlowStartConfig Cfg = HeroKillS28AR3Tests::MakeConfig(bCounterHit ? 28314ULL : 28315ULL, 3);
			Cfg.Seats[1].Faction = EHeroKillBattleFaction::Ally;
			if (!bCounterHit) Cfg.Deck.Entries[3].CardId = TEXT("CARD_DODGE");
			// 席 2 受伤后先强制反击席 0，再问席 2 可选受伤技；席 0 被反击受伤也会问席 0 受伤技；席 1 在 H09 后补刀席 2。
			FHKFlowListenerSpec Cnt2;
			Cnt2.Registration.OwnerSeat = 2; Cnt2.Registration.SkillId = TEXT("SK_CNT_2"); Cnt2.Registration.HandlerId = TEXT("EFF_CNT");
			Cnt2.Registration.ListenMoment = EHKAtomicMoment::H09; Cnt2.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
			Cnt2.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource; Cnt2.Registration.bMandatory = true;
			Cnt2.Registration.PhaseOrder = -1;
			Cnt2.Registration.LimitPerTurn = 1; Cnt2.Action = EHKFlowListenerAction::CounterStrikeBack;
			Cfg.Listeners.Add(Cnt2);
			for (int32 Seat : {0, 2})
			{
				FHKFlowListenerSpec React;
				React.Registration.OwnerSeat = Seat; React.Registration.SkillId = FString::Printf(TEXT("SK_REACT_%d"), Seat);
				React.Registration.HandlerId = TEXT("EFF_DRAW"); React.Registration.ListenMoment = EHKAtomicMoment::H09;
				React.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
				React.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
				React.bAskConfirm = true; React.Action = EHKFlowListenerAction::DrawCards; React.IntParam = 1;
				Cfg.Listeners.Add(React);
			}
			FHKFlowListenerSpec Bonus;
			Bonus.Registration.OwnerSeat = 1; Bonus.Registration.SkillId = TEXT("SK_BONUS_1"); Bonus.Registration.HandlerId = TEXT("EFF_BONUS");
			Bonus.Registration.ListenMoment = EHKAtomicMoment::H09; Bonus.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
			Bonus.Registration.EffectTargetRule = EHKEffectTargetRule::FactFinalDamaged;
			Bonus.Registration.PhaseOrder = 1;
			Bonus.bAskConfirm = true; Bonus.Registration.LimitPerTurn = 1; Bonus.Action = EHKFlowListenerAction::FollowupBonusSlash;
			Cfg.Listeners.Add(Bonus);
			FHKBattleFlowKernel B;
			if (!TestTrue(TEXT("反击与补刀双受伤技局开局"), B.TryStart(Cfg, Err))) return false;
			FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { B.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 2 };
			TestTrue(TEXT("0 杀 2"), B.TryBeginStrike(In, Ev, Err));
			TestTrue(TEXT("2 放弃防御实扣 1 血并触发反击"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err));
			TestEqual(TEXT("2 已实扣至 3 血"), B.FindPlayer(2)->CurrentHp, 3);
			TestEqual(TEXT("先结席 2 反击问席 0 出闪"), B.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
			TestEqual(TEXT("反击目标为席 0"), B.GetOpenRequest().ResponderSeat, 0);
			uint64 InnerSeq = B.GetOpenRequest().RequestSeq;
			if (bCounterHit)
			{
				TestTrue(TEXT("0 放弃反击扣 1 血"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err));
				TestEqual(TEXT("0 降为 3 血"), B.FindPlayer(0)->CurrentHp, 3);
				TestEqual(TEXT("内层触发席 0 受伤技确认"), B.GetOpenRequest().PromptKey, FString(TEXT("SK_REACT_0")));
				InnerSeq = B.GetOpenRequest().RequestSeq;
				TestTrue(TEXT("放弃席 0 受伤技"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err));
			}
			else
			{
				int32 Dodge0 = FHeroKillEntityCard::InvalidEntityCardId;
				for (int32 CId : B.GetZones().GetHandCards(0))
				{
					if (const auto* C = B.GetZones().FindEntityCard(CId)) { if (C->CardId == TEXT("CARD_DODGE")) { Dodge0 = CId; break; } }
				}
				if (!TestTrue(TEXT("席 0 持闪躲避反击"), Dodge0 != FHeroKillEntityCard::InvalidEntityCardId)) return false;
				auto Dodge = HKLoadoutParity::Reply(B, true); Dodge.ChosenEntityCardId = Dodge0;
				TestTrue(TEXT("0 出闪躲避反击"), B.SubmitDecision(Dodge, Err));
				TestEqual(TEXT("反击落空席 0 保持 4 血"), B.FindPlayer(0)->CurrentHp, 4);
			}
			bool bSawBonus = false, bSawReact2 = false;
			for (int32 Step = 0; Step < 16 && B.HasOpenRequest(); ++Step)
			{
				const FString Key = B.GetOpenRequest().PromptKey;
				if (Key == TEXT("SK_REACT_2"))
				{
					bSawReact2 = true;
					TestTrue(TEXT("外层受伤技重签新号"), B.GetOpenRequest().RequestSeq > InnerSeq);
					auto Stale = HKLoadoutParity::Reply(B, false); Stale.RequestSeq = InnerSeq;
					TestFalse(TEXT("拒绝内层旧号"), B.SubmitDecision(Stale, Err));
					TestTrue(TEXT("放弃席 2 受伤技"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err));
				}
				else if (Key == TEXT("SK_BONUS_1"))
				{
					if (!bSawReact2)
					{
						TestTrue(TEXT("内层窗跳过席 1 补刀"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err));
					}
					else
					{
						bSawBonus = true;
						TestEqual(TEXT("补刀前原伤未重扣，席 2 仍为 3 血"), B.FindPlayer(2)->CurrentHp, 3);
						TestTrue(TEXT("确认发动补刀"), B.SubmitDecision(HKLoadoutParity::Reply(B, true), Err));
					}
				}
				else
				{
					TestTrue(TEXT("结清剩余请求"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err));
				}
			}
			TestTrue(TEXT("反击后恢复席 2 受伤技并执行补刀"), bSawReact2 && bSawBonus);
			TestEqual(TEXT("补刀命中后席 2 降至 2 血"), B.FindPlayer(2)->CurrentHp, 2);
			TestEqual(TEXT("全部父子帧清空"), B.GetFrameStackDepth(), 0);
			TestTrue(TEXT("双受伤技补刀守恒"), B.GetZones().VerifyConservation(Err));
		}

		// 场景 14：仅席 2 持受伤技，反击 4 伤致席 0 濒死并由同阵营席 1 桃救回，必须恢复席 2 受伤技确认并完成补刀。
		{
			FHKBattleFlowStartConfig S14 = HeroKillS28AR3Tests::MakeConfig(28316ULL, 3);
			S14.Seats[1].Faction = EHeroKillBattleFaction::Ally;
			S14.Seats[0].InitialHp = 1;
			S14.Deck.Entries[1].CardId = TEXT("CARD_PEACH");
			S14.CardEffectParamsByCardId.FindOrAdd(TEXT("CARD_PEACH")).Heal = 1;
			FHKFlowListenerSpec Cnt2;
			Cnt2.Registration.OwnerSeat = 2; Cnt2.Registration.SkillId = TEXT("SK_S14_CNT"); Cnt2.Registration.HandlerId = TEXT("EFF_CNT");
			Cnt2.Registration.ListenMoment = EHKAtomicMoment::H09; Cnt2.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
			Cnt2.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource; Cnt2.Registration.bMandatory = true;
			Cnt2.Registration.PhaseOrder = -1; Cnt2.Registration.LimitPerTurn = 1;
			Cnt2.Action = EHKFlowListenerAction::CounterStrikeBack;
			S14.Listeners.Add(Cnt2);
			FHKFlowListenerSpec React2;
			React2.Registration.OwnerSeat = 2; React2.Registration.SkillId = TEXT("SK_S14_REACT2"); React2.Registration.HandlerId = TEXT("EFF_DRAW");
			React2.Registration.ListenMoment = EHKAtomicMoment::H09; React2.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
			React2.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
			React2.bAskConfirm = true; React2.Action = EHKFlowListenerAction::DrawCards; React2.IntParam = 1;
			S14.Listeners.Add(React2);
			FHKBattleFlowKernel R14;
			if (!TestTrue(TEXT("场景 14 开局"), R14.TryStart(S14, Err))) return false;
			FHKStrikeActionInput In14; In14.AttackerSeat = 0; In14.BackingCardIds = { R14.GetZones().GetHandCards(0)[0] }; In14.TargetSeats = { 2 };
			TestTrue(TEXT("场景 14 出杀 0->2"), R14.TryBeginStrike(In14, Ev, Err));
			TestTrue(TEXT("席 2 放弃扣血触发反击"), R14.SubmitDecision(HKLoadoutParity::Reply(R14, false), Err));
			TestEqual(TEXT("先结席 2 反击问席 0"), R14.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
			TestTrue(TEXT("席 0 放弃反击进入濒死"), R14.SubmitDecision(HKLoadoutParity::Reply(R14, false), Err));
			TestEqual(TEXT("席 0 进入濒死求药"), R14.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
			const uint64 DyingSeq = R14.GetOpenRequest().RequestSeq;
			if (R14.GetOpenRequest().ResponderSeat == 0) TestTrue(TEXT("席 0 放弃自救"), R14.SubmitDecision(HKLoadoutParity::Reply(R14, false), Err));
			TestEqual(TEXT("轮到同阵营席 1 救席 0"), R14.GetOpenRequest().ResponderSeat, 1);
			auto Peach14 = HKLoadoutParity::Reply(R14, true); Peach14.ChosenEntityCardId = 2;
			TestTrue(TEXT("席 1 给桃救回席 0"), R14.SubmitDecision(Peach14, Err));
			TestEqual(TEXT("席 0 救回至 1 血"), R14.FindPlayer(0)->CurrentHp, 1);
			TestEqual(TEXT("席 2 仍为 3 血"), R14.FindPlayer(2)->CurrentHp, 3);
			TestEqual(TEXT("恢复席 2 原受伤技确认"), R14.GetOpenRequest().PromptKey, FString(TEXT("SK_S14_REACT2")));
			TestTrue(TEXT("重签序号大于濒死序号"), R14.GetOpenRequest().RequestSeq > DyingSeq);
			TestTrue(TEXT("结清席 2 受伤技"), HKLoadoutParity::DeclineAll(R14, Err));
			TestEqual(TEXT("场景 14 栈彻底清空"), R14.GetFrameStackDepth(), 0);
			TestTrue(TEXT("场景 14 守恒"), R14.GetZones().VerifyConservation(Err));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28AR3FollowupB274B76B289B132Test, "HeroKill.S28A.ReviewR3.FollowupChildB274B76B289AndB132", HeroKillS28AR3Tests::Flags)
bool FHeroKillS28AR3FollowupB274B76B289B132Test::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 原追杀命中与追杀被闪。
	FHKBattleFlowStartConfig Cfg = HeroKillS28AR3Tests::MakeConfig(2832ULL, 2);
	Cfg.SeatProfiles.FindOrAdd(0).bStrikeAllowFollowupOnFullDodge = true;
	Cfg.SeatProfiles.FindOrAdd(0).bHasB289SingleTargetExempt = true;
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const TArray<int32> Hand0 = K.GetZones().GetHandCards(0);
	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { Hand0[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("首杀"), K.TryBeginStrike(In, Ev, Err));
	int32 Dodge1 = FHeroKillEntityCard::InvalidEntityCardId;
	for (int32 CId : K.GetZones().GetHandCards(1))
	{
		if (const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId)) { if (C->CardId == TEXT("CARD_DODGE")) { Dodge1 = CId; break; } }
	}
	FHKFlowDecisionSubmission D = HKLoadoutParity::Reply(K, true); D.ChosenEntityCardId = Dodge1;
	TestTrue(TEXT("席1出闪进入追杀询问"), K.SubmitDecision(D, Err));
	TestEqual(TEXT("追杀询问打开"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeAfterDodgeChoice);
	FHKFlowDecisionSubmission Fup = HKLoadoutParity::Reply(K, true); Fup.ChosenActionKey = TEXT("FollowupSlash"); Fup.ChosenEntityCardId = Hand0[1];
	TestTrue(TEXT("发动追杀子帧"), K.SubmitDecision(Fup, Err));
	TestTrue(TEXT("放弃闪承伤"), HKLoadoutParity::DeclineAll(K, Err));
	TestEqual(TEXT("追杀子帧命中扣 1 血"), K.FindPlayer(1)->CurrentHp, 3);
	auto Repeat = Cfg;
	Repeat.Deck.Entries[3].CardId = TEXT("CARD_DODGE");
	FHKBattleFlowKernel B;
	if (!TestTrue(TEXT("追击被闪局"), B.TryStart(Repeat, Err) && B.TryBeginStrike(In, Ev, Err))) return false;
	auto First = HKLoadoutParity::Reply(B, true);
	First.ChosenEntityCardId = 2;
	TestTrue(TEXT("首闪"), B.SubmitDecision(First, Err));
	auto Follow = HKLoadoutParity::Reply(B, true);
	Follow.ChosenActionKey = TEXT("FollowupSlash");
	Follow.ChosenEntityCardId = Hand0[1];
	if (!TestTrue(TEXT("追击出杀"), B.SubmitDecision(Follow, Err))) return false;
	auto Second = HKLoadoutParity::Reply(B, true);
	Second.ChosenEntityCardId = 4;
	TestTrue(TEXT("追杀被闪"), B.SubmitDecision(Second, Err) && HKLoadoutParity::DeclineAll(B, Err));
	TestEqual(TEXT("两次闪避无伤"), B.FindPlayer(1)->CurrentHp, 4);
	TestEqual(TEXT("双杀各收尾一次"), B.CountFactsByMoment(EHKAtomicMoment::A17), 2);

	// 2. K19 重叠两刀首刀追击后底牌留结算区直至第 2 刀结清 + K20 首刀实伤反击杀归属者 B76/B132 交接。
	{
		FHKBattleFlowStartConfig K19Cfg = HeroKillS28AR3Tests::MakeConfig(28321ULL, 3);
		K19Cfg.SeatProfiles.FindOrAdd(0).MaxStrikeTargets = 2;
		K19Cfg.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
		K19Cfg.SeatProfiles.FindOrAdd(0).bStrikeAllowFollowupOnFullDodge = true;
		K19Cfg.SeatProfiles.FindOrAdd(1).bHasMenShenTakeover = true;
		K19Cfg.SeatProfiles.FindOrAdd(1).MenShenProtectedSeat = 2;
		K19Cfg.SeatProfiles.FindOrAdd(1).MenShenBoundBySeat = 1;
		FHKBattleFlowKernel M;
		if (!TestTrue(TEXT("K19 重叠追击开局"), M.TryStart(K19Cfg, Err))) return false;
		const auto H0 = M.GetZones().GetHandCards(0);
		const int32 BaseStrike = H0[0];
		const int32 FollowStrike = H0[1];
		int32 D1 = FHeroKillEntityCard::InvalidEntityCardId;
		for (int32 Id : M.GetZones().GetHandCards(1))
		{
			if (const auto* C = M.GetZones().FindEntityCard(Id)) { if (C->CardId == TEXT("CARD_DODGE")) { D1 = Id; break; } }
		}
		FHKStrikeActionInput Multi; Multi.AttackerSeat = 0; Multi.BackingCardIds = { BaseStrike }; Multi.TargetSeats = { 1, 2 };
		TestTrue(TEXT("K19 单张杀重叠两刀"), M.TryBeginStrike(Multi, Ev, Err));
		auto DodgeSub = HKLoadoutParity::Reply(M, true); DodgeSub.ChosenEntityCardId = D1;
		TestTrue(TEXT("首刀出闪进追击"), M.SubmitDecision(DodgeSub, Err));
		auto FupSub = HKLoadoutParity::Reply(M, true); FupSub.ChosenActionKey = TEXT("FollowupSlash"); FupSub.ChosenEntityCardId = FollowStrike;
		TestTrue(TEXT("发动追击子杀"), M.SubmitDecision(FupSub, Err));
		TestFalse(TEXT("追击期间父底牌未提前弃置"), M.GetZones().GetDiscardPile().Contains(BaseStrike));
		TestTrue(TEXT("追击命中扣 1 血"), M.SubmitDecision(HKLoadoutParity::Reply(M, false), Err));
		TestEqual(TEXT("追击后席 1 剩 3 血"), M.FindPlayer(1)->CurrentHp, 3);
		TestFalse(TEXT("进入第 2 刀前父底牌仍在结算区"), M.GetZones().GetDiscardPile().Contains(BaseStrike));
		TestEqual(TEXT("第 2 刀打开仍问席 1"), M.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestEqual(TEXT("第 2 刀目标为席 1"), M.GetOpenRequest().ResponderSeat, 1);
		TestTrue(TEXT("第 2 刀命中再扣 1 血"), M.SubmitDecision(HKLoadoutParity::Reply(M, false), Err));
		TestEqual(TEXT("K19 席 1 累计剩 2 血"), M.FindPlayer(1)->CurrentHp, 2);
		TestTrue(TEXT("K19 父底牌最终入弃堆"), M.GetZones().GetDiscardPile().Contains(BaseStrike));
		TestEqual(TEXT("K19 栈清空"), M.GetFrameStackDepth(), 0);

		// K20：首刀实伤后反击杀非真人回合归属者 0 -> B76 停第 2 刀，B132 自动移交席 1 Start 且清到期。
		FHKBattleFlowStartConfig K20Cfg = HeroKillS28AR3Tests::MakeConfig(28322ULL, 3);
		K20Cfg.Seats[0].bIsHuman = false; K20Cfg.Seats[0].InitialHp = 1;
		K20Cfg.Seats[2].Faction = EHeroKillBattleFaction::Ally; K20Cfg.Seats[2].bIsHuman = true;
		K20Cfg.SeatProfiles.FindOrAdd(0).MaxStrikeTargets = 2;
		K20Cfg.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
		K20Cfg.SeatProfiles.FindOrAdd(1).bHasMenShenTakeover = true;
		K20Cfg.SeatProfiles.FindOrAdd(1).MenShenProtectedSeat = 2;
		K20Cfg.SeatProfiles.FindOrAdd(1).MenShenBoundBySeat = 1;
		FHKFlowListenerSpec Cnt;
		Cnt.Registration.OwnerSeat = 1; Cnt.Registration.SkillId = TEXT("SK_K20_CNT"); Cnt.Registration.HandlerId = TEXT("EFF_CNT");
		Cnt.Registration.ListenMoment = EHKAtomicMoment::H09; Cnt.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		Cnt.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource; Cnt.Registration.bMandatory = true;
		Cnt.Registration.LimitPerTurn = 1; Cnt.Action = EHKFlowListenerAction::CounterStrikeBack;
		K20Cfg.Listeners.Add(Cnt);
		FHKBattleFlowKernel K20;
		if (!TestTrue(TEXT("K20 开局"), K20.TryStart(K20Cfg, Err))) return false;
		FHKFlowTurnStatus St; St.StatusId = TEXT("ST_K20_END"); St.OwnerSeat = 0; St.bClearAtTurnEnd = true;
		TestTrue(TEXT("给席 0 加回合末到期"), K20.TryAddTurnStatus(St, Err));
		const int32 Hand1Before = K20.GetZones().GetHandCards(1).Num();
		const int32 RoundBefore = K20.GetRoundNumber();
		const int32 Base20 = K20.GetZones().GetHandCards(0)[0];
		Multi.BackingCardIds = { Base20 };
		TestTrue(TEXT("K20 发起重叠两刀并反击杀归属者"), K20.TryBeginStrike(Multi, Ev, Err) && HKLoadoutParity::DeclineAll(K20, Err));
		TestFalse(TEXT("K20 席 0 非终局阵亡"), K20.FindPlayer(0)->bAlive);
		TestEqual(TEXT("K20 B76 停第 2 刀，席 1 剩 3 血"), K20.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("K20 B132 自动移交下一活席 1"), K20.GetTurnOwnerSeat(), 1);
		TestEqual(TEXT("K20 新席 1 处于 Start"), K20.GetPhase(), EHeroKillTurnPhase::Start);
		TestEqual(TEXT("K20 同轮移交不跳轮"), K20.GetRoundNumber(), RoundBefore);
		TestEqual(TEXT("K20 无普通末奖摸牌"), K20.GetZones().GetHandCards(1).Num(), Hand1Before);
		TestEqual(TEXT("K20 到期状态清空"), K20.GetActiveTurnStatuses().Num(), 0);
		TestTrue(TEXT("K20 底牌弃置"), K20.GetZones().GetDiscardPile().Contains(Base20));
		TestEqual(TEXT("K20 栈清空"), K20.GetFrameStackDepth(), 0);

		// K21：外层 0->2 挂起时，N08/A03 触发反击 2->0 且 2 可完全闪避后追杀；
		// 席 0 出闪反击后须先结清追击子链，无故障再恢复外层 0->2 并重签新序号。
		FHKBattleFlowStartConfig K21Cfg = HeroKillS28AR3Tests::MakeConfig(28323ULL, 3);
		K21Cfg.OpeningCardsPerSeat = 3;
		K21Cfg.Deck.Entries[1].CardId = TEXT("CARD_DODGE");
		K21Cfg.Deck.Entries[6].CardId = TEXT("CARD_STRIKE");
		K21Cfg.SeatProfiles.FindOrAdd(2).bStrikeAllowFollowupOnFullDodge = true;
		FHKFlowListenerSpec Cnt21;
		Cnt21.Registration.OwnerSeat = 2; Cnt21.Registration.SkillId = TEXT("SK_K21_CNT"); Cnt21.Registration.HandlerId = TEXT("EFF_CNT");
		Cnt21.Registration.ListenMoment = EHKAtomicMoment::A03; Cnt21.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		Cnt21.Registration.EffectTargetRule = EHKEffectTargetRule::FactActor; Cnt21.Registration.bMandatory = true;
		Cnt21.Registration.LimitPerTurn = 1; Cnt21.Action = EHKFlowListenerAction::CounterStrikeBack;
		K21Cfg.Listeners.Add(Cnt21);
		FHKBattleFlowKernel K21;
		if (!TestTrue(TEXT("K21 开局"), K21.TryStart(K21Cfg, Err))) return false;
		int32 Dodge0Id = FHeroKillEntityCard::InvalidEntityCardId;
		int32 Strike0Id = FHeroKillEntityCard::InvalidEntityCardId;
		int32 Strike2Id = FHeroKillEntityCard::InvalidEntityCardId;
		for (int32 Id : K21.GetZones().GetHandCards(0))
		{
			if (const auto* C = K21.GetZones().FindEntityCard(Id))
			{
				if (C->CardId == TEXT("CARD_DODGE") && Dodge0Id == FHeroKillEntityCard::InvalidEntityCardId) Dodge0Id = Id;
				if (C->CardId == TEXT("CARD_STRIKE") && Strike0Id == FHeroKillEntityCard::InvalidEntityCardId) Strike0Id = Id;
			}
		}
		if (Dodge0Id == FHeroKillEntityCard::InvalidEntityCardId)
		{
			for (int32 Id : K21.GetZones().GetDrawPile())
			{
				if (const auto* C = K21.GetZones().FindEntityCard(Id)) { if (C->CardId == TEXT("CARD_DODGE")) { Dodge0Id = Id; break; } }
			}
			TestTrue(TEXT("补闪至席 0"), Dodge0Id != FHeroKillEntityCard::InvalidEntityCardId && K21.TestOnly_MoveCardDirect(Dodge0Id, FHeroKillCardLocation::MakeHand(0), Err));
		}
		for (int32 Id : K21.GetZones().GetHandCards(2))
		{
			if (const auto* C = K21.GetZones().FindEntityCard(Id)) { if (C->CardId == TEXT("CARD_STRIKE")) { Strike2Id = Id; break; } }
		}
		if (Strike2Id == FHeroKillEntityCard::InvalidEntityCardId)
		{
			for (int32 Id : K21.GetZones().GetDrawPile())
			{
				if (const auto* C = K21.GetZones().FindEntityCard(Id)) { if (C->CardId == TEXT("CARD_STRIKE")) { Strike2Id = Id; break; } }
			}
			TestTrue(TEXT("补杀至席 2"), Strike2Id != FHeroKillEntityCard::InvalidEntityCardId && K21.TestOnly_MoveCardDirect(Strike2Id, FHeroKillCardLocation::MakeHand(2), Err));
		}
		if (!TestTrue(TEXT("K21 席 0 持杀且席 0 持闪且席 2 持杀"), Strike0Id != FHeroKillEntityCard::InvalidEntityCardId && Dodge0Id != FHeroKillEntityCard::InvalidEntityCardId && Strike2Id != FHeroKillEntityCard::InvalidEntityCardId)) return false;
		FHKStrikeActionInput Outer21; Outer21.AttackerSeat = 0; Outer21.BackingCardIds = { Strike0Id }; Outer21.TargetSeats = { 2 };
		TestTrue(TEXT("K21 发起外层 0->2 触发反击 2->0"), K21.TryBeginStrike(Outer21, Ev, Err));
		TestEqual(TEXT("K21 反击先问席 0 出闪"), K21.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestEqual(TEXT("K21 反击目标为席 0"), K21.GetOpenRequest().ResponderSeat, 0);
		auto D0 = HKLoadoutParity::Reply(K21, true); D0.ChosenEntityCardId = Dodge0Id;
		TestTrue(TEXT("K21 席 0 出闪反击无故障"), K21.SubmitDecision(D0, Err));
		TestNotEqual(TEXT("K21 未进入 Faulted"), K21.GetOutcome(), EHKBattleOutcome::Faulted);
		if (!TestEqual(TEXT("K21 触发反击追杀选择"), K21.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeAfterDodgeChoice)) return false;
		const uint64 ChoiceSeq = K21.GetOpenRequest().RequestSeq;
		auto Fup21 = HKLoadoutParity::Reply(K21, true); Fup21.ChosenActionKey = TEXT("FollowupSlash"); Fup21.ChosenEntityCardId = Strike2Id;
		TestTrue(TEXT("K21 发动追击子链"), K21.SubmitDecision(Fup21, Err));
		TestEqual(TEXT("K21 追击目标为席 0"), K21.GetOpenRequest().ResponderSeat, 0);
		TestTrue(TEXT("K21 席 0 放弃追击扣 1 血"), K21.SubmitDecision(HKLoadoutParity::Reply(K21, false), Err));
		TestEqual(TEXT("K21 追击后席 0 剩 3 血"), K21.FindPlayer(0)->CurrentHp, 3);
		TestEqual(TEXT("K21 恢复外层 0->2 防闪"), K21.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestEqual(TEXT("K21 外层响应席为 2"), K21.GetOpenRequest().ResponderSeat, 2);
		TestTrue(TEXT("K21 外层重签新号"), K21.GetOpenRequest().RequestSeq > ChoiceSeq);
		TestTrue(TEXT("K21 结清剩余请求"), HKLoadoutParity::DeclineAll(K21, Err));
		TestEqual(TEXT("K21 栈清空"), K21.GetFrameStackDepth(), 0);
		TestTrue(TEXT("K21 守恒"), K21.GetZones().VerifyConservation(Err));
	}

	// 3. 原 B289 自减四案（救回、授权非终局死、真人终局、未授权死亡 + 目标受伤技归属）。
	for (int32 Mode = 0; Mode < 4; ++Mode)
	{
		const bool bRescue = Mode == 0;
		const bool bTerminal = Mode == 2;
		const bool bContinue = Mode < 2;
		auto Skill = HKLoadoutParity::MakeSkill(TEXT("SK_SACRIFICE"), EHeroKillSkillTriggerMode::Active,
			TEXT("ActivePlayPhase"), TEXT("Other"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_LOSE_HP"), TEXT("HpLoss"), 1));
		Skill.Effects.Add(HKLoadoutParity::MakeEffect(TEXT("EFF_DEAL_DAMAGE"), TEXT("Damage"), 1));
		auto Req = HeroKillS21TestInternal::MakeBaseRequest(28710 + Mode, 28710, {Skill.SkillId}, {}, {{Skill.SkillId, Skill}});
		Req.Seat0Hero.InitialHp = 1;
		auto Self = HKLoadoutParity::MakeConfig(Req, true, 3);
		Self.Seats[0].bIsHuman = bTerminal;
		Self.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Self.Seats[2].bIsHuman = !bTerminal;
		Self.SeatProfiles.FindOrAdd(0).bHasB289SingleTargetExempt = Mode != 3;
		Self.Deck.Entries[0].CardId = TEXT("CARD_PEACH");
		Self.CardEffectParamsByCardId.FindOrAdd(TEXT("CARD_PEACH")).Heal = 1;
		for (int32 Seat : {0, 1})
		{
			FHKFlowListenerSpec Ask;
			Ask.Registration.OwnerSeat = Seat;
			Ask.Registration.SkillId = TEXT("SK_WOUNDED");
			Ask.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
			Ask.Registration.ListenMoment = EHKAtomicMoment::H08;
			Ask.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
			Ask.Action = EHKFlowListenerAction::DrawCards;
			Ask.IntParam = 1;
			Ask.bAskConfirm = true;
			Self.Listeners.Add(Ask);
		}
		FHKBattleFlowKernel Live;
		if (!TestTrue(TEXT("自减开局"), Live.TryStart(Self, Err))) { AddError(Err); return false; }
		const int32 Hp = Live.FindPlayer(1)->CurrentHp;
		TestFalse(TEXT("自减技拒绝自己为目标"), Live.TryActivateActiveSkill(0, Skill.SkillId, {}, 0, Err));
		TestEqual(TEXT("拒绝不自减"), Live.FindPlayer(0)->CurrentHp, 1);
		if (!TestTrue(TEXT("单项自减发动"), Live.TryActivateActiveSkill(0, Skill.SkillId, {}, 1, Err))) { AddError(Err); return false; }
		TestEqual(TEXT("先求药"), Live.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
		TestEqual(TEXT("仅一次自减"), Live.CountFactsByMoment(EHKAtomicMoment::H11), 1);
		TestEqual(TEXT("自减无受伤技"), Live.CountFactsByMoment(EHKAtomicMoment::H08), 0);
		TestEqual(TEXT("求药前目标未受伤"), Live.FindPlayer(1)->CurrentHp, Hp);
		const auto Root = Live.GetBudget().ActiveRootEventId;
		for (int32 N = 0; N < 4 && Live.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue; ++N)
		{
			auto Rescue = HKLoadoutParity::Reply(Live, bRescue);
			if (bRescue) Rescue.ChosenEntityCardId = 1;
			if (!TestTrue(TEXT("自救或放弃"), Live.SubmitDecision(Rescue, Err))) { AddError(Err); return false; }
		}
		if (bContinue)
		{
			TestEqual(TEXT("独立伤害只问目标"), Live.GetOpenRequest().ResponderSeat, 1);
			TestEqual(TEXT("目标受伤技"), Live.GetOpenRequest().PromptKey, FString(TEXT("SK_WOUNDED")));
			TestEqual(TEXT("自减与独立伤害同根"), Live.GetBudget().ActiveRootEventId, Root);
			TestTrue(TEXT("放弃受伤技"), HKLoadoutParity::DeclineAll(Live, Err));
		}
		TestEqual(TEXT("自减者生死"), Live.FindPlayer(0)->bAlive, bRescue);
		TestEqual(TEXT("终局或无授权时阻断"), Live.FindPlayer(1)->CurrentHp, Hp - (bContinue ? 1 : 0));
		TestEqual(TEXT("终局优先"), Live.GetOutcome(), bTerminal ? EHKBattleOutcome::EnemyWin : EHKBattleOutcome::InProgress);
		TestEqual(TEXT("非终局死亡才移交"), Live.GetTurnOwnerSeat(), bTerminal || bRescue ? 0 : 1);
		TestTrue(TEXT("自减链结清"), Live.GetFrameStackDepth() == 0 && !Live.HasOpenRequest() && Live.GetZones().VerifyConservation(Err));
	}
	TestTrue(TEXT("无剩余实体"), B.GetZones().GetSettlementPile().IsEmpty());
	TestTrue(TEXT("守恒"), B.GetZones().VerifyConservation(Err));
	TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
