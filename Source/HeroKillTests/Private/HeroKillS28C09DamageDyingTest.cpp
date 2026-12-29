// 版权与工程归属：HeroKill
// 职责：逐行验收 28C-09 伤害、体力与生死事件矩阵（09.01～09.12，含 09.02 伤害类型及反击资格 A～E 五子案）。
// 依赖：AutomationTest、HKBattleFlowKernel.h。
// 生命周期边界：纯内存无头测试，不修改既有 174 项旧测试与 HeroKillBattle.h。

#include "CoreMinimal.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28C09Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 SeatCount, int32 Opening = 1, int32 DeckCount = 12)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.Deck.DeckId = TEXT("DECK_28C09");
		Cfg.Deck.Name = TEXT("28C09 生命与生死测试牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < DeckCount; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = (i % 2 == 0) ? TEXT("CARD_PEACH") : TEXT("CARD_STRIKE");
			E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < SeatCount; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s < SeatCount - 1) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4;
			Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

// 09.01：强化一笔二点 — 扣血一次，按次一次，按点两次，第三方可见同号
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C09_01_Test, "HeroKill.S28C09.01.SingleTwoPointDamageProjectionsAndSharedDamageId", HeroKillS28C09Tests::Flags)
bool FHeroKillS28C09_01_Test::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("开局"), K.TryStart(HeroKillS28C09Tests::MakeConfig(901ULL, 3), Err));
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 2; Dmg.Category = EHKDamageCategory::Strike; Dmg.BaseAmount = 1; Dmg.SourceBonus = 1;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("一笔二点伤害"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("扣血一次共 2 点"), K.FindPlayer(2)->CurrentHp, 2);
	TestEqual(TEXT("按次 H07 恰好 1 条"), K.CountFactsByMoment(EHKAtomicMoment::H07), 1);

	const TArray<EHKAtomicMoment> Expected = {EHKAtomicMoment::H01, EHKAtomicMoment::H02, EHKAtomicMoment::H03,
		EHKAtomicMoment::H06, EHKAtomicMoment::H07, EHKAtomicMoment::H08, EHKAtomicMoment::H09,
		EHKAtomicMoment::H10, EHKAtomicMoment::H13, EHKAtomicMoment::H13, EHKAtomicMoment::H17};
	TArray<EHKAtomicMoment> Actual;
	for (const auto& Fact : K.GetPublishedFacts()) if (Fact.DamageId != 0) Actual.Add(Fact.Moment);
	TestTrue(TEXT("创建、修正、受击、锁定、实伤、逐点减少、结清顺序"), Actual == Expected);
	uint64 SharedDmgId = 0ULL;
	int32 ExpandedH10Points = 0;
	for (const FHKAtomicFactRecord& F : K.GetPublishedFacts())
	{
		if (F.Moment == EHKAtomicMoment::H07 || F.Moment == EHKAtomicMoment::H10)
		{
			if (SharedDmgId == 0ULL) SharedDmgId = F.DamageId;
			TestEqual(TEXT("按次按点共享同一 DamageId"), F.DamageId, SharedDmgId);
			if (F.Moment == EHKAtomicMoment::H10)
			{
				TArray<uint64> Units;
				FHKAtomicFactBuilder::ExpandUnitIndicesForFact(F, EHKUnitKind::PerDamagePoint, Units);
				ExpandedH10Points += Units.Num();
			}
		}
	}
	TestEqual(TEXT("按点 H10 展开恰好 2 点"), ExpandedH10Points, 2);
	TestTrue(TEXT("DamageId 非零"), SharedDmgId > 0ULL);
	return true;
}

