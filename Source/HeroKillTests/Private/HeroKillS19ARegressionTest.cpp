// 版权与工程归属：HeroKill
// 职责：实现 Step 19A 第 2~4 轮整改回归用例 HeroKill.S19A.R2.*、R3.* 与 R4.*，核验：
//       1) S19A-R1-01：挂起/错座位零变更、空 CardsById 兼容开局但正式用药拒绝空/缺失/禁用/非回复牌且零变更，合法用药闭环；
//       2) S19A-R1-02：延时判定预算 N/N+1 拦截、完整输入参数与白名单元素边界保真、同种子不同伤害可区分、跨挂起根命令与响应按序各记一次；
//       3) S19A-R1-03：空谓词与非法谓词在移牌前被拒绝且零变更、下一回合正常推进，以及阶段内已提交后故障封口。
// 依赖：HeroKillCore 对局与效果正式入口、FHeroKillBattleTestAccessor。
// 生命周期边界：Editor 无头自动化测试运行期执行，纯内存，不触碰 Config/*.ini。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillDelayedPlay.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Effects/HeroKillJudgment.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Effects/HeroKillVitality.h"
#include "Misc/AutomationTest.h"

namespace HeroKillS19AR2TestInternal
{
	FHeroKillHeroDefinition MakeHero(const TCHAR* HeroId, int32 MaxHp, int32 InitialHp)
	{
		FHeroKillHeroDefinition Hero;
		Hero.HeroId = HeroId;
		Hero.Name = HeroId;
		Hero.MaxHp = MaxHp;
		Hero.InitialHp = InitialHp;
		Hero.InnateSkillIds.Add(TEXT("SKILL_DEMO_ONCE_DRAW"));
		return Hero;
	}

	void AddEntry(
		FHeroKillDeckDefinition& Deck,
		const TCHAR* CardId,
		EHeroKillCardSuit Suit,
		int32 Rank,
		int32 Count)
	{
		FHeroKillDeckEntry Entry;
		Entry.CardId = CardId;
		Entry.Suit = Suit;
		FHeroKillCardRank::TryCreatePhysical(Rank, Entry.Rank);
		Entry.Count = Count;
		Deck.ExpectedTotalCount += Count;
		Deck.Entries.Add(MoveTemp(Entry));
	}

	TMap<FString, FHeroKillCardDefinition> MakeDemoCardDefs()
	{
		TMap<FString, FHeroKillCardDefinition> Defs;

		auto AddDef = [&Defs](const TCHAR* CardId, const TCHAR* Timing, const TCHAR* HandlerId)
		{
			FHeroKillCardDefinition Def;
			Def.CardId = CardId;
			Def.Name = CardId;
			Def.Category = EHeroKillCardCategory::Basic;
			Def.Timing = Timing;
			Def.bEnabled = true;
			FHeroKillEffectSpec Eff;
			Eff.HandlerId = HandlerId;
			Def.Effects.Add(Eff);
			Defs.Add(Def.CardId, Def);
		};

		AddDef(TEXT("CARD_DEMO_PEACH"), TEXT("PlayPhaseOrDying"), TEXT("EFF_HEAL_HP"));
		AddDef(TEXT("CARD_DEMO_STRIKE"), TEXT("PlayPhase"), TEXT("EFF_DEAL_DAMAGE"));
		AddDef(TEXT("CARD_DEMO_DODGE"), TEXT("ResponseToAttack"), TEXT("EFF_NEGATE_ATTACK"));
		AddDef(TEXT("CARD_DEMO_DELAY_SKIP"), TEXT("PlayPhase"), TEXT("EFF_DELAY_JUDGMENT_SKIP_PLAY"));
		AddDef(TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"), TEXT("PlayPhase"), TEXT("EFF_STAT_DISTANCE_OFFSET"));
		return Defs;
	}

	bool AdvanceToPlay(FHeroKillBattle& Battle, FString& OutError)
	{
		return Battle.TryAdvancePhase(OutError)
			&& Battle.TryAdvancePhase(OutError)
			&& Battle.TryAdvancePhase(OutError);
	}

	bool EndTurnToNextStart(FHeroKillBattle& Battle, int32 Seat, FString& OutError)
	{
		return Battle.TryEndPlay(Seat, OutError)
			&& Battle.TryAdvancePhase(OutError)
			&& Battle.TryAdvancePhase(OutError);
	}

	FHeroKillResponse MakeOpenResponse(const FHeroKillBattle& Battle, const TCHAR* Action, int32 EntityCardId = 0)
	{
		FHeroKillResponse Response;
		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		if (Open != nullptr)
		{
			Response.BattleId = Open->BattleId;
			Response.RequestSeq = Open->RequestSeq;
			Response.ResponderSeat = Open->ResponderSeat;
			Response.Kind = Open->Kind;
		}
		Response.ChosenAction = Action;
		Response.EntityCardId = EntityCardId;
		return Response;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19AR2PendingAndRecoverTest,
	"HeroKill.S19A.R2.PendingZeroMutationAndFormalRecover",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 覆盖 S19A-R1-01：
 * 1) 防御请求挂起期间，正式命令（用药、延时、装备、锦囊、阶段推进、结束出牌）一律拒绝且零变更；
 * 2) 错座位、满血、非回复牌、非法回复量一律拒绝且零变更；
 * 3) 合法正式用药一次完成实体牌消费、体力回复、根事件收尾，不可重复消费且可立即继续下一合法命令。
 */
