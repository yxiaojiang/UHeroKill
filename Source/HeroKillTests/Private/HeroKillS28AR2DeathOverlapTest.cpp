// 版权与工程归属：HeroKill
// 职责：自 HeroKillS28ARegressionFixesTest.cpp 拆出，覆盖 Step 28A R2 回归项 151（决斗死亡、紧预算超限、反击补刀与求药中断、重叠两刀独立转移、B76/B289/终局优先级）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28AR2DeathTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 Seats = 3, bool bPlay = true)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = bPlay;
		Cfg.Deck.DeckId = TEXT("DECK_S28A_R2_DEATH"); Cfg.Deck.Name = TEXT("S28A R2 死亡与重叠牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		const TCHAR* Ids[] = { TEXT("CARD_STRIKE"), TEXT("CARD_NULLIFY"), TEXT("CARD_DUEL"), TEXT("CARD_DEMO_DELAY_SKIP"), TEXT("CARD_STRIKE"), TEXT("CARD_OTHER") };
		for (int32 i = 0; i < 24; ++i)
		{
			FHeroKillDeckEntry E; E.CardId = Ids[i % UE_ARRAY_COUNT(Ids)];
			E.Suit = (i % 2 == 0) ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank); E.Count = 1;
			Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28AR2DeathBudgetOverlapTest, "HeroKill.S28A.ReviewR2.DeathBudgetOverlapB76B289", HeroKillS28AR2DeathTests::Flags)
