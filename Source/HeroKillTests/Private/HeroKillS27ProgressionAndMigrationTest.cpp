// 版权与工程归属：HeroKill
// 职责：覆盖 Step 27 第 4 轮送审的单将双模式四入口一致性（含持久化写、跨作用域诊断与正式阈值实触发）及纯 V1→V2 迁移/只读保护/严格配表校验。
// 依赖：HeroKillCore、HeroKillData、HeroKillPureV1TestFixture.h、HeroKillS27TestFixture.h 与 HeroKillS21Fixture.h。
// 生命周期边界：所有测试均在 Saved/TempS27Tests 隔离目录运行，绝不触碰真实 %LOCALAPPDATA%\HeroKill。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "HeroKillPureV1TestFixture.h"
#include "HeroKillS27TestFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Seals/HeroKillSingleHeroLoadout.h"
#include "Storage/HeroKillLoadoutValidator.h"
#include "Storage/HeroKillProgressionService.h"
#include "Storage/HeroKillStorageService.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS27DualModeSingleHeroTest,
	"HeroKill.S27.Loadout.DualModeSingleHeroConsistency",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS27DualModeSingleHeroTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS27TestInternal;
	const FHeroKillGameDataSnapshot Snap = MakeS27Snapshot();

	// 1. 正式星级槽位解锁表 0/0, 0/1, 1/1, 1/2, 2/2 与正式辅印公式
	const int32 ExpectedMain[5] = { 0, 0, 1, 1, 2 };
	const int32 ExpectedSup[5] = { 0, 1, 1, 2, 2 };
	for (int32 Star = 1; Star <= 5; ++Star)
	{
		int32 M = -1, S = -1;
		TestTrue(TEXT("合法星级查询成功"), FHeroKillHeroDefinition::GetOfficialSealSlotsForStar(Star, M, S));
		TestEqual(TEXT("主槽数量匹配"), M, ExpectedMain[Star - 1]);
		TestEqual(TEXT("辅槽数量匹配"), S, ExpectedSup[Star - 1]);
	}
	int32 Bp = 0;
	FString Err;
	TestTrue(TEXT("1星1级"), FHeroKillSupportSealDefinition::ComputeOfficialProbabilityBp(1, 1, Bp, Err) && Bp == 500);
	TestTrue(TEXT("5星1级"), FHeroKillSupportSealDefinition::ComputeOfficialProbabilityBp(5, 1, Bp, Err) && Bp == 3000);
	TestTrue(TEXT("5星10级"), FHeroKillSupportSealDefinition::ComputeOfficialProbabilityBp(5, 10, Bp, Err) && Bp == 3900);
	TestTrue(TEXT("5星50级"), FHeroKillSupportSealDefinition::ComputeOfficialProbabilityBp(5, 50, Bp, Err) && Bp == 7900);
	TestFalse(TEXT("越界星级拒绝"), FHeroKillSupportSealDefinition::ComputeOfficialProbabilityBp(6, 1, Bp, Err));

	// 2. 四入口同夹具正反例（Core 预览 / AI / Data 校验 / Data 持久化写入 / Battle::TryStart）
	FScopedS27TempDir TempDir(TEXT("FourEntry"));
	FHeroKillStorageService Svc;
	if (!TestTrue(TEXT("初始化隔离库"), Svc.OpenOrInitialize(MakeS27Options(TempDir.DirPath)).bSuccess)) return false;
	const FHeroKillProgressionConfig Config = FHeroKillProgressionConfig::MakeDefaultConfig();
	FHeroKillProgressionService Prog(Svc, Config, &Snap);
	TestTrue(TEXT("准备五星十级英雄甲"), Prog.UpsertHeroRosterEntry({ TEXT("HERO_S27_A"), 5, 10, 0, true }).bSuccess);

	int64 OfficialSupInst = 0, ExMainInst = 0, DupInnateInst = 0, Greed1Inst = 0, Greed2Inst = 0;
	TestTrue(TEXT("发放正式五星独立辅印"), Prog.DebugGrantSeal(TEXT("SSEAL_OFFICIAL_ACT"), EHeroKillSealCategory::Support, 5, 10, OfficialSupInst).bSuccess);
	TestTrue(TEXT("发放一星辅印"), Prog.DebugGrantSeal(TEXT("SSEAL_GREED_1"), EHeroKillSealCategory::Support, 1, 1, Greed1Inst).bSuccess);
	TestTrue(TEXT("发放二星同种辅印"), Prog.DebugGrantSeal(TEXT("SSEAL_GREED_2"), EHeroKillSealCategory::Support, 2, 1, Greed2Inst).bSuccess);
	TestFalse(TEXT("拒绝发放原生专属主印"), Prog.DebugGrantSeal(TEXT("MSEAL_EX"), EHeroKillSealCategory::Main, 3, 1, ExMainInst).bSuccess);
	TestTrue(TEXT("发放重自带技能主印用于装配拦截"), Prog.DebugGrantSeal(TEXT("MSEAL_DUP_INNATE"), EHeroKillSealCategory::Main, 3, 1, DupInnateInst).bSuccess);

	const TArray<FHeroKillSealSlot> OfficialL10 = { { EHeroKillSealCategory::Support, 0, TEXT("SSEAL_OFFICIAL_ACT"), 10 } };
	FHeroKillSingleHeroLoadoutInput CoreIn;
	CoreIn.Mode = EHeroKillLoadoutMode::Official;
	CoreIn.Hero = Snap.HeroesById.Find(TEXT("HERO_S27_A"));
	CoreIn.HeroStar = 5;
	CoreIn.HeroLevel = 10;
	CoreIn.Slots = OfficialL10;
	CoreIn.CardsById = &Snap.CardsById;
	CoreIn.SkillsById = &Snap.SkillsById;
	CoreIn.MainSealsById = &Snap.MainSealsById;
	CoreIn.SupportSealsById = &Snap.SupportSealsById;
	const auto CoreL10 = FHeroKillSingleHeroLoadoutValidator::Validate(CoreIn);
	const auto AiL10 = FHeroKillProgressionService::ValidateAiVirtualLoadout(TEXT("HERO_S27_A"), 5, 10, OfficialL10, Snap);
	const auto DataL10 = FHeroKillLoadoutValidator::ValidateSingleHero(EHeroKillLoadoutMode::Official, TEXT("HERO_S27_A"), 5, 10, OfficialL10, Snap);
	const auto PersistL10 = Prog.EquipSealToHero(TEXT("HERO_S27_A"), EHeroKillSealCategory::Support, 0, OfficialSupInst, Snap, true);
	auto MakeS27KernelCfg = [](const FHeroKillGameDataSnapshot& InSnap, EHeroKillLoadoutMode Mode, int32 Star, int32 Lv, const TArray<FHeroKillSealSlot>& Slots)
	{
		FHeroKillGameDataSnapshot CopySnap = InSnap;
		if (FHeroKillSkillDefinition* Sk = CopySnap.SkillsById.Find(TEXT("SKILL_INNATE_A")))
		{
			Sk->ListenTiming = TEXT("OnPhaseStart");
		}
		return HKLoadoutParity::MakeConfig(MakeS27BattleRequest(CopySnap, Mode, Star, Lv, Slots), false);
	};
	FHKBattleFlowKernel OfficialBattle;
	const bool bStartedL10 = OfficialBattle.TryStart(MakeS27KernelCfg(Snap, EHeroKillLoadoutMode::Official, 5, 10, OfficialL10), Err);
	TestTrue(TEXT("正式 Core 预览通过 10 级独立辅印且激活"), CoreL10.bValid && CoreL10.ActiveSupportModifierCount == 1 && CoreL10.BindingDiagnostics.IsEmpty());
	TestTrue(TEXT("正式 AI 预检通过 10 级辅印"), AiL10.bValid);
	TestTrue(TEXT("正式 Data 预检通过 10 级辅印"), DataL10.bValid);
	TestTrue(TEXT("正式 Data 持久化装配成功"), PersistL10.bSuccess);
	TestTrue(TEXT("正式 Battle::TryStart 同步通过 10 级辅印"), bStartedL10);

	// 3. 正式模式无主印时，独立辅印实际触发并应用正式万分比阈值（1000 + 3900 = 4900）
	if (bStartedL10)
	{
		TestTrue(TEXT("无主印正式局对局绑定诊断为空"), OfficialBattle.GetSeatLoadoutDiagnostics(0).IsEmpty());
		const int32 HandBefore = OfficialBattle.GetZones().GetHandCards(0).Num();
		if (TestTrue(TEXT("推进至技能确认窗口"), HKLoadoutParity::AdvanceToSkillAsk(OfficialBattle, Err)))
		{
			OfficialBattle.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
			TestTrue(TEXT("确认发动自带技能"), OfficialBattle.SubmitDecision(HKLoadoutParity::Reply(OfficialBattle, true), Err));
			if (TestTrue(TEXT("产生执行日志"), !OfficialBattle.GetProbabilityRuntime().GetRecords().IsEmpty()))
			{
				const FHKProbJudgmentRecord& Rec = OfficialBattle.GetProbabilityRuntime().GetRecords().Last();
				TestEqual(TEXT("正式模式实际阈值应用公式 1000+3900=4900"), Rec.FinalThreshold, 4900);
				TestTrue(TEXT("锁定修正日志包含 MOD_OFF_ACT_PROB"), FString::Join(Rec.LockedModifierLog, TEXT(" ")).Contains(TEXT("MOD_OFF_ACT_PROB")));
			}
			TestTrue(TEXT("推进至出牌阶段"), HKLoadoutParity::AdvanceToPlay(OfficialBattle, Err));
			TestEqual(TEXT("独立辅印辅助触发后额外摸 1 牌"), OfficialBattle.GetZones().GetHandCards(0).Num(), HandBefore + 2);
		}
	}

	// 4. 负例四入口一致拒绝（原生专属、重自带技能、跨星同种叠装、超等级辅印）
	const TArray<FHeroKillSealSlot> ExSlots = { { EHeroKillSealCategory::Main, 0, TEXT("MSEAL_EX"), 1 } };
	FHKBattleFlowKernel BadBattle;
	const auto ExReport = FHeroKillLoadoutValidator::ValidateSingleHero(EHeroKillLoadoutMode::Official, TEXT("HERO_S27_A"), 5, 10, ExSlots, Snap);
	TestFalse(TEXT("正式 Data 拒绝原生专属"), ExReport.bValid);
	TestFalse(TEXT("正式 TryStart 拒绝原生专属"), BadBattle.TryStart(MakeS27KernelCfg(Snap, EHeroKillLoadoutMode::Official, 5, 10, ExSlots), Err));
	TestEqual(TEXT("专属错误码"), ExReport.SlotIssues[0].IssueCode, FString(TEXT("InnateExclusiveForbidden")));

	const TArray<FHeroKillSealSlot> DupInnate = { { EHeroKillSealCategory::Main, 0, TEXT("MSEAL_DUP_INNATE"), 1 } };
	TestEqual(TEXT("拒绝重自带技能主印"),
		FHeroKillLoadoutValidator::ValidateSingleHero(EHeroKillLoadoutMode::Official, TEXT("HERO_S27_A"), 5, 10, DupInnate, Snap).SlotIssues[0].IssueCode,
		FString(TEXT("DuplicateInnateSkill")));
	TestFalse(TEXT("持久化写入拒绝重自带技能主印"), Prog.EquipSealToHero(TEXT("HERO_S27_A"), EHeroKillSealCategory::Main, 0, DupInnateInst, Snap, true).bSuccess);
	TestFalse(TEXT("TryStart 拒绝重自带技能主印"), BadBattle.TryStart(MakeS27KernelCfg(Snap, EHeroKillLoadoutMode::Official, 5, 10, DupInnate), Err));

	TestTrue(TEXT("清空原辅槽0后装入1星杀之贪"), Prog.DetachSealFromHero(TEXT("HERO_S27_A"), EHeroKillSealCategory::Support, 0, true).bSuccess);
	TestTrue(TEXT("持久化装入1星杀之贪"), Prog.EquipSealToHero(TEXT("HERO_S27_A"), EHeroKillSealCategory::Support, 0, Greed1Inst, Snap, true).bSuccess);
	TestFalse(TEXT("持久化拒绝跨星同种叠装"), Prog.EquipSealToHero(TEXT("HERO_S27_A"), EHeroKillSealCategory::Support, 1, Greed2Inst, Snap, true).bSuccess);
	const TArray<FHeroKillSealSlot> CrossStarDup = {
		{ EHeroKillSealCategory::Support, 0, TEXT("SSEAL_GREED_1"), 1 },
		{ EHeroKillSealCategory::Support, 1, TEXT("SSEAL_GREED_2"), 1 }
	};
	TestEqual(TEXT("拒绝跨星同种叠装"),
		FHeroKillLoadoutValidator::ValidateSingleHero(EHeroKillLoadoutMode::Official, TEXT("HERO_S27_A"), 5, 10, CrossStarDup, Snap).SlotIssues[0].IssueCode,
		FString(TEXT("DuplicateSupportSealKind")));
	TestFalse(TEXT("TryStart 拒绝跨星同种叠装"), BadBattle.TryStart(MakeS27KernelCfg(Snap, EHeroKillLoadoutMode::Official, 5, 10, CrossStarDup), Err));

	const TArray<FHeroKillSealSlot> OverLv = { { EHeroKillSealCategory::Support, 0, TEXT("SSEAL_GREED_1"), 12 } };
	TestEqual(TEXT("拒绝超英雄等级辅印"),
		FHeroKillLoadoutValidator::ValidateSingleHero(EHeroKillLoadoutMode::Official, TEXT("HERO_S27_A"), 4, 10, OverLv, Snap).SlotIssues[0].IssueCode,
		FString(TEXT("SupportLevelExceedsHero")));

	// 5. S27-R1-01 第 3 轮独立反例：Global / Target 缺少实际来源时严禁误报激活
	{
		FHeroKillGameDataSnapshot ScopeSnap = Snap;
		FHeroKillSupportSealDefinition GlobalSup = *ScopeSnap.SupportSealsById.Find(TEXT("SSEAL_ORPHAN"));
		GlobalSup.SealId = TEXT("SSEAL_GLOBAL_NO_SRC");
		GlobalSup.Modifiers[0].Scope = EHeroKillSealBindingScope::Global;
		GlobalSup.Modifiers[0].Kind = EHeroKillSealModifierKind::Probability;
		GlobalSup.Modifiers[0].TargetSkillId = TEXT("SKILL_MAIN_B");
		ScopeSnap.SupportSealsById.Add(GlobalSup.SealId, GlobalSup);
		const TArray<FHeroKillSealSlot> GlobalSlots = { { EHeroKillSealCategory::Support, 0, TEXT("SSEAL_GLOBAL_NO_SRC"), 1 } };
		const auto GlobalPreview = FHeroKillLoadoutValidator::ValidateSingleHero(EHeroKillLoadoutMode::Official, TEXT("HERO_S27_A"), 2, 1, GlobalSlots, ScopeSnap);
		FHKBattleFlowKernel GlobalBattle;
		if (!TestTrue(TEXT("无来源 Global 辅印演示开局成功"), GlobalBattle.TryStart(MakeS27KernelCfg(ScopeSnap, EHeroKillLoadoutMode::Official, 2, 1, GlobalSlots), Err))) return false;
		TestEqual(TEXT("Global 无实际来源时预览必须报告 1 条诊断"), GlobalPreview.BindingDiagnostics.Num(), 1);
		TestEqual(TEXT("Global 无实际来源时对局同样报告 1 条诊断"), GlobalBattle.GetSeatLoadoutDiagnostics(0).Num(), 1);
		if (GlobalPreview.BindingDiagnostics.Num() == 1)
		{
			TestEqual(TEXT("Global 预览给出上下文依赖诊断"), GlobalPreview.BindingDiagnostics[0].Reason, FString(TEXT("Inactive: GlobalSourceContextRequired")));
		}

		// 若单将自身装备了提供 SKILL_MAIN_B 的主印，Global 在预览与对局均激活
		const TArray<FHeroKillSealSlot> GlobalWithMain = {
			{ EHeroKillSealCategory::Main, 0, TEXT("MSEAL_B"), 1 },
			{ EHeroKillSealCategory::Support, 0, TEXT("SSEAL_GLOBAL_NO_SRC"), 1 }
		};
		const auto GlobalOkPreview = FHeroKillLoadoutValidator::ValidateSingleHero(EHeroKillLoadoutMode::Official, TEXT("HERO_S27_A"), 3, 1, GlobalWithMain, ScopeSnap);
		FHKBattleFlowKernel GlobalOkBattle;
		TestTrue(TEXT("Global 有本将主印来源时预览零诊断"), GlobalOkPreview.bValid && GlobalOkPreview.BindingDiagnostics.IsEmpty());
		TestTrue(TEXT("Global 有本将主印来源时对局零诊断"),
			GlobalOkBattle.TryStart(MakeS27KernelCfg(ScopeSnap, EHeroKillLoadoutMode::Official, 3, 1, GlobalWithMain), Err)
			&& GlobalOkBattle.GetSeatLoadoutDiagnostics(0).IsEmpty());

		// Target 作用域在单将预览无目标上下文时给出 TargetContextRequired；目标定义不存在时给出 TargetSkillMissing
		const TArray<FHeroKillSealSlot> TargetSlots = { { EHeroKillSealCategory::Support, 0, TEXT("SSEAL_GREED_1"), 1 } };
		const auto TargetPreview = FHeroKillLoadoutValidator::ValidateSingleHero(EHeroKillLoadoutMode::Official, TEXT("HERO_S27_A"), 2, 1, TargetSlots, ScopeSnap);
		TestEqual(TEXT("Target 无目标上下文时预览必须输出 1 条诊断"), TargetPreview.BindingDiagnostics.Num(), 1);
		if (TargetPreview.BindingDiagnostics.Num() == 1)
		{
			TestEqual(TEXT("Target 预览报告 TargetContextRequired"), TargetPreview.BindingDiagnostics[0].Reason, FString(TEXT("Inactive: TargetContextRequired")));
		}
		FHeroKillSupportSealDefinition MissingGlobal = GlobalSup;
		MissingGlobal.SealId = TEXT("SSEAL_GLOBAL_MISSING");
		MissingGlobal.Modifiers[0].TargetSkillId = TEXT("SKILL_DOES_NOT_EXIST");
		ScopeSnap.SupportSealsById.Add(MissingGlobal.SealId, MissingGlobal);
		const auto MissingPreview = FHeroKillLoadoutValidator::ValidateSingleHero(EHeroKillLoadoutMode::Official, TEXT("HERO_S27_A"), 2, 1,
			{ { EHeroKillSealCategory::Support, 0, TEXT("SSEAL_GLOBAL_MISSING"), 1 } }, ScopeSnap);
		TestTrue(TEXT("静态定义不存在时报告 TargetSkillMissing"),
			MissingPreview.BindingDiagnostics.Num() == 1 && MissingPreview.BindingDiagnostics[0].Reason == TEXT("Inactive: TargetSkillMissing"));
	}

	// 6. 演示同印双槽、孤儿诊断与 UnsupportedNumericParam 一致性回归
	const TArray<FHeroKillSealSlot> DemoDup = {
		{ EHeroKillSealCategory::Support, 0, TEXT("SSEAL_ORPHAN"), 1 },
		{ EHeroKillSealCategory::Support, 1, TEXT("SSEAL_ORPHAN"), 1 }
	};
	const auto DemoReport = FHeroKillLoadoutValidator::ValidateSingleHero(EHeroKillLoadoutMode::Demo, TEXT("HERO_S27_A"), 1, 1, DemoDup, Snap);
	TestTrue(TEXT("演示模式保留同印双槽"), DemoReport.bValid);
	TestEqual(TEXT("演示模式输出孤儿辅印诊断"), DemoReport.BindingDiagnostics.Num(), 2);
	TestEqual(TEXT("孤儿诊断理由一致"), DemoReport.BindingDiagnostics[0].Reason, FString(TEXT("Inactive: TargetSkillMissing")));

	FHeroKillGameDataSnapshot UnsupSnap = Snap;
	FHeroKillSupportSealDefinition UnsupSeal = *UnsupSnap.SupportSealsById.Find(TEXT("SSEAL_ORPHAN"));
	UnsupSeal.SealId = TEXT("SSEAL_UNSUP_NUM");
	UnsupSeal.Modifiers[0].Scope = EHeroKillSealBindingScope::Owner;
	UnsupSeal.Modifiers[0].TargetSkillId = TEXT("SKILL_INNATE_A");
	UnsupSeal.Modifiers[0].Kind = EHeroKillSealModifierKind::NumericParam;
	UnsupSeal.Modifiers[0].Parameter = TEXT("ReviewNotConsumed");
	UnsupSnap.SupportSealsById.Add(UnsupSeal.SealId, UnsupSeal);
	const TArray<FHeroKillSealSlot> UnsupSlots = { { EHeroKillSealCategory::Support, 0, TEXT("SSEAL_UNSUP_NUM"), 1 } };
	const auto PreviewUnsup = FHeroKillLoadoutValidator::ValidateSingleHero(EHeroKillLoadoutMode::Demo, TEXT("HERO_S27_A"), 1, 1, UnsupSlots, UnsupSnap);
	FHKBattleFlowKernel UnsupBattle;
	if (!TestTrue(TEXT("含未消费数值参数演示局开局成功"), UnsupBattle.TryStart(MakeS27KernelCfg(UnsupSnap, EHeroKillLoadoutMode::Demo, 1, 1, UnsupSlots), Err))) return false;
	const auto BattleUnsupDiags = UnsupBattle.GetSeatLoadoutDiagnostics(0);
	TestEqual(TEXT("单将预览报告 1 条 UnsupportedNumericParam"), PreviewUnsup.BindingDiagnostics.Num(), 1);
	TestEqual(TEXT("对局绑定诊断数量一致"), BattleUnsupDiags.Num(), 1);
	if (PreviewUnsup.BindingDiagnostics.Num() == 1 && BattleUnsupDiags.Num() == 1)
	{
		TestEqual(TEXT("预览与对局理由一致"), PreviewUnsup.BindingDiagnostics[0].Reason, FString(TEXT("Inactive: UnsupportedNumericParam")));
		TestEqual(TEXT("逐字匹配"), PreviewUnsup.BindingDiagnostics[0].Reason, BattleUnsupDiags[0].Reason);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS27PureV1MigrationTest,
	"HeroKill.S27.Migration.PureV1ToV2AndV3Guard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS27PureV1MigrationTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS27TestInternal;
	const FHeroKillGameDataSnapshot Snap = MakeS27Snapshot();
	FScopedS27TempDir TempDir(TEXT("PureV1ToV2"));
	const FString DbPath = FPaths::Combine(TempDir.DirPath, TEXT("player.db"));
	if (!TestTrue(TEXT("构建独立纯 V1 十表双方案+自定义牌组库"),
		HeroKillPureV1TestFixture::CreatePureV1Database(DbPath, 1, TEXT("Theme"), TEXT("OldV1"), true))) return false;

	// 1. 严校验源库双元数据、精确十表且无任何 V2 表或扩展列
	{
		FSQLiteDatabase VerifyV1;
		FString StructErr;
		if (!TestTrue(TEXT("只读打开纯 V1 源库"), VerifyV1.Open(*DbPath, ESQLiteDatabaseOpenMode::ReadOnly))) return false;
		TestTrue(TEXT("源库确为纯 V1 十表 v1（双元数据=1且无 V2 表/列）"),
			HeroKillPureV1TestFixture::VerifyPureV1Structure(VerifyV1, 1, StructErr));
		if (!StructErr.IsEmpty()) AddError(StructErr);
		VerifyV1.Close();
	}

	// 2. 升级至 V2 并回读全部历史数据（含 LoadoutSeals 与 CustomDecks/CustomDeckCards）
	FHeroKillStorageService Svc;
	if (!TestTrue(TEXT("纯 V1 升级至 V2 成功"), Svc.OpenOrInitialize(MakeS27Options(TempDir.DirPath)).bSuccess)) return false;
	FHeroKillStorageSnapshotInfo Info;
	TestTrue(TEXT("获取升级后快照"), Svc.GetSnapshotInfo(Info).bSuccess);
	TestEqual(TEXT("升级后版本号为 SupportedSchemaVersion(2)"), Info.SchemaVersion, FHeroKillStorageService::SupportedSchemaVersion);
	TestEqual(TEXT("保留 V1 旧表并建齐 V2 新表共 16 张"), Info.ExistingTables.Num(), 16);
	TestEqual(TEXT("继承双方案"), Info.LoadoutCount, static_cast<int64>(2));
	TestEqual(TEXT("继承旧自定义牌组"), Info.CustomDeckCount, static_cast<int64>(1));
	TestEqual(TEXT("继承旧战绩"), Info.BattleRecordCount, static_cast<int64>(1));
	FString Theme;
	TestTrue(TEXT("继承旧设置"), Svc.LoadSetting(TEXT("Theme"), Theme).bSuccess && Theme == TEXT("OldV1"));
	int64 NextBattleId = 0;
	TestTrue(TEXT("NextBattleId=42"), Svc.QueryNextBattleId(NextBattleId).bSuccess && NextBattleId == 42);
	FHeroKillSavedLoadout OldLoadout;
	FHeroKillLoadoutValidationReport IgnoredVal;
	TestTrue(TEXT("回读遗留配装1及槽位"), Svc.LoadLoadout(1, nullptr, OldLoadout, IgnoredVal).bSuccess
		&& OldLoadout.Name == TEXT("V1方案一") && OldLoadout.Slots.Num() == 1 && OldLoadout.Slots[0].SealId == TEXT("MSEAL_DEMO_AEGIS"));
	{
		FSQLiteDatabase VerifyDeck;
		TestTrue(TEXT("只读回读遗留自定义牌组与明细"), VerifyDeck.Open(*DbPath, ESQLiteDatabaseOpenMode::ReadOnly));
		FString DeckName, DeckCardId;
		VerifyDeck.Execute(TEXT("SELECT DeckName FROM CustomDecks WHERE DeckId='DECK_V1_OLD';"),
			[&DeckName](const FSQLitePreparedStatement& R) { R.GetColumnValueByIndex(0, DeckName); return ESQLitePreparedStatementExecuteRowResult::Stop; });
		VerifyDeck.Execute(TEXT("SELECT CardId FROM CustomDeckCards WHERE DeckId='DECK_V1_OLD' AND EntryOrder=0;"),
			[&DeckCardId](const FSQLitePreparedStatement& R) { R.GetColumnValueByIndex(0, DeckCardId); return ESQLitePreparedStatementExecuteRowResult::Stop; });
		VerifyDeck.Close();
		TestEqual(TEXT("旧自定义牌组名称完整保留"), DeckName, FString(TEXT("V1旧牌组")));
		TestEqual(TEXT("旧自定义牌组卡牌明细完整保留"), DeckCardId, FString(TEXT("CARD_DEMO_STRIKE")));
	}

	const FHeroKillProgressionConfig Config = FHeroKillProgressionConfig::MakeDefaultConfig();
	FHeroKillProgressionService Prog(Svc, Config, &Snap);
	FHeroKillWalletState Wallet;
	TestTrue(TEXT("读取迁移后钱包"), Prog.GetWallet(Wallet).bSuccess && Wallet.bStarterGrantApplied);
	const int64 FirstGold = Wallet.Gold;
	TArray<FHeroKillSealInstanceRecord> Seals;
	TestTrue(TEXT("迁移绝不臆造发印"), Prog.ListSealInventory(Seals).bSuccess && Seals.Num() == 0);

	// 3. S27-R1-06 第 3 轮独立反例：公开 SaveSetting 不得解除 LegacyV1ReadOnly，且拒覆盖/新增/删除
	TestFalse(TEXT("迁移后拒绝 DeleteLoadout(1)"), Svc.DeleteLoadout(1).bSuccess);
	const auto SpoofUpper = Svc.SaveSetting(TEXT("LegacyV1ReadOnly"), TEXT("0"));
	const auto SpoofLower = Svc.SaveSetting(TEXT("legacyv1readonly"), TEXT("0"));
	TestEqual(TEXT("公开设置拒绝修改 LegacyV1ReadOnly"), SpoofUpper.ErrorCode, EHeroKillStorageErrorCode::InvalidInput);
	TestEqual(TEXT("公开设置大小写不敏感拦截"), SpoofLower.ErrorCode, EHeroKillStorageErrorCode::InvalidInput);
	TestFalse(TEXT("尝试篡改后 DeleteLoadout(1) 仍被拒绝"), Svc.DeleteLoadout(1).bSuccess);
	FHeroKillSavedLoadout OverwriteLoadout = OldLoadout;
	OverwriteLoadout.Name = TEXT("试图覆写");
	TestFalse(TEXT("拒绝覆写遗留配装1"), Svc.SaveLoadout(OverwriteLoadout).bSuccess);
	OverwriteLoadout.LoadoutId = 3;
	TestFalse(TEXT("拒绝向遗留只读库写入新配装3"), Svc.SaveLoadout(OverwriteLoadout).bSuccess);
	FHeroKillStorageSnapshotInfo AfterRoInfo;
	Svc.GetSnapshotInfo(AfterRoInfo);
	TestEqual(TEXT("遗留方案数仍为 2"), AfterRoInfo.LoadoutCount, static_cast<int64>(2));
	const FString LatestBak = Svc.GetPaths().LatestBackupPath;
	Svc.Close();

	// 4. 重启不重发福利；仅剩纯 V1 迁移前快照恢复并升 V2
	FHeroKillStorageService Restarted;
	if (!TestTrue(TEXT("V2 重启打开"), Restarted.OpenOrInitialize(MakeS27Options(TempDir.DirPath)).bSuccess)) return false;
	FHeroKillProgressionService Prog2(Restarted, Config, &Snap);
	FHeroKillWalletState Wallet2;
	TestTrue(TEXT("重启不重复发金币"), Prog2.GetWallet(Wallet2).bSuccess && Wallet2.Gold == FirstGold);
	Restarted.Close();

	IFileManager::Get().Delete(*LatestBak, false, true);
	TestTrue(TEXT("截断活动主库"), FFileHelper::SaveStringToFile(TEXT("TRUNCATED_FOR_V1_SNAP"), *DbPath));
	FHeroKillStorageService RecoveredSvc;
	const FHeroKillStorageResult RecRes = RecoveredSvc.OpenOrInitialize(MakeS27Options(TempDir.DirPath));
	TestTrue(TEXT("仅剩纯 V1 迁移前快照恢复并升 V2"), RecRes.bSuccess && RecRes.bRecoveredFromBackup);
	FString RecTheme;
	TestTrue(TEXT("恢复后回读 OldV1"), RecoveredSvc.LoadSetting(TEXT("Theme"), RecTheme).bSuccess && RecTheme == TEXT("OldV1"));
	RecoveredSvc.Close();

	// 5. 纯 V1 迁移失败（触发器阻断 V2 版本写入）后逐项核验原库双元数据、纯十表与全部历史内容
	{
		FScopedS27TempDir FailMigDir(TEXT("PureV1MigFail"));
		const FString FailDb = FPaths::Combine(FailMigDir.DirPath, TEXT("player.db"));
		if (!TestTrue(TEXT("构建纯 V1 失败夹具"),
			HeroKillPureV1TestFixture::CreatePureV1Database(FailDb, 1, TEXT("Theme"), TEXT("OldV1"), true))) return false;
		FSQLiteDatabase TriggerDb;
		if (!TestTrue(TEXT("注入阻断 V2 触发器"), TriggerDb.Open(*FailDb, ESQLiteDatabaseOpenMode::ReadWrite))) return false;
		TestTrue(TEXT("创建触发器"), TriggerDb.Execute(
			TEXT("CREATE TRIGGER block_v2 BEFORE INSERT ON SchemaVersions WHEN NEW.Version = 2 BEGIN SELECT RAISE(ABORT, 'block v2'); END;")));
		TriggerDb.Close();
		FHeroKillStorageService FailSvc;
		TestFalse(TEXT("迁移被阻断返回失败"), FailSvc.OpenOrInitialize(MakeS27Options(FailMigDir.DirPath)).bSuccess);
		FSQLiteDatabase VerifyOld;
		FString FailStructErr;
		TestTrue(TEXT("失败后只读打开原 V1 库"), VerifyOld.Open(*FailDb, ESQLiteDatabaseOpenMode::ReadOnly));
		TestTrue(TEXT("失败后原库仍严格保持纯 V1 十表 v1（双元数据=1且无 V2 表/列）"),
			HeroKillPureV1TestFixture::VerifyPureV1Structure(VerifyOld, 1, FailStructErr));
		if (!FailStructErr.IsEmpty()) AddError(FailStructErr);
		int64 LoadoutCnt = 0, DeckCnt = 0, BattleCnt = 0;
		FString OldTheme;
		VerifyOld.Execute(TEXT("SELECT SettingValue FROM GameSettings WHERE SettingKey='Theme';"), [&OldTheme](const FSQLitePreparedStatement& R) { R.GetColumnValueByIndex(0, OldTheme); return ESQLitePreparedStatementExecuteRowResult::Stop; });
		VerifyOld.Execute(TEXT("SELECT COUNT(*) FROM HeroLoadouts;"), [&LoadoutCnt](const FSQLitePreparedStatement& R) { R.GetColumnValueByIndex(0, LoadoutCnt); return ESQLitePreparedStatementExecuteRowResult::Stop; });
		VerifyOld.Execute(TEXT("SELECT COUNT(*) FROM CustomDecks;"), [&DeckCnt](const FSQLitePreparedStatement& R) { R.GetColumnValueByIndex(0, DeckCnt); return ESQLitePreparedStatementExecuteRowResult::Stop; });
		VerifyOld.Execute(TEXT("SELECT COUNT(*) FROM BattleRecords WHERE BattleId=41;"), [&BattleCnt](const FSQLitePreparedStatement& R) { R.GetColumnValueByIndex(0, BattleCnt); return ESQLitePreparedStatementExecuteRowResult::Stop; });
		VerifyOld.Close();
		TestEqual(TEXT("失败后原设置保留"), OldTheme, FString(TEXT("OldV1")));
		TestEqual(TEXT("失败后原双方案保留"), LoadoutCnt, static_cast<int64>(2));
		TestEqual(TEXT("失败后原自定义牌组保留"), DeckCnt, static_cast<int64>(1));
		TestEqual(TEXT("失败后原战绩保留"), BattleCnt, static_cast<int64>(1));
	}

	// 6. 启动与在途均拒 V3 且主库与备份原始字节不变（含养成写入口）
	{
		FScopedS27TempDir V3Dir(TEXT("V3BytesGuard"));
		FHeroKillStorageService ActiveSvc;
		if (!TestTrue(TEXT("初始化 V2 库"), ActiveSvc.OpenOrInitialize(MakeS27Options(V3Dir.DirPath)).bSuccess)) return false;
		const FString V3Db = ActiveSvc.GetPaths().DatabasePath;
		const FString V3Bak = ActiveSvc.GetPaths().LatestBackupPath;
		const int32 HigherVer = FHeroKillStorageService::SupportedSchemaVersion + 1;
		{
			FSQLiteDatabase Bump;
			if (!TestTrue(TEXT("在途升级至 V3"), Bump.Open(*V3Db, ESQLiteDatabaseOpenMode::ReadWrite))) return false;
			TestTrue(TEXT("插入 V3 记录"), Bump.Execute(*FString::Printf(TEXT("INSERT INTO SchemaVersions VALUES (%d, '2026-12-20T00:00:00Z', 'V3');"), HigherVer)));
			TestTrue(TEXT("设置 user_version=3"), Bump.SetUserVersion(HigherVer));
			Bump.Close();
		}
		TArray<uint8> DbBefore, BakBefore, DbAfter, BakAfter;
		FFileHelper::LoadFileToArray(DbBefore, *V3Db);
		FFileHelper::LoadFileToArray(BakBefore, *V3Bak);
		FHeroKillProgressionService V3Prog(ActiveSvc, Config, &Snap);
		int64 DummyId = 0;
		TestEqual(TEXT("在途 V3 拒写 UpgradeHeroLevel"), V3Prog.UpgradeHeroLevel(TEXT("HERO_S27_A")).ErrorCode, EHeroKillStorageErrorCode::IncompatibleHigherVersion);
		TestEqual(TEXT("在途 V3 拒写 PurchaseSealFromShop"), V3Prog.PurchaseSealFromShop(TEXT("MSEAL_B"), DummyId).ErrorCode, EHeroKillStorageErrorCode::IncompatibleHigherVersion);
		FHeroKillStorageService StartV3;
		TestEqual(TEXT("启动 V3 拒绝打开"), StartV3.OpenOrInitialize(MakeS27Options(V3Dir.DirPath)).ErrorCode, EHeroKillStorageErrorCode::IncompatibleHigherVersion);
		FFileHelper::LoadFileToArray(DbAfter, *V3Db);
		FFileHelper::LoadFileToArray(BakAfter, *V3Bak);
		TestEqual(TEXT("V3 主库原始字节未变"), DbAfter, DbBefore);
		TestEqual(TEXT("V3 备份原始字节未变"), BakAfter, BakBefore);
	}

	// 6.5 S27-R1-06：V2 必需表（BattleParticipants）缺失且无可用备份时必须拒收（从独立探针转正）
	{
		FScopedS27TempDir MissingTblDir(TEXT("V2MissingTable"));
		FHeroKillStorageService InitV2;
		if (!TestTrue(TEXT("创建 V2 缺表测试库"), InitV2.OpenOrInitialize(MakeS27Options(MissingTblDir.DirPath)).bSuccess)) return false;
		const FString MissingDbPath = InitV2.GetPaths().DatabasePath;
		const FString MissingBakPath = InitV2.GetPaths().LatestBackupPath;
		InitV2.Close();

		IFileManager::Get().Delete(*MissingBakPath, false, true);
		{
			FSQLiteDatabase Tamper;
			if (!TestTrue(TEXT("打开 V2 库移除必需表"), Tamper.Open(*MissingDbPath, ESQLiteDatabaseOpenMode::ReadWrite))) return false;
			TestTrue(TEXT("删除 BattleParticipants 表"), Tamper.Execute(TEXT("DROP TABLE BattleParticipants;")));
			Tamper.Close();
		}
		FHeroKillStorageService ReopenMissing;
		const FHeroKillStorageResult MissingRes = ReopenMissing.OpenOrInitialize(MakeS27Options(MissingTblDir.DirPath));
		TestFalse(TEXT("V2 缺少必需表且无备份时必须拒收"), MissingRes.bSuccess);
		TestEqual(TEXT("V2 缺表无备份返回 DatabaseCorruptNoBackup"), MissingRes.ErrorCode, EHeroKillStorageErrorCode::DatabaseCorruptNoBackup);
	}

	// 7. S27-R1-02 / S27-R1-05：完整有效 JSON 正例（含单候选掉印与显式空掉印档位）及逐项单变量拒载
	FHeroKillProgressionConfig ValidCfg = Config;
	TArray<FHeroKillDataDiagnostic> Diags;
	const FString ValidJson = BuildValidProgressionJson();
	TestTrue(TEXT("完整有效 JSON 加载成功"), FHeroKillProgressionConfig::LoadFromJsonString(ValidJson, TEXT("valid.json"), &Snap.MainSealsById, &Snap.SupportSealsById, ValidCfg, Diags));
	TestTrue(TEXT("完整有效 JSON 标记已对照静态定义校验"), ValidCfg.bSealDefinitionsVerified);
	TestEqual(TEXT("完整有效 JSON 包含 12 条升星规则"), ValidCfg.HeroStarUpRules.Num(), 12);
	{
		FHeroKillBattleSettlementRequest Det1, Det2, DetEmpty;
		FString DetErr;
		TestTrue(TEXT("从 JSON 掉印候选生成奖励 1"), FHeroKillProgressionService::ComputeDeterministicBattleReward(2, 3, 0, TEXT("HERO_S27_A"), ValidCfg, Det1, DetErr));
		TestTrue(TEXT("从 JSON 掉印候选生成奖励 2"), FHeroKillProgressionService::ComputeDeterministicBattleReward(2, 3, 0, TEXT("HERO_S27_A"), ValidCfg, Det2, DetErr));
		TestEqual(TEXT("单合法候选 MSEAL_B 必须产出 1 枚掉印"), Det1.DroppedSeals.Num(), 1);
		if (Det1.DroppedSeals.Num() == 1 && Det2.DroppedSeals.Num() == 1)
		{
			TestEqual(TEXT("掉印 SealId 为 MSEAL_B"), Det1.DroppedSeals[0].SealId, FString(TEXT("MSEAL_B")));
			TestEqual(TEXT("掉印星级一致"), Det1.DroppedSeals[0].Star, 3);
			TestEqual(TEXT("重复生成金币一致"), Det1.RewardGold, Det2.RewardGold);
			TestEqual(TEXT("重复生成掉印一致"), Det1.DroppedSeals[0].SealId, Det2.DroppedSeals[0].SealId);
		}
		TestTrue(TEXT("显式空掉印档位生成成功"), FHeroKillProgressionService::ComputeDeterministicBattleReward(2, 3, 200, TEXT("HERO_S27_A"), ValidCfg, DetEmpty, DetErr));
		TestEqual(TEXT("显式空掉印档位产出 0 枚掉印"), DetEmpty.DroppedSeals.Num(), 0);
	}

	auto VerifyRejectedPreservesValid = [&](const TCHAR* Label, const FString& BadText)
	{
		FHeroKillProgressionConfig Guard = ValidCfg;
		TArray<FHeroKillDataDiagnostic> BadDiags;
		TestFalse(Label, FHeroKillProgressionConfig::LoadFromJsonString(BadText, TEXT("bad.json"), &Snap.MainSealsById, &Snap.SupportSealsById, Guard, BadDiags));
		TestTrue(FString::Printf(TEXT("%s 产出诊断"), Label), BadDiags.Num() >= 1);
		TestEqual(FString::Printf(TEXT("%s 旧配置保持 12 条配方"), Label), Guard.HeroStarUpRules.Num(), 12);
		TestEqual(FString::Printf(TEXT("%s 旧配置保持 9 材料"), Label), Guard.MaterialsById.Num(), 9);
	};
	VerifyRejectedPreservesValid(TEXT("单变量缺民4→5配方拒载"), BuildValidProgressionJson(true));
	VerifyRejectedPreservesValid(TEXT("单变量错元神成本1≠20拒载"), BuildValidProgressionJson(false, 1));
	VerifyRejectedPreservesValid(TEXT("单变量重复材料拒载"), BuildValidProgressionJson(false, 20, true));
	VerifyRejectedPreservesValid(TEXT("单变量错阵营材料数组拒载"), BuildValidProgressionJson(false, 20, false, true));
	VerifyRejectedPreservesValid(TEXT("单变量兼容单材料错阵营拒载"), BuildValidProgressionJson(false, 20, false, false, true));
	VerifyRejectedPreservesValid(TEXT("单变量未知掉印候选拒载"), BuildValidProgressionJson(false, 20, false, false, false, TEXT("UNKNOWN_DROP")));
	VerifyRejectedPreservesValid(TEXT("单变量原生专属掉印候选拒载"), BuildValidProgressionJson(false, 20, false, false, false, TEXT("MSEAL_EX")));

	// S27-R1-02 第 4 轮独立反例：缺静态定义表时严禁以非法 UNKNOWN_SEAL 商品/候选替换已验证旧配置
	{
		FHeroKillProgressionConfig Guard = ValidCfg;
		TArray<FHeroKillDataDiagnostic> NoDefDiags;
		const FString UnknownShopAndDropJson = BuildValidProgressionJson(false, 20, false, false, false, TEXT("UNKNOWN_SEAL"))
			.Replace(TEXT("\"itemId\":\"MSEAL_B\""), TEXT("\"itemId\":\"UNKNOWN_SEAL\""));
		TestFalse(TEXT("缺静态定义表且含 UNKNOWN_SEAL 商品/候选必须拒载"),
			FHeroKillProgressionConfig::LoadFromJsonString(UnknownShopAndDropJson, TEXT("nodef.json"), nullptr, nullptr, Guard, NoDefDiags));
		TestTrue(TEXT("缺静态定义拒载产出诊断"), NoDefDiags.Num() >= 1);
		TestTrue(TEXT("拒载后仍保留已验证标记"), Guard.bSealDefinitionsVerified);
		TestTrue(TEXT("拒载后旧合法商品 MSEAL_B 仍在"), Guard.ShopPricesByItemId.Contains(TEXT("MSEAL_B")));
		TestFalse(TEXT("拒载后未写入 UNKNOWN_SEAL 商品"), Guard.ShopPricesByItemId.Contains(TEXT("UNKNOWN_SEAL")));
		TestTrue(TEXT("拒载后旧合法掉印目录 MSEAL_B 仍在"), Guard.DropSealCatalogById.Contains(TEXT("MSEAL_B")));

		TArray<FHeroKillDataDiagnostic> ValidNoDefDiags;
		TestFalse(TEXT("即便 JSON 合法，缺静态定义表也必须拒载发布"),
			FHeroKillProgressionConfig::LoadFromJsonString(ValidJson, TEXT("valid_nodef.json"), nullptr, nullptr, Guard, ValidNoDefDiags));
		TestTrue(TEXT("合法 JSON 缺定义拒载仍保留旧已验证标记"), Guard.bSealDefinitionsVerified);
	}
	return true;
}
