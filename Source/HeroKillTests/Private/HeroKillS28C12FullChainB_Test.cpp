// 版权与工程归属：HeroKill
// 职责：逐行核销 HK-CORE-006 Step 28C-12 全链路专项验收后半批（12.07～12.12）：两人争牌/重洗、三区混选、多层伤害救援反击第三方、死亡/终局/复活、十层链/越界/换槽/旁观重放及 005 原 30 行总验。
// 依赖：AutomationTest、HKBattleFlowKernel.h、HKAtomicCatalog.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头测试，全部驱动真实生产入口 FHKBattleFlowKernel，零 UObject、零 I/O。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKAtomicCatalog.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28C12B
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 SeatCount, int32 Opening, int32 DeckCount)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_28C12B");
		Cfg.Deck.Name = TEXT("28C12 后半批牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < DeckCount; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = (i == 0) ? TEXT("CARD_STRIKE") : (i % 3 == 0 ? TEXT("CARD_PEACH") : TEXT("CARD_OTHER"));
			E.Suit = (i % 2 == 0) ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade;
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
			Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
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

// 12.07：两人争 A 或 A 已重洗 — 无复制、无从新区域追回，按实得对账
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C12_07_Test, "HeroKill.S28C12.07.TwoClaimantsAndReshuffleNoDuplicate", HeroKillS28C12B::Flags)
bool FHeroKillS28C12_07_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C12B;
	FHKBattleFlowStartConfig Cfg = MakeConfig(1207ULL, 4, 1, 8);
	Cfg.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
	Cfg.SeatProfiles.FindOrAdd(0).bStrikeForceHitByCard = true;
	Cfg.SeatProfiles.FindOrAdd(0).bStrikeEnablePreventReplace = true;
	// 席 2 与席 3 同时争抢首弃牌 A：按逆时针顺序席 2 先得，席 3 重验失牌不再复制或追回
	Cfg.Listeners.Add(MakeListener(2, TEXT("SK_1207_CLAIM_2"), EHKAtomicMoment::M08, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::InheritDiscardedCards, true, 1));
	Cfg.Listeners.Add(MakeListener(3, TEXT("SK_1207_CLAIM_3"), EHKAtomicMoment::M08, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::InheritDiscardedCards, true, 1));

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 FirstDiscard = K.GetZones().GetHandCards(1)[0];
	const int32 Hand2Before = K.GetZones().GetHandCards(2).Num();
	const int32 Hand3Before = K.GetZones().GetHandCards(3).Num();

	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("出杀"), K.TryBeginStrike(In, Ev, Err));
	TestTrue(TEXT("确认防伤"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestTrue(TEXT("首弃 A"), K.SubmitDecision(PickFirstToken(K), Err));

	TestFalse(TEXT("争抢与收尾结清"), K.HasOpenRequest());
	TestTrue(TEXT("承接原实体 A"), K.GetZones().GetHandCards(2).Contains(FirstDiscard));
	TestEqual(TEXT("先序席 2 实得 A"), K.GetZones().GetHandCards(2).Num(), Hand2Before + 1);
	TestEqual(TEXT("后序席 3 不复制也不追回"), K.GetZones().GetHandCards(3).Num(), Hand3Before);
	TestTrue(TEXT("实体严格守恒无复制"), K.GetZones().VerifyConservation(Err));

	// 子景 B：牌堆空时首弃 A，同窗先序强运摸牌先将 A 重洗离弃牌堆后，后序承接监听不得复制或从新区域追回
	{
		FHKBattleFlowStartConfig CfgB = MakeConfig(12072ULL, 3, 1, 3); // 恰好 3 张牌：发完 3 席后牌堆为空
		CfgB.Deck.bAllowDiscardRecycle = true;
		CfgB.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
		CfgB.SeatProfiles.FindOrAdd(0).bStrikeForceHitByCard = true;
		CfgB.SeatProfiles.FindOrAdd(0).bStrikeEnablePreventReplace = true;
		// 席 1 在 M08 先序强制摸 1（触发弃牌堆回收，把 A 重洗抽回席 1 手牌），席 2 后序在同 M08 尝试承接 A
		CfgB.Listeners.Add(MakeListener(1, TEXT("SK_1207B_RECYCLE_DRAW"), EHKAtomicMoment::M08, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::DrawCards, true, 1));
		CfgB.Listeners.Add(MakeListener(2, TEXT("SK_1207B_INHERIT"), EHKAtomicMoment::M08, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::InheritDiscardedCards, true, 1));

		FHKBattleFlowKernel KB;
		if (!TestTrue(TEXT("重洗离堆子景开局"), KB.TryStart(CfgB, Err))) return false;
		const int32 OrigA = KB.GetZones().GetHandCards(1)[0];
		const int32 Hand2B = KB.GetZones().GetHandCards(2).Num();
		FHKStrikeActionInput InB; InB.AttackerSeat = 0; InB.BackingCardIds = { KB.GetZones().GetHandCards(0)[0] }; InB.TargetSeats = { 1 };
		uint64 EvB = 0ULL;
		TestTrue(TEXT("出杀"), KB.TryBeginStrike(InB, EvB, Err));
		TestTrue(TEXT("确认防伤"), KB.SubmitDecision(HKLoadoutParity::Reply(KB, true), Err));
		TestTrue(TEXT("首弃 A 触发回收重洗，A 离开弃牌堆后席 2 不得追回"), KB.SubmitDecision(PickFirstToken(KB), Err));
		// 此时停在第二弃前：A 已被先序摸牌回收重洗进席 1 手牌，后序席 2 承接不得复制或从新区域追回 A
		TestFalse(TEXT("A 重洗离堆后席 2 未非法复制或追回 A"), KB.GetZones().GetHandCards(2).Contains(OrigA));
		TestEqual(TEXT("席 2 首弃窗手牌数未增加"), KB.GetZones().GetHandCards(2).Num(), Hand2B);
		TestTrue(TEXT("A 已重洗回到席 1 手牌"), KB.GetZones().GetHandCards(1).Contains(OrigA));
		// 结清可能重开的第二问，并确认无残留请求及最终归属唯一
		for (int32 Guard = 0; KB.HasOpenRequest() && Guard < 8; ++Guard)
		{
			if (KB.GetOpenFlowRequestKind() == EHKFlowRequestKind::SequentialDiscardSelect) TestTrue(TEXT("完成第二弃"), KB.SubmitDecision(PickFirstToken(KB), Err));
			else TestTrue(TEXT("结清"), KB.SubmitDecision(HKLoadoutParity::Reply(KB, false), Err));
		}
		TestFalse(TEXT("重洗子景最终无开放请求"), KB.HasOpenRequest());
		TestTrue(TEXT("重洗事实 D07 已触发"), KB.CountFactsByMoment(EHKAtomicMoment::D07) >= 1);
		int32 RecycledGains = 0;
		for (const auto& Fact : KB.GetPublishedFacts())
		{
			if (Fact.Moment == EHKAtomicMoment::D05 && Fact.EntityCardIds.Contains(OrigA)) ++RecycledGains;
		}
		TestEqual(TEXT("A 两次弃置均由席1重洗摸回"), RecycledGains, 2);
		TestTrue(TEXT("终态 A 归席1"), KB.GetZones().GetHandCards(1).Contains(OrigA));
		TestFalse(TEXT("终态席 2 仍未非法获得 A"), KB.GetZones().GetHandCards(2).Contains(OrigA));
		TestTrue(TEXT("终态 OrigA 仍在唯一合法区域"), KB.GetZones().FindEntityCard(OrigA) != nullptr);
		TestTrue(TEXT("重洗离堆后实体守恒"), KB.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 12.08：三区混选、原余牌被移走 — 明盲正确，重验后有牌必选，无牌停止
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C12_08_Test, "HeroKill.S28C12.08.ThreeZoneMixedSelectAndEmptyStop", HeroKillS28C12B::Flags)
bool FHeroKillS28C12_08_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C12B;
	FHKBattleFlowStartConfig Cfg = MakeConfig(1208ULL, 2, 2, 8);
	Cfg.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
	Cfg.SeatProfiles.FindOrAdd(0).bStrikeForceHitByCard = true;
	Cfg.SeatProfiles.FindOrAdd(0).bStrikeEnablePreventReplace = true;
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;

	// 将席 1 的第二张手牌移入装备区、牌堆顶移入判定区，构造手牌(盲)+装备(明)+判定(明)完整三区混选
	const int32 EquipCard = K.GetZones().GetHandCards(1)[1];
	const int32 JudgeCard = K.GetZones().GetDrawPile()[0];
	TestTrue(TEXT("席 1 装备入槽"), K.TestOnly_MoveCardDirect(EquipCard, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err));
	TestTrue(TEXT("席 1 判定区放延时牌"), K.TestOnly_PlaceDelayedTrickSetup(1, JudgeCard, TEXT("CARD_DEMO_DELAY_SKIP"), false, Err));

	FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("出杀"), K.TryBeginStrike(In, Ev, Err));
	TestTrue(TEXT("确认防伤"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestEqual(TEXT("首弃看到手牌+装备+判定共 3 候选"), K.GetOpenRequest().Options.Num(), 3);

	// 观察者视图与选项明盲验证：暗手牌不曝光实体 ID，装备与判定明牌可见
	int32 BlindOpts = 0, PublicOpts = 0;
	for (const FHKRequestOption& Opt : K.GetOpenRequest().Options)
	{
		if (Opt.PublicEntityCardId == FHeroKillEntityCard::InvalidEntityCardId) ++BlindOpts;
		else ++PublicOpts;
	}
	TestEqual(TEXT("1 枚暗手牌选项"), BlindOpts, 1);
	TestEqual(TEXT("2 枚明牌选项（装备+判定）"), PublicOpts, 2);
	const FHKObserverView View0 = K.BuildObserverView(0);
	TestTrue(TEXT("席 0 可见席 1 装备区"), View0.PublicEquipIdsBySeat.IsValidIndex(1) && View0.PublicEquipIdsBySeat[1].Contains(EquipCard));
	TestFalse(TEXT("席 0 不可见席 1 暗手牌"), View0.ViewerHandEntityIds.Contains(K.GetZones().GetHandCards(1)[0]));

	// 提交首弃后仍余 2 牌，弹出第二弃；再额外验证“原余牌被移走重验无牌停止”
	TestTrue(TEXT("提交首弃"), K.SubmitDecision(PickFirstToken(K), Err));
	TestEqual(TEXT("重验后有牌必选"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::SequentialDiscardSelect);
	TestEqual(TEXT("第二弃恰好剩 2 候选"), K.GetOpenRequest().Options.Num(), 2);
	TestTrue(TEXT("提交第二弃"), K.SubmitDecision(PickFirstToken(K), Err));
	TestFalse(TEXT("结清且零伤"), K.HasOpenRequest());
	TestEqual(TEXT("席 1 零伤"), K.FindPlayer(1)->CurrentHp, 4);
	TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));

	// 子景 B：首弃后挂起期间，席 1 原余牌被移走 -> 恢复重验发现三区为空自动停止不抛错
	{
		FHKBattleFlowStartConfig CfgB = MakeConfig(12082ULL, 3, 2, 8);
		CfgB.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
		CfgB.SeatProfiles.FindOrAdd(0).bStrikeForceHitByCard = true;
		CfgB.SeatProfiles.FindOrAdd(0).bStrikeEnablePreventReplace = true;
		CfgB.Listeners.Add(MakeListener(2, TEXT("SK_1208B_WAIT"), EHKAtomicMoment::M08, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::SuspendConfirmOnly, false, 0));
		FHKBattleFlowKernel KB;
		if (!TestTrue(TEXT("余牌移走子景开局"), KB.TryStart(CfgB, Err))) return false;
		FHKStrikeActionInput InB; InB.AttackerSeat = 0; InB.BackingCardIds = { KB.GetZones().GetHandCards(0)[0] }; InB.TargetSeats = { 1 };
		uint64 EvB = 0ULL;
		TestTrue(TEXT("出杀"), KB.TryBeginStrike(InB, EvB, Err));
		TestTrue(TEXT("确认防伤"), KB.SubmitDecision(HKLoadoutParity::Reply(KB, true), Err));
		TestTrue(TEXT("首弃第 1 张进入席 2 挂起"), KB.SubmitDecision(PickFirstToken(KB), Err));
		TestEqual(TEXT("停在席 2 挂起窗"), KB.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		// 挂起期间把席 1 剩余手牌移入弃牌堆
		const TArray<int32> RemHand = KB.GetZones().GetHandCards(1);
		for (int32 CId : RemHand) { TestTrue(TEXT("移走原余牌"), KB.TestOnly_MoveCardDirect(CId, FHeroKillCardLocation::MakeDiscardPile(), Err)); }
		TestTrue(TEXT("结清席 2 挂起后重验无牌自动停止"), KB.SubmitDecision(HKLoadoutParity::Reply(KB, false), Err));
		TestFalse(TEXT("无牌停止不再弹第二问"), KB.HasOpenRequest());
		TestEqual(TEXT("席 1 零伤"), KB.FindPlayer(1)->CurrentHp, 4);
		TestTrue(TEXT("守恒"), KB.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 12.09：多层伤害、救援、反击及第三席 — 先救援再延期收益，反击树完再重验第三席
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C12_09_Test, "HeroKill.S28C12.09.MultiLayerDamageRescueCounterAndBystander", HeroKillS28C12B::Flags)
bool FHeroKillS28C12_09_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C12B;
	FHKBattleFlowStartConfig Cfg = MakeConfig(1209ULL, 3, 2, 12);
	Cfg.Seats[1].InitialHp = 1; // 受伤即濒死，需先救援
	Cfg.Seats[2].Faction = EHeroKillBattleFaction::Enemy;
	// 席 1 实伤后反击席 0，席 2 旁观实伤挂起确认（按规则反击树完才轮到席 2）
	FHKFlowListenerSpec Counter = MakeListener(1, TEXT("SK_1209_COUNTER"), EHKAtomicMoment::H09, EHKSubscriptionRelation::FinalDamaged, EHKFlowListenerAction::CounterStrikeBack, true, 1);
	Counter.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource;
	FHKFlowListenerSpec Bystander = MakeListener(2, TEXT("SK_1209_BYSTANDER"), EHKAtomicMoment::H10, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::DrawCards, false, 1);
	Cfg.Listeners.Add(Counter);
	Cfg.Listeners.Add(Bystander);

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	// 保证席 1 手里有药用于自救
	int32 PeachId = FHeroKillEntityCard::InvalidEntityCardId;
	for (int32 CId : K.GetZones().GetDrawPile())
	{
		if (const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId))
		{
			if (C->CardId == TEXT("CARD_PEACH")) { PeachId = CId; break; }
		}
	}
	TestTrue(TEXT("给席 1 准备实体药"), PeachId != FHeroKillEntityCard::InvalidEntityCardId && K.TestOnly_MoveCardDirect(PeachId, FHeroKillCardLocation::MakeHand(1), Err));

	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.Category = EHKDamageCategory::Strike; Dmg.BaseAmount = 1;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起致命 1 伤"), K.TryBeginDamage(Dmg, Ev, Err));
	// 1. 先进入濒死求药，不能提前触发反击或旁观
	TestEqual(TEXT("先救援"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
	FHKFlowDecisionSubmission Rescue = HKLoadoutParity::Reply(K, true);
	Rescue.ChosenEntityCardId = PeachId;
	TestTrue(TEXT("席 1 自救回 1 血"), K.SubmitDecision(Rescue, Err));
	TestEqual(TEXT("席 1 脱险回到 1 血"), K.FindPlayer(1)->CurrentHp, 1);

	// 2. 救援返回后先走反击杀（问席 0 出闪），反击结清后再问旁观者席 2
	TestEqual(TEXT("先开反击出闪询问"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
	TestEqual(TEXT("反击目标为席 0"), K.GetOpenRequest().ResponderSeat, 0);
	TestTrue(TEXT("席 0 放弃出闪承受反击伤"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestEqual(TEXT("席 0 受反击伤扣 1 血"), K.FindPlayer(0)->CurrentHp, 3);

	// 3. 反击自身造成的伤害先问旁观席 2，结束后回到外层原伤害再重验并问旁观席 2，最终全树结清
	TestEqual(TEXT("反击伤害先问旁观第三席"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
	TestEqual(TEXT("反击旁观席为席 2"), K.GetOpenRequest().ResponderSeat, 2);
	TestTrue(TEXT("席 2 结束反击旁观确认"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestEqual(TEXT("反击树完再重验外层伤害问第三席"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
	TestEqual(TEXT("外层旁观席为席 2"), K.GetOpenRequest().ResponderSeat, 2);
	TestTrue(TEXT("席 2 结束外层旁观确认"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestFalse(TEXT("全树结清"), K.HasOpenRequest());
	TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));

	// 子景 B：从真实出杀（TryBeginStrike）切入 -> 放弃出闪 -> 命中造成 1 伤 -> 濒死自救 -> 反击返回 -> 第三席禁用后重验失格跳过
	{
		FHKBattleFlowStartConfig CfgB = MakeConfig(12092ULL, 3, 1, 12);
		CfgB.Seats[1].InitialHp = 1;
		CfgB.Seats[2].Faction = EHeroKillBattleFaction::Enemy;
		CfgB.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
		FHKFlowListenerSpec EmptyRefill = MakeListener(1, TEXT("SK_1209B_EMPTY"), EHKAtomicMoment::M07, EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, true, 1);
		FHKFlowListenerSpec CounterB = MakeListener(1, TEXT("SK_1209B_COUNTER"), EHKAtomicMoment::H09, EHKSubscriptionRelation::FinalDamaged, EHKFlowListenerAction::CounterStrikeBack, true, 1);
		CounterB.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource;
		FHKFlowListenerSpec BystB = MakeListener(2, TEXT("SK_1209B_BYST"), EHKAtomicMoment::H10, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::DrawCards, false, 1);
		CfgB.Listeners.Add(EmptyRefill);
		CfgB.Listeners.Add(CounterB);
		CfgB.Listeners.Add(BystB);

		FHKBattleFlowKernel KB;
		if (!TestTrue(TEXT("完整出杀链开局"), KB.TryStart(CfgB, Err))) return false;
		// 给席 1 塞一张药用于濒死自救
		int32 PeachB = FHeroKillEntityCard::InvalidEntityCardId;
		for (int32 CId : KB.GetZones().GetDrawPile())
		{
			if (const FHeroKillEntityCard* C = KB.GetZones().FindEntityCard(CId))
			{
				if (C->CardId == TEXT("CARD_PEACH")) { PeachB = CId; break; }
			}
		}
		TestTrue(TEXT("给席 1 备药"), PeachB != FHeroKillEntityCard::InvalidEntityCardId && KB.TestOnly_MoveCardDirect(PeachB, FHeroKillCardLocation::MakeHand(1), Err));
		uint64 BystSrcId = 0ULL;
		for (const FHKSourceInstance& Inst : KB.GetRegistry().GetAllInstances())
		{
			if (Inst.Spec.SkillId == TEXT("SK_1209B_BYST")) { BystSrcId = Inst.SourceInstanceId; break; }
		}
		FHKStrikeActionInput StrikeB;
		StrikeB.AttackerSeat = 0; StrikeB.BackingCardIds = { KB.GetZones().GetHandCards(0)[0] }; StrikeB.TargetSeats = { 1 };
		uint64 EvB = 0ULL;
		TestTrue(TEXT("从真实出杀发起"), KB.TryBeginStrike(StrikeB, EvB, Err));
		TestEqual(TEXT("先问席 1 出闪"), KB.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestTrue(TEXT("席 1 放弃出闪承伤进入濒死"), KB.SubmitDecision(HKLoadoutParity::Reply(KB, false), Err));
		TestEqual(TEXT("进入濒死求药"), KB.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
		FHKFlowDecisionSubmission RescueB = HKLoadoutParity::Reply(KB, true); RescueB.ChosenEntityCardId = PeachB;
		TestTrue(TEXT("席 1 自救回 1 血"), KB.SubmitDecision(RescueB, Err));
		TestEqual(TEXT("救援后进入反击出闪"), KB.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		// 反击期间禁用第三席监听，验证反击返回外层时第三席失格被跳过
		TestTrue(TEXT("反击期间禁用第三席来源"), BystSrcId != 0ULL && KB.TryDisableSourceByToken(BystSrcId, TEXT("TOK_1209B"), Err));
		TestTrue(TEXT("席 0 放弃反击闪"), KB.SubmitDecision(HKLoadoutParity::Reply(KB, false), Err));
		TestFalse(TEXT("第三席禁用失格跳过并回到外层攻击树结清"), KB.HasOpenRequest());
		TestEqual(TEXT("席 0 受反击伤扣 1 血"), KB.FindPlayer(0)->CurrentHp, 3);
		TestTrue(TEXT("完整出杀链守恒"), KB.GetZones().VerifyConservation(Err));
	}
	{
		auto Defense = MakeConfig(12093, 3, 1, 10);
		Defense.Deck.Entries[1].CardId = TEXT("CARD_DODGE");
		Defense.Deck.Entries[4].Suit = EHeroKillCardSuit::Spade;
		Defense.SeatProfiles.FindOrAdd(0).StrikeRequiredDodgeCount = 2;
		Defense.SeatProfiles.FindOrAdd(1).bHasArmorDodgeJudge = true;
		Defense.SeatProfiles.FindOrAdd(1).bHasDamageTransfer = true;
		Defense.SeatProfiles.FindOrAdd(1).bDamageTransferRequiresCard = true;
		Defense.Listeners.Add(MakeListener(1, TEXT("SK_EMPTY"), EHKAtomicMoment::M07,
			EHKSubscriptionRelation::Affected, EHKFlowListenerAction::DrawCards, true));
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("防御转伤开局"), B.TryStart(Defense, Err))) return false;
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 0;
		Strike.TargetSeats = {1};
		Strike.BackingCardIds = {B.GetZones().GetHandCards(0)[0]};
		if (!TestTrue(TEXT("双闪攻击"), B.TryBeginStrike(Strike, Ev, Err))) return false;
		auto Dodge = HKLoadoutParity::Reply(B, true);
		Dodge.ChosenEntityCardId = B.GetZones().GetHandCards(1)[0];
		if (!TestTrue(TEXT("首闪清空手牌"), B.SubmitDecision(Dodge, Err))) return false;
		int32 EmptyCount = 0;
		for (const auto& Fact : B.GetPublishedFacts())
		{
			if (Fact.Moment == EHKAtomicMoment::M07 && Fact.Participants.AffectedSeat == 1) ++EmptyCount;
		}
		TestEqual(TEXT("防御席空手事实一次"), EmptyCount, 1);
		TestEqual(TEXT("空手补牌"), B.GetZones().GetHandCards(1).Num(), 1);
		auto Armor = HKLoadoutParity::Reply(B, true);
		Armor.bUseArmorZeroBacking = true;
		if (!TestTrue(TEXT("次闪防具判定"), B.SubmitDecision(Armor, Err))) return false;
		TestEqual(TEXT("黑判失败"), B.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Unmatched);
		TestTrue(TEXT("放弃再闪"), B.SubmitDecision(HKLoadoutParity::Reply(B, false), Err));
		if (!TestEqual(TEXT("攻击进入转伤"), B.GetOpenFlowRequestKind(), EHKFlowRequestKind::DamageTransferChoice)) return false;
		auto Transfer = HKLoadoutParity::Reply(B, true);
		Transfer.ChosenTargetSeat = 2;
		TestFalse(TEXT("缺费用拒绝"), B.SubmitDecision(Transfer, Err));
		TestEqual(TEXT("保留转伤序号"), B.GetOpenRequest().RequestSeq, Transfer.RequestSeq);
		Transfer.ChosenEntityCardId = B.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("原号转伤"), B.SubmitDecision(Transfer, Err));
		TestEqual(TEXT("转移事实一次"), B.CountFactsByMoment(EHKAtomicMoment::H04), 1);
		const auto* Moved = B.GetPublishedFacts().FindByPredicate([](const auto& F) { return F.Moment == EHKAtomicMoment::H04; });
		if (!TestNotNull(TEXT("转移记录"), Moved)) return false;
		TestEqual(TEXT("原伤害来源"), Moved->Participants.OriginalSourceSeat, 0);
		TestEqual(TEXT("转移者"), Moved->Participants.ActorSeat, 1);
		TestEqual(TEXT("最终受伤者"), Moved->Participants.FinalDamagedSeat, 2);
		TestEqual(TEXT("原目标无伤"), B.FindPlayer(1)->CurrentHp, 4);
		TestEqual(TEXT("新目标承伤"), B.FindPlayer(2)->CurrentHp, 3);
		TestEqual(TEXT("外层结清"), B.GetFrameStackDepth(), 0);
		TestTrue(TEXT("攻击底牌清理"), B.GetZones().GetDiscardPile().Contains(Strike.BackingCardIds[0]));
		TestTrue(TEXT("转伤后守恒"), B.GetZones().VerifyConservation(Err));
	}
	{
		auto Reverse = MakeConfig(12094, 3, 1, 10);
		Reverse.Seats[0].bIsHuman = false;
		Reverse.Seats[0].InitialHp = 1;
		Reverse.Seats[2].bIsHuman = true;
		Reverse.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Reverse.SeatProfiles.FindOrAdd(0).MaxStrikeTargets = 2;
		Reverse.SeatProfiles.FindOrAdd(0).bStrikeForceHitByCard = true;
		Reverse.Listeners.Add(Counter);
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("反死局开局"), B.TryStart(Reverse, Err))) return false;
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 0;
		Strike.TargetSeats = {1, 2};
		Strike.BackingCardIds = {B.GetZones().GetHandCards(0)[0]};
		if (!TestTrue(TEXT("双目标首项反击"), B.TryBeginStrike(Strike, Ev, Err))) return false;
		TestTrue(TEXT("反击与求药放弃"), HKLoadoutParity::DeclineAll(B, Err));
		TestFalse(TEXT("攻击者反死"), B.FindPlayer(0)->bAlive);
		TestEqual(TEXT("非终局"), B.GetOutcome(), EHKBattleOutcome::InProgress);
		TestEqual(TEXT("次项目标不受伤"), B.FindPlayer(2)->CurrentHp, 4);
		TestEqual(TEXT("停止剩余目标审查"), B.CountFactsByMoment(EHKAtomicMoment::A03), 2);
		TestTrue(TEXT("清栈守恒"), B.GetFrameStackDepth() == 0 && B.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 12.10：死亡、终局、复活夹具 — 分别核清区、立即中止、真实死转活一次
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C12_10_Test, "HeroKill.S28C12.10.DeathTerminalAndReviveFixtureOnce", HeroKillS28C12B::Flags)
bool FHeroKillS28C12_10_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C12B;
	// A. 非终局死亡清区 + 真实死转活 L12 恰一次
	{
		FHKBattleFlowStartConfig Cfg = MakeConfig(12101ULL, 3, 2, 12);
		Cfg.Seats[1].InitialHp = 1;
		Cfg.Listeners.Add(MakeListener(1, TEXT("SK_1210_DEAD_SRC"), EHKAtomicMoment::H09, EHKSubscriptionRelation::FinalDamaged, EHKFlowListenerAction::DrawCards, false, 1));
		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("3席开局"), K.TryStart(Cfg, Err))) return false;
		// 给席 1 布置装备区与判定区，验证非终局死亡清全三区并注销其来源
		const int32 Eq1 = K.GetZones().GetHandCards(1)[1];
		const int32 Jg1 = K.GetZones().GetDrawPile()[0];
		TestTrue(TEXT("席 1 装备入槽"), K.TestOnly_MoveCardDirect(Eq1, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err));
		TestTrue(TEXT("席 1 判定区放延时牌"), K.TestOnly_PlaceDelayedTrickSetup(1, Jg1, TEXT("CARD_DEMO_DELAY_SKIP"), false, Err));

		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("击杀非终局席 1"), K.TryBeginDamage(Dmg, Ev, Err));
		while (K.HasOpenRequest()) { TestTrue(TEXT("放弃救援"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err)); }
		TestEqual(TEXT("对局继续"), K.GetOutcome(), EHKBattleOutcome::InProgress);
		TestEqual(TEXT("死亡清区后手牌为空"), K.GetZones().GetHandCards(1).Num(), 0);
		TestEqual(TEXT("死亡清区后装备区为空"), K.GetZones().GetAllEquipmentCards(1).Num(), 0);
		TestEqual(TEXT("死亡清区后判定区为空"), K.GetZones().GetJudgmentCards(1).Num(), 0);
		for (const FHKSourceInstance& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.Spec.OwnerSeat == 1) { TestFalse(TEXT("亡者来源已标记失活/不存活"), Inst.bOwnerAlive); }
		}
		TestEqual(TEXT("L11 死亡清区恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::L11), 1);

		TestTrue(TEXT("真实死转活"), K.TestOnly_SetSeatAliveTransition(1, true, Err));
		TestEqual(TEXT("L12 复活恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::L12), 1);
		TestTrue(TEXT("重复存活不重复发 L12"), K.TestOnly_SetSeatAliveTransition(1, true, Err));
		TestEqual(TEXT("重复存活仍为 1 次 L12"), K.CountFactsByMoment(EHKAtomicMoment::L12), 1);
	}
	// B. 真人阵亡立即中止，不触发 L11 清区
	{
		FHKBattleFlowStartConfig Cfg = MakeConfig(12102ULL, 3, 2, 12);
		Cfg.Seats[0].InitialHp = 1; // 席 0 为真人
		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("3席开局"), K.TryStart(Cfg, Err))) return false;
		const int32 HumanHandBefore = K.GetZones().GetHandCards(0).Num();
		FHKDamageInput Dmg; Dmg.SourceSeat = 1; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("击杀真人席 0"), K.TryBeginDamage(Dmg, Ev, Err));
		while (K.HasOpenRequest()) { TestTrue(TEXT("放弃救援"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err)); }
		TestEqual(TEXT("真人死亡立即判败"), K.GetOutcome(), EHKBattleOutcome::EnemyWin);
		TestEqual(TEXT("B83 终局截断不触发 L11 清区"), K.CountFactsByMoment(EHKAtomicMoment::L11), 0);
		TestEqual(TEXT("真人手牌冻结不动"), K.GetZones().GetHandCards(0).Num(), HumanHandBefore);
		TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 12.11：十层合法链、循环越界、换槽和旁观重放 — 有因果诊断，正常链可重复，无泄漏
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C12_11_Test, "HeroKill.S28C12.11.DeepChainBudgetFaultSwapAndObserverReplay", HeroKillS28C12B::Flags)
bool FHeroKillS28C12_11_Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C12B;
	// A. 十层合法父子深度链（10 层连环 D05 父子因果深度）+ 反序注册/换槽等价 + 旁观者零泄漏
	auto RunDeterministicChain = [&](bool bReverseListeners, TArray<FString>& OutLog, int32& OutHand0, int32& OutMaxDepth)
	{
		FHKBattleFlowStartConfig Cfg = MakeConfig(12111ULL, 3, 2, 24);
		FHKFlowListenerSpec L1 = MakeListener(0, TEXT("SK_CHAIN_A"), EHKAtomicMoment::H08, EHKSubscriptionRelation::OriginalSource, EHKFlowListenerAction::DrawCards, true, 1);
		FHKFlowListenerSpec L2 = MakeListener(2, TEXT("SK_CHAIN_B"), EHKAtomicMoment::D05, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::DrawCards, true, 1);
		L2.bAskConfirm = true;
		L2.Registration.bMandatory = false;
		FHKSealSlotBinding A;
		A.SlotIndex = 1;
		A.SealId = TEXT("SUP_A");
		A.TargetSkillId = TEXT("SK_CHAIN_B");
		A.Quadrant = EHKSealQuadrant::NumericParam;
		A.StableModifierKey = TEXT("MOD_A");
		A.NumericDelta = 1;
		FHKSealSlotBinding B = A;
		B.SlotIndex = 2;
		B.SealId = TEXT("SUP_B");
		B.StableModifierKey = TEXT("MOD_B");
		B.Quadrant = EHKSealQuadrant::QuotaCostCondition;
		B.ExtraLimitPerTurn = 1;
		Cfg.SeatSealLoadouts.Add(2, {A, B});
		L2.Registration.LimitPerTurn = 10; // 10 层合法嵌套链
		if (bReverseListeners) { Cfg.Listeners.Add(L2); Cfg.Listeners.Add(L1); }
		else { Cfg.Listeners.Add(L1); Cfg.Listeners.Add(L2); }

		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("重放开局"), K.TryStart(Cfg, Err))) return false;
		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
		uint64 Ev = 0ULL;
		if (bReverseListeners) TestTrue(TEXT("实际交换辅槽"), K.TrySwapSeatSupportSlots(2, 1, 2, Err));
		TestTrue(TEXT("触发十层合法链无故障"), K.TryBeginDamage(Dmg, Ev, Err));
		TArray<FString> Trace;
		for (int32 Step = 0; Step < 16 && K.HasOpenRequest(); ++Step)
		{
			for (int32 Viewer = 0; Viewer < 3; ++Viewer)
			{
				const auto View = K.BuildObserverView(Viewer);
				TestEqual(TEXT("逐步仅见本人手牌"), View.ViewerHandEntityIds, K.GetZones().GetHandCards(Viewer));
				TestEqual(TEXT("仅应答席见请求"), View.VisibleRequest.bOpen, Viewer == K.GetOpenRequest().ResponderSeat);
				Trace.Add(FString::Printf(TEXT("席%d:请求%llu:事件%llu:父%llu:手牌%d:日志%s"), Viewer,
					View.OpenRequestSeq, K.GetOpenRequestOwnerEventId(), K.GetTopFrameParentEventId(),
					View.ViewerHandEntityIds.Num(), *FString::Join(View.VisibleLogs, TEXT("|"))));
			}
			if (!TestTrue(TEXT("逐层确认"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err))) return false;
		}
		TestFalse(TEXT("无残留"), K.HasOpenRequest());
		TestEqual(TEXT("十层合法链未超预算"), K.GetOutcome(), EHKBattleOutcome::InProgress);
		OutLog = K.GetExecutionLog();
		OutLog.Append(Trace);
		for (const auto& Fact : K.GetPublishedFacts())
		{
			OutLog.Add(FString::Printf(TEXT("事实%llu:根%llu:父%llu:事件%llu:时刻%d:单位%llu"),
				Fact.FactId, Fact.RootEventId, Fact.ParentEventId, Fact.EventId, static_cast<int32>(Fact.Moment), Fact.UnitIndex));
		}
		OutHand0 = K.GetZones().GetHandCards(0).Num();
		// 以窗口帧池实测并发峰值深度 + D05 连续因果事实数共同验证真实 10 层父子嵌套深度（平铺摸牌峰值仅为 1）
		OutMaxDepth = K.TestOnly_GetWindowPoolPeakActive();
		TestTrue(FString::Printf(TEXT("真实并发窗口嵌套峰值深度 >= 10 (实测 %d)"), OutMaxDepth), OutMaxDepth >= 10);
		TestTrue(TEXT("至少达到 10 次连续 D05 摸牌"), K.CountFactsByMoment(EHKAtomicMoment::D05) >= 10);
		// 旁观者零泄漏检查（席 2 看不到席 0/1 暗手牌）
		const FHKObserverView View2 = K.BuildObserverView(2);
		for (int32 C0 : K.GetZones().GetHandCards(0))
		{
			TestFalse(TEXT("旁观者席 2 不可见席 0 暗手牌"), View2.ViewerHandEntityIds.Contains(C0));
		}
		for (int32 C1 : K.GetZones().GetHandCards(1))
		{
			TestFalse(TEXT("旁观者席 2 不可见席 1 暗手牌"), View2.ViewerHandEntityIds.Contains(C1));
		}
		return TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));
	};
	TArray<FString> LogA, LogB; int32 HandA = 0, HandB = 0, DepthA = 0, DepthB = 0;
	if (!RunDeterministicChain(false, LogA, HandA, DepthA) || !RunDeterministicChain(true, LogB, HandB, DepthB)) return false;
	TestEqual(TEXT("同种子重放手牌数一致"), HandA, HandB);
	TestEqual(TEXT("同种子重放因果深度一致"), DepthA, DepthB);
	TestEqual(TEXT("同种子重放日志条数一致"), LogA.Num(), LogB.Num());
	TestEqual(TEXT("同种子重放日志内容逐行一致"), FString::Join(LogA, TEXT("\n")), FString::Join(LogB, TEXT("\n")));

	// B. 互相触发循环越界 -> 触发 BudgetExceeded 因果诊断而非死循环
	{
		FHKBattleFlowStartConfig Cfg = MakeConfig(12112ULL, 2, 1, 20);
		Cfg.MaxRootBudget = 12;
		Cfg.Listeners.Add(MakeListener(0, TEXT("SK_LOOP_0"), EHKAtomicMoment::D05, EHKSubscriptionRelation::AnySeat, EHKFlowListenerAction::DrawCards, true, 1));
		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("越界局开局"), K.TryStart(Cfg, Err))) return false;
		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
		// 注入 H08 摸 1 启动互触循环
		uint64 Sid = 0ULL;
		TestTrue(TEXT("注册启动摸牌"), K.TestOnly_AddListener(MakeListener(0, TEXT("SK_LOOP_START"), EHKAtomicMoment::H08, EHKSubscriptionRelation::OriginalSource, EHKFlowListenerAction::DrawCards, true, 1), Sid, Err));
		uint64 Ev = 0ULL;
		K.TryBeginDamage(Dmg, Ev, Err);
		TestEqual(TEXT("循环越界封口为 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("诊断原因为 BudgetExceeded"), K.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
		const auto& Diag = K.GetDiagnostic();
		TestEqual(TEXT("边界预算"), Diag.UsedBudget, 12);
		TestEqual(TEXT("根事件"), Diag.RootEventId, Ev);
		TestEqual(TEXT("事件链长度"), Diag.ChargedEvents.Num(), 12);
		TestTrue(TEXT("来源链起止"), Diag.TriggerTrace.Num() >= 10 && Diag.TriggerTrace[0].Contains(TEXT("SK_LOOP_START"))
			&& Diag.TriggerTrace.Last().Contains(TEXT("SK_LOOP_0")));
		TestTrue(TEXT("父事件关联"), Diag.ParentEvents.Num() == 12 && Diag.ParentEvents.Last() != 0 && Diag.EventId == Diag.ChargedEvents.Last());
		TestTrue(TEXT("诊断携带原因说明"), !K.GetDiagnostic().Reason.IsEmpty());
	}
	return true;
}

// 12.12：原 30 行、174 旧名及新增全部回归归属与 164 目录收口总验
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C12_12_Test, "HeroKill.S28C12.12.Legacy30RowsRegisterAndCatalogClosure", HeroKillS28C12B::Flags)
bool FHeroKillS28C12_12_Test::RunTest(const FString& Parameters)
{
	// 1. 核对 164 项目录零 PlannedFor*、零缺项
	const TArray<FHKAtomicMomentDescriptor>& All = FHKAtomicCatalog::GetAllEntries();
	TestEqual(TEXT("164 项目录闭合"), All.Num(), 164);
	for (const FHKAtomicMomentDescriptor& D : All)
	{
		TestTrue(TEXT("无未落实项"), D.WritePointStatus == EHKWritePointStatus::ImplementedInKernel || D.WritePointStatus == EHKWritePointStatus::FixtureOnly);
	}
	// 2. 核对 174 项迁移台账文件完整可读且恰含 174 条目
	FString RegText;
	if (!TestTrue(TEXT("读取 174 项迁移台账"), FFileHelper::LoadFileToString(RegText, *FPaths::Combine(FPaths::ProjectDir(), TEXT("PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md"))))) return false;
	TArray<FString> Lines;
	RegText.ParseIntoArrayLines(Lines);
	int32 Count174 = 0;
	for (const FString& Line : Lines)
	{
		if (Line.StartsWith(TEXT("| ")) && Line.Contains(TEXT("`HeroKill.")))
		{
			++Count174;
		}
	}
	TestEqual(TEXT("逐名台账精确 174 条"), Count174, 174);
	// 逐行对照独立注册的完整用例名，实际执行结果由本次全量报告核验。
	TArray<FAutomationTestInfo> Registered;
	FAutomationTestFramework::Get().GetValidTestNames(Registered);
	TSet<FString> Names;
	TSet<FString> Matrix;
	for (const auto& Info : Registered)
	{
		const FString Name = Info.GetDisplayName();
		Names.Add(Name);
		if (Name.StartsWith(TEXT("HeroKill.S28C"))) Matrix.Add(Name);
	}
	TestEqual(TEXT("006 逐行独立注册"), Matrix.Num(), 159);
	// 3. 逐项核对原场景的实际承接行，保留一行多案和多行共用同一用例的关系。
	auto CheckMapping = [&](const FString& Row, const FString& Code)
	{
		const FString Step = Code.Left(2);
		const FString Prefix = TEXT("HeroKill.S28C") + Code + TEXT(".");
		const FString LegacyPrefix = TEXT("HeroKill.S28C") + Step + TEXT(".") + Code.Replace(TEXT("."), TEXT("_")) + TEXT(".");
		int32 Matches = 0;
		for (const auto& Name : Matrix)
		{
			if (Name.StartsWith(Prefix) || Name.StartsWith(LegacyPrefix))
			{
				++Matches;
				AddInfo(Row + TEXT(" → ") + Name);
			}
		}
		TestEqual(Row + TEXT(" 对应 ") + Code, Matches, 1);
	};
	FString TraceText;
	const FString Root = FPaths::Combine(FPaths::ProjectDir(), TEXT("PlanDocs/HK-CORE-006"));
	if (!TestTrue(TEXT("读取原场景"), FFileHelper::LoadFileToString(TraceText, *FPaths::Combine(Root, TEXT("TRACE.md"))))) return false;
	TArray<FString> Rows;
	TraceText.ParseIntoArrayLines(Rows);
	TSet<FString> Seen;
	int32 Links = 0;
	for (const auto& Row : Rows)
	{
		if (!Row.StartsWith(TEXT("| 28C-"))) continue;
		const FString Key = Row.Mid(2, 6);
		TestFalse(TEXT("原行唯一"), Seen.Contains(Key));
		Seen.Add(Key);
		TArray<FString> Fields;
		Row.ParseIntoArray(Fields, TEXT("["), false);
		for (int32 i = 1; i < Fields.Num(); ++i)
		{
			CheckMapping(Key, Fields[i].Left(5));
			++Links;
		}
	}
	TestEqual(TEXT("原行数量"), Seen.Num(), 30);
	TestEqual(TEXT("原行承接数"), Links, 40);
	for (int32 i = 1; i <= 30; ++i)
		TestTrue(TEXT("原行覆盖"), Seen.Contains(FString::Printf(TEXT("28C-%02d"), i)));
	if (!TestTrue(TEXT("读取受控分支矩阵"), FFileHelper::LoadFileToString(TraceText, *FPaths::Combine(Root, TEXT("Steps/28C-05.md"))))) return false;
	TraceText.ParseIntoArrayLines(Rows);
	Seen.Reset();
	for (const auto& Row : Rows)
	{
		if (!Row.StartsWith(TEXT("| 05."))) continue;
		const auto Code = Row.Mid(2, 5);
		TestFalse(TEXT("受控分支唯一"), Seen.Contains(Code));
		Seen.Add(Code);
		CheckMapping(Code, Code);
	}
	TestEqual(TEXT("受控分支总数"), Seen.Num(), 28);
	for (const auto& Line : Lines)
	{
		if (!Line.StartsWith(TEXT("| ")) || !Line.Contains(TEXT("`HeroKill."))) continue;
		TArray<FString> Fields;
		Line.ParseIntoArray(Fields, TEXT("`"), false);
		TestTrue(TEXT("原名已发现"), Fields.Num() >= 3 && Names.Contains(Fields[1]));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