bool FHeroKillS19AR2PendingAndRecoverTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19AR2TestInternal;

	FHeroKillBattleStartRequest Request;
	Request.BattleId = 19201ULL;
	Request.RuleSetId = TEXT("RULE_V1_DEMO");
	Request.ContentVersion = TEXT("0.1.0-demo");
	Request.BattleSeed = 2026121301ULL;
	Request.Deck.DeckId = TEXT("DECK_S19A_R2_RECOVER");
	Request.Deck.Name = TEXT("19A第2轮用药与挂起牌表");
	Request.Deck.Version = TEXT("0.1.0-test");
	Request.Deck.bShuffle = false;
	Request.Deck.bAllowDiscardRecycle = true;
	// 发牌顺序（轮流发给座位 0 与座位 1）：
	// 实体 1 归座位 0（杀）、实体 2 归座位 1（闪）、实体 3 归座位 0（桃）、实体 4 归座位 1（桃）、
	// 实体 5 归座位 0（桃）、实体 6 归座位 1（杀）、实体 7~10 留摸牌堆。
	AddEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1);            // 实体 1 发给座位 0
	AddEntry(Request.Deck, TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Diamond, 2, 1);           // 实体 2 发给座位 1
	AddEntry(Request.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 4, 1);             // 实体 3 发给座位 0
	AddEntry(Request.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 5, 1);             // 实体 4 发给座位 1
	AddEntry(Request.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 6, 1);             // 实体 5 发给座位 0
	AddEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 8, 1);             // 实体 6 发给座位 1
	AddEntry(Request.Deck, TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"), EHeroKillCardSuit::Heart, 9, 1); // 实体 7 留摸牌堆供座位 0 摸牌
	AddEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 10, 3);           // 实体 8~10 留摸牌堆
	Request.CardsById = MakeDemoCardDefs();
	Request.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4, 3);
	Request.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4, 3);
	Request.OpeningCardsPerSeat = 3;
	Request.DrawPerTurn = 1;

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("对局应开局并进入座位 0 出牌阶段"), Battle.TryStart(Request, Error) && AdvanceToPlay(Battle, Error));

	// 座位 0 打出杀（实体 1），挂起座位 1 的防御请求。
	TestTrue(TEXT("座位 0 打出杀挂起防御请求"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 1, { TEXT("CARD_DEMO_DODGE") }, 1, Error));
	if (!TestNotNull(TEXT("防御请求应处于挂起状态"), Battle.GetOpenRequest()))
	{
		return false;
	}

	// 记录挂起期间的完整状态快照。
	const int32 Hp0Before = Battle.FindPlayer(0)->CurrentHp;
	const int32 Hp1Before = Battle.FindPlayer(1)->CurrentHp;
	const uint64 MoveSeqBefore = Battle.GetZones().GetLastMoveSeq();
	const TArray<int32> Hand0Before = Battle.GetZones().GetHandCards(0);
	const TArray<int32> Hand1Before = Battle.GetZones().GetHandCards(1);
	const TArray<int32> DiscardBefore = Battle.GetZones().GetDiscardPile();
	const uint64 ReqSeqBefore = Battle.GetOpenRequest()->RequestSeq;
	const int32 EventCountBefore = Battle.GetEventCount();
	const int32 OpCountBefore = Battle.GetOperationEventCount();
	const uint64 ShuffleBefore = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);

	// 挂起期间尝试各类正式顶层命令：必须全部拒绝且零变更。
	TestFalse(TEXT("挂起期间行动方正式用药应被拒绝"), FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(Battle, 0, 3, 1, Error));
	TestFalse(TEXT("挂起期间响应方正式用药应被拒绝"), FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(Battle, 1, 4, 1, Error));
	TestFalse(TEXT("挂起期间正式装备应被拒绝"), FHeroKillBattleTestAccessor::TryReplaceEquipmentForTest(Battle, 0, 7, EHeroKillEquipmentSlot::OffensiveHorse, Error));
	FHeroKillDelayedBinding ValidDelay;
	ValidDelay.EntityCardId = 5;
	ValidDelay.Predicate.bMatchSuit = true;
	ValidDelay.Predicate.Suit = EHeroKillCardSuit::Heart;
	TestFalse(TEXT("挂起期间放置延时牌应被拒绝"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, ValidDelay, 1, Error));
	TestFalse(TEXT("挂起期间推进阶段应被拒绝"), Battle.TryAdvancePhase(Error));
	TestFalse(TEXT("挂起期间结束出牌应被拒绝"), Battle.TryEndPlay(0, Error));

	// 逐项核对挂起期间零变更。
	TestEqual(TEXT("挂起拒绝后座位 0 体力不变"), Battle.FindPlayer(0)->CurrentHp, Hp0Before);
	TestEqual(TEXT("挂起拒绝后座位 1 体力不变"), Battle.FindPlayer(1)->CurrentHp, Hp1Before);
	TestEqual(TEXT("挂起拒绝后移牌序号不变"), Battle.GetZones().GetLastMoveSeq(), MoveSeqBefore);
	TestEqual(TEXT("挂起拒绝后座位 0 手牌不变"), Battle.GetZones().GetHandCards(0), Hand0Before);
	TestEqual(TEXT("挂起拒绝后座位 1 手牌不变"), Battle.GetZones().GetHandCards(1), Hand1Before);
	TestEqual(TEXT("挂起拒绝后弃牌堆不变"), Battle.GetZones().GetDiscardPile(), DiscardBefore);
	TestNotNull(TEXT("挂起拒绝后原防御请求仍在"), Battle.GetOpenRequest());
	TestEqual(TEXT("挂起拒绝后请求序号不变"), Battle.GetOpenRequest()->RequestSeq, ReqSeqBefore);
	TestEqual(TEXT("挂起拒绝后事件栈深度不变"), Battle.GetEventCount(), EventCountBefore);
	TestEqual(TEXT("挂起拒绝后操作事件计数不变"), Battle.GetOperationEventCount(), OpCountBefore);
	TestEqual(TEXT("挂起拒绝后洗牌流不变"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), ShuffleBefore);

	// 座位 1 合法交闪结束进攻。
	TestTrue(TEXT("座位 1 交闪完成防御"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Defend"), 2), Error));
	TestNull(TEXT("进攻结束后无挂起请求"), Battle.GetOpenRequest());
	TestEqual(TEXT("进攻结束后事件栈已空"), Battle.GetEventCount(), 0);
	TestEqual(TEXT("进攻结束后操作预算已归零"), Battle.GetOperationEventCount(), 0);

	// 非法用药负例：错座位、非回复牌、非正回复量 -> 均须零变更。
	const uint64 MoveSeqBeforeNeg = Battle.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("非行动座位正式用药应被拒绝"), FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(Battle, 1, 4, 1, Error));
	TestFalse(TEXT("用非回复牌（坐骑 7）当药使用应被拒绝"), FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(Battle, 0, 7, 1, Error));
	TestFalse(TEXT("回复量为 0 应被拒绝"), FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(Battle, 0, 3, 0, Error));
	TestEqual(TEXT("负例拒绝后座位 0 体力仍为 3"), Battle.FindPlayer(0)->CurrentHp, 3);
	TestEqual(TEXT("负例拒绝后座位 1 体力仍为 3"), Battle.FindPlayer(1)->CurrentHp, 3);
	TestEqual(TEXT("负例拒绝后移牌序号不变"), Battle.GetZones().GetLastMoveSeq(), MoveSeqBeforeNeg);
	TestTrue(TEXT("负例拒绝后实体 3 仍在手牌"), Battle.GetZones().GetHandCards(0).Contains(3));

	// 合法正式用药：一次调用完成消费、回复与收尾。
	const int32 DiscardCountBeforeRecover = Battle.GetZones().GetDiscardPile().Num();
	TestTrue(TEXT("合法正式用药应成功"), FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(Battle, 0, 3, 1, Error));
	TestEqual(TEXT("用药后座位 0 体力应回满至 4"), Battle.FindPlayer(0)->CurrentHp, 4);
	TestFalse(TEXT("用过的药（实体 3）已离开手牌"), Battle.GetZones().GetHandCards(0).Contains(3));
	TestEqual(TEXT("弃牌堆恰好只增加 1 张"), Battle.GetZones().GetDiscardPile().Num(), DiscardCountBeforeRecover + 1);
	TestTrue(TEXT("实体 3 进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(3));
	TestEqual(TEXT("用药收尾后事件栈为空"), Battle.GetEventCount(), 0);
	TestNull(TEXT("用药收尾后无挂起请求"), Battle.GetOpenRequest());
	TestEqual(TEXT("用药收尾后操作事件数归零"), Battle.GetOperationEventCount(), 0);
	TestFalse(TEXT("用药收尾后根操作已结束"), Battle.IsOperationActive());

	// 同一张药不可二次消费，满血再用另一张药（实体 5）也被拒绝且零变更。
	const uint64 MoveSeqAfterRecover = Battle.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("同一张药不能再次消费"), FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(Battle, 0, 3, 1, Error));
	TestFalse(TEXT("满血再用第二张药应被拒绝"), FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(Battle, 0, 5, 1, Error));
	TestEqual(TEXT("满血拒绝后移牌序号不变"), Battle.GetZones().GetLastMoveSeq(), MoveSeqAfterRecover);
	TestTrue(TEXT("第二张药仍保留在手牌"), Battle.GetZones().GetHandCards(0).Contains(5));

	// 收尾彻底：下一合法命令（装马与结束出牌）可直接执行。
	TestTrue(TEXT("用药收尾后下一合法命令（装进攻马）应成功"), FHeroKillBattleTestAccessor::TryReplaceEquipmentForTest(Battle, 0, 7, EHeroKillEquipmentSlot::OffensiveHorse, Error));
	TestTrue(TEXT("装马后可正常结束出牌"), Battle.TryEndPlay(0, Error));
	TestEqual(TEXT("已进入弃牌阶段"), Battle.GetPhase(), EHeroKillTurnPhase::Discard);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19AR2JudgmentBudgetTest,
	"HeroKill.S19A.R2.JudgmentBudgetLifecycleAndDiagnostics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 覆盖 S19A-R1-02：
 * 多张延时牌经正式阶段推进验证操作预算 N（4）与 N+1（2、3 及空堆回收拦截），
 * 核对牌区、洗牌流偏移、操作计数、BudgetExceeded 锁定与可复现诊断快照。
 */
bool FHeroKillS19AR2JudgmentBudgetTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19AR2TestInternal;

	auto MakeTwoDelayBattle = [](int32 Budget, bool bAllowRecycle, FHeroKillBattle& OutBattle, FString& OutError) -> bool
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19202ULL + static_cast<uint64>(Budget);
		Req.RuleSetId = TEXT("RULE_V1_DEMO");
		Req.ContentVersion = TEXT("0.1.0-demo");
		Req.BattleSeed = 2026121302ULL;
		Req.Deck.DeckId = TEXT("DECK_S19A_R2_JBUDGET");
		Req.Deck.Name = TEXT("19A第2轮延时预算牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		Req.Deck.bAllowDiscardRecycle = bAllowRecycle;
		// 开局每位 2 张、每回合摸 1 张：
		// 实体 1、3 归座位 0（两张延时牌），实体 2、4 归座位 1，实体 5 归座位 0 摸牌，实体 6~12 留作 7 张摸牌堆。
		AddEntry(Req.Deck, TEXT("CARD_DEMO_DELAY_SKIP"), EHeroKillCardSuit::Club, 4, 1);  // 实体 1 发给座位 0
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 5, 1);     // 实体 2 发给座位 1
		AddEntry(Req.Deck, TEXT("CARD_DEMO_DELAY_SKIP"), EHeroKillCardSuit::Club, 6, 1);  // 实体 3 发给座位 0
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1);     // 实体 4 发给座位 1
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart, 8, 8);     // 实体 5~12 留摸牌堆
		Req.CardsById = MakeDemoCardDefs();
		Req.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4, 4);
		Req.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4, 4);
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 1;
		Req.EventStackBudget = Budget;

		if (!OutBattle.TryStart(Req, OutError) || !AdvanceToPlay(OutBattle, OutError))
		{
			return false;
		}

		// 从实际行动方手牌取两张延时牌实体并通过正式 TryPlace 放给座位 1。
		const TArray<int32> Hand0 = OutBattle.GetZones().GetHandCards(0);
		if (Hand0.Num() < 2)
		{
			OutError = TEXT("测试夹具手牌不足两张");
			return false;
		}
		for (int32 Index = 0; Index < 2; ++Index)
		{
			FHeroKillDelayedBinding Binding;
			Binding.EntityCardId = Hand0[Index];
			Binding.Predicate.bMatchSuit = true;
			Binding.Predicate.Suit = EHeroKillCardSuit::Heart;
			Binding.bSkipPlayOnFail = false;
			if (!FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(OutBattle, Binding, 1, OutError))
			{
				return false;
			}
		}
		return EndTurnToNextStart(OutBattle, 0, OutError);
	};

	// 1. 预算恰好 N = 4（2 张延时牌 × [1 翻牌 + 1 弃置] = 4 个事件）：应成功并归零操作计数。
	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("N=4 对局应到达座位 1 起始阶段"), MakeTwoDelayBattle(4, true, Battle, Error));
		TestEqual(TEXT("进入判定前摸牌堆应剩 7 张"), Battle.GetZones().GetDrawPile().Num(), 7);
		TestEqual(TEXT("进入判定前座位 1 判定区有 2 张延时牌"), Battle.GetZones().GetJudgmentCards(1).Num(), 2);

		TestTrue(TEXT("预算 N=4 应完整结算两张延时牌"), Battle.TryAdvancePhase(Error));
		TestEqual(TEXT("阶段应前进到 Judgment"), Battle.GetPhase(), EHeroKillTurnPhase::Judgment);
		TestEqual(TEXT("两张延时牌均翻牌后摸牌堆应剩 5 张"), Battle.GetZones().GetDrawPile().Num(), 5);
		TestEqual(TEXT("座位 1 判定区应清空"), Battle.GetZones().GetJudgmentCards(1).Num(), 0);
		TestEqual(TEXT("根操作收尾后计数归零"), Battle.GetOperationEventCount(), 0);
		TestFalse(TEXT("根操作已结束"), Battle.IsOperationActive());
		TestEqual(TEXT("未触发异常终局"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::None);
		TestFalse(TEXT("未触发超限时诊断快照为空"), Battle.GetBudgetDiagnostic().bValid);
	}

	// 2. 预算 = 2（独立复现口径：第 1 张耗尽 2 名额，第 2 张在翻牌前阻断，摸牌堆必须仍剩 6 张）。
	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("预算=2 对局应到达座位 1 起始阶段"), MakeTwoDelayBattle(2, true, Battle, Error));
		TestEqual(TEXT("进入判定前摸牌堆应剩 7 张"), Battle.GetZones().GetDrawPile().Num(), 7);

		TestFalse(TEXT("预算=2 应在第二张延时牌翻牌前拦截"), Battle.TryAdvancePhase(Error));
		TestEqual(TEXT("结局应立即置为 BudgetExceeded"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::BudgetExceeded);
		TestEqual(TEXT("仅第一张翻过牌，摸牌堆必须仍剩 6 张"), Battle.GetZones().GetDrawPile().Num(), 6);
		TestEqual(TEXT("第二张延时牌尚未弃置，仍在判定区"), Battle.GetZones().GetJudgmentCards(1).Num(), 1);
		TestEqual(TEXT("拦截前未消费洗牌流"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), 0ULL);
		TestEqual(TEXT("操作计数停在上限 2"), Battle.GetOperationEventCount(), 2);
		TestTrue(TEXT("超限时保持操作活跃态以保留现场"), Battle.IsOperationActive());

		const FHeroKillBudgetDiagnostic& Diag = Battle.GetBudgetDiagnostic();
		TestTrue(TEXT("超限诊断快照必须有效"), Diag.bValid);
		TestEqual(TEXT("诊断对局号一致"), Diag.BattleId, Battle.GetBattleId());
		TestEqual(TEXT("诊断随机种子一致"), Diag.BattleSeed, 2026121302ULL);
		TestEqual(TEXT("诊断洗牌流偏移为 0"), Diag.ShuffleRngDraws, 0ULL);
		TestEqual(TEXT("诊断已用事件数为 2"), Diag.OperationEventCount, 2);
		TestEqual(TEXT("诊断新增需求为 1"), Diag.NeededEvents, 1);
		TestEqual(TEXT("诊断预算上限为 2"), Diag.EventStackBudget, 2);
		TestTrue(TEXT("诊断根命令应记录 AdvancePhase"), Diag.RootCommand.Contains(TEXT("AdvancePhase")));
		TestEqual(TEXT("诊断事件链应包含已分配的 2 个事件号"), Diag.OperationEventChain.Num(), 2);
		TestTrue(TEXT("诊断输入序列应包含前置命令与当前根命令"), Diag.InputSequence.Num() >= 4);
		TestTrue(TEXT("诊断输入序列末尾应为触发超限的根命令"), Diag.InputSequence.Last().Contains(TEXT("AdvancePhase")));
		TestFalse(TEXT("超限后后续阶段推进被封锁"), Battle.TryAdvancePhase(Error));
	}

	// 3. 预算 = 3（第 1 张耗 2，第 2 张翻牌耗第 3 个名额，第 2 张弃置在移牌前被阻断）。
	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("预算=3 对局应到达座位 1 起始阶段"), MakeTwoDelayBattle(3, true, Battle, Error));
		TestFalse(TEXT("预算=3 应在第二张延时牌弃置前拦截"), Battle.TryAdvancePhase(Error));
		TestEqual(TEXT("结局应为 BudgetExceeded"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::BudgetExceeded);
		TestEqual(TEXT("两张均已翻牌，摸牌堆应剩 5 张"), Battle.GetZones().GetDrawPile().Num(), 5);
		TestEqual(TEXT("第二张延时牌在弃置移牌前被拦截，仍留判定区"), Battle.GetZones().GetJudgmentCards(1).Num(), 1);
		TestEqual(TEXT("诊断事件链长度应为 3"), Battle.GetBudgetDiagnostic().OperationEventChain.Num(), 3);
	}

	// 4. 预算 = 2 且第二张延时牌将触发空堆回收：必须在回收与洗牌流抽取之前拦截。
	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("空堆回收预算对局应到达座位 1 起始阶段"), MakeTwoDelayBattle(2, true, Battle, Error));
		// 保留摸牌堆仅 1 张，其余 6 张移入弃牌堆：第一张直翻原牌顶（零洗牌流），第二张若未拦截就会触发重洗。
		TArray<int32> ToDiscard = Battle.GetZones().GetDrawPile();
		ToDiscard.RemoveAt(0);
		TestTrue(TEXT("留 1 张在摸牌堆，其余入弃牌堆"), FHeroKillBattleTestAccessor::TryArrangeCards(
			Battle, ToDiscard, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeDiscardPile(), Error));
		TestEqual(TEXT("摸牌堆仅剩 1 张"), Battle.GetZones().GetDrawPile().Num(), 1);

		TestFalse(TEXT("预算=2 应在第二张触发回收重洗前拦截"), Battle.TryAdvancePhase(Error));
		TestEqual(TEXT("结局应为 BudgetExceeded"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::BudgetExceeded);
		TestEqual(TEXT("回收与洗牌未执行，洗牌流消耗必须为 0"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), 0ULL);
		TestEqual(TEXT("第二张延时牌仍留判定区"), Battle.GetZones().GetJudgmentCards(1).Num(), 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19AR2DelayedPrecheckTest,
	"HeroKill.S19A.R2.DelayedPredicatePrecheckAndPhaseFaultSeal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 覆盖 S19A-R1-03：
 * 1) 默认构造的空谓词及各类非法谓词/负摸牌数在分配事件与移牌前被 TryPlace 拒绝，手牌/判定区/预算/随机流零变更；
 * 2) 被拒绝后下一座位回合可正常推进不卡死；
 * 3) 若判定阶段内先前已提交操作、随后遇到不可恢复的内部错误（如后继卡缺少绑定），按 §2.5 统一内部故障封口。
 */
