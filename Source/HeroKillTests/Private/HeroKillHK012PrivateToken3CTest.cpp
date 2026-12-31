// 版权与工程归属：HeroKill
// 职责：HK-CORE-012 3C 专项正反例（D 项：逐席私密选项派生令牌、三席双局差分、多层无懈与舍身分配、C04 挂起重开与非法重提保原号、012-R3-N4 48位/65535项越界报错）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h。
// 生命周期边界：纯内存无头回归，不触碰正式牌/将/印资产。

#include "CoreMinimal.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HK012PrivateToken3CTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHeroKillDeckEntry MakeCard(const TCHAR* CardId, EHeroKillCardSuit Suit, int32 Rank)
	{
		FHeroKillDeckEntry E;
		E.CardId = CardId;
		E.Suit = Suit;
		FHeroKillCardRank::TryCreatePhysical(Rank, E.Rank);
		E.Count = 1;
		return E;
	}

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 NumSeats, int32 OpeningCards, const TArray<FHeroKillDeckEntry>& Entries)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = OpeningCards;
		Cfg.bStartInPlayPhase = true;
		Cfg.BaseDrawPerTurn = 2;
		Cfg.Deck.DeckId = TEXT("DECK_HK012_3C");
		Cfg.Deck.Name = TEXT("HK012 3C D项夹具");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		Cfg.Deck.Entries = Entries;
		for (const auto& E : Entries)
		{
			Cfg.Deck.ExpectedTotalCount += E.Count;
		}
		for (int32 s = 0; s < NumSeats; ++s)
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

	static FHKFlowDecisionSubmission MakeReply(const FHKBattleFlowKernel& K, bool bAccept)
	{
		FHKFlowDecisionSubmission Sub;
		const auto& R = K.GetOpenRequest();
		Sub.BattleId = R.BattleId;
		Sub.RequestSeq = R.RequestSeq;
		Sub.ResponderSeat = R.ResponderSeat;
		Sub.Kind = K.GetOpenFlowRequestKind();
		Sub.bAccept = bAccept;
		return Sub;
	}

	static FHKSourceRegistrationSpec MakeSpecialAuth(int32 OwnerSeat, const TCHAR* SkillId, EHKSourceAuthPurpose Purpose, int32 MaxAssign = 2)
	{
		FHKSourceRegistrationSpec S;
		S.Category = EHKSourceCategory::Innate;
		S.Channel = EHKSourceChannel::Active;
		S.OwnerSeat = OwnerSeat;
		S.SkillId = SkillId;
		S.HandlerId = FString::Printf(TEXT("AUTH_%s"), SkillId);
		S.AllowedAuthPurposes.Add(Purpose);
		S.bAllowZeroBacking = true;
		S.bSingleUseOpportunity = true;
		S.BoundTurnNumber = 1;
		S.MaxAssignDrawCount = MaxAssign;
		return S;
	}

	static bool FindAuth(const FHKBattleFlowKernel& K, const TCHAR* SkillId, uint64& OutId, uint32& OutGen)
	{
		for (const FHKSourceInstance& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.bActive && Inst.Spec.SkillId == SkillId)
			{
				OutId = Inst.SourceInstanceId;
				OutGen = Inst.SourceGeneration;
				return true;
			}
		}
		return false;
	}

	struct FObserverSnapshot
	{
		EHKBattleOutcome Outcome = EHKBattleOutcome::InProgress;
		bool bHasOpenRequest = false;
		int32 OpenRequestResponderSeat = INDEX_NONE;
		EHKRequestKind OpenRequestKind = EHKRequestKind::None;
		uint64 OpenRequestSeq = 0ULL;
		bool bReqOpen = false;
		uint64 ReqSeq = 0ULL;
		int32 ReqSeat = INDEX_NONE;
		FString PromptKey;
		TArray<uint64> OptionTokens;
		TArray<int32> OptionEntityIds;
		TArray<FString> OptionLabels;
		TArray<int32> ViewerHandIds;
		TArray<int32> HandCounts;
		TArray<TArray<int32>> Equips;
		TArray<TArray<int32>> Judgments;
		TArray<FString> Logs;
		TArray<int32> HarvestPool;

		static FObserverSnapshot Capture(const FHKBattleFlowKernel& K, int32 ViewerSeat)
		{
			FObserverSnapshot S;
			const FHKObserverView V = K.BuildObserverView(ViewerSeat);
			S.Outcome = V.Outcome;
			S.bHasOpenRequest = V.bHasOpenRequest;
			S.OpenRequestResponderSeat = V.OpenRequestResponderSeat;
			S.OpenRequestKind = V.OpenRequestKind;
			S.OpenRequestSeq = V.OpenRequestSeq;
			S.bReqOpen = V.VisibleRequest.bOpen;
			S.ReqSeq = V.VisibleRequest.RequestSeq;
			S.ReqSeat = V.VisibleRequest.ResponderSeat;
			S.PromptKey = V.VisibleRequest.PromptKey;
			for (const FHKRequestOption& Opt : V.VisibleRequest.Options)
			{
				S.OptionTokens.Add(Opt.OpaqueToken);
				S.OptionEntityIds.Add(Opt.PublicEntityCardId);
				S.OptionLabels.Add(Opt.PublicLabel);
			}
			S.ViewerHandIds = V.ViewerHandEntityIds;
			S.HandCounts = V.HandCountsBySeat;
			S.Equips = V.PublicEquipIdsBySeat;
			S.Judgments = V.PublicJudgmentIdsBySeat;
			S.Logs = V.VisibleLogs;
			S.HarvestPool = V.PublicHarvestPoolCardIds;
			return S;
		}
	};

	static void CheckSnapshotsEqual(FAutomationTestBase& Test, const TCHAR* Label, const FObserverSnapshot& A, const FObserverSnapshot& B)
	{
		Test.TestEqual(FString::Printf(TEXT("%s: Outcome"), Label), static_cast<int32>(A.Outcome), static_cast<int32>(B.Outcome));
		Test.TestEqual(FString::Printf(TEXT("%s: bHasOpenRequest"), Label), A.bHasOpenRequest, B.bHasOpenRequest);
		Test.TestEqual(FString::Printf(TEXT("%s: OpenRequestResponderSeat"), Label), A.OpenRequestResponderSeat, B.OpenRequestResponderSeat);
		Test.TestEqual(FString::Printf(TEXT("%s: OpenRequestKind"), Label), static_cast<int32>(A.OpenRequestKind), static_cast<int32>(B.OpenRequestKind));
		Test.TestEqual(FString::Printf(TEXT("%s: OpenRequestSeq"), Label), A.OpenRequestSeq, B.OpenRequestSeq);
		Test.TestEqual(FString::Printf(TEXT("%s: VisibleRequest.bOpen"), Label), A.bReqOpen, B.bReqOpen);
		Test.TestEqual(FString::Printf(TEXT("%s: VisibleRequest.RequestSeq"), Label), A.ReqSeq, B.ReqSeq);
		Test.TestEqual(FString::Printf(TEXT("%s: VisibleRequest.ResponderSeat"), Label), A.ReqSeat, B.ReqSeat);
		Test.TestEqual(FString::Printf(TEXT("%s: VisibleRequest.PromptKey"), Label), A.PromptKey, B.PromptKey);
		Test.TestEqual(FString::Printf(TEXT("%s: OptionTokens"), Label), A.OptionTokens, B.OptionTokens);
		Test.TestEqual(FString::Printf(TEXT("%s: OptionEntityIds"), Label), A.OptionEntityIds, B.OptionEntityIds);
		Test.TestEqual(FString::Printf(TEXT("%s: OptionLabels"), Label), A.OptionLabels, B.OptionLabels);
		Test.TestEqual(FString::Printf(TEXT("%s: ViewerHandIds"), Label), A.ViewerHandIds, B.ViewerHandIds);
		Test.TestEqual(FString::Printf(TEXT("%s: HandCounts"), Label), A.HandCounts, B.HandCounts);
		Test.TestEqual(FString::Printf(TEXT("%s: Equips"), Label), A.Equips, B.Equips);
		Test.TestEqual(FString::Printf(TEXT("%s: Judgments"), Label), A.Judgments, B.Judgments);
		Test.TestEqual(FString::Printf(TEXT("%s: Logs"), Label), A.Logs, B.Logs);
		Test.TestEqual(FString::Printf(TEXT("%s: HarvestPool"), Label), A.HarvestPool, B.HarvestPool);
	}
}

