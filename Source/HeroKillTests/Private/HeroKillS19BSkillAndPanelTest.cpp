// 版权与工程归属：HeroKill
// 职责：Step 19B 强类型技能 JSON 与实时双点重验（M6 等价切流至 FHKBattleFlowKernel + FHKSourceRegistry）及 BuildPanelLocalHostGuard 本机回环 Host 守卫。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、Kernel/HKSourceRegistry.h、StaticData/HeroKillGameDataStore.h。
// 生命周期边界：纯内存无头回归 + 本机回环测试，BuildPanelLocalHostGuard 四项 Host 断言（200/200/403/403）原样保留。

#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Kernel/HKSourceRegistry.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "StaticData/HeroKillGameDataStore.h"
#include "Misc/Guid.h"
#include "HeroKillLoadoutParityFixture.h"

namespace HeroKillS09TestInternal
{
	bool CopyDemoBatch(const FString& TempRootDir);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19BSkillJsonAndRecheckTest,
	"HeroKill.S19B.Skill.StronglyTypedJsonAndRealtimeTwoPointRecheck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS19BSkillJsonAndRecheckTest::RunTest(const FString& Parameters)
{
	// 1. 强类型技能 JSON 装载验证
	FHeroKillGameDataStore Store;
	const FHeroKillDataLoadResult Loaded = Store.ReloadDefaultDemoBatch();
	if (!TestTrue(TEXT("默认演示批次应装载成功"), Loaded.bSuccess && Loaded.Snapshot.IsValid())) return false;
	TestTrue(TEXT("演示技能表非空"), !Loaded.Snapshot->SkillsById.IsEmpty());
	const FHeroKillSkillDefinition* ConvertSkill = Loaded.Snapshot->SkillsById.Find(TEXT("SKILL_DEMO_CONVERT_STRIKE"));
	TestNotNull(TEXT("应存在 SKILL_DEMO_CONVERT_STRIKE"), ConvertSkill);
	if (ConvertSkill != nullptr)
	{
		TestTrue(TEXT("演武化杀应启用颜色费用门槛"), ConvertSkill->Cost.bHasRequiredColor);
		TestEqual(TEXT("演武化杀颜色要求应为 Red"), ConvertSkill->Cost.RequiredColor, EHeroKillCardColor::Red);
		TestEqual(TEXT("演武化杀强类型效果数量应为 1"), ConvertSkill->Effects.Num(), 1);
	}
	const FString Root = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("S19B"), FGuid::NewGuid().ToString());
	if (!TestTrue(TEXT("复制演示批次"), HeroKillS09TestInternal::CopyDemoBatch(Root))) return false;
	const FString Path = FPaths::Combine(Root, TEXT("Skills/demo_skills.json"));
	FString Raw;
	if (!TestTrue(TEXT("读取技能原文"), FFileHelper::LoadFileToString(Raw, *Path))) return false;
	const TPair<FString, FString> Cases[] = {
		{TEXT("{ \"CardCount\": 1, \"RequiredColor\": \"Red\" }"), TEXT("123")},
		{TEXT("\"DiscardCount\": 1"), TEXT("\"DiscardCount\": -1")},
		{TEXT("\"RequiredColor\": \"Red\""), TEXT("\"RequiredColor\": \"Green\"")},
		{TEXT("\"DrawCount\": 2"), TEXT("\"DrawCount\": [2]")},
		{TEXT("\"DiscardCount\": 1"), TEXT("\"CardCount\": 2147483647, \"DiscardCount\": 1")}
	};
	for (const auto& Case : Cases)
	{
		const FString Invalid = Raw.Replace(*Case.Key, *Case.Value);
		if (!TestTrue(TEXT("替换并写入临时技能"), Invalid != Raw && FFileHelper::SaveStringToFile(Invalid, *Path))) return false;
		const FHeroKillDataLoadResult NegRes = Store.ReloadBatch(Root, FHeroKillDataBatchRequest());
		TestFalse(TEXT("非法技能整批拒载"), NegRes.bSuccess);
		TestTrue(TEXT("非法技能拒载应产出结构化诊断"), NegRes.Diagnostics.Num() > 0);
		TestTrue(TEXT("原快照保持"), Store.GetActiveSnapshot().Get() == Loaded.Snapshot.Get());
	}
	TestTrue(TEXT("清理临时批次"), IFileManager::Get().DeleteDirectory(*Root, false, true));