bool FHeroKillS19AR2DelayedPrecheckTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19AR2TestInternal;

	// 1. 空谓词与非法谓词预检拒绝 + 零变更 + 下一座位正常推进。
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19210ULL;
		Req.RuleSetId = TEXT("RULE_V1_DEMO");
		Req.ContentVersion = TEXT("0.1.0-demo");
		Req.BattleSeed = 2026121303ULL;
		Req.Deck.DeckId = TEXT("DECK_S19A_R2_PRECHECK");
		Req.Deck.Name = TEXT("19A第2轮延时预检牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		Req.Deck.bAllowDiscardRecycle = true;
		AddEntry(Req.Deck, TEXT("CARD_DEMO_DELAY_SKIP"), EHeroKillCardSuit::Club, 4, 1); // 实体 1 发给座位 0
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 5, 1);    // 实体 2 发给座位 1
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart, 8, 6);    // 实体 3~8 留摸牌堆
		Req.CardsById = MakeDemoCardDefs();
		Req.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4, 4);
		Req.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4, 4);
		Req.OpeningCardsPerSeat = 1;
		Req.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("预检对局进入座位 0 出牌"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error));

		const TArray<int32> Hand0Before = Battle.GetZones().GetHandCards(0);
		const TArray<int32> Judge1Before = Battle.GetZones().GetJudgmentCards(1);
		const uint64 MoveSeqBefore = Battle.GetZones().GetLastMoveSeq();
		const int32 OpCountBefore = Battle.GetOperationEventCount();
		const uint64 ShuffleBefore = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		const uint64 SkillBefore = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		const uint64 AiBefore = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);
		const int32 EntityId = Hand0Before[0];

		// 负例 A：默认构造的空谓词（复现独立探针场景）。
		FHeroKillDelayedBinding EmptyPred;
		EmptyPred.EntityCardId = EntityId;
		TestFalse(TEXT("默认空谓词延时牌应被 TryPlace 拒绝"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, EmptyPred, 1, Error));
		TestFalse(TEXT("拒绝原因应非空"), Error.IsEmpty());

		// 负例 B：启用花色但 Suit == None。
		FHeroKillDelayedBinding NoneSuit;
		NoneSuit.EntityCardId = EntityId;
		NoneSuit.Predicate.bMatchSuit = true;
		NoneSuit.Predicate.Suit = EHeroKillCardSuit::None;
		TestFalse(TEXT("花色为 None 的谓词应被拒绝"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, NoneSuit, 1, Error));

		// 负例 C：启用颜色但 Color == None。
		FHeroKillDelayedBinding NoneColor;
		NoneColor.EntityCardId = EntityId;
		NoneColor.Predicate.bMatchColor = true;
		NoneColor.Predicate.Color = EHeroKillCardColor::None;
		TestFalse(TEXT("颜色为 None 的谓词应被拒绝"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, NoneColor, 1, Error));

		// 负例 D：点数区间倒置。
		FHeroKillDelayedBinding BadRank;
		BadRank.EntityCardId = EntityId;
		BadRank.Predicate.bMatchRank = true;
		BadRank.Predicate.RankMin = 10;
		BadRank.Predicate.RankMax = 5;
		TestFalse(TEXT("点数区间倒置应被拒绝"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, BadRank, 1, Error));

		// 负例 E：负摸牌数。
		FHeroKillDelayedBinding NegDraw;
		NegDraw.EntityCardId = EntityId;
		NegDraw.Predicate.bMatchSuit = true;
		NegDraw.Predicate.Suit = EHeroKillCardSuit::Heart;
		NegDraw.DrawOnSuccess = -1;
		TestFalse(TEXT("负摸牌数应被拒绝"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, NegDraw, 1, Error));

		// 核对全部负例拒绝后零变更。
		TestEqual(TEXT("手牌区零变更"), Battle.GetZones().GetHandCards(0), Hand0Before);
		TestEqual(TEXT("目标判定区零变更"), Battle.GetZones().GetJudgmentCards(1), Judge1Before);
		TestEqual(TEXT("移牌序号零变更"), Battle.GetZones().GetLastMoveSeq(), MoveSeqBefore);
		TestEqual(TEXT("操作预算计数零变更"), Battle.GetOperationEventCount(), OpCountBefore);
		TestFalse(TEXT("未开启根操作"), Battle.IsOperationActive());
		TestEqual(TEXT("洗牌流零消耗"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), ShuffleBefore);
		TestEqual(TEXT("技能流零消耗"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillBefore);
		TestEqual(TEXT("电脑流零消耗"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI), AiBefore);

		// 座位 0 结束回合，下一座位（座位 1）可正常推进全部阶段不卡死。
		TestTrue(TEXT("座位 0 正常结束回合"), EndTurnToNextStart(Battle, 0, Error));
		TestEqual(TEXT("轮到座位 1 起始阶段"), Battle.GetActiveSeat(), 1);
		TestTrue(TEXT("座位 1 正常进入判定、摸牌并到达出牌阶段"), AdvanceToPlay(Battle, Error));
		TestEqual(TEXT("座位 1 顺利进入出牌阶段"), Battle.GetPhase(), EHeroKillTurnPhase::Play);
		TestFalse(TEXT("对局未进入故障态"), Battle.IsInternalFaulted());
	}

	// 2. 阶段内先前已提交操作、随后遇到不可恢复内部错误 -> 按 §2.5 统一内部故障封口。
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19211ULL;
		Req.RuleSetId = TEXT("RULE_V1_DEMO");
		Req.ContentVersion = TEXT("0.1.0-demo");
		Req.BattleSeed = 2026121304ULL;
		Req.Deck.DeckId = TEXT("DECK_S19A_R2_PHASEFAULT");
		Req.Deck.Name = TEXT("19A第2轮阶段部分提交故障牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		Req.Deck.bAllowDiscardRecycle = true;
		AddEntry(Req.Deck, TEXT("CARD_DEMO_DELAY_SKIP"), EHeroKillCardSuit::Club, 4, 1); // 实体 1 发给座位 0
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 5, 1);    // 实体 2 发给座位 1
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart, 8, 6);    // 实体 3~8 留摸牌堆
		Req.CardsById = MakeDemoCardDefs();
		Req.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4, 4);
		Req.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4, 4);
		Req.OpeningCardsPerSeat = 1;
		Req.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("部分提交故障对局进入出牌"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error));

		// 先用夹具往座位 1 判定区放一张无绑定的坏牌（位于队列头，后结算），再正式放一张合法延时牌（位于队列尾，后入先判先提交）。
		TestTrue(TEXT("夹具放入无绑定坏牌"), FHeroKillBattleTestAccessor::TryArrangeCards(
			Battle, { 2 }, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeJudgment(1), Error));
		FHeroKillDelayedBinding GoodBinding;
		GoodBinding.EntityCardId = 1;
		GoodBinding.Predicate.bMatchSuit = true;
		GoodBinding.Predicate.Suit = EHeroKillCardSuit::Heart;
		TestTrue(TEXT("正式放入合法延时牌（后入先判先结算）"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, GoodBinding, 1, Error));
		TestTrue(TEXT("结束座位 0 回合"), EndTurnToNextStart(Battle, 0, Error));

		// 座位 1 推进判定：先结算合法牌 1（已提交翻牌与弃置），随后遇到无绑定牌 2 -> 必须触发内部故障封口。
		TestFalse(TEXT("遇到无绑定牌应失败"), Battle.TryAdvancePhase(Error));
		TestTrue(TEXT("已提交前序操作后遇到不可恢复错误必须内部故障封口"), Battle.IsInternalFaulted());
		TestFalse(TEXT("故障封口后不得再次推进"), Battle.TryAdvancePhase(Error));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19AR3RecoverDefinitionTest,
	"HeroKill.S19A.R3.RecoverRequiresEnabledHealDefinition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 覆盖 S19A-R1-01 第 3 轮恢复条件：
 * 1) 保留空 CardsById 的开局兼容性；
 * 2) 空定义表、查不到定义、已禁用定义或非回复牌调用正式用药均须在分配事件前拒绝，
 *    且体力、牌区、移牌序号、操作预算、输入历史与三路随机流 100% 零变更；
 * 3) 已启用回复牌定义仍可正常一次消费、回血并收尾。
 */
