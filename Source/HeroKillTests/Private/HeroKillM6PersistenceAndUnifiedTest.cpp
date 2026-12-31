// 版权与工程归属：HeroKill
// 职责：完成 Step M6 的 M2-D04 跨层持久化冷重启复验（SQLite 写→重开回读→新内核 FHKBattleFlowKernel 开局结算与幂等落库）及 M1～M3 跨阶段业务链统一状态贯通验证。
// 依赖：HeroKillCore/Kernel、HeroKillData/Storage、HeroKillLoadoutParityFixture.h、HeroKillS27TestFixture.h。
// 生命周期边界：Editor 专属 AutomationTest，持久化仅写 Saved/TempM6D04Tests 隔离目录，零触碰真实用户存档。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "HeroKillS27TestFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"
#include "Seals/HeroKillSingleHeroLoadout.h"
#include "Storage/HeroKillLoadoutValidator.h"
#include "Storage/HeroKillProgressionService.h"
#include "Storage/HeroKillStorageService.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM6D04Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeNewKernelConfigFromPersisted(
		const FHeroKillGameDataSnapshot& Snap,
		EHeroKillLoadoutMode Mode,
		int32 HeroStar,
		int32 HeroLevel,
		const TArray<FHeroKillSealSlot>& Seat0Slots,
		uint64 BattleId = 6027ULL,
		const TCHAR* OverrideTiming = TEXT("OnPhaseStart"))
	{
		FHeroKillGameDataSnapshot LocalSnap = Snap;
		if (FHeroKillSkillDefinition* Sk = LocalSnap.SkillsById.Find(TEXT("SKILL_INNATE_A")))
		{
			Sk->ListenTiming = OverrideTiming;
		}
		FHKLoadoutTestRequest Req = HeroKillS27TestInternal::MakeS27BattleRequest(LocalSnap, Mode, HeroStar, HeroLevel, Seat0Slots);
		Req.BattleId = BattleId;
		Req.BattleSeed = BattleId;
		return HKLoadoutParity::MakeConfig(Req, false);
	}
}