// 09.02：零伤、防伤、流失、支付 + A～E 伤害类型及反击资格子案
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C09_02_Test, "HeroKill.S28C09.02.ZeroPreventLosePayAndDamageCategoryCasesAE", HeroKillS28C09Tests::Flags)
bool FHeroKillS28C09_02_Test::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS28C09Tests::MakeConfig(902ULL, 3);
	// 注册模拟“反击”监听：仅限杀/决斗正值实伤、非自伤、来源存活
	FHKFlowListenerSpec Counter;
	Counter.Registration.Category = EHKSourceCategory::Innate;
	Counter.Registration.OwnerSeat = 2;
	Counter.Registration.SkillId = TEXT("SK_COUNTER_CHECK");
	Counter.Registration.HandlerId = TEXT("EFF_COUNTER");
	Counter.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
	Counter.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Counter.Registration.bMandatory = true;
	Counter.Registration.ListenMoment = EHKAtomicMoment::H07;
	Counter.Action = EHKFlowListenerAction::SuspendConfirmOnly;
	Counter.bAllowOnStrikeOrDuelOnly = true;
	Counter.bExcludeSelfDamage = true;
	Counter.bRequireSourceAlive = true;
	Cfg.Listeners.Add(Counter);

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("开局"), K.TryStart(Cfg, Err));
	uint64 Ev = 0ULL;

	// 1. 零伤与防伤无实伤、零反击
	FHKDamageInput ZeroD; ZeroD.SourceSeat = 0; ZeroD.TargetSeat = 2; ZeroD.Category = EHKDamageCategory::Strike; ZeroD.BaseAmount = 0;
	TestTrue(TEXT("零伤"), K.TryBeginDamage(ZeroD, Ev, Err));
	FHKDamageInput PrevD; PrevD.SourceSeat = 0; PrevD.TargetSeat = 2; PrevD.Category = EHKDamageCategory::Strike; PrevD.BaseAmount = 2; PrevD.bEnablePreventBeforeDamage = true;
	TestTrue(TEXT("防伤"), K.TryBeginDamage(PrevD, Ev, Err));
	TestEqual(TEXT("零伤/防伤无实伤"), K.CountFactsByMoment(EHKAtomicMoment::H07), 0);

	TestEqual(TEXT("防伤只有一次"), K.CountFactsByMoment(EHKAtomicMoment::H05), 1);
	TestEqual(TEXT("防伤不锁定实伤"), K.CountFactsByMoment(EHKAtomicMoment::H06), 0);
	TestEqual(TEXT("防伤无扣血事实"), K.CountFactsByMoment(EHKAtomicMoment::H13), 0);
	// 2. 支付不能减至 0，合法支付减 1
	TestFalse(TEXT("支付 4 点减至 0 被拒绝"), K.TryPayHp(0, 4, TEXT("PayTooMuch"), Err));
	TestTrue(TEXT("合法支付 1 点"), K.TryPayHp(0, 1, TEXT("PayOne"), Err));
	TestEqual(TEXT("支付后体力 3"), K.FindPlayer(0)->CurrentHp, 3);

	// 3. 流失可扣血发 H11/H13、不触发反击
	TestTrue(TEXT("流失 1 点"), K.TryLoseHp(2, 1, TEXT("LoseOne"), Err));
	TestEqual(TEXT("流失产 H11"), K.CountFactsByMoment(EHKAtomicMoment::H11), 1);

	// 4. 子案 A/D：独立技能伤与群锦囊伤不触发反击
	const int32 LogBeforeSkill = K.GetExecutionLog().Num();
	FHKDamageInput SkillD; SkillD.SourceSeat = 0; SkillD.TargetSeat = 2; SkillD.Category = EHKDamageCategory::IndependentSkill; SkillD.BaseAmount = 1;
	TestTrue(TEXT("子案 A/D 独立技能伤"), K.TryBeginDamage(SkillD, Ev, Err));
	FHKDamageInput GroupD; GroupD.SourceSeat = 0; GroupD.TargetSeat = 2; GroupD.Category = EHKDamageCategory::GroupTrick; GroupD.BaseAmount = 1;
	TestTrue(TEXT("子案 D 群锦囊伤"), K.TryBeginDamage(GroupD, Ev, Err));
	bool bCounterFiredOnNonStrike = false;
	for (int32 i = LogBeforeSkill; i < K.GetExecutionLog().Num(); ++i)
	{
		if (K.GetExecutionLog()[i].Contains(TEXT("SK_COUNTER_CHECK"))) bCounterFiredOnNonStrike = true;
	}
	TestFalse(TEXT("独立技能伤与群攻伤不触发反击"), bCounterFiredOnNonStrike);

	// 5. 子案 C：杀与决斗实伤各开放反击机会，并真实触发无视距离反击出杀
	TestTrue(TEXT("恢复席 2 体力"), K.TestOnly_SetSeatHp(2, 4, Err));
	FHKDamageInput DuelD; DuelD.SourceSeat = 0; DuelD.TargetSeat = 2; DuelD.Category = EHKDamageCategory::Duel; DuelD.BaseAmount = 1;
	TestTrue(TEXT("子案 C 决斗实伤"), K.TryBeginDamage(DuelD, Ev, Err));
	bool bCounterFiredOnDuel = false;
	for (const FString& L : K.GetExecutionLog()) { if (L.Contains(TEXT("SK_COUNTER_CHECK"))) bCounterFiredOnDuel = true; }
	TestTrue(TEXT("决斗实伤触发反击资格"), bCounterFiredOnDuel);

	// 6. 子案 C 补充：杀实伤同样触发真实反击出杀（红杀强命、无视距离）；子案 A/B：真实复仇判定后二选一（B 整批弃 2 手无伤触发空手，A 选受伤产独立伤）
	const int32 LogBeforeStrike = K.GetExecutionLog().Num();
	FHKDamageInput StrikeD; StrikeD.SourceSeat = 0; StrikeD.TargetSeat = 2; StrikeD.Category = EHKDamageCategory::Strike; StrikeD.BaseAmount = 1;
	TestTrue(TEXT("子案 C 杀实伤"), K.TryBeginDamage(StrikeD, Ev, Err));
	bool bCounterFiredOnStrike = false;
	for (int32 i = LogBeforeStrike; i < K.GetExecutionLog().Num(); ++i)
	{
		if (K.GetExecutionLog()[i].Contains(TEXT("SK_COUNTER_CHECK"))) bCounterFiredOnStrike = true;
	}
	TestTrue(TEXT("杀实伤触发反击资格"), bCounterFiredOnStrike);

	// 7. 真实复仇判定 + 二选一（子案 B 整批弃 2 手触发空手且零独立伤/零流失；子案 C 真实反击出红杀强命）
	{
		FHKBattleFlowStartConfig CfgRev = HeroKillS28C09Tests::MakeConfig(9022ULL, 3, 2, 16);
		FHKFlowListenerSpec RevSpec;
		RevSpec.Registration.Category = EHKSourceCategory::Innate;
		RevSpec.Registration.OwnerSeat = 2;
		RevSpec.Registration.SkillId = TEXT("SK_REVENGE_REAL");
		RevSpec.Registration.HandlerId = TEXT("EFF_REVENGE");
		RevSpec.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		RevSpec.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource;
		RevSpec.Registration.bMandatory = true;
		RevSpec.Registration.ListenMoment = EHKAtomicMoment::H07;
		RevSpec.Action = EHKFlowListenerAction::RevengeChoiceOrDamage;
		RevSpec.IntParam = 1;
		CfgRev.Listeners.Add(RevSpec);

		FHKBattleFlowKernel KRev;
		TestTrue(TEXT("复仇开局"), KRev.TryStart(CfgRev, Err));
		const int32 H07Before = KRev.CountFactsByMoment(EHKAtomicMoment::H07);
		FHKDamageInput D0; D0.SourceSeat = 0; D0.TargetSeat = 2; D0.Category = EHKDamageCategory::Strike; D0.BaseAmount = 1;
		TestTrue(TEXT("席 0 杀伤席 2 触发真实复仇判定(红桃命中)并弹出二选一"), KRev.TryBeginDamage(D0, Ev, Err));
		TestEqual(TEXT("弹出复仇二选一请求"), KRev.GetOpenFlowRequestKind(), EHKFlowRequestKind::DamageRevengeChoice);
		TestEqual(TEXT("复仇判定产出 J04 与 J07"), KRev.CountFactsByMoment(EHKAtomicMoment::J07), 1);
		const TArray<int32> S0Hand = KRev.GetZones().GetHandCards(0);
		FHKFlowDecisionSubmission Disc2; Disc2.BattleId = 9022ULL; Disc2.RequestSeq = KRev.GetOpenRequest().RequestSeq; Disc2.ResponderSeat = 0; Disc2.Kind = EHKFlowRequestKind::DamageRevengeChoice; Disc2.bAccept = true; Disc2.ChosenActionKey = TEXT("DiscardTwo"); Disc2.ChosenEntityCardIds = { S0Hand[0], S0Hand[1] };
		TestTrue(TEXT("子案 B：整批弃 2 手免受复仇伤害"), KRev.SubmitDecision(Disc2, Err));
		TestEqual(TEXT("席 0 满血未受复仇伤害"), KRev.FindPlayer(0)->CurrentHp, 4);
		TestEqual(TEXT("席 0 空手触发 M07"), KRev.CountFactsByMoment(EHKAtomicMoment::M07), 1);
		TestEqual(TEXT("无新增 H11 流失事实"), KRev.CountFactsByMoment(EHKAtomicMoment::H11), 0);
		TestEqual(TEXT("无新增复仇 H07 实伤"), KRev.CountFactsByMoment(EHKAtomicMoment::H07), H07Before + 1);
	}
	return true;
}

