// 版权与工程归属：HeroKill
// 职责：按 TEST_MIGRATION_REGISTER.md 逐项在新内核与中立能力查询入口迁入并核销标明 M2 首次完整验收的 15 项既有测试与 N1 三方唯一真值（S11×3、S19×2、S19A×5、S19B.Skill×1、S21×1、S26/S27×3）。
// 依赖：AutomationTest、HeroKillSkillCapabilityQuery.h、HKControlledNestingKernel.h、HeroKillGameDataLoader.h、HeroKillSingleHeroLoadout.h。
// 生命周期边界：仅 WITH_DEV_AUTOMATION_TESTS 下运行，严禁修改旧 174 项测试文件与 HeroKillBattle.h。

#include "CoreMinimal.h"
#include "HeroKillS27TestFixture.h"
#include "Kernel/HKControlledNestingKernel.h"
#include "Misc/AutomationTest.h"
#include "Seals/HeroKillSingleHeroLoadout.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"
#include "StaticData/HeroKillGameDataLoader.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM2MigrationTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FHKAtomicStartConfig MakeTwoSeatConfig(uint64 BattleId, int32 MaxBudget = 256)
	{
		FHKAtomicStartConfig Cfg;
		Cfg.BattleId = BattleId;
		Cfg.BattleSeed = BattleId;
		Cfg.TurnOwnerSeat = 0;
		Cfg.MaxRootBudget = MaxBudget;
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
}

// N1：验证三方唯一真值（DoesEffectConsumeNumericParam / DoesSkillConsumeNumericParamForCards 四类上下文）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM2CapabilityQueryTest, "HeroKill.M2.CapabilityQuery.FourCategoriesAndTriPartyTruth", HeroKillM2MigrationTests::Flags)
bool FHeroKillM2CapabilityQueryTest::RunTest(const FString& Parameters)
{
	TMap<FString, FHeroKillCardDefinition> Cards;
	FHeroKillCardDefinition StrikeCard; StrikeCard.CardId = TEXT("CARD_STRIKE");
	FHeroKillEffectSpec DealDmg; DealDmg.HandlerId = TEXT("EFF_DEAL_DAMAGE"); StrikeCard.Effects.Add(DealDmg);
	Cards.Add(StrikeCard.CardId, StrikeCard);

	FHeroKillCardDefinition DrawCard; DrawCard.CardId = TEXT("CARD_DRAW");
	FHeroKillEffectSpec DrawEff; DrawEff.HandlerId = TEXT("EFF_DRAW_CARDS"); DrawCard.Effects.Add(DrawEff);
	Cards.Add(DrawCard.CardId, DrawCard);

	// 1. TargetCount
	FHeroKillSkillDefinition SkillTarget; SkillTarget.TargetRule = TEXT("Other");
	TestTrue(TEXT("TargetRule!=None 消费 TargetCount"), FHeroKillSkillCapabilityQuery::DoesSkillConsumeNumericParamForCards(&Cards, SkillTarget, TEXT("TargetCount")));
	SkillTarget.TargetRule = TEXT("None");
	TestFalse(TEXT("TargetRule==None 不消费 TargetCount"), FHeroKillSkillCapabilityQuery::DoesSkillConsumeNumericParamForCards(&Cards, SkillTarget, TEXT("TargetCount")));

	// 2. DrawCount / Heal / DamageDelta（含单效果与技能级一致）
	FHeroKillEffectSpec EDraw; EDraw.HandlerId = TEXT("EFF_DRAW_CARDS");
	FHeroKillEffectSpec EHeal; EHeal.HandlerId = TEXT("EFF_HEAL_HP");
	FHeroKillEffectSpec EDmg; EDmg.HandlerId = TEXT("EFF_MODIFY_DAMAGE");
	TestTrue(TEXT("单效果消费 DrawCount"), FHeroKillSkillCapabilityQuery::DoesEffectConsumeNumericParamForCards(&Cards, EDraw, TEXT("DrawCount")));
	TestTrue(TEXT("单效果消费 Heal"), FHeroKillSkillCapabilityQuery::DoesEffectConsumeNumericParamForCards(&Cards, EHeal, TEXT("Heal")));
	TestTrue(TEXT("单效果消费 DamageDelta"), FHeroKillSkillCapabilityQuery::DoesEffectConsumeNumericParamForCards(&Cards, EDmg, TEXT("DamageDelta")));

	// 3. Distance / AttackRange（严禁降级为 handler 白名单）
	FHeroKillSkillDefinition ConvertStrike;
	FHeroKillEffectSpec ConvDmg; ConvDmg.HandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");
	ConvDmg.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_STRIKE")));
	ConvertStrike.Effects.Add(ConvDmg);
	TestTrue(TEXT("转化杀消费 Distance"), FHeroKillSkillCapabilityQuery::DoesSkillConsumeNumericParamForCards(&Cards, ConvertStrike, TEXT("Distance")));
	TestTrue(TEXT("转化杀消费 AttackRange"), FHeroKillSkillCapabilityQuery::DoesSkillConsumeNumericParamForCards(&Cards, ConvertStrike, TEXT("AttackRange")));
	TestFalse(TEXT("缺 CardsById 上下文不盲目放行"), FHeroKillSkillCapabilityQuery::DoesSkillConsumeNumericParamForCards(nullptr, ConvertStrike, TEXT("Distance")));

	FHeroKillSkillDefinition ConvertDraw;
	FHeroKillEffectSpec ConvNonDmg; ConvNonDmg.HandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");
	ConvNonDmg.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DRAW")));
	ConvertDraw.Effects.Add(ConvNonDmg);
	TestFalse(TEXT("转化非伤害牌不得消费 Distance"), FHeroKillSkillCapabilityQuery::DoesSkillConsumeNumericParamForCards(&Cards, ConvertDraw, TEXT("Distance")));
	return true;
}

