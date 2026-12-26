// 版权与工程归属：HeroKill
// 职责：覆盖 Step M5 第 5 轮整改验收（M5-R1-01/03 与 M2-D04 运行期）：多张监听费用校验与错误重试序号零副作用、非转化响应仍拒数组、S26/S27 双模式配装到新内核四象限运行期联验、S28B 攻心/五谷/舍身混合观察者完整对照、伤后概率挂起期间封锁/卸印/重装新世代/满血失效重验及显式概率收集限次一致性。
// 依赖：HKBattleFlowKernel.h、HeroKillFlowTestHelpers.h、Misc/AutomationTest.h。
// 生命周期边界：Editor 专属 AutomationTest，纯内存无头执行，不修改既有批准测试断言。

#include "CoreMinimal.h"
#include "HeroKillFlowTestHelpers.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM5R5Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	struct FCard
	{
		FString CardId;
		EHeroKillCardSuit Suit = EHeroKillCardSuit::Spade;
		int32 Rank = 5;
	};

	static FHKBattleFlowStartConfig MakeCfg(uint64 Id, int32 Seats, int32 Opening, const TArray<FCard>& Cards, bool bStartPlay = true)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0; Cfg.OpeningCardsPerSeat = Opening;
		Cfg.bStartInPlayPhase = bStartPlay;
		Cfg.Deck.DeckId = TEXT("DECK_M5R5"); Cfg.Deck.Name = TEXT("M5R5"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (const FCard& C : Cards)
		{
			FHeroKillDeckEntry E; E.CardId = C.CardId; E.Suit = C.Suit; FHeroKillCardRank::TryCreatePhysical(C.Rank, E.Rank); E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig S; S.Seat = s;
			S.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			S.bIsHuman = false; S.MaxHp = 4; S.InitialHp = 4;
			Cfg.Seats.Add(S);
		}
		return Cfg;
	}

	static FHKFlowDecisionSubmission Reply(const FHKBattleFlowKernel& K, bool bAccept)
	{
		FHKFlowDecisionSubmission Sub;
		Sub.BattleId = K.GetBattleId(); Sub.RequestSeq = K.GetOpenRequest().RequestSeq;
		Sub.ResponderSeat = K.GetOpenRequest().ResponderSeat; Sub.Kind = K.GetOpenFlowRequestKind(); Sub.bAccept = bAccept;
		return Sub;
	}
}

