// 版权与工程归属：HeroKill
// 职责：专项核验 164 项目录中 15 个查询/记录项（M01、C01、C15、A01、S10、S11、P01～P04、Q01～Q05）及 T12/H16 同步的实际入口、载荷与零副作用负例。
// 依赖：AutomationTest、HKBattleFlowKernel.h、HKPrecheckService.h、HKAtomicCatalog.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头测试，全部沿真实 FHKBattleFlowKernel 路径运行，零 UObject、零 I/O。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKAtomicCatalog.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Kernel/HKPrecheckService.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28C12Payloads
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakePayloadConfig(uint64 Id)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2;
		Cfg.BaseDrawPerTurn = 2;
		Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_28C12_PAYLOAD");
		Cfg.Deck.Name = TEXT("目录载荷测试牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;

		const TCHAR* CardIds[12] = {
			TEXT("CARD_STRIKE"), TEXT("CARD_OTHER"), TEXT("CARD_OFF_HORSE"), TEXT("CARD_TALLY"),
			TEXT("CARD_WEAPON_R3"), TEXT("CARD_DODGE"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER"),
			TEXT("CARD_OTHER"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER"), TEXT("CARD_OTHER")
		};
		for (int32 i = 0; i < 12; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = CardIds[i];
			E.Suit = (i % 2 == 0) ? EHeroKillCardSuit::Spade : EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical((i % 13) + 1, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}

		for (int32 s = 0; s < 4; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4;
			Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}

		FHKCardEquipRuleInfo W3;
		W3.CardId = TEXT("CARD_WEAPON_R3");
		W3.Slot = EHeroKillEquipmentSlot::Weapon;
		W3.AttackRange = 3;
		W3.bIsEquipment = true;
		Cfg.EquipRulesByCardId.Add(W3.CardId, W3);

		FHKCardEquipRuleInfo OffH;
		OffH.CardId = TEXT("CARD_OFF_HORSE");
		OffH.Slot = EHeroKillEquipmentSlot::OffensiveHorse;
		OffH.OffensiveDistanceDelta = -1;
		OffH.bIsEquipment = true;
		Cfg.EquipRulesByCardId.Add(OffH.CardId, OffH);

		FHKCardEquipRuleInfo Tally;
		Tally.CardId = TEXT("CARD_TALLY");
		Tally.Slot = EHeroKillEquipmentSlot::Weapon;
		Tally.AttackRange = 1;
		Tally.bGrantsUnlimitedStrike = true;
		Tally.bIsEquipment = true;
		Cfg.EquipRulesByCardId.Add(Tally.CardId, Tally);
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28C12_13_CatalogPayloadsTest,
	"HeroKill.M6.Catalog.QueryRecordPayloadsAndNegativeGuards",
	HeroKillS28C12Payloads::Flags)
bool FHeroKillS28C12_13_CatalogPayloadsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28C12Payloads;

	// 0. 核对 15 个查询/记录项与 T12 均在 164 目录中登记且为零发动职责
	const TArray<FString> TargetCodes = {
		TEXT("T12"), TEXT("M01"), TEXT("C01"), TEXT("C15"), TEXT("A01"),
		TEXT("S10"), TEXT("S11"), TEXT("P01"), TEXT("P02"), TEXT("P03"), TEXT("P04"),
		TEXT("Q01"), TEXT("Q02"), TEXT("Q03"), TEXT("Q04"), TEXT("Q05")
	};
	for (const FString& Code : TargetCodes)
	{
		const FHKAtomicMomentDescriptor* Desc = FHKAtomicCatalog::FindByCode(Code);
		if (!TestNotNull(Code + TEXT(" 存在于目录"), Desc)) return false;
		TestFalse(Code + TEXT(" 为查询或记录项，零发动职责"), Desc->HasDispatchResponsibility());
	}

	// 1. M01（拟移牌）、C01（使用资格）、A01（距离范围次数）、C15（有效花色）、T12/H16（上限同步）
	{
		FHKBattleFlowStartConfig Cfg = MakePayloadConfig(12131ULL);
		FHKBattleFlowKernel K;
		FString Err;
		if (!TestTrue(TEXT("载荷校验局开局"), K.TryStart(Cfg, Err))) return false;

		const TArray<int32> Hand0 = K.GetZones().GetHandCards(0);
		if (!TestTrue(TEXT("席 0 持有 2 张初始牌"), Hand0.Num() == 2)) return false;
		const int32 StrikeId = Hand0[0];
		const int32 WeaponId = Hand0[1];
		const uint64 Seq0 = K.GetZones().GetLastMoveSeq();

		// M01：合法移牌预检通过；重复实体与错源位置拒绝且零移牌
		FHeroKillCardMoveBatchRequest GoodBatch;
		FHeroKillCardMoveItem Item1;
		Item1.EntityCardId = StrikeId;
		Item1.FromLocation = FHeroKillCardLocation::MakeHand(0);
		Item1.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		GoodBatch.Items.Add(Item1);
		TestTrue(TEXT("M01 合法移牌预检通过"), FHKPrecheckService::ValidateMoveBatch(K.GetZones(), GoodBatch, Err));
		TestEqual(TEXT("M01 只读零移牌"), K.GetZones().GetLastMoveSeq(), Seq0);

		FHeroKillCardMoveBatchRequest DupBatch = GoodBatch;
		DupBatch.Items.Add(Item1);
		TestFalse(TEXT("M01 重复实体预检拒绝"), FHKPrecheckService::ValidateMoveBatch(K.GetZones(), DupBatch, Err));
		TestFalse(TEXT("M01 拒绝带中文原因"), Err.IsEmpty());

		FHeroKillCardMoveBatchRequest WrongFromBatch;
		FHeroKillCardMoveItem BadItem = Item1;
		BadItem.FromLocation = FHeroKillCardLocation::MakeHand(1);
		WrongFromBatch.Items.Add(BadItem);
		TestFalse(TEXT("M01 错源位置预检拒绝"), FHKPrecheckService::ValidateMoveBatch(K.GetZones(), WrongFromBatch, Err));
		TestEqual(TEXT("M01 拒绝后零移牌"), K.GetZones().GetLastMoveSeq(), Seq0);

		// A01 + C01：未装武器时 0->2 距离 2 超出射程 1 拒绝；实装射程 3 武器后 0->2 通过，模拟弃武器再拒绝
		TArray<FHeroKillPlayerState> Players;
		for (int32 s = 0; s < 4; ++s) { Players.Add(*K.FindPlayer(s)); }
		const TSet<int32> EmptyExcl;
		int32 RangeBefore = 0, QuotaBefore = 0;
		bool bUnlimitedBefore = false;
		FHKPrecheckService::QueryAttackRangeAndStrikeQuota(
			K.GetZones(), Cfg.EquipRulesByCardId, 0, EmptyExcl, 1, 0, RangeBefore, bUnlimitedBefore, QuotaBefore);
		TestEqual(TEXT("A01 空装基础射程 1"), RangeBefore, 1);
		TestFalse(TEXT("A01 空装非无限杀"), bUnlimitedBefore);
		TestEqual(TEXT("A01 剩余杀次数 1"), QuotaBefore, 1);
		TestEqual(TEXT("A01 4席环距 0->2 为 2"),
			FHKPrecheckService::ComputeEffectiveDistance(Players, K.GetZones(), Cfg.EquipRulesByCardId, 0, 2, EmptyExcl), 2);

		FHKPaymentPrecheckInput C01In;
		C01In.ActorSeat = 0;
		C01In.bIsPlayPhase = true;
		C01In.bIsStrikeIntent = true;
		C01In.bRequireAttackRange = true;
		C01In.MinTargets = 1;
		C01In.MaxTargets = 1;
		C01In.TargetSeats = { 2 };
		C01In.BackingCardIds = { StrikeId };
		const FHKPaymentPrecheckResult C01Fail = FHKPrecheckService::CheckUseEligibility(Players, K.GetZones(), Cfg.EquipRulesByCardId, C01In);
		TestFalse(TEXT("C01 空装打距 2 目标拒绝"), C01Fail.bValid);
		TestFalse(TEXT("C01 拒绝带原因"), C01Fail.RejectReason.IsEmpty());
		TestEqual(TEXT("C01 拒绝零移牌"), K.GetZones().GetLastMoveSeq(), Seq0);

		TestTrue(TEXT("正式装入射程 3 武器"), K.TryPlayEquipment(0, WeaponId, Err));
		const FHKPaymentPrecheckResult C01Pass = FHKPrecheckService::CheckUseEligibility(Players, K.GetZones(), Cfg.EquipRulesByCardId, C01In);
		TestTrue(TEXT("C01 装武器后打距 2 合法"), C01Pass.bValid);
		TestEqual(TEXT("C01 载荷回传有效射程 3"), C01Pass.EffectiveAttackRange, 3);
		TestEqual(TEXT("C01 载荷回传目标距离 2"), C01Pass.ComputedTargetDistances, TArray<int32>{ 2 });
		TestEqual(TEXT("C01 载荷回传剩余杀次数 1"), C01Pass.RemainingStrikeQuota, 1);

		// C01 模拟排除武器作底牌时射程回落 1 -> 拒绝
		FHKPaymentPrecheckInput C01DropWeapon = C01In;
		C01DropWeapon.BackingCardIds = { WeaponId };
		const FHKPaymentPrecheckResult C01DropRes = FHKPrecheckService::CheckUseEligibility(Players, K.GetZones(), Cfg.EquipRulesByCardId, C01DropWeapon);
		TestFalse(TEXT("C01 模拟弃武器后超距拒绝"), C01DropRes.bValid);
		TestEqual(TEXT("C01 模拟弃武器后射程回落 1"), C01DropRes.EffectiveAttackRange, 1);

		// C15：有效花色查询（物理牌面不变，规则生效后仅有效花色改写）
		const FHeroKillEntityCard* StrikeCard = K.GetZones().FindEntityCard(StrikeId);
		if (!TestNotNull(TEXT("找到实体杀"), StrikeCard)) return false;
		const EHeroKillCardSuit OrigSuit = StrikeCard->Suit;
		TestEqual(TEXT("C15 无规则时返回物理花色"), K.QueryEffectiveSuit(0, *StrikeCard), OrigSuit);
		FHKEffectiveSuitRule SuitRule;
		SuitRule.OwnerSeat = 0;
		SuitRule.FromSuit = OrigSuit;
		SuitRule.ToSuit = EHeroKillCardSuit::Diamond;
		SuitRule.StableRuleKey = TEXT("RULE_C15_DIAMOND");
		K.TestOnly_AddEffectiveSuitRule(SuitRule);
		TestEqual(TEXT("C15 规则生效后返回改写花色"), K.QueryEffectiveSuit(0, *StrikeCard), EHeroKillCardSuit::Diamond);
		TestEqual(TEXT("C15 异席不受席 0 规则影响"), K.QueryEffectiveSuit(1, *StrikeCard), OrigSuit);
		TestEqual(TEXT("C15 不改写物理实体花色"), K.GetZones().FindEntityCard(StrikeId)->Suit, OrigSuit);

		// T12 + H16：上限不变不发 H16；变更后 H16 与 T12 手牌上限查询同步
		const int32 H16Before = K.CountFactsByMoment(EHKAtomicMoment::H16);
		TestEqual(TEXT("T12 初始手牌上限 4"), K.GetHandLimit(0), 4);
		TestTrue(TEXT("H16 同值不变返回成功"), K.TestOnly_ChangeMaxHp(0, 4, Err));
		TestEqual(TEXT("H16 同值不发布事实"), K.CountFactsByMoment(EHKAtomicMoment::H16), H16Before);
		TestTrue(TEXT("H16 降低体力上限至 3"), K.TestOnly_ChangeMaxHp(0, 3, Err));
		TestEqual(TEXT("H16 真实变化发布 1 次"), K.CountFactsByMoment(EHKAtomicMoment::H16), H16Before + 1);
		TestEqual(TEXT("T12 手牌上限同步为 3"), K.GetHandLimit(0), 3);
	}

	// 2. S10/S11（等待选择与选择结束）、P01～P04（概率资格/跳过/已判/效果入账）、Q01～Q04（根/子入栈退出与完成）
	{
		FHeroKillSkillDefinition ProbSkill = HKLoadoutParity::MakeSkill(
			TEXT("SKILL_PAYLOAD_PROB"),
			EHeroKillSkillTriggerMode::OptionalTrigger,
			TEXT("AfterDealDamage"),
			TEXT("Self"),
			5000,
			HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		FHKLoadoutTestRequest BaseReq = HeroKillS21TestInternal::MakeBaseRequest(
			12132ULL, 12132ULL, { ProbSkill.SkillId }, {}, { { ProbSkill.SkillId, ProbSkill } });

		FHKBattleFlowStartConfig Cfg = HKLoadoutParity::MakeConfig(BaseReq, true);
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_STRIKE");
		Cfg.Deck.Entries[1].CardId = TEXT("CARD_OTHER");
		Cfg.OpeningCardsPerSeat = 1;

		// 2A. P02 跳过判定负例（玩家放弃可选概率技 -> 零抽样、自然分母 0、进入 Declined 漏斗）
		{
			FHKBattleFlowKernel K;
			FString Err;
			if (!TestTrue(TEXT("概率放弃局开局"), K.TryStart(Cfg, Err))) return false;
			FHKStrikeActionInput Strike;
			Strike.AttackerSeat = 0;
			Strike.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
			Strike.TargetSeats = { 1 };
			Strike.EffectiveCardId = TEXT("CARD_DEMO_STRIKE");
			uint64 RootEv = 0ULL;
			const uint64 SkillDraws0 = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
			if (!TestTrue(TEXT("出杀开启 Q01 根操作"), K.TryBeginStrike(Strike, RootEv, Err))) return false;

			// Q01/Q02/S10 校验：挂起于防御请求，根事件、栈深、请求载荷完整
			TestEqual(TEXT("Q01 根事件登记"), K.GetBudget().ActiveRootEventId, RootEv);
			TestTrue(TEXT("Q02 帧栈入栈深度 > 0"), K.GetFrameStackDepth() > 0);
			TestTrue(TEXT("S10 存在开放等待请求"), K.HasOpenRequest());
			const FHKDecisionRequest OpenDef = K.GetOpenRequest();
			TestEqual(TEXT("S10 局号载荷一致"), OpenDef.BattleId, 12132ULL);
			TestEqual(TEXT("S10 应答席为 1"), OpenDef.ResponderSeat, 1);
			TestTrue(TEXT("S10 源事件非零"), OpenDef.SourceEventId != 0ULL);

			// 错席拒绝不改 S10 且不触发 S11
			FHKFlowDecisionSubmission BadSub = HKLoadoutParity::Reply(K, false);
			BadSub.ResponderSeat = 0;
			TestFalse(TEXT("错席拒绝保持 S10"), K.SubmitDecision(BadSub, Err));
			TestEqual(TEXT("拒绝后 S10 序号不变"), K.GetOpenRequest().RequestSeq, OpenDef.RequestSeq);

			// 放弃防御 -> 进入伤后技能询问（S10 换号）-> 放弃概率技（P02 跳过）
			TestTrue(TEXT("放弃防御"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
			TestEqual(TEXT("进入概率技确认 S10"), K.GetOpenRequest().PromptKey, ProbSkill.SkillId);
			TestTrue(TEXT("S10 新请求序号递增"), K.GetOpenRequest().RequestSeq > OpenDef.RequestSeq);
			TestTrue(TEXT("放弃概率技"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));

			// S11 / Q03 / Q04 / P02 核验
			TestFalse(TEXT("S11 选择结束无开放请求"), K.HasOpenRequest());
			TestEqual(TEXT("Q03/Q04 帧栈退空"), K.GetFrameStackDepth(), 0);
			TestEqual(TEXT("Q04 预留归零"), K.GetBudget().ReservedCount, 0);
			TestEqual(TEXT("P02 放弃零抽样"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillDraws0);
			const TArray<FHKProbJudgmentRecord>& DeclRecs = K.GetProbabilityRuntime().GetRecords();
			TestTrue(TEXT("P02 放弃无自然判定记录且自然抽样为 0"),
				!DeclRecs.ContainsByPredicate([](const FHKProbJudgmentRecord& R) { return R.bNatural; }));
		}

		// 2B. P01/P03/P04 正例（确认并自然判定成功 -> P03 已判 + P04 效果完成入账）
		{
			FHKBattleFlowKernel K;
			FString Err;
			if (!TestTrue(TEXT("概率生效局开局"), K.TryStart(Cfg, Err))) return false;
			FHKStrikeActionInput Strike;
			Strike.AttackerSeat = 0;
			Strike.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
			Strike.TargetSeats = { 1 };
			Strike.EffectiveCardId = TEXT("CARD_DEMO_STRIKE");
			uint64 RootEv = 0ULL;
			if (!TestTrue(TEXT("出杀"), K.TryBeginStrike(Strike, RootEv, Err))) return false;
			TestTrue(TEXT("放弃防御"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
			TestEqual(TEXT("停于概率技确认"), K.GetOpenRequest().PromptKey, ProbSkill.SkillId);
			const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
			const uint64 SkillDrawsBefore = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
			TestTrue(TEXT("确认发动概率技"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
			TestFalse(TEXT("结清无请求"), K.HasOpenRequest());
			TestEqual(TEXT("P01/P03 消耗恰好 1 次技能随机流"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillDrawsBefore + 1ULL);
			const TArray<FHKProbJudgmentRecord>& Recs = K.GetProbabilityRuntime().GetRecords();
			if (!TestEqual(TEXT("P03 产生 1 条概率判定记录"), Recs.Num(), 1)) return false;
			TestTrue(TEXT("P03 记录为自然抽样且阈值 5000"), Recs[0].bNatural && Recs[0].FinalThreshold == 5000);
			TestTrue(TEXT("P04 效果完成入账标记为 true"), Recs[0].bEffectFinalized);
			TestEqual(TEXT("P04 生效标志与实际摸牌一致"), Recs[0].bEffectApplied, K.GetZones().GetHandCards(0).Num() == HandBefore + 1);
			FHeroKillFunnelKey FKey;
			FKey.SourceId = ProbSkill.SkillId;
			FKey.Level = Recs[0].Level;
			FKey.JudgmentUnit = Recs[0].UnitLabel;
			FKey.FinalThreshold = Recs[0].FinalThreshold;
			const FHeroKillFunnelCounts* Funnel = K.GetProbabilityRuntime().GetFunnel().Find(FKey);
			TestTrue(TEXT("P03/P04 漏斗自然分母为 1"), Funnel != nullptr && Funnel->NaturalJudgments == 1);
		}
	}

	// 3. Q05（异常暂停记录与冻结负例）
	{
		FHKBattleFlowStartConfig Cfg = MakePayloadConfig(12133ULL);
		Cfg.MaxRootBudget = 1; // 仅够根操作，伤害子帧将触发 BudgetExceeded
		FHKBattleFlowKernel K;
		FString Err;
		if (!TestTrue(TEXT("Q05 紧预算局开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 0;
		Strike.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
		Strike.TargetSeats = { 1 };
		uint64 RootEv = 0ULL;
		TestTrue(TEXT("发起杀并停于防御"), K.TryBeginStrike(Strike, RootEv, Err));
		TestFalse(TEXT("放弃防御触发伤害子帧超预算返回 false 并封口"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("Q05 异常暂停置为 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("Q05 诊断码为 BudgetExceeded"), K.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
		TestEqual(TEXT("Q05 诊断根事件与实际根一致"), K.GetDiagnostic().RootEventId, RootEv);
		TestFalse(TEXT("Q05 诊断包含中文原因"), K.GetDiagnostic().Reason.IsEmpty());
		TestFalse(TEXT("Q05 故障后清请求"), K.HasOpenRequest());
		TestEqual(TEXT("Q05 故障后清帧栈"), K.GetFrameStackDepth(), 0);
		TestFalse(TEXT("Q05 故障冻结后禁止推进"), K.TryAdvancePhase(Err));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