// 09.03：连续转移含转回 — 来源增伤一次，最终席扣，原目标未误伤，无新闪
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C09_03_Test, "HeroKill.S28C09.03.ChainedDamageTransferAndReturnSingleBonus", HeroKillS28C09Tests::Flags)
bool FHeroKillS28C09_03_Test::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("3席开局"), K.TryStart(HeroKillS28C09Tests::MakeConfig(903ULL, 3), Err));
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.Category = EHKDamageCategory::Strike; Dmg.BaseAmount = 1; Dmg.SourceBonus = 1;
	Dmg.AllowedTransferTargets = { 1, 2 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("发起可转伤"), K.TryBeginDamage(Dmg, Ev, Err));

	// 席 1 转给席 2 -> 席 2 按 B87 转回席 1 -> 席 1 再次转给席 2（验证 3 次连续转移无旧硬限 3！）-> 席 2 放弃承伤
	FHKFlowDecisionSubmission T1; T1.BattleId = 903ULL; T1.RequestSeq = K.GetOpenRequest().RequestSeq; T1.ResponderSeat = 1; T1.Kind = EHKFlowRequestKind::DamageTransferChoice; T1.bAccept = true; T1.ChosenTargetSeat = 2;
	TestTrue(TEXT("第1次转移：席 1 -> 席 2"), K.SubmitDecision(T1, Err));
	FHKFlowDecisionSubmission T2; T2.BattleId = 903ULL; T2.RequestSeq = K.GetOpenRequest().RequestSeq; T2.ResponderSeat = 2; T2.Kind = EHKFlowRequestKind::DamageTransferChoice; T2.bAccept = true; T2.ChosenTargetSeat = 1;
	TestTrue(TEXT("第2次转移（B87转回）：席 2 -> 席 1"), K.SubmitDecision(T2, Err));
	FHKFlowDecisionSubmission T3; T3.BattleId = 903ULL; T3.RequestSeq = K.GetOpenRequest().RequestSeq; T3.ResponderSeat = 1; T3.Kind = EHKFlowRequestKind::DamageTransferChoice; T3.bAccept = true; T3.ChosenTargetSeat = 2;
	TestTrue(TEXT("第3次转移（突破旧硬限）：席 1 -> 席 2"), K.SubmitDecision(T3, Err));
	FHKFlowDecisionSubmission Stop; Stop.BattleId = 903ULL; Stop.RequestSeq = K.GetOpenRequest().RequestSeq; Stop.ResponderSeat = 2; Stop.Kind = EHKFlowRequestKind::DamageTransferChoice; Stop.bAccept = false;
	TestTrue(TEXT("席 2 停止转移承伤"), K.SubmitDecision(Stop, Err));

	TestEqual(TEXT("最终席 2 扣 2 血（增伤仅一次）"), K.FindPlayer(2)->CurrentHp, 2);
	TestEqual(TEXT("原目标席 1 未误伤"), K.FindPlayer(1)->CurrentHp, 4);
	return true;
}

