// 版权与工程归属：HeroKill
// 职责：覆盖 Step M5 第 3 轮整改验收（M5-R1-01/03/05/06/07/08）：开局 G01～G05 顺序与主动技预检、强化逐目标/群攻匹配/延迟结清/同组拒绝、暗牌令牌隔离与真实公开内容、底牌数量与牌面约束、末牌拼点恢复与 S13 取牌、12 类真实帧逐类置顶终局及 B6 换装世代/B10 反序成环。
// 依赖：HKBattleFlowKernel.h、HeroKillFlowTestHelpers.h、Misc/AutomationTest.h。
// 生命周期边界：Editor 专属 AutomationTest，纯内存无头执行，不修改既有批准测试断言。

#include "CoreMinimal.h"
#include "HeroKillFlowTestHelpers.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM5R3Tests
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
		Cfg.Deck.DeckId = TEXT("DECK_M5R3"); Cfg.Deck.Name = TEXT("M5R3"); Cfg.Deck.Version = TEXT("1.0");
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

// 1. M5-R1-01：G01→G02→G03→G04→G05 严格顺序与首手明细、主动技冲突整局拒绝、主动技实发/强制成本隔离、监听额度联动主辅印及动态花色光环封锁
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R3OpeningAndSourcesTest, "HeroKill.M5.R3.01_OpeningOrderActiveSkillsAndAuraLock", HeroKillM5R3Tests::Flags)
bool FHKM5R3OpeningAndSourcesTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R3Tests;
	FString Err;

	// G01→G02→G03→G04→G05 严格顺序 + G03 实得牌明细
	{
		auto Cfg = MakeCfg(530101ULL, 2, 2, {
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 2 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 3 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 6 }
		}, false);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("完整开局成功"), K.TryStart(Cfg, Err))) return false;
		const TArray<FHKAtomicFactRecord>& Facts = K.GetPublishedFacts();
		if (!TestTrue(TEXT("至少产出 5 条开局事实"), Facts.Num() >= 5)) return false;
		TestEqual(TEXT("第 1 条为 G01"), Facts[0].Moment, EHKAtomicMoment::G01);
		TestEqual(TEXT("第 2 条为 G02"), Facts[1].Moment, EHKAtomicMoment::G02);
		TestEqual(TEXT("第 3 条为 G03"), Facts[2].Moment, EHKAtomicMoment::G03);
		TestEqual(TEXT("G03 携带 4 张实得首手明细"), Facts[2].EntityCardIds.Num(), 4);
		TestEqual(TEXT("G03 批次号为 1"), Facts[2].BusinessBatchId, 1ULL);
		TestEqual(TEXT("第 4 条为 G04"), Facts[3].Moment, EHKAtomicMoment::G04);
		TestEqual(TEXT("第 5 条为 G05"), Facts[4].Moment, EHKAtomicMoment::G05);
	}

	// 主动技非法配置（空名或越界席或同名冲突）整局零副作用拒绝
	{
		auto BadCfg = MakeCfg(530102ULL, 2, 1, { { TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 2 }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 3 } });
		FHKActiveSkillSpec BadSkill; BadSkill.SkillId = TEXT(""); BadSkill.OwnerSeat = 0;
		BadCfg.ActiveSkills.Add(BadSkill);
		FHKBattleFlowKernel K;
		TestFalse(TEXT("空名主动技整局拒绝"), K.TryStart(BadCfg, Err));
		TestEqual(TEXT("拒绝后对局未开启"), K.GetPublishedFacts().Num(), 0);
	}
	{
		auto DupCfg = MakeCfg(530103ULL, 2, 1, { { TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 2 }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 3 } });
		FHKActiveSkillSpec S1; S1.SkillId = TEXT("SK_DUP"); S1.OwnerSeat = 0;
		DupCfg.ActiveSkills = { S1, S1 };
		FHKBattleFlowKernel K;
		TestFalse(TEXT("重复主动技整局拒绝"), K.TryStart(DupCfg, Err));
	}

	// 主动技 SK_OPT（带 1 张弃牌费）与 SK_MAND（强制技被加费后拒绝）实发，且主印/辅印动态封锁与监听限次联动
	{
		auto Cfg = MakeCfg(530104ULL, 2, 1, {
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 7 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 9 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 10 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 11 }
		});
		FHKActiveSkillSpec ActOpt; ActOpt.SkillId = TEXT("SK_OPT"); ActOpt.OwnerSeat = 0; ActOpt.LimitPerTurn = 1; ActOpt.CostDiscardCount = 1; ActOpt.DrawCount = 1; ActOpt.bMandatory = false;
		FHKActiveSkillSpec ActMand; ActMand.SkillId = TEXT("SK_MAND"); ActMand.OwnerSeat = 0; ActMand.LimitPerTurn = 1; ActMand.CostDiscardCount = 0; ActMand.DrawCount = 1; ActMand.bMandatory = true;
		Cfg.ActiveSkills = { ActOpt, ActMand };
		FHKSealSlotBinding MandCost; MandCost.SlotIndex = 0; MandCost.SealId = TEXT("SEAL_MAND_COST"); MandCost.TargetSkillId = TEXT("SK_MAND");
		MandCost.Quadrant = EHKSealQuadrant::QuotaCostCondition; MandCost.CostDiscardDelta = 2;
		FHKSealSlotBinding OptLimit; OptLimit.SlotIndex = 1; OptLimit.SealId = TEXT("SEAL_OPT_LIM"); OptLimit.TargetSkillId = TEXT("SK_OPT");
		OptLimit.Quadrant = EHKSealQuadrant::QuotaCostCondition; OptLimit.ExtraLimitPerTurn = 1;
		FHKSealSlotBinding ListenBoost; ListenBoost.SlotIndex = 2; ListenBoost.SealId = TEXT("SEAL_LIS_LIM"); ListenBoost.TargetSkillId = TEXT("SK_LIS_QUOTA");
		ListenBoost.Quadrant = EHKSealQuadrant::QuotaCostCondition; ListenBoost.ExtraLimitPerTurn = 1;
		Cfg.SeatSealLoadouts.Add(0, { MandCost, OptLimit, ListenBoost });

		FHKFlowListenerSpec Lis;
		Lis.Registration.OwnerSeat = 0; Lis.Registration.SkillId = TEXT("SK_LIS_QUOTA"); Lis.Registration.HandlerId = TEXT("H_LQ");
		Lis.Registration.ListenMoment = EHKAtomicMoment::H07; Lis.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		Lis.Registration.EffectTargetRule = EHKEffectTargetRule::Self; Lis.Registration.bMandatory = true; Lis.Registration.LimitPerTurn = 1;
		Lis.Action = EHKFlowListenerAction::DrawCards; Lis.IntParam = 1;
		Cfg.Listeners.Add(Lis);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("双主动技+监听额度联动开局"), K.TryStart(Cfg, Err))) return false;
		const int32 CostCard = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("发动 SK_OPT 弃 1 摸 1"), K.TryActivateActiveSkill(0, TEXT("SK_OPT"), { CostCard }, 0, Err));
		const TArray<int32> HandBeforeMand = K.GetZones().GetHandCards(0);
		TestFalse(TEXT("强制 SK_MAND 被加费后拒绝发动"), K.TryActivateActiveSkill(0, TEXT("SK_MAND"), {}, 0, Err));
		TestTrue(TEXT("拒绝原因指明强制技能不支持选牌费用"), Err.Contains(TEXT("强制触发技能")));
		TestTrue(TEXT("强制技拒绝后手牌零变更"), K.GetZones().GetHandCards(0) == HandBeforeMand);
		for (const FHKSourceInstance& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.Spec.SkillId == TEXT("SK_MAND")) TestEqual(TEXT("强制技拒绝后计次为 0"), Inst.UsedThisMatch, 0);
		}
		const int32 CostCard2 = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("额度辅印放行 SK_OPT 第 2 次发动"), K.TryActivateActiveSkill(0, TEXT("SK_OPT"), { CostCard2 }, 0, Err));

		// 两次独立伤害应均触发基础限次 1 + 辅印 +1 = 2 次监听摸牌
		const int32 HandBeforeDmg = K.GetZones().GetHandCards(0).Num();
		uint64 Ev = 0ULL;
		FHKDamageInput Dmg; Dmg.SourceSeat = 1; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1;
		TestTrue(TEXT("第 1 次受伤"), K.TryBeginDamage(Dmg, Ev, Err));
		TestTrue(TEXT("第 2 次受伤（靠辅印额外限次仍触发）"), K.TryBeginDamage(Dmg, Ev, Err));
		TestEqual(TEXT("监听受辅印限次放行共摸 2 张"), K.GetZones().GetHandCards(0).Num(), HandBeforeDmg + 2);
	}

	// 动态光环封锁与恢复（黑桃→红桃，经 TryDisableSourceByToken / TryEnableSourceByToken）
	{
		auto Cfg = MakeCfg(530105ULL, 2, 1, { { TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7 }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8 } });
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("动态花色光环开局"), K.TryStart(Cfg, Err))) return false;
		uint64 AuraId = 0ULL; uint32 AuraGen = 0U;
		FHKSourceRegistrationSpec AuraSpec;
		AuraSpec.OwnerSeat = 0; AuraSpec.SkillId = TEXT("SK_RED_AURA"); AuraSpec.HandlerId = TEXT("H_RA");
		AuraSpec.Channel = EHKSourceChannel::Aura; AuraSpec.SameNamePolicy = EHKSourceMergePolicy::Independent;
		TestTrue(TEXT("注册光环来源"), K.TestOnly_RegisterAuthSource(AuraSpec, AuraId, AuraGen, Err));
		FHKEffectiveSuitRule Rule; Rule.OwnerSeat = 0; Rule.SourceInstanceId = AuraId; Rule.FromSuit = EHeroKillCardSuit::Spade; Rule.ToSuit = EHeroKillCardSuit::Heart;
		K.TestOnly_AddEffectiveSuitRule(Rule);
		const FHeroKillEntityCard* C0 = K.GetZones().FindEntityCard(K.GetZones().GetHandCards(0)[0]);
		TestEqual(TEXT("光环生效：黑桃视为红桃"), K.QueryEffectiveSuit(0, *C0), EHeroKillCardSuit::Heart);
		TestTrue(TEXT("多令牌封锁光环"), K.TryDisableSourceByToken(AuraId, TEXT("LOCK_A"), Err));
		TestTrue(TEXT("附加第二封锁令牌"), K.TryDisableSourceByToken(AuraId, TEXT("LOCK_B"), Err));
		TestEqual(TEXT("封锁后恢复原花色黑桃"), K.QueryEffectiveSuit(0, *C0), EHeroKillCardSuit::Spade);
		TestTrue(TEXT("移除首令牌仍被封锁"), K.TryEnableSourceByToken(AuraId, TEXT("LOCK_A"), Err));
		TestEqual(TEXT("双令牌仅移一令牌仍维持黑桃"), K.QueryEffectiveSuit(0, *C0), EHeroKillCardSuit::Spade);
		TestTrue(TEXT("移除末令牌解封"), K.TryEnableSourceByToken(AuraId, TEXT("LOCK_B"), Err));
		TestEqual(TEXT("全部解封后恢复红桃"), K.QueryEffectiveSuit(0, *C0), EHeroKillCardSuit::Heart);
	}
	return true;
}

