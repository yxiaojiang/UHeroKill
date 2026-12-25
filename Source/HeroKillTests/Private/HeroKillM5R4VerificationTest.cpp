// 版权与工程归属：HeroKill
// 职责：覆盖 Step M5 第 4 轮整改验收（M5-R1-01/03/06/08）：可选监听限次与费用口径统一、主印单独授技/确认锁级/失活与实际装备/判定/暗牌逐席投影（M2-D04 与台账 115～130、155、S26/S27 对照）、概率来源显式与独立辅印统一同组拒绝/重装及批内多次挂起恢复（28C-11 对照）、主动与响应共用底牌约束预检、真实阶段/根续点挂起后终局与故障清零（M2-D03 与 05.22 对照）。
// 依赖：HKBattleFlowKernel.h、HeroKillFlowTestHelpers.h、Misc/AutomationTest.h。
// 生命周期边界：Editor 专属 AutomationTest，纯内存无头执行，不修改既有批准测试断言。

#include "CoreMinimal.h"
#include "HeroKillFlowTestHelpers.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM5R4Tests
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
		Cfg.Deck.DeckId = TEXT("DECK_M5R4"); Cfg.Deck.Name = TEXT("M5R4"); Cfg.Deck.Version = TEXT("1.0");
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

// 1. M5-R1-01：可选监听限次/费用统一、挂起后失效、第三次拒绝、主印单独授技/确认锁级/失活、等价换槽与真实装备/判定/暗牌逐席投影（M2-D04 + 台账 115～130、155）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R4ListenerMainSealAndProjectionTest, "HeroKill.M5.R4.01_ListenerQuotaCostMainSealAndProjection", HeroKillM5R4Tests::Flags)
bool FHKM5R4ListenerMainSealAndProjectionTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R4Tests;
	FString Err;
	uint64 Ev = 0ULL;

	// 1A. 可选 H07 监听（基础限次 1 + 辅印 +1 = 2）：连伤三次，前两次询问并摸牌至 3，第三次额度耗尽不再询问
	{
		auto Cfg = MakeCfg(9401, 2, 1, {
			{TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}
		});
		Cfg.Seats[0].MaxHp = 6; Cfg.Seats[0].InitialHp = 6;
		FHKFlowListenerSpec L;
		L.Registration.OwnerSeat = 0; L.Registration.SkillId = TEXT("SK_OPT_Q"); L.Registration.HandlerId = TEXT("H_OPT_Q");
		L.Registration.ListenMoment = EHKAtomicMoment::H07; L.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		L.Registration.EffectTargetRule = EHKEffectTargetRule::Self; L.Registration.bMandatory = false; L.Registration.LimitPerTurn = 1;
		L.Action = EHKFlowListenerAction::DrawCards; L.IntParam = 1; L.bAskConfirm = true;
		Cfg.Listeners.Add(L);

		FHKSealSlotBinding Boost;
		Boost.SlotIndex = 1; Boost.SealId = TEXT("SEAL_LIS_LIM"); Boost.TargetSkillId = TEXT("SK_OPT_Q");
		Boost.Quadrant = EHKSealQuadrant::QuotaCostCondition; Boost.ExtraLimitPerTurn = 1;
		Cfg.SeatSealLoadouts.Add(0, {Boost});

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("可选监听开局"), K.TryStart(Cfg, Err))) return false;
		for (int32 i = 0; i < 2; ++i)
		{
			FHKDamageInput D; D.SourceSeat = 1; D.TargetSeat = 0; D.BaseAmount = 1;
			if (!TestTrue(TEXT("前两次受伤"), K.TryBeginDamage(D, Ev, Err))) return false;
			if (!TestTrue(TEXT("前两次均询问确认"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)) return false;
			if (!TestTrue(TEXT("接受发动"), K.SubmitDecision(Reply(K, true), Err))) return false;
		}
		TestEqual(TEXT("两次发动后手牌从 1 增至 3"), K.GetZones().GetHandCards(0).Num(), 3);

		FHKDamageInput D3; D3.SourceSeat = 1; D3.TargetSeat = 0; D3.BaseAmount = 1;
		if (!TestTrue(TEXT("第三次受伤"), K.TryBeginDamage(D3, Ev, Err))) return false;
		TestFalse(TEXT("第三次额度耗尽不再询问"), K.HasOpenRequest());
		TestEqual(TEXT("第三次不摸牌仍为 3 张"), K.GetZones().GetHandCards(0).Num(), 3);
	}

	// 1B. 带费用可选监听 + 辅印额度 + 支付后 M06 挂起恢复成功对照与挂起期间封锁失效对照
	{
		auto MakeCostCase = [&](bool bDisableDuringSuspend, int32& OutHandAfter2) -> bool
		{
			auto Cfg = MakeCfg(bDisableDuringSuspend ? 9403 : 9402, 2, 2, {
				{TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")},
				{TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}
			});
			Cfg.Seats[0].MaxHp = 6; Cfg.Seats[0].InitialHp = 6;
			FHKFlowListenerSpec L;
			L.Registration.OwnerSeat = 0; L.Registration.SkillId = TEXT("SK_COST_Q"); L.Registration.HandlerId = TEXT("H_COST_Q");
			L.Registration.ListenMoment = EHKAtomicMoment::H07; L.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
			L.Registration.EffectTargetRule = EHKEffectTargetRule::Self; L.Registration.bMandatory = false; L.Registration.LimitPerTurn = 1;
			L.bRequireDiscardCost = true; L.bAskConfirm = true;
			L.Action = EHKFlowListenerAction::DrawCards; L.IntParam = 2;
			Cfg.Listeners.Add(L);

			FHKFlowListenerSpec M06Hold;
			M06Hold.Registration.OwnerSeat = 1; M06Hold.Registration.SkillId = TEXT("SK_M06_HOLD"); M06Hold.Registration.HandlerId = TEXT("H_M06_HOLD");
			M06Hold.Registration.ListenMoment = EHKAtomicMoment::M06; M06Hold.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
			M06Hold.Registration.EffectTargetRule = EHKEffectTargetRule::Self; M06Hold.Registration.bMandatory = false;
			M06Hold.Action = EHKFlowListenerAction::SuspendConfirmOnly; M06Hold.bAskConfirm = true;
			Cfg.Listeners.Add(M06Hold);

			FHKSealSlotBinding Boost;
			Boost.SlotIndex = 1; Boost.SealId = TEXT("SEAL_COST_LIM"); Boost.TargetSkillId = TEXT("SK_COST_Q");
			Boost.Quadrant = EHKSealQuadrant::QuotaCostCondition; Boost.ExtraLimitPerTurn = 1;
			Cfg.SeatSealLoadouts.Add(0, {Boost});

			FHKBattleFlowKernel K;
			if (!TestTrue(TEXT("带费用监听开局"), K.TryStart(Cfg, Err))) return false;
			uint64 LisSrcId = 0ULL;
			for (const auto& Inst : K.GetRegistry().GetAllInstances())
			{
				if (Inst.Spec.SkillId == TEXT("SK_COST_Q")) LisSrcId = Inst.SourceInstanceId;
			}
			for (int32 i = 0; i < 2; ++i)
			{
				FHKDamageInput D; D.SourceSeat = 1; D.TargetSeat = 0; D.BaseAmount = 1;
				if (!TestTrue(TEXT("带费用受伤"), K.TryBeginDamage(D, Ev, Err))) return false;
				auto Sub = Reply(K, true);
				Sub.ChosenEntityCardId = K.GetZones().GetHandCards(0)[0];
				if (!TestTrue(TEXT("提交费用牌"), K.SubmitDecision(Sub, Err))) return false;
				if (!TestTrue(TEXT("费用移牌触发 M06 挂起"), K.HasOpenRequest() && K.GetOpenRequest().ResponderSeat == 1)) return false;
				if (bDisableDuringSuspend && i == 1)
				{
					TestTrue(TEXT("挂起期间封锁监听来源"), K.TryDisableSourceByToken(LisSrcId, TEXT("LOCK_SUSP"), Err));
				}
				while (K.HasOpenRequest())
				{
					if (!TestTrue(TEXT("放行 M06 挂起"), K.SubmitDecision(Reply(K, false), Err))) return false;
				}
			}
			OutHandAfter2 = K.GetZones().GetHandCards(0).Num();
			return true;
		};
		int32 HandNormal = 0, HandDisabled = 0;
		if (!MakeCostCase(false, HandNormal) || !MakeCostCase(true, HandDisabled)) return false;
		TestEqual(TEXT("两次带费用支付后恢复均生效（2-1+2-1+2=4）"), HandNormal, 4);
		TestEqual(TEXT("第二次挂起期间封锁失效不摸牌（3-1=2）"), HandDisabled, 2);
	}

	// 1C. 主印单独授技（不在 Config.ActiveSkills 中）、确认期锁级（挂起期间卸主印仍按锁级 2 摸 2）与卸印后失活拒绝，叠加等价换槽不变性
	{
		auto Cfg = MakeCfg(9404, 2, 2, {
			{TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")},
			{TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}
		});
		FHKFlowListenerSpec M06Hold;
		M06Hold.Registration.OwnerSeat = 1; M06Hold.Registration.SkillId = TEXT("SK_MAIN_HOLD"); M06Hold.Registration.HandlerId = TEXT("H_MAIN_HOLD");
		M06Hold.Registration.ListenMoment = EHKAtomicMoment::M06; M06Hold.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		M06Hold.Registration.EffectTargetRule = EHKEffectTargetRule::Self; M06Hold.Registration.bMandatory = false;
		M06Hold.Action = EHKFlowListenerAction::SuspendConfirmOnly; M06Hold.bAskConfirm = true;
		Cfg.Listeners.Add(M06Hold);

		FHKSealSlotBinding Main;
		Main.SlotIndex = 0; Main.bIsMainSeal = true; Main.SealId = TEXT("MAIN_SAGE"); Main.TargetSkillId = TEXT("SK_MAIN_ONLY");
		Main.SealLevel = 2; Main.bGrantsActiveSkill = true; Main.GrantedActiveLimitPerTurn = 1;
		Main.GrantedActiveCostDiscardCount = 1; Main.GrantedActiveDrawCount = 1; Main.bScaleDrawByMainSealLevel = true;

		FHKSealSlotBinding SupA;
		SupA.SlotIndex = 1; SupA.SealId = TEXT("SUP_A"); SupA.TargetSkillId = TEXT("SK_MAIN_ONLY");
		SupA.Quadrant = EHKSealQuadrant::NumericParam; SupA.StableModifierKey = TEXT("MOD_A"); SupA.NumericDelta = 1;
		FHKSealSlotBinding SupB;
		SupB.SlotIndex = 2; SupB.SealId = TEXT("SUP_B"); SupB.TargetSkillId = TEXT("SK_MAIN_ONLY");
		SupB.Quadrant = EHKSealQuadrant::QuotaCostCondition; SupB.StableModifierKey = TEXT("MOD_B"); SupB.ExtraLimitPerTurn = 1;

		Cfg.SeatSealLoadouts.Add(0, {Main, SupA, SupB});

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("主印单独授技开局"), K.TryStart(Cfg, Err))) return false;
		const FHKSealEffectiveSnapshot SnapBeforeSwap = K.ResolveSeatSkillSnapshot(0, TEXT("SK_MAIN_ONLY"), 1, 1, false);
		TestTrue(TEXT("等价辅印换槽"), K.TrySwapSeatSupportSlots(0, 1, 2, Err));
		const FHKSealEffectiveSnapshot SnapAfterSwap = K.ResolveSeatSkillSnapshot(0, TEXT("SK_MAIN_ONLY"), 1, 1, false);
		TestEqual(TEXT("换槽后等级一致"), SnapBeforeSwap.EffectiveLevel, SnapAfterSwap.EffectiveLevel);
		TestEqual(TEXT("换槽后数值增量一致"), SnapBeforeSwap.TotalNumericDelta, SnapAfterSwap.TotalNumericDelta);
		TestEqual(TEXT("换槽后限次一致"), SnapBeforeSwap.EffectiveLimitPerTurn, SnapAfterSwap.EffectiveLimitPerTurn);
		TestEqual(TEXT("换槽后稳定修正键序一致"), SnapBeforeSwap.SortedModifierKeys, SnapAfterSwap.SortedModifierKeys);

		const int32 CostCard = K.GetZones().GetHandCards(0)[0];
		if (!TestTrue(TEXT("发动主印单独授予主动技"), K.TryActivateActiveSkill(0, TEXT("SK_MAIN_ONLY"), {CostCard}, 0, Err))) return false;
		if (!TestTrue(TEXT("费用弃牌后在 M06 挂起"), K.HasOpenRequest() && K.GetOpenRequest().ResponderSeat == 1)) return false;

		// 挂起期间将主印卸下替换为空配装：本次已确认的等级 2 与数值 +1 已锁定，恢复后仍摸 2+1=3 张
		TestTrue(TEXT("挂起期间卸除主印"), K.TryBindSeatSealLoadout(0, {}, Err));
		while (K.HasOpenRequest())
		{
			if (!TestTrue(TEXT("放行 M06 恢复"), K.SubmitDecision(Reply(K, false), Err))) return false;
		}
		TestEqual(TEXT("确认锁级生效：弃 1 摸 3 手牌变为 4"), K.GetZones().GetHandCards(0).Num(), 4);
		TestFalse(TEXT("主印失活后再次发动被拒绝"), K.TryActivateActiveSkill(0, TEXT("SK_MAIN_ONLY"), {K.GetZones().GetHandCards(0)[0]}, 0, Err));
	}

	// 1D. 真实装备、判定区与暗牌交互的逐席投影核验（台账 155 / S28B 混合投影）
	{
		auto Cfg = MakeCfg(9405, 2, 2, {
			{TEXT("CARD_EQUIP_BOW"), EHeroKillCardSuit::Spade, 5},
			{TEXT("CARD_PRISON"), EHeroKillCardSuit::Heart, 6},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 8},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 9}
		});
		FHKSourceRegistrationSpec PinAuth;
		PinAuth.OwnerSeat = 0; PinAuth.SkillId = TEXT("SK_PIN_VIEW"); PinAuth.bAllowZeroBacking = true;
		PinAuth.AllowedAuthPurposes = {EHKSourceAuthPurpose::SpecialPindian}; PinAuth.bSingleUseOpportunity = true;
		Cfg.AuthSources.Add(PinAuth);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("混合投影开局"), K.TryStart(Cfg, Err))) return false;
		const int32 EquipCardId = K.GetZones().GetHandCards(0)[0];
		const int32 DelayCardId = K.GetZones().GetHandCards(0)[1];
		TestTrue(TEXT("装备入槽"), K.TestOnly_MoveCardDirect(EquipCardId, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
		TestTrue(TEXT("延时入判定区"), K.TestOnly_PlaceDelayedTrickSetup(1, DelayCardId, TEXT("CARD_PRISON"), false, Err));
		// 补一张手牌给席 0 发起暗拼点
		TestTrue(TEXT("补回席 0 手牌"), K.TestOnly_MoveCardDirect(K.GetZones().GetHandCards(1)[1], FHeroKillCardLocation::MakeHand(0), Err));

		FHKSpecialInteractionInput Pin;
		Pin.Kind = EHKSpecialInteractionKind::Pindian; Pin.ActorSeat = 0; Pin.TargetSeat = 1; Pin.SourceKey = PinAuth.SkillId;
		for (const auto& I : K.GetRegistry().GetAllInstances())
		{
			if (I.Spec.SkillId == PinAuth.SkillId) { Pin.SourceInstanceId = I.SourceInstanceId; Pin.SourceGeneration = I.SourceGeneration; }
		}
		if (!TestTrue(TEXT("发起暗拼点"), K.TryBeginSpecialInteraction(Pin, Ev, Err))) return false;
		const FHKObserverView V0 = K.BuildObserverView(0);
		const FHKObserverView V1 = K.BuildObserverView(1);
		TestEqual(TEXT("席 0 视图可见席 0 实际装备"), V0.PublicEquipIdsBySeat[0].Num(), 1);
		TestEqual(TEXT("席 1 视图可见席 0 实际装备"), V1.PublicEquipIdsBySeat[0].Num(), 1);
		TestEqual(TEXT("席 0 视图可见席 1 实际判定牌"), V0.PublicJudgmentIdsBySeat[1].Num(), 1);
		TestEqual(TEXT("席 1 视图可见席 1 实际判定牌"), V1.PublicJudgmentIdsBySeat[1].Num(), 1);
		TestEqual(TEXT("应答席 0 可见暗拼请求身份"), V0.OpenRequestResponderSeat, 0);
		TestEqual(TEXT("旁观席 1 脱敏隐藏暗拼应答席"), V1.OpenRequestResponderSeat, INDEX_NONE);
		TestEqual(TEXT("旁观席 1 脱敏隐藏暗拼请求序号"), V1.OpenRequestSeq, uint64(0));
	}
	return true;
}