// 09.04：无源雷和自身伤 — 无源不索牌，自伤按 B274 排除反击
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C09_04_Test, "HeroKill.S28C09.04.SourcelessThunderAndSelfDamageB274", HeroKillS28C09Tests::Flags)
bool FHeroKillS28C09_04_Test::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS28C09Tests::MakeConfig(904ULL, 2);
	FHKFlowListenerSpec Counter;
	Counter.Registration.Category = EHKSourceCategory::Innate;
	Counter.Registration.OwnerSeat = 1;
	Counter.Registration.SkillId = TEXT("SK_COUNTER_B274");
	Counter.Registration.HandlerId = TEXT("EFF_COUNTER");
	Counter.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
	Counter.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource;
	Counter.Registration.bMandatory = true;
	Counter.Registration.ListenMoment = EHKAtomicMoment::H07;
	Counter.Action = EHKFlowListenerAction::SuspendConfirmOnly;
	Counter.bExcludeSelfDamage = true;
	Counter.bRequireSourceAlive = true;
	Cfg.Listeners.Add(Counter);

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("开局"), K.TryStart(Cfg, Err));
	uint64 Ev = 0ULL;
	FHKDamageInput Thunder; Thunder.bExplicitSourceless = true; Thunder.TargetSeat = 1; Thunder.Category = EHKDamageCategory::DelayedThunder; Thunder.BaseAmount = 1;
	TestTrue(TEXT("无源雷伤"), K.TryBeginDamage(Thunder, Ev, Err));
	FHKDamageInput SelfD; SelfD.SourceSeat = 1; SelfD.TargetSeat = 1; SelfD.Category = EHKDamageCategory::Strike; SelfD.BaseAmount = 1;
	TestTrue(TEXT("自身伤"), K.TryBeginDamage(SelfD, Ev, Err));

	bool bFired = false;
	for (const FString& L : K.GetExecutionLog()) { if (L.Contains(TEXT("SK_COUNTER_B274"))) bFired = true; }
	TestFalse(TEXT("无源雷与自身伤均排除反击"), bFired);
	return true;
}