// M2-D04：SQLite 持久化写入 → 关闭重开冷回读 → 新内核 FHKBattleFlowKernel 开局、阈值/日志/摸牌/诊断一致性与幂等战绩结算
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM6D04PersistenceRoundTripTest, "HeroKill.M6.D04.PersistenceRoundTripAndNewKernelSettlement", HeroKillM6D04Tests::Flags)
bool FHKM6D04PersistenceRoundTripTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS27TestInternal;
	using namespace HeroKillM6D04Tests;
	const FHeroKillGameDataSnapshot Snap = MakeS27Snapshot();

	FScopedS27TempDir TempDir(TEXT("M6D04_RoundTrip"));
	const FHeroKillStorageOptions Opts = MakeS27Options(TempDir.DirPath);
	int64 MainLegalInst = 0, OfficialSupInst = 0, Greed1Inst = 0, Greed2Inst = 0, DupInnateInst = 0;

	// 1. 写入阶段：建立英雄名册、发放合法主印 + 正式 5 星 10 级独立辅印、持久化装配并校验负例拒绝
	{
		FHeroKillStorageService WriteSvc;
		if (!TestTrue(TEXT("打开隔离库写入配装"), WriteSvc.OpenOrInitialize(Opts).bSuccess)) return false;
		FHeroKillProgressionService Prog(WriteSvc, FHeroKillProgressionConfig::MakeDefaultConfig(), &Snap);
		TestTrue(TEXT("写入五星十级英雄"), Prog.UpsertHeroRosterEntry({ TEXT("HERO_S27_A"), 5, 10, 0, true }).bSuccess);
		TestTrue(TEXT("发放合法普通主印"), Prog.DebugGrantSeal(TEXT("MSEAL_B"), EHeroKillSealCategory::Main, 3, 1, MainLegalInst).bSuccess);
		TestTrue(TEXT("发放正式 5 星 10 级独立辅印"), Prog.DebugGrantSeal(TEXT("SSEAL_OFFICIAL_ACT"), EHeroKillSealCategory::Support, 5, 10, OfficialSupInst).bSuccess);
		TestTrue(TEXT("发放 1 星杀之贪"), Prog.DebugGrantSeal(TEXT("SSEAL_GREED_1"), EHeroKillSealCategory::Support, 1, 1, Greed1Inst).bSuccess);
		TestTrue(TEXT("发放 2 星杀之贪"), Prog.DebugGrantSeal(TEXT("SSEAL_GREED_2"), EHeroKillSealCategory::Support, 2, 1, Greed2Inst).bSuccess);
		TestTrue(TEXT("发放重自带主印"), Prog.DebugGrantSeal(TEXT("MSEAL_DUP_INNATE"), EHeroKillSealCategory::Main, 3, 1, DupInnateInst).bSuccess);
		TestTrue(TEXT("持久化装配合法主印至主槽 0"), Prog.EquipSealToHero(TEXT("HERO_S27_A"), EHeroKillSealCategory::Main, 0, MainLegalInst, Snap, true).bSuccess);
		TestTrue(TEXT("持久化装配正式 10 级独立辅印至辅槽 0"), Prog.EquipSealToHero(TEXT("HERO_S27_A"), EHeroKillSealCategory::Support, 0, OfficialSupInst, Snap, true).bSuccess);
		TestFalse(TEXT("持久化拒绝重自带主印"), Prog.EquipSealToHero(TEXT("HERO_S27_A"), EHeroKillSealCategory::Main, 1, DupInnateInst, Snap, true).bSuccess);
	}

	// 2. 冷重启回读阶段：新开 StorageService 实例从磁盘 SQLite 回读星级、等级、主/辅印槽位与实例号，直接驱动新内核
	TArray<FHeroKillSealSlot> ReloadedSlots;
	FHeroKillHeroRosterEntry ReloadedHero;
	{
		FHeroKillStorageService ReadSvc;
		if (!TestTrue(TEXT("冷重启重新打开隔离库"), ReadSvc.OpenOrInitialize(Opts).bSuccess)) return false;
		FHeroKillProgressionService ReadProg(ReadSvc, FHeroKillProgressionConfig::MakeDefaultConfig(), &Snap);
		TestTrue(TEXT("冷回读英雄星级与等级"), ReadProg.GetHeroRosterEntry(TEXT("HERO_S27_A"), ReloadedHero).bSuccess);
		TestEqual(TEXT("冷回读星级为 5"), ReloadedHero.Star, 5);
		TestEqual(TEXT("冷回读等级为 10"), ReloadedHero.Level, 10);

		TArray<int64> ReloadedInstIds;
		TestTrue(TEXT("冷回读英雄配装槽位与实例号"), ReadProg.GetHeroEquippedSlots(TEXT("HERO_S27_A"), ReloadedSlots, ReloadedInstIds).bSuccess);
		if (!TestEqual(TEXT("回读恰好 2 个槽位（1 主 + 1 辅）"), ReloadedSlots.Num(), 2)) return false;
		TestEqual(TEXT("实例号数组长度一致"), ReloadedInstIds.Num(), 2);
		bool bFoundMain = false, bFoundSup = false;
		for (int32 i = 0; i < ReloadedSlots.Num(); ++i)
		{
			if (ReloadedSlots[i].Category == EHeroKillSealCategory::Main && ReloadedSlots[i].SlotIndex == 0
				&& ReloadedSlots[i].SealId == TEXT("MSEAL_B") && ReloadedSlots[i].Level == 1 && ReloadedInstIds[i] == MainLegalInst)
			{
				bFoundMain = true;
			}
			if (ReloadedSlots[i].Category == EHeroKillSealCategory::Support && ReloadedSlots[i].SlotIndex == 0
				&& ReloadedSlots[i].SealId == TEXT("SSEAL_OFFICIAL_ACT") && ReloadedSlots[i].Level == 10 && ReloadedInstIds[i] == OfficialSupInst)
			{
				bFoundSup = true;
			}
		}
		TestTrue(TEXT("冷回读合法主印槽位/等级/实例号严格匹配"), bFoundMain);
		TestTrue(TEXT("冷回读正式辅印槽位/等级/实例号严格匹配"), bFoundSup);

		// 四入口同夹具一致性：使用冷回读的星级与等级（零手填）
		const auto DataRes = FHeroKillLoadoutValidator::ValidateSingleHero(EHeroKillLoadoutMode::Official, TEXT("HERO_S27_A"), ReloadedHero.Star, ReloadedHero.Level, ReloadedSlots, Snap);
		const auto AiRes = FHeroKillProgressionService::ValidateAiVirtualLoadout(TEXT("HERO_S27_A"), ReloadedHero.Star, ReloadedHero.Level, ReloadedSlots, Snap);
		TestTrue(TEXT("回读后 Data 校验通过"), DataRes.bValid && DataRes.BindingDiagnostics.IsEmpty());
		TestTrue(TEXT("回读后 AI 预检通过"), AiRes.bValid);

		FHKBattleFlowKernel K;
		FString Err;
		if (!TestTrue(TEXT("回读配装直启新内核"), K.TryStart(MakeNewKernelConfigFromPersisted(Snap, EHeroKillLoadoutMode::Official, ReloadedHero.Star, ReloadedHero.Level, ReloadedSlots, 60271ULL), Err)))
		{
			AddError(Err);
			return false;
		}
		TestTrue(TEXT("新内核绑定诊断为空"), K.GetSeatLoadoutDiagnostics(0).IsEmpty());
		const FHKSourceInstance* MainSrc = HKLoadoutParity::FindSource(K, 0, TEXT("SKILL_MAIN_B"), 0);
		const FHKSourceInstance* InnateSrc = HKLoadoutParity::FindSource(K, 0, TEXT("SKILL_INNATE_A"));
		TestNotNull(TEXT("冷回读主印技能来源已在注册表生效"), MainSrc);
		TestNotNull(TEXT("自带技能来源已在注册表生效"), InnateSrc);
		const auto PreviewEff = HKLoadoutParity::Resolve(K, InnateSrc, 0);
		FHeroKillProbPipelineResult PreviewPipe;
		TestTrue(TEXT("预览有效定义求值为 4900bp"), PreviewEff.IsSet()
			&& FHeroKillProbPipeline::TryEvaluate(PreviewEff->Definition.BaseProbBp, PreviewEff->ProbModifiers, PreviewPipe, Err)
			&& PreviewPipe.Final == 4900);

		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("推进至技能确认窗口"), HKLoadoutParity::AdvanceToSkillAsk(K, Err));
		K.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		TestTrue(TEXT("确认发动技能"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
		const auto& Recs = K.GetProbabilityRuntime().GetRecords();
		if (TestTrue(TEXT("产生概率记录"), !Recs.IsEmpty()))
		{
			TestEqual(TEXT("运行时阈值与预览一致（4900bp）"), Recs.Last().FinalThreshold, PreviewPipe.Final);
			TestTrue(TEXT("锁定修正日志含 MOD_OFF_ACT_PROB"), FString::Join(Recs.Last().LockedModifierLog, TEXT(" ")).Contains(TEXT("MOD_OFF_ACT_PROB")));
		}
		TestTrue(TEXT("推进至出牌阶段"), HKLoadoutParity::AdvanceToPlay(K, Err));
		TestEqual(TEXT("技能摸 1 + 阶段摸 1 共净增 2 牌"), K.GetZones().GetHandCards(0).Num(), HandBefore + 2);

		// 3. 负例验证：新内核同步拒绝原生专属、重自带技能与跨星同种叠装
		FHKBattleFlowKernel BadK;
		TestFalse(TEXT("新内核拒绝原生专属主印"), BadK.TryStart(MakeNewKernelConfigFromPersisted(Snap, EHeroKillLoadoutMode::Official, ReloadedHero.Star, ReloadedHero.Level, { { EHeroKillSealCategory::Main, 0, TEXT("MSEAL_EX"), 1 } }, 60272ULL), Err));
		TestFalse(TEXT("新内核拒绝重自带主印"), BadK.TryStart(MakeNewKernelConfigFromPersisted(Snap, EHeroKillLoadoutMode::Official, ReloadedHero.Star, ReloadedHero.Level, { { EHeroKillSealCategory::Main, 0, TEXT("MSEAL_DUP_INNATE"), 1 } }, 60273ULL), Err));
		TestFalse(TEXT("新内核拒绝跨星同种叠装"), BadK.TryStart(MakeNewKernelConfigFromPersisted(Snap, EHeroKillLoadoutMode::Official, ReloadedHero.Star, ReloadedHero.Level, {
			{ EHeroKillSealCategory::Support, 0, TEXT("SSEAL_GREED_1"), 1 },
			{ EHeroKillSealCategory::Support, 1, TEXT("SSEAL_GREED_2"), 1 }
		}, 60274ULL), Err));

		// 4. 在同局新内核 K 内完成真实击杀终局，直接取 K 的真实终局状态驱动 SQLite 单事务幂等结算
		FHKDamageInput Lethal; Lethal.SourceSeat = 0; Lethal.TargetSeat = 1; Lethal.BaseAmount = 4; Lethal.Category = EHKDamageCategory::Strike;
		uint64 KillEv = 0ULL;
		TestTrue(TEXT("同局 K 发起致死伤害"), K.TryBeginDamage(Lethal, KillEv, Err));
		TestTrue(TEXT("结清濒死救援进入终局"), HKLoadoutParity::DeclineAll(K, Err));
		TestEqual(TEXT("同局 K 真实终局为 AllyWin"), K.GetOutcome(), EHKBattleOutcome::AllyWin);

		FHeroKillBattleSettlementRequest SettleReq;
		SettleReq.BattleId = static_cast<int64>(K.GetBattleId());
		SettleReq.RuleSetId = Snap.RuleSetId;
		SettleReq.ContentVersion = Snap.ContentVersion;
		SettleReq.AlgorithmVersion = TEXT("M6_KERNEL");
		SettleReq.BattleSeed = static_cast<int64>(K.GetBattleId());
		SettleReq.Outcome = (K.GetOutcome() == EHKBattleOutcome::AllyWin) ? TEXT("Victory") : TEXT("Defeat");
		SettleReq.TotalRounds = FMath::Max(1, K.GetRoundNumber());
		SettleReq.WinnerSeat = K.FindPlayer(0)->bAlive ? 0 : 1;
		SettleReq.Seat0HeroId = TEXT("HERO_S27_A");
		SettleReq.Seat1HeroId = TEXT("HERO_S27_B");
		FHeroKillBattleParticipantInput P0; P0.Seat = 0; P0.HeroId = TEXT("HERO_S27_A"); P0.Faction = TEXT("Ally"); P0.bIsHuman = true; P0.Star = ReloadedHero.Star; P0.Level = ReloadedHero.Level; P0.bSurvived = K.FindPlayer(0)->bAlive;
		FHeroKillBattleParticipantInput P1; P1.Seat = 1; P1.HeroId = TEXT("HERO_S27_B"); P1.Faction = TEXT("Enemy"); P1.bIsHuman = false; P1.Star = ReloadedHero.Star; P1.Level = ReloadedHero.Level; P1.bSurvived = K.FindPlayer(1)->bAlive;
		SettleReq.Participants = { P0, P1 };
		SettleReq.RewardGold = 100;
		const FHeroKillBattleSettlementResult R1 = ReadProg.SettleAndRecordBattleOutcome(SettleReq);
		const FHeroKillBattleSettlementResult R2 = ReadProg.SettleAndRecordBattleOutcome(SettleReq);
		TestTrue(TEXT("首次结算幂等落库成功"), R1.Storage.bSuccess && !R1.bAlreadySettled);
		TestTrue(TEXT("重复 BattleId 结算幂等跳过"), R2.Storage.bSuccess && R2.bAlreadySettled);
	}
	// 5. 第三次冷重启验证结算后的幂等状态已真实持久化到磁盘 SQLite
	{
		FHeroKillStorageService VerifySvc;
		if (!TestTrue(TEXT("第三次冷重启隔离库"), VerifySvc.OpenOrInitialize(Opts).bSuccess)) return false;
		FHeroKillProgressionService VerifyProg(VerifySvc, FHeroKillProgressionConfig::MakeDefaultConfig(), &Snap);
		FHeroKillBattleSettlementRequest DupAfterReopen;
		DupAfterReopen.BattleId = 60271; DupAfterReopen.RuleSetId = Snap.RuleSetId; DupAfterReopen.ContentVersion = Snap.ContentVersion;
		DupAfterReopen.AlgorithmVersion = TEXT("M6_KERNEL"); DupAfterReopen.BattleSeed = 60271; DupAfterReopen.Outcome = TEXT("Victory");
		DupAfterReopen.TotalRounds = 1; DupAfterReopen.WinnerSeat = 0; DupAfterReopen.Seat0HeroId = TEXT("HERO_S27_A"); DupAfterReopen.Seat1HeroId = TEXT("HERO_S27_B");
		FHeroKillBattleParticipantInput P0; P0.Seat = 0; P0.HeroId = TEXT("HERO_S27_A"); P0.Faction = TEXT("Ally"); P0.bIsHuman = true; P0.Star = 5; P0.Level = 10; P0.bSurvived = true;
		FHeroKillBattleParticipantInput P1; P1.Seat = 1; P1.HeroId = TEXT("HERO_S27_B"); P1.Faction = TEXT("Enemy"); P1.bIsHuman = false; P1.Star = 5; P1.Level = 10; P1.bSurvived = false;
		DupAfterReopen.Participants = { P0, P1 }; DupAfterReopen.RewardGold = 100;
		const FHeroKillBattleSettlementResult R3 = VerifyProg.SettleAndRecordBattleOutcome(DupAfterReopen);
		TestTrue(TEXT("冷重启后重交同 BattleId 仍被幂等识别"), R3.Storage.bSuccess && R3.bAlreadySettled);
	}
	return true;
}