// 1. M5-R1-01：多张监听费用校验、错误提交不递增事件/批次/提交序号且重试与直接合法提交等价、0 费用拒绝附带牌、非转化响应仍拒数组
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R5MultiCardListenerCostTest, "HeroKill.M5.R5.01_MultiCardListenerCostAndZeroSideEffectRetry", HeroKillM5R5Tests::Flags)
bool FHKM5R5MultiCardListenerCostTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R5Tests;
	FString Err;
	uint64 Ev = 0ULL;

	auto MakeTwoCostCfg = []()
	{
		auto Cfg = MakeCfg(9501, 2, 2, {
			{TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}
		});
		FHKFlowListenerSpec L;
		L.Registration.OwnerSeat = 0; L.Registration.SkillId = TEXT("SK_COST2"); L.Registration.HandlerId = TEXT("H_COST2");
		L.Registration.ListenMoment = EHKAtomicMoment::H07; L.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		L.Registration.EffectTargetRule = EHKEffectTargetRule::Self; L.Registration.bMandatory = false; L.Registration.LimitPerTurn = 1;
		L.Action = EHKFlowListenerAction::DrawCards; L.IntParam = 1; L.bAskConfirm = true; L.bRequireDiscardCost = true;
		Cfg.Listeners.Add(L);

		FHKSealSlotBinding Boost;
		Boost.SlotIndex = 1; Boost.SealId = TEXT("SEAL_COST_PLUS1"); Boost.TargetSkillId = TEXT("SK_COST2");
		Boost.Quadrant = EHKSealQuadrant::QuotaCostCondition; Boost.CostDiscardDelta = 1;
		Cfg.SeatSealLoadouts.Add(0, {Boost});
		return Cfg;
	};

	// 对照组 A：先连续提交多种错误费用（张数不足、重复牌、他人牌），验证序号与状态零变化，再合法重试
	FHKBattleFlowKernel KRetry;
	if (!TestTrue(TEXT("重试局开局"), KRetry.TryStart(MakeTwoCostCfg(), Err))) return false;
	FHKDamageInput D; D.SourceSeat = 1; D.TargetSeat = 0; D.BaseAmount = 1;
	if (!TestTrue(TEXT("受伤触发"), KRetry.TryBeginDamage(D, Ev, Err))) return false;
	if (!TestTrue(TEXT("挂起询问两张费用"), KRetry.HasOpenRequest() && KRetry.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)) return false;

	const TArray<uint64> IdsBeforeBad = KRetry.TestOnly_GetNextIds();
	const int32 BudgetBeforeBad = KRetry.GetBudget().UsedCount;
	const TArray<int32> Hand0 = KRetry.GetZones().GetHandCards(0);
	const TArray<int32> Hand1 = KRetry.GetZones().GetHandCards(1);

	auto BadOne = Reply(KRetry, true); BadOne.ChosenEntityCardId = Hand0[0];
	TestFalse(TEXT("张数不足拒绝"), KRetry.SubmitDecision(BadOne, Err));
	TestEqual(TEXT("张数不足拒绝后序号零递增"), KRetry.TestOnly_GetNextIds(), IdsBeforeBad);

	auto BadDup = Reply(KRetry, true); BadDup.ChosenEntityCardIds = {Hand0[0], Hand0[0]};
	TestFalse(TEXT("重复牌拒绝"), KRetry.SubmitDecision(BadDup, Err));
	TestEqual(TEXT("重复牌拒绝后序号零递增"), KRetry.TestOnly_GetNextIds(), IdsBeforeBad);

	auto BadOwner = Reply(KRetry, true); BadOwner.ChosenEntityCardIds = {Hand0[0], Hand1[0]};
	TestFalse(TEXT("他人手牌拒绝"), KRetry.SubmitDecision(BadOwner, Err));
	TestEqual(TEXT("他人牌拒绝后序号零递增"), KRetry.TestOnly_GetNextIds(), IdsBeforeBad);
	TestEqual(TEXT("拒绝后预算不变"), KRetry.GetBudget().UsedCount, BudgetBeforeBad);
	TestTrue(TEXT("拒绝后保留原请求"), KRetry.HasOpenRequest());

	auto GoodSub = Reply(KRetry, true); GoodSub.ChosenEntityCardIds = Hand0;
	TestTrue(TEXT("合法两张费用重试成功"), KRetry.SubmitDecision(GoodSub, Err));
	TestEqual(TEXT("弃 2 摸 1 后手牌为 1"), KRetry.GetZones().GetHandCards(0).Num(), 1);

	// 对照组 B：直接一次合法提交，验证最终全部内部序号与重试局 100% 等价
	FHKBattleFlowKernel KDirect;
	if (!TestTrue(TEXT("直接局开局"), KDirect.TryStart(MakeTwoCostCfg(), Err))) return false;
	if (!TestTrue(TEXT("直接局受伤"), KDirect.TryBeginDamage(D, Ev, Err))) return false;
	auto DirectSub = Reply(KDirect, true); DirectSub.ChosenEntityCardIds = KDirect.GetZones().GetHandCards(0);
	TestTrue(TEXT("直接提交两张费用成功"), KDirect.SubmitDecision(DirectSub, Err));
	TestEqual(TEXT("重试与直接合法提交内部序号完全等价"), KRetry.TestOnly_GetNextIds(), KDirect.TestOnly_GetNextIds());
	TestEqual(TEXT("重试与直接合法提交手牌数一致"), KRetry.GetZones().GetHandCards(0).Num(), KDirect.GetZones().GetHandCards(0).Num());

	// 0 费用减免对照：CostDiscardDelta=-1 将费用从 1 降为 0，附带牌拒绝、无牌成功
	{
		auto Cfg0 = MakeCfg(9502, 2, 1, {{TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}});
		FHKFlowListenerSpec L;
		L.Registration.OwnerSeat = 0; L.Registration.SkillId = TEXT("SK_FREE"); L.Registration.HandlerId = TEXT("H_FREE");
		L.Registration.ListenMoment = EHKAtomicMoment::H07; L.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		L.Registration.EffectTargetRule = EHKEffectTargetRule::Self; L.Registration.bMandatory = false; L.Registration.LimitPerTurn = 1;
		L.Action = EHKFlowListenerAction::DrawCards; L.IntParam = 1; L.bAskConfirm = true; L.bRequireDiscardCost = true;
		Cfg0.Listeners.Add(L);
		FHKSealSlotBinding FreeSeal;
		FreeSeal.SlotIndex = 1; FreeSeal.SealId = TEXT("SEAL_FREE"); FreeSeal.TargetSkillId = TEXT("SK_FREE");
		FreeSeal.Quadrant = EHKSealQuadrant::QuotaCostCondition; FreeSeal.CostDiscardDelta = -1;
		Cfg0.SeatSealLoadouts.Add(0, {FreeSeal});

		FHKBattleFlowKernel K0;
		if (!TestTrue(TEXT("0 费用开局"), K0.TryStart(Cfg0, Err))) return false;
		if (!TestTrue(TEXT("0 费用受伤"), K0.TryBeginDamage(D, Ev, Err))) return false;
		auto BadExtra = Reply(K0, true); BadExtra.ChosenEntityCardId = K0.GetZones().GetHandCards(0)[0];
		TestFalse(TEXT("0 费用监听拒绝附带费用牌"), K0.SubmitDecision(BadExtra, Err));
		TestTrue(TEXT("0 费用监听无牌确认成功"), K0.SubmitDecision(Reply(K0, true), Err));
		TestEqual(TEXT("0 费用摸 1 后手牌为 2"), K0.GetZones().GetHandCards(0).Num(), 2);
	}
	return true;
}