	// 2. 新内核实时双点重验：拆装备、禁用、阵亡后均零副作用跳过且不耗次
	FHKSourceRegistry Reg;
	FString Error;
	FHKSourceRegistrationSpec Spec;
	Spec.OwnerSeat = 0; Spec.Category = EHKSourceCategory::Innate; Spec.SkillId = TEXT("SK_S19B_RECHECK"); Spec.HandlerId = TEXT("EFF_DRAW_CARDS");
	Spec.ListenMoment = EHKAtomicMoment::H08; Spec.SubscriptionRelation = EHKSubscriptionRelation::AnySeat; Spec.LimitPerTurn = 1;
	uint64 SId = 0ULL; uint32 SGen = 0U;
	TestTrue(TEXT("来源注册"), Reg.TryRegisterSource(Spec, 1ULL, SId, SGen, Error));

	FHKAtomicFactRecord Fact;
	Fact.FactId = 1ULL; Fact.Moment = EHKAtomicMoment::H08; Fact.CommitSeq = 2ULL;
	Fact.Participants.ActorSeat = 0; Fact.Participants.OriginalSourceSeat = 0; Fact.Participants.FinalDamagedSeat = 1;
	TArray<FHKCandidateEntry> Cands;
	TArray<FHKCandidateExclusion> Excl;
	Reg.CollectCandidates(Fact, 2, Cands, Excl);
	TestEqual(TEXT("正常状态入队 1 条"), Cands.Num(), 1);

	bool bChanged = false, bRestored = false;
	TestTrue(TEXT("封锁后重验应跳过"), Reg.TryAddDisableToken(SId, TEXT("Disabled"), bChanged, Error));
	Cands.Reset(); Excl.Reset(); Fact.CommitSeq = 3ULL;
	Reg.CollectCandidates(Fact, 2, Cands, Excl);
	TestEqual(TEXT("禁用后零候选"), Cands.Num(), 0);
	TestEqual(TEXT("禁用跳过零耗次"), Reg.FindInstance(SId)->UsedThisTurn, 0);