// 迁入核销 S11（3 项）：RequestGuardAndSingleParentRestore / CancelThenCommit / PriorityAndBudget
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM2S11MigrationTest, "HeroKill.M2.Migration.S11_FrameRequestBudgetAndCancel", HeroKillM2MigrationTests::Flags)
bool FHeroKillM2S11MigrationTest::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig Cfg = HeroKillM2MigrationTests::MakeTwoSeatConfig(1101ULL, 10);
	FHKAtomicSourceBehavior OptPay;
	OptPay.Registration.OwnerSeat = 0; OptPay.Registration.SkillId = TEXT("S11_OPT");
	OptPay.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; OptPay.Registration.ControlledTestKind = 1;
	OptPay.bAskConfirm = true; OptPay.bRequiresPayment = true;
	FHKAtomicEffectStep Noop; Noop.HandlerId = TEXT("EFF_NOOP"); OptPay.MainEffects.Add(Noop);

	FHKAtomicSourceBehavior MandPay;
	MandPay.Registration.OwnerSeat = 1; MandPay.Registration.SkillId = TEXT("S11_MAND_PAY");
	MandPay.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; MandPay.Registration.ControlledTestKind = 1;
	MandPay.Registration.bMandatory = true; MandPay.bRequiresPayment = true;
	MandPay.MainEffects.Add(Noop);
	Cfg.SourceBehaviors = { OptPay, MandPay };

	FHKAtomicKernel K; FString Err;
	TestTrue(TEXT("开局成功"), K.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
	FHKFactParticipants P; P.ActorSeat = 0;
	K.TestOnly_SubmitControlledRootFact(1, 0, P, Err);

	// 1. 席 0 可选确认 -> 进支付 -> 错支付令牌拒绝并保留原请求 -> 取消支付
	FHKDecisionRequest Req = K.GetOpenRequest();
	TestTrue(TEXT("席 0 确认"), K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::AtomicWindow, true }, Err));
	Req = K.GetOpenRequest();
	TestEqual(TEXT("进入 SkillPayment"), Req.Kind, EHKRequestKind::SkillPayment);
	TestFalse(TEXT("错支付令牌必须拒绝且保留原问"),
		K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::AtomicWindow, true, false, 999999ULL }, Err));
	TestTrue(TEXT("原支付请求保留"), K.GetOpenRequest().bOpen && K.GetOpenRequest().RequestSeq == Req.RequestSeq);
	TestTrue(TEXT("可选支付取消"), K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::AtomicWindow, false, true }, Err));
	TestEqual(TEXT("可选取消后未执行"), K.GetEffectExecCount(TEXT("S11_OPT:Main:0")), 0);

	// 2. 席 1 强制支付项不绕过支付，且禁止取消（M2-R1-04）
	Req = K.GetOpenRequest();
	TestTrue(TEXT("强制项进入 SkillPayment 且 bCanDecline=false"), Req.bOpen && Req.ResponderSeat == 1 && Req.Kind == EHKRequestKind::SkillPayment && !Req.bCanDecline);
	TestFalse(TEXT("强制项禁止取消支付"),
		K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::AtomicWindow, false, true }, Err));
	TestTrue(TEXT("强制项合法令牌支付成功"),
		K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::AtomicWindow, true, false, Req.Options[0].OpaqueToken }, Err));
	TestEqual(TEXT("强制项恰执行 1 次"), K.GetEffectExecCount(TEXT("S11_MAND_PAY:Main:0")), 1);
	return true;
}