// 1. D 项三席双局差分：席 1 暗牌与未公开无懈互换，核查席 2 在多层无懈与后续舍身分配中的全部观察视图严格等价与派生令牌公式
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK012ThreeSeatNullifyDerivedTokenDiffTest, "HeroKill.HK012.3C.ThreeSeatNullifyDerivedTokenDiff", HK012PrivateToken3CTests::Flags)
bool FHK012ThreeSeatNullifyDerivedTokenDiffTest::RunTest(const FString& Parameters)
{
	using namespace HK012PrivateToken3CTests;
	struct FRunResult
	{
		TArray<FObserverSnapshot> Seat2Snaps;
		TArray<FObserverSnapshot> Seat0AssignSnaps;
		TArray<uint64> Seat2Layer0Tokens;
		uint64 Seat2Layer0Seq = 0ULL;
		TArray<uint64> Seat2Layer1Tokens;
		uint64 Seat2Layer1Seq = 0ULL;
		TArray<uint64> AssignTokens;
		uint64 AssignSeq = 0ULL;
	};

	auto RunScenario = [&](const TCHAR* Seat1HiddenCard, FRunResult& Out) -> bool
	{
		// 开局发牌 2 张/席（按席轮发 0,1,2,0,1,2）：
		// 席 0：CARD_DEMO_DISCARD_ONE + CARD_OTHER（保留 1 张普通手牌参与无懈轮询）
		// 席 1：Seat1HiddenCard + CARD_OTHER
		// 席 2：CARD_NULLIFY + CARD_NULLIFY（验证多选项派生与多层无懈）
		// 后续摸牌堆：CARD_OTHER, CARD_OTHER（供舍身直接分配抽取）
		const TArray<FHeroKillDeckEntry> Deck = {
			MakeCard(TEXT("CARD_DEMO_DISCARD_ONE"), EHeroKillCardSuit::Spade, 2),
			MakeCard(Seat1HiddenCard, EHeroKillCardSuit::Heart, 3),
			MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Club, 4),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 6),
			MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart, 7),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 8),
			MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 9),
		};
		auto Cfg = MakeConfig(120301ULL, 3, 2, Deck);
		Cfg.AuthSources.Add(MakeSpecialAuth(0, TEXT("SK_3C_ASSIGN"), EHKSourceAuthPurpose::SpecialDirectAssign, 2));
		FHKBattleFlowKernel K;
		FString Err;
		if (!TestTrue(TEXT("开局成功"), K.TryStart(Cfg, Err))) return false;

		const int32 TrickCardId = K.GetZones().GetHandCards(0)[0];
		FHKTrickActionInput TIn;
		TIn.ActorSeat = 0;
		TIn.Kind = EHKTrickKind::NormalDiscardOrSteal;
		TIn.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE");
		TIn.BackingCardIds = { TrickCardId };
		TIn.TargetSeats = { 1 };
		TIn.Amount = 1;
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("发起拆迁触发无懈链"), K.TryBeginTrick(TIn, Ev, Err))) return false;

		// 第 0 层：席 0 放弃 → 席 1 放弃 → 席 2 核查并打出第 1 张无懈
		if (!TestTrue(TEXT("第0层席0应答"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond && K.GetOpenRequest().ResponderSeat == 0)) return false;
		Out.Seat2Snaps.Add(FObserverSnapshot::Capture(K, 2));
		if (!TestTrue(TEXT("第0层席0放弃"), K.SubmitDecision(MakeReply(K, false), Err))) return false;

		if (!TestTrue(TEXT("第0层席1应答"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond && K.GetOpenRequest().ResponderSeat == 1)) return false;
		Out.Seat2Snaps.Add(FObserverSnapshot::Capture(K, 2));
		if (!TestTrue(TEXT("第0层席1放弃"), K.SubmitDecision(MakeReply(K, false), Err))) return false;

		if (!TestTrue(TEXT("第0层席2应答"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond && K.GetOpenRequest().ResponderSeat == 2)) return false;
		{
			const FObserverSnapshot S2 = FObserverSnapshot::Capture(K, 2);
			Out.Seat2Snaps.Add(S2);
			Out.Seat2Layer0Seq = S2.ReqSeq;
			Out.Seat2Layer0Tokens = S2.OptionTokens;
			if (!TestEqual(TEXT("第0层席2选项数为2"), S2.OptionTokens.Num(), 2)) return false;
			TestEqual(TEXT("第0层席2选项0按公式派生"), S2.OptionTokens[0], (S2.ReqSeq << 16) | 1ULL);
			TestEqual(TEXT("第0层席2选项1按公式派生"), S2.OptionTokens[1], (S2.ReqSeq << 16) | 2ULL);

			// 实体授权仍生效：用席 0 的非无懈牌提交必须拒绝并保留原请求号
			auto BadAuth = MakeReply(K, true);
			BadAuth.ChosenEntityCardId = K.GetZones().GetHandCards(0)[0];
			TestFalse(TEXT("非法实体牌提交必须拒绝"), K.SubmitDecision(BadAuth, Err));
			TestEqual(TEXT("非法提交保留原请求号"), K.GetOpenRequest().RequestSeq, Out.Seat2Layer0Seq);

			// 旧局与旧请求号提交必须拒绝并保留原请求号
			auto StaleBattle = MakeReply(K, true);
			StaleBattle.BattleId = 999999ULL;
			StaleBattle.ChosenEntityCardId = S2.OptionEntityIds[0];
			TestFalse(TEXT("旧局编号必须拒绝"), K.SubmitDecision(StaleBattle, Err));
			TestEqual(TEXT("旧局拒绝保留原请求号"), K.GetOpenRequest().RequestSeq, Out.Seat2Layer0Seq);

			auto StaleSeq = MakeReply(K, true);
			StaleSeq.RequestSeq = Out.Seat2Layer0Seq - 1ULL;
			StaleSeq.ChosenEntityCardId = S2.OptionEntityIds[0];
			TestFalse(TEXT("旧请求号必须拒绝"), K.SubmitDecision(StaleSeq, Err));
			TestEqual(TEXT("旧号拒绝保留原请求号"), K.GetOpenRequest().RequestSeq, Out.Seat2Layer0Seq);

			// 合法提交：仅凭合法实体牌即可通过（不新增私密令牌鉴权）
			auto PlayNullify = MakeReply(K, true);
			PlayNullify.ChosenEntityCardId = S2.OptionEntityIds[0];
			if (!TestTrue(TEXT("席2打出第1张无懈进入第1层"), K.SubmitDecision(PlayNullify, Err))) return false;
		}

		// 第 1 层：席 0 放弃 → 席 1 放弃 → 席 2 核查剩余 1 张无懈并放弃
		if (!TestTrue(TEXT("第1层席0应答"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond && K.GetOpenRequest().ResponderSeat == 0)) return false;
		Out.Seat2Snaps.Add(FObserverSnapshot::Capture(K, 2));
		if (!TestTrue(TEXT("第1层席0放弃"), K.SubmitDecision(MakeReply(K, false), Err))) return false;

		if (!TestTrue(TEXT("第1层席1应答"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond && K.GetOpenRequest().ResponderSeat == 1)) return false;
		Out.Seat2Snaps.Add(FObserverSnapshot::Capture(K, 2));
		if (!TestTrue(TEXT("第1层席1放弃"), K.SubmitDecision(MakeReply(K, false), Err))) return false;

		if (!TestTrue(TEXT("第1层席2应答"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond && K.GetOpenRequest().ResponderSeat == 2)) return false;
		{
			const FObserverSnapshot S2 = FObserverSnapshot::Capture(K, 2);
			Out.Seat2Snaps.Add(S2);
			Out.Seat2Layer1Seq = S2.ReqSeq;
			Out.Seat2Layer1Tokens = S2.OptionTokens;
			if (!TestEqual(TEXT("第1层席2选项数为1"), S2.OptionTokens.Num(), 1)) return false;
			TestTrue(TEXT("第1层使用新私密请求号"), S2.ReqSeq > Out.Seat2Layer0Seq);
			TestEqual(TEXT("第1层席2选项0按新序号公式派生"), S2.OptionTokens[0], (S2.ReqSeq << 16) | 1ULL);
			if (!TestTrue(TEXT("第1层席2放弃结清无懈"), K.SubmitDecision(MakeReply(K, false), Err))) return false;
		}
		TestFalse(TEXT("无懈生效抵消拆迁后无开放请求"), K.HasOpenRequest());

		// 随后发起舍身直接分配（DirectAssignSelect）：核查派生令牌不受前席暗牌数量影响
		FHKSpecialInteractionInput SIn;
		SIn.Kind = EHKSpecialInteractionKind::DirectAssignDraw;
		SIn.ActorSeat = 0;
		SIn.DrawCount = 2;
		SIn.SourceKey = TEXT("SK_3C_ASSIGN");
		if (!TestTrue(TEXT("找到舍身授权"), FindAuth(K, TEXT("SK_3C_ASSIGN"), SIn.SourceInstanceId, SIn.SourceGeneration))) return false;
		if (!TestTrue(TEXT("发起舍身分配"), K.TryBeginSpecialInteraction(SIn, Ev, Err))) return false;
		if (!TestTrue(TEXT("进入 DirectAssignSelect"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DirectAssignSelect)) return false;
		{
			const FObserverSnapshot S0 = FObserverSnapshot::Capture(K, 0);
			Out.Seat0AssignSnaps.Add(S0);
			Out.AssignSeq = S0.ReqSeq;
			Out.AssignTokens = S0.OptionTokens;
			if (!TestEqual(TEXT("舍身选项数为2"), S0.OptionTokens.Num(), 2)) return false;
			TestEqual(TEXT("舍身选项0按公式派生"), S0.OptionTokens[0], (S0.ReqSeq << 16) | 1ULL);
			TestEqual(TEXT("舍身选项1按公式派生"), S0.OptionTokens[1], (S0.ReqSeq << 16) | 2ULL);

			// 非法重提交（数量不符 / 禁止放弃）保留原请求号
			auto BadDecline = MakeReply(K, false);
			TestFalse(TEXT("舍身禁止放弃"), K.SubmitDecision(BadDecline, Err));
			TestEqual(TEXT("拒绝放弃保留原请求号"), K.GetOpenRequest().RequestSeq, Out.AssignSeq);

			auto BadCount = MakeReply(K, true);
			BadCount.ChosenTargetSeats = { 1 };
			TestFalse(TEXT("舍身目标数量不符拒绝"), K.SubmitDecision(BadCount, Err));
			TestEqual(TEXT("数量不符保留原请求号"), K.GetOpenRequest().RequestSeq, Out.AssignSeq);

			// 合法提交：不需携带私密令牌，仍仅验目标与暂存牌
			auto OkAssign = MakeReply(K, true);
			OkAssign.ChosenTargetSeats = { 1, 2 };
			if (!TestTrue(TEXT("舍身合法分配成功"), K.SubmitDecision(OkAssign, Err))) return false;
		}
		TestTrue(TEXT("舍身结束实体守恒"), K.GetZones().VerifyConservation(Err));
		return true;
	};

	FRunResult ResA, ResB;
	if (!RunScenario(TEXT("CARD_OTHER"), ResA)) return false;
	if (!RunScenario(TEXT("CARD_NULLIFY"), ResB)) return false;

	if (!TestEqual(TEXT("双局席2观察采样数一致"), ResA.Seat2Snaps.Num(), ResB.Seat2Snaps.Num())) return false;
	for (int32 i = 0; i < ResA.Seat2Snaps.Num(); ++i)
	{
		CheckSnapshotsEqual(*this, *FString::Printf(TEXT("Seat2Step%d"), i), ResA.Seat2Snaps[i], ResB.Seat2Snaps[i]);
	}
	if (!TestEqual(TEXT("双局席0舍身观察采样数一致"), ResA.Seat0AssignSnaps.Num(), ResB.Seat0AssignSnaps.Num())) return false;
	for (int32 i = 0; i < ResA.Seat0AssignSnaps.Num(); ++i)
	{
		CheckSnapshotsEqual(*this, *FString::Printf(TEXT("Seat0AssignStep%d"), i), ResA.Seat0AssignSnaps[i], ResB.Seat0AssignSnaps[i]);
	}
	TestEqual(TEXT("双局第0层席2令牌完全一致"), ResA.Seat2Layer0Tokens, ResB.Seat2Layer0Tokens);
	TestEqual(TEXT("双局第1层席2令牌完全一致"), ResA.Seat2Layer1Tokens, ResB.Seat2Layer1Tokens);
	TestEqual(TEXT("双局舍身分配请求号一致"), ResA.AssignSeq, ResB.AssignSeq);
	TestEqual(TEXT("双局舍身分配令牌完全一致"), ResA.AssignTokens, ResB.AssignTokens);
	return true;
}

// 2. C04 挂起重开使用新请求号并重新按新号派生连续令牌，非法重提保原号
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK012NullifyC04ResumeTokenTest, "HeroKill.HK012.3C.NullifyC04ResumeAssignsNewSeqAndToken", HK012PrivateToken3CTests::Flags)
bool FHK012NullifyC04ResumeTokenTest::RunTest(const FString& Parameters)
{
	using namespace HK012PrivateToken3CTests;
	const TArray<FHeroKillDeckEntry> Deck = {
		MakeCard(TEXT("CARD_DEMO_DISCARD_ONE"), EHeroKillCardSuit::Spade, 2),
		MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart, 3),
		MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Club, 4),
		MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5),
	};
	auto Cfg = MakeConfig(120302ULL, 2, 2, Deck);
	// 在 C04（即将向席 1 开放 NullifyRespond 前）插入可选监听制造挂起后再重开
	FHKFlowListenerSpec C04L;
	C04L.Registration.Category = EHKSourceCategory::Innate;
	C04L.Registration.OwnerSeat = 1;
	C04L.Registration.SkillId = TEXT("SK_3C_C04");
	C04L.Registration.HandlerId = TEXT("EFF_SK_3C_C04");
	C04L.Registration.ListenMoment = EHKAtomicMoment::C04;
	C04L.Registration.SubscriptionRelation = EHKSubscriptionRelation::Responder;
	C04L.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	C04L.Registration.bMandatory = false;
	C04L.bAskConfirm = true;
	C04L.Action = EHKFlowListenerAction::DrawCards;
	C04L.IntParam = 1;
	C04L.Tag = TEXT("SK_3C_C04");
	Cfg.Listeners.Add(C04L);

	FHKBattleFlowKernel K;
	FString Err;
	if (!TestTrue(TEXT("开局成功"), K.TryStart(Cfg, Err))) return false;
	const int32 TrickCard = K.GetZones().GetHandCards(0)[0];
	FHKTrickActionInput TIn;
	TIn.ActorSeat = 0;
	TIn.Kind = EHKTrickKind::NormalDiscardOrSteal;
	TIn.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE");
	TIn.BackingCardIds = { TrickCard };
	TIn.TargetSeats = { 1 };
	TIn.Amount = 1;
	uint64 Ev = 0ULL;
	if (!TestTrue(TEXT("发起拆迁"), K.TryBeginTrick(TIn, Ev, Err))) return false;
	// 先放行席 0 的 NullifyRespond
	if (!TestTrue(TEXT("席0无懈放弃"), K.SubmitDecision(MakeReply(K, false), Err))) return false;
	// 席 1 触发 C04 挂起（尚未开放 NullifyRespond）
	if (!TestTrue(TEXT("席1停在 C04 挂起窗"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)) return false;
	const uint64 C04Seq = K.GetOpenRequest().RequestSeq;
	if (!TestTrue(TEXT("放弃 C04 恢复开放 NullifyRespond"), K.SubmitDecision(MakeReply(K, false), Err))) return false;
	if (!TestTrue(TEXT("恢复后进入席1 NullifyRespond"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond && K.GetOpenRequest().ResponderSeat == 1)) return false;

	const FObserverSnapshot S1 = FObserverSnapshot::Capture(K, 1);
	TestTrue(TEXT("C04 恢复后私密请求号独立于公开 C04 序号"), S1.ReqSeq >= 1000001ULL && S1.ReqSeq != C04Seq);
	if (!TestEqual(TEXT("席1选项数为1"), S1.OptionTokens.Num(), 1)) return false;
	TestEqual(TEXT("C04 恢复后选项按自身 RequestSeq 派生"), S1.OptionTokens[0], (S1.ReqSeq << 16) | 1ULL);

	// 非法重提（错误席位）保留原请求号和原派生令牌
	auto BadSeat = MakeReply(K, false);
	BadSeat.ResponderSeat = 0;
	TestFalse(TEXT("错席提交拒绝"), K.SubmitDecision(BadSeat, Err));
	const FObserverSnapshot S1After = FObserverSnapshot::Capture(K, 1);
	TestEqual(TEXT("错席拒绝保留原请求号"), S1After.ReqSeq, S1.ReqSeq);
	TestEqual(TEXT("错席拒绝保留原派生令牌"), S1After.OptionTokens, S1.OptionTokens);
	return true;
}

// 3. 012-R3-N4 边界与越界报错通道：48位请求号（1~2^48-1）与每问 65535 项上限，越界在开放前触发 SealFault(InvalidFrameState) 禁止截断或留静默空请求
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHK012PrivateTokenBoundsTest, "HeroKill.HK012.3C.BoundsCheck48BitAnd65535Options", HK012PrivateToken3CTests::Flags)
bool FHK012PrivateTokenBoundsTest::RunTest(const FString& Parameters)
{
	using namespace HK012PrivateToken3CTests;
	constexpr uint64 MaxSeq48 = (1ULL << 48) - 1ULL;
	const TArray<FHeroKillDeckEntry> Deck = {
		MakeCard(TEXT("CARD_DEMO_DISCARD_ONE"), EHeroKillCardSuit::Spade, 2),
		MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart, 3),
		MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4),
		MakeCard(TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 5),
	};

	auto StartFresh = [&](uint64 Id, FHKBattleFlowKernel& OutK) -> bool
	{
		auto Cfg = MakeConfig(Id, 2, 1, Deck);
		Cfg.AuthSources.Add(MakeSpecialAuth(0, TEXT("SK_3C_BND_ASSIGN"), EHKSourceAuthPurpose::SpecialDirectAssign, 1));
		FString Err;
		return TestTrue(TEXT("边界测试开局"), OutK.TryStart(Cfg, Err));
	};

	// 3A. 请求号恰为 2^48 - 1：真实 NullifyRespond 正常开放且高 48 位不丢失
	{
		FHKBattleFlowKernel K;
		if (!StartFresh(120310ULL, K)) return false;
		K.TestOnly_SetNextPrivateRequestSeq(MaxSeq48);
		FHKTrickActionInput TIn;
		TIn.ActorSeat = 0; TIn.Kind = EHKTrickKind::NormalDiscardOrSteal;
		TIn.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE");
		TIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
		TIn.TargetSeats = { 1 }; TIn.Amount = 1;
		uint64 Ev = 0ULL; FString Err;
		if (!TestTrue(TEXT("48位上限发起拆迁"), K.TryBeginTrick(TIn, Ev, Err))) return false;
		// 席 0 无手牌无无懈自动跳过，直接停在席 1
		TestEqual(TEXT("48位上限请求号精确相等"), K.GetOpenRequest().RequestSeq, MaxSeq48);
		if (!TestEqual(TEXT("48位上限选项数"), K.GetOpenRequest().Options.Num(), 1)) return false;
		TestEqual(TEXT("48位上限派生令牌无截断"), K.GetOpenRequest().Options[0].OpaqueToken, (MaxSeq48 << 16) | 1ULL);
	}

	// 3B. 请求号 0 与 2^48 越界：真实 NullifyRespond 拒绝开放并触发 InvalidFrameState 封口
	for (uint64 BadSeq : { 0ULL, (1ULL << 48) })
	{
		FHKBattleFlowKernel K;
		if (!StartFresh(120311ULL + BadSeq, K)) return false;
		K.TestOnly_SetNextPrivateRequestSeq(BadSeq);
		FHKTrickActionInput TIn;
		TIn.ActorSeat = 0; TIn.Kind = EHKTrickKind::NormalDiscardOrSteal;
		TIn.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE");
		TIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
		TIn.TargetSeats = { 1 }; TIn.Amount = 1;
		uint64 Ev = 0ULL; FString Err;
		TestFalse(TEXT("无懈越界请求号必须返回失败"), K.TryBeginTrick(TIn, Ev, Err));
		TestEqual(TEXT("无懈越界进入 Faulted"), static_cast<int32>(K.GetOutcome()), static_cast<int32>(EHKBattleOutcome::Faulted));
		TestEqual(TEXT("无懈越界故障码为 InvalidFrameState"), static_cast<int32>(K.GetDiagnostic().Code), static_cast<int32>(EHKFaultCode::InvalidFrameState));
		TestEqual(TEXT("无懈越界来源为 OpenFlowRequest"), K.GetDiagnostic().LastSource, FString(TEXT("OpenFlowRequest")));
		TestFalse(TEXT("无懈越界不得留静默空请求"), K.HasOpenRequest());
	}

	// 3C. 请求号 2^48 越界：真实 DirectAssignSelect 拒绝开放并触发 InvalidFrameState 封口
	{
		FHKBattleFlowKernel K;
		if (!StartFresh(120312ULL, K)) return false;
		K.TestOnly_SetNextPrivateRequestSeq(1ULL << 48);
		FHKSpecialInteractionInput SIn;
		SIn.Kind = EHKSpecialInteractionKind::DirectAssignDraw;
		SIn.ActorSeat = 0; SIn.DrawCount = 1; SIn.SourceKey = TEXT("SK_3C_BND_ASSIGN");
		if (!TestTrue(TEXT("找到舍身授权"), FindAuth(K, TEXT("SK_3C_BND_ASSIGN"), SIn.SourceInstanceId, SIn.SourceGeneration))) return false;
		uint64 Ev = 0ULL; FString Err;
		TestFalse(TEXT("舍身越界请求号必须返回失败"), K.TryBeginSpecialInteraction(SIn, Ev, Err));
		TestEqual(TEXT("舍身越界进入 Faulted"), static_cast<int32>(K.GetOutcome()), static_cast<int32>(EHKBattleOutcome::Faulted));
		TestEqual(TEXT("舍身越界故障码为 InvalidFrameState"), static_cast<int32>(K.GetDiagnostic().Code), static_cast<int32>(EHKFaultCode::InvalidFrameState));
		TestEqual(TEXT("舍身越界来源为 OpenFlowRequest"), K.GetDiagnostic().LastSource, FString(TEXT("OpenFlowRequest")));
		TestFalse(TEXT("舍身越界不得留静默空请求"), K.HasOpenRequest());
	}

	// 3D. 选项数 65535 通过无截断，65536 触发 InvalidFrameState 禁止截断（NullifyRespond 与 DirectAssignSelect 双入口）
	for (EHKFlowRequestKind Kind : { EHKFlowRequestKind::NullifyRespond, EHKFlowRequestKind::DirectAssignSelect })
	{
		{
			FHKBattleFlowKernel K;
			if (!StartFresh(120313ULL, K)) return false;
			K.TestOnly_ProbeOpenFlowRequest(Kind, 65535);
			TestEqual(TEXT("65535选项不故障"), static_cast<int32>(K.GetOutcome()), static_cast<int32>(EHKBattleOutcome::InProgress));
			TestTrue(TEXT("65535选项成功开放"), K.HasOpenRequest());
			if (!TestEqual(TEXT("65535选项数量完整保留"), K.GetOpenRequest().Options.Num(), 65535)) return false;
			const uint64 Seq = K.GetOpenRequest().RequestSeq;
			TestEqual(TEXT("首选项令牌正确"), K.GetOpenRequest().Options[0].OpaqueToken, (Seq << 16) | 1ULL);
			TestEqual(TEXT("末选项65535令牌无截断"), K.GetOpenRequest().Options[65534].OpaqueToken, (Seq << 16) | 65535ULL);
		}
		{
			FHKBattleFlowKernel K;
			if (!StartFresh(120314ULL, K)) return false;
			K.TestOnly_ProbeOpenFlowRequest(Kind, 65536);
			TestEqual(TEXT("65536选项触发 Faulted"), static_cast<int32>(K.GetOutcome()), static_cast<int32>(EHKBattleOutcome::Faulted));
			TestEqual(TEXT("65536选项故障码为 InvalidFrameState"), static_cast<int32>(K.GetDiagnostic().Code), static_cast<int32>(EHKFaultCode::InvalidFrameState));
			TestEqual(TEXT("65536选项来源为 OpenFlowRequest"), K.GetDiagnostic().LastSource, FString(TEXT("OpenFlowRequest")));
			TestFalse(TEXT("65536选项不得留静默空请求"), K.HasOpenRequest());
		}
	}
	return true;
}

#endif