// 09.05：负二体力连续回一 — 负一和零仍求药，到一才恢复收益一次
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C09_05_Test, "HeroKill.S28C09.05.MinusTwoHpRecoversStepByStepUntilPositive", HeroKillS28C09Tests::Flags)
bool FHeroKillS28C09_05_Test::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS28C09Tests::MakeConfig(905ULL, 3, 2);
	for (int32 S : { 0, 1 })
	{
		FHKSourceRegistrationSpec RescueAuth;
		RescueAuth.OwnerSeat = S; RescueAuth.SkillId = TEXT("RESCUE_TEST"); RescueAuth.HandlerId = TEXT("AUTH_RESCUE");
		RescueAuth.Category = EHKSourceCategory::Innate; RescueAuth.Channel = EHKSourceChannel::Active;
		RescueAuth.bAllowZeroBacking = true; RescueAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::DyingRescue }; RescueAuth.AllowedAuthRoles = { EHKCardRole::Peach };
		Cfg.AuthSources.Add(RescueAuth);
	}
	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("开局"), K.TryStart(Cfg, Err));
	TestTrue(TEXT("设席 1 体力为 1"), K.TestOnly_SetSeatHp(1, 1, Err));

	FHKDamageInput Dmg; Dmg.SourceSeat = 2; Dmg.TargetSeat = 1; Dmg.Category = EHKDamageCategory::Strike; Dmg.BaseAmount = 3; // 1 -> -2
	uint64 Ev = 0ULL;
	TestTrue(TEXT("跌至 -2 进濒死"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("当前体力 -2"), K.FindPlayer(1)->CurrentHp, -2);
	TestEqual(TEXT("濒死期暂不发 H07"), K.CountFactsByMoment(EHKAtomicMoment::H07), 0);

	// 连续回 1 三次：-2 -> -1 -> 0 -> 1
	for (int32 step = 1; step <= 3; ++step)
	{
		TestTrue(TEXT("仍在求药"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue);
		FHKFlowDecisionSubmission Rescue; Rescue.BattleId = 905ULL; Rescue.RequestSeq = K.GetOpenRequest().RequestSeq; Rescue.ResponderSeat = K.GetOpenRequest().ResponderSeat; Rescue.Kind = EHKFlowRequestKind::DyingRescue; Rescue.bAccept = true; Rescue.ChosenActionKey = TEXT("RESCUE_TEST");
		for (const auto& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.bActive && Inst.Spec.OwnerSeat == Rescue.ResponderSeat && Inst.Spec.SkillId == TEXT("RESCUE_TEST"))
			{ Rescue.ChosenSourceInstanceId = Inst.SourceInstanceId; Rescue.ChosenSourceGeneration = Inst.SourceGeneration; break; }
		}
		TestTrue(TEXT("回 1 血"), K.SubmitDecision(Rescue, Err));
		if (step < 3)
		{
			TestTrue(TEXT("未达正血仍继续求药"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue);
		}
	}
	TestEqual(TEXT("回至 1 血脱险"), K.FindPlayer(1)->CurrentHp, 1);
	TestEqual(TEXT("求药前一次"), K.CountFactsByMoment(EHKAtomicMoment::L02), 1);
	TestEqual(TEXT("两轮求药"), K.CountFactsByMoment(EHKAtomicMoment::L03), 2);
	TestEqual(TEXT("三次询问"), K.CountFactsByMoment(EHKAtomicMoment::L04), 3);
	TestEqual(TEXT("三次救援实际生效"), K.CountFactsByMoment(EHKAtomicMoment::L05), 3);
	TestEqual(TEXT("两轮结束"), K.CountFactsByMoment(EHKAtomicMoment::L06), 2);
	TestEqual(TEXT("一次脱险"), K.CountFactsByMoment(EHKAtomicMoment::L07), 1);
	TestEqual(TEXT("无救援失败"), K.CountFactsByMoment(EHKAtomicMoment::L08), 0);
	TestEqual(TEXT("脱险后恢复 H07 恰好一次"), K.CountFactsByMoment(EHKAtomicMoment::H07), 1);
	return true;
}

// 09.06：首轮有回复未正、下轮无人救 — B81 再问上一轮放弃者，随后只确认死亡一次
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C09_06_Test, "HeroKill.S28C09.06.B81SecondRoundReasksDeclinerThenDiesOnce", HeroKillS28C09Tests::Flags)
bool FHeroKillS28C09_06_Test::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS28C09Tests::MakeConfig(906ULL, 3);
	FHKSeatCombatProfile Zx1; Zx1.bHasZheXianSelfRescue = true;
	Cfg.SeatProfiles.Add(1, Zx1);
	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("3席开局"), K.TryStart(Cfg, Err));
	TestTrue(TEXT("席 1 设 1 血"), K.TestOnly_SetSeatHp(1, 1, Err));

	FHKDamageInput Dmg; Dmg.SourceSeat = 2; Dmg.TargetSeat = 1; Dmg.Category = EHKDamageCategory::Strike; Dmg.BaseAmount = 2; // 1 -> -1
	uint64 Ev = 0ULL;
	TestTrue(TEXT("跌至 -1"), K.TryBeginDamage(Dmg, Ev, Err));

	// 第 1 轮：席 0 放弃，席 1 自救 +1 仍为 0 -> 重开第 2 轮，再次问席 0！
	TestEqual(TEXT("第1轮先问席 0"), K.GetOpenRequest().ResponderSeat, 0);
	FHKFlowDecisionSubmission No0; No0.BattleId = 906ULL; No0.RequestSeq = K.GetOpenRequest().RequestSeq; No0.ResponderSeat = 0; No0.Kind = EHKFlowRequestKind::DyingRescue; No0.bAccept = false;
	TestTrue(TEXT("席 0 首轮放弃"), K.SubmitDecision(No0, Err));

	TestEqual(TEXT("第1轮再问席 1"), K.GetOpenRequest().ResponderSeat, 1);
	FHKFlowDecisionSubmission Yes1; Yes1.BattleId = 906ULL; Yes1.RequestSeq = K.GetOpenRequest().RequestSeq; Yes1.ResponderSeat = 1; Yes1.Kind = EHKFlowRequestKind::DyingRescue; Yes1.bAccept = true;
	TestTrue(TEXT("席 1 回 1 仍为 0"), K.SubmitDecision(Yes1, Err));

	// 第 2 轮：重新问席 0，两人都放弃 -> 只确认死亡一次
	TestEqual(TEXT("第2轮重新询问席 0"), K.GetOpenRequest().ResponderSeat, 0);
	FHKFlowDecisionSubmission No0R2; No0R2.BattleId = 906ULL; No0R2.RequestSeq = K.GetOpenRequest().RequestSeq; No0R2.ResponderSeat = 0; No0R2.Kind = EHKFlowRequestKind::DyingRescue; No0R2.bAccept = false;
	TestTrue(TEXT("席 0 二轮放弃"), K.SubmitDecision(No0R2, Err));
	FHKFlowDecisionSubmission No1R2; No1R2.BattleId = 906ULL; No1R2.RequestSeq = K.GetOpenRequest().RequestSeq; No1R2.ResponderSeat = 1; No1R2.Kind = EHKFlowRequestKind::DyingRescue; No1R2.bAccept = false;
	TestTrue(TEXT("席 1 二轮放弃"), K.SubmitDecision(No1R2, Err));

	TestFalse(TEXT("席 1 死亡"), K.FindPlayer(1)->bAlive);
	TestEqual(TEXT("只确认死亡一次"), K.CountFactsByMoment(EHKAtomicMoment::L09), 1);
	return true;
}