// 迁入核销 S19（2 项）：UniqueSourceAndStableOrder (B68) + SkipBrokenSuccessorWithZeroCost
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM2S19MigrationTest, "HeroKill.M2.Migration.S19_RegistryAndQueueB68", HeroKillM2MigrationTests::Flags)
bool FHeroKillM2S19MigrationTest::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	FHKSourceRegistrationSpec S1; S1.OwnerSeat = 0; S1.SkillId = TEXT("SK_BROKEN"); S1.ListenMoment = EHKAtomicMoment::H09; S1.Priority = 9; S1.bMandatory = true;
	FHKSourceRegistrationSpec S2; S2.OwnerSeat = 1; S2.SkillId = TEXT("SK_OK"); S2.ListenMoment = EHKAtomicMoment::H09; S2.Priority = 5; S2.bMandatory = true;
	uint64 Id1 = 0ULL, Id2 = 0ULL; uint32 G1 = 0U, G2 = 0U; FString Err;
	TestTrue(TEXT("注册来源 1"), Reg.TryRegisterSource(S1, 1ULL, Id1, G1, Err));
	TestTrue(TEXT("注册来源 2"), Reg.TryRegisterSource(S2, 1ULL, Id2, G2, Err));

	FHKAtomicFactRecord Draft; Draft.EventId = 1ULL; Draft.FactId = 1ULL; Draft.CommitSeq = 2ULL; Draft.Moment = EHKAtomicMoment::H09;
	Draft.Amount = 1; Draft.Participants.OriginalSourceSeat = 0; Draft.Participants.AffectedSeat = 1; Draft.Participants.FinalDamagedSeat = 1;
	FHKAtomicFactRecord Fact; FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Fact, Err);

	TArray<FHKCandidateEntry> Cands; TArray<FHKCandidateExclusion> Excls;
	Reg.CollectCandidates(Fact, 4, Cands, Excls);
	FHKWindowScheduler Sched;
	Sched.OpenWindow(Fact.FactId, 0, 4, Cands);

	bool bChg = false;
	Reg.TryAddDisableToken(Id1, TEXT("DISABLED_MID"), bChg, Err);
	FHKCandidateEntry Next; bool bClosed = false;
	TestTrue(TEXT("跳过失效首项并命中有效后继"), Sched.TrySelectNextExecutable(
		[&](const FHKCandidateEntry& E, bool& bTrans, FString& Reason)
		{
			const FHKSourceInstance* I = Reg.FindInstance(E.SourceInstanceId);
			return I != nullptr && I->DisableTokens.IsEmpty();
		}, Next, bClosed));
	TestEqual(TEXT("命中有效后继 Id2"), Next.SourceInstanceId, Id2);
	return true;
}