// 2. M5-R1-01 / M2-D04 运行期：S26/S27 双模式配装联验四象限与孤儿恢复 + S28B 攻心/五谷/舍身混合观察者完整对照（台账 115～130、155）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R5DualModeAndS28BObserversTest, "HeroKill.M5.R5.02_S26S27DualModeLoadoutAndS28BMixedObservers", HeroKillM5R5Tests::Flags)
bool FHKM5R5DualModeAndS28BObserversTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R5Tests;
	FString Err;
	uint64 Ev = 0ULL;

	// 2A. S26/S27 双模式（双人单挑 vs 三人混战）同一主辅印四象限配装到开局运行期联验 + 孤儿诊断与宿主恢复
	auto RunDualModeLoadout = [&](int32 Seats, bool bSwapSupportSlots, int32& OutHandAfterSkill, uint64& OutSkillDraws) -> bool
	{
		TArray<FCard> Deck;
		Deck.Add({TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7});
		for (int32 i = 0; i < 12; ++i) Deck.Add({TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, (i % 10) + 2});
		auto Cfg = MakeCfg(Seats == 2 ? 9510 : 9511, Seats, 1, Deck);

		FHKSealSlotBinding Main;
		Main.SlotIndex = 0; Main.bIsMainSeal = true; Main.SealId = TEXT("MAIN_DUAL"); Main.TargetSkillId = TEXT("SK_DUAL_ACT");
		Main.SealLevel = 2; Main.bGrantsActiveSkill = true; Main.GrantedActiveLimitPerTurn = 1;
		Main.GrantedActiveCostDiscardCount = 0; Main.GrantedActiveDrawCount = 1; Main.bScaleDrawByMainSealLevel = true;

		FHKSealSlotBinding Num;
		Num.SlotIndex = 1; Num.SealId = TEXT("SUP_NUM"); Num.TargetSkillId = TEXT("SK_DUAL_ACT");
		Num.Quadrant = EHKSealQuadrant::NumericParam; Num.StableModifierKey = TEXT("M_NUM"); Num.NumericDelta = 1;

		FHKSealSlotBinding App;
		App.SlotIndex = 2; App.SealId = TEXT("SUP_APP"); App.TargetSkillId = TEXT("SK_DUAL_ACT");
		App.Quadrant = EHKSealQuadrant::AppendedSubEffect; App.StableModifierKey = TEXT("M_APP"); App.AppendedEffectId = TEXT("APPEND_DRAW_1");

		FHKSealSlotBinding Ind;
		Ind.SlotIndex = 3; Ind.SealId = TEXT("SUP_IND_PREC"); Ind.Quadrant = EHKSealQuadrant::IndependentSupportSeal;
		Ind.IndependentHookKind = EHKProbHookKind::Precision; Ind.IndependentUnitKind = EHKProbUnitGranularity::PerTargetItem;
		Ind.IndependentBasePermyriad = 9999;

		Cfg.SeatSealLoadouts.Add(0, {Main, Num, App, Ind});

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("双模式配装开局"), K.TryStart(Cfg, Err))) return false;
		if (bSwapSupportSlots)
		{
			if (!TestTrue(TEXT("等价换槽"), K.TrySwapSeatSupportSlots(0, 1, 2, Err))) return false;
		}
		if (!TestTrue(TEXT("发动主印四象限主动技"), K.TryActivateActiveSkill(0, TEXT("SK_DUAL_ACT"), {}, 0, Err))) return false;
		OutHandAfterSkill = K.GetZones().GetHandCards(0).Num();

		FHKStrikeActionInput S;
		S.AttackerSeat = 0; S.BackingCardIds = {K.GetZones().GetHandCards(0)[0]}; S.TargetSeats = {1};
		if (!TestTrue(TEXT("出杀触发独立辅印精准"), K.TryBeginStrike(S, Ev, Err))) return false;
		OutSkillDraws = K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);

		// 孤儿辅印诊断与宿主恢复对照
		TestTrue(TEXT("卸主印仅留附着辅印产生孤儿诊断"), K.TryBindSeatSealLoadout(0, {Num}, Err));
		TestTrue(TEXT("检测到 InactiveOrphan"), K.GetSealLinkage().GetSeatOrphanDiagnostics(0, K.GetRegistry()).Num() == 1);
		TestTrue(TEXT("重新挂回主印恢复激活"), K.TryBindSeatSealLoadout(0, {Main, Num}, Err));
		TestEqual(TEXT("恢复后孤儿诊断清零"), K.GetSealLinkage().GetSeatOrphanDiagnostics(0, K.GetRegistry()).Num(), 0);
		return true;
	};
	int32 Mode2Hand = 0, Mode3Hand = 0;
	uint64 Mode2Draws = 0ULL, Mode3Draws = 0ULL;
	if (!RunDualModeLoadout(2, false, Mode2Hand, Mode2Draws) || !RunDualModeLoadout(3, true, Mode3Hand, Mode3Draws)) return false;
	TestEqual(TEXT("双模式四象限主动技结果一致（1+2+1+1=5）"), Mode2Hand, 5);
	TestEqual(TEXT("三人模式换槽后手牌一致"), Mode3Hand, Mode2Hand);
	TestEqual(TEXT("双模式独立辅印精准判定一次"), Mode2Draws, uint64(1));
	TestEqual(TEXT("三人模式换槽后技能流一致"), Mode3Draws, Mode2Draws);

	// 2B. S28B 混合观察者对照（台账 155）：攻心（私密脱敏 + 公开装备/判定区）、五谷（公开亮牌池）、舍身（直分私密脱敏且不触空手）
	{
		auto Cfg = MakeCfg(9512, 3, 2, {
			{TEXT("CARD_HARVEST"), EHeroKillCardSuit::Heart, 3},
			{TEXT("CARD_EQUIP_BOW"), EHeroKillCardSuit::Spade, 5},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 6},
			{TEXT("CARD_HARVEST"), EHeroKillCardSuit::Diamond, 7},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 9},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 10},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 11},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 12},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 13}
		});
		FHKSourceRegistrationSpec GX;
		GX.OwnerSeat = 0; GX.SkillId = TEXT("SK_GX"); GX.bAllowZeroBacking = true;
		GX.AllowedAuthPurposes = {EHKSourceAuthPurpose::SpecialGongxin}; GX.bSingleUseOpportunity = true;
		FHKSourceRegistrationSpec SS;
		SS.OwnerSeat = 0; SS.SkillId = TEXT("SK_SS"); SS.bAllowZeroBacking = true; SS.MaxAssignDrawCount = 1;
		SS.AllowedAuthPurposes = {EHKSourceAuthPurpose::SpecialDirectAssign}; SS.bSingleUseOpportunity = true;
		Cfg.AuthSources = {GX, SS};

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("S28B 混合观察者开局"), K.TryStart(Cfg, Err))) return false;
		TestTrue(TEXT("席 1 装实际装备"), K.TestOnly_MoveCardDirect(K.GetZones().GetHandCards(1)[0], FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err));
		TestTrue(TEXT("席 2 置实际判定牌"), K.TestOnly_PlaceDelayedTrickSetup(2, K.GetZones().GetHandCards(2)[0], TEXT("CARD_PRISON"), false, Err));

		// (1) 攻心：目标席 1 为猜测应答席可见身份，旁观席 2 脱敏隐藏，公开装备与判定区全部可见
		FHKSpecialInteractionInput GxIn;
		GxIn.Kind = EHKSpecialInteractionKind::Gongxin; GxIn.ActorSeat = 0; GxIn.TargetSeat = 1; GxIn.SourceKey = GX.SkillId;
		for (const auto& I : K.GetRegistry().GetAllInstances())
		{
			if (I.Spec.SkillId == GX.SkillId) { GxIn.SourceInstanceId = I.SourceInstanceId; GxIn.SourceGeneration = I.SourceGeneration; }
		}
		if (!TestTrue(TEXT("发起攻心"), K.TryBeginSpecialInteraction(GxIn, Ev, Err))) return false;
		const FHKObserverView GxV1 = K.BuildObserverView(1);
		const FHKObserverView GxV2 = K.BuildObserverView(2);
		TestEqual(TEXT("攻心目标应答席可见身份"), GxV1.OpenRequestResponderSeat, 1);
		TestEqual(TEXT("攻心旁观席隐藏身份"), GxV2.OpenRequestResponderSeat, INDEX_NONE);
		TestEqual(TEXT("攻心旁观席隐藏序号"), GxV2.OpenRequestSeq, uint64(0));
		TestEqual(TEXT("攻心揭示前公开牌为空"), GxV2.RevealedGongxinCardId, FHeroKillEntityCard::InvalidEntityCardId);
		TestEqual(TEXT("攻心公开装备数组可见"), GxV2.PublicEquipIdsBySeat[1].Num(), 1);
		TestEqual(TEXT("攻心公开判定数组可见"), GxV2.PublicJudgmentIdsBySeat[2].Num(), 1);
		auto GxReply = Reply(K, true); GxReply.ChosenSuit = EHeroKillCardSuit::Heart;
		if (!TestTrue(TEXT("完成攻心"), K.SubmitDecision(GxReply, Err))) return false;
		TestTrue(TEXT("攻心揭示后全席可见牌"), K.BuildObserverView(2).RevealedGongxinCardId != FHeroKillEntityCard::InvalidEntityCardId);

		// (2) 舍身直接分配：应答席可见、旁观席脱敏隐藏、直入目标手牌不新增发动者 M07
		const int32 Hand2Before = K.GetZones().GetHandCards(2).Num();
		const int32 M07BeforeSheshen = K.CountFactsByMoment(EHKAtomicMoment::M07);
		FHKSpecialInteractionInput SsIn;
		SsIn.Kind = EHKSpecialInteractionKind::DirectAssignDraw; SsIn.ActorSeat = 0; SsIn.DrawCount = 1; SsIn.SourceKey = SS.SkillId;
		for (const auto& I : K.GetRegistry().GetAllInstances())
		{
			if (I.Spec.SkillId == SS.SkillId) { SsIn.SourceInstanceId = I.SourceInstanceId; SsIn.SourceGeneration = I.SourceGeneration; }
		}
		if (!TestTrue(TEXT("发起舍身直分"), K.TryBeginSpecialInteraction(SsIn, Ev, Err))) return false;
		TestTrue(TEXT("舍身挂起 DirectAssignSelect"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DirectAssignSelect);
		TestEqual(TEXT("舍身旁观席脱敏隐藏"), K.BuildObserverView(1).OpenRequestResponderSeat, INDEX_NONE);
		auto SsReply = Reply(K, true); SsReply.ChosenTargetSeats = {2};
		TestTrue(TEXT("提交舍身目标"), K.SubmitDecision(SsReply, Err));
		TestEqual(TEXT("舍身直入目标席 2 手牌"), K.GetZones().GetHandCards(2).Num(), Hand2Before + 1);
		TestEqual(TEXT("舍身不触发发动者空手 M07"), K.CountFactsByMoment(EHKAtomicMoment::M07), M07BeforeSheshen);

		// (3) 五谷丰登：公开亮牌池，旁观席可见公开请求身份与亮牌池投影
		FHKTrickActionInput Harv;
		Harv.ActorSeat = 0; Harv.Kind = EHKTrickKind::Harvest; Harv.EffectiveCardId = TEXT("CARD_HARVEST");
		Harv.BackingCardIds = {K.GetZones().GetHandCards(0)[0]};
		if (!TestTrue(TEXT("发起五谷丰登"), K.TryBeginTrick(Harv, Ev, Err))) return false;
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		TestTrue(TEXT("五谷公开牌池非空"), K.GetActiveHarvestPool().Num() > 0);
		TestEqual(TEXT("五谷公开选牌旁观席可见应答席"), K.BuildObserverView(2).OpenRequestResponderSeat, K.GetOpenRequest().ResponderSeat);
		TestEqual(TEXT("五谷公开牌池逐席投影一致"), K.BuildObserverView(2).PublicHarvestPoolCardIds, K.GetActiveHarvestPool());
	}
	return true;
}

