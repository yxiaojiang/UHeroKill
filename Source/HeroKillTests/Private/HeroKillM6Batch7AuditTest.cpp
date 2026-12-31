// 版权与工程归属：HeroKill
// 职责：核销 Step M6 第 6 轮第 7 批（7A 生产写点与目录 164 项符号对齐 + P02 放弃/取消/条件跳过/失效/预览/错号/发动/恢复与 SQLite 冷读 + S10/S11/Q01～05 + 7B 06.02/05.28 业务链/共用防重）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、Kernel/HKAtomicCatalog.h、HeroKillLoadoutParityFixture.h、SQLiteCore、HeroKillData 存储服务。
// 生命周期边界：仅 WITH_DEV_AUTOMATION_TESTS 下运行；临时 SQLite 目录随测试结束自动删除，零污染正式数据。

#include "CoreMinimal.h"
#include "HAL/FileManager.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKAtomicCatalog.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "SQLiteDatabase.h"
#include "Storage/HeroKillProgressionService.h"
#include "Storage/HeroKillStorageService.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM6Batch7Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	struct FScopedBatch7TempDir
	{
		FString DirPath;
		explicit FScopedBatch7TempDir(const TCHAR* Tag)
		{
			DirPath = FPaths::ConvertRelativePathToFull(FPaths::Combine(
				FPaths::ProjectSavedDir(), TEXT("TempM6Batch7Tests"),
				FString::Printf(TEXT("%s_%s"), Tag, *FGuid::NewGuid().ToString(EGuidFormats::Digits))));
			IFileManager::Get().MakeDirectory(*DirPath, true);
		}
		~FScopedBatch7TempDir()
		{
			IFileManager::Get().DeleteDirectory(*DirPath, false, true);
		}
	};

	static FHKLoadoutTestRequest MakeTwoOptionalLoadoutReq(uint64 Seed, int32 ProbA, int32 ProbB, bool bSecondMandatory = false)
	{
		FHeroKillSkillDefinition SkillA = HKLoadoutParity::MakeSkill(
			TEXT("SK_B7_OPT_A"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), ProbA,
			HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		SkillA.SourceCategory = EHeroKillSkillDefSource::MainSeal;

		FHeroKillSkillDefinition SkillB = HKLoadoutParity::MakeSkill(
			TEXT("SK_B7_OPT_B"),
			bSecondMandatory ? EHeroKillSkillTriggerMode::MandatoryTrigger : EHeroKillSkillTriggerMode::OptionalTrigger,
			TEXT("OnPhaseStart"), TEXT("Self"), ProbB,
			HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		SkillB.SourceCategory = EHeroKillSkillDefSource::MainSeal;

		FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(
			Seed, Seed, {}, {},
			{ { TEXT("SK_B7_OPT_A"), SkillA }, { TEXT("SK_B7_OPT_B"), SkillB } });
		Req.Seat0Hero.MainSealSlotCount = 2;

		FHeroKillMainSealDefinition MainA;
		MainA.SealId = TEXT("MAIN_B7_A");
		MainA.MaxLevel = 2;
		MainA.GrantedSkillIds = { TEXT("SK_B7_OPT_A") };
		MainA.Levels.AddDefaulted_GetRef().Level = 1;
		MainA.Levels.AddDefaulted_GetRef().Level = 2;
		Req.MainSealsById.Add(MainA.SealId, MainA);

		FHeroKillMainSealDefinition MainB;
		MainB.SealId = TEXT("MAIN_B7_B");
		MainB.MaxLevel = 2;
		MainB.GrantedSkillIds = { TEXT("SK_B7_OPT_B") };
		MainB.Levels.AddDefaulted_GetRef().Level = 1;
		MainB.Levels.AddDefaulted_GetRef().Level = 2;
		Req.MainSealsById.Add(MainB.SealId, MainB);

		Req.Seat0Seals.Add({ EHeroKillSealCategory::Main, 0, MainA.SealId, 1 });
		Req.Seat0Seals.Add({ EHeroKillSealCategory::Main, 1, MainB.SealId, 1 });
		return Req;
	}

	static int32 CountFactWithTag(const FHKBattleFlowKernel& K, EHKAtomicMoment Moment, const TCHAR* SubStr)
	{
		int32 Count = 0;
		for (const FHKAtomicFactRecord& F : K.GetAuditRecords())
		{
			if (F.Moment == Moment && (!SubStr || F.ReasonTag.Contains(SubStr)))
			{
				++Count;
			}
		}
		return Count;
	}

	static void AddBasicDeck(FHKBattleFlowStartConfig& Cfg, int32 Count, const TCHAR* CardId = TEXT("CARD_DEMO_STRIKE"))
	{
		Cfg.Deck.DeckId = TEXT("B7_DECK");
		Cfg.Deck.Name = TEXT("第7批测试牌堆");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.ExpectedTotalCount = Count;
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.Entries.Reset();
		for (int32 i = 0; i < Count; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = CardId;
			E.Suit = (i % 2 == 0) ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical((i % 13) + 1, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM6B7CatalogAlignTest, "HeroKill.M6.Batch7.CatalogWritePointsAligned", HeroKillM6Batch7Tests::Flags)
bool FHeroKillM6B7CatalogAlignTest::RunTest(const FString& Parameters)
{
	const TArray<FHKAtomicMomentDescriptor>& All = FHKAtomicCatalog::GetAllEntries();
	TestEqual(TEXT("目录精确 164 项"), All.Num(), 164);

	static const TCHAR* ForbiddenTokens[] = {
		TEXT("FHKCombatKernel::"),
		TEXT("FHKTurnPhaseKernel::"),
		TEXT("HKTurnPhaseFrames::"),
		TEXT("HKStrikeAndTrickFrames::"),
		TEXT("HKJudgmentFrames::"),
		TEXT("HKDelayedCardFrames::"),
		TEXT("HKInteractionFrames::"),
		TEXT("HKCardPlayFrames::"),
		TEXT("HKVitalityWritePoint::"),
		TEXT("FHeroKillProbPipeline::QueryEligibility"),
		TEXT("FHeroKillProbPipeline::RecordSkipped"),
		TEXT("ResumeTopFrame")
	};

	TSet<FString> SeenCodes;
	TSet<EHKAtomicMoment> SeenMoments;
	int32 FixtureCount = 0;
	for (const FHKAtomicMomentDescriptor& Desc : All)
	{
		TestFalse(FString::Printf(TEXT("%s 编号唯一"), *Desc.Code), SeenCodes.Contains(Desc.Code));
		SeenCodes.Add(Desc.Code);
		TestFalse(FString::Printf(TEXT("%s 枚举唯一"), *Desc.Code), SeenMoments.Contains(Desc.Moment));
		SeenMoments.Add(Desc.Moment);
		TestFalse(FString::Printf(TEXT("%s 写点非空"), *Desc.Code), Desc.WritePointOwner.IsEmpty());
		int32 Sep = INDEX_NONE;
		TestTrue(FString::Printf(TEXT("%s 写点含完整 F 类名前缀与限定名: %s"), *Desc.Code, *Desc.WritePointOwner),
			Desc.WritePointOwner.FindChar(TEXT(':'), Sep) && Desc.WritePointOwner.Mid(Sep, 2).Equals(TEXT("::"))
			&& Desc.WritePointOwner.StartsWith(TEXT("F")) && Sep >= 2 && !Desc.WritePointOwner.Mid(Sep + 2).IsEmpty());
		for (const TCHAR* Bad : ForbiddenTokens)
		{
			TestFalse(FString::Printf(TEXT("%s 禁止残留旧核/占位符 %s"), *Desc.Code, Bad),
				Desc.WritePointOwner.Contains(Bad));
		}
		if (Desc.bFixtureOnly)
		{
			++FixtureCount;
			TestEqual(FString::Printf(TEXT("%s 预留项标注 Fixture"), *Desc.Code), Desc.FormalReverifyStep, FString(TEXT("Fixture")));
		}
	}
	TestEqual(TEXT("仅 L12 与 H16 两项测试夹具预留"), FixtureCount, 2);
	TestEqual(TEXT("G03 归属 FHKCardMoveWritePoint::CommitOpeningDeal"), FHKAtomicCatalog::FindByCode(TEXT("G03"))->WritePointOwner, FString(TEXT("FHKCardMoveWritePoint::CommitOpeningDeal")));
	TestEqual(TEXT("G06 归属 RotateToNextAliveTurnOwner"), FHKAtomicCatalog::FindByCode(TEXT("G06"))->WritePointOwner, FString(TEXT("FHKBattleFlowKernel::RotateToNextAliveTurnOwner")));
	TestEqual(TEXT("T05 代表归属 TryAdvancePhase"), FHKAtomicCatalog::FindByCode(TEXT("T05"))->WritePointOwner, FString(TEXT("FHKBattleFlowKernel::TryAdvancePhase")));
	TestEqual(TEXT("T13 归属 PumpTurnLifecycle"), FHKAtomicCatalog::FindByCode(TEXT("T13"))->WritePointOwner, FString(TEXT("FHKBattleFlowKernel::PumpTurnLifecycle")));
	TestEqual(TEXT("D04 归属 BeginSuspendableDraw"), FHKAtomicCatalog::FindByCode(TEXT("D04"))->WritePointOwner, FString(TEXT("FHKBattleFlowKernel::BeginSuspendableDraw")));
	TestEqual(TEXT("C05 归属 FHKCardMoveWritePoint::CommitMoveBatch"), FHKAtomicCatalog::FindByCode(TEXT("C05"))->WritePointOwner, FString(TEXT("FHKCardMoveWritePoint::CommitMoveBatch")));
	TestEqual(TEXT("C06 归属 FHKCardMoveWritePoint::CommitMoveBatch"), FHKAtomicCatalog::FindByCode(TEXT("C06"))->WritePointOwner, FString(TEXT("FHKCardMoveWritePoint::CommitMoveBatch")));
	TestEqual(TEXT("L11 归属 StepDeathFrame"), FHKAtomicCatalog::FindByCode(TEXT("L11"))->WritePointOwner, FString(TEXT("FHKBattleFlowKernel::StepDeathFrame")));
	TestEqual(TEXT("H14 归属 ExecuteRecoverHpInCurrentRoot"), FHKAtomicCatalog::FindByCode(TEXT("H14"))->WritePointOwner, FString(TEXT("FHKBattleFlowKernel::ExecuteRecoverHpInCurrentRoot")));
	TestEqual(TEXT("J11 归属 StepDelayedSettleFrame"), FHKAtomicCatalog::FindByCode(TEXT("J11"))->WritePointOwner, FString(TEXT("FHKBattleFlowKernel::StepDelayedSettleFrame")));
	TestEqual(TEXT("S10 归属 OpenFlowRequest"), FHKAtomicCatalog::FindByCode(TEXT("S10"))->WritePointOwner, FString(TEXT("FHKBattleFlowKernel::OpenFlowRequest")));
	TestEqual(TEXT("S11 归属 RecordRequestMoment"), FHKAtomicCatalog::FindByCode(TEXT("S11"))->WritePointOwner, FString(TEXT("FHKBattleFlowKernel::RecordRequestMoment")));
	TestEqual(TEXT("P02 归属 RecordLoadoutConfirmOutcome"), FHKAtomicCatalog::FindByCode(TEXT("P02"))->WritePointOwner, FString(TEXT("FHKBattleFlowKernel::RecordLoadoutConfirmOutcome")));
	TestEqual(TEXT("Q01 归属 BeginFreshRootScope"), FHKAtomicCatalog::FindByCode(TEXT("Q01"))->WritePointOwner, FString(TEXT("FHKBattleFlowKernel::BeginFreshRootScope")));
	TestEqual(TEXT("Q05 归属 SealFault"), FHKAtomicCatalog::FindByCode(TEXT("Q05"))->WritePointOwner, FString(TEXT("FHKBattleFlowKernel::SealFault")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM6B7P02Test, "HeroKill.M6.Batch7.P02DeclineCancelSkipPreviewAndStorage", HeroKillM6Batch7Tests::Flags)
bool FHeroKillM6B7P02Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillM6Batch7Tests;
	// 1. 单项放弃继续下一项 + 错号零副作用 + 稳定锚点键 + 合法发动 + SQLite 冷读
	{
		FHKLoadoutTestRequest Req = MakeTwoOptionalLoadoutReq(7001ULL, 5000, 5000, false);
		FHKBattleFlowKernel K; FString Err;
		FHKBattleFlowStartConfig Cfg = HKLoadoutParity::MakeConfig(Req, false);
		Cfg.bStartInPlayPhase = false;
		if (!TestTrue(TEXT("P02 单项放弃开局"), K.TryStart(Cfg, Err))) { AddError(Err); return false; }
		const uint64 SkillDrawsBefore = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();

		// 预览检查绝不产生统计或抽样
		FHKProbSourceSpec PreviewSpec;
		PreviewSpec.OwnerSeat = 0; PreviewSpec.SkillId = TEXT("SK_B7_OPT_A"); PreviewSpec.HookKind = EHKProbHookKind::LoadoutSkill;
		FHKProbOpportunityContext PreviewCtx; PreviewCtx.bIsPreviewOnly = true;
		bool bRec = false; int32 Thr = 0; FString SkipR, PErr;
		TestTrue(TEXT("预览记录返回成功"), K.GetMutableProbabilityRuntime().RecordOpportunitySkipOrDecline(PreviewSpec, PreviewCtx, true, bRec, Thr, SkipR, PErr));
		TestFalse(TEXT("预览不记入漏斗"), bRec);
		TestEqual(TEXT("预览零技能流"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillDrawsBefore);

		// 推进至开始阶段触发两项可选配装技能询问（同席同级先自选序）
		TestTrue(TEXT("推进进入阶段询问"), K.TryAdvancePhase(Err));
		if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillOrder)
		{
			FHKFlowDecisionSubmission Ord = HKLoadoutParity::Reply(K, true);
			Ord.OrderedTokens = { K.GetOpenRequest().Options[0].OpaqueToken, K.GetOpenRequest().Options[1].OpaqueToken };
			TestTrue(TEXT("提交同级自选序"), K.SubmitDecision(Ord, Err));
		}
		if (!TestEqual(TEXT("首项进入确认窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm)) return false;
		const uint64 Seq1 = K.GetOpenRequest().RequestSeq;
		const FString FirstSkill = K.GetOpenRequest().PromptKey;
		// 错号提交零副作用、零 S11、零 P02
		FHKFlowDecisionSubmission BadSeq = HKLoadoutParity::Reply(K, false);
		BadSeq.RequestSeq = Seq1 + 99ULL;
		TestFalse(TEXT("错号放弃拒绝"), K.SubmitDecision(BadSeq, Err));
		TestEqual(TEXT("错号保原问"), K.GetOpenRequest().RequestSeq, Seq1);
		TestEqual(TEXT("错号零 P02"), CountFactWithTag(K, EHKAtomicMoment::P02, nullptr), 0);

		// 单项放弃首项 -> 记 1 次 PlayerDeclined、零技能流、零自然分母，并继续询问第二项
		TestTrue(TEXT("单项放弃首项成功"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("单项放弃产 1 条 P02 PlayerDeclined"), CountFactWithTag(K, EHKAtomicMoment::P02, TEXT("PlayerDeclined")), 1);
		TestEqual(TEXT("单项放弃零技能流"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillDrawsBefore);
		TestEqual(TEXT("单项放弃后继续询问第二项"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestNotEqual(TEXT("第二项为另一技能"), K.GetOpenRequest().PromptKey, FirstSkill);

		FHeroKillFunnelKey KeyA; KeyA.SourceId = FirstSkill; KeyA.Level = 1; KeyA.JudgmentUnit = TEXT("PerCard"); KeyA.FinalThreshold = 5000;
		const FHeroKillFunnelCounts* RowA = K.GetProbabilityRuntime().GetFunnel().Find(KeyA);
		if (!TestNotNull(TEXT("放弃技能已写入漏斗"), RowA)) return false;
		TestEqual(TEXT("PlayerDeclines=1"), RowA->PlayerDeclines, static_cast<int64>(1));
		TestEqual(TEXT("NaturalJudgments=0"), RowA->NaturalJudgments, static_cast<int64>(0));

		// 合法发动第二项 -> 验证稳定锚点键与真实技能流推进
		const FString SecondSkill = K.GetOpenRequest().PromptKey;
		TestTrue(TEXT("合法确认发动第二项"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
		TestEqual(TEXT("合法发动推进技能流恰 1 次"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillDrawsBefore + 1ULL);
		TestTrue(TEXT("手牌变化 <=1（成功摸1或失败0）"), K.GetZones().GetHandCards(0).Num() >= HandBefore && K.GetZones().GetHandCards(0).Num() <= HandBefore + 1);

		// 验证恢复重投同稳定锚点防重（不耦合 LoadoutRollCount）：删除死变量，用精确同键真实调用 RecordOpportunitySkipOrDecline 与 EvaluateHookBatch
		const auto& Recs = K.GetProbabilityRuntime().GetRecords();
		if (!TestEqual(TEXT("仅 1 条自然判定记录"), Recs.Num(), 1)) return false;
		TestFalse(TEXT("判定键使用稳定锚点非顺序计数"), Recs[0].JudgmentKey.Contains(TEXT(":1#")));
		TestNotNull(TEXT("稳定键可回查已判定记录"), K.GetProbabilityRuntime().FindRecordByKey(Recs[0].JudgmentKey));

		FHeroKillFunnelKey KeyB; KeyB.SourceId = SecondSkill; KeyB.Level = 1; KeyB.JudgmentUnit = TEXT("PerCard"); KeyB.FinalThreshold = 5000;
		const FHeroKillFunnelCounts* RowB = K.GetProbabilityRuntime().GetFunnel().Find(KeyB);
		if (!TestNotNull(TEXT("发动技能已写入漏斗"), RowB)) return false;
		TestEqual(TEXT("发动前 NaturalJudgments=1"), RowB->NaturalJudgments, static_cast<int64>(1));
		TestEqual(TEXT("发动前 PlayerDeclines=0"), RowB->PlayerDeclines, static_cast<int64>(0));

		// 从 Recs[0].JudgmentKey 解析精确稳定锚点键字段：S<Seat>#<SourceId>#<Gen>#<Skill>#<Handler>#<Unit>#<OppKey>#<UnitId>
		TArray<FString> KeyParts;
		Recs[0].JudgmentKey.ParseIntoArray(KeyParts, TEXT("#"), false);
		if (!TestEqual(TEXT("判定键含 8 段锚点"), KeyParts.Num(), 8)) return false;
		uint32 ParsedGen = 1U;
		int32 ParsedHandler = 0;
		uint64 ParsedUnitId = 0ULL;
		LexTryParseString(ParsedGen, *KeyParts[2]);
		LexTryParseString(ParsedHandler, *KeyParts[4]);
		LexTryParseString(ParsedUnitId, *KeyParts[7]);

		FHKProbSourceSpec ReplaySpec;
		ReplaySpec.OwnerSeat = 0;
		ReplaySpec.SourceInstanceId = Recs[0].SourceInstanceId;
		ReplaySpec.SourceGeneration = ParsedGen;
		ReplaySpec.SkillId = SecondSkill;
		ReplaySpec.Level = 1;
		ReplaySpec.HandlerIndex = ParsedHandler;
		ReplaySpec.HookKind = EHKProbHookKind::LoadoutSkill;
		ReplaySpec.UnitKind = EHKProbUnitGranularity::PerCard;
		ReplaySpec.BasePermyriad = 5000;
		FHKProbOpportunityContext ReplayCtx;
		ReplayCtx.OpportunityKey = KeyParts[6];
		ReplayCtx.UnitId = ParsedUnitId;
		ReplayCtx.AttackerSeat = 0;
		TestEqual(TEXT("重投键与已判定稳定锚点键逐字一致"),
			FHKProbabilityRuntime::MakeJudgmentKey(ReplaySpec, ReplayCtx), Recs[0].JudgmentKey);

		bool bDupRec = false; int32 DupThr = 0; FString DupSkip, DupErr;
		const uint64 SkillDrawsBeforeReplay = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		TestTrue(TEXT("同键重投 RecordOpportunitySkipOrDecline 幂等返回"),
			K.GetMutableProbabilityRuntime().RecordOpportunitySkipOrDecline(ReplaySpec, ReplayCtx, true, bDupRec, DupThr, DupSkip, DupErr));
		TestFalse(TEXT("同键重投绝不再入漏斗"), bDupRec);
		TArray<FHKProbJudgmentRecord> DupBatchOut;
		ReplayCtx.bPlayerDeclined = true;
		TestTrue(TEXT("同键重投 EvaluateHookBatch 幂等返回"),
			K.GetMutableProbabilityRuntime().EvaluateHookBatch({ ReplaySpec }, ReplayCtx, K.GetMutableBattleRng(), DupBatchOut, DupErr));
		TestEqual(TEXT("同键重投 EvaluateHookBatch 零新记录"), DupBatchOut.Num(), 0);
		TestEqual(TEXT("同键重投判定记录总数保持 1"), K.GetProbabilityRuntime().GetRecords().Num(), 1);
		TestEqual(TEXT("同键重投零额外技能流"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillDrawsBeforeReplay);
		RowB = K.GetProbabilityRuntime().GetFunnel().Find(KeyB);
		TestEqual(TEXT("同键重投后 NaturalJudgments 保持 1"), RowB ? RowB->NaturalJudgments : -1, static_cast<int64>(1));
		TestEqual(TEXT("同键重投后 PlayerDeclines 保持 0"), RowB ? RowB->PlayerDeclines : -1, static_cast<int64>(0));

		// 无关印（HookKind::None）与被封锁来源（bDisabled）均不进漏斗
		FHKProbSourceSpec UnrelatedSpec = ReplaySpec;
		UnrelatedSpec.SkillId = TEXT("SK_B7_UNRELATED");
		UnrelatedSpec.HookKind = EHKProbHookKind::None;
		FHKProbOpportunityContext UnrelatedCtx;
		UnrelatedCtx.OpportunityKey = TEXT("Unrelated:1");
		UnrelatedCtx.UnitId = 9001ULL;
		bool bUnrelRec = false;
		TestTrue(TEXT("无关印返回成功"), K.GetMutableProbabilityRuntime().RecordOpportunitySkipOrDecline(UnrelatedSpec, UnrelatedCtx, true, bUnrelRec, DupThr, DupSkip, DupErr));
		TestFalse(TEXT("无关印不进漏斗"), bUnrelRec);
		TestNull(TEXT("无关印无漏斗分组"), K.GetProbabilityRuntime().GetFunnel().Find(FHeroKillFunnelKey{ TEXT("SK_B7_UNRELATED"), 1, TEXT("PerCard"), 5000 }));

		FHKProbSourceSpec DisabledSpec = ReplaySpec;
		DisabledSpec.SkillId = TEXT("SK_B7_DISABLED");
		DisabledSpec.bDisabled = true;
		FHKProbOpportunityContext DisabledCtx;
		DisabledCtx.OpportunityKey = TEXT("Disabled:1");
		DisabledCtx.UnitId = 9002ULL;
		bool bDisRec = false;
		TestTrue(TEXT("被封锁来源返回成功"), K.GetMutableProbabilityRuntime().RecordOpportunitySkipOrDecline(DisabledSpec, DisabledCtx, false, bDisRec, DupThr, DupSkip, DupErr));
		TestFalse(TEXT("被封锁来源不进自然/条件跳过漏斗"), bDisRec);
		TestNull(TEXT("被封锁来源无漏斗分组"), K.GetProbabilityRuntime().GetFunnel().Find(FHeroKillFunnelKey{ TEXT("SK_B7_DISABLED"), 1, TEXT("PerCard"), 5000 }));

		// 经正式生产结算入口 FHeroKillProgressionService::SettleAndRecordBattleOutcome 落库 SkillStatistics 并关库冷读
		FScopedBatch7TempDir Temp(TEXT("P02Stats"));
		FHeroKillStorageService Svc;
		FHeroKillStorageOptions OpenOpt; OpenOpt.StorageRootDir = Temp.DirPath; OpenOpt.bAutoBackupOnWrite = false;
		if (!TestTrue(TEXT("打开隔离 SQLite 存储"), Svc.OpenOrInitialize(OpenOpt).bSuccess)) return false;
		const FString DbPath = Svc.GetPaths().DatabasePath;
		{
			FHeroKillProgressionConfig EmptyProgCfg;
			FHeroKillProgressionService ProgSvc(Svc, EmptyProgCfg, nullptr);
			FHeroKillBattleSettlementRequest SettleReq;
			SettleReq.BattleId = 7001;
			SettleReq.RuleSetId = TEXT("RULE_V1");
			SettleReq.ContentVersion = TEXT("0.1");
			SettleReq.AlgorithmVersion = TEXT("1.0");
			SettleReq.BattleSeed = 7001;
			SettleReq.Outcome = TEXT("Victory");
			SettleReq.TotalRounds = 1;
			SettleReq.WinnerSeat = 0;
			SettleReq.Seat0HeroId = TEXT("H0");
			SettleReq.Seat1HeroId = TEXT("H1");
			SettleReq.Participants.Add({ 0, TEXT("H0"), TEXT("Ally"), true, 1, 1, 100, true });
			SettleReq.Participants.Add({ 1, TEXT("H1"), TEXT("Enemy"), false, 1, 1, 100, false });

			auto PushStat = [&SettleReq](const FHeroKillFunnelKey& KKey, const FHeroKillFunnelCounts& C)
			{
				FHeroKillSkillStatInput Stat;
				Stat.SourceKey = KKey.SourceId;
				Stat.SourceId = KKey.SourceId;
				Stat.SkillLevel = KKey.Level;
				Stat.EvalUnit = KKey.JudgmentUnit;
				Stat.FinalThresholdBp = KKey.FinalThreshold;
				Stat.TotalEvents = C.TotalEvents;
				Stat.ConditionPassed = C.ConditionMet;
				Stat.QuotaCostPassed = C.PassedLimitAndCost;
				Stat.ConfirmedOrForced = C.Confirmed;
				Stat.EffectiveNaturalRolls = C.NaturalJudgments;
				Stat.NaturalSuccesses = C.NaturalSuccesses;
				Stat.FinalEffectApplied = C.EffectsApplied;
				Stat.PlayerDeclined = C.PlayerDeclines;
				Stat.TargetInvalidated = C.TargetLost;
				Stat.ForcedTestCount = C.ForcedInjections;
				SettleReq.SkillStats.Add(Stat);
			};
			PushStat(KeyA, *RowA);
			PushStat(KeyB, *RowB);

			const FHeroKillBattleSettlementResult SettleRes = ProgSvc.SettleAndRecordBattleOutcome(SettleReq);
			TestTrue(TEXT("正式结算入口落库成功"), SettleRes.Storage.bSuccess && SettleRes.Storage.bPrimaryCommitted);
		}
		Svc.Close();

		{
			FSQLiteDatabase ColdDb;
			if (!TestTrue(TEXT("冷读重开 SQLite 库"), ColdDb.Open(*DbPath, ESQLiteDatabaseOpenMode::ReadOnly))) return false;
			int32 RowsRead = 0;
			int64 DeclinedA = -1, NatA = -1, DeclinedB = -1, NatB = -1;
			const bool bQueryOk = ColdDb.Execute(
				TEXT("SELECT SourceId, PlayerDeclined, EffectiveNaturalRolls FROM SkillStatistics WHERE BattleId=7001;"),
				[&](const FSQLitePreparedStatement& Stmt)
				{
					FString Sid;
					int64 Pd = -1, En = -1;
					Stmt.GetColumnValueByIndex(0, Sid);
					Stmt.GetColumnValueByIndex(1, Pd);
					Stmt.GetColumnValueByIndex(2, En);
					if (Sid == FirstSkill) { DeclinedA = Pd; NatA = En; }
					else if (Sid == SecondSkill) { DeclinedB = Pd; NatB = En; }
					++RowsRead;
					return ESQLitePreparedStatementExecuteRowResult::Continue;
				}) != INDEX_NONE;
			TestTrue(TEXT("冷读查询 SkillStatistics"), bQueryOk);
			TestEqual(TEXT("冷读恰好 2 条技能统计行"), RowsRead, 2);
			TestEqual(TEXT("冷读放弃技能 PlayerDeclined=1"), DeclinedA, static_cast<int64>(1));
			TestEqual(TEXT("冷读放弃技能 EffectiveNaturalRolls=0"), NatA, static_cast<int64>(0));
			TestEqual(TEXT("冷读发动技能 PlayerDeclined=0"), DeclinedB, static_cast<int64>(0));
			TestEqual(TEXT("冷读发动技能 EffectiveNaturalRolls=1"), NatB, static_cast<int64>(1));
			ColdDb.Close();
		}
	}

	// 2. 支付取消关闭本人本次剩余可选项（仅本人实际选择记 1 次 PlayerDeclined；强制项、他席与下一次新机会照常）
	{
		FHKLoadoutTestRequest Req = MakeTwoOptionalLoadoutReq(7002ULL, 5000, 10000, false);
		FHeroKillSkillDefinition MandSkill = HKLoadoutParity::MakeSkill(
			TEXT("SK_B7_MAND"), EHeroKillSkillTriggerMode::MandatoryTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 10000,
			HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		MandSkill.SourceCategory = EHeroKillSkillDefSource::MainSeal;
		Req.SkillsById.Add(MandSkill.SkillId, MandSkill);
		Req.Seat0Hero.MainSealSlotCount = 3;
		FHeroKillMainSealDefinition MainM;
		MainM.SealId = TEXT("MAIN_B7_MAND");
		MainM.MaxLevel = 1;
		MainM.GrantedSkillIds = { MandSkill.SkillId };
		MainM.Levels.AddDefaulted_GetRef().Level = 1;
		Req.MainSealsById.Add(MainM.SealId, MainM);
		Req.Seat0Seals.Add({ EHeroKillSealCategory::Main, 2, MainM.SealId, 1 });

		FHKBattleFlowKernel K; FString Err;
		FHKBattleFlowStartConfig Cfg = HKLoadoutParity::MakeConfig(Req, false);
		Cfg.bStartInPlayPhase = false;
		Cfg.MaxRounds = 4;
		// 为他席（席 1）注册同一 OnPhaseStart 时点的可选监听，验证席 0 支付取消不影响他席
		FHKFlowListenerSpec Seat1Opt;
		Seat1Opt.Registration.OwnerSeat = 1;
		Seat1Opt.Registration.SkillId = TEXT("SK_B7_S1_OPT");
		Seat1Opt.Registration.HandlerId = TEXT("EFF_DRAW");
		Seat1Opt.Registration.ListenMoment = EHKAtomicMoment::T04;
		Seat1Opt.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Seat1Opt.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Seat1Opt.bAskConfirm = true;
		Seat1Opt.Action = EHKFlowListenerAction::DrawCards;
		Seat1Opt.IntParam = 1;
		Seat1Opt.Tag = TEXT("SK_B7_S1_OPT");
		Cfg.Listeners.Add(Seat1Opt);

		if (!TestTrue(TEXT("支付取消开局"), K.TryStart(Cfg, Err))) return false;
		const int32 S0HandOpen = K.GetZones().GetHandCards(0).Num();
		const int32 S1HandOpen = K.GetZones().GetHandCards(1).Num();
		const uint64 SkillDrawsBefore = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		TestTrue(TEXT("推进触发强制项+双可选+他席"), K.TryAdvancePhase(Err));
		if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillOrder)
		{
			FHKFlowDecisionSubmission Ord = HKLoadoutParity::Reply(K, true);
			Ord.OrderedTokens = { K.GetOpenRequest().Options[0].OpaqueToken, K.GetOpenRequest().Options[1].OpaqueToken };
			TestTrue(TEXT("提交自选序"), K.SubmitDecision(Ord, Err));
		}
		if (!TestEqual(TEXT("停于席 0 可选确认"), K.GetOpenRequest().ResponderSeat, 0)) return false;
		FHKFlowDecisionSubmission Cancel = HKLoadoutParity::Reply(K, false);
		Cancel.bCancelPayment = true;
		TestTrue(TEXT("提交支付取消"), K.SubmitDecision(Cancel, Err));

		// 席 0 本人剩余可选项已关闭，但他席（席 1）可选确认必须照常打开
		if (!TestTrue(TEXT("支付取消后他席仍保留开放请求"), K.HasOpenRequest())) return false;
		TestEqual(TEXT("他席确认窗归属席 1"), K.GetOpenRequest().ResponderSeat, 1);
		TestEqual(TEXT("他席确认窗确为 SK_B7_S1_OPT"), K.GetOpenRequest().PromptKey, FString(TEXT("SK_B7_S1_OPT")));
		TestTrue(TEXT("他席正常接受发动"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
		TestEqual(TEXT("他席正常摸 1 张"), K.GetZones().GetHandCards(1).Num(), S1HandOpen + 1);
		TestEqual(TEXT("席 0 强制项照常摸 1 张"), K.GetZones().GetHandCards(0).Num(), S0HandOpen + 1);
		TestTrue(TEXT("强制项 SK_B7_MAND 正常结算 S07"), K.GetPublishedFacts().ContainsByPredicate([](const FHKAtomicFactRecord& F)
		{
			return F.Moment == EHKAtomicMoment::S07 && F.ReasonTag.Contains(TEXT("SK_B7_MAND"));
		}));
		TestEqual(TEXT("支付取消仅记 1 次 P02 PaymentCancelled"), CountFactWithTag(K, EHKAtomicMoment::P02, TEXT("PaymentCancelled")), 1);
		TestEqual(TEXT("支付取消零 S11 误报 Accept（仅自选序与他席）"), CountFactWithTag(K, EHKAtomicMoment::S11, TEXT("Accept")), 2);
		TestEqual(TEXT("支付取消恰 1 次 S11 Cancel"), CountFactWithTag(K, EHKAtomicMoment::S11, TEXT("Cancel")), 1);
		TestEqual(TEXT("支付取消零技能流"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillDrawsBefore);
		FHeroKillFunnelKey KeyC1; KeyC1.SourceId = TEXT("SK_B7_OPT_A"); KeyC1.Level = 1; KeyC1.JudgmentUnit = TEXT("PerCard"); KeyC1.FinalThreshold = 5000;
		FHeroKillFunnelKey KeyC2; KeyC2.SourceId = TEXT("SK_B7_OPT_B"); KeyC2.Level = 1; KeyC2.JudgmentUnit = TEXT("PerCard"); KeyC2.FinalThreshold = 10000;
		const auto* RC1 = K.GetProbabilityRuntime().GetFunnel().Find(KeyC1);
		const auto* RC2 = K.GetProbabilityRuntime().GetFunnel().Find(KeyC2);
		const int64 TotalDeclined = (RC1 ? RC1->PlayerDeclines : 0) + (RC2 ? RC2->PlayerDeclines : 0);
		TestEqual(TEXT("连带关闭的剩余可选项绝不重复记 PlayerDeclined"), TotalDeclined, static_cast<int64>(1));

		// 推进至下一次新机会（席 0 次轮 Start 阶段），验证席 0 可选项照常重新询问
		bool bSawSeat0NextOpportunity = false;
		for (int32 Step = 0; Step < 40 && K.GetOutcome() == EHKBattleOutcome::InProgress; ++Step)
		{
			if (K.HasOpenRequest())
			{
				if (K.GetRoundNumber() >= 2 && K.GetTurnOwnerSeat() == 0 && K.GetOpenRequest().ResponderSeat == 0
					&& (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillOrder
						|| K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm))
				{
					bSawSeat0NextOpportunity = true;
					break;
				}
				if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillOrder)
				{
					FHKFlowDecisionSubmission Ord = HKLoadoutParity::Reply(K, true);
					for (const FHKRequestOption& Opt : K.GetOpenRequest().Options)
					{
						Ord.OrderedTokens.Add(Opt.OpaqueToken);
					}
					if (!TestTrue(FString::Printf(TEXT("推进新机会途中选序：%s"), *Err), K.SubmitDecision(Ord, Err))) break;
					continue;
				}
				if (!TestTrue(FString::Printf(TEXT("推进新机会途中应答(Kind=%d)：%s"), static_cast<int32>(K.GetOpenFlowRequestKind()), *Err),
					K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err))) break;
				continue;
			}
			if (K.GetPhase() == EHeroKillTurnPhase::Discard)
			{
				const int32 Owner = K.GetTurnOwnerSeat();
				const int32 Excess = K.GetZones().GetHandCards(Owner).Num() - K.GetHandLimit(Owner);
				if (Excess > 0)
				{
					TArray<int32> ToDiscard = K.GetZones().GetHandCards(Owner);
					ToDiscard.SetNum(Excess);
					if (!TestTrue(FString::Printf(TEXT("弃牌阶段超限弃牌：%s"), *Err), K.TryDiscardForTurn(Owner, ToDiscard, Err))) break;
					continue;
				}
			}
			const bool bOk = (K.GetPhase() == EHeroKillTurnPhase::Play) ? K.TryEndPlay(K.GetTurnOwnerSeat(), Err) : K.TryAdvancePhase(Err);
			if (!TestTrue(FString::Printf(TEXT("推进至次轮新机会：%s"), *Err), bOk)) break;
		}
		TestTrue(TEXT("下一次新机会席 0 可选技能照常询问"), bSawSeat0NextOpportunity);
	}

	// 3. 挂起期间热换失效 -> 不记 PlayerDeclined，记 P02 Invalidated + S11 Invalidated
	{
		FHKLoadoutTestRequest Req = MakeTwoOptionalLoadoutReq(7003ULL, 5000, 5000, false);
		Req.Seat0Seals.Pop(); // 仅留槽 0
		FHKBattleFlowKernel K; FString Err;
		FHKBattleFlowStartConfig Cfg = HKLoadoutParity::MakeConfig(Req, false);
		Cfg.bStartInPlayPhase = false;
		if (!TestTrue(TEXT("失效例开局"), K.TryStart(Cfg, Err))) return false;
		TestTrue(TEXT("推进进入确认"), K.TryAdvancePhase(Err));
		if (!TestEqual(TEXT("停于确认窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm)) return false;
		// 挂起期间卸下槽 0 主印使来源失效
		TestTrue(TEXT("挂起期卸下主印"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Main, 0, TEXT(""), 1 }, Err));
		TestTrue(TEXT("带旧确认提交安全失效跳过"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
		TestEqual(TEXT("失效产 P02 Invalidated"), CountFactWithTag(K, EHKAtomicMoment::P02, TEXT("Invalidated")), 1);
		TestEqual(TEXT("失效产 S11 Invalidated"), CountFactWithTag(K, EHKAtomicMoment::S11, TEXT("Invalidated")), 1);
		FHeroKillFunnelKey KeyI; KeyI.SourceId = TEXT("SK_B7_OPT_A"); KeyI.Level = 1; KeyI.JudgmentUnit = TEXT("PerCard"); KeyI.FinalThreshold = 5000;
		const auto* RI = K.GetProbabilityRuntime().GetFunnel().Find(KeyI);
		TestEqual(TEXT("失效零 PlayerDeclined"), RI ? RI->PlayerDeclines : static_cast<int64>(0), static_cast<int64>(0));
	}

	// 4. 真实条件跳过 ConditionSkipped：来源仍在位且未封锁，仅本次额度/条件不满足 -> 记入漏斗与 P02 ConditionSkipped（零自然分母、零放弃）
	{
		FHeroKillSkillDefinition CondSkill = HKLoadoutParity::MakeSkill(
			TEXT("SK_B7_COND"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 5000,
			HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		CondSkill.SourceCategory = EHeroKillSkillDefSource::MainSeal;
		CondSkill.LimitPerTurn = 1;
		FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(
			7004ULL, 7004ULL, {}, {}, { { CondSkill.SkillId, CondSkill } });
		Req.Seat0Hero.MainSealSlotCount = 1;
		Req.Seat0Hero.SupportSealSlotCount = 1;
		FHeroKillMainSealDefinition MainC;
		MainC.SealId = TEXT("MAIN_B7_COND");
		MainC.MaxLevel = 1;
		MainC.GrantedSkillIds = { CondSkill.SkillId };
		MainC.Levels.AddDefaulted_GetRef().Level = 1;
		Req.MainSealsById.Add(MainC.SealId, MainC);
		FHeroKillSupportSealDefinition ZeroLimitSeal = HKLoadoutParity::MakeIntSeal(
			TEXT("SUP_B7_ZERO_LIMIT"), TEXT("SK_B7_COND"),
			EHeroKillSealModifierKind::QuotaCostCondition, EHeroKillSealModifierOp::Add, TEXT("LimitPerTurn"), -1);
		Req.SupportSealsById.Add(ZeroLimitSeal.SealId, ZeroLimitSeal);
		Req.Seat0Seals.Add({ EHeroKillSealCategory::Main, 0, MainC.SealId, 1 });

		FHKBattleFlowKernel K; FString Err;
		FHKBattleFlowStartConfig Cfg = HKLoadoutParity::MakeConfig(Req, false);
		Cfg.bStartInPlayPhase = false;
		if (!TestTrue(TEXT("条件跳过例开局"), K.TryStart(Cfg, Err))) return false;
		const uint64 SkillDrawsBefore = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		TestTrue(TEXT("推进进入条件技能确认"), K.TryAdvancePhase(Err));
		if (!TestEqual(TEXT("停于条件技能确认窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm)) return false;

		// 挂起期间装入降额辅印，使来源仍在位未封锁但本次条件/额度不满足
		TestTrue(TEXT("挂起期装入降额辅印"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, 0, ZeroLimitSeal.SealId, 1 }, Err));
		TestTrue(TEXT("确认后进入条件跳过路径"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
		TestEqual(TEXT("条件跳过产 1 条 P02 ConditionSkipped"), CountFactWithTag(K, EHKAtomicMoment::P02, TEXT("ConditionSkipped")), 1);
		TestEqual(TEXT("条件跳过零技能流"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillDrawsBefore);
		FHeroKillFunnelKey KeyCond; KeyCond.SourceId = TEXT("SK_B7_COND"); KeyCond.Level = 1; KeyCond.JudgmentUnit = TEXT("PerCard"); KeyCond.FinalThreshold = 5000;
		const FHeroKillFunnelCounts* RCond = K.GetProbabilityRuntime().GetFunnel().Find(KeyCond);
		if (!TestNotNull(TEXT("条件跳过已写入漏斗"), RCond)) return false;
		TestEqual(TEXT("条件跳过 TotalEvents=1"), RCond->TotalEvents, static_cast<int64>(1));
		TestEqual(TEXT("条件跳过 ConditionMet=0"), RCond->ConditionMet, static_cast<int64>(0));
		TestEqual(TEXT("条件跳过 NaturalJudgments=0"), RCond->NaturalJudgments, static_cast<int64>(0));
		TestEqual(TEXT("条件跳过 PlayerDeclines=0"), RCond->PlayerDeclines, static_cast<int64>(0));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM6B7LifecycleTest, "HeroKill.M6.Batch7.S10S11AndQ01To05Lifecycle", HeroKillM6Batch7Tests::Flags)
bool FHeroKillM6B7LifecycleTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM6Batch7Tests;
	// 常规 Accept / Decline / 错号零 S11 / Q01～Q04 / AbortedTerminal / AbortedFault + Q05
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = 7010ULL; Cfg.BattleSeed = 7010ULL; Cfg.OpeningCardsPerSeat = 2; Cfg.MaxRounds = 5;
		Cfg.Seats.Add({ 0, EHeroKillBattleFaction::Ally, true, 4, 4 });
		Cfg.Seats.Add({ 1, EHeroKillBattleFaction::Enemy, false, 2, 2 });
		AddBasicDeck(Cfg, 10, TEXT("CARD_DEMO_STRIKE"));

		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("生命周期开局"), K.TryStart(Cfg, Err))) return false;
		const TArray<int32> S0Cards = K.GetZones().GetHandCards(0);
		FHKStrikeActionInput Hit;
		Hit.AttackerSeat = 0; Hit.BackingCardIds = { S0Cards[0] }; Hit.TargetSeats = { 1 }; Hit.EffectiveCardId = TEXT("CARD_DEMO_STRIKE");
		uint64 Root = 0ULL;
		TestTrue(TEXT("发起杀触发 S10/Q01/Q02"), K.TryBeginStrike(Hit, Root, Err));
		TestTrue(TEXT("Q01 >= 1"), K.CountAuditRecordsByMoment(EHKAtomicMoment::Q01) >= 1);
		TestTrue(TEXT("S10 >= 1"), K.CountAuditRecordsByMoment(EHKAtomicMoment::S10) >= 1);
		const int32 S11BeforeBad = K.CountAuditRecordsByMoment(EHKAtomicMoment::S11);
		FHKFlowDecisionSubmission Bad = HKLoadoutParity::Reply(K, false); Bad.RequestSeq += 50ULL;
		TestFalse(TEXT("错号拒"), K.SubmitDecision(Bad, Err));
		TestEqual(TEXT("错号零 S11"), K.CountAuditRecordsByMoment(EHKAtomicMoment::S11), S11BeforeBad);

		// 第 1 刀非终局结算：验证正常 Decline、子帧出栈 Q03 与根完成 Q04
		TestTrue(TEXT("放弃防御产生 Decline"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestTrue(TEXT("S11 Decline >= 1"), CountFactWithTag(K, EHKAtomicMoment::S11, TEXT("Decline")) >= 1);
		TestTrue(TEXT("Q02 子入栈 >= 1"), K.CountAuditRecordsByMoment(EHKAtomicMoment::Q02) >= 1);
		TestTrue(TEXT("Q03 子出栈 >= 1"), K.CountAuditRecordsByMoment(EHKAtomicMoment::Q03) >= 1);
		TestTrue(TEXT("Q04 根完成 >= 1"), K.CountAuditRecordsByMoment(EHKAtomicMoment::Q04) >= 1);

		// 第 2 刀致濒死并放弃求药 -> 终局中断
		FHKDamageInput Fatal;
		Fatal.SourceSeat = 0; Fatal.TargetSeat = 1; Fatal.BaseAmount = 1; Fatal.Category = EHKDamageCategory::IndependentSkill;
		uint64 FatalEv = 0ULL;
		TestTrue(TEXT("第 2 次伤害致濒死"), K.TryBeginDamage(Fatal, FatalEv, Err));
		TestTrue(TEXT("放弃求药致终局"), HKLoadoutParity::DeclineAll(K, Err));
		TestEqual(TEXT("终局为 AllyWin"), K.GetOutcome(), EHKBattleOutcome::AllyWin);
		TestEqual(TEXT("G07==1"), K.CountFactsByMoment(EHKAtomicMoment::G07), 1);
		TestEqual(TEXT("G08==1"), K.CountFactsByMoment(EHKAtomicMoment::G08), 1);

		// B7-R1-01 回归：同一 FHKBattleFlowKernel 实例连开第二局，审计记录零残留、编号重置且首条 S11 / Q04 绝不被误吞
		TestTrue(TEXT("第一局结束后确有审计记录"), K.GetAuditRecords().Num() > 0);
		FHKBattleFlowStartConfig Cfg2 = Cfg;
		Cfg2.BattleId = 7012ULL;
		Cfg2.BattleSeed = 7012ULL;
		if (!TestTrue(TEXT("同实例重开第二局"), K.TryStart(Cfg2, Err))) return false;
		TestEqual(TEXT("重开后 AuditRecords 零残留"), K.GetAuditRecords().Num(), 0);
		const int32 S2Card0 = K.GetZones().GetHandCards(0)[0];
		FHKStrikeActionInput Hit2;
		Hit2.AttackerSeat = 0; Hit2.BackingCardIds = { S2Card0 }; Hit2.TargetSeats = { 1 }; Hit2.EffectiveCardId = TEXT("CARD_DEMO_STRIKE");
		uint64 Root2 = 0ULL;
		TestTrue(TEXT("第二局首刀触发 S10/Q01/Q02"), K.TryBeginStrike(Hit2, Root2, Err));
		TestTrue(TEXT("第二局首刀放弃防御"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("第二局首条 S11 正常记录未被误吞"), K.CountAuditRecordsByMoment(EHKAtomicMoment::S11), 1);
		TestEqual(TEXT("第二局首条 Q04 正常记录未被误吞"), K.CountAuditRecordsByMoment(EHKAtomicMoment::Q04), 1);
		TestEqual(TEXT("第二局首条审计 FactId 已重置为 1"), K.GetAuditRecords()[0].FactId, 1ULL);
		bool bAllMatch2 = true;
		for (const FHKAtomicFactRecord& Rec : K.GetAuditRecords())
		{
			if (Rec.BattleId != 7012ULL) { bAllMatch2 = false; break; }
		}
		TestTrue(TEXT("第二局全部审计记录归属 BattleId=7012"), bAllMatch2);
	}

	// 故障冻结 S11(AbortedFault) + Q05（清栈前保存现场且停止推进）
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = 7011ULL; Cfg.BattleSeed = 7011ULL; Cfg.OpeningCardsPerSeat = 2;
		Cfg.Seats.Add({ 0, EHeroKillBattleFaction::Ally, true, 4, 4 });
		Cfg.Seats.Add({ 1, EHeroKillBattleFaction::Enemy, false, 4, 4 });
		AddBasicDeck(Cfg, 10, TEXT("CARD_DEMO_STRIKE"));
		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("故障例开局"), K.TryStart(Cfg, Err))) return false;
		const int32 Card0 = K.GetZones().GetHandCards(0)[0];
		FHKStrikeActionInput Hit;
		Hit.AttackerSeat = 0; Hit.BackingCardIds = { Card0 }; Hit.TargetSeats = { 1 }; Hit.EffectiveCardId = TEXT("CARD_DEMO_STRIKE");
		uint64 Root = 0ULL;
		TestTrue(TEXT("发起杀挂起等待闪"), K.TryBeginStrike(Hit, Root, Err));
		K.TestOnly_SetFailAfterDecisionCommit(true);
		TestFalse(TEXT("提交后注入故障封口"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("Outcome=Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("Q05 异常暂停恰 1 次"), K.CountAuditRecordsByMoment(EHKAtomicMoment::Q05), 1);
		TestTrue(TEXT("故障诊断保留现场"), K.GetDiagnostic().bValid && !K.GetDiagnostic().LastSource.IsEmpty());
		TestEqual(TEXT("故障后停止推进"), K.Advance(), EHKStepOutcome::Faulted);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM6B7Row0602Test, "HeroKill.M6.Batch7.Row0602EmptyHandAndDuelDuplicateRetry", HeroKillM6Batch7Tests::Flags)
bool FHeroKillM6B7Row0602Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillM6Batch7Tests;
	// 06.02 统一内核：两底牌恰好清空手牌（1 逻辑牌、2 实体、1 次空手 M07、无半笔插入）+ 决斗重复底牌保号零变重提
	FHKBattleFlowStartConfig Cfg;
	Cfg.BattleId = 7020ULL; Cfg.BattleSeed = 7020ULL; Cfg.OpeningCardsPerSeat = 2;
	Cfg.Seats.Add({ 0, EHeroKillBattleFaction::Ally, true, 4, 4 });
	Cfg.Seats.Add({ 1, EHeroKillBattleFaction::Enemy, false, 4, 4 });
	AddBasicDeck(Cfg, 10, TEXT("CARD_DEMO_STRIKE"));

	FHKSourceRegistrationSpec DualConvert;
	DualConvert.OwnerSeat = 0; DualConvert.SkillId = TEXT("SK_DUAL_STRIKE"); DualConvert.HandlerId = TEXT("EFF_CONVERT");
	DualConvert.Category = EHKSourceCategory::Innate; DualConvert.Channel = EHKSourceChannel::Active;
	DualConvert.bAllowVirtualConvert = true;
	DualConvert.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeActive };
	DualConvert.AllowedAuthRoles = { EHKCardRole::Strike };
	DualConvert.AllowedEffectiveCardIds = { TEXT("CARD_DEMO_STRIKE") };
	DualConvert.MinBackingCards = 2; DualConvert.MaxBackingCards = 2;
	DualConvert.AnchorKey = TEXT("B7DualConvert");
	Cfg.AuthSources.Add(DualConvert);

	FHKSourceRegistrationSpec DuelConvert = DualConvert;
	DuelConvert.OwnerSeat = 1; DuelConvert.SkillId = TEXT("SK_DUAL_DUEL_SLASH");
	DuelConvert.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeResponse };
	DuelConvert.AllowedEffectiveCardIds = { TEXT("CARD_STRIKE") };
	DuelConvert.AnchorKey = TEXT("B7DuelConvert");
	Cfg.AuthSources.Add(DuelConvert);

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("06.02 开局"), K.TryStart(Cfg, Err))) return false;
	const TArray<int32> H0 = K.GetZones().GetHandCards(0);
	const TArray<int32> H1 = K.GetZones().GetHandCards(1);
	TestEqual(TEXT("席 0 恰好 2 张手牌"), H0.Num(), 2);

	uint64 DualSrcId = 0ULL; uint32 DualSrcGen = 0U;
	uint64 DuelSrcId = 0ULL; uint32 DuelSrcGen = 0U;
	for (const FHKSourceInstance& Inst : K.GetRegistry().GetAllInstances())
	{
		if (Inst.Spec.SkillId == TEXT("SK_DUAL_STRIKE")) { DualSrcId = Inst.SourceInstanceId; DualSrcGen = Inst.SourceGeneration; }
		if (Inst.Spec.SkillId == TEXT("SK_DUAL_DUEL_SLASH")) { DuelSrcId = Inst.SourceInstanceId; DuelSrcGen = Inst.SourceGeneration; }
	}

	// 1. 两底牌转化杀恰好清空席 0 手牌
	FHKStrikeActionInput ConvertStrike;
	ConvertStrike.AttackerSeat = 0;
	ConvertStrike.BackingCardIds = { H0[0], H0[1] };
	ConvertStrike.TargetSeats = { 1 };
	ConvertStrike.EffectiveCardId = TEXT("CARD_DEMO_STRIKE");
	ConvertStrike.SourceKey = TEXT("SK_DUAL_STRIKE");
	ConvertStrike.SourceInstanceId = DualSrcId;
	ConvertStrike.SourceGeneration = DualSrcGen;
	uint64 StrikeRoot = 0ULL;
	TestTrue(TEXT("两底转杀成功"), K.TryBeginStrike(ConvertStrike, StrikeRoot, Err));
	TestEqual(TEXT("席 0 手牌已清空"), K.GetZones().GetHandCards(0).Num(), 0);
	TestEqual(TEXT("恰记 1 次逻辑牌 C03"), K.CountFactsByMoment(EHKAtomicMoment::C03), 1);
	TestEqual(TEXT("恰记 1 次转化 C07"), K.CountFactsByMoment(EHKAtomicMoment::C07), 1);
	TestEqual(TEXT("恰记 1 次空手 M07"), K.CountFactsByMoment(EHKAtomicMoment::M07), 1);
	TestEqual(TEXT("结算区恰存 2 张底牌无半笔插入"), K.GetZones().GetSettlementCardsByEvent(StrikeRoot).Num(), 2);
	TestTrue(TEXT("放弃防御结清"), HKLoadoutParity::DeclineAll(K, Err));
	TestTrue(TEXT("转化杀后守恒"), K.GetZones().VerifyConservation(Err));

	// 2. 决斗响应：重复底牌拒保号零变，再原号合法双底提交
	FHKTrickActionInput Duel;
	Duel.ActorSeat = 0; Duel.Kind = EHKTrickKind::Duel; Duel.EffectiveCardId = TEXT("CARD_DUEL");
	Duel.TargetSeats = { 1 }; Duel.bCanBeNullified = true; Duel.Amount = 1;
	uint64 DuelRoot = 0ULL;
	FHKBattleFlowStartConfig DuelCfg = Cfg;
	DuelCfg.BattleId = 7021ULL;
	DuelCfg.Deck.Entries[0].CardId = TEXT("CARD_DUEL");
	FHKBattleFlowKernel DK;
	if (!TestTrue(TEXT("06.02 决斗开局"), DK.TryStart(DuelCfg, Err))) return false;
	uint64 DkDuelSrcId = 0ULL; uint32 DkDuelSrcGen = 0U;
	for (const FHKSourceInstance& Inst : DK.GetRegistry().GetAllInstances())
	{
		if (Inst.Spec.SkillId == TEXT("SK_DUAL_DUEL_SLASH")) { DkDuelSrcId = Inst.SourceInstanceId; DkDuelSrcGen = Inst.SourceGeneration; }
	}
	const int32 DuelCard = DK.GetZones().GetHandCards(0)[0];
	const TArray<int32> DH1 = DK.GetZones().GetHandCards(1);
	Duel.BackingCardIds = { DuelCard };
	TestTrue(TEXT("发起决斗"), DK.TryBeginTrick(Duel, DuelRoot, Err));
	while (DK.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
	{
		TestTrue(TEXT("跳过无懈窗"), DK.SubmitDecision(HKLoadoutParity::Reply(DK, false), Err));
	}
	TestEqual(TEXT("停于决斗响应窗"), DK.GetOpenFlowRequestKind(), EHKFlowRequestKind::DuelResponseSlash);
	const uint64 ReqSeq = DK.GetOpenRequest().RequestSeq;
	const uint64 MoveBefore = DK.GetZones().GetLastMoveSeq();
	const uint64 SkillRngBefore = DK.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
	const int32 C05Before = DK.CountFactsByMoment(EHKAtomicMoment::C05);

	FHKFlowDecisionSubmission DupSub = HKLoadoutParity::Reply(DK, true);
	DupSub.bUseVirtualConvert = true;
	DupSub.ChosenActionKey = TEXT("SK_DUAL_DUEL_SLASH");
	DupSub.ChosenSourceInstanceId = DkDuelSrcId;
	DupSub.ChosenSourceGeneration = DkDuelSrcGen;
	DupSub.ChosenEntityCardIds = { DH1[0], DH1[0] };
	TestFalse(TEXT("决斗重复底牌必须拒绝"), DK.SubmitDecision(DupSub, Err));
	TestEqual(TEXT("拒绝保原 RequestSeq"), DK.GetOpenRequest().RequestSeq, ReqSeq);
	TestEqual(TEXT("拒绝零移牌"), DK.GetZones().GetLastMoveSeq(), MoveBefore);
	TestEqual(TEXT("拒绝零技能随机流"), DK.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillRngBefore);
	TestEqual(TEXT("拒绝零 C05 增量"), DK.CountFactsByMoment(EHKAtomicMoment::C05), C05Before);

	FHKFlowDecisionSubmission OkSub = DupSub;
	OkSub.ChosenEntityCardIds = { DH1[0], DH1[1] };
	TestTrue(TEXT("原号合法双底重提成功"), DK.SubmitDecision(OkSub, Err));
	TestTrue(TEXT("决斗双底后全牌守恒"), DK.GetZones().VerifyConservation(Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM6B7Row0528AndDedupTest, "HeroKill.M6.Batch7.Row0528RealWaitExtraAdvanceAndReplayDedup", HeroKillM6Batch7Tests::Flags)
bool FHeroKillM6B7Row0528AndDedupTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM6Batch7Tests;
	// 1. 业务链 05.28：真实两次等待期间额外 Advance() 零副作用，对照连续合法输入终态/三流/预算/费用一致
	auto RunBusiness = [this](bool bExtraAdvance) -> FString
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = 7030ULL; Cfg.BattleSeed = 7030ULL; Cfg.OpeningCardsPerSeat = 2;
		Cfg.Seats.Add({ 0, EHeroKillBattleFaction::Ally, true, 4, 4 });
		Cfg.Seats.Add({ 1, EHeroKillBattleFaction::Enemy, false, 4, 4 });
		AddBasicDeck(Cfg, 10, TEXT("CARD_DEMO_STRIKE"));

		FHKFlowListenerSpec PostHit;
		PostHit.Registration.OwnerSeat = 1; PostHit.Registration.SkillId = TEXT("SK_B7_WAIT2");
		PostHit.Registration.HandlerId = TEXT("EFF_WAIT"); PostHit.Registration.ListenMoment = EHKAtomicMoment::H09;
		PostHit.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		PostHit.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		PostHit.bAskConfirm = true; PostHit.Action = EHKFlowListenerAction::DrawCards; PostHit.IntParam = 1;
		Cfg.Listeners.Add(PostHit);

		FHKBattleFlowKernel K; FString Err;
		if (!TestTrue(TEXT("05.28 业务链开局"), K.TryStart(Cfg, Err))) return FString();
		const int32 C0 = K.GetZones().GetHandCards(0)[0];
		FHKStrikeActionInput Hit;
		Hit.AttackerSeat = 0; Hit.BackingCardIds = { C0 }; Hit.TargetSeats = { 1 }; Hit.EffectiveCardId = TEXT("CARD_DEMO_STRIKE");
		uint64 Root = 0ULL;
		if (!TestTrue(TEXT("发起杀"), K.TryBeginStrike(Hit, Root, Err))) return FString();
		int32 Waits = 0;
		while (K.HasOpenRequest())
		{
			++Waits;
			if (bExtraAdvance)
			{
				const uint64 MoveB = K.GetZones().GetLastMoveSeq();
				const int32 BudgetB = K.GetBudget().UsedCount;
				TestEqual(TEXT("等待期额外 Advance 返回 WaitingInput"), K.Advance(), EHKStepOutcome::WaitingInput);
				TestEqual(TEXT("额外 Advance 零移牌"), K.GetZones().GetLastMoveSeq(), MoveB);
				TestEqual(TEXT("额外 Advance 零预算增量"), K.GetBudget().UsedCount, BudgetB);
			}
			TestTrue(TEXT("提交真实应答"), K.SubmitDecision(HKLoadoutParity::Reply(K, Waits == 2), Err));
		}
		TestEqual(TEXT("业务链恰好命中两次真实等待"), Waits, 2);
		return FString::Printf(TEXT("HP=%d:%d|H=%d:%d|B=%d|RNG=%llu:%llu:%llu|M=%llu|Facts=%d"),
			K.FindPlayer(0)->CurrentHp, K.FindPlayer(1)->CurrentHp,
			K.GetZones().GetHandCards(0).Num(), K.GetZones().GetHandCards(1).Num(),
			K.GetBudget().UsedCount,
			K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle),
			K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill),
			K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI),
			K.GetZones().GetLastMoveSeq(),
			K.GetPublishedFacts().Num());
	};
	TestEqual(TEXT("05.28 业务链额外推进与连续提交完全一致"), RunBusiness(true), RunBusiness(false));

	// 2. HKBattleFlowWindows.cpp 共用防重：同事实重投跳过、同号异载荷拒绝
	FHKBattleFlowStartConfig Cfg;
	Cfg.BattleId = 7031ULL; Cfg.BattleSeed = 7031ULL; Cfg.OpeningCardsPerSeat = 2;
	Cfg.Seats.Add({ 0, EHeroKillBattleFaction::Ally, true, 4, 4 });
	Cfg.Seats.Add({ 1, EHeroKillBattleFaction::Enemy, false, 4, 4 });
	AddBasicDeck(Cfg, 10, TEXT("CARD_DEMO_STRIKE"));
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("防重测试开局"), K.TryStart(Cfg, Err))) return false;
	const int32 C0 = K.GetZones().GetHandCards(0)[0];
	FHKStrikeActionInput Hit;
	Hit.AttackerSeat = 0; Hit.BackingCardIds = { C0 }; Hit.TargetSeats = { 1 }; Hit.EffectiveCardId = TEXT("CARD_DEMO_STRIKE");
	uint64 Root = 0ULL;
	if (!TestTrue(TEXT("发起杀产出真实 M02 事实"), K.TryBeginStrike(Hit, Root, Err))) return false;
	const FHKAtomicFactRecord* Sample = K.GetPublishedFacts().FindByPredicate([Root](const FHKAtomicFactRecord& F)
	{
		return F.Moment == EHKAtomicMoment::M02 && F.RootEventId == Root;
	});
	if (!TestNotNull(TEXT("当前根必须存在已派发 M02 事实"), Sample)) return false;
	const FHKAtomicFactRecord SampleCopy = *Sample;
	const int32 FactsBefore = K.GetPublishedFacts().Num();
	const uint64 MoveBefore = K.GetZones().GetLastMoveSeq();
	const int32 BudgetBefore = K.GetBudget().UsedCount;
	const int32 StackBefore = K.TestOnly_GetFrameStackKinds().Num();
	const uint64 SkillRngBefore = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
	const uint64 OpenSeqBefore = K.GetOpenRequest().RequestSeq;

	TestTrue(TEXT("同事实重投幂等跳过"), K.TestOnly_ReplayFact(SampleCopy, Err));
	TestTrue(TEXT("日志记录 FactReplaySkipped"), K.GetExecutionLog().Contains(FString::Printf(TEXT("FactReplaySkipped:Fact=%llu"), SampleCopy.FactId)));
	TestEqual(TEXT("幂等重投零新增事实"), K.GetPublishedFacts().Num(), FactsBefore);
	TestEqual(TEXT("幂等重投零移牌"), K.GetZones().GetLastMoveSeq(), MoveBefore);
	TestEqual(TEXT("幂等重投零预算增量"), K.GetBudget().UsedCount, BudgetBefore);
	TestEqual(TEXT("幂等重投零帧栈增量"), K.TestOnly_GetFrameStackKinds().Num(), StackBefore);
	TestEqual(TEXT("幂等重投零技能流"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillRngBefore);
	TestEqual(TEXT("幂等重投保原请求号"), K.GetOpenRequest().RequestSeq, OpenSeqBefore);

	FHKAtomicFactRecord Mut = SampleCopy;
	Mut.Amount += 7;
	TestFalse(TEXT("同号异载荷拒绝"), K.TestOnly_ReplayFact(Mut, Err));
	TestEqual(TEXT("异载荷拒绝零新增事实"), K.GetPublishedFacts().Num(), FactsBefore);
	TestEqual(TEXT("异载荷拒绝零移牌"), K.GetZones().GetLastMoveSeq(), MoveBefore);
	TestEqual(TEXT("异载荷拒绝零预算增量"), K.GetBudget().UsedCount, BudgetBefore);
	TestEqual(TEXT("异载荷拒绝零帧栈增量"), K.TestOnly_GetFrameStackKinds().Num(), StackBefore);
	TestEqual(TEXT("异载荷拒绝零技能流"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillRngBefore);
	TestEqual(TEXT("异载荷拒绝保原请求号"), K.GetOpenRequest().RequestSeq, OpenSeqBefore);
	return true;
}

#endif