// 2. M5-R1-03：强化逐目标（防伤跳过）、狼烟/万箭按牌种匹配并加威力、延迟结清与伤后移牌派窗、同组拒绝/异组独立/跨席隔离及显式来源校验
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R3ProbSemanticsAndValidationTest, "HeroKill.M5.R3.02_ProbEmpowerGroupDeferAndValidation", HeroKillM5R3Tests::Flags)
bool FHKM5R3ProbSemanticsAndValidationTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R3Tests;
	FString Err; uint64 Ev = 0ULL;

	// 同组拒绝、异组独立、跨席隔离、群攻分牌种允许、显式实例校验
	{
		auto Cfg = MakeCfg(530201ULL, 2, 1, { { TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7 }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8 } });
		FHKProbSourceSpec P1; P1.OwnerSeat = 0; P1.SkillId = TEXT("SK_P1"); P1.HookKind = EHKProbHookKind::Precision; P1.BasePermyriad = 5000;
		FHKProbSourceSpec P2 = P1; P2.SkillId = TEXT("SK_P2");
		Cfg.ProbSources = { P1, P2 };
		FHKBattleFlowKernel KBad;
		TestFalse(TEXT("同席同组双精准拒绝开局"), KBad.TryStart(Cfg, Err));

		// 跨席同组允许 + 同席异组允许 + 群攻狼烟/万箭异牌种允许
		auto OkCfg = MakeCfg(530202ULL, 2, 1, { { TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7 }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8 } });
		FHKProbSourceSpec S1Prec = P1;
		FHKProbSourceSpec S0Emp = P1; S0Emp.SkillId = TEXT("SK_EMP"); S0Emp.HookKind = EHKProbHookKind::Empower;
		FHKProbSourceSpec S0Beacon = P1; S0Beacon.SkillId = TEXT("SK_BEACON"); S0Beacon.HookKind = EHKProbHookKind::GroupCardTrigger; S0Beacon.RequiredEffectiveCardId = TEXT("CARD_BEACON_FIRE");
		FHKProbSourceSpec S0Arrows = P1; S0Arrows.SkillId = TEXT("SK_ARROWS"); S0Arrows.HookKind = EHKProbHookKind::GroupCardTrigger; S0Arrows.RequiredEffectiveCardId = TEXT("CARD_ARROW_BARRAGE");
		S1Prec.OwnerSeat = 1; S1Prec.SkillId = TEXT("SK_P1_S1");
		OkCfg.ProbSources = { P1, S1Prec, S0Emp, S0Beacon, S0Arrows };
		FHKBattleFlowKernel KOk;
		TestTrue(TEXT("跨席同组/同席异组/不同群攻牌种开局通过"), KOk.TryStart(OkCfg, Err));

		// 显式非零伪造 SourceInstanceId 必须拒绝
		FHKProbSourceSpec FakeInst; FakeInst.OwnerSeat = 0; FakeInst.SkillId = TEXT("SK_FAKE"); FakeInst.HookKind = EHKProbHookKind::Leech;
		FakeInst.BasePermyriad = 5000; FakeInst.SourceInstanceId = 99999ULL; FakeInst.SourceGeneration = 1U;
		uint64 OutId = 0ULL; uint32 OutGen = 0U;
		TestFalse(TEXT("伪造非零实例 ID 登记概率来源拒绝"), KOk.TryRegisterCombatProbSource(FakeInst, OutId, OutGen, Err));
	}

	// 狼烟与万箭按牌种匹配并真实加威力（1→2 伤）
	{
		auto RunGroup = [&](const FString& PlayCard, EHKTrickKind Kind, const FString& RuleCard, int32 ExpectedHp)
		{
			auto Cfg = MakeCfg(530203ULL, 2, 1, { { PlayCard, EHeroKillCardSuit::Spade, 7 }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8 } });
			FHKProbSourceSpec G; G.OwnerSeat = 0; G.SkillId = TEXT("SK_GRP_EMP"); G.HookKind = EHKProbHookKind::GroupCardTrigger;
			G.RequiredEffectiveCardId = RuleCard; G.UnitKind = EHKProbUnitGranularity::PerCard; G.BasePermyriad = 10000;
			Cfg.ProbSources = { G };
			FHKBattleFlowKernel K;
			if (!TestTrue(TEXT("群攻开局"), K.TryStart(Cfg, Err))) return;
			FHKTrickActionInput T; T.ActorSeat = 0; T.Kind = Kind; T.EffectiveCardId = PlayCard;
			T.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; T.TargetSeats = { 1 }; T.Amount = 1;
			TestTrue(TEXT("发起群攻"), K.TryBeginTrick(T, Ev, Err));
			HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
			TestTrue(TEXT("目标不响应吃伤"), K.SubmitDecision(Reply(K, false), Err));
			TestEqual(FString::Printf(TEXT("群攻牌=%s 匹配=%s 血量校验"), *PlayCard, *RuleCard), K.FindPlayer(1)->CurrentHp, ExpectedHp);
		};
		RunGroup(TEXT("CARD_BEACON_FIRE"), EHKTrickKind::GroupSavage, TEXT("CARD_BEACON_FIRE"), 2);
		RunGroup(TEXT("CARD_ARROW_BARRAGE"), EHKTrickKind::GroupArrows, TEXT("CARD_BEACON_FIRE"), 3);
	}

	// 强化按有效命中目标各判一次（双目标：第一人防伤跳过，第二人实伤 +1 且原笔加伤）
	{
		auto Cfg = MakeCfg(530204ULL, 3, 1, {
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 9 }
		});
		Cfg.SeatProfiles.FindOrAdd(0).MaxStrikeTargets = 2;
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeIgnoreDistance = true;
		Cfg.SeatProfiles.FindOrAdd(0).bStrikeEnablePreventReplace = true;
		FHKProbSourceSpec Emp; Emp.OwnerSeat = 0; Emp.SkillId = TEXT("SK_EMP_TGT"); Emp.HookKind = EHKProbHookKind::Empower;
		Emp.UnitKind = EHKProbUnitGranularity::PerTargetItem; Emp.BasePermyriad = 10000;
		Cfg.ProbSources = { Emp };
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("双目标强化开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput S; S.AttackerSeat = 0; S.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; S.TargetSeats = { 1, 2 };
		TestTrue(TEXT("出双目标杀"), K.TryBeginStrike(S, Ev, Err));
		TestTrue(TEXT("席 1 不闪"), K.SubmitDecision(Reply(K, false), Err));
		// 确认对席 1 使用 B437 防伤替换（弃 1 张牌）-> 跳过强化判定
		TestEqual(TEXT("进入防伤替换确认"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DamagePreventConfirm);
		TestTrue(TEXT("接受防伤替换"), K.SubmitDecision(Reply(K, true), Err));
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::SequentialDiscardSelect)
		{
			auto Pick = Reply(K, true); Pick.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
			TestTrue(TEXT("弃牌防伤"), K.SubmitDecision(Pick, Err));
		}
		TestEqual(TEXT("席 1 防伤满血"), K.FindPlayer(1)->CurrentHp, 4);
		TestTrue(TEXT("席 2 不闪"), K.SubmitDecision(Reply(K, false), Err));
		TestTrue(TEXT("拒绝防伤替换"), K.SubmitDecision(Reply(K, false), Err));
		TestEqual(TEXT("席 2 实伤受强化 +1 扣 2 血"), K.FindPlayer(2)->CurrentHp, 2);
		const FHeroKillFunnelKey Key{ TEXT("SK_EMP_TGT"), 1, TEXT("PerTargetItem"), 10000 };
		const auto* C = K.GetProbabilityRuntime().GetFunnel().Find(Key);
		TestTrue(TEXT("强化仅对有效命中的席 2 判定 1 次"), C && C->NaturalJudgments == 1 && C->EffectsApplied == 1);
	}

	// 伤之仇延迟结清：子伤害帧挂起时不得提前入账 NaturalSuccessApplied，恢复后恰好结清一次
	{
		auto Cfg = MakeCfg(530205ULL, 2, 1, { { TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7 }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8 } });
		FHKProbSourceSpec Rev; Rev.OwnerSeat = 1; Rev.SkillId = TEXT("SK_REV_DEFER"); Rev.HookKind = EHKProbHookKind::DamageRevenge;
		Rev.UnitKind = EHKProbUnitGranularity::PerDamageEvent; Rev.BasePermyriad = 9999;
		Cfg.ProbSources = { Rev };
		FHKFlowListenerSpec SuspendH07;
		SuspendH07.Registration.OwnerSeat = 0; SuspendH07.Registration.SkillId = TEXT("SK_HOLD_H07"); SuspendH07.Registration.HandlerId = TEXT("H_H07");
		SuspendH07.Registration.ListenMoment = EHKAtomicMoment::H07; SuspendH07.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		SuspendH07.Registration.EffectTargetRule = EHKEffectTargetRule::Self; SuspendH07.Registration.bMandatory = false;
		SuspendH07.Action = EHKFlowListenerAction::SuspendConfirmOnly; SuspendH07.bAskConfirm = true;
		Cfg.Listeners.Add(SuspendH07);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("延迟结清开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput S; S.AttackerSeat = 0; S.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; S.TargetSeats = { 1 };
		TestTrue(TEXT("出杀"), K.TryBeginStrike(S, Ev, Err));
		TestTrue(TEXT("席 1 不闪触发伤之仇并挂起于反伤 H07"), K.SubmitDecision(Reply(K, false), Err));
		const FHeroKillFunnelKey Key{ TEXT("SK_REV_DEFER"), 1, TEXT("PerDamageEvent"), 9999 };
		const auto* Mid = K.GetProbabilityRuntime().GetFunnel().Find(Key);
		TestTrue(TEXT("反伤子帧挂起期间尚未提前入账 Applied"), !Mid || Mid->EffectsApplied == 0);
		TestTrue(TEXT("放行 H07 挂起"), K.SubmitDecision(Reply(K, false), Err));
		const auto* End = K.GetProbabilityRuntime().GetFunnel().Find(Key);
		TestTrue(TEXT("子帧恢复后仅结清入账 1 次 Applied"), End && End->EffectsApplied == 1);
	}
	return true;
}

