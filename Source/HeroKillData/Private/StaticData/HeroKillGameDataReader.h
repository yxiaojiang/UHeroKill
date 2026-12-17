// 版权与工程归属：HeroKill
// 职责：声明 HeroKillData 内部共用的严格 JSON 字段读取、无损整数解析、效果参数解析及各子文件加载入口。
// 依赖：HeroKillGameDataLoader.h、UE Json 与 HeroKillCore 静态定义类型。
// 生命周期边界：仅限 HeroKillData 模块内部实现文件包含，不对外导出。

#pragma once

#include "StaticData/HeroKillGameDataLoader.h"
#include "Dom/JsonObject.h"

namespace HeroKillDataLoaderInternal
{
	/** 向诊断列表追加一条结构化错误记录（文件路径 + 条目 ID + 字段名 + 中文原因）。 */
	void AddDiagnostic(
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		const FString& FilePath,
		const FString& EntryId,
		const FString& FieldName,
		const FString& Reason);

	/** 严格读取必填字符串字段（可选允许空串），类型不符或缺失时记录结构化诊断。 */
	bool ReadStringField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		FString& OutValue,
		bool bAllowEmpty = false);

	/** 基于 JSON 原始数字文本执行无损严格 int32 整数解析。 */
	bool TryParseExactJsonIntegerToInt32(
		const FString& RawNumberText,
		int32& OutValue,
		FString& OutReason);

	/** 共用严格整数校验：要求 JSON 值为 Number 且原始文本精确落入 int32。 */
	bool TryExtractStrictInt32(
		const TSharedPtr<FJsonValue>& Val,
		int32& OutValue,
		FString& OutReason);

	/** 严格读取必填整数字段，拒绝小数、字符串与布尔隐式转换。 */
	bool ReadIntField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		int32& OutValue);

	/** 严格读取必填布尔字段。 */
	bool ReadBoolField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		bool& OutValue);

	/** 严格读取必填数组字段（可选要求非空）。 */
	bool ReadArrayField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		const TArray<TSharedPtr<FJsonValue>>*& OutArray,
		bool bRequireNonEmpty = false);

	/** 读取、反序列化单个 JSON 文件，并校验顶层元数据（formatVersion/contentVersion/dataScope）。 */
	bool LoadAndValidateJsonFile(
		const FString& FullPath,
		const FString& LogicalFilePath,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		TSharedPtr<FJsonObject>& OutRoot,
		int32& OutFormatVersion,
		FString& OutContentVersion,
		FString& OutDataScope);

	/** 将 JSON 效果参数对象解析为纯 C++ 强类型 FHeroKillEffectParamValue 字典。 */
	void ParseEffectParams(
		const TSharedPtr<FJsonObject>& ParamsObj,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		TMap<FString, FHeroKillEffectParamValue>& OutParams);

	/** 解析并校验规则文件（ruleSetId、基础数值与已注册效果处理器白名单）。 */
	void ParseRulesSection(
		const TSharedPtr<FJsonObject>& RulesRoot,
		const FString& LogicalPath,
		FHeroKillGameDataSnapshot& OutSnapshot,
		TArray<FHeroKillDataDiagnostic>& Diagnostics);

	/** 解析并校验卡牌定义文件，并收集唯一 cardId 供牌表跨文件校验使用。 */
	void ParseCardsSection(
		const TSharedPtr<FJsonObject>& CardsRoot,
		const FString& LogicalPath,
		FHeroKillGameDataSnapshot& OutSnapshot,
		TSet<FString>& OutCollectedCardIds,
		TArray<FHeroKillDataDiagnostic>& Diagnostics);

	/** 解析并校验牌表定义文件，展开核对总牌量与花色/点数分布。 */
	void ParseDecksSection(
		const TSharedPtr<FJsonObject>& DecksRoot,
		const FString& LogicalPath,
		const TSet<FString>& CollectedCardIds,
		FHeroKillGameDataSnapshot& OutSnapshot,
		TArray<FHeroKillDataDiagnostic>& Diagnostics);

	/** 解析并校验英雄定义文件。 */
	void LoadHeroDefinitions(
		const FString& HeroesFullPath,
		const FString& LogicalPath,
		const FString& ExpectedContentVersion,
		const FString& ExpectedScope,
		TMap<FString, FHeroKillHeroDefinition>& OutHeroes,
		TArray<FHeroKillDataDiagnostic>& Diagnostics);

	/** 解析并校验技能定义文件。 */
	void LoadSkillDefinitions(
		const FString& SkillsFullPath,
		const FString& LogicalPath,
		const TSet<FString>& KnownHandlers,
		TMap<FString, FHeroKillSkillDefinition>& InOutSkills,
		TArray<FHeroKillDataDiagnostic>& Diagnostics);

	/** 解析主印文件，按批次版本、作用域及英雄和技能表校验；成功写入 OutMainSeals，错误加入 Diagnostics。 */
	void LoadMainSealDefinitions(
		const FString& MainSealsFullPath,
		const FString& LogicalPath,
		const FString& ExpectedContentVersion,
		const FString& ExpectedScope,
		const TMap<FString, FHeroKillHeroDefinition>& Heroes,
		const TMap<FString, FHeroKillSkillDefinition>& Skills,
		TMap<FString, FHeroKillMainSealDefinition>& OutMainSeals,
		TArray<FHeroKillDataDiagnostic>& Diagnostics);

	/** 解析辅印文件，按批次版本、作用域、英雄表、技能表与处理器表校验；成功写入 OutSupportSeals，错误加入 Diagnostics。 */
	void LoadSupportSealDefinitions(
		const FString& SupportSealsFullPath,
		const FString& LogicalPath,
		const FString& ExpectedContentVersion,
		const FString& ExpectedScope,
		const TMap<FString, FHeroKillHeroDefinition>& Heroes,
		const TMap<FString, FHeroKillSkillDefinition>& Skills,
		const TSet<FString>& KnownHandlers,
		TMap<FString, FHeroKillSupportSealDefinition>& OutSupportSeals,
		TArray<FHeroKillDataDiagnostic>& Diagnostics);
}
