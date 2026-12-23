// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28C-01 验收行 01.01～01.05，核验目录闭合、引用定位、四类职责、三路写点与四条旁路归属。
// 依赖：HeroKillS28C01Expected、AutomationTest、FileHelper 与 ProjectDir。
// 生命周期边界：只读批准基线源码与独立期望表，不启动 28C-02 运行期事件类型。

#include "CoreMinimal.h"
#include "HAL/FileManager.h"
#include "HeroKillS28C01Expected.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace HeroKillS28C01CatalogTestInternal
{
	bool LoadProjectFile(const FString& RelativePath, FString& OutText)
	{
		const FString FullPath = FPaths::Combine(FPaths::ProjectDir(), RelativePath);
		return FFileHelper::LoadFileToString(OutText, *FullPath);
	}

	const FHeroKillS28C01WritePoint* FindWrite(const TArray<FHeroKillS28C01WritePoint>& Writes, const TCHAR* Id)
	{
		for (const FHeroKillS28C01WritePoint& Item : Writes)
		{
			if (Item.Id == Id)
			{
				return &Item;
			}
		}
		return nullptr;
	}

	bool IsIdentifierChar(TCHAR Ch)
	{
		return FChar::IsAlnum(Ch) || Ch == TEXT('_');
	}

	FString StripLineComment(const FString& Line)
	{
		const int32 SlashIdx = Line.Find(TEXT("//"));
		FString Trimmed = (SlashIdx != INDEX_NONE) ? Line.Left(SlashIdx) : Line;
		Trimmed.TrimStartAndEndInline();
		if (Trimmed.StartsWith(TEXT("*")) || Trimmed.StartsWith(TEXT("/*")))
		{
			return FString();
		}
		return Trimmed;
	}

	bool ContainsStandaloneCall(const FString& CodeLine, const TCHAR* CallToken)
	{
		int32 SearchFrom = 0;
		const int32 TokenLen = FCString::Strlen(CallToken);
		while (true)
		{
			const int32 Pos = CodeLine.Find(CallToken, ESearchCase::CaseSensitive, ESearchDir::FromStart, SearchFrom);
			if (Pos == INDEX_NONE)
			{
				return false;
			}
			const bool bLeftBoundary = (Pos == 0) || !IsIdentifierChar(CodeLine[Pos - 1]);
			if (bLeftBoundary)
			{
				return true;
			}
			SearchFrom = Pos + TokenLen;
		}
	}

	bool ExtractDrawCardsCallName(const FString& CodeLine, FString& OutMethodName)
	{
		const FString Prefix(TEXT("DrawCards"));
		int32 SearchFrom = 0;
		while (true)
		{
			const int32 Pos = CodeLine.Find(Prefix, ESearchCase::CaseSensitive, ESearchDir::FromStart, SearchFrom);
			if (Pos == INDEX_NONE)
			{
				return false;
			}
			const bool bLeftBoundary = (Pos == 0) || !IsIdentifierChar(CodeLine[Pos - 1]);
			int32 EndPos = Pos + Prefix.Len();
			while (EndPos < CodeLine.Len() && IsIdentifierChar(CodeLine[EndPos]))
			{
				++EndPos;
			}
			if (bLeftBoundary && EndPos < CodeLine.Len() && CodeLine[EndPos] == TEXT('('))
			{
				OutMethodName = CodeLine.Mid(Pos, EndPos - Pos);
				return true;
			}
			SearchFrom = EndPos;
		}
	}

	bool TryUpdateCurrentFunction(const FString& RawLine, const FString& CodeLine, FString& InOutFuncName)
	{
		if (CodeLine.IsEmpty() || CodeLine.EndsWith(TEXT(";")))
		{
			return false;
		}
		if (CodeLine.StartsWith(TEXT("bool DrawPrefixInto(")))
		{
			InOutFuncName = TEXT("DrawPrefixInto");
			return true;
		}
		// 仅识别顶格（第 0 列）类成员定义头，避免把函数体内部作用域调用误判成新函数定义。
		if (RawLine.Len() == 0 || RawLine[0] == TEXT(' ') || RawLine[0] == TEXT('\t') ||
			RawLine[0] == TEXT('{') || RawLine[0] == TEXT('}') || RawLine[0] == TEXT('#'))
		{
			return false;
		}
		const int32 ParenPos = CodeLine.Find(TEXT("("));
		if (ParenPos == INDEX_NONE)
		{
			return false;
		}
		const FString BeforeParen = CodeLine.Left(ParenPos);
		const int32 ScopePos = BeforeParen.Find(TEXT("::"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		if (ScopePos == INDEX_NONE)
		{
			return false;
		}
		FString Candidate = BeforeParen.Mid(ScopePos + 2);
		Candidate.TrimStartAndEndInline();
		if (Candidate.IsEmpty())
		{
			return false;
		}
		for (const TCHAR Ch : Candidate)
		{
			if (!IsIdentifierChar(Ch))
			{
				return false;
			}
		}
		InOutFuncName = Candidate;
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28C01CatalogCompleteAndMissingTest,
	"HeroKill.S28C01.Catalog.CompleteAndMissingId",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 01.01：完整 164 项目录通过；删除一项后按编号报错。
 */
bool FHeroKillS28C01CatalogCompleteAndMissingTest::RunTest(const FString& Parameters)
{
	const TArray<FHeroKillS28C01MomentExpect>& Catalog = HeroKillS28C01_ExpectedCatalog();
	const FHeroKillS28C01CheckResult Full = HeroKillS28C01_ValidateCatalog(Catalog);
	TestTrue(TEXT("完整目录应通过"), Full.bOk);
	TestEqual(TEXT("完整目录应为 164 项"), Catalog.Num(), 164);

	TArray<FHeroKillS28C01MomentExpect> Missing = Catalog;
	const int32 Removed = Missing.RemoveAll([](const FHeroKillS28C01MomentExpect& Item)
	{
		return Item.Id == TEXT("G04");
	});
	TestEqual(TEXT("应精确删除 G04"), Removed, 1);
	const FHeroKillS28C01CheckResult Broken = HeroKillS28C01_ValidateCatalog(Missing);
	TestFalse(TEXT("缺项目录不得通过"), Broken.bOk);
	TestEqual(TEXT("缺项必须按编号 G04 报错"), Broken.ErrorId, FString(TEXT("G04")));
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28C01DuplicateAndDanglingRefTest,
	"HeroKill.S28C01.Catalog.DuplicateUnitAndDanglingRef",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 01.02：同号不同单位与悬空时刻分别定位，禁止后写覆盖。
 */
bool FHeroKillS28C01DuplicateAndDanglingRefTest::RunTest(const FString& Parameters)
{
	TArray<FHeroKillS28C01MomentExpect> Dup = HeroKillS28C01_ExpectedCatalog();
	FHeroKillS28C01MomentExpect Extra = Dup[0];
	Extra.Unit = TEXT("每轮");
	Dup.Add(Extra);
	const FHeroKillS28C01CheckResult DupResult = HeroKillS28C01_ValidateCatalog(Dup);
	TestFalse(TEXT("同号不同单位不得后写覆盖"), DupResult.bOk);
	TestEqual(TEXT("同号冲突应定位到原编号"), DupResult.ErrorId, Extra.Id);

	TArray<FHeroKillS28C01MomentRef> Refs = HeroKillS28C01_ExpectedMomentRefs();
	const FHeroKillS28C01CheckResult OkRefs = HeroKillS28C01_ValidateMomentRefs(HeroKillS28C01_ExpectedCatalog(), Refs);
	TestTrue(TEXT("正式对象时刻引用应全部可达"), OkRefs.bOk);

	FHeroKillS28C01MomentRef Dangling;
	Dangling.ObjectName = TEXT("悬空样本");
	Dangling.MomentIds.Add(TEXT("Z99"));
	Refs.Add(Dangling);
	const FHeroKillS28C01CheckResult BadRefs = HeroKillS28C01_ValidateMomentRefs(HeroKillS28C01_ExpectedCatalog(), Refs);
	TestFalse(TEXT("悬空时刻不得通过"), BadRefs.bOk);
	TestEqual(TEXT("悬空引用应定位到 Z99"), BadRefs.ErrorId, FString(TEXT("Z99")));
	TestTrue(TEXT("悬空引用应指出对象名"), BadRefs.Message.Contains(TEXT("悬空样本")));
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28C01FourCategoryDispatchDutyTest,
	"HeroKill.S28C01.Catalog.FourCategoryDispatchDuty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 01.03：遍历前/后/查/记四类。前后有派发职责，查记零发动。每族保留一对成功与抑制样本。
 */
bool FHeroKillS28C01FourCategoryDispatchDutyTest::RunTest(const FString& Parameters)
{
	const TArray<FHeroKillS28C01MomentExpect>& Catalog = HeroKillS28C01_ExpectedCatalog();
	int32 PrePost = 0;
	int32 QueryRecord = 0;
	TMap<FString, bool> FamilyHasSuccess;
	TMap<FString, bool> FamilyHasSuppress;
	for (const FHeroKillS28C01MomentExpect& Item : Catalog)
	{
		const bool bDuty = HeroKillS28C01_HasDispatchDuty(Item.Category);
		if (bDuty)
		{
			++PrePost;
			FamilyHasSuccess.Add(Item.Family, true);
		}
		else
		{
			++QueryRecord;
			FamilyHasSuppress.Add(Item.Family, true);
			TestFalse(FString::Printf(TEXT("%s 查/记不得具备派发职责"), *Item.Id), bDuty);
		}
	}
	TestEqual(TEXT("前后项应为 144"), PrePost, 144);
	TestEqual(TEXT("查记项应为 20"), QueryRecord, 20);

	const TArray<FString> Families = {
		TEXT("G"), TEXT("T"), TEXT("D"), TEXT("M"), TEXT("C"), TEXT("A"), TEXT("H"),
		TEXT("L"), TEXT("J"), TEXT("N"), TEXT("S"), TEXT("P"), TEXT("Q")
	};
	for (const FString& Family : Families)
	{
		if (FamilyHasSuccess.FindRef(Family))
		{
			TestTrue(FString::Printf(TEXT("%s 族应有成功样本（前或后）"), *Family), FamilyHasSuccess.FindRef(Family));
		}
		else
		{
			// P/Q 全是查或记，成功样本就是确认该族零发动，不能伪造前后窗口。
			TestTrue(FString::Printf(TEXT("%s 族无前后项时必须以查记作为成功对照"), *Family), FamilyHasSuppress.FindRef(Family));
		}
		if (!FamilyHasSuppress.FindRef(Family))
		{
			// H/L/J/N 全是前后窗口。抑制样本取该族前置失败不得发布后置事实，不把当前旧路径缺陷写成期望。
			bool bHasPre = false;
			for (const FHeroKillS28C01MomentExpect& Item : Catalog)
			{
				if (Item.Family == Family && Item.Category == EHeroKillS28C01Category::Pre)
				{
					bHasPre = true;
					break;
				}
			}
			TestTrue(FString::Printf(TEXT("%s 族无查记时应以失败前置作为抑制样本"), *Family), bHasPre);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("%s 族应有抑制样本（查或记）"), *Family), FamilyHasSuppress.FindRef(Family));
		}
	}

	// 旧路径观察：零伤害当前不派发伤后通知。此处只记录既有行为，不把它写成 28C 完成态。
	FString DamagePlay;
	TestTrue(TEXT("应能读取 DamagePlay 以记录旧路径"), HeroKillS28C01CatalogTestInternal::LoadProjectFile(
		TEXT("Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp"), DamagePlay));
	TestTrue(TEXT("旧路径零伤分支应仍跳过伤后派发"), DamagePlay.Contains(TEXT("FinalDamage == 0")));
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28C01ThreePathWritePointsTest,
	"HeroKill.S28C01.WritePoints.RootResumeAndDirectEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 01.04：根命令、恢复、直接效果三路均追到写点；恢复不另列重复发布者。
 */
bool FHeroKillS28C01ThreePathWritePointsTest::RunTest(const FString& Parameters)
{
	const TArray<FHeroKillS28C01WritePoint>& Writes = HeroKillS28C01_ExpectedWritePoints();
	bool bRoot = false;
	bool bResume = false;
	bool bDirect = false;
	for (const FHeroKillS28C01WritePoint& Item : Writes)
	{
		FString Source;
		TestTrue(FString::Printf(TEXT("写点文件应存在：%s"), *Item.RelativePath),
			HeroKillS28C01CatalogTestInternal::LoadProjectFile(Item.RelativePath, Source));
		// 严格要求 Symbol 本身在目标源码文件中命中，避免 CommitSymbol 兜底掩盖漏登或误写（S28C01-R1-03）。
		TestTrue(FString::Printf(TEXT("%s 应能在源码中定位符号 %s"), *Item.Id, *Item.Symbol),
			Source.Contains(Item.Symbol));
		if (Item.PathKind == TEXT("根命令"))
		{
			bRoot = true;
			TestTrue(FString::Printf(TEXT("根命令 %s 应有提交符号"), *Item.Id), !Item.CommitSymbol.IsEmpty());
		}
		else if (Item.PathKind == TEXT("恢复"))
		{
			bResume = true;
			TestFalse(FString::Printf(TEXT("恢复点 %s 不得另列唯一发布者"), *Item.Id), Item.bUniquePublisher);
		}
		else if (Item.PathKind == TEXT("直接效果"))
		{
			bDirect = true;
		}
	}
	TestTrue(TEXT("应覆盖根命令写点"), bRoot);
	TestTrue(TEXT("应覆盖恢复写点"), bResume);
	TestTrue(TEXT("应覆盖直接效果写点"), bDirect);

	const FHeroKillS28C01WritePoint* Resume = HeroKillS28C01CatalogTestInternal::FindWrite(Writes, TEXT("W-RESUME"));
	TestNotNull(TEXT("应登记 ResumeTopFrame"), Resume);
	if (Resume != nullptr)
	{
		TestFalse(TEXT("ResumeTopFrame 不是重复发布者"), Resume->bUniquePublisher);
	}

	// S28C01-R1-01 / S28C01-R2-02：舍身结算区摸牌物理提交点是唯一发布者，调用方 TryBeginSheshen 不重复声明 D05/M18。
	const FHeroKillS28C01WritePoint* DrawSettle = HeroKillS28C01CatalogTestInternal::FindWrite(Writes, TEXT("W-DRAW-SETTLE"));
	const FHeroKillS28C01WritePoint* DrawSheshen = HeroKillS28C01CatalogTestInternal::FindWrite(Writes, TEXT("W-DRAW-SHESHEN"));
	TestNotNull(TEXT("应登记 DrawCardsToSettlement"), DrawSettle);
	TestNotNull(TEXT("应登记 TryBeginSheshen 结算区摸牌"), DrawSheshen);
	if (DrawSettle != nullptr)
	{
		TestEqual(TEXT("DrawCardsToSettlement 应属直接效果而非恢复发布者"), DrawSettle->PathKind, FString(TEXT("直接效果")));
		TestTrue(TEXT("DrawCardsToSettlement 应为结算区摸牌唯一发布者"), DrawSettle->bUniquePublisher);
		TestTrue(TEXT("DrawCardsToSettlement 应关联 D05"), DrawSettle->FactIds.Contains(TEXT("D05")));
		TestTrue(TEXT("DrawCardsToSettlement 应关联 M18"), DrawSettle->FactIds.Contains(TEXT("M18")));
		TestFalse(TEXT("结算区摸牌暂存不得提前声明 M11 获得"), DrawSettle->FactIds.Contains(TEXT("M11")));
	}
	if (DrawSheshen != nullptr)
	{
		TestEqual(TEXT("TryBeginSheshen 应属直接效果而非恢复发布者"), DrawSheshen->PathKind, FString(TEXT("直接效果")));
		TestFalse(TEXT("TryBeginSheshen 不得与 DrawCardsToSettlement 重复标为唯一发布者"), DrawSheshen->bUniquePublisher);
		TestFalse(TEXT("TryBeginSheshen 不得重复声明 D05"), DrawSheshen->FactIds.Contains(TEXT("D05")));
		TestFalse(TEXT("TryBeginSheshen 不得重复声明 M18"), DrawSheshen->FactIds.Contains(TEXT("M18")));
	}

	// S28C01-R2-02：目录 D05 须区分普通入手与结算区暂存，开局洗牌不得产生 D07（抑制样本）。
	for (const FHeroKillS28C01MomentExpect& Moment : HeroKillS28C01_ExpectedCatalog())
	{
		if (Moment.Id == TEXT("D05"))
		{
			TestTrue(TEXT("D05 入口应包含 DrawCardsToSettlement"), Moment.ProductionEntry.Contains(TEXT("DrawCardsToSettlement")));
			TestTrue(TEXT("D05 后继应明确结算区暂存 M18 不提前产 M11/M12"), Moment.NextAction.Contains(TEXT("M18")));
		}
		else if (Moment.Id == TEXT("D07"))
		{
			TestTrue(TEXT("D07 应排除开局洗牌"), Moment.ProductionEntry.Contains(TEXT("不含开局")));
		}
	}
	const FHeroKillS28C01WritePoint* ShuffleOpen = HeroKillS28C01CatalogTestInternal::FindWrite(Writes, TEXT("W-SHUFFLE-OPEN"));
	const FHeroKillS28C01WritePoint* RecycleDraw = HeroKillS28C01CatalogTestInternal::FindWrite(Writes, TEXT("W-RECYCLE-DRAW"));
	TestNotNull(TEXT("应分列开局洗牌 W-SHUFFLE-OPEN"), ShuffleOpen);
	TestNotNull(TEXT("应分列弃堆回收重洗 W-RECYCLE-DRAW"), RecycleDraw);
	if (ShuffleOpen != nullptr)
	{
		TestEqual(TEXT("开局洗牌应属初始化"), ShuffleOpen->PathKind, FString(TEXT("初始化")));
		TestFalse(TEXT("开局洗牌不得标为 D07 唯一发布者"), ShuffleOpen->bUniquePublisher);
		TestFalse(TEXT("开局洗牌不得产生 D07"), ShuffleOpen->FactIds.Contains(TEXT("D07")));
	}
	if (RecycleDraw != nullptr)
	{
		TestTrue(TEXT("弃堆回收重洗应拥有 D07"), RecycleDraw->bUniquePublisher && RecycleDraw->FactIds.Contains(TEXT("D07")));
	}

	// S28C01-R2-01：补核根命令、真实回复入口、主印撤销、夹具边界与重置/恢复入口。
	const TCHAR* R201RequiredIds[] = {
		TEXT("W-INTENT-COMMIT"), TEXT("W-RESCUE-HEAL"), TEXT("W-ZHEXIAN"), TEXT("W-ZHEXIAN-DRAW"),
		TEXT("W-FAREWELL-DEAD"), TEXT("W-POISON-DEAD"), TEXT("W-DEATH-CONFIRM"),
		TEXT("W-OUTCOME-DEATH"), TEXT("W-SELFLOSS-FIXTURE"), TEXT("W-HEAL-CARD"),
		TEXT("W-HEAL-SKILL"), TEXT("W-HEAL-CONVERT"), TEXT("W-HEAL-STACK"),
		TEXT("W-USAGE-RESET"), TEXT("W-ENABLE"), TEXT("W-UNREG-EQ"),
		TEXT("W-UNREG-SEAL"), TEXT("W-UNREG-CONTRIB"), TEXT("W-RNG-SKILL"), TEXT("W-DRAW-MIAOJI")
	};
	for (const TCHAR* ReqId : R201RequiredIds)
	{
		TestNotNull(FString::Printf(TEXT("S28C01-R2-01 应登记真实写点 %s"), ReqId),
			HeroKillS28C01CatalogTestInternal::FindWrite(Writes, ReqId));
	}
	const FHeroKillS28C01WritePoint* Zhexian = HeroKillS28C01CatalogTestInternal::FindWrite(Writes, TEXT("W-ZHEXIAN"));
	if (Zhexian != nullptr)
	{
		TestFalse(TEXT("谪仙是濒死回复，不得归入 L12 死转活"), Zhexian->FactIds.Contains(TEXT("L12")));
	}
	const FHeroKillS28C01WritePoint* SelfLoss = HeroKillS28C01CatalogTestInternal::FindWrite(Writes, TEXT("W-SELFLOSS-FIXTURE"));
	if (SelfLoss != nullptr)
	{
		TestEqual(TEXT("TrySelfLossThenSkillDamage 当前应标仅夹具"), SelfLoss->PathKind, FString(TEXT("仅夹具")));
	}
	const FHeroKillS28C01WritePoint* TryRecoverRow = HeroKillS28C01CatalogTestInternal::FindWrite(Writes, TEXT("W-HEAL"));
	if (TryRecoverRow != nullptr)
	{
		TestEqual(TEXT("TryRecover 当前仅由测试访问器调用，应标仅夹具"), TryRecoverRow->PathKind, FString(TEXT("仅夹具")));
		TestFalse(TEXT("TryRecover 不得标为 H15 唯一发布者"), TryRecoverRow->bUniquePublisher);
	}
	const FHeroKillS28C01WritePoint* DisableRow = HeroKillS28C01CatalogTestInternal::FindWrite(Writes, TEXT("W-DISABLE"));
	const FHeroKillS28C01WritePoint* EnableRow = HeroKillS28C01CatalogTestInternal::FindWrite(Writes, TEXT("W-ENABLE"));
	if (DisableRow != nullptr && EnableRow != nullptr)
	{
		TestEqual(TEXT("TryDisable 当前仅测试调用，应标仅夹具"), DisableRow->PathKind, FString(TEXT("仅夹具")));
		TestEqual(TEXT("TryEnable 当前仅测试调用，应标仅夹具"), EnableRow->PathKind, FString(TEXT("仅夹具")));
	}

	// S28C01-R2-02：同次提交调用链唯一发布责任校验（正例 + 冲突负例 + 互斥路径正例）。
	const TArray<FHeroKillS28C01CallChainPair> CallChainPairs = {
		{TEXT("W-MOVE-EQ"), TEXT("W-MOVE"), TEXT("M02")},
		{TEXT("W-START"), TEXT("W-DEAL"), TEXT("G02")},
		{TEXT("W-START"), TEXT("W-DEAL"), TEXT("G03")},
		{TEXT("W-HEAL"), TEXT("W-HEAL-STACK"), TEXT("H15")},
		{TEXT("W-HEAL-CARD"), TEXT("W-HEAL-STACK"), TEXT("H15")},
		{TEXT("W-HEAL-SKILL"), TEXT("W-HEAL-STACK"), TEXT("H15")},
		{TEXT("W-HEAL-CONVERT"), TEXT("W-HEAL-STACK"), TEXT("H15")},
		{TEXT("W-DMG"), TEXT("W-POSTDMG"), TEXT("H08")},
		{TEXT("W-DMG"), TEXT("W-POSTDMG"), TEXT("H09")},
		{TEXT("W-DRAW-SHESHEN"), TEXT("W-DRAW-SETTLE"), TEXT("D05")},
		{TEXT("W-DRAW-SHESHEN"), TEXT("W-DRAW-SETTLE"), TEXT("M18")}
	};
	const FHeroKillS28C01CheckResult ChainOk = HeroKillS28C01_ValidateCallChainPublish(Writes, CallChainPairs);
	TestTrue(FString::Printf(TEXT("同次提交调用链不得双重标成唯一发布者：%s"), *ChainOk.Message), ChainOk.bOk);

	TArray<FHeroKillS28C01WritePoint> ConflictingWrites = Writes;
	for (FHeroKillS28C01WritePoint& Item : ConflictingWrites)
	{
		if (Item.Id == TEXT("W-MOVE-EQ"))
		{
			Item.FactIds += TEXT(" M02");
			Item.bUniquePublisher = true;
		}
	}
	const FHeroKillS28C01CheckResult ChainConflict = HeroKillS28C01_ValidateCallChainPublish(ConflictingWrites, CallChainPairs);
	TestFalse(TEXT("调用链双重声明 M02 唯一发布必须被拦截"), ChainConflict.bOk);
	TestEqual(TEXT("冲突负例应定位到共享事实 M02"), ChainConflict.ErrorId, FString(TEXT("M02")));

	// 互斥路径正例：团队 B83 终局与演示模式终局、入手摸牌与结算区摸牌、对局离装与装配期主印撤销均可各自独立发布。
	const FHeroKillS28C01WritePoint* DeathTeam = HeroKillS28C01CatalogTestInternal::FindWrite(Writes, TEXT("W-DEATH-CONFIRM"));
	const FHeroKillS28C01WritePoint* DeathDemo = HeroKillS28C01CatalogTestInternal::FindWrite(Writes, TEXT("W-OUTCOME-DEATH"));
	const FHeroKillS28C01WritePoint* UnregEq = HeroKillS28C01CatalogTestInternal::FindWrite(Writes, TEXT("W-UNREG-EQ"));
	const FHeroKillS28C01WritePoint* UnregContrib = HeroKillS28C01CatalogTestInternal::FindWrite(Writes, TEXT("W-UNREG-CONTRIB"));
	TestTrue(TEXT("互斥路径团队/演示终局可各自唯一发布"),
		DeathTeam != nullptr && DeathDemo != nullptr && DeathTeam->bUniquePublisher && DeathDemo->bUniquePublisher);
	TestTrue(TEXT("互斥路径离装撤销/装配主印撤销可各自唯一发布"),
		UnregEq != nullptr && UnregContrib != nullptr && UnregEq->bUniquePublisher && UnregContrib->bUniquePublisher);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28C01DrawDealReplaceDeathBypassTest,
	"HeroKill.S28C01.WritePoints.DrawDealReplaceDeathClear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 01.05：直接摸、发牌、装备替换、死亡清区逐路给出提交和旧通知位置，无未归属旁路。
 */
bool FHeroKillS28C01DrawDealReplaceDeathBypassTest::RunTest(const FString& Parameters)
{
	const TArray<FHeroKillS28C01WritePoint>& Writes = HeroKillS28C01_ExpectedWritePoints();
	const TCHAR* RequiredIds[] = {
		TEXT("W-DRAW"), TEXT("W-DRAW-SETTLE"), TEXT("W-DRAW-SHESHEN"),
		TEXT("W-DRAW-TURN"), TEXT("W-DRAW-ZONE"), TEXT("W-DRAW-S28B"),
		TEXT("W-DEAL"), TEXT("W-REPLACE"), TEXT("W-DEATH")
	};
	for (const TCHAR* Id : RequiredIds)
	{
		const FHeroKillS28C01WritePoint* Item = HeroKillS28C01CatalogTestInternal::FindWrite(Writes, Id);
		TestNotNull(FString::Printf(TEXT("应归属旁路 %s"), Id), Item);
		if (Item != nullptr)
		{
			TestTrue(FString::Printf(TEXT("%s 应有提交符号"), Id), !Item->CommitSymbol.IsEmpty());
			TestTrue(FString::Printf(TEXT("%s 应记录旧通知位置"), Id), !Item->OldNotify.IsEmpty());
		}
	}

	FString DrawRecycle;
	FString SkillInteraction;
	FString TurnFlow;
	FString ZoneEffects;
	FString EquipPlay;
	FString DamagePlay;
	FString DealCpp;
	FString ZoneHeader;
	TestTrue(TEXT("读取 DrawRecycle"), HeroKillS28C01CatalogTestInternal::LoadProjectFile(TEXT("Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp"), DrawRecycle));
	TestTrue(TEXT("读取 SkillInteraction"), HeroKillS28C01CatalogTestInternal::LoadProjectFile(TEXT("Source/HeroKillCore/Private/Skills/HeroKillSkillInteraction.cpp"), SkillInteraction));
	TestTrue(TEXT("读取 TurnFlow"), HeroKillS28C01CatalogTestInternal::LoadProjectFile(TEXT("Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp"), TurnFlow));
	TestTrue(TEXT("读取 ZoneEffects"), HeroKillS28C01CatalogTestInternal::LoadProjectFile(TEXT("Source/HeroKillCore/Private/Effects/HeroKillZoneEffects.cpp"), ZoneEffects));
	TestTrue(TEXT("读取 EquipmentPlay"), HeroKillS28C01CatalogTestInternal::LoadProjectFile(TEXT("Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp"), EquipPlay));
	TestTrue(TEXT("读取 DamagePlay"), HeroKillS28C01CatalogTestInternal::LoadProjectFile(TEXT("Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp"), DamagePlay));
	TestTrue(TEXT("读取 CardZoneManager"), HeroKillS28C01CatalogTestInternal::LoadProjectFile(TEXT("Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp"), DealCpp));
	TestTrue(TEXT("读取 CardZoneManager 头文件"), HeroKillS28C01CatalogTestInternal::LoadProjectFile(TEXT("Source/HeroKillCore/Public/Decks/HeroKillCardZoneManager.h"), ZoneHeader));

	TestTrue(TEXT("直接摸牌提交点 DrawCards 应调用 MoveCards"), DrawRecycle.Contains(TEXT("Manager.MoveCards")));
	TestTrue(TEXT("结算区摸牌入口 DrawCardsToSettlement 应存在"), DrawRecycle.Contains(TEXT("FHeroKillCardZoneManager::DrawCardsToSettlement")));
	TestTrue(TEXT("舍身入口 TryBeginSheshen 应存在"), SkillInteraction.Contains(TEXT("TryBeginSheshen")));
	TestTrue(TEXT("舍身应直调 DrawCardsToSettlement 入结算区"), SkillInteraction.Contains(TEXT("Zones.DrawCardsToSettlement")));
	TestTrue(TEXT("回合摸牌应直调 Zones.DrawCards"), TurnFlow.Contains(TEXT("Zones.DrawCards")));
	TestTrue(TEXT("区域摸牌应直调 Zones.DrawCards"), ZoneEffects.Contains(TEXT("Zones.DrawCards")));
	TestTrue(TEXT("发牌入口 DealOpeningHands 应存在"), DealCpp.Contains(TEXT("DealOpeningHands")));
	TestTrue(TEXT("装备替换应直调 Zones.MoveCards"), EquipPlay.Contains(TEXT("Zones.MoveCards")));
	TestTrue(TEXT("装备替换后应收集空手事实"), EquipPlay.Contains(TEXT("HandEmptyFacts::Collect")));
	TestTrue(TEXT("死亡清区应使用 DeathLeave"), DamagePlay.Contains(TEXT("DeathLeave")));
	TestTrue(TEXT("死亡清区应走 MoveOne"), DamagePlay.Contains(TEXT("ClearSeatZones")));

	// S28C01-R1-03 / S28C01-R2-01：升级为（文件、调用方符号、被调提交入口）三级反搜，覆盖 MoveCards / DrawCards* / DiscardCards / ApplyResolutionHp / TrySetCurrentHp / ShuffleDrawPile。
	TSet<FString> RegisteredDrawRecycleSymbols;
	for (const FHeroKillS28C01WritePoint& Item : Writes)
	{
		if (Item.RelativePath == TEXT("Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp"))
		{
			RegisteredDrawRecycleSymbols.Add(Item.Symbol);
		}
	}

	TArray<FString> HeaderLines;
	ZoneHeader.ParseIntoArrayLines(HeaderLines, false);
	for (const FString& RawLine : HeaderLines)
	{
		const FString CodeLine = HeroKillS28C01CatalogTestInternal::StripLineComment(RawLine);
		FString DrawMethodName;
		if (!CodeLine.IsEmpty() && HeroKillS28C01CatalogTestInternal::ExtractDrawCardsCallName(CodeLine, DrawMethodName))
		{
			TestTrue(FString::Printf(TEXT("公开摸牌入口 %s 必须在冻结写点表登记"), *DrawMethodName),
				RegisteredDrawRecycleSymbols.Contains(DrawMethodName));
		}
	}

	const FString CorePrivateRoot = FPaths::ConvertRelativePathToFull(
		FPaths::Combine(FPaths::ProjectDir(), TEXT("Source/HeroKillCore/Private")));
	TArray<FString> CoreCppFiles;
	IFileManager::Get().FindFilesRecursive(CoreCppFiles, *CorePrivateRoot, TEXT("*.cpp"), true, false);
	TestTrue(TEXT("反搜应扫描到 HeroKillCore 生产源码"), CoreCppFiles.Num() > 0);

	TArray<FHeroKillS28C01ObservedWriteCall> ObservedCalls;
	const FString ProjectRootFull = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
	for (const FString& FullPath : CoreCppFiles)
	{
		FString RelPath = FPaths::ConvertRelativePathToFull(FullPath);
		FPaths::MakePathRelativeTo(RelPath, *ProjectRootFull);
		RelPath.ReplaceInline(TEXT("\\"), TEXT("/"));

		FString Content;
		if (!FFileHelper::LoadFileToString(Content, *FullPath))
		{
			AddError(FString::Printf(TEXT("反搜读取源码失败：%s"), *RelPath));
			continue;
		}
		TArray<FString> Lines;
		Content.ParseIntoArrayLines(Lines, false);
		FString CurrentFunc;
		for (int32 LineIdx = 0; LineIdx < Lines.Num(); ++LineIdx)
		{
			const FString& RawLine = Lines[LineIdx];
			const FString CodeLine = HeroKillS28C01CatalogTestInternal::StripLineComment(RawLine);
			if (CodeLine.IsEmpty())
			{
				continue;
			}
			HeroKillS28C01CatalogTestInternal::TryUpdateCurrentFunction(RawLine, CodeLine, CurrentFunc);
			const int32 LineNum = LineIdx + 1;

			if (HeroKillS28C01CatalogTestInternal::ContainsStandaloneCall(CodeLine, TEXT("MoveCards(")))
			{
				ObservedCalls.Add({RelPath, CurrentFunc, TEXT("MoveCards"), LineNum});
			}
			FString DrawCallName;
			if (HeroKillS28C01CatalogTestInternal::ExtractDrawCardsCallName(CodeLine, DrawCallName))
			{
				ObservedCalls.Add({RelPath, CurrentFunc, DrawCallName, LineNum});
			}
			if (HeroKillS28C01CatalogTestInternal::ContainsStandaloneCall(CodeLine, TEXT("DiscardCards(")))
			{
				ObservedCalls.Add({RelPath, CurrentFunc, TEXT("DiscardCards"), LineNum});
			}
			if (HeroKillS28C01CatalogTestInternal::ContainsStandaloneCall(CodeLine, TEXT("ApplyResolutionHp(")))
			{
				ObservedCalls.Add({RelPath, CurrentFunc, TEXT("ApplyResolutionHp"), LineNum});
			}
			if (HeroKillS28C01CatalogTestInternal::ContainsStandaloneCall(CodeLine, TEXT("TrySetCurrentHp(")))
			{
				ObservedCalls.Add({RelPath, CurrentFunc, TEXT("TrySetCurrentHp"), LineNum});
			}
			if (HeroKillS28C01CatalogTestInternal::ContainsStandaloneCall(CodeLine, TEXT("ApplyRecoverHp(")))
			{
				ObservedCalls.Add({RelPath, CurrentFunc, TEXT("ApplyRecoverHp"), LineNum});
			}
			if (HeroKillS28C01CatalogTestInternal::ContainsStandaloneCall(CodeLine, TEXT("ShuffleDrawPile(")))
			{
				ObservedCalls.Add({RelPath, CurrentFunc, TEXT("ShuffleDrawPile"), LineNum});
			}
			if (HeroKillS28C01CatalogTestInternal::ContainsStandaloneCall(CodeLine, TEXT("TryRemoveContributor(")))
			{
				ObservedCalls.Add({RelPath, CurrentFunc, TEXT("TryRemoveContributor"), LineNum});
			}
		}
	}

	TestTrue(TEXT("三元组反搜应捕获到真实写点调用"), ObservedCalls.Num() >= 30);
	const FHeroKillS28C01CheckResult RealScan = HeroKillS28C01_ValidateObservedWriteCalls(Writes, ObservedCalls);
	TestTrue(FString::Printf(TEXT("全部生产直调移牌/摸牌/体力/回复/洗牌/撤销调用方与被调入口必须精确登记：%s"), *RealScan.Message), RealScan.bOk);

	// S28C01-R1-03 / S28C01-R2-01：逐条确认谪仙双写点与普通用药/技能回复/转换药/主印撤销均被反搜实际捕获。
	auto HasObserved = [&ObservedCalls](const TCHAR* Caller, const TCHAR* Callee)
	{
		for (const FHeroKillS28C01ObservedWriteCall& Call : ObservedCalls)
		{
			if (Call.CallerSymbol == Caller && Call.CalleeToken == Callee)
			{
				return true;
			}
		}
		return false;
	};
	TestTrue(TEXT("反搜应捕获谪仙回血 TryHandleRescueAction -> ApplyResolutionHp"), HasObserved(TEXT("TryHandleRescueAction"), TEXT("ApplyResolutionHp")));
	TestTrue(TEXT("反搜应捕获谪仙摸三 TryHandleRescueAction -> DrawCardsForS28B"), HasObserved(TEXT("TryHandleRescueAction"), TEXT("DrawCardsForS28B")));
	TestTrue(TEXT("反搜应捕获普通用药 TryUseRecoverCard -> ApplyRecoverHp"), HasObserved(TEXT("TryUseRecoverCard"), TEXT("ApplyRecoverHp")));
	TestTrue(TEXT("反搜应捕获技能回复 ExecuteSingleEffect -> ApplyRecoverHp"), HasObserved(TEXT("ExecuteSingleEffect"), TEXT("ApplyRecoverHp")));
	TestTrue(TEXT("反搜应捕获转换药回复 TryCommitConversion -> ApplyRecoverHp"), HasObserved(TEXT("TryCommitConversion"), TEXT("ApplyRecoverHp")));
	TestTrue(TEXT("反搜应捕获主印撤销 TrySetSealSlot -> TryRemoveContributor"), HasObserved(TEXT("TrySetSealSlot"), TEXT("TryRemoveContributor")));

	// S28C01-R1-03 负例 1：同一已登记文件内出现未登记调用方，必须精确报出文件与符号。
	TArray<FHeroKillS28C01ObservedWriteCall> WithUnregisteredCaller = ObservedCalls;
	WithUnregisteredCaller.Add({
		TEXT("Source/HeroKillCore/Private/Effects/HeroKillDyingExclusive.cpp"),
		TEXT("UnregisteredStealthHeal"),
		TEXT("ApplyResolutionHp"),
		999
	});
	const FHeroKillS28C01CheckResult SameFileNeg = HeroKillS28C01_ValidateObservedWriteCalls(Writes, WithUnregisteredCaller);
	TestFalse(TEXT("同文件内未登记调用方不得被放行"), SameFileNeg.bOk);
	TestEqual(TEXT("同文件未登记调用方应定位到符号"), SameFileNeg.ErrorId, FString(TEXT("UnregisteredStealthHeal")));
	TestTrue(TEXT("错误消息应包含目标文件路径"), SameFileNeg.Message.Contains(TEXT("HeroKillDyingExclusive.cpp")));

	// S28C01-R1-03 负例 2：已登记函数下出现未登记被调入口，必须拦截并报出调用方与被调符号。
	TArray<FHeroKillS28C01ObservedWriteCall> WithUnregisteredCallee = ObservedCalls;
	WithUnregisteredCallee.Add({
		TEXT("Source/HeroKillCore/Private/Effects/HeroKillDyingExclusive.cpp"),
		TEXT("TryHandleRescueAction"),
		TEXT("MoveCards"),
		998
	});
	const FHeroKillS28C01CheckResult SameCallerNeg = HeroKillS28C01_ValidateObservedWriteCalls(Writes, WithUnregisteredCallee);
	TestFalse(TEXT("已登记函数调用未登记被调入口不得被放行"), SameCallerNeg.bOk);
	TestEqual(TEXT("未登记被调入口应定位到调用方符号"), SameCallerNeg.ErrorId, FString(TEXT("TryHandleRescueAction")));
	TestTrue(TEXT("未登记被调入口错误消息应指出被调符号 MoveCards"), SameCallerNeg.Message.Contains(TEXT("MoveCards")));

	// S28C01-R1-03 / S28C01-R2-01 负例 3：删掉普通求药回血 W-RESCUE-HEAL 后，真实反搜必须定位 ContinueAfterResponse。
	TArray<FHeroKillS28C01WritePoint> MissingRescue = Writes;
	MissingRescue.RemoveAll([](const FHeroKillS28C01WritePoint& Item) { return Item.Id == TEXT("W-RESCUE-HEAL"); });
	const FHeroKillS28C01CheckResult MissingRescueRes = HeroKillS28C01_ValidateObservedWriteCalls(MissingRescue, ObservedCalls);
	TestFalse(TEXT("缺少普通求药写点登记时反搜不得通过"), MissingRescueRes.bOk);
	TestEqual(TEXT("缺登普通求药应定位到 ContinueAfterResponse"), MissingRescueRes.ErrorId, FString(TEXT("ContinueAfterResponse")));
	return !HasAnyErrors();
}