	TestTrue(TEXT("解封恢复"), Reg.TryRemoveDisableToken(SId, TEXT("Disabled"), bRestored, Error));
	Reg.MarkOwnerDead(0, 4ULL);
	Cands.Reset(); Excl.Reset(); Fact.CommitSeq = 5ULL;
	Reg.CollectCandidates(Fact, 2, Cands, Excl);
	TestEqual(TEXT("持有者阵亡后零候选"), Cands.Num(), 0);
	TestEqual(TEXT("阵亡跳过零耗次"), Reg.FindInstance(SId)->UsedThisTurn, 0);
	for (bool bAtConfirm : {false, true})
	{
		auto Pending = HKLoadoutParity::MakeSkill(TEXT("SK_RECHECK"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"),
			TEXT("Self"), 5000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 2));
		Pending.Cost.DiscardCount = Pending.CostDiscardCount = 1;
		Pending.Priority = 10;
		auto Gate = HKLoadoutParity::MakeSkill(TEXT("SK_GATE"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"),
			TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		Gate.Priority = 20;
		auto Tail = Gate;
		Tail.SkillId = TEXT("SK_CONTINUE");
		Tail.Priority = 1;
		Tail.bAskBeforeRoll = false;
		auto Req = HeroKillS21TestInternal::MakeBaseRequest(19070, 19070, {Gate.SkillId, Pending.SkillId, Tail.SkillId}, {},
			{{Gate.SkillId, Gate}, {Pending.SkillId, Pending}, {Tail.SkillId, Tail}});
		FHKBattleFlowKernel Live;
		if (!TestTrue(TEXT("双点重验开局"), Live.TryStart(HKLoadoutParity::MakeConfig(Req, false), Error)
			&& HKLoadoutParity::AdvanceToSkillAsk(Live, Error))) return false;
		if (!TestEqual(TEXT("先在高优先来源挂起"), Live.GetOpenRequest().PromptKey, Gate.SkillId)) return false;
		if (bAtConfirm && !TestTrue(TEXT("进入带费确认"), Live.SubmitDecision(HKLoadoutParity::Reply(Live, false), Error)
			&& Live.GetOpenRequest().PromptKey == Pending.SkillId)) return false;
		const auto* Source = HKLoadoutParity::FindSource(Live, 0, Pending.SkillId);
		if (!TestNotNull(TEXT("来源仍在"), Source)) return false;
		const auto Hand = Live.GetZones().GetHandCards(0);
		const auto Rng = HKLoadoutParity::SkillDraws(Live);
		if (!TestTrue(TEXT("队列内或确认后禁用"), Live.TryDisableSourceByToken(Source->SourceInstanceId, TEXT("LOCK"), Error))) return false;
		auto Answer = bAtConfirm ? HKLoadoutParity::Reply(Live, true, {Hand[0]}) : HKLoadoutParity::Reply(Live, false);
		if (!TestTrue(TEXT("重验后继续同窗"), Live.SubmitDecision(Answer, Error))) return false;
		TestTrue(TEXT("带费来源未扣次"), !Source->UsedThisTurn && !Source->UsedThisMatch);
		TestEqual(TEXT("带费来源没有抽样"), HKLoadoutParity::SkillDraws(Live), Rng);
		TestTrue(TEXT("保留费用，尾项正常摸一"), Live.GetZones().GetHandCards(0).Contains(Hand[0])
			&& Live.GetZones().GetHandCards(0).Num() == Hand.Num() + 1);
		TestTrue(TEXT("跳过原因包含封锁及来源"), Live.GetExecutionLog().ContainsByPredicate([](const auto& Line)
		{
			return Line.Contains(TEXT("SK_RECHECK")) && Line.Contains(TEXT("封锁"));
		}));
	}
	// 3. 出队与确认两点重验：费用不足与回合计次耗尽均零抽样、零扣次跳过且尾项继续
	for (bool bAtConfirm : {false, true})
	{
		auto CostSk = HKLoadoutParity::MakeSkill(TEXT("SK_COST_RECHECK"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"),
			TEXT("Self"), 5000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 2));
		CostSk.Cost.DiscardCount = CostSk.CostDiscardCount = 1;
		CostSk.Priority = 10;
		auto Gate = HKLoadoutParity::MakeSkill(TEXT("SK_COST_GATE"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"),
			TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		Gate.Priority = 20;
		auto Tail = HKLoadoutParity::MakeSkill(TEXT("SK_COST_TAIL"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"),
			TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1));
		Tail.Priority = 1;
		Tail.bAskBeforeRoll = false;
		auto Req = HeroKillS21TestInternal::MakeBaseRequest(19075 + bAtConfirm, 19075 + bAtConfirm, {Gate.SkillId, CostSk.SkillId, Tail.SkillId}, {},
			{{Gate.SkillId, Gate}, {CostSk.SkillId, CostSk}, {Tail.SkillId, Tail}});
		Req.Seat0Hero.InitialHp = 3;
		FHKBattleFlowKernel Live;
		if (!TestTrue(TEXT("缺费重验局开局"), Live.TryStart(HKLoadoutParity::MakeConfig(Req, false), Error)
			&& HKLoadoutParity::AdvanceToSkillAsk(Live, Error))) return false;
		if (bAtConfirm && !TestTrue(TEXT("进入带费确认"), Live.SubmitDecision(HKLoadoutParity::Reply(Live, false), Error)
			&& Live.GetOpenRequest().PromptKey == CostSk.SkillId)) return false;
		const auto* Source = HKLoadoutParity::FindSource(Live, 0, CostSk.SkillId);
		if (!TestNotNull(TEXT("缺费来源在位"), Source)) return false;
		const uint64 RngBefore = HKLoadoutParity::SkillDraws(Live);
		const TArray<int32> SnapHand = Live.GetZones().GetHandCards(0);
		for (int32 CId : SnapHand)
		{
			TestTrue(TEXT("挂起中清空席 0 手牌模拟费用不足"), Live.TestOnly_MoveCardDirect(CId, FHeroKillCardLocation::MakeDiscardPile(), Error));
		}
		if (bAtConfirm)
		{
			// 确认点提交已离手牌拒绝并保持原号，随后放弃后尾项正常回复 1 血
			const uint64 SeqBefore = Live.GetOpenRequest().RequestSeq;
			TestFalse(TEXT("确认点费用不足拒绝提交"), Live.SubmitDecision(HKLoadoutParity::Reply(Live, true, {SnapHand[0]}), Error));
			TestEqual(TEXT("确认点缺费保留原号"), Live.GetOpenRequest().RequestSeq, SeqBefore);
			TestTrue(TEXT("放弃后尾项继续回复 1 血"), Live.SubmitDecision(HKLoadoutParity::Reply(Live, false), Error));
		}
		else
		{
			// 出队点费用不足应零抽样跳过，尾项继续回复 1 血且不再挂起带费确认
			TestTrue(TEXT("放弃门闸后出队跳过缺费项"), Live.SubmitDecision(HKLoadoutParity::Reply(Live, false), Error));
			TestFalse(TEXT("出队缺费不再挂起带费确认"), Live.HasOpenRequest());
		}
		TestEqual(TEXT("缺费来源零计次"), Source->UsedThisTurn, 0);
		TestEqual(TEXT("缺费来源零抽样"), HKLoadoutParity::SkillDraws(Live), RngBefore);
		TestEqual(TEXT("尾项回复至 4 血"), Live.FindPlayer(0)->CurrentHp, 4);
	}
	{
		auto LimitSk = HKLoadoutParity::MakeSkill(TEXT("SK_LIMIT_RECHECK"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"),
			TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		LimitSk.LimitPerTurn = 1;
		auto Req = HeroKillS21TestInternal::MakeBaseRequest(19078, 19078, {LimitSk.SkillId}, {}, {{LimitSk.SkillId, LimitSk}});
		FHKBattleFlowKernel Lim;
		if (!TestTrue(TEXT("限次重验局开局"), Lim.TryStart(HKLoadoutParity::MakeConfig(Req, false), Error)
			&& HKLoadoutParity::AdvanceToSkillAsk(Lim, Error))) return false;
		const auto* Source = HKLoadoutParity::FindSource(Lim, 0, LimitSk.SkillId);
		if (!TestNotNull(TEXT("限次来源在位"), Source)) return false;
		Lim.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		TestTrue(TEXT("首次确认耗尽回合计次"), Lim.SubmitDecision(HKLoadoutParity::Reply(Lim, true), Error));
		TestEqual(TEXT("回合计次=1"), Source->UsedThisTurn, 1);
		const uint64 RngAfter = HKLoadoutParity::SkillDraws(Lim);
		// 同回合进入下一阶段：额度已耗尽不再挂起、零抽样、不超额扣次
		TestTrue(TEXT("同回合推进下一阶段不再询问"), Lim.TryAdvancePhase(Error) && !Lim.HasOpenRequest());
		TestEqual(TEXT("耗尽跳过零抽样"), HKLoadoutParity::SkillDraws(Lim), RngAfter);
		TestEqual(TEXT("耗尽不超额扣次"), Source->UsedThisTurn, 1);
	}
	// 4. 补齐原例 70 双点重验全条件：费用溢出、未绑定自带、颜色不足、卸装、实局死亡、整局限次与零值不限
	{
		// 4A. 费用合计溢出（CardCount=MAX_int32, DiscardCount=1）与未绑定自带技在实局均零消耗跳过，同窗尾项正常生效
		auto OverflowSk = HKLoadoutParity::MakeSkill(TEXT("SK_COST_OVERFLOW"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"),
			TEXT("Self"), 5000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		OverflowSk.Cost.CardCount = MAX_int32;
		OverflowSk.Cost.DiscardCount = 1;
		OverflowSk.Priority = 20;
		auto UnboundSk = HKLoadoutParity::MakeSkill(TEXT("SK_UNBOUND_INNATE"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"),
			TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		UnboundSk.Priority = 15;
		auto TailSk = HKLoadoutParity::MakeSkill(TEXT("SK_OVERFLOW_TAIL"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"),
			TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		TailSk.Priority = 1;
		TailSk.LimitPerTurn = 1;
		TailSk.bAskBeforeRoll = false;
		// 刻意不将 SK_UNBOUND_INNATE 写入英雄 InnateSkillIds，验证未绑定来源不会注册也不触发
		auto ReqOv = HeroKillS21TestInternal::MakeBaseRequest(19081, 19081, {OverflowSk.SkillId, TailSk.SkillId}, {},
			{{OverflowSk.SkillId, OverflowSk}, {UnboundSk.SkillId, UnboundSk}, {TailSk.SkillId, TailSk}});
		FHKBattleFlowKernel Ov;
		if (!TestTrue(TEXT("溢出与未绑定局开局"), Ov.TryStart(HKLoadoutParity::MakeConfig(ReqOv, false), Error))) return false;
		TestNull(TEXT("未绑定自带技未注册"), HKLoadoutParity::FindSource(Ov, 0, UnboundSk.SkillId));
		const auto* OvSrc = HKLoadoutParity::FindSource(Ov, 0, OverflowSk.SkillId);
		const auto* TailOvSrc = HKLoadoutParity::FindSource(Ov, 0, TailSk.SkillId);
		if (!TestTrue(TEXT("溢出技与尾项已注册"), OvSrc != nullptr && TailOvSrc != nullptr)) return false;
		const uint64 RngOv = HKLoadoutParity::SkillDraws(Ov);
		const int32 HandOv = Ov.GetZones().GetHandCards(0).Num();
		// OnPhaseStart 映射至 T04：推进至出牌阶段期间常规摸 2 张 + 尾项（限次 1）摸 1 张，溢出技零耗次零抽样跳过
		TestTrue(TEXT("推进经过 T04 至出牌跳过溢出技且尾项正常摸 1"), HKLoadoutParity::AdvanceToPlay(Ov, Error) && !Ov.HasOpenRequest());
		TestEqual(TEXT("溢出技零计次"), OvSrc->UsedThisTurn, 0);
		TestEqual(TEXT("溢出技零抽样"), HKLoadoutParity::SkillDraws(Ov), RngOv);
		TestEqual(TEXT("尾项恰触发 1 次"), TailOvSrc->UsedThisTurn, 1);
		TestEqual(TEXT("常规摸 2 + 尾项摸 1 生效"), Ov.GetZones().GetHandCards(0).Num(), HandOv + ReqOv.DrawPerTurn + 1);
	}
	{
		// 4B. 颜色费用不足：出队时持有红牌通过，确认前移走唯一红牌（仍留黑牌）后确认点拒绝/跳过零耗次零抽样，尾项继续
		auto ColorSk = HKLoadoutParity::MakeSkill(TEXT("SK_COLOR_RECHECK"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"),
			TEXT("Self"), 5000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 2));
		ColorSk.Cost.DiscardCount = ColorSk.CostDiscardCount = 1;
		ColorSk.Cost.bHasRequiredColor = true;
		ColorSk.Cost.RequiredColor = EHeroKillCardColor::Red;
		ColorSk.Priority = 10;
		auto TailC = HKLoadoutParity::MakeSkill(TEXT("SK_COLOR_TAIL"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"),
			TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		TailC.Priority = 1;
		TailC.bAskBeforeRoll = false;
		auto ReqC = HeroKillS21TestInternal::MakeBaseRequest(19082, 19082, {ColorSk.SkillId, TailC.SkillId}, {},
			{{ColorSk.SkillId, ColorSk}, {TailC.SkillId, TailC}});
		FHKBattleFlowStartConfig CfgC = HKLoadoutParity::MakeConfig(ReqC, false);
		for (auto& Entry : CfgC.Deck.Entries) { Entry.Suit = EHeroKillCardSuit::Spade; }
		CfgC.Deck.Entries[0].Suit = EHeroKillCardSuit::Heart; // 席 0 唯一红牌
		FHKBattleFlowKernel Col;
		if (!TestTrue(TEXT("颜色重验局开局"), Col.TryStart(CfgC, Error) && HKLoadoutParity::AdvanceToSkillAsk(Col, Error))) return false;
		TestEqual(TEXT("持红牌出队通过进入确认"), Col.GetOpenRequest().PromptKey, ColorSk.SkillId);
		const TArray<int32> HandC = Col.GetZones().GetHandCards(0);
		const int32 RedCard = HandC[0];
		const int32 BlackCard = HandC[1];
		TestTrue(TEXT("确认前移走唯一红牌"), Col.TestOnly_MoveCardDirect(RedCard, FHeroKillCardLocation::MakeDiscardPile(), Error));
		const int32 HandAfterRemove = Col.GetZones().GetHandCards(0).Num();
		const uint64 SeqC = Col.GetOpenRequest().RequestSeq;
		const uint64 RngC = HKLoadoutParity::SkillDraws(Col);
		const uint64 MoveSeqC = Col.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("无红牌时提交黑牌被颜色费用预检拒绝"), Col.SubmitDecision(HKLoadoutParity::Reply(Col, true, {BlackCard}), Error));
		TestEqual(TEXT("颜色不足拒绝保留原号"), Col.GetOpenRequest().RequestSeq, SeqC);
		TestEqual(TEXT("颜色不足拒绝零移牌"), Col.GetZones().GetLastMoveSeq(), MoveSeqC);
		TestEqual(TEXT("颜色不足拒绝零抽样"), HKLoadoutParity::SkillDraws(Col), RngC);
		TestTrue(TEXT("放弃后尾项正常摸 1"), Col.SubmitDecision(HKLoadoutParity::Reply(Col, false), Error));
		const auto* ColSrc = HKLoadoutParity::FindSource(Col, 0, ColorSk.SkillId);
		TestTrue(TEXT("颜色不足来源零计次"), ColSrc && ColSrc->UsedThisTurn == 0 && ColSrc->UsedThisMatch == 0);
		TestEqual(TEXT("黑牌留手且尾项摸 1 后手牌 +1"), Col.GetZones().GetHandCards(0).Num(), HandAfterRemove + 1);
	}
	{
		// 4C. 装备来源离区双点重验：装武器进入确认，确认前拆武器则确认点以来源不在位跳过且尾项正常继续
		FHKBattleFlowStartConfig EqCfg;
		EqCfg.BattleId = 19083ULL; EqCfg.BattleSeed = 19083ULL; EqCfg.FirstActiveSeat = 0;
		EqCfg.OpeningCardsPerSeat = 2; EqCfg.bStartInPlayPhase = true;
		EqCfg.Deck.DeckId = TEXT("DECK_S19B_EQ"); EqCfg.Deck.Name = TEXT("装备重验"); EqCfg.Deck.Version = TEXT("1.0");
		EqCfg.Deck.bShuffle = false; EqCfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 10; ++i)
		{
			FHeroKillDeckEntry E; E.CardId = (i == 0) ? TEXT("CARD_EQ_W") : TEXT("CARD_OTHER");
			E.Suit = EHeroKillCardSuit::Club; FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1; EqCfg.Deck.Entries.Add(E); ++EqCfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < 2; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; EqCfg.Seats.Add(Seat);
		}
		FHKCardEquipRuleInfo WepInfo; WepInfo.bIsEquipment = true; WepInfo.Slot = EHeroKillEquipmentSlot::Weapon; WepInfo.AttackRange = 2;
		EqCfg.EquipRulesByCardId.Add(TEXT("CARD_EQ_W"), WepInfo);
		FHKFlowListenerSpec EqL;
		EqL.Registration.Category = EHKSourceCategory::Equipment; EqL.Registration.OwnerSeat = 0;
		EqL.Registration.SkillId = TEXT("SK_EQ_RECHECK"); EqL.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
		EqL.Registration.ListenMoment = EHKAtomicMoment::H08;
		EqL.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource;
		EqL.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		EqL.Registration.Priority = 10; EqL.bAskConfirm = true; EqL.Action = EHKFlowListenerAction::DrawCards; EqL.IntParam = 2;
		FHKFlowListenerSpec TailL = EqL;
		TailL.Registration.Category = EHKSourceCategory::Innate; TailL.Registration.SkillId = TEXT("SK_EQ_TAIL");
		TailL.Registration.Priority = 1; TailL.Registration.bMandatory = true;
		TailL.bAskConfirm = false; TailL.IntParam = 1;
		EqCfg.EquipListenersByCardId.Add(TEXT("CARD_EQ_W"), { EqL });
		EqCfg.Listeners = { TailL };
		FHKBattleFlowKernel EqK;
		if (!TestTrue(TEXT("装备重验局开局"), EqK.TryStart(EqCfg, Error))) return false;
		const int32 WepCard = EqK.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("正式装备武器"), EqK.TryPlayEquipment(0, WepCard, Error));
		const int32 HandBeforeEq = EqK.GetZones().GetHandCards(0).Num();
		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("伤后触发装备技确认"), EqK.TryBeginDamage(Dmg, Ev, Error) && EqK.GetOpenRequest().PromptKey == TEXT("SK_EQ_RECHECK"))) return false;
		const FHKSourceInstance* EqSrc = EqK.GetRegistry().GetAllInstances().FindByPredicate([](const FHKSourceInstance& V)
		{
			return V.Spec.SkillId == TEXT("SK_EQ_RECHECK");
		});
		const uint64 EqSrcId = EqSrc ? EqSrc->SourceInstanceId : 0ULL;
		const uint64 RngEq = HKLoadoutParity::SkillDraws(EqK);
		TestTrue(TEXT("确认前拆掉装备使来源离区"), EqK.TestOnly_MoveCardDirect(WepCard, FHeroKillCardLocation::MakeDiscardPile(), Error));
		TestTrue(TEXT("确认点因装备离区跳过并放行尾项"), EqK.SubmitDecision(HKLoadoutParity::Reply(EqK, true), Error));
		const FHKSourceInstance* EqSrcAfter = EqK.GetRegistry().FindInstance(EqSrcId);
		TestTrue(TEXT("装备离区跳过零计次"), EqSrcAfter && !EqSrcAfter->bActive && EqSrcAfter->UsedThisTurn == 0);
		TestEqual(TEXT("装备离区跳过零抽样"), HKLoadoutParity::SkillDraws(EqK), RngEq);
		TestEqual(TEXT("仅尾项摸 1 张"), EqK.GetZones().GetHandCards(0).Num(), HandBeforeEq + 1);
	}
	{
		// 4D. 整局上限 LimitPerMatch=1 耗尽跨回合不恢复 + 零值不限（LimitPerTurn=0, LimitPerMatch=0）连续多次仍放行 + 实局持有者死亡跳过
		auto MatchSk = HKLoadoutParity::MakeSkill(TEXT("SK_MATCH_ONCE"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"),
			TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		MatchSk.LimitPerTurn = 0; MatchSk.LimitPerMatch = 1; MatchSk.Priority = 10;
		auto UnlimSk = HKLoadoutParity::MakeSkill(TEXT("SK_UNLIMITED"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"),
			TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		UnlimSk.LimitPerTurn = 0; UnlimSk.LimitPerMatch = 0; UnlimSk.Priority = 5;
		auto ReqM = HeroKillS21TestInternal::MakeBaseRequest(19084, 19084, {MatchSk.SkillId, UnlimSk.SkillId}, {},
			{{MatchSk.SkillId, MatchSk}, {UnlimSk.SkillId, UnlimSk}});
		FHKBattleFlowKernel MK;
		if (!TestTrue(TEXT("整局限次与零值不限开局"), MK.TryStart(HKLoadoutParity::MakeConfig(ReqM, false), Error)
			&& HKLoadoutParity::AdvanceToSkillAsk(MK, Error))) return false;
		TestEqual(TEXT("先问整局限次技"), MK.GetOpenRequest().PromptKey, MatchSk.SkillId);
		TestTrue(TEXT("消耗整局限次 1 次"), MK.SubmitDecision(HKLoadoutParity::Reply(MK, true), Error));
		TestEqual(TEXT("同窗续问零值不限技"), MK.GetOpenRequest().PromptKey, UnlimSk.SkillId);
		TestTrue(TEXT("零值不限技第 1 次确认"), MK.SubmitDecision(HKLoadoutParity::Reply(MK, true), Error));
		// 推进至下一阶段：整局限次技已耗尽跳过，零值不限技继续放行；再于确认前致持有者阵亡，确认点零副作用跳过
		TestTrue(TEXT("次阶段仅零值不限技仍放行"), HKLoadoutParity::AdvanceToSkillAsk(MK, Error));
		TestEqual(TEXT("整局限次耗尽后跳过直接问零值不限技"), MK.GetOpenRequest().PromptKey, UnlimSk.SkillId);
		const auto* MatchSrc = HKLoadoutParity::FindSource(MK, 0, MatchSk.SkillId);
		const auto* UnlimSrc = HKLoadoutParity::FindSource(MK, 0, UnlimSk.SkillId);
		TestTrue(TEXT("整局限次计次=1，零值不限计次=1"), MatchSrc && MatchSrc->UsedThisMatch == 1 && UnlimSrc && UnlimSrc->UsedThisMatch == 1);
		const int32 HandBeforeDead = MK.GetZones().GetHandCards(0).Num();
		const uint64 RngDead = HKLoadoutParity::SkillDraws(MK);
		TestTrue(TEXT("确认前模拟持有者阵亡"), MK.TestOnly_SetSeatAliveTransition(0, false, Error));
		TestTrue(TEXT("持有者阵亡后确认重验安全跳过"), MK.SubmitDecision(HKLoadoutParity::Reply(MK, true), Error));
		TestEqual(TEXT("持有者阵亡跳过零摸牌"), MK.GetZones().GetHandCards(0).Num(), HandBeforeDead);
		TestEqual(TEXT("持有者阵亡跳过零抽样"), HKLoadoutParity::SkillDraws(MK), RngDead);
		TestEqual(TEXT("持有者阵亡跳过不增计次"), UnlimSrc->UsedThisMatch, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19BBuildPanelHostTest,
	"HeroKill.S19B.Tools.BuildPanelLocalHostGuard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 验证 Tools/Scripts/BuildPanelServer.py 的 GET / POST 本机 Host 头校验：
 * 仅放行带实际绑定端口的 127.0.0.1:<port> 与 localhost:<port>，伪造 Host 或错误端口返回 403。
 */
bool FHeroKillS19BBuildPanelHostTest::RunTest(const FString& Parameters)
{
	const FString ScriptDir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Tools/Scripts")));
	const FString TempPy = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("TempS19BPanelHostTest.py")));
	const FString PyCode = FString::Printf(
		TEXT("import sys, threading, http.client\n"
		     "sys.path.insert(0, r'%s')\n"
		     "import BuildPanelServer as S\n"
		     "srv = S.ThreadingHTTPServer(('127.0.0.1', 0), S.BuildPanelHandler)\n"
		     "port = srv.server_port\n"
		     "t = threading.Thread(target=srv.serve_forever, daemon=True)\n"
		     "t.start()\n"
		     "def req(method, path, host, headers=None, body=b''):\n"
		     "    c = http.client.HTTPConnection('127.0.0.1', port, timeout=5)\n"
		     "    h = {'Host': host}\n"
		     "    if headers:\n"
		     "        h.update(headers)\n"
		     "    c.request(method, path, body=body, headers=h)\n"
		     "    r = c.getresponse()\n"
		     "    r.read()\n"
		     "    c.close()\n"
		     "    return r.status\n"
		     "codes = [\n"
		     "    req('GET', '/', f'127.0.0.1:{port}'),\n"
		     "    req('GET', '/api/status', f'localhost:{port}'),\n"
		     "    req('GET', '/', f'evil.example:{port}'),\n"
		     "    req('POST', '/api/run', '127.0.0.1:1', {'X-Panel-Token': S.PANEL_TOKEN, 'Content-Length': '2'}, b'{}'),\n"
		     "]\n"
		     "srv.shutdown()\n"
		     "srv.server_close()\n"
		     "print(codes)\n"
		     "sys.exit(0 if codes == [200, 200, 403, 403] else 1)\n"),
		*ScriptDir);
	TestTrue(TEXT("写入临时 Python 校验脚本"), FFileHelper::SaveStringToFile(PyCode, *TempPy, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));

	int32 ReturnCode = -1;
	FString StdOut;
	FString StdErr;
	const bool bLaunched = FPlatformProcess::ExecProcess(
		TEXT("python"),
		*FString::Printf(TEXT("\"%s\""), *TempPy),
		&ReturnCode,
		&StdOut,
		&StdErr);
	IFileManager::Get().Delete(*TempPy, false, true);
	TestTrue(TEXT("应成功调用 python 执行构建面板 Host 校验测试"), bLaunched);
	TestEqual(FString::Printf(TEXT("Host 校验断言应通过（stdout=%s, stderr=%s）"), *StdOut.TrimStartAndEnd(), *StdErr.TrimStartAndEnd()), ReturnCode, 0);
	return true;
}