// 3. M5-R1-05：暗牌令牌隔离（有无无懈盲选令牌恒一致）+ 公开装备/判定区真实内容 + 旧令牌拒绝
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R3HiddenTokenIsolationTest, "HeroKill.M5.R3.03_HiddenTokenIsolationAndPublicViews", HeroKillM5R3Tests::Flags)
bool FHKM5R3HiddenTokenIsolationTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R3Tests;
	FString Err; uint64 Ev = 0ULL;
	auto RunPair = [&](const FString& Hidden, uint64& OutTok, uint64& OutReqSeq, TArray<FString>& OutLogs, TArray<TArray<int32>>& OutEquips) -> bool
	{
		FHKBattleFlowKernel K;
		auto Cfg = MakeCfg(530301ULL, 2, 1, { { TEXT("CARD_DEMO_DISCARD_ONE") }, { Hidden }, { TEXT("CARD_OTHER") } });
		if (!TestTrue(TEXT("暗牌开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput T; T.ActorSeat = 0; T.Kind = EHKTrickKind::NormalDiscardOrSteal; T.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE");
		T.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; T.TargetSeats = { 1 }; T.Amount = 1;
		if (!TestTrue(TEXT("发起釜底抽薪"), K.TryBeginTrick(T, Ev, Err))) return false;
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		auto V = K.BuildObserverView(0);
		if (!TestTrue(TEXT("进入选牌请求"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::SequentialDiscardSelect && V.VisibleRequest.Options.Num() == 1)) return false;
		OutTok = V.VisibleRequest.Options[0].OpaqueToken;
		OutReqSeq = V.OpenRequestSeq;
		OutLogs = V.VisibleLogs;
		OutEquips = V.PublicEquipIdsBySeat;
		// 伪造旧令牌必须被拒绝且不消耗原请求
		auto Stale = Reply(K, true); Stale.ChosenToken = OutTok - 1ULL;
		TestFalse(TEXT("旧令牌拒绝"), K.SubmitDecision(Stale, Err));
		TestTrue(TEXT("拒绝后原请求保留"), K.HasOpenRequest());
		return true;
	};
	uint64 TokA = 0ULL, TokB = 0ULL, SeqA = 0ULL, SeqB = 0ULL;
	TArray<FString> LogsA, LogsB;
	TArray<TArray<int32>> EquipA, EquipB;
	if (!RunPair(TEXT("CARD_NULLIFY"), TokA, SeqA, LogsA, EquipA)) return false;
	if (!RunPair(TEXT("CARD_OTHER"), TokB, SeqB, LogsB, EquipB)) return false;
	TestEqual(TEXT("有无无懈盲选令牌严格一致"), TokA, TokB);
	TestEqual(TEXT("有无无懈公开请求序号严格一致"), SeqA, SeqB);
	TestEqual(TEXT("有无无懈可见日志严格一致"), LogsA, LogsB);
	TestEqual(TEXT("公开装备内容严格一致"), EquipA, EquipB);
	return true;
}

// 4. M5-R1-06：底牌数量与牌面约束（1/2/3 张、默认上限 2、装备区禁用、花色匹配）与失败零副作用保留
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R3BackingCardConstraintsTest, "HeroKill.M5.R3.04_BackingCountAndSuitConstraints", HeroKillM5R3Tests::Flags)
bool FHKM5R3BackingCardConstraintsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R3Tests;
	FString Err; uint64 Ev = 0ULL;
	auto Cfg = MakeCfg(530401ULL, 2, 3, {
		{ TEXT("CARD_DUEL"), EHeroKillCardSuit::Spade, 5 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 7 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 9 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 10 }
	});
	FHKSourceRegistrationSpec TwoSlash;
	TwoSlash.OwnerSeat = 1; TwoSlash.SkillId = TEXT("SK_TWO_EXACT"); TwoSlash.bAllowVirtualConvert = true;
	TwoSlash.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeResponse };
	TwoSlash.AllowedAuthRoles = { EHKCardRole::Strike };
	TwoSlash.AllowedEffectiveCardIds = { TEXT("CARD_STRIKE") };
	TwoSlash.MinBackingCards = 2; TwoSlash.MaxBackingCards = 2;
	Cfg.AuthSources.Add(TwoSlash);

	FHKSourceRegistrationSpec DefaultTwo;
	DefaultTwo.OwnerSeat = 1; DefaultTwo.SkillId = TEXT("SK_TWO_DEFAULT"); DefaultTwo.bAllowVirtualConvert = true;
	DefaultTwo.SameNamePolicy = EHKSourceMergePolicy::Independent;
	DefaultTwo.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeResponse };
	DefaultTwo.AllowedAuthRoles = { EHKCardRole::Strike };
	DefaultTwo.AllowedEffectiveCardIds = { TEXT("CARD_STRIKE") };
	Cfg.AuthSources.Add(DefaultTwo);

	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("底牌约束开局"), K.TryStart(Cfg, Err))) return false;
	uint64 ExactId = 0ULL, DefId = 0ULL; uint32 ExactGen = 0U, DefGen = 0U;
	for (const auto& I : K.GetRegistry().GetAllInstances())
	{
		if (I.Spec.SkillId == TEXT("SK_TWO_EXACT")) { ExactId = I.SourceInstanceId; ExactGen = I.SourceGeneration; }
		if (I.Spec.SkillId == TEXT("SK_TWO_DEFAULT")) { DefId = I.SourceInstanceId; DefGen = I.SourceGeneration; }
	}
	FHKTrickActionInput Duel; Duel.ActorSeat = 0; Duel.Kind = EHKTrickKind::Duel; Duel.EffectiveCardId = TEXT("CARD_DUEL");
	Duel.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; Duel.TargetSeats = { 1 }; Duel.Amount = 1;
	TestTrue(TEXT("发起决斗"), K.TryBeginTrick(Duel, Ev, Err));
	HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
	const TArray<int32> S1Hand = K.GetZones().GetHandCards(1);

	auto MakeSub = [&](uint64 Id, uint32 Gen, const FString& Key, const TArray<int32>& Cards)
	{
		auto Sub = Reply(K, true); Sub.bUseVirtualConvert = true; Sub.ChosenActionKey = Key;
		Sub.ChosenSourceInstanceId = Id; Sub.ChosenSourceGeneration = Gen; Sub.ChosenEntityCardIds = Cards;
		return Sub;
	};
	TestFalse(TEXT("双牌约束交 1 张拒绝"), K.SubmitDecision(MakeSub(ExactId, ExactGen, TEXT("SK_TWO_EXACT"), { S1Hand[0] }), Err));
	TestFalse(TEXT("双牌约束交 3 张拒绝"), K.SubmitDecision(MakeSub(ExactId, ExactGen, TEXT("SK_TWO_EXACT"), S1Hand), Err));
	TestFalse(TEXT("默认转化交 3 张拒绝"), K.SubmitDecision(MakeSub(DefId, DefGen, TEXT("SK_TWO_DEFAULT"), S1Hand), Err));
	TestEqual(TEXT("多次拒绝后手牌完好"), K.GetZones().GetHandCards(1).Num(), 3);
	TestEqual(TEXT("多次拒绝后授权零扣次"), K.GetRegistry().FindInstance(ExactId)->UsedThisTurn, 0);
	TestTrue(TEXT("双牌约束交 2 张成功"), K.SubmitDecision(MakeSub(ExactId, ExactGen, TEXT("SK_TWO_EXACT"), { S1Hand[0], S1Hand[1] }), Err));
	TestEqual(TEXT("成功后席 1 余 1 牌并换边问席 0"), K.GetZones().GetHandCards(1).Num(), 1);
	TestEqual(TEXT("换边问席 0"), K.GetOpenRequest().ResponderSeat, 0);
	return true;
}