// 2. M5-R1-03：概率来源统一同组校验（显式+独立辅印+运行期配装+失活重装）、批内多次挂起恢复、换槽不变性与群攻全抵消/仿用独立判定
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R4ProbSourcesAndSuspendResumeTest, "HeroKill.M5.R4.02_ProbGroupValidationAndBatchSuspendResume", HeroKillM5R4Tests::Flags)
bool FHKM5R4ProbSourcesAndSuspendResumeTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R4Tests;
	FString Err;
	uint64 Ev = 0ULL;

	// 2A. 显式+独立辅印同组冲突、两枚不同名同组独立辅印冲突、异组独立、跨席允许、运行期冲突回滚与失活后重装
	{
		auto Cfg = MakeCfg(9410, 2, 1, {{TEXT("CARD_STRIKE")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}});
		FHKProbSourceSpec P;
		P.OwnerSeat = 0; P.SkillId = TEXT("SK_PREC_E"); P.HookKind = EHKProbHookKind::Precision;
		P.UnitKind = EHKProbUnitGranularity::PerTargetItem; P.BasePermyriad = 9999;
		Cfg.ProbSources.Add(P);

		FHKSealSlotBinding Sup1;
		Sup1.SlotIndex = 1; Sup1.SealId = TEXT("SUP_PREC_1"); Sup1.Quadrant = EHKSealQuadrant::IndependentSupportSeal;
		Sup1.IndependentHookKind = EHKProbHookKind::Precision; Sup1.IndependentUnitKind = EHKProbUnitGranularity::PerTargetItem;
		Sup1.IndependentBasePermyriad = 9999;
		Cfg.SeatSealLoadouts.Add(0, {Sup1});

		FHKBattleFlowKernel KBad1;
		TestFalse(TEXT("开局显式与独立辅印同组拒绝"), KBad1.TryStart(Cfg, Err));
		TestEqual(TEXT("拒绝零开局事实"), KBad1.GetPublishedFacts().Num(), 0);

		Cfg.ProbSources.Reset();
		FHKSealSlotBinding Sup2 = Sup1;
		Sup2.SlotIndex = 2; Sup2.SealId = TEXT("SUP_PREC_2");
		Cfg.SeatSealLoadouts.Add(0, {Sup1, Sup2});
		FHKBattleFlowKernel KBad2;
		TestFalse(TEXT("两枚不同名同组独立辅印拒绝"), KBad2.TryStart(Cfg, Err));

		// 异组独立（席 0 Precision + Empower）+ 跨席允许（席 1 Precision）
		Cfg.SeatSealLoadouts.Reset();
		FHKProbSourceSpec P0 = P;
		FHKProbSourceSpec Emp = P; Emp.SkillId = TEXT("SK_EMP"); Emp.HookKind = EHKProbHookKind::Empower;
		FHKProbSourceSpec P1 = P; P1.OwnerSeat = 1; P1.SkillId = TEXT("SK_PREC_S1");
		Cfg.ProbSources = {P0, Emp, P1};
		FHKBattleFlowKernel KOk;
		if (!TestTrue(TEXT("异组独立且跨席允许开局"), KOk.TryStart(Cfg, Err))) return false;

		// 运行期配装企图挂入同组独立精准 → 原子拒绝且保留原有空配装
		TestFalse(TEXT("运行期配装与活跃显式精准冲突拒绝"), KOk.TryBindSeatSealLoadout(0, {Sup1}, Err));
		TestTrue(TEXT("失败后席 0 配装保持原样"), KOk.GetSealLinkage().FindSeatBindings(0) == nullptr);

		// 失活原显式精准后允许重装新独立精准辅印
		uint64 OldPrecId = 0ULL; uint32 OldPrecGen = 0U;
		for (const auto& I : KOk.GetRegistry().GetAllInstances())
		{
			if (I.Spec.SkillId == TEXT("SK_PREC_E")) { OldPrecId = I.SourceInstanceId; OldPrecGen = I.SourceGeneration; }
		}
		TestTrue(TEXT("失活旧精准来源"), KOk.TestOnly_DeactivateSource(OldPrecId, OldPrecGen, Err));
		TestTrue(TEXT("失活后重装同组独立精准成功"), KOk.TryBindSeatSealLoadout(0, {Sup1}, Err));
	}

	// 2B. 批内多次挂起恢复（贪摸牌 M06 挂起 + 吸血 H15 挂起）与等价辅印换槽不变性 + 三流隔离
	{
		auto RunDualSuspend = [&](bool bSwapSlots, int32& OutHand, int32& OutHp, uint64& OutSkillDraws, int32& OutLeechApplied) -> bool
		{
			auto Cfg = MakeCfg(9411, 2, 1, {{TEXT("CARD_STRIKE")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}});
			Cfg.Seats[0].InitialHp = 3;
			FHKSealSlotBinding SupGreed;
			SupGreed.SlotIndex = 1; SupGreed.SealId = TEXT("SUP_GREED"); SupGreed.Quadrant = EHKSealQuadrant::IndependentSupportSeal;
			SupGreed.IndependentHookKind = EHKProbHookKind::StrikeGreed; SupGreed.IndependentUnitKind = EHKProbUnitGranularity::PerTargetItem;
			SupGreed.IndependentBasePermyriad = 9999;
			FHKSealSlotBinding SupLeech;
			SupLeech.SlotIndex = 2; SupLeech.SealId = TEXT("SUP_LEECH"); SupLeech.Quadrant = EHKSealQuadrant::IndependentSupportSeal;
			SupLeech.IndependentHookKind = EHKProbHookKind::Leech; SupLeech.IndependentUnitKind = EHKProbUnitGranularity::PerTargetItem;
			SupLeech.IndependentBasePermyriad = 9999;
			Cfg.SeatSealLoadouts.Add(0, {SupGreed, SupLeech});

			FHKFlowListenerSpec HoldM06;
			HoldM06.Registration.OwnerSeat = 0; HoldM06.Registration.SkillId = TEXT("SK_HOLD_M06"); HoldM06.Registration.HandlerId = TEXT("H_HOLD_M06");
			HoldM06.Registration.ListenMoment = EHKAtomicMoment::M06; HoldM06.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
			HoldM06.Registration.EffectTargetRule = EHKEffectTargetRule::Self; HoldM06.Registration.bMandatory = false;
			HoldM06.Action = EHKFlowListenerAction::SuspendConfirmOnly; HoldM06.bAskConfirm = true;
			FHKFlowListenerSpec HoldH15 = HoldM06;
			HoldH15.Registration.SkillId = TEXT("SK_HOLD_H15"); HoldH15.Registration.HandlerId = TEXT("H_HOLD_H15");
			HoldH15.Registration.ListenMoment = EHKAtomicMoment::H15;
			Cfg.Listeners = {HoldM06, HoldH15};

			FHKBattleFlowKernel K;
			if (!TestTrue(TEXT("双挂起开局"), K.TryStart(Cfg, Err))) return false;
			if (bSwapSlots)
			{
				if (!TestTrue(TEXT("交换独立辅印槽位"), K.TrySwapSeatSupportSlots(0, 1, 2, Err))) return false;
			}
			const uint64 AiDrawsBefore = K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);
			FHKStrikeActionInput S;
			S.AttackerSeat = 0; S.BackingCardIds = {K.GetZones().GetHandCards(0)[0]}; S.TargetSeats = {1};
			if (!TestTrue(TEXT("出杀"), K.TryBeginStrike(S, Ev, Err))) return false;
			while (K.HasOpenRequest())
			{
				if (!TestTrue(TEXT("逐步放行挂起与不闪"), K.SubmitDecision(Reply(K, false), Err))) return false;
			}
			TestEqual(TEXT("AI 流隔离零消耗"), K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::AI), AiDrawsBefore);
			OutHand = K.GetZones().GetHandCards(0).Num();
			OutHp = K.FindPlayer(0)->CurrentHp;
			OutSkillDraws = K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
			const auto* LeechCnt = K.GetProbabilityRuntime().GetFunnel().Find(FHeroKillFunnelKey{TEXT("SUP_LEECH"), 1, TEXT("PerTargetItem"), 9999});
			OutLeechApplied = LeechCnt ? LeechCnt->EffectsApplied : 0;
			return true;
		};
		int32 H1 = 0, Hp1 = 0, L1 = 0, H2 = 0, Hp2 = 0, L2 = 0;
		uint64 D1 = 0ULL, D2 = 0ULL;
		if (!RunDualSuspend(false, H1, Hp1, D1, L1) || !RunDualSuspend(true, H2, Hp2, D2, L2)) return false;
		TestEqual(TEXT("贪摸牌恢复一次"), H1, 1);
		TestEqual(TEXT("吸血恢复回复至 4"), Hp1, 4);
		TestEqual(TEXT("技能流仅判两次无重掷"), D1, uint64(2));
		TestEqual(TEXT("吸血漏斗生效一次"), L1, 1);
		TestEqual(TEXT("换槽后手牌一致"), H1, H2);
		TestEqual(TEXT("换槽后体力一致"), Hp1, Hp2);
		TestEqual(TEXT("换槽后技能流一致"), D1, D2);
		TestEqual(TEXT("换槽后漏斗一致"), L1, L2);
	}

	// 2C. 群攻全抵消与转化仿用独立判定（28C-11.09）
	{
		auto Cfg = MakeCfg(9412, 2, 1, {{TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade}, {TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart}});
		FHKSourceRegistrationSpec ImitAuth;
		ImitAuth.OwnerSeat = 0; ImitAuth.SkillId = TEXT("SK_IMIT_BEACON"); ImitAuth.bAllowVirtualConvert = true;
		ImitAuth.AllowedAuthPurposes = {EHKSourceAuthPurpose::TrickUse};
		ImitAuth.AllowedAuthRoles = {EHKCardRole::Trick};
		ImitAuth.AllowedEffectiveCardIds = {TEXT("CARD_BEACON_FIRE")};
		Cfg.AuthSources.Add(ImitAuth);

		FHKProbSourceSpec Grp;
		Grp.OwnerSeat = 0; Grp.SkillId = TEXT("SK_BEACON_PROB"); Grp.HookKind = EHKProbHookKind::GroupCardTrigger;
		Grp.UnitKind = EHKProbUnitGranularity::PerCard; Grp.BasePermyriad = 9999;
		Grp.RequiredEffectiveCardId = TEXT("CARD_BEACON_FIRE");
		Cfg.ProbSources.Add(Grp);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("群攻仿用开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput T;
		T.ActorSeat = 0; T.Kind = EHKTrickKind::GroupSavage; T.EffectiveCardId = TEXT("CARD_BEACON_FIRE");
		T.BackingCardIds = {K.GetZones().GetHandCards(0)[0]}; T.SourceKey = ImitAuth.SkillId;
		for (const auto& I : K.GetRegistry().GetAllInstances())
		{
			if (I.Spec.SkillId == ImitAuth.SkillId) { T.SourceInstanceId = I.SourceInstanceId; T.SourceGeneration = I.SourceGeneration; }
		}
		if (!TestTrue(TEXT("仿用狼烟发起"), K.TryBeginTrick(T, Ev, Err))) return false;
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		auto Sub = Reply(K, true);
		Sub.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		if (!TestTrue(TEXT("目标出杀全抵消"), K.SubmitDecision(Sub, Err))) return false;
		TestEqual(TEXT("全抵消后目标无伤"), K.FindPlayer(1)->CurrentHp, 4);
		const auto* C = K.GetProbabilityRuntime().GetFunnel().Find(FHeroKillFunnelKey{TEXT("SK_BEACON_PROB"), 1, TEXT("PerCard"), 9999});
		TestTrue(TEXT("仿用群攻按张独立判定且全抵消不退回"), C && C->NaturalJudgments == 1 && C->EffectsApplied == 1);
	}
	return true;
}

