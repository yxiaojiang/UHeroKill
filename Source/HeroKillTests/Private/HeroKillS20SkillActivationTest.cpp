// 版权与工程归属：HeroKill
// 职责：Step 20 技能发动核心 5 项（主动技取消/提交、按发动与按成功计次差异、回合/整局/新局限次重置、强制技无弹窗仅听指定时机、可选概率技放弃零损与确认流程）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS20ActTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, bool bStartInPlay = true)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = bStartInPlay;
		Cfg.Deck.DeckId = TEXT("DECK_S20A"); Cfg.Deck.Name = TEXT("S20 技能发动牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 16; ++i)
		{
			FHeroKillDeckEntry E; E.CardId = (i % 2 == 0) ? TEXT("CARD_STRIKE") : TEXT("CARD_OTHER");
			E.Suit = EHeroKillCardSuit::Heart; FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1; Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < 2; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS20ActiveSkillTest, "HeroKill.S20.ActiveSkill.CancelZeroCostAndCommitConsumes", HeroKillS20ActTests::Flags)
bool FHeroKillS20ActiveSkillTest::RunTest(const FString& Parameters)
{
	// 3A 完整覆盖：阶段外拒绝、意图设置/取消零副作用、重设与提交消耗（旧提交重放拒）、付一摸二、先计次后效果与超限拒绝。
	FHKBattleFlowStartConfig Cfg = HeroKillS20ActTests::MakeConfig(2001ULL, true);
	FHKActiveSkillSpec Act;
	Act.OwnerSeat = 0; Act.SkillId = TEXT("SK_S20_ACT"); Act.CostDiscardCount = 1; Act.DrawCount = 2; Act.LimitPerTurn = 1;
	Cfg.ActiveSkills.Add(Act);
	auto Early = Cfg;
	Early.bStartInPlayPhase = false;
	FHKBattleFlowKernel BeforePlay;
	FString Error;
	if (!TestTrue(TEXT("起始阶段开局"), BeforePlay.TryStart(Early, Error))) return false;
	const auto Hand = BeforePlay.GetZones().GetHandCards(0);
	const auto DiscardEarly = BeforePlay.GetZones().GetDiscardPile();
	const auto Ids = BeforePlay.TestOnly_GetNextIds();
	const uint64 EarlySkillDraws = BeforePlay.GetRng().GetSkillStream().GetRawDrawsConsumed();
	FHKActiveSkillIntent EarlyIntent{ 0, Act.SkillId, { Hand[0] }, 0 };
	TestFalse(TEXT("出牌前设置意图拒绝"), BeforePlay.TrySetActiveSkillIntent(EarlyIntent, Error));
	TestFalse(TEXT("出牌前设置失败不残留意图"), BeforePlay.GetActiveSkillIntent().IsSet());
	TestFalse(TEXT("出牌前拒绝发动"), BeforePlay.TryActivateActiveSkill(0, Act.SkillId, {Hand[0]}, 0, Error));
	TestEqual(TEXT("保留费用"), BeforePlay.GetZones().GetHandCards(0), Hand);
	TestEqual(TEXT("弃牌堆零变更"), BeforePlay.GetZones().GetDiscardPile(), DiscardEarly);
	TestEqual(TEXT("技能随机流零推进"), BeforePlay.GetRng().GetSkillStream().GetRawDrawsConsumed(), EarlySkillDraws);
	TestEqual(TEXT("零事件"), BeforePlay.TestOnly_GetNextIds(), Ids);
	const auto FindRegSource = [](const FHKBattleFlowKernel& Kernel, int32 Seat, const FString& SkillId) -> const FHKSourceInstance*
	{
		return Kernel.GetRegistry().GetAllInstances().FindByPredicate([Seat, &SkillId](const FHKSourceInstance& V)
		{
			return V.Spec.OwnerSeat == Seat && V.Spec.SkillId == SkillId;
		});
	};
	const auto* EarlySrc = FindRegSource(BeforePlay, 0, Act.SkillId);
	if (!TestNotNull(TEXT("出牌前来源已注册"), EarlySrc)) return false;
	TestTrue(TEXT("出牌前拒绝零计次"), EarlySrc->UsedThisTurn == 0 && EarlySrc->UsedThisMatch == 0);
	TestTrue(TEXT("进入出牌通过意图提交"), HKLoadoutParity::AdvanceToPlay(BeforePlay, Error)
		&& BeforePlay.TrySetActiveSkillIntent(EarlyIntent, Error)
		&& BeforePlay.TryCommitActiveSkillIntent(0, Error));

	// 挂接 D05 可选监听探针，在主动技摸牌中途挂起，实证“先计次后效果”与完整意图生命周期
	FHKBattleFlowStartConfig LiveCfg = Cfg;
	FHKFlowListenerSpec ProbeDraw;
	ProbeDraw.Registration.Category = EHKSourceCategory::Innate; ProbeDraw.Registration.OwnerSeat = 0;
	ProbeDraw.Registration.SkillId = TEXT("SK_S20_PROBE_DRAW"); ProbeDraw.Registration.HandlerId = TEXT("EFF_PROBE");
	ProbeDraw.Registration.ListenMoment = EHKAtomicMoment::D05;
	ProbeDraw.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
	ProbeDraw.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	ProbeDraw.Registration.bMandatory = false; ProbeDraw.bAskConfirm = true;
	ProbeDraw.Action = EHKFlowListenerAction::DrawCards; ProbeDraw.IntParam = 0;
	LiveCfg.Listeners.Add(ProbeDraw);

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(LiveCfg, Err))) return false;
	const auto Hand0 = K.GetZones().GetHandCards(0);
	const uint64 Seq0 = K.GetZones().GetLastMoveSeq();
	const auto Discard0 = K.GetZones().GetDiscardPile();
	const uint64 SkillDraws0 = K.GetRng().GetSkillStream().GetRawDrawsConsumed();
	TestFalse(TEXT("缺费设置意图拒绝"), K.TrySetActiveSkillIntent({ 0, Act.SkillId, {}, 0 }, Err));
	TestFalse(TEXT("缺费设置失败不留意图"), K.GetActiveSkillIntent().IsSet());
	TestFalse(TEXT("缺费发动拒绝且零消耗"), K.TryActivateActiveSkill(0, TEXT("SK_S20_ACT"), {}, 0, Err));
	TestEqual(TEXT("拒绝后零移牌"), K.GetZones().GetLastMoveSeq(), Seq0);
	TestEqual(TEXT("拒绝后弃牌堆不变"), K.GetZones().GetDiscardPile(), Discard0);
	TestEqual(TEXT("拒绝后零抽样"), K.GetRng().GetSkillStream().GetRawDrawsConsumed(), SkillDraws0);
	const auto* ActSrc = FindRegSource(K, 0, Act.SkillId);
	if (!TestNotNull(TEXT("主动技来源已注册"), ActSrc)) return false;
	TestTrue(TEXT("缺费拒绝零计次"), ActSrc->UsedThisTurn == 0 && ActSrc->UsedThisMatch == 0);

	const int32 CostCard = Hand0[0];
	const FHKActiveSkillIntent ValidIntent{ 0, Act.SkillId, { CostCard }, 0 };
	TestTrue(TEXT("设置主动技能意图成功"), K.TrySetActiveSkillIntent(ValidIntent, Err));
	TestTrue(TEXT("意图处于待确认态"), K.GetActiveSkillIntent().IsSet() && K.GetActiveSkillIntent()->SkillId == Act.SkillId);
	TestEqual(TEXT("仅设意图零移牌"), K.GetZones().GetLastMoveSeq(), Seq0);
	TestEqual(TEXT("仅设意图手牌不变"), K.GetZones().GetHandCards(0), Hand0);
	TestEqual(TEXT("仅设意图零计次"), ActSrc->UsedThisTurn, 0);
	TestFalse(TEXT("非持有席取消意图拒绝"), K.TryCancelActiveSkillIntent(1, Err));
	TestTrue(TEXT("跨席取消拒绝后意图保留"), K.GetActiveSkillIntent().IsSet());
	TestTrue(TEXT("本席取消主动技能意图成功"), K.TryCancelActiveSkillIntent(0, Err));
	TestFalse(TEXT("取消后意图清空"), K.GetActiveSkillIntent().IsSet());
	TestEqual(TEXT("取消后手牌零损失"), K.GetZones().GetHandCards(0), Hand0);
	TestEqual(TEXT("取消后弃牌堆零变更"), K.GetZones().GetDiscardPile(), Discard0);
	TestEqual(TEXT("取消后零移牌"), K.GetZones().GetLastMoveSeq(), Seq0);
	TestEqual(TEXT("取消后技能流零消耗"), K.GetRng().GetSkillStream().GetRawDrawsConsumed(), SkillDraws0);
	TestTrue(TEXT("取消后计次仍为 0"), ActSrc->UsedThisTurn == 0 && ActSrc->UsedThisMatch == 0);
	TestFalse(TEXT("重复取消已清空意图拒绝"), K.TryCancelActiveSkillIntent(0, Err));

	TestTrue(TEXT("重设主动技能意图"), K.TrySetActiveSkillIntent(ValidIntent, Err));
	TestTrue(TEXT("提交意图付 1 弃牌合法发动摸 2"), K.TryCommitActiveSkillIntent(0, Err));
	TestFalse(TEXT("提交后意图立即清空"), K.GetActiveSkillIntent().IsSet());
	TestTrue(TEXT("摸牌中途挂起时已先落账计次"), K.HasOpenRequest() && ActSrc->UsedThisTurn == 1 && ActSrc->UsedThisMatch == 1);
	TestTrue(TEXT("结清摸牌探针窗口"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestFalse(TEXT("全部结清无挂起"), K.HasOpenRequest());
	TestEqual(TEXT("净手牌 2 - 1 + 2 = 3"), K.GetZones().GetHandCards(0).Num(), 3);
	TestTrue(TEXT("费用实体归弃堆"), K.GetZones().GetDiscardPile().Contains(CostCard));
	TestEqual(TEXT("仅一次技能提交 S07"), K.CountFactsByMoment(EHKAtomicMoment::S07), 1);
	TestEqual(TEXT("仅一次技能结清 S08"), K.CountFactsByMoment(EHKAtomicMoment::S08), 1);
	TestEqual(TEXT("回合计次与整局限次均为 1"), ActSrc->UsedThisTurn, 1);
	TestEqual(TEXT("整局限次为 1"), ActSrc->UsedThisMatch, 1);
	TestEqual(TEXT("必发主动技零技能随机消耗"), K.GetRng().GetSkillStream().GetRawDrawsConsumed(), SkillDraws0);

	const auto HandAfterCommit = K.GetZones().GetHandCards(0);
	const auto DiscardAfterCommit = K.GetZones().GetDiscardPile();
	const uint64 SeqAfterCommit = K.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("已消费意图重放提交拒绝"), K.TryCommitActiveSkillIntent(0, Err));
	TestFalse(TEXT("本回合第 2 次超限设意图拒绝"), K.TrySetActiveSkillIntent({ 0, Act.SkillId, { HandAfterCommit[0] }, 0 }, Err));
	TestFalse(TEXT("超限设意图失败不残留"), K.GetActiveSkillIntent().IsSet());
	TestFalse(TEXT("本回合第 2 次超限直发拒绝"), K.TryActivateActiveSkill(0, TEXT("SK_S20_ACT"), { HandAfterCommit[0] }, 0, Err));
	TestEqual(TEXT("超限拒绝零移牌"), K.GetZones().GetLastMoveSeq(), SeqAfterCommit);
	TestEqual(TEXT("超限拒绝手牌不变"), K.GetZones().GetHandCards(0), HandAfterCommit);
	TestEqual(TEXT("超限拒绝弃牌堆不变"), K.GetZones().GetDiscardPile(), DiscardAfterCommit);
	TestEqual(TEXT("超限拒绝不增计次"), ActSrc->UsedThisTurn, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS20CountPolicyTest, "HeroKill.S20.CountPolicy.OnActivateVsOnSuccessDiff", HeroKillS20ActTests::Flags)
bool FHeroKillS20CountPolicyTest::RunTest(const FString& Parameters)
{
	// 1. 同窗两来源对照（OnActivate vs OnSuccess）：失败后 OnActivate 耗尽、OnSuccess 保留；成功后回合与整局计次均递增、第三次跳过、强制判定不污染自然分母
	FHeroKillSkillDefinition SkAct = HKLoadoutParity::MakeSkill(TEXT("SK_S20_ACT_POL"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 5000,
		HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	SkAct.LimitPerTurn = 1; SkAct.LimitPerMatch = 2; SkAct.Priority = 10; SkAct.CountPolicy = EHeroKillSkillCountPolicy::OnActivate;
	FHeroKillSkillDefinition SkSuc = HKLoadoutParity::MakeSkill(TEXT("SK_S20_SUC_POL"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 5000,
		HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	SkSuc.LimitPerTurn = 1; SkSuc.LimitPerMatch = 2; SkSuc.Priority = 5; SkSuc.CountPolicy = EHeroKillSkillCountPolicy::OnSuccess;

	FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(
		2002ULL, 2002ULL, { TEXT("SK_S20_ACT_POL"), TEXT("SK_S20_SUC_POL") }, {},
		{ { TEXT("SK_S20_ACT_POL"), SkAct }, { TEXT("SK_S20_SUC_POL"), SkSuc } });
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("双来源同窗开局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;

	// 首阶段开始：两个来源同窗询问，均强制失败
	if (!TestTrue(TEXT("推进至首问(OnActivate)"), HKLoadoutParity::AdvanceToSkillAsk(K, Err))) return false;
	const int32 OriginalTurnOwner = K.GetTurnOwnerSeat();
	TestEqual(TEXT("首问来源为按发动计次技能"), K.GetOpenRequest().PromptKey, SkAct.SkillId);
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Fail);
	TestTrue(TEXT("OnActivate 确认发动并强制失败"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	if (!TestTrue(TEXT("同窗紧接询问第二个来源(OnSuccess)"), K.HasOpenRequest())) return false;
	TestEqual(TEXT("同窗第二问来源为按成功计次技能"), K.GetOpenRequest().PromptKey, SkSuc.SkillId);
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Fail);
	TestTrue(TEXT("OnSuccess 确认发动并强制失败"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestFalse(TEXT("首次窗口已结清"), K.HasOpenRequest());

	const FHKSourceInstance* ActSrc = HKLoadoutParity::FindSource(K, 0, TEXT("SK_S20_ACT_POL"));
	const FHKSourceInstance* SucSrc = HKLoadoutParity::FindSource(K, 0, TEXT("SK_S20_SUC_POL"));
	TestTrue(TEXT("OnActivate 失败即扣回合与整局计次"), ActSrc && ActSrc->UsedThisTurn == 1 && ActSrc->UsedThisMatch == 1);
	TestTrue(TEXT("OnSuccess 失败零扣次"), SucSrc && SucSrc->UsedThisTurn == 0 && SucSrc->UsedThisMatch == 0);

	// 下一阶段开始：仅 OnSuccess 仍可询问，本次强制成功 -> 回合与整局计次均增至 1
	if (!TestTrue(TEXT("下一阶段仅 OnSuccess 再次询问"), HKLoadoutParity::AdvanceToSkillAsk(K, Err))) return false;
	TestEqual(TEXT("第二次询问仍在同一回合"), K.GetTurnOwnerSeat(), OriginalTurnOwner);
	TestEqual(TEXT("第二次仅询问按成功计次技能"), K.GetOpenRequest().PromptKey, SkSuc.SkillId);
	K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
	TestTrue(TEXT("OnSuccess 第二次强制成功"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestFalse(TEXT("第二次窗口已结清"), K.HasOpenRequest());
	SucSrc = HKLoadoutParity::FindSource(K, 0, TEXT("SK_S20_SUC_POL"));
	TestTrue(TEXT("OnSuccess 成功后回合与整局计次均为 1"), SucSrc && SucSrc->UsedThisTurn == 1 && SucSrc->UsedThisMatch == 1);

	// 第三阶段开始：两者本回合均已达上限，全部跳过
	const auto BeforeThirdPhase = K.GetPhase();
	const uint64 SkillDrawsBeforeThird = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
	const bool bAdvanced = BeforeThirdPhase == EHeroKillTurnPhase::Play
		? K.TryEndPlay(OriginalTurnOwner, Err) : K.TryAdvancePhase(Err);
	TestTrue(TEXT("额度耗尽后实际推进下一阶段"), bAdvanced);
	TestEqual(TEXT("第三次机会仍在同一回合"), K.GetTurnOwnerSeat(), OriginalTurnOwner);
	TestTrue(TEXT("第三次机会阶段已变化"), K.GetPhase() != BeforeThirdPhase);
	TestFalse(TEXT("本回合第三次双方均跳过无询问"), K.HasOpenRequest());
	TestEqual(TEXT("跳过未消耗技能随机流"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillDrawsBeforeThird);

	// 强制分母隔离核验：三次均为强制判定，自然分母必须为 0
	int64 TotalNatural = 0;
	int64 TotalForced = 0;
	for (const FHKProbJudgmentRecord& R : K.GetProbabilityRuntime().GetRecords())
	{
		if (R.bNatural) ++TotalNatural;
		if (R.bForced) ++TotalForced;
		FHeroKillFunnelKey Key;
		Key.SourceId = R.SourceId; Key.Level = R.Level; Key.JudgmentUnit = R.UnitLabel; Key.FinalThreshold = R.FinalThreshold;
		if (const FHeroKillFunnelCounts* FC = K.GetProbabilityRuntime().GetFunnel().Find(Key))
		{
			TestEqual(TEXT("强制来源漏斗自然分母为 0"), FC->NaturalJudgments, 0LL);
		}
	}
	TestEqual(TEXT("强制判定全部隔离不污染自然分母"), TotalNatural, 0LL);
	TestTrue(TEXT("记录到强制判定条数"), TotalForced >= 3LL);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS20LimitResetTest, "HeroKill.S20.LimitReset.TurnResetVsMatchPersistAndNewMatchReset", HeroKillS20ActTests::Flags)
bool FHeroKillS20LimitResetTest::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg; FString Err;
	FHKSourceRegistrationSpec TurnSpec;
	TurnSpec.OwnerSeat = 0; TurnSpec.SkillId = TEXT("SK_TURN_LIM"); TurnSpec.HandlerId = TEXT("EFF_A");
	TurnSpec.ListenMoment = EHKAtomicMoment::H08; TurnSpec.LimitPerTurn = 1;
	uint64 TurnId = 0ULL; uint32 Gen = 0U;
	TestTrue(TEXT("注册回合限次"), Reg.TryRegisterSource(TurnSpec, 1ULL, TurnId, Gen, Err));
	TestTrue(TEXT("消耗回合限次"), Reg.TryConsumeQuota(TurnId, Err));
	TestFalse(TEXT("耗尽拒绝"), Reg.HasAvailableQuota(TurnId));
	Reg.ResetTurnQuotas();
	TestTrue(TEXT("新回合重置恢复额度"), Reg.HasAvailableQuota(TurnId));

	FHKSourceRegistrationSpec MatchSpec = TurnSpec;
	MatchSpec.SkillId = TEXT("SK_MATCH_LIM"); MatchSpec.LimitPerTurn = 0; MatchSpec.LimitPerMatch = 1;
	uint64 MatchId = 0ULL;
	TestTrue(TEXT("注册整局限次"), Reg.TryRegisterSource(MatchSpec, 2ULL, MatchId, Gen, Err));
	TestTrue(TEXT("消耗整局限次"), Reg.TryConsumeQuota(MatchId, Err));
	Reg.ResetTurnQuotas();
	TestFalse(TEXT("跨回合整局限次不重置"), Reg.HasAvailableQuota(MatchId));
	Reg.Reset();
	TestTrue(TEXT("新局 Reset 后注册表清空"), Reg.GetAllInstances().IsEmpty());
	auto Config = HeroKillS20ActTests::MakeConfig(2006);
	FHKFlowListenerSpec Turn;
	Turn.Registration = TurnSpec;
	Turn.Registration.bMandatory = true;
	Turn.Registration.ListenMoment = EHKAtomicMoment::H08;
	Turn.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Turn.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource;
	Turn.Action = EHKFlowListenerAction::DrawCards;
	Turn.IntParam = 1;
	auto Match = Turn;
	Match.Registration.SkillId = MatchSpec.SkillId;
	Match.Registration.LimitPerTurn = 0;
	Match.Registration.LimitPerMatch = 1;
	Config.Listeners = {Turn, Match};
	FHKBattleFlowKernel Game;
	if (!TestTrue(TEXT("限次局开局"), Game.TryStart(Config, Err))) return false;
	FHKDamageInput Damage;
	Damage.SourceSeat = 0;
	Damage.TargetSeat = 1;
	Damage.BaseAmount = 1;
	Damage.Category = EHKDamageCategory::Strike;
	uint64 Root = 0;
	auto Hit = [&](){return Game.TryBeginDamage(Damage, Root, Err);};
	TestTrue(TEXT("首次发动"), Hit());
	TestEqual(TEXT("两来源摸牌"), Game.GetZones().GetHandCards(0).Num(), 4);
	TestTrue(TEXT("同回合再次受伤"), Hit());
	TestEqual(TEXT("额度耗尽无摸牌"), Game.GetZones().GetHandCards(0).Num(), 4);
	TestTrue(TEXT("回合交接"), Game.TryEndPlay(0, Err) && Game.TryAdvancePhase(Err) && Game.TryAdvancePhase(Err));
	TestTrue(TEXT("新回合触发"), Hit());
	TestEqual(TEXT("仅回合限次恢复"), Game.GetZones().GetHandCards(0).Num(), 5);
	TestTrue(TEXT("重开后两者恢复"), Game.TryStart(Config, Err) && Hit());
	TestEqual(TEXT("新局首次摸两张"), Game.GetZones().GetHandCards(0).Num(), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS20MandatoryTriggerTest, "HeroKill.S20.MandatoryTrigger.AutoExecutesWithoutPromptOnlyOnListenTiming", HeroKillS20ActTests::Flags)
bool FHeroKillS20MandatoryTriggerTest::RunTest(const FString& Parameters)
{
	// 使用配装强类型锁定技，先推进无关时点（OnPhaseStart/BeforeDraw）核零记录/零请求/零计次，再触发监听时点 AfterDealDamage。
	FHeroKillSkillDefinition LockDef = HKLoadoutParity::MakeSkill(TEXT("SK_S20_MAND"), EHeroKillSkillTriggerMode::MandatoryTrigger,
		TEXT("AfterDealDamage"), TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	LockDef.LimitPerTurn = 0;
	LockDef.CountPolicy = EHeroKillSkillCountPolicy::OnActivate;
	FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2004ULL, 2004ULL, { LockDef.SkillId }, {}, { { LockDef.SkillId, LockDef } });
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("强制技开局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
	const auto* Inst = HKLoadoutParity::FindSource(K, 0, LockDef.SkillId);
	if (!TestNotNull(TEXT("强制技来源已注册"), Inst)) return false;

	// 1. 推进无关时点（Start -> Judgment -> Draw -> Play）：绝不误触发、无记录、无弹窗、零计次。
	const int32 HandBeforeStart = K.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("推进经过无关时点至出牌阶段"), HKLoadoutParity::AdvanceToPlay(K, Err));
	TestFalse(TEXT("非监听时点不弹窗"), K.HasOpenRequest());
	TestEqual(TEXT("非监听时点无概率执行记录"), K.GetProbabilityRuntime().GetRecords().Num(), 0);
	TestFalse(TEXT("非监听时点无技能执行日志"), K.GetExecutionLog().ContainsByPredicate([](const FString& Line)
	{
		return Line.Contains(TEXT("SK_S20_MAND"));
	}));
	TestEqual(TEXT("非监听时点零计次"), Inst->UsedThisTurn, 0);
	TestEqual(TEXT("仅常规摸牌 2 张，强制技未误摸"), K.GetZones().GetHandCards(0).Num(), HandBeforeStart + Req.DrawPerTurn);

	// 2. 派发监听时点 AfterDealDamage：自动确认、不弹窗、效果生效、10000 阈值零随机流、回合计次=1。
	const int32 HandBeforeHit = K.GetZones().GetHandCards(0).Num();
	const int32 D05Before = K.CountFactsByMoment(EHKAtomicMoment::D05);
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("触发 H08 自动执行不弹窗"), K.TryBeginDamage(Dmg, Ev, Err));
	TestFalse(TEXT("强制技无弹窗"), K.HasOpenRequest());
	TestEqual(TEXT("自动摸 1 张"), K.GetZones().GetHandCards(0).Num(), HandBeforeHit + 1);
	TestEqual(TEXT("阈值 10000 不消费技能随机流"), K.GetRng().GetSkillStream().GetRawDrawsConsumed(), 0ULL);
	TestEqual(TEXT("恰派发一次技能摸牌 D05"), K.CountFactsByMoment(EHKAtomicMoment::D05), D05Before + 1);
	TestEqual(TEXT("锁定技回合计次=1"), Inst->UsedThisTurn, 1);
	const auto& Recs = K.GetProbabilityRuntime().GetRecords();
	TestTrue(TEXT("记录 1 条生效执行且不消费随机流"), Recs.Num() == 1 && Recs[0].FinalThreshold == 10000
		&& Recs[0].bSuccess && Recs[0].bEffectFinalized && Recs[0].bEffectApplied && Recs[0].SkillDrawsAfter == Recs[0].SkillDrawsBefore);
	TestTrue(TEXT("日志记录强制技来源"), K.GetExecutionLog().ContainsByPredicate([](const FString& Line)
	{
		return Line.Contains(TEXT("SK_S20_MAND"));
	}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS20OptionalProbTest, "HeroKill.S20.OptionalProbSkill.DeclineZeroLossAndConfirmFlow", HeroKillS20ActTests::Flags)
bool FHeroKillS20OptionalProbTest::RunTest(const FString& Parameters)
{
	FHeroKillSkillDefinition Sk = HKLoadoutParity::MakeSkill(TEXT("SK_S20_OPT"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 5000,
		HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Sk.Cost.DiscardCount = Sk.CostDiscardCount = 1;
	FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2005ULL, 2005ULL, { TEXT("SK_S20_OPT") }, {}, { { TEXT("SK_S20_OPT"), Sk } });
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
	const uint64 DrawsBefore = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
	const TArray<int32> HandBeforeAsk = K.GetZones().GetHandCards(0);
	if (!TestTrue(TEXT("推进至可选问"), HKLoadoutParity::AdvanceToSkillAsk(K, Err))) return false;
	TestEqual(TEXT("询问前零技能随机消耗"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), DrawsBefore);
	TestEqual(TEXT("询问席位为持有者 0"), K.GetOpenRequest().ResponderSeat, 0);
	TestTrue(TEXT("放弃可选技"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestEqual(TEXT("放弃手牌不变"), K.GetZones().GetHandCards(0), HandBeforeAsk);
	TestEqual(TEXT("放弃零技能随机消耗"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), DrawsBefore);
	TestEqual(TEXT("放弃不产生自然分母记录"), K.GetProbabilityRuntime().GetRecords().Num(), 0);
	FHeroKillFunnelKey Key5000;
	Key5000.SourceId = Sk.SkillId; Key5000.Level = 1; Key5000.JudgmentUnit = TEXT("PerCard"); Key5000.FinalThreshold = 5000;
	TestEqual(TEXT("放弃后自然触发率显示为无有效判定"), K.GetProbabilityRuntime().GetFunnel().FormatNaturalRate(Key5000), TEXT("无有效判定"));
	const auto* Inst = HKLoadoutParity::FindSource(K, 0, TEXT("SK_S20_OPT"));
	TestTrue(TEXT("放弃不记次数"), Inst && !Inst->UsedThisTurn && !Inst->UsedThisMatch);

	// 下一阶段再次确认发动成功
	if (!TestTrue(TEXT("推进至下一问"), HKLoadoutParity::AdvanceToSkillAsk(K, Err))) return false;
	const auto Missing = HKLoadoutParity::Reply(K, true);
	const auto Before = K.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("缺费拒绝"), K.SubmitDecision(Missing, Err));
	TestEqual(TEXT("缺费原号"), K.GetOpenRequest().RequestSeq, Missing.RequestSeq);
	TestEqual(TEXT("缺费无移牌"), K.GetZones().GetLastMoveSeq(), Before);
	TestEqual(TEXT("缺费不抽样"), HKLoadoutParity::SkillDraws(K), DrawsBefore);
	const int32 Cost = K.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("原号实付自然判定"), K.SubmitDecision(HKLoadoutParity::Reply(K, true, {Cost}), Err));
	TestTrue(TEXT("费用入弃堆"), K.GetZones().GetDiscardPile().Contains(Cost));
	TestTrue(TEXT("中间自然阈值真实推进技能流"), HKLoadoutParity::SkillDraws(K) > DrawsBefore);
	TestEqual(TEXT("确认后回合计次=1"), Inst->UsedThisTurn, 1);
	TestEqual(TEXT("产生 1 条执行记录"), K.GetProbabilityRuntime().GetRecords().Num(), 1);
	TestTrue(TEXT("仅一次自然判定"), K.GetProbabilityRuntime().GetRecords().Num() == 1 && K.GetProbabilityRuntime().GetRecords()[0].bNatural);
	FHKBattleFlowKernel Forced;
	Sk.Cost.DiscardCount = Sk.CostDiscardCount = 0;
	auto Free = HeroKillS21TestInternal::MakeBaseRequest(2005ULL, 2005ULL, { TEXT("SK_S20_OPT") }, {}, { { TEXT("SK_S20_OPT"), Sk } });
	if (!TestTrue(TEXT("免费确认对照"), Forced.TryStart(HKLoadoutParity::MakeConfig(Free, false), Err)
		&& HKLoadoutParity::AdvanceToSkillAsk(Forced, Err))) return false;
	Forced.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
	TestTrue(TEXT("确认发动"), Forced.SubmitDecision(HKLoadoutParity::Reply(Forced, true), Err));
	const auto& Records = Forced.GetProbabilityRuntime().GetRecords();
	TestTrue(TEXT("强制成功不进自然分母"), Records.Num() == 1 && Records[0].bSuccess && !Records[0].bNatural);
	auto& Deferred = Req.SkillsById.FindChecked(Sk.SkillId);
	Deferred.ListenTiming = TEXT("AfterDealDamage");
	Deferred.TargetRule = TEXT("Other");
	Deferred.CountPolicy = EHeroKillSkillCountPolicy::OnSuccess;
	Deferred.Effects[0].Params.Add(TEXT("RequireTargetChoice"), FHeroKillEffectParamValue::MakeBool(true));
	Deferred.BaseProbBp = 9999;
	FHKBattleFlowKernel Lost;
	if (!TestTrue(TEXT("延后选人局"), Lost.TryStart(HKLoadoutParity::MakeConfig(Req, true, 3), Err))) return false;
	FHKDamageInput LostDmg; LostDmg.SourceSeat = 0; LostDmg.TargetSeat = 1; LostDmg.BaseAmount = 1; LostDmg.Category = EHKDamageCategory::Strike;
	uint64 LostEv = 0ULL;
	if (!TestTrue(TEXT("伤后触发确认"), Lost.TryBeginDamage(LostDmg, LostEv, Err) && HKLoadoutParity::IsSkillAsk(Lost))) return false;
	const int32 Fee = Lost.GetZones().GetHandCards(0)[0];
	if (!TestTrue(TEXT("自然成功后挂起"), Lost.SubmitDecision(HKLoadoutParity::Reply(Lost, true, {Fee}), Err)
		&& Lost.GetOpenFlowRequestKind() == EHKFlowRequestKind::LoadoutEffectTargetSelect)) return false;
	// 选目标前按成功计次已落账（早于目标提交）
	const auto* UsedBeforeTarget = HKLoadoutParity::FindSource(Lost, 0, Sk.SkillId);
	TestTrue(TEXT("成功计次在选目标前已落账"), UsedBeforeTarget && UsedBeforeTarget->UsedThisTurn == 1 && UsedBeforeTarget->UsedThisMatch == 1);
	auto Pick = HKLoadoutParity::Reply(Lost, true);
	Pick.ChosenTargetSeat = 7;
	TestFalse(TEXT("非候选不得冒充目标失效"), Lost.SubmitDecision(Pick, Err));
	TestEqual(TEXT("原号保留"), Lost.GetOpenRequest().RequestSeq, Pick.RequestSeq);
	if (!TestTrue(TEXT("首位候选在判定后阵亡"), Lost.TestOnly_SetSeatAliveTransition(1, false, Err))) return false;
	// 仍有另一存活候选席 2 时，选择已阵亡的席 1 须按 M5 R9 契约拒绝并保留原号
	Pick.ChosenTargetSeat = 1;
	TestFalse(TEXT("尚有存活候选时选择阵亡席拒绝"), Lost.SubmitDecision(Pick, Err));
	TestEqual(TEXT("尚有存活候选拒绝保留原号"), Lost.GetOpenRequest().RequestSeq, Pick.RequestSeq);
	// 全部候选目标（席 1、2）均失效后，提交原候选触发目标失效结清，保留实付、抽样与计次
	if (!TestTrue(TEXT("剩余候选席 2 亦阵亡致全部候选失效"), Lost.TestOnly_SetSeatAliveTransition(2, false, Err))) return false;
	const auto Draws = HKLoadoutParity::SkillDraws(Lost);
	const auto Recipient = Lost.GetZones().GetHandCards(1);
	Pick.ChosenTargetSeat = 1;
	TestTrue(TEXT("原候选全部失效结清"), Lost.SubmitDecision(Pick, Err));
	TestEqual(TEXT("失效不获牌"), Lost.GetZones().GetHandCards(1), Recipient);
	TestEqual(TEXT("失效不重判"), HKLoadoutParity::SkillDraws(Lost), Draws);
	TestTrue(TEXT("不退费用"), Lost.GetZones().GetDiscardPile().Contains(Fee));
	const auto* Used = HKLoadoutParity::FindSource(Lost, 0, Sk.SkillId);
	TestTrue(TEXT("失效保留计次"), Used && Used->UsedThisTurn == 1 && Used->UsedThisMatch == 1);
	const auto& Roll = Lost.GetProbabilityRuntime().GetRecords();
	TestTrue(TEXT("成功未生效只结一次"), Roll.Num() == 1 && Roll[0].bSuccess && Roll[0].bEffectFinalized
		&& !Roll[0].bEffectApplied && Roll[0].FunnelPath == EHeroKillFunnelPath::NaturalSuccessTargetLost);
	TestFalse(TEXT("失效旧号不可重投"), Lost.SubmitDecision(Pick, Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillHK012RestartCleanupTest, "HeroKill.S20.HK012.RestartCleanupFromCostAndDrawWait", HeroKillS20ActTests::Flags)
bool FHeroKillHK012RestartCleanupTest::RunTest(const FString& Parameters)
{
	auto MakeWaitCfg = [](uint64 Id) -> FHKBattleFlowStartConfig
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS20ActTests::MakeConfig(Id, true);
		FHKActiveSkillSpec Act;
		Act.OwnerSeat = 0; Act.SkillId = TEXT("SK_S20_ACT"); Act.CostDiscardCount = 1; Act.DrawCount = 2; Act.LimitPerTurn = 1;
		Cfg.ActiveSkills.Add(Act);

		FHKFlowListenerSpec CostProbe;
		CostProbe.Registration.Category = EHKSourceCategory::Innate; CostProbe.Registration.OwnerSeat = 0;
		CostProbe.Registration.SkillId = TEXT("SK_012_COST_WAIT"); CostProbe.Registration.HandlerId = TEXT("EFF_PROBE");
		CostProbe.Registration.ListenMoment = EHKAtomicMoment::M02;
		CostProbe.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		CostProbe.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		CostProbe.Registration.bMandatory = false; CostProbe.bAskConfirm = true;
		CostProbe.Action = EHKFlowListenerAction::DrawCards; CostProbe.IntParam = 0;
		Cfg.Listeners.Add(CostProbe);

		FHKFlowListenerSpec DrawProbe = CostProbe;
		DrawProbe.Registration.SkillId = TEXT("SK_012_DRAW_WAIT");
		DrawProbe.Registration.ListenMoment = EHKAtomicMoment::D05;
		Cfg.Listeners.Add(DrawProbe);
		return Cfg;
	};

	auto MakeFreshCfg = [](uint64 Id) -> FHKBattleFlowStartConfig
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS20ActTests::MakeConfig(Id, false);
		FHKFlowListenerSpec StartProbe;
		StartProbe.Registration.Category = EHKSourceCategory::Innate; StartProbe.Registration.OwnerSeat = 0;
		StartProbe.Registration.SkillId = TEXT("SK_012_FRESH_ASK"); StartProbe.Registration.HandlerId = TEXT("EFF_PROBE");
		StartProbe.Registration.ListenMoment = EHKAtomicMoment::T03;
		StartProbe.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		StartProbe.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		StartProbe.Registration.bMandatory = false; StartProbe.bAskConfirm = true;
		StartProbe.Action = EHKFlowListenerAction::DrawCards; StartProbe.IntParam = 0;
		Cfg.Listeners.Add(StartProbe);
		return Cfg;
	};

	auto MakeInvalidCfg = []() -> FHKBattleFlowStartConfig
	{
		FHKBattleFlowStartConfig Bad = HeroKillS20ActTests::MakeConfig(9999ULL, false);
		Bad.Seats.SetNum(1);
		return Bad;
	};

	auto VerifyMatchFresh = [&](const TCHAR* Label, FHKBattleFlowKernel& Reused, const FHKBattleFlowStartConfig& FreshCfg)
	{
		FHKBattleFlowKernel Ref;
		FString E1, E2;
		if (!TestTrue(*FString::Printf(TEXT("%s_参考新实例开局"), Label), Ref.TryStart(FreshCfg, E1))) return false;
		TestFalse(*FString::Printf(TEXT("%s_重开后无残留续点"), Label), Reused.TestOnly_HasPendingContinuations());
		TestEqual(*FString::Printf(TEXT("%s_开局阶段一致"), Label), static_cast<int32>(Reused.GetPhase()), static_cast<int32>(Ref.GetPhase()));
		TestEqual(*FString::Printf(TEXT("%s_开局事实数一致"), Label), Reused.GetPublishedFacts().Num(), Ref.GetPublishedFacts().Num());
		TestEqual(*FString::Printf(TEXT("%s_开局审计数一致"), Label), Reused.GetAuditRecords().Num(), Ref.GetAuditRecords().Num());
		TestEqual(*FString::Printf(TEXT("%s_开局预算已用一致"), Label), Reused.GetBudget().UsedCount, Ref.GetBudget().UsedCount);
		TestEqual(*FString::Printf(TEXT("%s_开局预算预留一致"), Label), Reused.GetBudget().ReservedCount, Ref.GetBudget().ReservedCount);

		const bool bAdvReused = Reused.TryAdvancePhase(E1);
		const bool bAdvRef = Ref.TryAdvancePhase(E2);
		TestTrue(*FString::Printf(TEXT("%s_首推进未被旧续点阻断"), Label), bAdvReused && bAdvRef);
		TestEqual(*FString::Printf(TEXT("%s_首推进挂起态一致"), Label), Reused.HasOpenRequest(), Ref.HasOpenRequest());
		if (Reused.HasOpenRequest() && Ref.HasOpenRequest())
		{
			const bool bSubReused = Reused.SubmitDecision(HKLoadoutParity::Reply(Reused, false), E1);
			const bool bSubRef = Ref.SubmitDecision(HKLoadoutParity::Reply(Ref, false), E2);
			TestTrue(*FString::Printf(TEXT("%s_新局首应答未被旧故障开关封口"), Label), bSubReused && bSubRef);
		}
		TestEqual(*FString::Printf(TEXT("%s_结果状态一致"), Label), static_cast<int32>(Reused.GetOutcome()), static_cast<int32>(Ref.GetOutcome()));
		TestEqual(*FString::Printf(TEXT("%s_洗牌随机流一致"), Label), Reused.GetRng().GetShuffleStream().GetRawDrawsConsumed(), Ref.GetRng().GetShuffleStream().GetRawDrawsConsumed());
		TestEqual(*FString::Printf(TEXT("%s_技能随机流一致"), Label), Reused.GetRng().GetSkillStream().GetRawDrawsConsumed(), Ref.GetRng().GetSkillStream().GetRawDrawsConsumed());
		TestEqual(*FString::Printf(TEXT("%s_AI随机流一致"), Label), Reused.GetRng().GetAiStream().GetRawDrawsConsumed(), Ref.GetRng().GetAiStream().GetRawDrawsConsumed());
		TestEqual(*FString::Printf(TEXT("%s_预算已用一致"), Label), Reused.GetBudget().UsedCount, Ref.GetBudget().UsedCount);
		TestEqual(*FString::Printf(TEXT("%s_预算预留一致"), Label), Reused.GetBudget().ReservedCount, Ref.GetBudget().ReservedCount);
		TestEqual(*FString::Printf(TEXT("%s_事实数一致"), Label), Reused.GetPublishedFacts().Num(), Ref.GetPublishedFacts().Num());
		TestEqual(*FString::Printf(TEXT("%s_审计数一致"), Label), Reused.GetAuditRecords().Num(), Ref.GetAuditRecords().Num());
		TestEqual(*FString::Printf(TEXT("%s_席0手牌一致"), Label), Reused.GetZones().GetHandCards(0), Ref.GetZones().GetHandCards(0));
		TestEqual(*FString::Printf(TEXT("%s_席1手牌一致"), Label), Reused.GetZones().GetHandCards(1), Ref.GetZones().GetHandCards(1));
		TestEqual(*FString::Printf(TEXT("%s_牌堆一致"), Label), Reused.GetZones().GetDrawPile(), Ref.GetZones().GetDrawPile());
		TestEqual(*FString::Printf(TEXT("%s_弃牌堆一致"), Label), Reused.GetZones().GetDiscardPile(), Ref.GetZones().GetDiscardPile());
		return true;
	};

	const FHKBattleFlowStartConfig BadCfg = MakeInvalidCfg();
	const FHKBattleFlowStartConfig FreshCfg = MakeFreshCfg(20129ULL);
	FString Err;

	// 用例 A：主动技费用等待（S07 尚欠）触发非法重开（零副作用且原号可继续）
	{
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("费用等待局开局"), K.TryStart(MakeWaitCfg(20121ULL), Err))) return false;
		const int32 CostCard = K.GetZones().GetHandCards(0)[0];
		if (!TestTrue(TEXT("费用等待挂起"), K.TryActivateActiveSkill(0, TEXT("SK_S20_ACT"), { CostCard }, 0, Err) && K.HasOpenRequest())) return false;
		TestEqual(TEXT("费用等待时 S07 尚欠"), K.CountFactsByMoment(EHKAtomicMoment::S07), 0);
		const uint64 SavedBattleId = K.GetBattleId();
		const uint64 SavedReqSeq = K.GetOpenRequest().RequestSeq;
		const int32 SavedFacts = K.GetPublishedFacts().Num();
		const int32 SavedAudits = K.GetAuditRecords().Num();
		const auto SavedIds = K.TestOnly_GetNextIds();
		const auto SavedHand = K.GetZones().GetHandCards(0);
		const FHKFlowDecisionSubmission SavedReply = HKLoadoutParity::Reply(K, false);

		TestFalse(TEXT("费用等待期间非法重开拒绝"), K.TryStart(BadCfg, Err));
		TestEqual(TEXT("非法重开保留旧局ID"), K.GetBattleId(), SavedBattleId);
		TestEqual(TEXT("非法重开保留原请求号"), K.GetOpenRequest().RequestSeq, SavedReqSeq);
		TestEqual(TEXT("非法重开事实零变动"), K.GetPublishedFacts().Num(), SavedFacts);
		TestEqual(TEXT("非法重开审计零变动"), K.GetAuditRecords().Num(), SavedAudits);
		TestEqual(TEXT("非法重开编号零变动"), K.TestOnly_GetNextIds(), SavedIds);
		TestEqual(TEXT("非法重开手牌零变动"), K.GetZones().GetHandCards(0), SavedHand);
		TestTrue(TEXT("非法重开后续点仍在"), K.TestOnly_HasPendingContinuations());
		TestTrue(TEXT("非法重开后原号继续提交费用监听"), K.SubmitDecision(SavedReply, Err));
		TestTrue(TEXT("随后挂起至摸后监听并可完成"), K.HasOpenRequest() && K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestTrue(TEXT("完整结清 S07=1 S08=1"), K.CountFactsByMoment(EHKAtomicMoment::S07) == 1 && K.CountFactsByMoment(EHKAtomicMoment::S08) == 1);
	}

	// 用例 B：主动技费用等待（S07 尚欠）触发合法重开（拒旧问、清故障开关、与全新实例一致）
	{
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("费用等待合法重开前开局"), K.TryStart(MakeWaitCfg(20122ULL), Err))) return false;
		const int32 CostCard = K.GetZones().GetHandCards(0)[0];
		if (!TestTrue(TEXT("费用等待挂起B"), K.TryActivateActiveSkill(0, TEXT("SK_S20_ACT"), { CostCard }, 0, Err) && K.HasOpenRequest())) return false;
		const FHKFlowDecisionSubmission OldReply = HKLoadoutParity::Reply(K, false);
		K.TestOnly_SetFailAfterDecisionCommit(true);
		if (!TestTrue(TEXT("费用等待合法重开成功"), K.TryStart(FreshCfg, Err))) return false;
		TestFalse(TEXT("重开后旧请求被拒绝"), K.SubmitDecision(OldReply, Err));
		if (!VerifyMatchFresh(TEXT("费用等待合法重开"), K, FreshCfg)) return false;
	}

	// 用例 C：主动技摸后等待（S07 已发、S08 尚欠）触发非法重开（零副作用且原号可继续）
	{
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("摸后等待局开局"), K.TryStart(MakeWaitCfg(20123ULL), Err))) return false;
		const int32 CostCard = K.GetZones().GetHandCards(0)[0];
		if (!TestTrue(TEXT("进入费用等待C"), K.TryActivateActiveSkill(0, TEXT("SK_S20_ACT"), { CostCard }, 0, Err) && K.HasOpenRequest())) return false;
		if (!TestTrue(TEXT("跳过费用等待进入摸后等待C"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && K.HasOpenRequest())) return false;
		TestTrue(TEXT("摸后等待时 S07 已发且 S08 尚欠"), K.CountFactsByMoment(EHKAtomicMoment::S07) == 1 && K.CountFactsByMoment(EHKAtomicMoment::S08) == 0);
		const uint64 SavedBattleId = K.GetBattleId();
		const uint64 SavedReqSeq = K.GetOpenRequest().RequestSeq;
		const int32 SavedFacts = K.GetPublishedFacts().Num();
		const int32 SavedAudits = K.GetAuditRecords().Num();
		const auto SavedIds = K.TestOnly_GetNextIds();
		const FHKFlowDecisionSubmission SavedReply = HKLoadoutParity::Reply(K, false);

		TestFalse(TEXT("摸后等待期间非法重开拒绝"), K.TryStart(BadCfg, Err));
		TestEqual(TEXT("摸后非法重开保留旧局ID"), K.GetBattleId(), SavedBattleId);
		TestEqual(TEXT("摸后非法重开保留原请求号"), K.GetOpenRequest().RequestSeq, SavedReqSeq);
		TestEqual(TEXT("摸后非法重开事实零变动"), K.GetPublishedFacts().Num(), SavedFacts);
		TestEqual(TEXT("摸后非法重开审计零变动"), K.GetAuditRecords().Num(), SavedAudits);
		TestEqual(TEXT("摸后非法重开编号零变动"), K.TestOnly_GetNextIds(), SavedIds);
		TestTrue(TEXT("摸后非法重开后原号可继续完成"), K.SubmitDecision(SavedReply, Err) && !K.HasOpenRequest());
		TestEqual(TEXT("摸后继续完成后 S08=1"), K.CountFactsByMoment(EHKAtomicMoment::S08), 1);
	}

	// 用例 D：主动技摸后等待（S07 已发、S08 尚欠）触发合法重开（拒旧问、清故障开关、与全新实例一致）
	{
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("摸后等待合法重开前开局"), K.TryStart(MakeWaitCfg(20124ULL), Err))) return false;
		const int32 CostCard = K.GetZones().GetHandCards(0)[0];
		if (!TestTrue(TEXT("进入费用等待D"), K.TryActivateActiveSkill(0, TEXT("SK_S20_ACT"), { CostCard }, 0, Err) && K.HasOpenRequest())) return false;
		if (!TestTrue(TEXT("进入摸后等待D"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err) && K.HasOpenRequest())) return false;
		const FHKFlowDecisionSubmission OldReply = HKLoadoutParity::Reply(K, false);
		K.TestOnly_SetFailAfterDecisionCommit(true);
		if (!TestTrue(TEXT("摸后等待合法重开成功"), K.TryStart(FreshCfg, Err))) return false;
		TestFalse(TEXT("摸后重开后旧请求被拒绝"), K.SubmitDecision(OldReply, Err));
		if (!VerifyMatchFresh(TEXT("摸后等待合法重开"), K, FreshCfg)) return false;
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