// 5. M5-R1-07：末牌暗拼 + M07 挂起恢复后 S13 仅发 1 次且两牌全回收 + S13 挂起取走一张后仅回收余牌
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R3PindianResumeTest, "HeroKill.M5.R3.05_LastCardPindianAndS13Claim", HeroKillM5R3Tests::Flags)
bool FHKM5R3PindianResumeTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R3Tests;
	FString Err; uint64 Ev = 0ULL;

	// A. 双方各余 1 张暗拼 + M07 挂起放弃 -> S13=1、弃牌=2
	{
		auto Cfg = MakeCfg(530501ULL, 2, 1, { { TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 10 }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 4 } });
		FHKSourceRegistrationSpec Auth; Auth.OwnerSeat = 0; Auth.SkillId = TEXT("SK_PIN"); Auth.bAllowZeroBacking = true;
		Auth.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialPindian }; Auth.bSingleUseOpportunity = true;
		Cfg.AuthSources.Add(Auth);
		FHKFlowListenerSpec L; L.Registration.OwnerSeat = 0; L.Registration.SkillId = TEXT("SK_M07"); L.Registration.HandlerId = TEXT("H_M07");
		L.Registration.ListenMoment = EHKAtomicMoment::M07; L.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		L.Registration.EffectTargetRule = EHKEffectTargetRule::Self; L.Registration.bMandatory = false;
		L.Action = EHKFlowListenerAction::SuspendConfirmOnly; L.bAskConfirm = true;
		Cfg.Listeners.Add(L);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("末牌拼点开局"), K.TryStart(Cfg, Err))) return false;
		FHKSpecialInteractionInput P; P.Kind = EHKSpecialInteractionKind::Pindian; P.ActorSeat = 0; P.TargetSeat = 1; P.SourceKey = Auth.SkillId;
		for (const auto& I : K.GetRegistry().GetAllInstances()) { if (I.Spec.SkillId == Auth.SkillId) { P.SourceInstanceId = I.SourceInstanceId; P.SourceGeneration = I.SourceGeneration; } }
		TestTrue(TEXT("发起拼点"), K.TryBeginSpecialInteraction(P, Ev, Err));
		for (int32 Seat = 0; Seat < 2; ++Seat)
		{
			auto Sub = Reply(K, true); Sub.ChosenEntityCardId = K.GetZones().GetHandCards(Seat)[0];
			TestTrue(TEXT("提交暗拼牌"), K.SubmitDecision(Sub, Err));
		}
		TestTrue(TEXT("末牌移牌窗 M07 挂起"), K.HasOpenRequest());
		while (K.HasOpenRequest()) TestTrue(TEXT("放弃监听"), K.SubmitDecision(Reply(K, false), Err));
		TestEqual(TEXT("恢复后 S13 恰发 1 次"), K.CountFactsByMoment(EHKAtomicMoment::S13), 1);
		TestEqual(TEXT("恢复后两牌均回收入弃堆"), K.GetZones().GetDiscardPile().Num(), 2);
		TestEqual(TEXT("胜者为席 0"), K.GetLastPindianWinnerSeat(), 0);
	}

	// B. S13 监听取走结算区 1 张拼点牌 -> 弃堆仅回收剩余 1 张
	{
		auto Cfg = MakeCfg(530502ULL, 2, 1, { { TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 10 }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 4 } });
		FHKSourceRegistrationSpec Auth; Auth.OwnerSeat = 0; Auth.SkillId = TEXT("SK_PIN2"); Auth.bAllowZeroBacking = true;
		Auth.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialPindian }; Auth.bSingleUseOpportunity = true;
		Cfg.AuthSources.Add(Auth);
		FHKFlowListenerSpec Take13; Take13.Registration.OwnerSeat = 0; Take13.Registration.SkillId = TEXT("SK_S13_TAKE"); Take13.Registration.HandlerId = TEXT("H_S13");
		Take13.Registration.ListenMoment = EHKAtomicMoment::S13; Take13.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Take13.Registration.EffectTargetRule = EHKEffectTargetRule::Self; Take13.Registration.bMandatory = true;
		Take13.Action = EHKFlowListenerAction::ClaimSettlementBaseCard;
		Cfg.Listeners.Add(Take13);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("S13 取牌拼点开局"), K.TryStart(Cfg, Err))) return false;
		FHKSpecialInteractionInput P; P.Kind = EHKSpecialInteractionKind::Pindian; P.ActorSeat = 0; P.TargetSeat = 1; P.SourceKey = Auth.SkillId;
		for (const auto& I : K.GetRegistry().GetAllInstances()) { if (I.Spec.SkillId == Auth.SkillId) { P.SourceInstanceId = I.SourceInstanceId; P.SourceGeneration = I.SourceGeneration; } }
		TestTrue(TEXT("发起拼点"), K.TryBeginSpecialInteraction(P, Ev, Err));
		for (int32 Seat = 0; Seat < 2; ++Seat)
		{
			auto Sub = Reply(K, true); Sub.ChosenEntityCardId = K.GetZones().GetHandCards(Seat)[0];
			TestTrue(TEXT("提交暗拼牌"), K.SubmitDecision(Sub, Err));
		}
		TestEqual(TEXT("S13 取走 1 张入席 0 手牌"), K.GetZones().GetHandCards(0).Num(), 1);
		TestEqual(TEXT("弃堆仅回收剩余 1 张"), K.GetZones().GetDiscardPile().Num(), 1);
	}
	return true;
}