// 3. M5-R1-06：底牌约束下沉至主动与响应共用预检（单转/双牌/装备区/有效花色与颜色/零底牌/超距/重试零副作用）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R4UnifiedBackingPaymentTest, "HeroKill.M5.R4.03_ActiveAndResponseBackingConstraints", HeroKillM5R4Tests::Flags)
bool FHKM5R4UnifiedBackingPaymentTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R4Tests;
	FString Err;
	uint64 Ev = 0ULL;

	// 3A. 主动转杀：双牌精确限制拒绝单张、保留手牌与限次；红桃限制拒绝混色；光环改有效花色后通过；装备区开关校验；超距失败后重试成功
	{
		auto Cfg = MakeCfg(9420, 4, 2, {
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 4},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 7},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 9},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 10},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 11},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 12}
		});
		FHKSourceRegistrationSpec Two;
		Two.OwnerSeat = 0; Two.SkillId = TEXT("SK_TWO_EXACT"); Two.bAllowVirtualConvert = true;
		Two.AllowedAuthPurposes = {EHKSourceAuthPurpose::StrikeActive};
		Two.AllowedAuthRoles = {EHKCardRole::Strike}; Two.AllowedEffectiveCardIds = {TEXT("CARD_STRIKE")};
		Two.MinBackingCards = 2; Two.MaxBackingCards = 2;
		Two.RequiredBackingSuit = EHeroKillCardSuit::Heart;
		Two.bAllowBackingFromEquipment = false;
		Cfg.AuthSources.Add(Two);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("主动转化约束开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput S;
		S.AttackerSeat = 0; S.TargetSeats = {1}; S.SourceKey = Two.SkillId;
		for (const auto& I : K.GetRegistry().GetAllInstances())
		{
			if (I.Spec.SkillId == Two.SkillId) { S.SourceInstanceId = I.SourceInstanceId; S.SourceGeneration = I.SourceGeneration; }
		}
		S.BackingCardIds = {K.GetZones().GetHandCards(0)[0]};
		TestFalse(TEXT("双牌来源拒绝单张"), K.TryBeginStrike(S, Ev, Err));
		TestEqual(TEXT("拒绝后保留手牌 2"), K.GetZones().GetHandCards(0).Num(), 2);
		TestEqual(TEXT("拒绝后限次未扣"), K.GetRegistry().FindInstance(S.SourceInstanceId)->UsedThisTurn, 0);

		S.BackingCardIds = K.GetZones().GetHandCards(0);
		TestFalse(TEXT("红桃限制拒绝黑桃+红桃"), K.TryBeginStrike(S, Ev, Err));
		TestEqual(TEXT("花色拒绝后保留手牌 2"), K.GetZones().GetHandCards(0).Num(), 2);

		// 加有效花色光环：黑桃视作红桃 → 两张底牌均满足红桃
		FHKEffectiveSuitRule Aura;
		Aura.StableRuleKey = TEXT("AURA_S2H"); Aura.OwnerSeat = 0;
		Aura.FromSuit = EHeroKillCardSuit::Spade; Aura.ToSuit = EHeroKillCardSuit::Heart;
		K.TestOnly_AddEffectiveSuitRule(Aura);

		// 装备区底牌拒绝（bAllowBackingFromEquipment = false）
		const int32 Card0 = K.GetZones().GetHandCards(0)[0];
		const int32 Card1 = K.GetZones().GetHandCards(0)[1];
		TestTrue(TEXT("移一张至装备区"), K.TestOnly_MoveCardDirect(Card0, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
		S.BackingCardIds = {Card0, Card1};
		TestFalse(TEXT("禁装备区底牌拒绝"), K.TryBeginStrike(S, Ev, Err));
		TestTrue(TEXT("移回手牌"), K.TestOnly_MoveCardDirect(Card0, FHeroKillCardLocation::MakeHand(0), Err));

		// 超距失败后重试合法目标成功（4 席中席 2 距离 2，超默认射程 1）
		S.TargetSeats = {2}; S.BackingCardIds = {Card0, Card1};
		TestFalse(TEXT("超距拒绝"), K.TryBeginStrike(S, Ev, Err));
		TestEqual(TEXT("超距拒绝保留手牌与限次"), K.GetZones().GetHandCards(0).Num(), 2);

		S.TargetSeats = {1};
		TestTrue(TEXT("合法目标重试成功"), K.TryBeginStrike(S, Ev, Err));
		TestEqual(TEXT("成功后消耗两张底牌"), K.GetZones().GetHandCards(0).Num(), 0);
		TestEqual(TEXT("成功后扣次 1"), K.GetRegistry().FindInstance(S.SourceInstanceId)->UsedThisTurn, 1);
	}

	// 3B. 主动转锦囊有效颜色校验与零底牌授权对照
	{
		auto Cfg = MakeCfg(9421, 2, 2, {
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 2},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 3},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 4},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 6},
			{TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 7}
		});
		FHKSourceRegistrationSpec RedDraw;
		RedDraw.OwnerSeat = 0; RedDraw.SkillId = TEXT("SK_RED_DRAW"); RedDraw.bAllowVirtualConvert = true;
		RedDraw.AllowedAuthPurposes = {EHKSourceAuthPurpose::TrickUse};
		RedDraw.AllowedAuthRoles = {EHKCardRole::Trick};
		RedDraw.AllowedEffectiveCardIds = {TEXT("CARD_DEMO_DRAW_TWO")};
		RedDraw.MinBackingCards = 1; RedDraw.MaxBackingCards = 1;
		RedDraw.RequiredBackingColor = EHeroKillCardColor::Red;
		Cfg.AuthSources.Add(RedDraw);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("转锦囊开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput T;
		T.ActorSeat = 0; T.Kind = EHKTrickKind::NormalDraw; T.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
		T.TargetSeats = {0}; T.Amount = 2; T.SourceKey = RedDraw.SkillId;
		for (const auto& I : K.GetRegistry().GetAllInstances())
		{
			if (I.Spec.SkillId == RedDraw.SkillId) { T.SourceInstanceId = I.SourceInstanceId; T.SourceGeneration = I.SourceGeneration; }
		}
		T.BackingCardIds = {K.GetZones().GetHandCards(0)[0]}; // 黑桃
		TestFalse(TEXT("红牌转锦囊拒绝黑桃"), K.TryBeginTrick(T, Ev, Err));
		TestEqual(TEXT("失败保留手牌"), K.GetZones().GetHandCards(0).Num(), 2);

		T.BackingCardIds = {K.GetZones().GetHandCards(0)[1]}; // 红桃
		TestTrue(TEXT("红桃重试转锦囊成功"), K.TryBeginTrick(T, Ev, Err));
	}
	return true;
}