bool FHeroKillS28AR2DeathBudgetOverlapTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 原 B289 单杀死亡。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28AR2DeathTests::MakeConfig(2813ULL, 3, true);
		Cfg.Seats[1].InitialHp = 1;
		Cfg.SeatProfiles.FindOrAdd(0).bHasB289SingleTargetExempt = true;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("B289 绝击出杀"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("放弃出闪与救治"), HKLoadoutParity::DeclineAll(K, Err));
		TestFalse(TEXT("席1阵亡"), K.FindPlayer(1)->bAlive);
		TestEqual(TEXT("单次死亡确认"), K.CountFactsByMoment(EHKAtomicMoment::L09), 1);
		TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 2. 决斗内目标非终局阵亡 -> 决斗底牌弃置、栈空、不向死人重开请求。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28AR2DeathTests::MakeConfig(28131ULL, 3, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DUEL");
		Cfg.Seats[1].InitialHp = 1;
		FHKFlowListenerSpec Kill1;
		Kill1.Registration.OwnerSeat = 2; Kill1.Registration.SkillId = TEXT("SK_KILL_IN_DUEL");
		Kill1.Registration.HandlerId = TEXT("EFF_KILL"); Kill1.Registration.ListenMoment = EHKAtomicMoment::N08;
		Kill1.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Kill1.Registration.EffectTargetRule = EHKEffectTargetRule::FactResponder;
		Kill1.Registration.bMandatory = true; Kill1.Registration.LimitPerTurn = 1;
		Kill1.Action = EHKFlowListenerAction::DealSkillDamage; Kill1.IntParam = 1;
		Cfg.Listeners.Add(Kill1);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("决斗死亡局开局"), K.TryStart(Cfg, Err))) return false;
		const int32 DuelId = K.GetZones().GetHandCards(0)[0];
		FHKTrickActionInput Duel; Duel.ActorSeat = 0; Duel.Kind = EHKTrickKind::Duel; Duel.EffectiveCardId = TEXT("CARD_DUEL");
		Duel.BackingCardIds = { DuelId }; Duel.TargetSeats = { 1 }; Duel.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起决斗在 N08 致席 1 濒死"), K.TryBeginTrick(Duel, Ev, Err) && HKLoadoutParity::DeclineAll(K, Err));
		TestFalse(TEXT("席 1 阵亡"), K.FindPlayer(1)->bAlive);
		TestEqual(TEXT("非终局继续"), K.GetOutcome(), EHKBattleOutcome::InProgress);
		TestFalse(TEXT("决斗绝不向死人重开请求"), K.HasOpenRequest());
		TestEqual(TEXT("栈彻底清空"), K.GetFrameStackDepth(), 0);
		TestTrue(TEXT("决斗底牌已弃置"), K.GetZones().GetDiscardPile().Contains(DuelId));
		TestTrue(TEXT("决斗死亡局守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 3. 紧预算下嵌套反击触发 BudgetExceeded，无残留 OpenRequest。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28AR2DeathTests::MakeConfig(28132ULL, 2, true);
		Cfg.MaxRootBudget = 2;
		FHKFlowListenerSpec Cnt;
		Cnt.Registration.OwnerSeat = 1; Cnt.Registration.SkillId = TEXT("SK_BUDGET_CNT");
		Cnt.Registration.HandlerId = TEXT("EFF_CNT"); Cnt.Registration.ListenMoment = EHKAtomicMoment::A03;
		Cnt.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		Cnt.Registration.EffectTargetRule = EHKEffectTargetRule::FactActor;
		Cnt.Registration.bMandatory = true;
		Cnt.Action = EHKFlowListenerAction::CounterStrikeBack;
		Cfg.Listeners.Add(Cnt);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("紧预算开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestFalse(TEXT("嵌套反击触发预算超限"), K.TryBeginStrike(In, Ev, Err));
		TestEqual(TEXT("对局封口 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("诊断码为 BudgetExceeded"), K.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
		TestFalse(TEXT("超限无残留请求"), K.HasOpenRequest());
	}

	// 3B. R2-01C：反击回原伤害窗后再补刀 + 求药期间 L04 打断嵌套攻击后恢复重签新号且拒旧求药号。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28AR2DeathTests::MakeConfig(28138ULL, 3, true);
		Cfg.Seats[2].InitialHp = 2;
		FHKFlowListenerSpec Cnt;
		Cnt.Registration.OwnerSeat = 2; Cnt.Registration.SkillId = TEXT("SK_R201C_CNT");
		Cnt.Registration.HandlerId = TEXT("EFF_CNT"); Cnt.Registration.ListenMoment = EHKAtomicMoment::H09;
		Cnt.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		Cnt.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource;
		Cnt.Registration.PhaseOrder = -1;
		Cnt.Registration.bMandatory = true; Cnt.Registration.LimitPerTurn = 1;
		Cnt.Action = EHKFlowListenerAction::CounterStrikeBack;
		Cfg.Listeners.Add(Cnt);
		FHKFlowListenerSpec Bonus;
		Bonus.Registration.OwnerSeat = 1; Bonus.Registration.SkillId = TEXT("SK_R201C_BONUS");
		Bonus.Registration.HandlerId = TEXT("EFF_BONUS"); Bonus.Registration.ListenMoment = EHKAtomicMoment::H09;
		Bonus.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Bonus.Registration.EffectTargetRule = EHKEffectTargetRule::FactFinalDamaged;
		Bonus.Registration.PhaseOrder = 1;
		Bonus.bAskConfirm = true; Bonus.Registration.LimitPerTurn = 1;
		Bonus.Action = EHKFlowListenerAction::FollowupBonusSlash;
		Cfg.Listeners.Add(Bonus);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("R2-01C 反击补刀局开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 2 };
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("发起外层攻击 0->2"), K.TryBeginStrike(In, Ev, Err))) return false;
		TestTrue(TEXT("席 2 放弃外层防御扣 1 血触发反击"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("席 2 扣至 1 血"), K.FindPlayer(2)->CurrentHp, 1);
		TestEqual(TEXT("先进入反击 2->0 防闪"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestEqual(TEXT("反击目标为席 0"), K.GetOpenRequest().ResponderSeat, 0);
		TestTrue(TEXT("席 0 放弃反击扣 1 血"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("席 0 降为 3 血"), K.FindPlayer(0)->CurrentHp, 3);
		// 内层席 0 受伤窗跳过席 1 补刀（保留额度），回到外层席 2 受伤窗再发动补刀。
		if (K.GetOpenRequest().PromptKey == TEXT("SK_R201C_BONUS"))
		{
			TestTrue(TEXT("内层窗跳过席 1 补刀"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestEqual(TEXT("回到原伤害窗询问补刀"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_R201C_BONUS")));
		TestTrue(TEXT("确认发动补刀"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
		TestEqual(TEXT("补刀防闪打开于席 2"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestEqual(TEXT("补刀目标仍为席 2"), K.GetOpenRequest().ResponderSeat, 2);
		TestTrue(TEXT("席 2 放弃补刀濒死"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("进入求药窗口"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
		TestTrue(TEXT("结清求药"), HKLoadoutParity::DeclineAll(K, Err));
		TestFalse(TEXT("席 2 补刀后阵亡"), K.FindPlayer(2)->bAlive);
		TestEqual(TEXT("R2-01C 反击补刀后栈清空"), K.GetFrameStackDepth(), 0);
		TestTrue(TEXT("R2-01C 守恒"), K.GetZones().VerifyConservation(Err));
	}
	{
		// 求药中 L04 打断：4 席（0/1/2 友方，3 敌方）保证非终局且按 B2 先问席 0 求药记录 OldDyingSeq，
		// 席 0 让过后席 1 的 L04 触发嵌套攻击 1->0，结清后必须恢复求药并重签 NewDyingSeq > ChildSeq > OldDyingSeq，旧求药号与子号重放均被拒。
		FHKBattleFlowStartConfig DCfg = HeroKillS28AR2DeathTests::MakeConfig(28139ULL, 4, true);
		DCfg.Seats[1].Faction = EHeroKillBattleFaction::Ally;
		DCfg.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		DCfg.Seats[3].Faction = EHeroKillBattleFaction::Enemy;
		DCfg.Seats[2].InitialHp = 2;
		FHKFlowListenerSpec Interrupt;
		Interrupt.Registration.OwnerSeat = 1; Interrupt.Registration.SkillId = TEXT("SK_R201C_DYING_INT");
		Interrupt.Registration.HandlerId = TEXT("EFF_CNT"); Interrupt.Registration.ListenMoment = EHKAtomicMoment::L04;
		Interrupt.Registration.SubscriptionRelation = EHKSubscriptionRelation::Responder;
		Interrupt.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource;
		Interrupt.Registration.bMandatory = true; Interrupt.Registration.LimitPerTurn = 1;
		Interrupt.Action = EHKFlowListenerAction::CounterStrikeBack;
		DCfg.Listeners.Add(Interrupt);
		FHKBattleFlowKernel D;
		if (!TestTrue(TEXT("求药中断局开局"), D.TryStart(DCfg, Err))) return false;
		FHKDamageInput Lethal; Lethal.SourceSeat = 0; Lethal.TargetSeat = 2; Lethal.BaseAmount = 2;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("席 2 受致命 2 伤进入求药"), D.TryBeginDamage(Lethal, Ev, Err));
		if (!TestEqual(TEXT("先问席 0 求药"), D.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue)) return false;
		const uint64 OldDyingSeq = D.GetOpenRequest().RequestSeq;
		TestEqual(TEXT("先问席 0 求药"), D.GetOpenRequest().ResponderSeat, 0);
		TestTrue(TEXT("首问席让过触发席 1 的 L04 打断"), D.SubmitDecision(HKLoadoutParity::Reply(D, false), Err));
		if (!TestEqual(TEXT("L04 触发打断嵌套反击防闪"), D.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge)) return false;
		const uint64 ChildSeq = D.GetOpenRequest().RequestSeq;
		TestTrue(TEXT("打断攻击子序号大于旧求药号"), ChildSeq > OldDyingSeq);
		TestTrue(TEXT("席 0 放弃打断攻击"), D.SubmitDecision(HKLoadoutParity::Reply(D, false), Err));
		TestEqual(TEXT("求药窗口恢复"), D.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
		TestTrue(TEXT("求药恢复重签新号"), D.GetOpenRequest().RequestSeq > ChildSeq);
		auto ReplayOld = HKLoadoutParity::Reply(D, false); ReplayOld.RequestSeq = OldDyingSeq;
		TestFalse(TEXT("旧求药序号重放拒绝"), D.SubmitDecision(ReplayOld, Err));
		auto ReplayChild = HKLoadoutParity::Reply(D, false); ReplayChild.RequestSeq = ChildSeq;
		TestFalse(TEXT("打断子序号重放拒绝"), D.SubmitDecision(ReplayChild, Err));
		TestTrue(TEXT("结清剩余求药"), HKLoadoutParity::DeclineAll(D, Err));
		TestFalse(TEXT("席 2 确认阵亡"), D.FindPlayer(2)->bAlive);
		TestEqual(TEXT("求药中断后栈清空"), D.GetFrameStackDepth(), 0);
		TestTrue(TEXT("求药中断局守恒"), D.GetZones().VerifyConservation(Err));
	}

	// 4. 重叠两刀（门神接管形成 {1,1}）：单底牌不提前弃置，两刀各自独立转移链均可 1->3。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28AR2DeathTests::MakeConfig(28133ULL, 4, true);
		Cfg.SeatProfiles.FindOrAdd(0).MaxStrikeTargets = 2;
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
		Cfg.SeatProfiles.FindOrAdd(1).bHasMenShenTakeover = true;
		Cfg.SeatProfiles.FindOrAdd(1).MenShenProtectedSeat = 2;
		Cfg.SeatProfiles.FindOrAdd(1).MenShenBoundBySeat = 1;
		Cfg.SeatProfiles.FindOrAdd(1).bHasChenYuTransfer = true;
		Cfg.SeatProfiles.FindOrAdd(1).bChenYuRequiresCard = false;
		Cfg.SeatProfiles.FindOrAdd(1).bHasArmorDodgeJudge = true;
		Cfg.SeatProfiles.FindOrAdd(3).bHasChenYuTransfer = true;
		Cfg.SeatProfiles.FindOrAdd(3).bChenYuRequiresCard = false;
		FHKCardEquipRuleInfo Wep; Wep.bIsEquipment = true; Wep.Slot = EHeroKillEquipmentSlot::Weapon; Wep.AttackRange = 3;
		Cfg.EquipRulesByCardId.Add(TEXT("CARD_WEAPON"), Wep);
		// 将席 1 攻击距离用武器满足：4 席环 1->3 距离 2，给席 1 装射程 3 武器。
		Cfg.Deck.Entries[1].CardId = TEXT("CARD_WEAPON");
		FHKBattleFlowKernel M;
		if (!TestTrue(TEXT("重叠两刀局 M 开局"), M.TryStart(Cfg, Err))) return false;
		const int32 Wep1 = M.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("席 1 装武器"), M.TestOnly_MoveCardDirect(Wep1, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err));
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.TargetSeats = { 1, 2 };
		In.BackingCardIds = { M.GetZones().GetHandCards(0)[0] };
		const int32 StrikeM = In.BackingCardIds[0];
		const int32 DiscBefore = M.GetZones().GetDiscardPile().Num();
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("发起重叠两刀 {1,2} -> {1,1}"), M.TryBeginStrike(In, Ev, Err))) return false;
		// 第 1 刀：席 1 转移 1 -> 3，席 3 拒回传 3 -> 1 后放弃承伤。
		TestEqual(TEXT("第 1 刀进入席 1 转移"), M.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeTargetTransfer);
		auto T1 = HKLoadoutParity::Reply(M, true); T1.ChosenTargetSeat = 3;
		TestTrue(TEXT("第 1 刀转移 1 -> 3"), M.SubmitDecision(T1, Err));
		auto Back1 = HKLoadoutParity::Reply(M, true); Back1.ChosenTargetSeat = 1;
		TestFalse(TEXT("第 1 刀禁止回传 3 -> 1"), M.SubmitDecision(Back1, Err));
		TestTrue(TEXT("席 3 放弃继续转移"), M.SubmitDecision(HKLoadoutParity::Reply(M, false), Err));
		TestTrue(TEXT("第 1 刀席 3 放弃受 1 伤"), M.SubmitDecision(HKLoadoutParity::Reply(M, false), Err));
		TestEqual(TEXT("第 1 刀后席 3 为 3 血"), M.FindPlayer(3)->CurrentHp, 3);
		TestFalse(TEXT("第 1 刀后底牌未提前弃置"), M.GetZones().GetDiscardPile().Contains(StrikeM));
		// 第 2 刀：门神接管后仍在席 1，允许独立转移链再次 1 -> 3。
		TestEqual(TEXT("第 2 刀自动开启席 1 转移"), M.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeTargetTransfer);
		TestEqual(TEXT("第 2 刀应答席为 1"), M.GetOpenRequest().ResponderSeat, 1);
		auto T2 = HKLoadoutParity::Reply(M, true); T2.ChosenTargetSeat = 3;
		TestTrue(TEXT("第 2 刀独立转移链允许再次 1 -> 3"), M.SubmitDecision(T2, Err));
		TestTrue(TEXT("席 3 放弃转移并受第 2 伤"), M.SubmitDecision(HKLoadoutParity::Reply(M, false), Err)
			&& M.SubmitDecision(HKLoadoutParity::Reply(M, false), Err));
		TestEqual(TEXT("第 2 刀后席 3 为 2 血"), M.FindPlayer(3)->CurrentHp, 2);
		TestEqual(TEXT("单张底牌仅弃置一次"), M.GetZones().GetDiscardPile().Num(), DiscBefore + 1);
		TestTrue(TEXT("底牌入弃堆"), M.GetZones().GetDiscardPile().Contains(StrikeM));
		TestEqual(TEXT("两刀后栈清空"), M.GetFrameStackDepth(), 0);
	}

	// 5. B76 非终局中止第 2 刀 / B289 单目标非终局豁免续结 / 真人终局优先于 B289。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28AR2DeathTests::MakeConfig(28134ULL, 3, true);
		Cfg.Seats[0].bIsHuman = false;
		Cfg.Seats[0].InitialHp = 1;
		Cfg.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Cfg.Seats[2].bIsHuman = true;
		Cfg.SeatProfiles.FindOrAdd(0).MaxStrikeTargets = 2;
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
		Cfg.SeatProfiles.FindOrAdd(1).bHasMenShenTakeover = true;
		Cfg.SeatProfiles.FindOrAdd(1).MenShenProtectedSeat = 2;
		Cfg.SeatProfiles.FindOrAdd(1).MenShenBoundBySeat = 1;
		FHKFlowListenerSpec Cnt;
		Cnt.Registration.OwnerSeat = 1; Cnt.Registration.SkillId = TEXT("SK_CNT_B76");
		Cnt.Registration.HandlerId = TEXT("EFF_CNT"); Cnt.Registration.ListenMoment = EHKAtomicMoment::H09;
		Cnt.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		Cnt.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource;
		Cnt.Registration.bMandatory = true; Cnt.Registration.LimitPerTurn = 1;
		Cnt.Action = EHKFlowListenerAction::CounterStrikeBack;
		Cfg.Listeners.Add(Cnt);
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("B76 重叠两刀开局"), B.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { B.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1, 2 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起重叠两刀触发首刀反击致死"), B.TryBeginStrike(In, Ev, Err) && HKLoadoutParity::DeclineAll(B, Err));
		TestFalse(TEXT("非真人发起者 0 阵亡"), B.FindPlayer(0)->bAlive);
		TestEqual(TEXT("非终局继续"), B.GetOutcome(), EHKBattleOutcome::InProgress);
		TestEqual(TEXT("B76 中止第 2 刀，席 1 仅受首刀 1 伤剩 3"), B.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("B76 后栈清空"), B.GetFrameStackDepth(), 0);
		TestTrue(TEXT("B76 守恒"), B.GetZones().VerifyConservation(Err));
	}
	for (int32 Mode = 0; Mode < 3; ++Mode)
	{
		// Mode 0: 无 B289 单目标（A03 反击死非真人 0 -> 跳过命中）；Mode 1: B289 单目标豁免（非终局仍命中）；Mode 2: B289 + 真人阵亡（终局优先中断）。
		const bool bB289 = Mode != 0;
		const bool bHumanDie = Mode == 2;
		FHKBattleFlowStartConfig Cfg = HeroKillS28AR2DeathTests::MakeConfig(28135ULL + Mode, 3, true);
		Cfg.Seats[0].bIsHuman = bHumanDie;
		Cfg.Seats[0].InitialHp = 1;
		Cfg.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Cfg.Seats[2].bIsHuman = !bHumanDie;
		Cfg.SeatProfiles.FindOrAdd(0).bHasB289SingleTargetExempt = bB289;
		FHKFlowListenerSpec CntA03;
		CntA03.Registration.OwnerSeat = 1; CntA03.Registration.SkillId = TEXT("SK_CNT_A03");
		CntA03.Registration.HandlerId = TEXT("EFF_CNT"); CntA03.Registration.ListenMoment = EHKAtomicMoment::A03;
		CntA03.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		CntA03.Registration.EffectTargetRule = EHKEffectTargetRule::FactActor;
		CntA03.Registration.bMandatory = true; CntA03.Registration.LimitPerTurn = 1;
		CntA03.Action = EHKFlowListenerAction::CounterStrikeBack;
		Cfg.Listeners.Add(CntA03);
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("B289 三态开局"), B.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { B.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		In.bB289SingleTargetExempt = bB289;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起单目标杀触发 A03 反击致死"), B.TryBeginStrike(In, Ev, Err) && HKLoadoutParity::DeclineAll(B, Err));
		TestFalse(TEXT("发起者 0 阵亡"), B.FindPlayer(0)->bAlive);
		TestEqual(TEXT("终局判定"), B.GetOutcome(), bHumanDie ? EHKBattleOutcome::EnemyWin : EHKBattleOutcome::InProgress);
		TestEqual(TEXT("席 1 最终血量符合 B76/B289/终局优先级"), B.FindPlayer(1)->CurrentHp, Mode == 1 ? 3 : 4);
		TestEqual(TEXT("栈清空"), B.GetFrameStackDepth(), 0);
		TestTrue(TEXT("B289 三态守恒"), B.GetZones().VerifyConservation(Err));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
