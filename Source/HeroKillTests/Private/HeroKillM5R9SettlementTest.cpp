// 职责：用原配装夹具验证目标限次与待结清效果。仅在编辑器自动化测试期间创建独立对局。
#include "Misc/AutomationTest.h"
#include "HeroKillLoadoutParityFixture.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace HKM5R9
{
	constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** 读取三路随机流总消耗次数快照，用于拒绝零副作用守恒断言。 */
	static TArray<uint64> CaptureRngDraws(const FHKBattleFlowKernel& Kernel)
	{
		return {
			Kernel.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle),
			Kernel.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill),
			Kernel.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::AI)
		};
	}

}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5TargetQuota, "HeroKill.M5.R9.TargetQuota", HKM5R9::Flags)
bool FHKM5TargetQuota::RunTest(const FString& Parameters)
{
	using namespace HKLoadoutParity;

	// 对照目标加次、无印、非目标、减零、卸印和用尽基础次数后再登记。
	enum class ECase { Bonus, Bare, Other, Zero, Unload, Late };
	for (ECase Case : { ECase::Bonus, ECase::Bare, ECase::Other, ECase::Zero, ECase::Unload, ECase::Late })
	{
		const bool bBonus = Case == ECase::Bonus || Case == ECase::Late;
		const bool bZero = Case == ECase::Zero;
		const TCHAR* SkillId = TEXT("SK_R8_CROSS");
		FHeroKillSkillDefinition Skill = MakeSkill(
			SkillId,
			EHeroKillSkillTriggerMode::Active,
			TEXT("ActivePlayPhase"),
			TEXT("Self"),
			9999,
			MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		Skill.LimitPerTurn = 1;
		Skill.LimitPerMatch = 0;
		Skill.CountPolicy = EHeroKillSkillCountPolicy::OnActivate;

		FHeroKillBattleStartRequest Req = HeroKillS21TestInternal::MakeBaseRequest(8840ULL, 8840ULL, { SkillId }, {}, { { SkillId, Skill } });

		Req.Seat1Hero.SupportSealSlotCount = 1;
		auto Aux = MakeIntSeal(TEXT("SUP_Q"), SkillId, EHeroKillSealModifierKind::QuotaCostCondition,
			EHeroKillSealModifierOp::Add, TEXT("LimitPerTurn"), bZero ? -1 : 1);
		Aux.Modifiers[0].Scope = EHeroKillSealBindingScope::Target;
		Req.SupportSealsById.Add(Aux.SealId, Aux);
		if (Case != ECase::Bare) Req.Seat1Seals = { { EHeroKillSealCategory::Support, 0, Aux.SealId, 1 } };
		FHKBattleFlowKernel Kernel;

		FString Err;
		if (!TestTrue(TEXT("Cross 开局"), Kernel.TryStart(MakeConfig(Req, true, Case == ECase::Other ? 3 : 2), Err))) { AddError(Err); return false; }

		const FHKSourceInstance* Inst = FindSource(Kernel, 0, SkillId);
		if (!TestNotNull(TEXT("找到配装来源"), Inst)) return false;

		FHKProbSourceSpec ProbSpec;
		ProbSpec.OwnerSeat = 0;
		ProbSpec.SkillId = SkillId;
		ProbSpec.HookKind = EHKProbHookKind::StrikeGreed;
		ProbSpec.UnitKind = EHKProbUnitGranularity::PerTargetItem;
		ProbSpec.BasePermyriad = 9999;
		ProbSpec.SourceInstanceId = Inst->SourceInstanceId;
		ProbSpec.SourceGeneration = Inst->SourceGeneration;
		if (Case == ECase::Late && !Kernel.TryActivateActiveSkill(0, SkillId, {}, 0, Err)) { AddError(Err); return false; }
		uint64 BoundSrcId = 0ULL;
		uint32 BoundGen = 0U;
		if (!TestTrue(TEXT("同实例注册概率来源"), Kernel.TryRegisterCombatProbSource(ProbSpec, BoundSrcId, BoundGen, Err))) { AddError(Err); return false; }

		if (!bZero && Case != ECase::Late)
		{
			if (!TestTrue(TEXT("先发动主动技"), Kernel.TryActivateActiveSkill(0, SkillId, {}, 0, Err))) { AddError(Err); return false; }
		}

		if (Case == ECase::Unload && !Kernel.TrySetSeatLoadoutSlot(1, { EHeroKillSealCategory::Support, 0, TEXT(""), 0 }, Err)) { AddError(Err); return false; }
		const int32 Target = Case == ECase::Other ? 2 : 1;
		const auto Eff = Resolve(Kernel, FindSource(Kernel, 0, SkillId), Target);
		if (!TestTrue(TEXT("作用域限次"), Eff.IsSet() && (bZero ? Eff->bTurnLimitZeroed : Eff->Definition.LimitPerTurn == (bBonus ? 2 : 1)))) return false;
		TestEqual(TEXT("首发扣次"), FindSource(Kernel, 0, SkillId)->UsedThisTurn, bZero ? 0 : 1);
		const auto Before = HKM5R9::CaptureRngDraws(Kernel);
		const int32 HandBeforeStrike = Kernel.GetZones().GetHandCards(0).Num();
		FHKStrikeActionInput StrikeIn;
		StrikeIn.AttackerSeat = 0;
		StrikeIn.BackingCardIds = { FindCard(Kernel, 0, TEXT("CARD_STRIKE")) };
		StrikeIn.TargetSeats = { Target };
		uint64 StrikeEv = 0ULL;
		if (!TestTrue(TEXT("随后实杀命中"), Kernel.TryBeginStrike(StrikeIn, StrikeEv, Err) && DeclineAll(Kernel, Err))) { AddError(Err); return false; }

		const int32 Expected = bZero ? 0 : (bBonus ? 2 : 1);
		const auto After = HKM5R9::CaptureRngDraws(Kernel);
		TestEqual(TEXT("仅有额外额度才多抽一次"), SkillDraws(Kernel), static_cast<uint64>(Expected));
		TestTrue(TEXT("洗牌与智能流不变"), Before[0] == After[0] && Before[2] == After[2]);
		TestEqual(TEXT("目标限次实际扣次"), Kernel.GetRegistry().FindInstance(BoundSrcId)->UsedThisTurn, Expected);
		TestEqual(TEXT("自然分母"), SumFunnel(Kernel).NaturalJudgments, static_cast<int64>(Expected));
		TestEqual(TEXT("只有目标增额才摸牌"), Kernel.GetZones().GetHandCards(0).Num(), HandBeforeStrike - (bBonus ? 0 : 1));
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5DeferredWindow, "HeroKill.M5.R9.DeferredWindow", HKM5R9::Flags)
bool FHKM5DeferredWindow::RunTest(const FString& Parameters)
{
	using namespace HKLoadoutParity;
	const TCHAR* Id = TEXT("SK_R8_WAIT");
	// 依次验证正常恢复、末项嵌套、未执行终局、候选失效后重选、首项后目标死亡。
	for (int32 Mode : { 0, 1, 2, 3, 4 })
	{
		auto Skill = MakeSkill(Id, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), Mode >= 3 ? TEXT("None") : TEXT("Self"),
			9999, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		Skill.bAskBeforeRoll = true;
		Skill.Effects[0].Params.Add(TEXT("RequireTargetChoice"), FHeroKillEffectParamValue::MakeBool(true));
		if (Mode == 4) Skill.Effects.Add(MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		auto Req = HeroKillS21TestInternal::MakeBaseRequest(8840ULL, 8840ULL, { Id }, {}, { { Id, Skill } });
		auto Cfg = MakeConfig(Req, false, Mode >= 3 ? 3 : 2);
		if (Mode == 1 || Mode == 4)
		{
			FHKFlowListenerSpec Child;
			Child.Registration.OwnerSeat = Mode == 4 ? 2 : 1;
			Child.Registration.SkillId = TEXT("SK_CHILD");
			Child.Registration.HandlerId = TEXT("H_CHILD");
			Child.Registration.ListenMoment = EHKAtomicMoment::M06;
			Child.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
			Child.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
			Child.Action = EHKFlowListenerAction::SuspendConfirmOnly;
			Child.bAskConfirm = true;
			Child.Registration.bMandatory = false;
			Cfg.Listeners.Add(Child);
		}
		FHKBattleFlowKernel K;
		FString Err;
		if (!K.TryStart(Cfg, Err) || !AdvanceToSkillAsk(K, Err) || !K.SubmitDecision(Reply(K, true), Err)) { AddError(Err); return false; }
		if (!TestTrue(TEXT("真实选目标"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::LoadoutEffectTargetSelect)) return false;
		const int32 Before = K.GetZones().GetHandCards(0).Num();
		const auto R = K.GetProbabilityRuntime().GetRecords().Last();
		TestTrue(TEXT("自然成功待生效"), R.bNatural && R.bSuccess && !R.bEffectFinalized && !R.bEffectApplied);
		TestEqual(TEXT("挂起时生效计数为零"), SumFunnel(K).EffectsApplied, 0LL);
		const auto Streams = HKM5R9::CaptureRngDraws(K);
		auto Pick = Reply(K, true);
		if (Mode >= 3) TestEqual(TEXT("含第二席的原候选集"), K.GetOpenRequest().Options.Num(), 3);
		if (Mode == 3) TestTrue(TEXT("原合法候选席失效"), K.TestOnly_SetSeatAliveTransition(1, false, Err));
		Pick.ChosenTargetSeat = Mode == 4 ? INDEX_NONE : 1;
		TestFalse(TEXT("拒绝非法目标"), K.SubmitDecision(Pick, Err));
		TestTrue(TEXT("原序号与状态不变"), K.GetOpenRequest().RequestSeq == Pick.RequestSeq
			&& !K.GetProbabilityRuntime().GetRecords().Last().bEffectFinalized
			&& K.GetZones().GetHandCards(0).Num() == Before && Streams == HKM5R9::CaptureRngDraws(K));
		if (Mode == 2)
		{
			TestTrue(TEXT("挂起期间终局"), K.TestOnly_ForceMarkSeatDeadForTerminal(0, Err));
			const auto& Interrupted = K.GetProbabilityRuntime().GetRecords().Last();
			TestTrue(TEXT("未执行中止不记生效"), Interrupted.bEffectFinalized && !Interrupted.bEffectApplied && !K.HasOpenRequest());
			TestTrue(TEXT("中止只结目标失效一次"), Interrupted.FunnelPath == EHeroKillFunnelPath::NaturalSuccessTargetLost
				&& SumFunnel(K).EffectsApplied == 0 && SumFunnel(K).NaturalJudgments == 1 && Streams == HKM5R9::CaptureRngDraws(K));
			continue;
		}
		const int32 OtherBefore = K.GetZones().GetHandCards(1).Num();
		Pick.ChosenTargetSeat = Mode == 4 ? 1 : 0;
		if (!K.SubmitDecision(Pick, Err)) { AddError(Err); return false; }
		if (Mode == 1 || Mode == 4)
		{
			TestTrue(TEXT("末项摸牌子树挂起仍待结清"), K.HasOpenRequest() && !K.GetProbabilityRuntime().GetRecords()[0].bEffectFinalized);
			if (Mode == 4) TestTrue(TEXT("首项完成后目标失效"), K.TestOnly_SetSeatAliveTransition(1, false, Err));
			if (!K.SubmitDecision(Reply(K, false), Err)) { AddError(Err); return false; }
		}
		TestFalse(TEXT("重放原选择拒绝"), K.SubmitDecision(Pick, Err));
		if (Mode == 4) TestEqual(TEXT("已执行首项保留，失效后次项跳过"), K.GetZones().GetHandCards(1).Num(), OtherBefore + 1);
		else TestEqual(TEXT("恢复后摸一张"), K.GetZones().GetHandCards(0).Num(), Before + 1);
		const auto& Final = K.GetProbabilityRuntime().GetRecords()[0];
		TestTrue(TEXT("原记录唯一结清"), Final.JudgmentKey == R.JudgmentKey && Final.bEffectFinalized && Final.bEffectApplied);
		TestTrue(TEXT("不重扣不重抽"), FindSource(K, 0, Id)->UsedThisMatch == 1 && Streams == HKM5R9::CaptureRngDraws(K));
		TestEqual(TEXT("生效一次"), SumFunnel(K).EffectsApplied, 1LL);
	}
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5WindowProof, "HeroKill.M5.R9.WindowProof", HKM5R9::Flags)
bool FHKM5WindowProof::RunTest(const FString& Parameters)
{
	using namespace HKLoadoutParity;
	for (auto Moment : { EHKAtomicMoment::A02, EHKAtomicMoment::M06, EHKAtomicMoment::H08, EHKAtomicMoment::J07, EHKAtomicMoment::L01 })
	{
		const bool bTarget = Moment == EHKAtomicMoment::A02;
		const bool bMove = Moment == EHKAtomicMoment::M06;
		const bool bJudge = Moment == EHKAtomicMoment::J07;
		const bool bDying = Moment == EHKAtomicMoment::L01;
		const TCHAR* Timing = bTarget ? TEXT("A02") : bMove ? TEXT("M06") : bJudge ? TEXT("OnJudgmentFinal")
			: bDying ? TEXT("OnDying") : TEXT("AfterDealDamage");
		const FString Tag = FString(Timing) + TEXT(" ");
		const TCHAR* Id = TEXT("SK_WINDOW");
		auto Skill = MakeSkill(Id, EHeroKillSkillTriggerMode::OptionalTrigger, Timing, bTarget ? TEXT("Other") : TEXT("Self"),
			10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		Skill.bAskBeforeRoll = true;
		Skill.LimitPerTurn = 1;
		Skill.Cost.DiscardCount = Skill.CostDiscardCount = 1;
		Skill.Effects[0].Params.Add(TEXT("RequireTargetChoice"), FHeroKillEffectParamValue::MakeBool(true));
		auto Req = HeroKillS21TestInternal::MakeBaseRequest(8841ULL, 8841ULL, { Id }, {}, { { Id, Skill } });
		Req.Seat0Hero.SupportSealSlotCount = 1;
		auto Aux = MakeIntSeal(TEXT("SUP_W"), Id, EHeroKillSealModifierKind::NumericParam, EHeroKillSealModifierOp::Add, TEXT("DrawCount"), 1);
		Req.SupportSealsById.Add(Aux.SealId, Aux);
		Req.Seat0Seals = { { EHeroKillSealCategory::Support, 0, Aux.SealId, 1 } };
		FHKBattleFlowKernel K;
		FString Err;
		uint64 Ev = 0;
		if (!K.TryStart(MakeConfig(Req, true), Err)) { AddError(Tag + Err); continue; }
		if (bTarget || bMove)
		{
			FHKStrikeActionInput Strike;
			Strike.AttackerSeat = 0;
			Strike.TargetSeats = { 1 };
			Strike.BackingCardIds = { FindCard(K, 0, TEXT("CARD_STRIKE")) };
			if (!K.TryBeginStrike(Strike, Ev, Err)) { AddError(Tag + Err); continue; }
		}
		else if (bJudge)
		{
			FHKJudgmentInput J;
			J.JudgeSeat = 0;
			J.ReasonTag = TEXT("WindowProof");
			J.RequiredColor = EHeroKillCardColor::Red;
			if (!K.TryBeginJudgment(J, Ev, Err)) { AddError(Tag + Err); continue; }
		}
		else
		{
			FHKDamageInput D;
			D.SourceSeat = bDying ? 1 : 0;
			D.TargetSeat = bDying ? 0 : 1;
			D.BaseAmount = 1;
			if ((bDying && !K.TestOnly_SetSeatHp(0, 1, Err)) || !K.TryBeginDamage(D, Ev, Err)) { AddError(Tag + Err); continue; }
		}
		const auto* Src = FindSource(K, 0, Id);
		if (!TestTrue(Tag + TEXT("唯一来源与事实匹配"), Src && Src->Spec.ListenMoment == Moment && K.CountFactsByMoment(Moment) > 0
			&& IsSkillAsk(K) && K.GetOpenRequest().ResponderSeat == 0)) continue;
		const auto Instance = Src->SourceInstanceId;
		if (!K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, 0, TEXT(""), 0 }, Err)) { AddError(Tag + Err); continue; }
		const auto Hand = K.GetZones().GetHandCards(0);
		const auto Streams = HKM5R9::CaptureRngDraws(K);
		const auto Seq = K.GetOpenRequest().RequestSeq;
		if (!TestTrue(Tag + TEXT("漏付拒绝可重试"), !Hand.IsEmpty() && !K.SubmitDecision(Reply(K, true), Err)
			&& K.GetOpenRequest().RequestSeq == Seq && K.GetZones().GetHandCards(0) == Hand
			&& Streams == HKM5R9::CaptureRngDraws(K) && FindSource(K, 0, Id)->UsedThisMatch == 0)) continue;
		if (!K.SubmitDecision(Reply(K, true, { Hand[0] }), Err)) { AddError(Tag + Err); continue; }
		if (bMove && IsSkillAsk(K) && !K.SubmitDecision(Reply(K, false), Err)) { AddError(Tag + Err); continue; }
		if (!TestTrue(Tag + TEXT("支付后选目标"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::LoadoutEffectTargetSelect)) continue;
		if (!K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, 0, Aux.SealId, 1 }, Err)) { AddError(Tag + Err); continue; }
		auto Pick = Reply(K, true);
		Pick.ChosenTargetSeat = bTarget ? 1 : 0;
		const int32 Before = K.GetZones().GetHandCards(Pick.ChosenTargetSeat).Num();
		if (!K.SubmitDecision(Pick, Err)) { AddError(Tag + Err); continue; }
		TestEqual(Tag + TEXT("锁定后重装仍只摸一张"), K.GetZones().GetHandCards(Pick.ChosenTargetSeat).Num(), Before + 1);
		TestTrue(Tag + TEXT("原实例仅支付一次"), K.GetRegistry().FindInstance(Instance)->UsedThisMatch == 1
			&& K.GetZones().FindEntityCard(Hand[0])->Location.Zone == EHeroKillCardZone::DiscardPile);
		TestTrue(Tag + TEXT("确定效果三流守恒"), Streams == HKM5R9::CaptureRngDraws(K));
		TestTrue(Tag + TEXT("后继可推进"), DeclineAll(K, Err));
	}
	return !HasAnyErrors();
}
#endif