bool FHeroKillS19AR3RecoverDefinitionTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19AR2TestInternal;

	// 1. 空 CardsById 兼容开局：杀和桃均不得通过正式用药消费，且全程零变更。
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19301ULL;
		Req.RuleSetId = TEXT("RULE_V1_DEMO");
		Req.ContentVersion = TEXT("0.1.0-demo");
		Req.BattleSeed = 2026121311ULL;
		Req.Deck.DeckId = TEXT("DECK_S19A_R3_EMPTY_DEFS");
		Req.Deck.Name = TEXT("19A第3轮空定义表用药牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		Req.Deck.bAllowDiscardRecycle = true;
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1); // 实体 1 发给座位 0
		AddEntry(Req.Deck, TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Diamond, 2, 1); // 实体 2 发给座位 1
		AddEntry(Req.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 4, 1);  // 实体 3 发给座位 0
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 8, 5);  // 实体 4~8 分给座位 1 与摸牌堆
		// 刻意保持 Req.CardsById 为空，验证开局兼容性保留且正式用药严格拒绝。
		Req.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4, 3);
		Req.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4, 3);
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("空 CardsById 必须保持开局兼容并进入出牌阶段"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error));
		TestEqual(TEXT("确认本局定义表为空"), Battle.GetCardDefinitions().Num(), 0);

		const int32 Hp0Before = Battle.FindPlayer(0)->CurrentHp;
		const int32 Hp1Before = Battle.FindPlayer(1)->CurrentHp;
		const TArray<int32> Hand0Before = Battle.GetZones().GetHandCards(0);
		const TArray<int32> DiscardBefore = Battle.GetZones().GetDiscardPile();
		const uint64 MoveSeqBefore = Battle.GetZones().GetLastMoveSeq();
		const int32 EventCountBefore = Battle.GetEventCount();
		const int32 OpCountBefore = Battle.GetOperationEventCount();
		const int32 HistoryCountBefore = Battle.GetInputHistory().Num();
		const uint64 ShuffleBefore = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		const uint64 SkillBefore = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		const uint64 AiBefore = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);

		TestFalse(TEXT("空定义表下用杀当药必须拒绝"), FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(Battle, 0, 1, 1, Error));
		TestFalse(TEXT("空定义表拒绝原因应非空"), Error.IsEmpty());
		TestFalse(TEXT("空定义表下即使实体名为桃也必须拒绝"), FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(Battle, 0, 3, 1, Error));
		TestFalse(TEXT("空定义表拒绝桃原因应非空"), Error.IsEmpty());

		TestEqual(TEXT("空定义表拒绝后座位 0 体力零变更"), Battle.FindPlayer(0)->CurrentHp, Hp0Before);
		TestEqual(TEXT("空定义表拒绝后座位 1 体力零变更"), Battle.FindPlayer(1)->CurrentHp, Hp1Before);
		TestEqual(TEXT("空定义表拒绝后座位 0 手牌零变更"), Battle.GetZones().GetHandCards(0), Hand0Before);
		TestEqual(TEXT("空定义表拒绝后弃牌堆零变更"), Battle.GetZones().GetDiscardPile(), DiscardBefore);
		TestEqual(TEXT("空定义表拒绝后移牌序号零变更"), Battle.GetZones().GetLastMoveSeq(), MoveSeqBefore);
		TestEqual(TEXT("空定义表拒绝后事件栈深度零变更"), Battle.GetEventCount(), EventCountBefore);
		TestEqual(TEXT("空定义表拒绝后操作事件计数零变更"), Battle.GetOperationEventCount(), OpCountBefore);
		TestFalse(TEXT("空定义表拒绝后不得激活根操作"), Battle.IsOperationActive());
		TestEqual(TEXT("空定义表拒绝后输入历史零变更"), Battle.GetInputHistory().Num(), HistoryCountBefore);
		TestEqual(TEXT("空定义表拒绝后洗牌流零变更"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), ShuffleBefore);
		TestEqual(TEXT("空定义表拒绝后技能流零变更"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillBefore);
		TestEqual(TEXT("空定义表拒绝后电脑流零变更"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI), AiBefore);
	}

	// 2. 非空定义表：缺失定义、已禁用回复牌、非回复牌均拒绝且零变更；已启用回复牌正常回血收尾。
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19302ULL;
		Req.RuleSetId = TEXT("RULE_V1_DEMO");
		Req.ContentVersion = TEXT("0.1.0-demo");
		Req.BattleSeed = 2026121312ULL;
		Req.Deck.DeckId = TEXT("DECK_S19A_R3_PARTIAL_DEFS");
		Req.Deck.Name = TEXT("19A第3轮定义校验用药牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		Req.Deck.bAllowDiscardRecycle = true;
		// 发牌顺序：实体 1 归座位 0（缺失定义）、实体 3 归座位 0（禁用桃）、实体 5 归座位 0（杀）、
		// 实体 7 归座位 0（合法桃），实体 2、4、6、8 归座位 1，实体 9~12 留摸牌堆。
		AddEntry(Req.Deck, TEXT("CARD_TEST_MISSING_DEF"), EHeroKillCardSuit::Heart, 1, 1);     // 实体 1 发给座位 0
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 2, 1);          // 实体 2 发给座位 1
		AddEntry(Req.Deck, TEXT("CARD_TEST_DISABLED_PEACH"), EHeroKillCardSuit::Heart, 3, 1);  // 实体 3 发给座位 0
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 4, 1);           // 实体 4 发给座位 1
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 5, 1);          // 实体 5 发给座位 0
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 6, 1);           // 实体 6 发给座位 1
		AddEntry(Req.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 7, 1);           // 实体 7 发给座位 0
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Diamond, 8, 5);        // 实体 8~12 分给座位 1 与摸牌堆

		Req.CardsById = MakeDemoCardDefs();
		FHeroKillCardDefinition DisabledPeach;
		DisabledPeach.CardId = TEXT("CARD_TEST_DISABLED_PEACH");
		DisabledPeach.Name = TEXT("禁用回复牌");
		DisabledPeach.Category = EHeroKillCardCategory::Basic;
		DisabledPeach.Timing = TEXT("PlayPhaseOrDying");
		DisabledPeach.bEnabled = false;
		FHeroKillEffectSpec HealEff;
		HealEff.HandlerId = TEXT("EFF_HEAL_HP");
		DisabledPeach.Effects.Add(HealEff);
		Req.CardsById.Add(DisabledPeach.CardId, DisabledPeach);

		Req.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4, 3);
		Req.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4, 3);
		Req.OpeningCardsPerSeat = 4;
		Req.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("定义校验对局应进入座位 0 出牌"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error));

		const int32 Hp0Before = Battle.FindPlayer(0)->CurrentHp;
		const TArray<int32> Hand0Before = Battle.GetZones().GetHandCards(0);
		const TArray<int32> DiscardBefore = Battle.GetZones().GetDiscardPile();
		const uint64 MoveSeqBefore = Battle.GetZones().GetLastMoveSeq();
		const int32 OpCountBefore = Battle.GetOperationEventCount();
		const int32 HistoryCountBefore = Battle.GetInputHistory().Num();
		const uint64 ShuffleBefore = Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);

		TestFalse(TEXT("查不到定义的牌必须拒绝用药"), FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(Battle, 0, 1, 1, Error));
		TestFalse(TEXT("已禁用的回复牌必须拒绝用药"), FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(Battle, 0, 3, 1, Error));
		TestFalse(TEXT("非回复牌（杀）必须拒绝用药"), FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(Battle, 0, 5, 1, Error));

		TestEqual(TEXT("三类非法用药拒绝后体力零变更"), Battle.FindPlayer(0)->CurrentHp, Hp0Before);
		TestEqual(TEXT("三类非法用药拒绝后手牌零变更"), Battle.GetZones().GetHandCards(0), Hand0Before);
		TestEqual(TEXT("三类非法用药拒绝后弃牌堆零变更"), Battle.GetZones().GetDiscardPile(), DiscardBefore);
		TestEqual(TEXT("三类非法用药拒绝后移牌序号零变更"), Battle.GetZones().GetLastMoveSeq(), MoveSeqBefore);
		TestEqual(TEXT("三类非法用药拒绝后操作预算零变更"), Battle.GetOperationEventCount(), OpCountBefore);
		TestFalse(TEXT("三类非法用药拒绝后根操作未激活"), Battle.IsOperationActive());
		TestEqual(TEXT("三类非法用药拒绝后输入历史零变更"), Battle.GetInputHistory().Num(), HistoryCountBefore);
		TestEqual(TEXT("三类非法用药拒绝后洗牌流零变更"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), ShuffleBefore);

		// 正例：已启用回复牌（实体 7）仍能一次完成消费、回血和收尾。
		TestTrue(TEXT("合法已启用回复牌应成功用药"), FHeroKillBattleTestAccessor::TryUseRecoverCardForTest(Battle, 0, 7, 1, Error));
		TestEqual(TEXT("合法用药后体力回满至 4"), Battle.FindPlayer(0)->CurrentHp, 4);
		TestFalse(TEXT("已用桃离开手牌"), Battle.GetZones().GetHandCards(0).Contains(7));
		TestTrue(TEXT("已用桃进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(7));
		TestEqual(TEXT("合法用药收尾后操作预算归零"), Battle.GetOperationEventCount(), 0);
		TestFalse(TEXT("合法用药收尾后根操作结束"), Battle.IsOperationActive());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19AR3BudgetDiagnosticFidelityTest,
	"HeroKill.S19A.R3.BudgetDiagnosticInputFidelityAndOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 覆盖 S19A-R1-02 第 3 轮恢复条件：
 * 1) 同种子、预算 1 下分别以基础伤害 3 和 4 打出杀，再经正式响应放弃防御触发扣血前超限：
 *    两局诊断输入序列必须可区分，且根命令与触发超限的响应按发生顺序各出现一次（响应位于根命令之后且为末条）；
 * 2) 锦囊目标/抵消白名单、延时牌谓词/效果参数、回合弃牌具体实体 ID 均完整记录；
 * 3) 两个独立操作合法提交相同参数时均被保留，不发生误去重。
 */