// 3. M5-R1-03：伤后概率挂起期间封锁/卸印/重装新世代/满血失效均正确重验，且显式概率收集与登记限次一致
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R5ProbResumeRevalidateAndQuotaTest, "HeroKill.M5.R5.03_ProbResumeSourceRevalidationAndQuotaSync", HeroKillM5R5Tests::Flags)
bool FHKM5R5ProbResumeRevalidateAndQuotaTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R5Tests;
	FString Err;
	uint64 Ev = 0ULL;

	// 3A. 挂起期间分别对吸血来源执行：(1)多令牌封锁、(2)卸除独立辅印、(3)重装新世代、(4)满血目标失效
	enum class ESuspendAction : uint8 { LockToken, UnequipSeal, RebindNewGen, HealToFull };
	auto RunSuspendCase = [&](ESuspendAction Act, int32& OutHpAfter, int32& OutApplied, int32& OutTargetLost) -> bool
	{
		auto Cfg = MakeCfg(9520 + static_cast<uint64>(Act), 2, 1, {
			{TEXT("CARD_STRIKE")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}
		});
		Cfg.Seats[0].InitialHp = 3;
		const bool bUseSealLeech = (Act == ESuspendAction::UnequipSeal || Act == ESuspendAction::RebindNewGen);

		FHKProbSourceSpec Greed;
		Greed.OwnerSeat = 0; Greed.SkillId = TEXT("SK_GREED"); Greed.HookKind = EHKProbHookKind::StrikeGreed;
		Greed.UnitKind = EHKProbUnitGranularity::PerTargetItem; Greed.BasePermyriad = 9999;
		Cfg.ProbSources.Add(Greed);

		FHKSealSlotBinding SupLeech;
		SupLeech.SlotIndex = 1; SupLeech.SealId = TEXT("SK_LEECH"); SupLeech.Quadrant = EHKSealQuadrant::IndependentSupportSeal;
		SupLeech.IndependentHookKind = EHKProbHookKind::Leech; SupLeech.IndependentUnitKind = EHKProbUnitGranularity::PerTargetItem;
		SupLeech.IndependentBasePermyriad = 9999;
		if (bUseSealLeech)
		{
			Cfg.SeatSealLoadouts.Add(0, {SupLeech});
		}
		else
		{
			FHKProbSourceSpec Leech = Greed;
			Leech.SkillId = TEXT("SK_LEECH"); Leech.HookKind = EHKProbHookKind::Leech;
			Cfg.ProbSources.Add(Leech);
		}

		FHKFlowListenerSpec Hold;
		Hold.Registration.OwnerSeat = 0; Hold.Registration.SkillId = TEXT("SK_WAIT"); Hold.Registration.HandlerId = TEXT("H_WAIT");
		Hold.Registration.ListenMoment = EHKAtomicMoment::M06; Hold.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Hold.Registration.EffectTargetRule = EHKEffectTargetRule::Self; Hold.Registration.bMandatory = false;
		Hold.Action = EHKFlowListenerAction::SuspendConfirmOnly; Hold.bAskConfirm = true;
		Cfg.Listeners.Add(Hold);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("重验开局"), K.TryStart(Cfg, Err))) return false;
		uint64 LeechId = 0ULL;
		for (const auto& I : K.GetRegistry().GetAllInstances())
		{
			if (I.Spec.SkillId == TEXT("SK_LEECH")) LeechId = I.SourceInstanceId;
		}
		const uint64 AiBefore = K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);

		FHKStrikeActionInput S;
		S.AttackerSeat = 0; S.BackingCardIds = {K.GetZones().GetHandCards(0)[0]}; S.TargetSeats = {1};
		if (!TestTrue(TEXT("出杀"), K.TryBeginStrike(S, Ev, Err))) return false;
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
		{
			if (!TestTrue(TEXT("支付窗放行"), K.SubmitDecision(Reply(K, false), Err))) return false;
		}
		if (!TestTrue(TEXT("目标不闪"), K.SubmitDecision(Reply(K, false), Err))) return false;
		if (!TestTrue(TEXT("贪摸牌后挂起"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)) return false;

		if (Act == ESuspendAction::LockToken)
		{
			TestTrue(TEXT("挂起封锁吸血"), K.TryDisableSourceByToken(LeechId, TEXT("LOCK"), Err));
		}
		else if (Act == ESuspendAction::UnequipSeal)
		{
			TestTrue(TEXT("挂起卸除独立吸血辅印"), K.TryBindSeatSealLoadout(0, {}, Err));
		}
		else if (Act == ESuspendAction::RebindNewGen)
		{
			SupLeech.SlotIndex = 2;
			TestTrue(TEXT("挂起重装新世代独立吸血辅印"), K.TryBindSeatSealLoadout(0, {SupLeech}, Err));
		}
		else if (Act == ESuspendAction::HealToFull)
		{
			TestTrue(TEXT("挂起期间补满血"), K.TestOnly_SetSeatHp(0, 4, Err));
		}

		while (K.HasOpenRequest())
		{
			if (!TestTrue(TEXT("放行恢复"), K.SubmitDecision(Reply(K, false), Err))) return false;
		}
		TestEqual(TEXT("AI 流零污染"), K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::AI), AiBefore);
		OutHpAfter = K.FindPlayer(0)->CurrentHp;
		const auto* C = K.GetProbabilityRuntime().GetFunnel().Find(FHeroKillFunnelKey{TEXT("SK_LEECH"), 1, TEXT("PerTargetItem"), 9999});
		OutApplied = C ? C->EffectsApplied : 0;
		OutTargetLost = C ? C->TargetLost : 0;
		return true;
	};

	for (ESuspendAction Act : {ESuspendAction::LockToken, ESuspendAction::UnequipSeal, ESuspendAction::RebindNewGen, ESuspendAction::HealToFull})
	{
		int32 Hp = 0, App = 0, Lost = 0;
		if (!RunSuspendCase(Act, Hp, App, Lost)) return false;
		const int32 ExpectedHp = (Act == ESuspendAction::HealToFull) ? 4 : 3;
		TestEqual(TEXT("挂起失效后吸血不回血"), Hp, ExpectedHp);
		TestEqual(TEXT("挂起失效后不记生效"), App, 0);
		TestEqual(TEXT("挂起失效记为目标或来源失效一次"), Lost, 1);
	}

	// 3B. 显式概率来源登记与实际收集限次一致性：配限次 1 的绑定实例在额度耗尽后不再被收集掷骰
	{
		auto Cfg = MakeCfg(9529, 2, 2, {
			{TEXT("CARD_STRIKE")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_STRIKE")}, {TEXT("CARD_OTHER")}
		});
		FHKSourceRegistrationSpec Auth;
		Auth.OwnerSeat = 0; Auth.SkillId = TEXT("SK_LIM_PREC"); Auth.HandlerId = TEXT("H_LIM");
		Auth.Channel = EHKSourceChannel::ProbModifier; Auth.LimitPerTurn = 1;
		Cfg.AuthSources.Add(Auth);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("限次一致开局"), K.TryStart(Cfg, Err))) return false;
		uint64 SrcId = 0ULL; uint32 SrcGen = 0U;
		for (const auto& I : K.GetRegistry().GetAllInstances())
		{
			if (I.Spec.SkillId == Auth.SkillId) { SrcId = I.SourceInstanceId; SrcGen = I.SourceGeneration; }
		}
		FHKProbSourceSpec P;
		P.OwnerSeat = 0; P.SkillId = Auth.SkillId; P.HookKind = EHKProbHookKind::Precision;
		P.UnitKind = EHKProbUnitGranularity::PerTargetItem; P.BasePermyriad = 9999;
		P.SourceInstanceId = SrcId; P.SourceGeneration = SrcGen;
		uint64 OutId = 0ULL; uint32 OutGen = 0U;
		if (!TestTrue(TEXT("有额度时显式概率登记成功"), K.TryRegisterCombatProbSource(P, OutId, OutGen, Err))) return false;

		// 耗尽该来源实例的本回合限次后，实际收集跳过不再掷骰
		FString ConsumeErr;
		TestTrue(TEXT("消耗该来源本回合唯一额度"), const_cast<FHKSourceRegistry&>(K.GetRegistry()).TryConsumeQuota(SrcId, ConsumeErr));
		FHKStrikeActionInput S;
		S.AttackerSeat = 0; S.BackingCardIds = {K.GetZones().GetHandCards(0)[0]}; S.TargetSeats = {1};
		if (!TestTrue(TEXT("额度耗尽后出杀"), K.TryBeginStrike(S, Ev, Err))) return false;
		TestEqual(TEXT("额度耗尽后收集跳过零耗技能流"), K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), uint64(0));
	}
	return true;
}

#endif