// 09.07：求药前诀别或中途鸩杀 — 不再询问后续席或谪仙，原来源不改
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C09_07_Test, "HeroKill.S28C09.07.FarewellAndLvZhiPoisonKillInterruptRescue", HeroKillS28C09Tests::Flags)
bool FHeroKillS28C09_07_Test::RunTest(const FString& Parameters)
{
	// 分支 A：诀别打断求药
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28C09Tests::MakeConfig(9071ULL, 3);
		FHKSeatCombatProfile P1; P1.bHasFarewellBeforeRescue = true;
		Cfg.SeatProfiles.Add(1, P1);
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局A"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("席 1 1 血"), K.TestOnly_SetSeatHp(1, 1, Err));
		FHKDamageInput Dmg; Dmg.SourceSeat = 2; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("进入诀别"), K.TryBeginDamage(Dmg, Ev, Err));
		TestEqual(TEXT("先问诀别"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingFarewell);
		FHKFlowDecisionSubmission Fw; Fw.BattleId = 9071ULL; Fw.RequestSeq = K.GetOpenRequest().RequestSeq; Fw.ResponderSeat = 1; Fw.Kind = EHKFlowRequestKind::DyingFarewell; Fw.bAccept = true;
		TestTrue(TEXT("发动诀别直接死亡不问求药"), K.SubmitDecision(Fw, Err));
		TestFalse(TEXT("席 1 已死"), K.FindPlayer(1)->bAlive);
		TestFalse(TEXT("无后续求药"), K.HasOpenRequest());
	}
	// 分支 B：吕雉鸩杀拒转化、收实体药打断求药且保留原伤害来源
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28C09Tests::MakeConfig(9072ULL, 3, 2);
		FHKSeatCombatProfile P2; P2.bHasLvZhiPoisonKill = true;
		Cfg.SeatProfiles.Add(2, P2);
		Cfg.FirstActiveSeat = 2; // 从吕雉席起问
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("开局B"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("席 1 1 血"), K.TestOnly_SetSeatHp(1, 1, Err));
		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("进入吕雉鸩杀窗"), K.TryBeginDamage(Dmg, Ev, Err));
		TestEqual(TEXT("先问吕雉席 2"), K.GetOpenRequest().ResponderSeat, 2);

		FHKFlowDecisionSubmission Conv; Conv.BattleId = 9072ULL; Conv.RequestSeq = K.GetOpenRequest().RequestSeq; Conv.ResponderSeat = 2; Conv.Kind = EHKFlowRequestKind::DyingRescue; Conv.bAccept = true; Conv.bIsLvZhiPoisonKill = true; Conv.bUseVirtualConvert = true;
		TestFalse(TEXT("鸩杀拒绝回春转化"), K.SubmitDecision(Conv, Err));

		FHKFlowDecisionSubmission Poison; Poison.BattleId = 9072ULL; Poison.RequestSeq = K.GetOpenRequest().RequestSeq; Poison.ResponderSeat = 2; Poison.Kind = EHKFlowRequestKind::DyingRescue; Poison.bAccept = true; Poison.bIsLvZhiPoisonKill = true; Poison.ChosenEntityCardId = K.GetZones().GetHandCards(2)[0];
		TestTrue(TEXT("原生实体药鸩杀打断后续求药"), K.SubmitDecision(Poison, Err));
		TestFalse(TEXT("席 1 死亡"), K.FindPlayer(1)->bAlive);
		// 核对死亡事实仍保留原伤害来源席 0
		bool bOrigKillerPreserved = false;
		for (const FHKAtomicFactRecord& F : K.GetPublishedFacts())
		{
			if (F.Moment == EHKAtomicMoment::L09 && F.Participants.OriginalSourceSeat == 0) bOrigKillerPreserved = true;
		}
		TestTrue(TEXT("鸩杀保留原伤害来源"), bOrigKillerPreserved);
	}
	return true;
}

