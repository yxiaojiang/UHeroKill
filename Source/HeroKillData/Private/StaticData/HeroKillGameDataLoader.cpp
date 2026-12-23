// 版权与工程归属：HeroKill
// 职责：协调 GameData 整批原子加载流程（防路径穿越解析、跨文件元数据一致性校验与规则/卡牌/牌表/英雄/技能分段装配）。
// 依赖：HeroKillGameDataReader.h 与各职责拆分解析单元。
// 生命周期边界：纯同步无状态函数，全部子单元零诊断才发布新只读快照，任一失败保持旧快照不动。

#include "StaticData/HeroKillGameDataLoader.h"
#include "HeroKillGameDataReader.h"

FHeroKillDataLoadResult FHeroKillGameDataLoader::LoadAndValidateBatch(
	const FString& GameDataRootDir,
	const FHeroKillDataBatchRequest& Request)
{
	using namespace HeroKillDataLoaderInternal;

	FHeroKillDataLoadResult Result;
	TArray<FHeroKillDataDiagnostic>& Diagnostics = Result.Diagnostics;

	// 1. 先执行全部路径的安全边界解析，阻止任意路径穿越。
	FString RulesFullPath;
	FString CardsFullPath;
	FString DecksFullPath;
	FString HeroesFullPath;
	FString SkillsFullPath;
	FString MainSealsFullPath;
	FString SupportSealsFullPath;
	FHeroKillDataDiagnostic PathDiag;

	const bool bRulesPathOk = FHeroKillGameDataPathResolver::TryResolveSafePath(GameDataRootDir, Request.RulesRelativePath, RulesFullPath, PathDiag);
	if (!bRulesPathOk) { Diagnostics.Add(PathDiag); }

	const bool bCardsPathOk = FHeroKillGameDataPathResolver::TryResolveSafePath(GameDataRootDir, Request.CardsRelativePath, CardsFullPath, PathDiag);
	if (!bCardsPathOk) { Diagnostics.Add(PathDiag); }

	const bool bDecksPathOk = FHeroKillGameDataPathResolver::TryResolveSafePath(GameDataRootDir, Request.DecksRelativePath, DecksFullPath, PathDiag);
	if (!bDecksPathOk) { Diagnostics.Add(PathDiag); }

	const bool bHeroesPathOk = !Request.bLoadHeroes || FHeroKillGameDataPathResolver::TryResolveSafePath(GameDataRootDir, Request.HeroesRelativePath, HeroesFullPath, PathDiag);
	if (!bHeroesPathOk) { Diagnostics.Add(PathDiag); }

	const bool bSkillsPathOk = FHeroKillGameDataPathResolver::TryResolveSafePath(GameDataRootDir, Request.SkillsRelativePath, SkillsFullPath, PathDiag);
	if (!bSkillsPathOk) { Diagnostics.Add(PathDiag); }

	const bool bMainSealsPathOk = !Request.bLoadMainSeals || FHeroKillGameDataPathResolver::TryResolveSafePath(GameDataRootDir, Request.MainSealsRelativePath, MainSealsFullPath, PathDiag);
	if (!bMainSealsPathOk) { Diagnostics.Add(PathDiag); }

	const bool bSupportSealsPathOk = !Request.bLoadSupportSeals || FHeroKillGameDataPathResolver::TryResolveSafePath(GameDataRootDir, Request.SupportSealsRelativePath, SupportSealsFullPath, PathDiag);
	if (!bSupportSealsPathOk) { Diagnostics.Add(PathDiag); }

	if (!bRulesPathOk || !bCardsPathOk || !bDecksPathOk || !bHeroesPathOk || !bSkillsPathOk || !bMainSealsPathOk || !bSupportSealsPathOk)
	{
		return Result;
	}

	// 2. 加载并校验三类核心 JSON 的语法与顶层版本元数据。
	TSharedPtr<FJsonObject> RulesRoot;
	TSharedPtr<FJsonObject> CardsRoot;
	TSharedPtr<FJsonObject> DecksRoot;

	int32 RulesFormat = 0, CardsFormat = 0, DecksFormat = 0;
	FString RulesContentVer, CardsContentVer, DecksContentVer;
	FString RulesScope, CardsScope, DecksScope;

	const bool bRulesLoaded = LoadAndValidateJsonFile(RulesFullPath, Request.RulesRelativePath, Diagnostics, RulesRoot, RulesFormat, RulesContentVer, RulesScope);
	const bool bCardsLoaded = LoadAndValidateJsonFile(CardsFullPath, Request.CardsRelativePath, Diagnostics, CardsRoot, CardsFormat, CardsContentVer, CardsScope);
	const bool bDecksLoaded = LoadAndValidateJsonFile(DecksFullPath, Request.DecksRelativePath, Diagnostics, DecksRoot, DecksFormat, DecksContentVer, DecksScope);

	if (!bRulesLoaded || !bCardsLoaded || !bDecksLoaded)
	{
		return Result;
	}

	// 2.5 跨文件批次元数据一致性校验：严格区分大小写比对 contentVersion 与 dataScope，禁止混批发布。
	if (!CardsContentVer.Equals(RulesContentVer, ESearchCase::CaseSensitive))
	{
		AddDiagnostic(Diagnostics, Request.CardsRelativePath, TEXT("<root>"), TEXT("contentVersion"),
			FString::Printf(TEXT("批次内容版本不一致：卡牌文件为 %s，与规则文件 %s 不匹配"), *CardsContentVer, *RulesContentVer));
	}
	if (!DecksContentVer.Equals(RulesContentVer, ESearchCase::CaseSensitive))
	{
		AddDiagnostic(Diagnostics, Request.DecksRelativePath, TEXT("<root>"), TEXT("contentVersion"),
			FString::Printf(TEXT("批次内容版本不一致：牌表文件为 %s，与规则文件 %s 不匹配"), *DecksContentVer, *RulesContentVer));
	}
	if (!CardsScope.Equals(RulesScope, ESearchCase::CaseSensitive))
	{
		AddDiagnostic(Diagnostics, Request.CardsRelativePath, TEXT("<root>"), TEXT("dataScope"),
			FString::Printf(TEXT("批次数据作用域不一致：卡牌文件为 %s，与规则文件 %s 不匹配"), *CardsScope, *RulesScope));
	}
	if (!DecksScope.Equals(RulesScope, ESearchCase::CaseSensitive))
	{
		AddDiagnostic(Diagnostics, Request.DecksRelativePath, TEXT("<root>"), TEXT("dataScope"),
			FString::Printf(TEXT("批次数据作用域不一致：牌表文件为 %s，与规则文件 %s 不匹配"), *DecksScope, *RulesScope));
	}

	TSharedRef<FHeroKillGameDataSnapshot> Snapshot = MakeShared<FHeroKillGameDataSnapshot>();
	Snapshot->FormatVersion = RulesFormat;
	Snapshot->ContentVersion = RulesContentVer;
	Snapshot->DataScope = RulesScope;

	// 3. 分段解析规则、卡牌、牌表、英雄与技能。
	ParseRulesSection(RulesRoot, Request.RulesRelativePath, *Snapshot, Diagnostics);

	TSet<FString> CollectedCardIds;
	ParseCardsSection(CardsRoot, Request.CardsRelativePath, *Snapshot, CollectedCardIds, Diagnostics);
	ParseDecksSection(DecksRoot, Request.DecksRelativePath, CollectedCardIds, *Snapshot, Diagnostics);

	if (Request.bLoadHeroes)
	{
		LoadHeroDefinitions(
			HeroesFullPath,
			Request.HeroesRelativePath,
			RulesContentVer,
			RulesScope,
			Snapshot->HeroesById,
			Diagnostics);
	}

	LoadSkillDefinitions(
		SkillsFullPath,
		Request.SkillsRelativePath,
		Snapshot->RegisteredEffectHandlers,
		Snapshot->SkillsById,
		Diagnostics);

	// 旧版无印夹具沿用默认请求；自定义路径直接交给读取器报告缺失文件。
	const FHeroKillDataBatchRequest DefaultRequest;
	if (Request.bLoadMainSeals
		&& (!Request.MainSealsRelativePath.Equals(DefaultRequest.MainSealsRelativePath, ESearchCase::CaseSensitive)
			|| FPaths::FileExists(MainSealsFullPath)))
	{
		LoadMainSealDefinitions(
			MainSealsFullPath,
			Request.MainSealsRelativePath,
			RulesContentVer,
			RulesScope,
			Snapshot->HeroesById,
			Snapshot->SkillsById,
			Snapshot->MainSealsById,
			Diagnostics);
	}
	if (Request.bLoadSupportSeals
		&& (!Request.SupportSealsRelativePath.Equals(DefaultRequest.SupportSealsRelativePath, ESearchCase::CaseSensitive)
			|| FPaths::FileExists(SupportSealsFullPath)))
	{
		LoadSupportSealDefinitions(
			SupportSealsFullPath,
			Request.SupportSealsRelativePath,
			RulesContentVer,
			RulesScope,
			Snapshot->HeroesById,
			Snapshot->SkillsById,
			Snapshot->RegisteredEffectHandlers,
			Snapshot->SupportSealsById,
			Diagnostics);
	}

	for (const auto& Entry : Snapshot->CardsById)
	{
		const FHeroKillCardDefinition& Card = Entry.Value;
		if (Card.GrantedSkillId.IsEmpty())
		{
			continue;
		}
		const FHeroKillSkillDefinition* Skill = Snapshot->SkillsById.Find(Card.GrantedSkillId);
		if (Card.Category != EHeroKillCardCategory::Equipment || Skill == nullptr || Skill->SourceCategory != EHeroKillSkillDefSource::Equipment)
		{
			AddDiagnostic(Diagnostics, Request.CardsRelativePath, Card.CardId, TEXT("grantedSkillId"),
				FString::Printf(TEXT("授予的装备技能 %s 缺失或来源类别非法"), *Card.GrantedSkillId));
		}
	}

	// 4. 原子发布：仅当整批零诊断错误时才返回新快照。
	if (Diagnostics.Num() == 0)
	{
		Result.bSuccess = true;
		Result.Snapshot = Snapshot;
	}
	return Result;
}