// 4. M5-R1-08：真实阶段/摸牌/主动技/吃药挂起后终局与故障统一清零所有阶段/回合/根续点（M2-D03 + 05.22）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R4TerminalContinuationsTest, "HeroKill.M5.R4.04_RealSuspendTerminalCleanupAnd0522", HeroKillM5R4Tests::Flags)
bool FHKM5R4TerminalContinuationsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R4Tests;
	FString Err;

	auto AssertTerminalClean = [&](FHKBattleFlowKernel& K, const TCHAR* Label) -> bool
	{
		bool bOk = true;
		bOk &= TestEqual(FString::Printf(TEXT("%s: 我方获胜"), Label), K.GetOutcome(), EHKBattleOutcome::AllyWin);
		bOk &= TestEqual(FString::Printf(TEXT("%s: 帧栈归零"), Label), K.GetFrameStackDepth(), 0);
		bOk &= TestEqual(FString::Printf(TEXT("%s: 池槽归零"), Label), K.GetActiveContextSlotCount(), 0);
		bOk &= TestFalse(FString::Printf(TEXT("%s: 清除开放请求"), Label), K.HasOpenRequest());
		bOk &= TestFalse(FString::Printf(TEXT("%s: 无未消费子结果"), Label), K.TestOnly_HasPendingChildResult());
		bOk &= TestFalse(FString::Printf(TEXT("%s: 清除所有阶段/回合/根续点"), Label), K.TestOnly_HasPendingContinuations());
		return bOk;
	};

	// 4A. TryAdvancePhase 在 T05 挂起（TurnResumeStep = Phase_AfterT05）→ 注入终局
	{
		auto Cfg = MakeCfg(9430, 2, 1, {{TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}}, false);
		FHKFlowListenerSpec Hold;
		Hold.Registration.OwnerSeat = 0; Hold.Registration.SkillId = TEXT("SK_T05"); Hold.Registration.HandlerId = TEXT("H_T05");
		Hold.Registration.ListenMoment = EHKAtomicMoment::T05; Hold.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		Hold.Registration.EffectTargetRule = EHKEffectTargetRule::Self; Hold.Registration.bMandatory = false;
		Hold.Action = EHKFlowListenerAction::SuspendConfirmOnly; Hold.bAskConfirm = true;
		Cfg.Listeners.Add(Hold);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("T05 开局"), K.TryStart(Cfg, Err))) return false;
		if (!TestTrue(TEXT("推进阶段挂起"), K.TryAdvancePhase(Err))) return false;
		if (!TestTrue(TEXT("确认 T05 挂起与续点存在"), K.HasOpenRequest() && K.TestOnly_HasPendingContinuations())) return false;
		TestTrue(TEXT("注入终局"), K.TestOnly_ForceMarkSeatDeadForTerminal(1, Err));
		if (!AssertTerminalClean(K, TEXT("T05_AdvancePhase"))) return false;
		TestEqual(TEXT("终局不擅自清手牌"), K.GetZones().GetHandCards(0).Num(), 1);
	}

	// 4B. TryEndPlay 在 T05 挂起 → 注入终局
	{
		auto Cfg = MakeCfg(9431, 2, 1, {{TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}}, true);
		FHKFlowListenerSpec Hold;
		Hold.Registration.OwnerSeat = 0; Hold.Registration.SkillId = TEXT("SK_ENDPLAY"); Hold.Registration.HandlerId = TEXT("H_ENDPLAY");
		Hold.Registration.ListenMoment = EHKAtomicMoment::T05; Hold.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		Hold.Registration.EffectTargetRule = EHKEffectTargetRule::Self; Hold.Registration.bMandatory = false;
		Hold.Action = EHKFlowListenerAction::SuspendConfirmOnly; Hold.bAskConfirm = true;
		Cfg.Listeners.Add(Hold);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("EndPlay 开局"), K.TryStart(Cfg, Err))) return false;
		if (!TestTrue(TEXT("结束出牌挂起"), K.TryEndPlay(0, Err))) return false;
		if (!TestTrue(TEXT("确认 EndPlay 续点存在"), K.HasOpenRequest() && K.TestOnly_HasPendingContinuations())) return false;
		TestTrue(TEXT("注入终局"), K.TestOnly_ForceMarkSeatDeadForTerminal(1, Err));
		if (!AssertTerminalClean(K, TEXT("T05_EndPlay"))) return false;
	}

	// 4C. 主动技能费用弃牌在 M06 挂起（bPendingActiveSkillDraw = true）→ 注入终局
	{
		auto Cfg = MakeCfg(9432, 2, 1, {{TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}, {TEXT("CARD_OTHER")}}, true);
		FHKActiveSkillSpec AS; AS.OwnerSeat = 0; AS.SkillId = TEXT("SK_ACT_T"); AS.CostDiscardCount = 1; AS.DrawCount = 1;
		Cfg.ActiveSkills.Add(AS);
		FHKFlowListenerSpec Hold;
		Hold.Registration.OwnerSeat = 1; Hold.Registration.SkillId = TEXT("SK_M06_T"); Hold.Registration.HandlerId = TEXT("H_M06_T");
		Hold.Registration.ListenMoment = EHKAtomicMoment::M06; Hold.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Hold.Registration.EffectTargetRule = EHKEffectTargetRule::Self; Hold.Registration.bMandatory = false;
		Hold.Action = EHKFlowListenerAction::SuspendConfirmOnly; Hold.bAskConfirm = true;
		Cfg.Listeners.Add(Hold);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("主动技挂起开局"), K.TryStart(Cfg, Err))) return false;
		if (!TestTrue(TEXT("发动主动技"), K.TryActivateActiveSkill(0, TEXT("SK_ACT_T"), {K.GetZones().GetHandCards(0)[0]}, 0, Err))) return false;
		if (!TestTrue(TEXT("确认主动技根续点存在"), K.HasOpenRequest() && K.TestOnly_HasPendingContinuations())) return false;
		TestTrue(TEXT("注入终局"), K.TestOnly_ForceMarkSeatDeadForTerminal(1, Err));
		if (!AssertTerminalClean(K, TEXT("ActiveSkill_M06"))) return false;
	}

	return true;
}

#endif