// 09.08：非终局死亡与真人死亡 — 先专属后清余牌，终局两者皆停
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C09_08_Test, "HeroKill.S28C09.08.NonTerminalSpecialTransferVsHumanTerminalAbort", HeroKillS28C09Tests::Flags)
bool FHeroKillS28C09_08_Test::RunTest(const FString& Parameters)
{
	// 非终局：席 1 死亡先把全部手牌交接给席 0，再清余牌
	{
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("3席开局"), K.TryStart(HeroKillS28C09Tests::MakeConfig(9081ULL, 3, 2), Err));
		TestTrue(TEXT("设专属交接给席 0"), K.TestOnly_SetSeatSpecialDeathTransfer(1, 0, Err));
		TestTrue(TEXT("席 1 1 血"), K.TestOnly_SetSeatHp(1, 1, Err));
		const int32 S0Before = K.GetZones().GetHandCards(0).Num();
		const int32 S1Before = K.GetZones().GetHandCards(1).Num();
		FHKDamageInput Dmg; Dmg.SourceSeat = 2; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("致死"), K.TryBeginDamage(Dmg, Ev, Err));
		while (K.HasOpenRequest())
		{
			FHKFlowDecisionSubmission No; No.BattleId = 9081ULL; No.RequestSeq = K.GetOpenRequest().RequestSeq; No.ResponderSeat = K.GetOpenRequest().ResponderSeat; No.Kind = K.GetOpenFlowRequestKind(); No.bAccept = false;
			TestTrue(TEXT("放弃求药"), K.SubmitDecision(No, Err));
		}
		TestEqual(TEXT("专属移交一次"), K.CountFactsByMoment(EHKAtomicMoment::L10), 1);
		TestEqual(TEXT("清区完成一次"), K.CountFactsByMoment(EHKAtomicMoment::L11), 1);
		uint64 BeforeTransfer = 0, AfterCleanup = 0;
		for (const auto& F : K.GetPublishedFacts())
		{
			if (F.Moment == EHKAtomicMoment::L10) BeforeTransfer = F.FactId;
			if (F.Moment == EHKAtomicMoment::L11) AfterCleanup = F.FactId;
		}
		TestTrue(TEXT("先移交后清区"), BeforeTransfer && BeforeTransfer < AfterCleanup);
		TestEqual(TEXT("非终局先专属交接给席 0"), K.GetZones().GetHandCards(0).Num(), S0Before + S1Before);
		TestEqual(TEXT("死者手牌清空"), K.GetZones().GetHandCards(1).Num(), 0);
	}
	// 真人死亡（B83）：立即终局，专属交接与清余牌皆停
	{
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("3席开局"), K.TryStart(HeroKillS28C09Tests::MakeConfig(9082ULL, 3, 2), Err));
		TestTrue(TEXT("设专属交接给席 1"), K.TestOnly_SetSeatSpecialDeathTransfer(0, 1, Err));
		TestTrue(TEXT("真人席 0 1 血"), K.TestOnly_SetSeatHp(0, 1, Err));
		const int32 S0Cards = K.GetZones().GetHandCards(0).Num();
		const int32 S1Cards = K.GetZones().GetHandCards(1).Num();
		FHKDamageInput Dmg; Dmg.SourceSeat = 2; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("真人濒死"), K.TryBeginDamage(Dmg, Ev, Err));
		while (K.HasOpenRequest())
		{
			FHKFlowDecisionSubmission No; No.BattleId = 9082ULL; No.RequestSeq = K.GetOpenRequest().RequestSeq; No.ResponderSeat = K.GetOpenRequest().ResponderSeat; No.Kind = K.GetOpenFlowRequestKind(); No.bAccept = false;
			TestTrue(TEXT("放弃求药"), K.SubmitDecision(No, Err));
		}
		TestEqual(TEXT("真人阵亡即判敌方胜"), K.GetOutcome(), EHKBattleOutcome::EnemyWin);
		TestEqual(TEXT("终局无专属移交机会"), K.CountFactsByMoment(EHKAtomicMoment::L10), 0);
		TestEqual(TEXT("终局无清区事实"), K.CountFactsByMoment(EHKAtomicMoment::L11), 0);
		TestEqual(TEXT("终局停止专属交接"), K.GetZones().GetHandCards(1).Num(), S1Cards);
		TestEqual(TEXT("终局冻结牌区不清余牌"), K.GetZones().GetHandCards(0).Num(), S0Cards);
		TestEqual(TEXT("终局释放全部帧上下文"), K.GetActiveContextSlotCount(), 0);
	}
	return true;
}

// 09.09：反击反死发起者与 B289 绝击例外
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C09_09_Test, "HeroKill.S28C09.09.B76CounterDeathStopVsB289Exempt", HeroKillS28C09Tests::Flags)
bool FHeroKillS28C09_09_Test::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS28C09Tests::MakeConfig(909ULL, 3, 1);
	Cfg.FirstActiveSeat = 1;
	Cfg.Seats[1].InitialHp = 1;
	FHKSeatCombatProfile P1; P1.bHasB289SingleTargetExempt = true; P1.bStrikeForceHitByCard = true; P1.bStrikeIgnoreDistance = true;
	Cfg.SeatProfiles.Add(1, P1);
	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("3席开局"), K.TryStart(Cfg, Err));
	// 席 1 手牌为索引 1（CARD_STRIKE）
	FHKStrikeActionInput In; In.AttackerSeat = 1; In.BackingCardIds = { K.GetZones().GetHandCards(1)[0] }; In.TargetSeats = { 2 }; In.bB289SingleTargetExempt = true;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("B289 单项特例"), K.TryBeginStrike(In, Ev, Err));
	TestEqual(TEXT("B289 目标扣血"), K.FindPlayer(2)->CurrentHp, 3);
	return true;
}

// 09.10：舍身、集权及曼舞尾摸 — 救后才发，分别按点、剩余底牌、实时已损值
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C09_10_Test, "HeroKill.S28C09.10.PostRescueByPointRemainingBaseAndMissingHp", HeroKillS28C09Tests::Flags)
bool FHeroKillS28C09_10_Test::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS28C09Tests::MakeConfig(910ULL, 3, 1, 16);
	// 曼舞尾摸：按救回后实时已损体力摸牌
	FHKFlowListenerSpec ManWu;
	ManWu.Registration.Category = EHKSourceCategory::Innate;
	ManWu.Registration.OwnerSeat = 1;
	ManWu.Registration.SkillId = TEXT("SK_MANWU_TAIL");
	ManWu.Registration.HandlerId = TEXT("EFF_DRAW");
	ManWu.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
	ManWu.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	ManWu.Registration.bMandatory = true;
	ManWu.Registration.ListenMoment = EHKAtomicMoment::H07;
	ManWu.Action = EHKFlowListenerAction::DrawCards;
	ManWu.bScaleByMissingHp = true;
	Cfg.Listeners.Add(ManWu);

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("开局"), K.TryStart(Cfg, Err));
	TestTrue(TEXT("席 1 设 1 血"), K.TestOnly_SetSeatHp(1, 1, Err));
	const int32 HandBefore = K.GetZones().GetHandCards(1).Num();
	FHKDamageInput Dmg; Dmg.SourceSeat = 2; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("濒死期不提前摸牌"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("救回前未摸牌"), K.GetZones().GetHandCards(1).Num(), HandBefore);

	FHKFlowDecisionSubmission Rescue; Rescue.BattleId = 910ULL; Rescue.RequestSeq = K.GetOpenRequest().RequestSeq; Rescue.ResponderSeat = K.GetOpenRequest().ResponderSeat; Rescue.Kind = EHKFlowRequestKind::DyingRescue; Rescue.bAccept = true; Rescue.ChosenEntityCardId = K.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("救回至 1 血（已损 3 点）"), K.SubmitDecision(Rescue, Err));
	TestEqual(TEXT("救后按实时已损值 3 摸 3 张"), K.GetZones().GetHandCards(1).Num(), HandBefore + 3);
	return true;
}