// 统一状态跨阶段贯通：在单一 FHKBattleFlowKernel 实例上连续贯穿 M3 七席轮转/跳阶段 → M2 多来源/取消/预算 → M1 B437 三区顺次弃牌+空手补牌+承接回复
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM6UnifiedStateCrossStageTest, "HeroKill.M6.UnifiedState.M1ToM3CrossStageChain", HeroKillM6D04Tests::Flags)
bool FHKM6UnifiedStateCrossStageTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg;
	Cfg.BattleId = 6099ULL;
	Cfg.BattleSeed = 6099ULL;
	Cfg.FirstActiveSeat = 5; // 非零先手 7 席环
	Cfg.OpeningCardsPerSeat = 1;
	Cfg.BaseDrawPerTurn = 1;
	Cfg.bStartInPlayPhase = false;
	Cfg.Deck.DeckId = TEXT("DECK_M6_UNIFIED");
	Cfg.Deck.Name = TEXT("M6 统一状态贯通牌表");
	Cfg.Deck.Version = TEXT("1.0");
	Cfg.Deck.bShuffle = false;
	Cfg.Deck.bAllowDiscardRecycle = true;
	for (int32 i = 0; i < 24; ++i)
	{
		FHeroKillDeckEntry E;
		E.CardId = (i == 5 || i % 3 == 0) ? TEXT("CARD_STRIKE") : TEXT("CARD_OTHER");
		E.Suit = (i % 2 == 0) ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
		E.Count = 1;
		Cfg.Deck.Entries.Add(E);
		++Cfg.Deck.ExpectedTotalCount;
	}
	for (int32 s = 0; s < 7; ++s)
	{
		FHKSeatStartConfig Seat;
		Seat.Seat = s;
		Seat.Faction = (s == 0 || s == 5) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
		Seat.bIsHuman = (s == 0);
		Seat.MaxHp = 4;
		Seat.InitialHp = 4;
		Cfg.Seats.Add(Seat);
	}
	Cfg.SeatProfiles.FindOrAdd(5).bStrikeIgnoreDistance = true;
	Cfg.SeatProfiles.FindOrAdd(5).bStrikeForceHitByCard = true;
	Cfg.SeatProfiles.FindOrAdd(5).bStrikeEnablePreventReplace = true;

	// 空手摸 2（席 6 强运）+ 第三方承接弃牌（席 2）
	FHKFlowListenerSpec Lucky;
	Lucky.Registration.Category = EHKSourceCategory::Innate;
	Lucky.Registration.OwnerSeat = 6;
	Lucky.Registration.SkillId = TEXT("SK_M6_LUCKY");
	Lucky.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
	Lucky.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
	Lucky.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Lucky.Registration.ListenMoment = EHKAtomicMoment::M07;
	Lucky.Registration.bMandatory = true;
	Lucky.Action = EHKFlowListenerAction::DrawCards;
	Lucky.IntParam = 2;
	Cfg.Listeners.Add(Lucky);

	FHKFlowListenerSpec Inherit;
	Inherit.Registration.Category = EHKSourceCategory::Innate;
	Inherit.Registration.OwnerSeat = 2;
	Inherit.Registration.SkillId = TEXT("SK_M6_INHERIT");
	Inherit.Registration.HandlerId = TEXT("EFF_INHERIT");
	Inherit.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
	Inherit.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Inherit.Registration.ListenMoment = EHKAtomicMoment::M08;
	Inherit.Registration.bMandatory = false;
	Inherit.bAskConfirm = true;
	Inherit.Action = EHKFlowListenerAction::InheritDiscardedCards;
	Cfg.Listeners.Add(Inherit);

	FHKBattleFlowKernel K;
	FString Err;
	if (!TestTrue(TEXT("7席非零先手统一内核开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
	TestEqual(TEXT("先手席位为 5"), K.GetTurnOwnerSeat(), 5);

	// M3：排程跳过判定阶段并验证观察口径，随后自然推进至出牌阶段
	TestFalse(TEXT("排程前判定阶段未标记跳过"), K.IsPhaseScheduledToSkip(5, EHeroKillTurnPhase::Judgment));
	TestTrue(TEXT("排程跳过席 5 判定阶段"), K.ScheduleSkipPhase(5, EHeroKillTurnPhase::Judgment, Err));
	TestTrue(TEXT("排程后可观察到席 5 判定阶段跳过标记"), K.IsPhaseScheduledToSkip(5, EHeroKillTurnPhase::Judgment));
	while (K.GetPhase() != EHeroKillTurnPhase::Play)
	{
		if (!TestTrue(TEXT("推进阶段至 Play"), K.TryAdvancePhase(Err))) return false;
	}
	TestEqual(TEXT("确认产生 1 条 T07 阶段跳过"), K.CountFactsByMoment(EHKAtomicMoment::T07), 1);
	TestFalse(TEXT("跳过执行后标记清零"), K.IsPhaseScheduledToSkip(5, EHeroKillTurnPhase::Judgment));

	// M1 + M4：席 5 持杀对席 6 发起强命+防伤杀，首弃席 6 唯一手牌触发空手摸 2 与席 2 承接，随后重查并完成第二弃
	int32 StrikeCard = FHeroKillEntityCard::InvalidEntityCardId;
	for (int32 CardId : K.GetZones().GetHandCards(5))
	{
		if (const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CardId))
		{
			if (C->CardId == TEXT("CARD_STRIKE")) { StrikeCard = CardId; break; }
		}
	}
	if (!TestTrue(TEXT("席 5 持有实体杀"), StrikeCard != FHeroKillEntityCard::InvalidEntityCardId)) return false;

	FHKStrikeActionInput In;
	In.AttackerSeat = 5;
	In.BackingCardIds = { StrikeCard };
	In.TargetSeats = { 6 };
	uint64 StrikeEv = 0ULL;
	const auto BeforeIntent = K.GetZones().GetLastMoveSeq();
	const auto BeforeIntentRng = K.GetRng();
	const auto BeforeIds = K.TestOnly_GetNextIds();
	FHKStrikeActionInput Wrong = In;
	Wrong.TargetSeats = {5};
	TestFalse(TEXT("禁止自选"), K.TrySetStrikeIntent(Wrong, Err));
	TestTrue(TEXT("合法意图可取消"), K.TrySetStrikeIntent(In, Err) && K.TryCancelStrikeIntent(5, Err));
	TestFalse(TEXT("取消后无待提交意图"), K.TryCommitStrikeIntent(5, StrikeEv, Err));
	TestEqual(TEXT("取消无移牌"), K.GetZones().GetLastMoveSeq(), BeforeIntent);
	TestEqual(TEXT("取消不分配事件号"), K.TestOnly_GetNextIds(), BeforeIds);
	TestEqual(TEXT("取消不扣次数"), K.GetStrikesUsedThisTurn(), 0);
	for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
		TestEqual(TEXT("取消不抽样"), K.GetRng().GetStreamConsumedDraws(Stream), BeforeIntentRng.GetStreamConsumedDraws(Stream));
	if (!TestTrue(TEXT("发起防伤杀"), K.TrySetStrikeIntent(In, Err) && K.TryCommitStrikeIntent(5, StrikeEv, Err))) { AddError(Err); return false; }
	TestEqual(TEXT("杀支付一次"), K.GetStrikesUsedThisTurn(), 1);
	TestEqual(TEXT("根事件对应结算区"), K.GetZones().GetSettlementCardsByEvent(StrikeEv), TArray<int32>{StrikeCard});
	TestEqual(TEXT("首次攻击一次"), K.CountFactsByMoment(EHKAtomicMoment::A07), 1);
	TestEqual(TEXT("首项命中一次"), K.CountFactsByMoment(EHKAtomicMoment::A15), 1);
	const int32 Original = K.GetZones().GetHandCards(6)[0];
	const auto Top = K.GetZones().GetDrawPile();
	TestTrue(TEXT("确认防伤"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestEqual(TEXT("进入首弃窗口"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::SequentialDiscardSelect);
	const uint64 FirstSeq = K.GetOpenRequest().RequestSeq;
	FHKFlowDecisionSubmission Pick1 = HKLoadoutParity::Reply(K, true);
	Pick1.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
	TestTrue(TEXT("提交首弃"), K.SubmitDecision(Pick1, Err));

	// 第三方席 2 承接询问先于第二弃；挂起期间拒绝外部 TryEndPlay 重入，且共享同一 256 根预算与根事件零突变
	TestEqual(TEXT("承接窗阻塞第二弃"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
	TestEqual(TEXT("承接询问对象为席 2"), K.GetOpenRequest().ResponderSeat, 2);
	const auto Frozen = K.GetOpenRequest();
	const auto Progress = K.TestOnly_GetTopProgress();
	const auto Depth = K.GetFrameStackDepth();
	const auto BeforeReject = K.GetZones().GetLastMoveSeq();
	const auto Reserved = K.GetBudget().ReservedCount;
	const auto RngBefore = K.GetRng();
	const auto FactsBefore = K.GetPublishedFacts().Num();
	const auto BeforeHand = K.GetZones().GetHandCards(6);
	const uint64 InheritSeqBeforeReject = K.GetOpenRequest().RequestSeq;
	const int32 BudgetUsedBeforeReject = K.GetBudget().UsedCount;
	const uint64 NextEvBeforeReject = K.TestOnly_GetNextIds()[0];
	TestFalse(TEXT("挂起期禁止 TryEndPlay 跨阶段插队"), K.TryEndPlay(5, Err));
	TestEqual(TEXT("拒绝后原请求序号保持不变"), K.GetOpenRequest().RequestSeq, InheritSeqBeforeReject);
	TestEqual(TEXT("拒绝后事件分配序号保持不变"), K.TestOnly_GetNextIds()[0], NextEvBeforeReject);
	TestEqual(TEXT("拒绝后预算计数零增量"), K.GetBudget().UsedCount, BudgetUsedBeforeReject);
	TestEqual(TEXT("挂起期间维持同一 256 根预算上限"), K.GetBudget().MaxBudget, 256);
	TestTrue(TEXT("挂起期间预算计数非零且共享"), BudgetUsedBeforeReject > 0);
	auto Stale = HKLoadoutParity::Reply(K, true);
	Stale.RequestSeq = FirstSeq;
	TestFalse(TEXT("父号拒绝"), K.SubmitDecision(Stale, Err));
	TestEqual(TEXT("请求事件未变"), K.GetOpenRequest().SourceEventId, Frozen.SourceEventId);
	TestEqual(TEXT("原号仍有效"), K.GetOpenRequest().RequestSeq, Frozen.RequestSeq);
	TestEqual(TEXT("帧进度未变"), K.TestOnly_GetTopProgress(), Progress);
	TestEqual(TEXT("帧深未变"), K.GetFrameStackDepth(), Depth);
	TestEqual(TEXT("预留未变"), K.GetBudget().ReservedCount, Reserved);
	TestEqual(TEXT("没有新事实"), K.GetPublishedFacts().Num(), FactsBefore);
	TestEqual(TEXT("没有额外移牌"), K.GetZones().GetLastMoveSeq(), BeforeReject);
	TestEqual(TEXT("手牌未变"), K.GetZones().GetHandCards(6), BeforeHand);
	TestTrue(TEXT("承接前已取牌顶两张"), BeforeHand.Num() == 2 && BeforeHand.Contains(Top[0]) && BeforeHand.Contains(Top[1]));
	for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
		TestEqual(TEXT("拒绝无抽样"), K.GetRng().GetStreamConsumedDraws(Stream), RngBefore.GetStreamConsumedDraws(Stream));
	TestTrue(TEXT("席 2 确认承接弃牌"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));

	TestEqual(TEXT("恢复至第二弃窗口"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::SequentialDiscardSelect);
	TestTrue(TEXT("第二弃签发全新 RequestSeq"), K.GetOpenRequest().RequestSeq > FirstSeq);
	TestEqual(TEXT("第二弃可见强运摸回的 2 枚新盲令牌"), K.GetOpenRequest().Options.Num(), 2);
	const auto& Refilled = K.GetZones().GetHandCards(6);
	TestTrue(TEXT("次弃前强运取牌顶两张"), Refilled.Num() == 2 && Refilled.Contains(Top[0]) && Refilled.Contains(Top[1]));
	FHKFlowDecisionSubmission Pick2 = HKLoadoutParity::Reply(K, true);
	Pick2.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
	TestTrue(TEXT("提交第二弃"), K.SubmitDecision(Pick2, Err));
	if (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
	{
		TestTrue(TEXT("第二弃后席 2 放弃再次承接"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	}
	TestFalse(TEXT("攻击树完全结清无开放请求"), K.HasOpenRequest());
	TestEqual(TEXT("席 6 零伤且余 1 手牌"), K.FindPlayer(6)->CurrentHp, 4);
	TestEqual(TEXT("席 6 第二弃后余 1 手牌"), K.GetZones().GetHandCards(6).Num(), 1);
	TestEqual(TEXT("席 2 承接获得首弃牌"), K.GetZones().GetHandCards(2).Num(), 2);
	TestTrue(TEXT("承接原实体"), K.GetZones().GetHandCards(2).Contains(Original));
	TestEqual(TEXT("防伤后没有普通伤害"), K.CountFactsByMoment(EHKAtomicMoment::H01), 0);
	TestTrue(TEXT("结算区清空，杀已回收"), K.GetZones().GetSettlementPile().IsEmpty() && K.GetZones().GetDiscardPile().Contains(StrikeCard));
	TestEqual(TEXT("根结清无预留"), K.GetBudget().ReservedCount, 0);
	TestEqual(TEXT("根结清清栈"), K.GetFrameStackDepth(), 0);
	TestEqual(TEXT("根归属未变"), K.GetBudget().ActiveRootEventId, StrikeEv);
	TestEqual(TEXT("同局无残留上下文"), K.GetActiveContextSlotCount(), 0);
	AddInfo(FString::Printf(TEXT("七席同局 根%llu 首问%llu 承接%llu 次问%llu 预算%d 移牌%llu"),
		StrikeEv, FirstSeq, InheritSeqBeforeReject, Pick2.RequestSeq, K.GetBudget().UsedCount, K.GetZones().GetLastMoveSeq()));

	// 统一状态续跑：排程跳过席 6 整回合 -> 席 5 正常结束出牌(T08) -> 确认跳过席 6(T10, ActorSeat=6) 直达席 0
	const int32 T08BeforeEnd = K.CountFactsByMoment(EHKAtomicMoment::T08);
	const int32 T10BeforeEnd = K.CountFactsByMoment(EHKAtomicMoment::T10);
	TestFalse(TEXT("排程前席 6 未标记跳整回合"), K.IsFullTurnScheduledToSkip(6));
	TestTrue(TEXT("排程跳过席 6 整回合"), K.ScheduleSkipFullTurn(6, Err));
	TestTrue(TEXT("排程后可观察席 6 跳整回合标记"), K.IsFullTurnScheduledToSkip(6));
	TestTrue(TEXT("结清后允许 TryEndPlay"), K.TryEndPlay(5, Err));
	for (int32 Guard = 0; Guard < 12 && K.GetTurnOwnerSeat() == 5; ++Guard)
	{
		if (!TestTrue(TEXT("推进席 5 剩余阶段"), K.TryAdvancePhase(Err))) return false;
	}
	TestEqual(TEXT("跳过席 6 整回合后直接轮转至席 0"), K.GetTurnOwnerSeat(), 0);
	TestFalse(TEXT("席 6 整回合跳过已消费"), K.IsFullTurnScheduledToSkip(6));
	TestEqual(TEXT("席 5 正常结束产生 1 条 T08"), K.CountFactsByMoment(EHKAtomicMoment::T08) - T08BeforeEnd, 1);
	TestEqual(TEXT("跳过席 6 整回合产生 1 条 T10 事实"), K.CountFactsByMoment(EHKAtomicMoment::T10) - T10BeforeEnd, 1);
	bool bFoundSeat6T10 = false;
	for (const FHKAtomicFactRecord& F : K.GetPublishedFacts())
	{
		if (F.Moment == EHKAtomicMoment::T10 && F.Participants.ActorSeat == 6) { bFoundSeat6T10 = true; break; }
	}
	TestTrue(TEXT("T10 事实准确记录被跳过席位为 6"), bFoundSeat6T10);

	// 等价原 ShouldSkipPlayThisTurn：在席 0 排程跳过出牌阶段，验证可观察且推进时直接越过出牌阶段
	const int32 T07BeforePlaySkip = K.CountFactsByMoment(EHKAtomicMoment::T07);
	TestTrue(TEXT("排程跳过席 0 出牌阶段"), K.ScheduleSkipPhase(0, EHeroKillTurnPhase::Play, Err));
	TestTrue(TEXT("可观察席 0 本回合跳过出牌阶段"), K.IsPhaseScheduledToSkip(0, EHeroKillTurnPhase::Play));
	bool bEnteredPlayForSeat0 = false;
	for (int32 Guard = 0; Guard < 12 && K.GetTurnOwnerSeat() == 0; ++Guard)
	{
		if (K.GetPhase() == EHeroKillTurnPhase::Play) { bEnteredPlayForSeat0 = true; }
		if (K.GetPhase() == EHeroKillTurnPhase::Discard && K.GetZones().GetHandCards(0).Num() > K.FindPlayer(0)->CurrentHp)
		{
			const int32 Excess = K.GetZones().GetHandCards(0).Num() - K.FindPlayer(0)->CurrentHp;
			TArray<int32> Disc;
			for (int32 i = 0; i < Excess; ++i) { Disc.Add(K.GetZones().GetHandCards(0)[i]); }
			if (!TestTrue(TEXT("席 0 超限弃牌"), K.TryDiscardForTurn(0, Disc, Err))) return false;
			continue;
		}
		if (!TestTrue(TEXT("推进席 0 阶段"), K.TryAdvancePhase(Err))) return false;
	}
	TestFalse(TEXT("席 0 未进入出牌阶段"), bEnteredPlayForSeat0);
	TestEqual(TEXT("跳过出牌阶段新增 1 条 T07"), K.CountFactsByMoment(EHKAtomicMoment::T07) - T07BeforePlaySkip, 1);
	TestFalse(TEXT("跳过出牌阶段后观察标记清零"), K.IsPhaseScheduledToSkip(0, EHeroKillTurnPhase::Play));
	TestTrue(TEXT("全程实体守恒"), K.GetZones().VerifyConservation(Err));
	TestEqual(TEXT("同一局号"), K.GetBattleId(), 6099ULL);
	TestEqual(TEXT("跨轮后的下一席"), K.GetTurnOwnerSeat(), 1);
	TestEqual(TEXT("下回合次数已重置"), K.GetStrikesUsedThisTurn(), 0);
	TestEqual(TEXT("跳过阶段不再消费牌"), K.GetZones().GetHandCards(0).Num(), 2);

	{
		auto Config = HKLoadoutParity::MakeConfig(HeroKillS21TestInternal::MakeBaseRequest(3142, 3142, {}, {}, {}), false);
		Config.OpeningCardsPerSeat = 1;
		Config.BaseDrawPerTurn = 2;
		FHKFlowListenerSpec Hook;
		Hook.Registration.OwnerSeat = 0;
		Hook.Registration.SkillId = TEXT("T04_DRAW_SUSPEND");
		Hook.Registration.HandlerId = TEXT("EFF_PHASE");
		Hook.Registration.ListenMoment = EHKAtomicMoment::T04;
		Hook.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		Hook.Action = EHKFlowListenerAction::SuspendConfirmOnly;
		Hook.RequiredPhase = EHeroKillTurnPhase::Draw;
		Hook.bAskConfirm = true;
		Config.Listeners.Add(Hook);
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("正常摸牌开局"), B.TryStart(Config, Err))) return false;
		const auto Before = B.GetZones().GetHandCards(0);
		const auto Pile = B.GetZones().GetDrawPile();
		if (!TestTrue(TEXT("推进至摸牌"), B.TryAdvancePhase(Err) && B.TryAdvancePhase(Err))) return false;
		if (!TestEqual(TEXT("T04 挂起"), B.GetOpenRequest().PromptKey, Hook.Registration.SkillId)) return false;
		const auto Root = B.GetBudget().ActiveRootEventId;
		const auto Used = B.GetBudget().UsedCount;
		TestEqual(TEXT("未提前摸牌"), B.GetZones().GetHandCards(0), Before);
		const auto Reply = HKLoadoutParity::Reply(B, true);
		TestTrue(TEXT("恢复正常摸牌"), B.SubmitDecision(Reply, Err));
		TestFalse(TEXT("旧号不能重复摸牌"), B.SubmitDecision(Reply, Err));
		TestEqual(TEXT("同根预算"), B.GetBudget().ActiveRootEventId, Root);
		TestTrue(TEXT("预算不回退"), B.GetBudget().UsedCount >= Used);
		TestEqual(TEXT("仅摸两张"), B.GetZones().GetHandCards(0).Num(), Before.Num() + 2);
		TestTrue(TEXT("牌顶两张入手"), B.GetZones().GetHandCards(0).Contains(Pile[0]) && B.GetZones().GetHandCards(0).Contains(Pile[1]));
		TestEqual(TEXT("一次摸牌批次"), B.CountFactsByMoment(EHKAtomicMoment::D05), 1);
		TestTrue(TEXT("守恒"), B.GetZones().VerifyConservation(Err));
	}

	{
		auto Config = HKLoadoutParity::MakeConfig(HeroKillS21TestInternal::MakeBaseRequest(3111, 3111, {}, {}, {}), true);
		Config.SeatLoadouts.Reset();
		Config.Deck.Entries[0].CardId = TEXT("CARD_DEMO_STRIKE");
		Config.Deck.bShuffle = false;
		Config.OpeningCardsPerSeat = Config.MaxRounds = 1;
		Config.Seats[1].InitialHp = 1;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("意图与胜负同局开局"), B.TryStart(Config, Err))) return false;
		FHKStrikeActionInput Strike;
		Strike.AttackerSeat = 0;
		Strike.BackingCardIds = {1};
		Strike.TargetSeats = {1};
		Strike.EffectiveCardId = TEXT("CARD_DEMO_STRIKE");
		const auto Seq = B.GetZones().GetLastMoveSeq();
		const auto Before = B.GetRng();
		uint64 Root = 0;
		TestTrue(TEXT("设意图并取消"), B.TrySetStrikeIntent(Strike, Err) && B.TryCancelStrikeIntent(0, Err));
		TestFalse(TEXT("取消后不能提交"), B.TryCommitStrikeIntent(0, Root, Err));
		TestEqual(TEXT("取消未移牌"), B.GetZones().GetLastMoveSeq(), Seq);
		TestEqual(TEXT("取消不占次数"), B.GetStrikesUsedThisTurn(), 0);
		for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
			TestEqual(TEXT("取消不消耗随机流"), B.GetRng().GetStreamConsumedDraws(Stream), Before.GetStreamConsumedDraws(Stream));
		if (!TestTrue(TEXT("原牌重新提交"), B.TrySetStrikeIntent(Strike, Err) && B.TryCommitStrikeIntent(0, Root, Err))) return false;
		TestTrue(TEXT("底牌只归属本根"), B.GetZones().GetSettlementCardsByEvent(Root).Contains(1));
		TestEqual(TEXT("用牌前一次"), B.CountFactsByMoment(EHKAtomicMoment::C02), 1);
		TestEqual(TEXT("用牌已提交一次"), B.CountFactsByMoment(EHKAtomicMoment::C03), 1);
		TestTrue(TEXT("放弃防御和求药"), HKLoadoutParity::DeclineAll(B, Err));
		TestEqual(TEXT("死亡优先于轮限"), B.GetOutcome(), EHKBattleOutcome::AllyWin);
		TestFalse(TEXT("终局禁止推进"), B.TryAdvancePhase(Err));
		TestEqual(TEXT("胜负只记一次"), B.CountFactsByMoment(EHKAtomicMoment::G07), 1);
		TestEqual(TEXT("对局只结清一次"), B.CountFactsByMoment(EHKAtomicMoment::G08), 1);
		TestTrue(TEXT("终局无等待"), !B.HasOpenRequest() && B.GetFrameStackDepth() == 0);
	}
	{
		auto Config = HKLoadoutParity::MakeConfig(HeroKillS21TestInternal::MakeBaseRequest(31120, 31120, {}, {}, {}), true);
		Config.SeatLoadouts.Reset();
		Config.OpeningCardsPerSeat = Config.MaxRounds = 1;
		Config.Deck.Entries.SetNum(2);
		Config.Deck.ExpectedTotalCount = 2;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("同死竞争局开局"), B.TryStart(Config, Err))) return false;
		TestTrue(TEXT("双堆空"), B.GetZones().GetDrawPile().IsEmpty() && B.GetZones().GetDiscardPile().IsEmpty());
		TestTrue(TEXT("同时死亡布场"), B.TestOnly_SetSeatAliveTransition(1, false, Err) && B.TestOnly_ForceMarkSeatDeadForTerminal(0, Err));
		TestEqual(TEXT("同死优先于双空及轮限"), B.GetOutcome(), EHKBattleOutcome::TieDeath);
		TestFalse(TEXT("同死后禁止推进"), B.TryAdvancePhase(Err));
	}
	for (int32 DeckSize : {2, 8})
	{
		auto Config = HKLoadoutParity::MakeConfig(HeroKillS21TestInternal::MakeBaseRequest(3112, 3112, {}, {}, {}), false);
		Config.SeatLoadouts.Reset();
		Config.OpeningCardsPerSeat = Config.BaseDrawPerTurn = Config.MaxRounds = 1;
		Config.Deck.Entries.SetNum(DeckSize);
		Config.Deck.ExpectedTotalCount = DeckSize;
		for (auto& Entry : Config.Deck.Entries) Entry.Count = 1;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("轮限竞争开局"), B.TryStart(Config, Err))) return false;
		for (int32 Seat = 0; Seat < 2; ++Seat)
		{
			if (!TestTrue(TEXT("完成回合"), B.TryAdvancePhase(Err) && B.TryAdvancePhase(Err)
				&& B.TryAdvancePhase(Err) && B.TryEndPlay(Seat, Err) && B.TryAdvancePhase(Err) && B.TryAdvancePhase(Err))) return false;
		}
		TestEqual(TEXT("双空无进展优先于满轮"), B.GetOutcome(),
			DeckSize == 2 ? EHKBattleOutcome::DrawExhausted : EHKBattleOutcome::DrawRoundLimit);
		TestTrue(TEXT("轮限守恒"), B.GetZones().VerifyConservation(Err));
	}
	for (bool bSkip : {false, true})
	{
		auto Phases = HKLoadoutParity::MakeConfig(HeroKillS21TestInternal::MakeBaseRequest(6100, 6100, {}, {}, {}), false, 3);
		Phases.SeatLoadouts.Reset();
		Phases.OpeningCardsPerSeat = 1;
		Phases.Seats[0].bIsHuman = true;
		Phases.Deck.Entries[0].CardId = TEXT("CARD_IMPRISON");
		Phases.Deck.Entries[4].Suit = bSkip ? EHeroKillCardSuit::Spade : EHeroKillCardSuit::Heart;
		auto AddHook = [&](const TCHAR* Id, EHKAtomicMoment Moment, EHKFlowListenerAction Action)
		{
			FHKFlowListenerSpec Hook;
			Hook.Registration.OwnerSeat = 0;
			Hook.Registration.SkillId = Id;
			Hook.Registration.HandlerId = TEXT("EFF_PHASE");
			Hook.Registration.ListenMoment = Moment;
			Hook.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
			Hook.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
			Hook.bAskConfirm = true;
			Hook.Action = Action;
			Hook.IntParam = 1;
			return Phases.Listeners.Add(Hook);
		};
		AddHook(TEXT("SK_REPLACE"), EHKAtomicMoment::D01, EHKFlowListenerAction::ReplaceNormalDraw);
		const int32 Post = AddHook(TEXT("SK_DISCARD"), EHKAtomicMoment::T06, EHKFlowListenerAction::DrawCards);
		Phases.Listeners[Post].RequiredPhase = EHeroKillTurnPhase::Discard;
		const int32 End = AddHook(TEXT("SK_END"), EHKAtomicMoment::T08, EHKFlowListenerAction::ScheduleSkipSeatFullTurn);
		Phases.Listeners[End].Registration.EffectTargetRule = EHKEffectTargetRule::DeferredSelect;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("六阶段开局"), B.TryStart(Phases, Err))) return false;
		if (!TestTrue(TEXT("进判定、摸牌"), B.TryAdvancePhase(Err) && B.TryAdvancePhase(Err))) return false;
		if (!TestEqual(TEXT("替摸挂起"), B.GetOpenRequest().PromptKey, FString(TEXT("SK_REPLACE")))) return false;
		TestTrue(TEXT("确认替摸"), B.SubmitDecision(HKLoadoutParity::Reply(B, true), Err));
		TestEqual(TEXT("替摸后不补常规摸牌"), B.GetZones().GetHandCards(0).Num(), 1);
		if (!TestTrue(TEXT("进出牌"), B.TryAdvancePhase(Err))) return false;
		const int32 Delayed = B.GetZones().GetHandCards(0)[0];
		if (!TestTrue(TEXT("正式放画地"), B.TryPlaceDelayedTrick(0, 2, Delayed, TEXT("CARD_IMPRISON"), false, Err))) return false;
		TestTrue(TEXT("结束出牌进入弃牌"), B.TryEndPlay(0, Err));
		const auto NextCard = B.GetZones().GetDrawPile()[0];
		const auto BeforeSwap = B.GetZones().GetHandCards(0);
		TestTrue(TEXT("弃牌阶段结束"), B.TryAdvancePhase(Err));
		if (!TestEqual(TEXT("弃后挂起"), B.GetOpenRequest().PromptKey, FString(TEXT("SK_DISCARD")))) return false;
		const auto SwapRoot = B.GetBudget().ActiveRootEventId;
		const auto ChoiceAfterDiscard = HKLoadoutParity::Reply(B, true);
		TestEqual(TEXT("挂起前不提前摸牌"), B.GetZones().GetHandCards(0), BeforeSwap);
		TestTrue(TEXT("弃后确认"), B.SubmitDecision(ChoiceAfterDiscard, Err));
		TestFalse(TEXT("旧号不能再次换牌"), B.SubmitDecision(ChoiceAfterDiscard, Err));
		TestEqual(TEXT("换牌沿用本根"), B.GetBudget().ActiveRootEventId, SwapRoot);
		TestTrue(TEXT("牌顶实体入手"), B.GetZones().GetHandCards(0).Contains(NextCard));
		TestEqual(TEXT("恢复后进入结束阶段"), B.GetPhase(), EHeroKillTurnPhase::End);
		TestEqual(TEXT("弃后摸一张"), B.GetZones().GetHandCards(0).Num(), 1);
		FHKFlowTurnStatus Status;
		Status.StatusId = TEXT("S1_EXPIRE");
		Status.OwnerSeat = 1;
		Status.AnchorSeat = 1;
		Status.bExpireOnAnchorTurnArrive = true;
		TestTrue(TEXT("席1到期状态"), B.TryAddTurnStatus(Status, Err));
		TestEqual(TEXT("状态只登记一次"), B.CountFactsByMoment(EHKAtomicMoment::S04), 1);
		const int32 BeforeTurn = B.CountFactsByMoment(EHKAtomicMoment::T01);
		TestTrue(TEXT("回合结束选席"), B.TryAdvancePhase(Err));
		if (!TestEqual(TEXT("T08 选席挂起"), B.GetOpenRequest().PromptKey, FString(TEXT("SK_END")))) return false;
		const auto Seq = B.GetOpenRequest().RequestSeq;
		TestFalse(TEXT("无目标拒绝"), B.SubmitDecision(HKLoadoutParity::Reply(B, true), Err));
		TestEqual(TEXT("原号可重试"), B.GetOpenRequest().RequestSeq, Seq);
		TestEqual(TEXT("未提前轮转"), B.GetTurnOwnerSeat(), 0);
		auto Choice = HKLoadoutParity::Reply(B, true);
		Choice.ChosenTargetSeat = 1;
		if (!TestTrue(TEXT("确认跳过席1"), B.SubmitDecision(Choice, Err))) return false;
		TestEqual(TEXT("席1整轮跳过"), B.GetTurnOwnerSeat(), 2);
		TestEqual(TEXT("跳过席与接续席各到点一次"), B.CountFactsByMoment(EHKAtomicMoment::T01) - BeforeTurn, 2);
		TestTrue(TEXT("席1到点后跳过"), B.GetPublishedFacts().ContainsByPredicate([](const auto& F)
		{
			return F.Moment == EHKAtomicMoment::T01 && F.Participants.ActorSeat == 1;
		}));
		TestEqual(TEXT("跳过席仍清到期状态"), B.GetActiveTurnStatuses().Num(), 0);
		TestEqual(TEXT("T10 一次"), B.CountFactsByMoment(EHKAtomicMoment::T10), 1);
		TestTrue(TEXT("席2进判定"), B.TryAdvancePhase(Err) && HKLoadoutParity::DeclineAll(B, Err));
		TestEqual(TEXT("判定后跳过标记"), B.IsPhaseScheduledToSkip(2, EHeroKillTurnPhase::Play), bSkip);
		TestTrue(TEXT("进摸牌及下阶段"), B.TryAdvancePhase(Err) && B.TryAdvancePhase(Err));
		TestEqual(TEXT("判定生效则越过出牌"), B.GetPhase(), bSkip ? EHeroKillTurnPhase::Discard : EHeroKillTurnPhase::Play);
		TestFalse(TEXT("标记消费"), B.IsPhaseScheduledToSkip(2, EHeroKillTurnPhase::Play));
		TestTrue(TEXT("六阶段牌区守恒"), B.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 4. 同局统一状态 M1～M3 业务闭环：在单个 FHKBattleFlowKernel 实例内连续贯穿 T04 正常摸牌挂起、意图取消重试、真实超限弃牌 + T06 弃后换牌、T08 选席跳回合清到期、画地判定跳阶段与终局优先级
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM6SameMatchM1ToM3ClosureTest, "HeroKill.M6.UnifiedState.SameMatchM1ToM3Closure", HeroKillM6D04Tests::Flags)
bool FHeroKillM6SameMatchM1ToM3ClosureTest::RunTest(const FString& Parameters)
{
	FString Err;
	FHKBattleFlowStartConfig Cfg = HKLoadoutParity::MakeConfig(HeroKillS21TestInternal::MakeBaseRequest(6109, 6109, {}, {}, {}), false, 3);
	Cfg.BattleId = 6109ULL;
	Cfg.BattleSeed = 6109ULL;
	Cfg.SeatLoadouts.Reset();
	Cfg.OpeningCardsPerSeat = 2;
	Cfg.BaseDrawPerTurn = 2;
	Cfg.MaxRounds = 3;
	Cfg.Deck.bShuffle = false;
	Cfg.Seats[0].bIsHuman = true;
	Cfg.Seats[0].Faction = EHeroKillBattleFaction::Ally;
	Cfg.Seats[0].MaxHp = 2;
	Cfg.Seats[0].InitialHp = 2;
	Cfg.Seats[1].Faction = EHeroKillBattleFaction::Enemy;
	Cfg.Seats[1].MaxHp = 4;
	Cfg.Seats[1].InitialHp = 4;
	Cfg.Seats[2].Faction = EHeroKillBattleFaction::Enemy;
	Cfg.Seats[2].MaxHp = 4;
	Cfg.Seats[2].InitialHp = 1;
	// 精确排布牌堆：Entries[9] 含 4 份展开至索引 10..13；设索引 9..12 为黑桃确保席 1 次轮结算画地真实判定命中跳出牌。
	Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_STRIKE");
	Cfg.Deck.Entries[3].CardId = TEXT("CARD_IMPRISON");
	for (int32 DeckIdx = 9; DeckIdx < Cfg.Deck.Entries.Num(); ++DeckIdx)
	{
		Cfg.Deck.Entries[DeckIdx].Suit = EHeroKillCardSuit::Spade;
	}

	auto AddHook = [&](const TCHAR* Id, EHKAtomicMoment Moment, EHKFlowListenerAction Action, int32 Param = 1)
	{
		FHKFlowListenerSpec H;
		H.Registration.OwnerSeat = 0;
		H.Registration.SkillId = Id;
		H.Registration.HandlerId = TEXT("EFF_SAME_MATCH");
		H.Registration.ListenMoment = Moment;
		H.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		H.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		H.bAskConfirm = true;
		H.Action = Action;
		H.IntParam = Param;
		return Cfg.Listeners.Add(H);
	};
	const int32 T04Idx = AddHook(TEXT("SK_SAME_T04"), EHKAtomicMoment::T04, EHKFlowListenerAction::SuspendConfirmOnly);
	Cfg.Listeners[T04Idx].RequiredPhase = EHeroKillTurnPhase::Draw;
	const int32 T06Idx = AddHook(TEXT("SK_SAME_T06"), EHKAtomicMoment::T06, EHKFlowListenerAction::DrawCards, 1);
	Cfg.Listeners[T06Idx].RequiredPhase = EHeroKillTurnPhase::Discard;
	const int32 T08Idx = AddHook(TEXT("SK_SAME_T08"), EHKAtomicMoment::T08, EHKFlowListenerAction::ScheduleSkipSeatFullTurn);
	Cfg.Listeners[T08Idx].Registration.EffectTargetRule = EHKEffectTargetRule::DeferredSelect;

	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("同局 M1～M3 统一内核开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }

	// Step A: T04 挂起恢复 -> 正常摸牌 2 张（核共享根预算、牌顶实体与旧号拒绝）
	const TArray<int32> HandBeforeDraw = K.GetZones().GetHandCards(0);
	const TArray<int32> DrawPileBefore = K.GetZones().GetDrawPile();
	if (!TestTrue(TEXT("推进至摸牌阶段并触发 T04 挂起"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err))) return false;
	if (!TestEqual(TEXT("T04 挂起命中"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_SAME_T04")))) return false;
	const uint64 DrawRoot = K.GetBudget().ActiveRootEventId;
	TestEqual(TEXT("T04 挂起期间不提前摸牌"), K.GetZones().GetHandCards(0), HandBeforeDraw);
	const FHKFlowDecisionSubmission DrawReply = HKLoadoutParity::Reply(K, true);
	TestTrue(TEXT("确认 T04 挂起恢复正常摸牌"), K.SubmitDecision(DrawReply, Err));
	TestFalse(TEXT("T04 旧请求号拒绝重提"), K.SubmitDecision(DrawReply, Err));
	TestEqual(TEXT("正常摸牌共享同一根事件"), K.GetBudget().ActiveRootEventId, DrawRoot);
	TestEqual(TEXT("正常摸牌获得牌顶 2 张"), K.GetZones().GetHandCards(0).Num(), HandBeforeDraw.Num() + 2);
	TestTrue(TEXT("牌顶两张真实入席 0 手牌"),
		K.GetZones().GetHandCards(0).Contains(DrawPileBefore[0]) && K.GetZones().GetHandCards(0).Contains(DrawPileBefore[1]));
	TestEqual(TEXT("D05 正常摸牌计数为 1"), K.CountFactsByMoment(EHKAtomicMoment::D05), 1);

	// Step B: 出牌阶段 -> 意图非法目标拒绝、合法取消（零消耗）、重新提交（席0打席1）与放画地到席2
	if (!TestTrue(TEXT("进入出牌阶段"), K.TryAdvancePhase(Err))) return false;
	int32 StrikeCard = FHeroKillEntityCard::InvalidEntityCardId;
	int32 ImprisonCard = FHeroKillEntityCard::InvalidEntityCardId;
	for (int32 CId : K.GetZones().GetHandCards(0))
	{
		if (const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(CId))
		{
			if (C->CardId == TEXT("CARD_DEMO_STRIKE") && StrikeCard == FHeroKillEntityCard::InvalidEntityCardId) StrikeCard = CId;
			if (C->CardId == TEXT("CARD_IMPRISON") && ImprisonCard == FHeroKillEntityCard::InvalidEntityCardId) ImprisonCard = CId;
		}
	}
	if (!TestTrue(TEXT("席 0 持杀与画地"), StrikeCard != FHeroKillEntityCard::InvalidEntityCardId && ImprisonCard != FHeroKillEntityCard::InvalidEntityCardId)) return false;

	FHKStrikeActionInput BadIntent;
	BadIntent.AttackerSeat = 0;
	BadIntent.BackingCardIds = { StrikeCard };
	BadIntent.TargetSeats = { 0 }; // 非法自选
	TestFalse(TEXT("非法自选目标拒绝设置意图"), K.TrySetStrikeIntent(BadIntent, Err));

	FHKStrikeActionInput GoodIntent = BadIntent;
	GoodIntent.TargetSeats = { 1 };
	GoodIntent.EffectiveCardId = TEXT("CARD_DEMO_STRIKE");
	const uint64 MoveBeforeCancel = K.GetZones().GetLastMoveSeq();
	const TArray<uint64> IdsBeforeCancel = K.TestOnly_GetNextIds();
	const FHeroKillBattleRng RngBeforeCancel = K.GetRng();
	uint64 StrikeEv = 0ULL;
	TestTrue(TEXT("设意图后取消成功"), K.TrySetStrikeIntent(GoodIntent, Err) && K.TryCancelStrikeIntent(0, Err));
	TestFalse(TEXT("取消后提交意图拒绝"), K.TryCommitStrikeIntent(0, StrikeEv, Err));
	TestEqual(TEXT("取消零移牌"), K.GetZones().GetLastMoveSeq(), MoveBeforeCancel);
	TestEqual(TEXT("取消零事件号消耗"), K.TestOnly_GetNextIds(), IdsBeforeCancel);
	TestEqual(TEXT("取消零杀次数"), K.GetStrikesUsedThisTurn(), 0);
	for (auto S : { EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI })
		TestEqual(TEXT("取消零随机消耗"), K.GetRng().GetStreamConsumedDraws(S), RngBeforeCancel.GetStreamConsumedDraws(S));

	if (!TestTrue(TEXT("重新提交出杀"), K.TrySetStrikeIntent(GoodIntent, Err) && K.TryCommitStrikeIntent(0, StrikeEv, Err))) return false;
	const uint64 DefSeq = K.GetOpenRequest().RequestSeq;
	TestFalse(TEXT("挂起期禁止结束出牌"), K.TryEndPlay(0, Err));
	TestEqual(TEXT("挂起拒绝后原防御序号不变"), K.GetOpenRequest().RequestSeq, DefSeq);
	TestTrue(TEXT("席 1 放弃防御受 1 伤"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestEqual(TEXT("席 1 体力减至 3"), K.FindPlayer(1)->CurrentHp, 3);

	// 放画地给被跳席本人（席 1），配合 07.10 验证被跳整回合时零提前翻牌并延长同局至席 1 再次轮到实际判定
	TestTrue(TEXT("对被跳席本人（席 1）正式放画地"), K.TryPlaceDelayedTrick(0, 1, ImprisonCard, TEXT("CARD_IMPRISON"), false, Err));
	TestTrue(TEXT("结束出牌进入弃牌阶段"), K.TryEndPlay(0, Err));
	TestEqual(TEXT("当前为弃牌阶段"), K.GetPhase(), EHeroKillTurnPhase::Discard);

	// Step C: 真实超限弃牌 + T06 弃后挂起实际换牌（先压低体力至 1 使手牌 2 > 上限 1，实弃 1 张后再经 T06 换入牌顶 1 张）
	TestTrue(TEXT("席 0 体力置 1 以触发真实超限弃牌"), K.TestOnly_SetSeatHp(0, 1, Err));
	const TArray<int32> HandBeforeTurnDiscard = K.GetZones().GetHandCards(0);
	if (!TestTrue(TEXT("席 0 当前手牌超上限 1"), HandBeforeTurnDiscard.Num() == 2 && K.GetHandLimit(0) == 1)) return false;
	const int32 DiscardedCard = HandBeforeTurnDiscard[0];
	const int32 SwapTopCard = K.GetZones().GetDrawPile()[0];
	TestFalse(TEXT("超限未弃牌禁止直接推进"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("执行真实超限弃牌并直接进入 T06 挂起"), K.TryDiscardForTurn(0, { DiscardedCard }, Err));
	TestTrue(TEXT("被弃牌已入弃牌堆"), K.GetZones().GetDiscardPile().Contains(DiscardedCard));
	TestEqual(TEXT("弃牌完成记录 T14 恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::T14), 1);

	const TArray<int32> HandAfterDiscard = K.GetZones().GetHandCards(0);
	if (!TestEqual(TEXT("停于 T06 弃后换牌"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_SAME_T06")))) return false;
	const uint64 SwapRoot = K.GetBudget().ActiveRootEventId;
	TestEqual(TEXT("T06 挂起未提前换牌"), K.GetZones().GetHandCards(0), HandAfterDiscard);
	const FHKFlowDecisionSubmission SwapReply = HKLoadoutParity::Reply(K, true);
	TestTrue(TEXT("确认弃后换牌"), K.SubmitDecision(SwapReply, Err));
	TestFalse(TEXT("弃后换牌旧号拒绝重提"), K.SubmitDecision(SwapReply, Err));
	TestEqual(TEXT("弃后换牌共享本根"), K.GetBudget().ActiveRootEventId, SwapRoot);
	TestTrue(TEXT("换入牌顶新实体且原弃牌不在手"),
		K.GetZones().GetHandCards(0).Contains(SwapTopCard) && !K.GetZones().GetHandCards(0).Contains(DiscardedCard));
	TestEqual(TEXT("弃后换牌恢复进入结束阶段"), K.GetPhase(), EHeroKillTurnPhase::End);

	// Step D: T08 选席挂起（缺目标拒绝保原号）+ 跳过席 1 整回合清到期 + 席 2 画地判定跳出牌
	FHKFlowTurnStatus ExpireStatus;
	ExpireStatus.StatusId = TEXT("ST_SAME_MATCH_EXPIRE");
	ExpireStatus.OwnerSeat = 1;
	ExpireStatus.AnchorSeat = 1;
	ExpireStatus.bExpireOnAnchorTurnArrive = true;
	TestTrue(TEXT("给席 1 挂到期状态"), K.TryAddTurnStatus(ExpireStatus, Err));
	TestTrue(TEXT("结束阶段推进触发 T08 选席挂起"), K.TryAdvancePhase(Err));
	if (!TestEqual(TEXT("停于 T08 选席"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_SAME_T08")))) return false;
	const uint64 T08Seq = K.GetOpenRequest().RequestSeq;
	TestFalse(TEXT("T08 缺目标拒绝"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestEqual(TEXT("T08 拒绝保原号且不提前轮转"), K.GetOpenRequest().RequestSeq, T08Seq);
	TestEqual(TEXT("T08 拒绝后仍为席 0"), K.GetTurnOwnerSeat(), 0);
	FHKFlowDecisionSubmission SkipChoice = HKLoadoutParity::Reply(K, true);
	SkipChoice.ChosenTargetSeat = 1;
	if (!TestTrue(TEXT("确认跳过席 1 整回合"), K.SubmitDecision(SkipChoice, Err))) return false;
	TestEqual(TEXT("跳过席 1 后轮转至席 2"), K.GetTurnOwnerSeat(), 2);
	TestEqual(TEXT("席 1 到期状态已清除"), K.GetActiveTurnStatuses().Num(), 0);
	TestEqual(TEXT("T10 跳整回合恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::T10), 1);
	TestTrue(TEXT("07.10 被跳席 1 延时实体原位保留在判定区"), K.GetZones().GetJudgmentCards(1).Contains(ImprisonCard));
	TestEqual(TEXT("07.10 被跳席 1 零提前翻牌"), K.CountFactsByMoment(EHKAtomicMoment::J04), 0);

	// 推进完席 2 回合，延长同局至席 1 再次轮到并真实结算其判定区画地
	TestTrue(TEXT("席 2 进判定阶段"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("席 2 进摸牌阶段"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("席 2 进出牌阶段"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("席 2 结束出牌进弃牌阶段"), K.TryEndPlay(2, Err));
	const TArray<int32> S2Hand = K.GetZones().GetHandCards(2);
	if (S2Hand.Num() > K.GetHandLimit(2))
	{
		TArray<int32> ToDisc2;
		for (int32 i = 0; i < S2Hand.Num() - K.GetHandLimit(2); ++i) ToDisc2.Add(S2Hand[i]);
		TestTrue(TEXT("席 2 弃牌至上限"), K.TryDiscardForTurn(2, ToDisc2, Err));
	}
	else
	{
		TestTrue(TEXT("席 2 无需弃牌推进至结束"), K.TryAdvancePhase(Err));
	}
	TestTrue(TEXT("席 2 结束阶段轮转至席 0"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("轮转回席 0"), K.GetTurnOwnerSeat(), 0);
	TestTrue(TEXT("席 0 再次轮到推进判定"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("席 0 再次轮到推进摸牌"), K.TryAdvancePhase(Err) && HKLoadoutParity::DeclineAll(K, Err));
	TestTrue(TEXT("席 0 再次轮到推进出牌"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("席 0 再次轮到结束出牌"), K.TryEndPlay(0, Err));
	const TArray<int32> S0Hand = K.GetZones().GetHandCards(0);
	if (S0Hand.Num() > K.GetHandLimit(0))
	{
		TArray<int32> ToDisc;
		for (int32 i = 0; i < S0Hand.Num() - K.GetHandLimit(0); ++i) ToDisc.Add(S0Hand[i]);
		TestTrue(TEXT("席 0 弃牌至上限并跳过第二次 T06"), K.TryDiscardForTurn(0, ToDisc, Err) && HKLoadoutParity::DeclineAll(K, Err));
	}
	else
	{
		TestTrue(TEXT("席 0 无需弃牌推进至结束并跳过第二次 T06"), K.TryAdvancePhase(Err) && HKLoadoutParity::DeclineAll(K, Err));
	}
	TestTrue(TEXT("席 0 结束阶段后取消跳过并轮转至席 1"), K.TryAdvancePhase(Err) && HKLoadoutParity::DeclineAll(K, Err));
	TestEqual(TEXT("07.10 延长同局再次轮到席 1"), K.GetTurnOwnerSeat(), 1);
	TestEqual(TEXT("07.10 再次轮到前席 1 仍未提前翻牌"), K.CountFactsByMoment(EHKAtomicMoment::J04), 0);
	TestTrue(TEXT("07.10 席 1 进判定阶段结算画地"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("07.10 画地触发无懈询问"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::NullifyRespond);
	TestTrue(TEXT("07.10 放弃无懈完成画地翻牌"), HKLoadoutParity::DeclineAll(K, Err));
	TestEqual(TEXT("07.10 席 1 实际翻牌恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::J04), 1);
	TestFalse(TEXT("07.10 判定后画地已离席 1 判定区"), K.GetZones().GetJudgmentCards(1).Contains(ImprisonCard));
	TestTrue(TEXT("07.10 画地实体已入弃牌堆"), K.GetZones().GetDiscardPile().Contains(ImprisonCard));
	TestTrue(TEXT("07.10 黑桃画地生效标记跳过席 1 出牌"), K.IsPhaseScheduledToSkip(1, EHeroKillTurnPhase::Play));
	TestTrue(TEXT("07.10 席 1 进摸牌再推进越过出牌"), K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
	TestEqual(TEXT("07.10 席 1 越过出牌直达弃牌"), K.GetPhase(), EHeroKillTurnPhase::Discard);
	TestFalse(TEXT("07.10 跳过出牌标记已消费"), K.IsPhaseScheduledToSkip(1, EHeroKillTurnPhase::Play));
	TestEqual(TEXT("T07 阶段跳过恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::T07), 1);

	// Step E: 同局终局（真人阵亡优先判败，G07/G08 只写一次，终局冻结与全过程守恒）
	FHKDamageInput Fatal;
	Fatal.SourceSeat = 2;
	Fatal.TargetSeat = 0;
	Fatal.BaseAmount = 1;
	Fatal.Category = EHKDamageCategory::Strike;
	uint64 FatalEv = 0ULL;
	TestTrue(TEXT("同局击杀真人席 0"), K.TryBeginDamage(Fatal, FatalEv, Err));
	TestTrue(TEXT("放弃自救触发终局"), HKLoadoutParity::DeclineAll(K, Err));
	TestEqual(TEXT("真人死亡立即判 EnemyWin"), K.GetOutcome(), EHKBattleOutcome::EnemyWin);
	TestEqual(TEXT("G07 胜负只记一次"), K.CountFactsByMoment(EHKAtomicMoment::G07), 1);
	TestEqual(TEXT("G08 结束只记一次"), K.CountFactsByMoment(EHKAtomicMoment::G08), 1);
	TestFalse(TEXT("终局后禁止推进"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("同局 M1～M3 全程实体守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKRoundSkipProgress, "HeroKill.Recheck.RoundSkipProgress", HeroKillM6D04Tests::Flags)
bool FHKRoundSkipProgress::RunTest(const FString&)
{
	FString Err;
	for (int32 Mode = 0; Mode < 3; ++Mode)
	{
		auto Config = HKLoadoutParity::MakeConfig(HeroKillS21TestInternal::MakeBaseRequest(120315, 120315, {}, {}, {}), false);
		Config.SeatLoadouts.Reset();
		Config.OpeningCardsPerSeat = 1;
		Config.MaxRounds = 100;
		Config.Deck.bShuffle = false;
		Config.Deck.Entries.SetNum(2);
		Config.Deck.ExpectedTotalCount = 2;
		for (auto& Entry : Config.Deck.Entries) Entry.Count = 1;
		FHKFlowListenerSpec Hook;
		Hook.Registration.OwnerSeat = 1;
		Hook.Registration.SkillId = TEXT("SK_END_SKIP");
		Hook.Registration.HandlerId = TEXT("EFF_PHASE");
		Hook.Registration.ListenMoment = EHKAtomicMoment::T08;
		Hook.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		Hook.Registration.EffectTargetRule = EHKEffectTargetRule::DeferredSelect;
		Hook.bAskConfirm = true;
		Hook.Action = EHKFlowListenerAction::ScheduleSkipSeatFullTurn;
		Config.Listeners.Add(Hook);
		const bool bSchedule = Mode != 0;
		if (Mode == 2)
		{
			Hook.Registration.OwnerSeat = 0;
			Hook.Registration.SkillId = TEXT("SK_FIRST_SKIP");
			Config.Listeners.Add(Hook);
		}
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("双空开局"), B.TryStart(Config, Err))) return false;
		for (int32 Step = 0; Step < 40 && B.GetOutcome() == EHKBattleOutcome::InProgress; ++Step)
		{
			if (B.HasOpenRequest())
			{
				if (!TestEqual(TEXT("回合结束选席"), B.GetOpenRequest().PromptKey,
					FString(B.GetTurnOwnerSeat() == 1 ? TEXT("SK_END_SKIP") : TEXT("SK_FIRST_SKIP")))) return false;
				auto Choice = HKLoadoutParity::Reply(B, bSchedule && B.GetCompletedRounds() == 0);
				if (Choice.bAccept)
				{
					const auto Seq = Choice.RequestSeq;
					TestFalse(TEXT("缺目标拒绝"), B.SubmitDecision(Choice, Err));
					TestEqual(TEXT("保留原问"), B.GetOpenRequest().RequestSeq, Seq);
					Choice.ChosenTargetSeat = Mode == 2 ? 0 : 1;
				}
				if (!TestTrue(TEXT("确认或放弃预约"), B.SubmitDecision(Choice, Err))) return false;
				if (Choice.bAccept)
				{
					// 首席在新轮开始立即到期，末席则要等下一次轮转。
					const bool bConsumed = Choice.ResponderSeat == 1 && Choice.ChosenTargetSeat == 0;
					TestEqual(TEXT("预约按目标到点消费"), B.IsFullTurnScheduledToSkip(Choice.ChosenTargetSeat), !bConsumed);
					TestEqual(TEXT("新增持续状态后不判耗尽"), B.GetOutcome(), EHKBattleOutcome::InProgress);
				}
			}
			else if (B.GetPhase() == EHeroKillTurnPhase::Play)
			{
				if (!B.TryEndPlay(B.GetTurnOwnerSeat(), Err)) return false;
			}
			else if (!B.TryAdvancePhase(Err)) return false;
		}
		TestEqual(TEXT("预约生效及到期分别计入当轮"), B.GetCompletedRounds(), bSchedule ? 3 : 1);
		TestEqual(TEXT("跳过次数"), B.CountFactsByMoment(EHKAtomicMoment::T10), bSchedule ? 1 : 0);
		TestFalse(TEXT("预约已清理"), B.IsFullTurnScheduledToSkip(0) || B.IsFullTurnScheduledToSkip(1));
		TestEqual(TEXT("无变化整轮才耗尽"), B.GetOutcome(), EHKBattleOutcome::DrawExhausted);
		for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
		{
			TestEqual(TEXT("排程不取数"), B.GetRng().GetStreamConsumedDraws(Stream), 0ULL);
		}
		TestTrue(TEXT("双空期间无移牌"), B.GetZones().GetDrawPile().IsEmpty() && B.GetZones().GetDiscardPile().IsEmpty());
		TestTrue(TEXT("牌区守恒"), B.GetZones().VerifyConservation(Err));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