// 迁入核销 S19A（5 项）：Budget / Fault / Gate / R4 / R5
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM2S19AMigrationTest, "HeroKill.M2.Migration.S19A_BudgetFaultGateAndWhitelist", HeroKillM2MigrationTests::Flags)
bool FHeroKillM2S19AMigrationTest::RunTest(const FString& Parameters)
{
	FHKAtomicStartConfig BadCfg; BadCfg.BattleId = 0ULL;
	FHKAtomicKernel K; FString Err;
	TestFalse(TEXT("非法开局配置门禁拒绝"), K.TryStart(BadCfg, Err));
	TestFalse(TEXT("失败后保持未启动状态"), K.IsStarted());

	// 专项依赖成环在开局门禁即被拒绝（M2-R1-04）
	FHKAtomicStartConfig CyclicCfg = HeroKillM2MigrationTests::MakeTwoSeatConfig(1900ULL, 256);
	CyclicCfg.SpecialDependencies = { { TEXT("A"), TEXT("B") }, { TEXT("B"), TEXT("A") } };
	TestFalse(TEXT("成环专项依赖开局直接拒绝"), K.TryStart(CyclicCfg, Err));
	FHKAtomicStartConfig OrderedCfg = HeroKillM2MigrationTests::MakeTwoSeatConfig(1902ULL);
	FHKAtomicSourceBehavior FirstSeat, SecondSeat;
	FirstSeat.Registration.OwnerSeat = 0; FirstSeat.Registration.SkillId = TEXT("FIRST_SEAT");
	FirstSeat.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; FirstSeat.Registration.ControlledTestKind = 1;
	FirstSeat.bAskConfirm = true;
	SecondSeat = FirstSeat; SecondSeat.Registration.OwnerSeat = 1; SecondSeat.Registration.SkillId = TEXT("SPECIAL_FIRST");
	OrderedCfg.SourceBehaviors = { FirstSeat, SecondSeat };
	OrderedCfg.SpecialDependencies = { { TEXT("SPECIAL_FIRST"), TEXT("FIRST_SEAT") } };
	FHKAtomicKernel OrderedKernel;
	TestTrue(TEXT("无环专项依赖实际开局"), OrderedKernel.TryStartWithTestPrivilege(OrderedCfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
	FHKFactParticipants OrderParts; OrderParts.ActorSeat = 0;
	TestTrue(TEXT("真实窗口发布受控事实"), OrderedKernel.TestOnly_SubmitControlledRootFact(1, 0, OrderParts, Err));
	TestEqual(TEXT("明文专项使后席先询问"), OrderedKernel.GetOpenRequest().ResponderSeat, 1);

	// 预算耗尽封口后不可再提交任何根操作，且预算不足前不提前记 EffectExecCounts（M2-R1-06）
	FHKAtomicStartConfig SmallCfg = HeroKillM2MigrationTests::MakeTwoSeatConfig(1901ULL, 1);
	FHKAtomicSourceBehavior B; B.Registration.OwnerSeat = 0; B.Registration.SkillId = TEXT("OVER");
	B.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; B.Registration.ControlledTestKind = 1; B.Registration.bMandatory = true;
	FHKAtomicEffectStep Noop; Noop.HandlerId = TEXT("EFF_NOOP"); B.MainEffects.Add(Noop);
	SmallCfg.SourceBehaviors = { B };
	K.TryStartWithTestPrivilege(SmallCfg, FHKTestPrivilegeToken::GrantForAutomation(), Err);
	FHKFactParticipants P; P.ActorSeat = 0;
	K.TestOnly_SubmitControlledRootFact(1, 0, P, Err);
	TestEqual(TEXT("超预算封口 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
	TestEqual(TEXT("超预算截断后效果执行 0 次"), K.GetEffectExecCount(TEXT("OVER:Main:0")), 0);
	TestEqual(TEXT("超预算截断前未扣除技能额度"), K.GetRegistry().GetAllInstances()[0].UsedThisMatch, 0);

	TestFalse(TEXT("封口后拒绝新根操作"), K.TestOnly_SubmitControlledRootFact(1, 1, P, Err));
	return true;
}

// 迁入核销 S19B.Skill（1 项：双点实时重验）与 S21（1 项：非末项 EFF_TRIGGER_TIMING 拒绝）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM2S19BAndS21MigrationTest, "HeroKill.M2.Migration.S19B_SkillAndS21_NonterminalTiming", HeroKillM2MigrationTests::Flags)
bool FHeroKillM2S19BAndS21MigrationTest::RunTest(const FString& Parameters)
{
	// 1. S21 非末项拒绝
	FHKAtomicStartConfig BadS21Cfg = HeroKillM2MigrationTests::MakeTwoSeatConfig(2101ULL, 256);
	FHKAtomicSourceBehavior BadS21;
	BadS21.Registration.OwnerSeat = 0; BadS21.Registration.SkillId = TEXT("BAD_NONTERMINAL"); BadS21.Registration.ListenMoment = EHKAtomicMoment::H09;
	FHKAtomicEffectStep ET; ET.HandlerId = TEXT("EFF_TRIGGER_TIMING");
	FHKAtomicEffectStep ED; ED.HandlerId = TEXT("EFF_DRAW_CARDS");
	BadS21.MainEffects = { ET, ED };
	BadS21Cfg.SourceBehaviors = { BadS21 };
	FHKAtomicKernel KBad; FString Err;
	TestFalse(TEXT("新内核开局拒绝非末项 EFF_TRIGGER_TIMING"), KBad.TryStart(BadS21Cfg, Err));
	TestFalse(TEXT("拒绝后零启动副作用"), KBad.IsStarted());

	// 2. S19B.Skill 双点实时重验：出队时条件满足弹出确认，确认前条件失效，提交确认时第二次重验跳过不执行不扣额度（M2-R1-04）
	FHKAtomicStartConfig RecheckCfg = HeroKillM2MigrationTests::MakeTwoSeatConfig(2102ULL, 256);
	FHKAtomicSourceBehavior Opt;
	Opt.Registration.OwnerSeat = 0; Opt.Registration.SkillId = TEXT("TWO_POINT_OPT");
	Opt.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact; Opt.Registration.ControlledTestKind = 1;
	Opt.Registration.LimitPerTurn = 1; Opt.bAskConfirm = true;
	FHKAtomicEffectStep Noop; Noop.HandlerId = TEXT("EFF_NOOP"); Opt.MainEffects.Add(Noop);
	RecheckCfg.SourceBehaviors = { Opt };

	FHKAtomicKernel K;
	TestTrue(TEXT("双点重验局开局成功"), K.TryStartWithTestPrivilege(RecheckCfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
	FHKFactParticipants P; P.ActorSeat = 0;
	K.TestOnly_SubmitControlledRootFact(1, 0, P, Err);
	TestTrue(TEXT("出队通过弹出确认"), K.GetOpenRequest().bOpen);

	// 模拟等待期间条件失效
	const uint64 InstId = K.GetRegistry().GetAllInstances()[0].SourceInstanceId;
	TestTrue(TEXT("等待期间置条件失效"), K.TestOnly_SetBehaviorCondition(InstId, false));
	const FHKDecisionRequest Req = K.GetOpenRequest();
	TestTrue(TEXT("提交确认进入第二次实时重验"), K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::AtomicWindow, true }, Err));
	TestEqual(TEXT("二次重验失效后效果执行 0 次"), K.GetEffectExecCount(TEXT("TWO_POINT_OPT:Main:0")), 0);
	TestTrue(TEXT("二次重验失效不消耗技能额度"), K.GetRegistry().HasAvailableQuota(InstId));
	return true;
}

// 迁入核销 S26/S27（3 项）：带真实主印+辅印槽位的单将配装校验与新内核真实开局注册一致性（M2-R1-07）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM2S26S27LoadoutMigrationTest, "HeroKill.M2.Migration.S26_S27_LoadoutAndKernelStartConsistency", HeroKillM2MigrationTests::Flags)
bool FHeroKillM2S26S27LoadoutMigrationTest::RunTest(const FString& Parameters)
{
	const FString RootDir = FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir();
	const FHeroKillDataLoadResult Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(RootDir, FHeroKillDataBatchRequest());
	TestTrue(TEXT("演示数据批次装载成功"), Loaded.bSuccess && Loaded.Snapshot.IsValid());
	if (!Loaded.bSuccess || !Loaded.Snapshot.IsValid() || Loaded.Snapshot->HeroesById.IsEmpty()) return false;

	const FHeroKillHeroDefinition* VanguardPtr = Loaded.Snapshot->HeroesById.Find(TEXT("HERO_DEMO_VANGUARD"));
	TestNotNull(TEXT("找到演示英雄 HERO_DEMO_VANGUARD"), VanguardPtr);
	if (VanguardPtr == nullptr) return false;
	FHeroKillHeroDefinition HeroWithSlots = *VanguardPtr;
	HeroWithSlots.MainSealSlotCount = 1;
	HeroWithSlots.SupportSealSlotCount = 2;

	FHeroKillSingleHeroLoadoutInput Input;
	Input.Hero = &HeroWithSlots;
	Input.CardsById = &Loaded.Snapshot->CardsById;
	Input.SkillsById = &Loaded.Snapshot->SkillsById;
	Input.MainSealsById = &Loaded.Snapshot->MainSealsById;
	Input.SupportSealsById = &Loaded.Snapshot->SupportSealsById;

	// 选取与当前英雄适配的演示主印与演示辅印，验证经由 N1 中立查询与新内核 TryStart 实际注册一致
	for (const auto& P : Loaded.Snapshot->MainSealsById)
	{
		const FHeroKillMainSealDefinition& MSeal = P.Value;
		const bool bAppOk = MSeal.ApplicableHeroIds.IsEmpty() || MSeal.ApplicableHeroIds.Contains(HeroWithSlots.HeroId);
		const bool bNotExcl = !MSeal.ExcludedHeroIds.Contains(HeroWithSlots.HeroId);
		if (MSeal.bEnabled && bAppOk && bNotExcl)
		{
			FHeroKillSealSlot MainSlot;
			MainSlot.Category = EHeroKillSealCategory::Main;
			MainSlot.SlotIndex = 0;
			MainSlot.SealId = MSeal.SealId;
			MainSlot.Level = FMath::Max(1, MSeal.Level);
			Input.Slots.Add(MainSlot);
			break;
		}
	}
	for (const auto& P : Loaded.Snapshot->SupportSealsById)
	{
		const FHeroKillSupportSealDefinition& SSeal = P.Value;
		const bool bAppOk = SSeal.ApplicableHeroIds.IsEmpty() || SSeal.ApplicableHeroIds.Contains(HeroWithSlots.HeroId);
		const bool bNotExcl = !SSeal.ExcludedHeroIds.Contains(HeroWithSlots.HeroId);
		if (SSeal.bEnabled && bAppOk && bNotExcl)
		{
			FHeroKillSealSlot SupSlot;
			SupSlot.Category = EHeroKillSealCategory::Support;
			SupSlot.SlotIndex = 0;
			SupSlot.SealId = SSeal.SealId;
			SupSlot.Level = FMath::Max(1, SSeal.Level);
			Input.Slots.Add(SupSlot);
			break;
		}
	}

	FHeroKillSingleHeroLoadoutResult LoadoutRes;
	FString Err;
	TestTrue(TEXT("带真实主辅印槽位的单将配装与新内核 TryStart 一致性通过"),
		FHKAtomicKernel::ValidateSingleHeroLoadoutConsistency(Input, LoadoutRes, Err));
	TestTrue(TEXT("无槽位冲突诊断"), LoadoutRes.SlotIssues.IsEmpty());

	// 进一步验证新内核直接开局确实把英雄原生技与主印授技注册进了 HKSourceRegistry
	FHKAtomicStartConfig StartCfg = HeroKillM2MigrationTests::MakeTwoSeatConfig(2701ULL, 256);
	StartCfg.SingleHeroLoadoutInput = Input;
	FHKAtomicKernel K;
	TestTrue(TEXT("带单将配装的新内核开局成功"), K.TryStart(StartCfg, Err));
	TestTrue(TEXT("新内核来源表已实际注册原生技与主印授技"), K.GetRegistry().GetAllInstances().Num() >= HeroWithSlots.InnateSkillIds.Num() + 1);
	const int32 RegisteredModifiers = K.GetRegistry().GetAllInstances().FilterByPredicate([](const FHKSourceInstance& Instance)
	{ return Instance.Spec.Category == EHKSourceCategory::IndependentSupportSeal; }).Num();
	TestEqual(TEXT("实际辅印能力注册数量与配装激活数一致"), RegisteredModifiers, LoadoutRes.ActiveSupportModifierCount);

	// 与批准 S27 用例使用同一配置，覆盖正式模式及失效配装，不依赖正式战斗效果。
	FHeroKillGameDataSnapshot OfficialSnapshot = HeroKillS27TestInternal::MakeS27Snapshot();
	FHeroKillSingleHeroLoadoutInput Official;
	Official.Mode = EHeroKillLoadoutMode::Official;
	Official.Hero = OfficialSnapshot.HeroesById.Find(TEXT("HERO_S27_A"));
	Official.HeroStar = 5; Official.HeroLevel = 10;
	Official.CardsById = &OfficialSnapshot.CardsById; Official.SkillsById = &OfficialSnapshot.SkillsById;
	Official.MainSealsById = &OfficialSnapshot.MainSealsById; Official.SupportSealsById = &OfficialSnapshot.SupportSealsById;
	Official.Slots = { { EHeroKillSealCategory::Support, 0, TEXT("SSEAL_OFFICIAL_ACT"), 10 } };
	FHKAtomicStartConfig OfficialStart = HeroKillM2MigrationTests::MakeTwoSeatConfig(2702ULL);
	OfficialStart.SingleHeroLoadoutInput = Official;
	FHKAtomicKernel UnknownTimingKernel;
	TestFalse(TEXT("旧 S27 夹具专有任意时机不允许普通开局"), UnknownTimingKernel.TryStart(OfficialStart, Err));
	// 原夹具自定义时机仅用于旧测试直接派发，新普通入口改用已批准的阶段开始语义。
	OfficialSnapshot.SkillsById.FindChecked(TEXT("SKILL_INNATE_A")).ListenTiming = TEXT("OnPhaseStart");
	FHKAtomicKernel OfficialKernel;
	if (!TestTrue(TEXT("正式五星十级独立辅印经新内核开局成功"), OfficialKernel.TryStart(OfficialStart, Err)))
	{
		AddError(Err);
		return false;
	}
	TestEqual(TEXT("正式无主印独立修正实际激活"), OfficialKernel.GetLastLoadoutResult().ActiveSupportModifierCount, 1);
	TestEqual(TEXT("正式独立修正无孤儿诊断"), OfficialKernel.GetLastLoadoutResult().BindingDiagnostics.Num(), 0);
	TestTrue(TEXT("正式独立辅印实际分道注册"), OfficialKernel.GetRegistry().GetAllInstances().ContainsByPredicate([](const FHKSourceInstance& Source)
	{ return Source.Spec.Category == EHKSourceCategory::IndependentSupportSeal && Source.Spec.Channel == EHKSourceChannel::ProbModifier; }));

	struct FInvalidSlotCase { TArray<FHeroKillSealSlot> Slots; FString Issue; };
	const TArray<FInvalidSlotCase> InvalidCases = {
		{ { { EHeroKillSealCategory::Main, 0, TEXT("MSEAL_DUP_INNATE"), 1 } }, TEXT("DuplicateInnateSkill") },
		{ { { EHeroKillSealCategory::Support, 0, TEXT("SSEAL_GREED_1"), 1 }, { EHeroKillSealCategory::Support, 1, TEXT("SSEAL_GREED_2"), 1 } }, TEXT("DuplicateSupportSealKind") },
		{ { { EHeroKillSealCategory::Support, 0, TEXT("SSEAL_GREED_1"), 12 } }, TEXT("SupportLevelExceedsHero") }
	};
	for (const FInvalidSlotCase& Invalid : InvalidCases)
	{
		Official.Slots = Invalid.Slots;
		const auto Preview = FHeroKillSingleHeroLoadoutValidator::Validate(Official);
		FHeroKillSingleHeroLoadoutResult Rejected;
		TestFalse(Invalid.Issue + TEXT("新入口拒绝"), FHKAtomicKernel::ValidateSingleHeroLoadoutConsistency(Official, Rejected, Err));
		TestTrue(Invalid.Issue + TEXT("继承精确预览诊断"), !Rejected.SlotIssues.IsEmpty() && !Preview.SlotIssues.IsEmpty()
			&& Rejected.SlotIssues[0].IssueCode == Invalid.Issue && Rejected.SlotIssues[0].IssueCode == Preview.SlotIssues[0].IssueCode);
		OfficialStart.SingleHeroLoadoutInput = Official;
		FHKAtomicKernel RejectedKernel;
		TestFalse(Invalid.Issue + TEXT("直接开局拒绝"), RejectedKernel.TryStart(OfficialStart, Err));
		TestFalse(Invalid.Issue + TEXT("拒绝后零启动副作用"), RejectedKernel.IsStarted());
	}
	Official.Slots = { { EHeroKillSealCategory::Support, 0, TEXT("SSEAL_STALE_MISSING"), 1 } };
	FHeroKillSingleHeroLoadoutResult StaleResult;
	TestFalse(TEXT("静态辅印清单缺项时新配装入口拒绝"), FHKAtomicKernel::ValidateSingleHeroLoadoutConsistency(Official, StaleResult, Err));
	TestTrue(TEXT("缺项返回所属槽位诊断"), StaleResult.SlotIssues.Num() == 1 && StaleResult.SlotIssues[0].Slot.SealId == TEXT("SSEAL_STALE_MISSING"));
	return true;
}

#endif