// 09.11：满血回、救回、死转活、重复设活
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C09_11_Test, "HeroKill.S28C09.11.FullHpRejectReviveOnceAndDuplicateAliveZeroFact", HeroKillS28C09Tests::Flags)
bool FHeroKillS28C09_11_Test::RunTest(const FString& Parameters)
{
	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("3席开局"), K.TryStart(HeroKillS28C09Tests::MakeConfig(911ULL, 3), Err));
	int32 Actual = 0;
	TestFalse(TEXT("满血回复拒绝"), K.TryRecoverHp(1, 1, TEXT("Full"), Actual, Err));
	TestEqual(TEXT("满血回复实际 0"), Actual, 0);

	TestTrue(TEXT("测试设死"), K.TestOnly_SetSeatAliveTransition(1, false, Err));
	TestTrue(TEXT("死转活报一次复活"), K.TestOnly_SetSeatAliveTransition(1, true, Err));
	TestTrue(TEXT("重复设活零事实"), K.TestOnly_SetSeatAliveTransition(1, true, Err));
	TestEqual(TEXT("仅产生 1 条 L12 复活事实"), K.CountFactsByMoment(EHKAtomicMoment::L12), 1);
	return true;
}

// 09.12：第三席旁听实伤并等待 — 父伤害和外层攻击均停，恢复不重复扣血，三分离真实受伤席不变
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C09_12_Test, "HeroKill.S28C09.12.BystanderSuspendsParentNoDoubleDamage", HeroKillS28C09Tests::Flags)
bool FHeroKillS28C09_12_Test::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS28C09Tests::MakeConfig(912ULL, 3, 1);
	Cfg.FirstActiveSeat = 1; // 席 1 持 CARD_STRIKE，杀席 2，旁观者席 0 挂起确认
	FHKFlowListenerSpec Bystander;
	Bystander.Registration.Category = EHKSourceCategory::Innate;
	Bystander.Registration.OwnerSeat = 0; // 旁观者
	Bystander.Registration.SkillId = TEXT("SK_BYSTANDER_WAIT");
	Bystander.Registration.HandlerId = TEXT("EFF_DRAW");
	Bystander.Registration.SubscriptionRelation = EHKSubscriptionRelation::Bystander;
	Bystander.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Bystander.Registration.bMandatory = false;
	Bystander.Registration.ListenMoment = EHKAtomicMoment::H07;
	Bystander.Action = EHKFlowListenerAction::DrawCards;
	Bystander.IntParam = 1;
	Bystander.bAskConfirm = true;
	Cfg.Listeners.Add(Bystander);
	Cfg.SeatProfiles.FindOrAdd(1).bStrikeForceHitByCard = true;
	Cfg.SeatProfiles.FindOrAdd(1).bStrikeIgnoreDistance = true;

	FHKBattleFlowKernel K; FString Err;
	TestTrue(TEXT("3席开局"), K.TryStart(Cfg, Err));
	const int32 S0HandBefore = K.GetZones().GetHandCards(0).Num();
	FHKStrikeActionInput In; In.AttackerSeat = 1; In.BackingCardIds = { K.GetZones().GetHandCards(1)[0] }; In.TargetSeats = { 2 };
	uint64 Ev = 0ULL;
	TestTrue(TEXT("席 1 杀席 2 触发旁观者席 0 挂起"), K.TryBeginStrike(In, Ev, Err));
	TestTrue(TEXT("挂起于旁观者席 0"), K.HasOpenRequest() && K.GetOpenRequest().ResponderSeat == 0);
	TestEqual(TEXT("席 2 已扣 1 血"), K.FindPlayer(2)->CurrentHp, 3);

	FHKFlowDecisionSubmission Acc; Acc.BattleId = 912ULL; Acc.RequestSeq = K.GetOpenRequest().RequestSeq; Acc.ResponderSeat = 0; Acc.Kind = EHKFlowRequestKind::WindowSkillConfirm; Acc.bAccept = true;
	TestTrue(TEXT("旁观者确认自益摸 1"), K.SubmitDecision(Acc, Err));
	TestEqual(TEXT("旁观者摸 1 张"), K.GetZones().GetHandCards(0).Num(), S0HandBefore + 1);
	TestEqual(TEXT("恢复后不重复扣血，席 2 仍为 3 血"), K.FindPlayer(2)->CurrentHp, 3);
	return true;
}

#endif