// 6. M5-R1-08：全部 12 类真实帧逐类置顶终局清零（逐一断言终局前栈顶精确种类、终局后胜负/无续点/无待消费结果/池槽归零/禁止清区/旧问拒绝）+ B6 真实换装新世代 + B10 反序注册成环
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R3All12TopFramesExactTerminalTest, "HeroKill.M5.R3.06_ExactTopFrameTerminal12AndB6B10", HeroKillM5R3Tests::Flags)
bool FHKM5R3All12TopFramesExactTerminalTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R3Tests;
	FString Err; uint64 Ev = 0ULL;

	auto AssertTopAndTerminate = [&](const TCHAR* Name, FHKBattleFlowKernel& K, EHKFlowFrameKind ExpectedTop, int32 KillSeat)
	{
		TestEqual(FString::Printf(TEXT("%s: 终局前栈顶精确为目标帧"), Name), K.TestOnly_GetTopFrameKind(), ExpectedTop);
		const int32 TotalHandBefore = K.GetZones().GetHandCards(0).Num() + K.GetZones().GetHandCards(1).Num();
		const FHKFlowDecisionSubmission Stale = K.HasOpenRequest() ? Reply(K, false) : FHKFlowDecisionSubmission();
		const bool bHadOpen = K.HasOpenRequest();
		TestTrue(FString::Printf(TEXT("%s: 注入终局"), Name), K.TestOnly_ForceMarkSeatDeadForTerminal(KillSeat, Err));
		TestTrue(FString::Printf(TEXT("%s: 终局胜负确定"), Name), K.GetOutcome() == EHKBattleOutcome::AllyWin || K.GetOutcome() == EHKBattleOutcome::EnemyWin);
		TestEqual(FString::Printf(TEXT("%s: 帧栈归零"), Name), K.GetFrameStackDepth(), 0);
		TestEqual(FString::Printf(TEXT("%s: 活动池槽归零"), Name), K.GetActiveContextSlotCount(), 0);
		TestFalse(FString::Printf(TEXT("%s: 无开放请求"), Name), K.HasOpenRequest());
		TestFalse(FString::Printf(TEXT("%s: 无待消费子结果"), Name), K.TestOnly_HasPendingChildResult());
		TestFalse(FString::Printf(TEXT("%s: 无挂起续点"), Name), K.TestOnly_HasPendingContinuations());
		TestEqual(FString::Printf(TEXT("%s: 终局 AbortClean 严禁擅自清区"), Name),
			K.GetZones().GetHandCards(0).Num() + K.GetZones().GetHandCards(1).Num(), TotalHandBefore);
		if (bHadOpen)
		{
			FString IgnErr;
			TestFalse(FString::Printf(TEXT("%s: 旧问拒绝"), Name), K.SubmitDecision(Stale, IgnErr));
		}
	};

	const TArray<FCard> Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8 },
		{ TEXT("CARD_DUEL"), EHeroKillCardSuit::Spade, 5 },
		{ TEXT("CARD_DEMO_DISCARD_ONE"), EHeroKillCardSuit::Diamond, 10 },
		{ TEXT("CARD_LIGHTNING"), EHeroKillCardSuit::Spade, 5 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 6 }
	};

	// 1. StrikeAttack
	{
		FHKBattleFlowKernel K; TestTrue(TEXT("开局1"), K.TryStart(MakeCfg(530601ULL, 2, 1, Deck), Err));
		FHKStrikeActionInput S; S.AttackerSeat = 0; S.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; S.TargetSeats = { 1 };
		TestTrue(TEXT("入 StrikeAttack"), K.TryBeginStrike(S, Ev, Err));
		AssertTopAndTerminate(TEXT("01_StrikeAttack"), K, EHKFlowFrameKind::StrikeAttack, 1);
	}
	// 2. DamageApply（3 席，席 1 具转移资格且含合法目标席 2 -> DamageApply 置顶等待）
	{
		auto Cfg = MakeCfg(530602ULL, 3, 1, Deck);
		Cfg.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Cfg.SeatProfiles.FindOrAdd(1).bHasDamageTransfer = true;
		FHKBattleFlowKernel K; TestTrue(TEXT("开局2"), K.TryStart(Cfg, Err));
		FHKDamageInput D; D.SourceSeat = 0; D.TargetSeat = 1; D.BaseAmount = 1; D.AllowedTransferTargets = { 2 };
		TestTrue(TEXT("入 DamageApply"), K.TryBeginDamage(D, Ev, Err));
		AssertTopAndTerminate(TEXT("02_DamageApply"), K, EHKFlowFrameKind::DamageApply, 1);
	}
	// 3. VitalityLoseHp
	{
		FHKBattleFlowKernel K; TestTrue(TEXT("开局3"), K.TryStart(MakeCfg(530603ULL, 2, 1, Deck), Err));
		TestTrue(TEXT("入 VitalityLoseHp"), K.TestOnly_PushLoseHpForTerminalProbe(1, Err));
		AssertTopAndTerminate(TEXT("03_VitalityLoseHp"), K, EHKFlowFrameKind::VitalityLoseHp, 1);
	}
	// 4. DyingRescue
	{
		auto Cfg = MakeCfg(530604ULL, 2, 1, Deck); Cfg.Seats[1].InitialHp = 1;
		FHKBattleFlowKernel K; TestTrue(TEXT("开局4"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("入 DyingRescue"), K.TryLoseHp(1, 1, TEXT("ToDying"), Err));
		AssertTopAndTerminate(TEXT("04_DyingRescue"), K, EHKFlowFrameKind::DyingRescue, 1);
	}
	// 5. DeathFinalize
	{
		FHKBattleFlowKernel K; TestTrue(TEXT("开局5"), K.TryStart(MakeCfg(530605ULL, 2, 1, Deck), Err));
		TestTrue(TEXT("入 DeathFinalize"), K.TestOnly_PushDeathFinalizeForTerminalProbe(1, 0, Err));
		AssertTopAndTerminate(TEXT("05_DeathFinalize"), K, EHKFlowFrameKind::DeathFinalize, 1);
	}
	// 6. JudgmentFourStep
	{
		auto Cfg = MakeCfg(530606ULL, 2, 1, Deck); Cfg.SeatProfiles.FindOrAdd(0).bHasBeforeJudgeCancel = true;
		FHKBattleFlowKernel K; TestTrue(TEXT("开局6"), K.TryStart(Cfg, Err));
		FHKJudgmentInput J; J.JudgeSeat = 0; J.RequiredColor = EHeroKillCardColor::Red;
		TestTrue(TEXT("入 JudgmentFourStep"), K.TryBeginJudgment(J, Ev, Err));
		AssertTopAndTerminate(TEXT("06_JudgmentFourStep"), K, EHKFlowFrameKind::JudgmentFourStep, 1);
	}
	// 7. DelayedSettle（精确置顶终局清零）
	{
		FHKBattleFlowKernel K; TestTrue(TEXT("开局7"), K.TryStart(MakeCfg(530607ULL, 2, 1, Deck), Err));
		TestTrue(TEXT("置顶 DelayedSettle"), K.TestOnly_PushDelayedSettleForTerminalProbe(0, Err));
		AssertTopAndTerminate(TEXT("07_DelayedSettle"), K, EHKFlowFrameKind::DelayedSettle, 1);
	}
	// 8. TrickResolve
	{
		FHKBattleFlowKernel K; TestTrue(TEXT("开局8"), K.TryStart(MakeCfg(530608ULL, 2, 2, Deck), Err));
		FHKTrickActionInput T; T.ActorSeat = 0; T.Kind = EHKTrickKind::Duel; T.EffectiveCardId = TEXT("CARD_DUEL");
		T.BackingCardIds = { K.GetZones().GetHandCards(0)[1] }; T.TargetSeats = { 1 }; T.Amount = 1;
		TestTrue(TEXT("入 TrickResolve"), K.TryBeginTrick(T, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		AssertTopAndTerminate(TEXT("08_TrickResolve"), K, EHKFlowFrameKind::TrickResolve, 1);
	}
	// 9. NullifyChain
	{
		FHKBattleFlowKernel K; TestTrue(TEXT("开局9"), K.TryStart(MakeCfg(530609ULL, 2, 2, Deck), Err));
		FHKTrickActionInput T; T.ActorSeat = 0; T.Kind = EHKTrickKind::Duel; T.EffectiveCardId = TEXT("CARD_DUEL");
		T.BackingCardIds = { K.GetZones().GetHandCards(0)[1] }; T.TargetSeats = { 1 }; T.Amount = 1;
		TestTrue(TEXT("入 NullifyChain"), K.TryBeginTrick(T, Ev, Err));
		AssertTopAndTerminate(TEXT("09_NullifyChain"), K, EHKFlowFrameKind::NullifyChain, 1);
	}
	// 10. SequentialDiscard
	{
		FHKBattleFlowKernel K; TestTrue(TEXT("开局10"), K.TryStart(MakeCfg(530610ULL, 2, 2, {
			{ TEXT("CARD_DEMO_DISCARD_ONE"), EHeroKillCardSuit::Spade, 5 }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 7 }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8 }
		}), Err));
		FHKTrickActionInput T; T.ActorSeat = 0; T.Kind = EHKTrickKind::NormalDiscardOrSteal; T.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE");
		T.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; T.TargetSeats = { 1 }; T.Amount = 1;
		TestTrue(TEXT("入 SequentialDiscard"), K.TryBeginTrick(T, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		AssertTopAndTerminate(TEXT("10_SequentialDiscard"), K, EHKFlowFrameKind::SequentialDiscard, 1);
	}
	// 11. PostEventWindow
	{
		auto Cfg = MakeCfg(530611ULL, 2, 1, Deck);
		FHKFlowListenerSpec L; L.Registration.OwnerSeat = 0; L.Registration.SkillId = TEXT("SK_WIN"); L.Registration.HandlerId = TEXT("H_W");
		L.Registration.ListenMoment = EHKAtomicMoment::H07; L.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		L.Registration.EffectTargetRule = EHKEffectTargetRule::Self; L.Action = EHKFlowListenerAction::SuspendConfirmOnly; L.bAskConfirm = true;
		Cfg.Listeners.Add(L);
		FHKBattleFlowKernel K; TestTrue(TEXT("开局11"), K.TryStart(Cfg, Err));
		FHKDamageInput D; D.SourceSeat = 1; D.TargetSeat = 0; D.BaseAmount = 1;
		TestTrue(TEXT("入 PostEventWindow"), K.TryBeginDamage(D, Ev, Err));
		AssertTopAndTerminate(TEXT("11_PostEventWindow"), K, EHKFlowFrameKind::PostEventWindow, 1);
	}
	// 12. SpecialInteraction
	{
		auto Cfg = MakeCfg(530612ULL, 2, 1, Deck);
		FHKSourceRegistrationSpec Opp; Opp.OwnerSeat = 0; Opp.SkillId = TEXT("SK_PIN_TOP"); Opp.bAllowZeroBacking = true;
		Opp.bSingleUseOpportunity = true; Opp.BoundTurnNumber = 1; Opp.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialPindian };
		Cfg.AuthSources.Add(Opp);
		FHKBattleFlowKernel K; TestTrue(TEXT("开局12"), K.TryStart(Cfg, Err));
		FHKSpecialInteractionInput P; P.Kind = EHKSpecialInteractionKind::Pindian; P.ActorSeat = 0; P.TargetSeat = 1; P.SourceKey = Opp.SkillId;
		for (const auto& I : K.GetRegistry().GetAllInstances()) { if (I.Spec.SkillId == Opp.SkillId) { P.SourceInstanceId = I.SourceInstanceId; P.SourceGeneration = I.SourceGeneration; } }
		TestTrue(TEXT("入 SpecialInteraction"), K.TryBeginSpecialInteraction(P, Ev, Err));
		AssertTopAndTerminate(TEXT("12_SpecialInteraction"), K, EHKFlowFrameKind::SpecialInteraction, 1);
	}

	// B6 实际换装世代递进（装备→卸下→重装，SourceGeneration 1→2）
	{
		auto Cfg = MakeCfg(530613ULL, 2, 1, { { TEXT("CARD_EQ_SWORD"), EHeroKillCardSuit::Spade, 7 }, { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8 } });
		FHKFlowListenerSpec EqL; EqL.Registration.OwnerSeat = 0; EqL.Registration.SkillId = TEXT("SK_EQ"); EqL.Registration.HandlerId = TEXT("H_EQ");
		EqL.Registration.ListenMoment = EHKAtomicMoment::H07; EqL.Action = EHKFlowListenerAction::SuspendConfirmOnly; EqL.bAskConfirm = true;
		Cfg.EquipListenersByCardId.Add(TEXT("CARD_EQ_SWORD"), { EqL });
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("B6 换装开局"), K.TryStart(Cfg, Err))) return false;
		const int32 EqId = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("第 1 次装入"), K.TestOnly_MoveCardDirect(EqId, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
		uint32 Gen1 = 0U, Gen2 = 0U;
		for (const auto& I : K.GetRegistry().GetAllInstances()) { if (I.bActive && I.Spec.SkillId == TEXT("SK_EQ")) Gen1 = I.SourceGeneration; }
		TestTrue(TEXT("卸下"), K.TestOnly_MoveCardDirect(EqId, FHeroKillCardLocation::MakeHand(0), Err));
		TestTrue(TEXT("重装"), K.TestOnly_MoveCardDirect(EqId, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
		for (const auto& I : K.GetRegistry().GetAllInstances()) { if (I.bActive && I.Spec.SkillId == TEXT("SK_EQ")) Gen2 = I.SourceGeneration; }
		TestEqual(TEXT("重装世代递增为 2"), Gen2, Gen1 + 1U);
	}

	// B10 反序注册与成环拒绝
	{
		FHKSpecialDepEdge E1; E1.BeforeSkillId = TEXT("SK_A"); E1.AfterSkillId = TEXT("SK_B");
		FHKSpecialDepEdge E2; E2.BeforeSkillId = TEXT("SK_B"); E2.AfterSkillId = TEXT("SK_A");
		TMap<FString, int32> Orders;
		TestFalse(TEXT("B10 特殊依赖成环拒绝"), FHKWindowScheduler::ComputeSpecialDependencyOrders({ E2, E1 }, Orders, Err));
		TestTrue(TEXT("B10 反序合法依赖拓扑通过"), FHKWindowScheduler::ComputeSpecialDependencyOrders({ E1 }, Orders, Err));
		TestTrue(TEXT("B10 前驱提级高于后继"), Orders.FindRef(TEXT("SK_A")) > Orders.FindRef(TEXT("SK_B")));
	}
	return true;
}

#endif