bool FHeroKillS19AR3BudgetDiagnosticFidelityTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19AR2TestInternal;

	// 1. 同种子、不同基础伤害（3 vs 4）跨挂起超限：诊断输入可区分，根命令与响应按序各出现一次。
	auto RunCrossSuspendStrikeOverflow = [&](int32 BaseDamage, FHeroKillBudgetDiagnostic& OutDiag) -> bool
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19310ULL + static_cast<uint64>(BaseDamage);
		Req.RuleSetId = TEXT("RULE_V1_DEMO");
		Req.ContentVersion = TEXT("0.1.0-demo");
		Req.BattleSeed = 2026121399ULL;
		Req.Deck.DeckId = TEXT("DECK_S19A_R3_STRIKE_DIAG");
		Req.Deck.Name = TEXT("19A第3轮跨挂起诊断牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		Req.Deck.bAllowDiscardRecycle = true;
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1);  // 实体 1 发给座位 0
		AddEntry(Req.Deck, TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Diamond, 2, 1); // 实体 2 发给座位 1
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart, 5, 6);  // 实体 3~8 留摸牌堆
		Req.CardsById = MakeDemoCardDefs();
		Req.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4, 4);
		Req.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4, 3);
		Req.OpeningCardsPerSeat = 1;
		Req.DrawPerTurn = 1;
		Req.EventStackBudget = 1;

		FHeroKillBattle Battle;
		FString Error;
		if (!Battle.TryStart(Req, Error) || !AdvanceToPlay(Battle, Error))
		{
			return false;
		}
		// 预算=1：打出杀占用第 1 个事件并挂起防御请求。
		if (!FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, BaseDamage, { TEXT("CARD_DEMO_DODGE") }, 1, Error))
		{
			return false;
		}
		// 正式提交放弃防御响应：进入致命伤害的濒死事件分配第 2 个事件前被预算=1 拦截，目标体力保持 3。
		const bool bRespOk = Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass"), 0), Error);
		TestFalse(TEXT("预算=1 跨挂起放弃防御应在扣血前超限拦截"), bRespOk);
		TestEqual(TEXT("超限拦截后结局应为 BudgetExceeded"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::BudgetExceeded);
		TestEqual(TEXT("扣血前拦截，目标体力必须保持 3"), Battle.FindPlayer(1)->CurrentHp, 3);
		OutDiag = Battle.GetBudgetDiagnostic();
		return OutDiag.bValid;
	};

	FHeroKillBudgetDiagnostic DiagDmg3;
	FHeroKillBudgetDiagnostic DiagDmg4;
	TestTrue(TEXT("基础伤害 3 跨挂起超限应生成有效诊断"), RunCrossSuspendStrikeOverflow(3, DiagDmg3));
	TestTrue(TEXT("基础伤害 4 跨挂起超限应生成有效诊断"), RunCrossSuspendStrikeOverflow(4, DiagDmg4));

	TestEqual(TEXT("两局同种子"), DiagDmg3.BattleSeed, DiagDmg4.BattleSeed);
	TestNotEqual(TEXT("不同基础伤害的根命令必须可区分"), DiagDmg3.RootCommand, DiagDmg4.RootCommand);
	TestTrue(TEXT("伤害 3 根命令应含 BaseDamage=3"), DiagDmg3.RootCommand.Contains(TEXT("BaseDamage=3")));
	TestTrue(TEXT("伤害 4 根命令应含 BaseDamage=4"), DiagDmg4.RootCommand.Contains(TEXT("BaseDamage=4")));
	TestTrue(TEXT("根命令应含限次与防御白名单"), DiagDmg3.RootCommand.Contains(TEXT("Limit=1")) && DiagDmg3.RootCommand.Contains(TEXT("CARD_DEMO_DODGE")));
	TestTrue(TEXT("两局完整输入序列必须可区分"), DiagDmg3.InputSequence != DiagDmg4.InputSequence);

	auto VerifyRootAndResponseOrder = [&](const FHeroKillBudgetDiagnostic& Diag, const TCHAR* Label)
	{
		int32 RootCount = 0;
		int32 RootIdx = INDEX_NONE;
		int32 RespCount = 0;
		int32 RespIdx = INDEX_NONE;
		for (int32 i = 0; i < Diag.InputSequence.Num(); ++i)
		{
			if (Diag.InputSequence[i] == Diag.RootCommand)
			{
				++RootCount;
				RootIdx = i;
			}
			if (Diag.InputSequence[i].StartsWith(TEXT("SubmitResponse(")))
			{
				++RespCount;
				RespIdx = i;
			}
		}
		TestEqual(FString::Printf(TEXT("%s：InputSequence 中根命令恰好出现 1 次"), Label), RootCount, 1);
		TestEqual(FString::Printf(TEXT("%s：InputSequence 中触发超限的响应恰好出现 1 次"), Label), RespCount, 1);
		TestTrue(FString::Printf(TEXT("%s：响应必须紧跟在根命令之后"), Label), RootIdx != INDEX_NONE && RespIdx == RootIdx + 1);
		TestEqual(FString::Printf(TEXT("%s：触发超限的响应必须为 InputSequence 末条"), Label), RespIdx, Diag.InputSequence.Num() - 1);
		TestEqual(FString::Printf(TEXT("%s：OperationInputs 含根命令和响应共 2 条"), Label), Diag.OperationInputs.Num(), 2);
		if (Diag.OperationInputs.Num() == 2)
		{
			TestEqual(FString::Printf(TEXT("%s：OperationInputs[0] 为根命令"), Label), Diag.OperationInputs[0], Diag.RootCommand);
			TestTrue(FString::Printf(TEXT("%s：OperationInputs[1] 为 Pass 响应"), Label),
				Diag.OperationInputs[1].StartsWith(TEXT("SubmitResponse(")) && Diag.OperationInputs[1].Contains(TEXT("Action=Pass")));
		}
	};
	VerifyRootAndResponseOrder(DiagDmg3, TEXT("伤害3"));
	VerifyRootAndResponseOrder(DiagDmg4, TEXT("伤害4"));

	// 2. 验证延时牌谓词参数、锦囊目标明细与白名单、回合弃牌具体实体 ID，以及独立操作同参数不误去重。
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19320ULL;
		Req.RuleSetId = TEXT("RULE_V1_DEMO");
		Req.ContentVersion = TEXT("0.1.0-demo");
		Req.BattleSeed = 2026121320ULL;
		Req.Deck.DeckId = TEXT("DECK_S19A_R3_FIDELITY");
		Req.Deck.Name = TEXT("19A第3轮全参数保真牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		Req.Deck.bAllowDiscardRecycle = true;
		// 发牌顺序：实体 1 归座位 0（延时牌）、实体 3 归座位 0（锦囊），其余手牌与实体 9~16 留摸牌堆。
		AddEntry(Req.Deck, TEXT("CARD_DEMO_DELAY_SKIP"), EHeroKillCardSuit::Club, 4, 1);  // 实体 1 发给座位 0
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 5, 1);     // 实体 2 发给座位 1
		AddEntry(Req.Deck, TEXT("CARD_DEMO_DRAW_TWO"), EHeroKillCardSuit::Heart, 6, 1);   // 实体 3 发给座位 0
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Diamond, 7, 1);   // 实体 4 发给座位 1
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart, 8, 12);    // 实体 5~16 分给双方余下手牌与摸牌堆
		Req.CardsById = MakeDemoCardDefs();
		Req.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 2, 2);
		Req.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 8, 8);
		Req.OpeningCardsPerSeat = 4;
		Req.DrawPerTurn = 1;
		Req.EventStackBudget = 16;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("全参数保真对局进入座位 0 出牌"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error));

		// 放置延时牌：核对谓词与效果参数。
		FHeroKillDelayedBinding Binding;
		Binding.EntityCardId = 1;
		Binding.Predicate.bMatchSuit = true;
		Binding.Predicate.Suit = EHeroKillCardSuit::Heart;
		Binding.Predicate.bMatchRank = true;
		Binding.Predicate.RankMin = 2;
		Binding.Predicate.RankMax = 9;
		Binding.bSkipPlayOnFail = true;
		Binding.DrawOnSuccess = 2;
		TestTrue(TEXT("正式放置延时牌"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, Binding, 1, Error));
		const FString DelayEntry = Battle.GetInputHistory().Last();
		TestTrue(TEXT("延时牌记录须含谓词和效果参数"),
			DelayEntry.Contains(TEXT("MatchSuit=1"))
			&& DelayEntry.Contains(TEXT("MatchRank=1"))
			&& DelayEntry.Contains(TEXT("Rank=2..9"))
			&& DelayEntry.Contains(TEXT("SkipPlay=1"))
			&& DelayEntry.Contains(TEXT("Draw=2")));

		// 使用锦囊：核对目标明细与抵消白名单。
		FHeroKillTrickTarget TrickTarget;
		TrickTarget.Seat = 0;
		TrickTarget.EffectKind = 0;
		TrickTarget.Amount = 1;
		TrickTarget.EffectSeat = 0;
		TestTrue(TEXT("正式打出锦囊"), FHeroKillBattleTestAccessor::TryBeginTrickForTest(Battle, 3, { TrickTarget }, { TEXT("CARD_DEMO_NULLIFY") }, Error));
		const FString TrickEntry = Battle.GetInputHistory().Last();
		TestTrue(TEXT("锦囊记录须含目标效果明细与带边界的抵消白名单"),
			TrickEntry.Contains(TEXT("(Seat=0,Kind=0,Amount=1,EffectSeat=0)"))
			&& TrickEntry.Contains(TEXT("Nullify=1:[\"CARD_DEMO_NULLIFY\"]")));
		TestTrue(TEXT("放行锦囊"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve"), 0), Error));

		// 回合弃牌：当前手牌 4 张，体力上限 2，须弃置 2 张并记录具体实体 ID。
		TestTrue(TEXT("结束出牌进入弃牌"), Battle.TryEndPlay(0, Error));
		const TArray<int32> Hand0 = Battle.GetZones().GetHandCards(0);
		TestTrue(TEXT("手牌超限应有至少 4 张"), Hand0.Num() >= 4);
		const TArray<int32> ToDiscard = { Hand0[0], Hand0[1] };
		TestTrue(TEXT("弃置 2 张超限手牌"), Battle.TryDiscardForTurn(0, ToDiscard, Error));
		const FString DiscardEntry = Battle.GetInputHistory().Last();
		const FString ExpectedDiscardCards = FString::Printf(TEXT("Cards=[%d,%d]"), ToDiscard[0], ToDiscard[1]);
		TestTrue(TEXT("回合弃牌记录须含具体实体 ID 列表"), DiscardEntry.Contains(ExpectedDiscardCards));

		// 推进完第 1 轮并进入第 2 轮座位 0 判定：验证两个独立操作合法提交相同参数均保留（出现 2 次）。
		TestTrue(TEXT("结束座位 0 回合"), Battle.TryAdvancePhase(Error));
		TestTrue(TEXT("座位 1 完成完整回合"), AdvanceToPlay(Battle, Error) && EndTurnToNextStart(Battle, 1, Error));
		TestTrue(TEXT("第 2 轮座位 0 再次执行 AdvancePhase(Seat=0,Start->Judgment)"), Battle.TryAdvancePhase(Error));

		int32 SameStartToJudgmentCount = 0;
		for (const FString& Entry : Battle.GetInputHistory())
		{
			if (Entry == TEXT("AdvancePhase(Seat=0,Start->Judgment)"))
			{
				++SameStartToJudgmentCount;
			}
		}
		TestEqual(TEXT("两次独立提交相同参数 AdvancePhase(Seat=0,Start->Judgment) 均须保留"), SameStartToJudgmentCount, 2);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19AR4WhitelistBoundaryTest,
	"HeroKill.S19A.R4.WhitelistBoundaryDiagnostics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 覆盖 S19A-R1-02 第 4 轮恢复条件：
 * 验证杀与锦囊在同种子、预算 1 下，传入含逗号的单项白名单与等价拼接的双项白名单，
 * 以及含引号/反斜杠的白名单时，超限诊断的 RootCommand、OperationInputs、InputSequence 均无歧义区分元素边界。
 */
bool FHeroKillS19AR4WhitelistBoundaryTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19AR2TestInternal;

	auto MakeBudget1Battle = [](uint64 BattleId, const TCHAR* RespCardId, FHeroKillBattle& OutBattle, FString& Error) -> bool
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = BattleId;
		Req.RuleSetId = TEXT("RULE_V1_DEMO");
		Req.ContentVersion = TEXT("0.1.0-demo");
		Req.BattleSeed = 2026121401ULL;
		Req.Deck.DeckId = TEXT("DECK_S19A_R4_WHITELIST");
		Req.Deck.Name = TEXT("19A第4轮白名单边界牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		Req.Deck.bAllowDiscardRecycle = true;
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1); // 实体 1 发给座位 0
		AddEntry(Req.Deck, RespCardId, EHeroKillCardSuit::Diamond, 2, 1);             // 实体 2 发给座位 1
		AddEntry(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart, 5, 4); // 实体 3~6 留摸牌堆
		Req.CardsById = MakeDemoCardDefs();
		Req.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4, 4);
		Req.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4, 3);
		Req.OpeningCardsPerSeat = 1;
		Req.DrawPerTurn = 1;
		Req.EventStackBudget = 1;
		return OutBattle.TryStart(Req, Error) && AdvanceToPlay(OutBattle, Error);
	};

	// 1. 杀防御白名单：单项含逗号 vs 双项数组，以及含引号转义碰撞测试。
	auto RunStrikeCase = [&](uint64 Id, const TArray<FString>& Whitelist, bool bExpectDefendAccepted, FHeroKillBudgetDiagnostic& OutDiag) -> bool
	{
		FHeroKillBattle Battle;
		FString Error;
		if (!MakeBudget1Battle(Id, TEXT("CARD_DEMO_DODGE"), Battle, Error))
		{
			return false;
		}
		if (!FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 3, Whitelist, 1, Error))
		{
			return false;
		}
		if (!bExpectDefendAccepted)
		{
			// 单项含逗号名单下，真实 CARD_DEMO_DODGE 必须被预检拒绝且保留挂起请求。
			TestFalse(TEXT("杀单项含逗号名单应拒绝真实闪"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Defend"), 2), Error));
			TestNotNull(TEXT("预检拒绝后防御请求仍在"), Battle.GetOpenRequest());
		}
		TestFalse(TEXT("杀放弃防御应在扣血前超限拦截"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass"), 0), Error));
		TestEqual(TEXT("杀超限拦截后目标体力保持 3"), Battle.FindPlayer(1)->CurrentHp, 3);
		OutDiag = Battle.GetBudgetDiagnostic();
		return OutDiag.bValid;
	};

	FHeroKillBudgetDiagnostic StrikeSingleComma;
	FHeroKillBudgetDiagnostic StrikeTwoItems;
	FHeroKillBudgetDiagnostic StrikeQuotedSingle;
	TestTrue(TEXT("杀单项含逗号超限诊断有效"), RunStrikeCase(19401ULL, { TEXT("CARD_DEMO_DODGE,CARD_OTHER") }, false, StrikeSingleComma));
	TestTrue(TEXT("杀双项名单超限诊断有效"), RunStrikeCase(19402ULL, { TEXT("CARD_DEMO_DODGE"), TEXT("CARD_OTHER") }, true, StrikeTwoItems));
	TestTrue(TEXT("杀含引号单项超限诊断有效"), RunStrikeCase(19403ULL, { TEXT("CARD_DEMO_DODGE\",\"CARD_OTHER") }, false, StrikeQuotedSingle));

	TestNotEqual(TEXT("杀 RootCommand 必须区分单项含逗号与双项名单"), StrikeSingleComma.RootCommand, StrikeTwoItems.RootCommand);
	TestTrue(TEXT("杀 OperationInputs 必须区分元素边界"), StrikeSingleComma.OperationInputs != StrikeTwoItems.OperationInputs);
	TestTrue(TEXT("杀 InputSequence 必须区分元素边界"), StrikeSingleComma.InputSequence != StrikeTwoItems.InputSequence);
	TestNotEqual(TEXT("杀 RootCommand 必须区分含引号单项与双项名单"), StrikeQuotedSingle.RootCommand, StrikeTwoItems.RootCommand);
	TestTrue(TEXT("杀单项名单应含元素数 1"), StrikeSingleComma.RootCommand.Contains(TEXT("Responses=1:[\"CARD_DEMO_DODGE,CARD_OTHER\"]")));
	TestTrue(TEXT("杀双项名单应含元素数 2"), StrikeTwoItems.RootCommand.Contains(TEXT("Responses=2:[\"CARD_DEMO_DODGE\",\"CARD_OTHER\"]")));

	// 2. 锦囊抵消白名单：单项含逗号 vs 双项数组。
	auto RunTrickCase = [&](uint64 Id, const TArray<FString>& NullifyList, bool bExpectNullifyAccepted, FHeroKillBudgetDiagnostic& OutDiag) -> bool
	{
		FHeroKillBattle Battle;
		FString Error;
		if (!MakeBudget1Battle(Id, TEXT("CARD_DEMO_NULLIFY"), Battle, Error))
		{
			return false;
		}
		FHeroKillTrickTarget Target;
		Target.Seat = 1;
		Target.EffectKind = 1;
		Target.Amount = 3;
		Target.EffectSeat = 1;
		if (!FHeroKillBattleTestAccessor::TryBeginTrickForTest(Battle, 1, { Target }, NullifyList, Error))
		{
			return false;
		}
		if (!bExpectNullifyAccepted)
		{
			TestFalse(TEXT("锦囊单项含逗号名单应拒绝真实抵消牌"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Nullify"), 2), Error));
			TestNotNull(TEXT("预检拒绝后抵消请求仍在"), Battle.GetOpenRequest());
		}
		TestFalse(TEXT("锦囊放行致命伤害应在扣血前超限拦截"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve"), 0), Error));
		TestEqual(TEXT("锦囊超限拦截后目标体力保持 3"), Battle.FindPlayer(1)->CurrentHp, 3);
		OutDiag = Battle.GetBudgetDiagnostic();
		return OutDiag.bValid;
	};

	FHeroKillBudgetDiagnostic TrickSingleComma;
	FHeroKillBudgetDiagnostic TrickTwoItems;
	TestTrue(TEXT("锦囊单项含逗号超限诊断有效"), RunTrickCase(19404ULL, { TEXT("CARD_DEMO_NULLIFY,CARD_OTHER") }, false, TrickSingleComma));
	TestTrue(TEXT("锦囊双项名单超限诊断有效"), RunTrickCase(19405ULL, { TEXT("CARD_DEMO_NULLIFY"), TEXT("CARD_OTHER") }, true, TrickTwoItems));

	TestNotEqual(TEXT("锦囊 RootCommand 必须区分单项含逗号与双项名单"), TrickSingleComma.RootCommand, TrickTwoItems.RootCommand);
	TestTrue(TEXT("锦囊 OperationInputs 必须区分元素边界"), TrickSingleComma.OperationInputs != TrickTwoItems.OperationInputs);
	TestTrue(TEXT("锦囊 InputSequence 必须区分元素边界"), TrickSingleComma.InputSequence != TrickTwoItems.InputSequence);
	TestTrue(TEXT("锦囊单项名单应含元素数 1"), TrickSingleComma.RootCommand.Contains(TEXT("Nullify=1:[\"CARD_DEMO_NULLIFY,CARD_OTHER\"]")));
	TestTrue(TEXT("锦囊双项名单应含元素数 2"), TrickTwoItems.RootCommand.Contains(TEXT("Nullify=2:[\"CARD_DEMO_NULLIFY\",\"CARD_OTHER\"]")));
	return true;
}
