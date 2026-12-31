// 版权与工程归属：HeroKill
// 职责：定义 HeroKillData 静态数据加载批次请求、结构化诊断条目、牌表展开分布摘要与只读快照模型。
// 依赖：UE Core 与 HeroKillCore（卡牌与牌表静态纯 C++ 模型）。
// 生命周期边界：值类型或不可变只读快照（TSharedPtr<const FHeroKillGameDataSnapshot>），整批通过后原子替换。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillCardAttributes.h"
#include "Cards/HeroKillCardDefinition.h"
#include "Decks/HeroKillDeckDefinition.h"
#include "Heroes/HeroKillHeroDefinition.h"
#include "Skills/HeroKillSkillDefinition.h"
#include "Seals/HeroKillSealDefinition.h"

/**
 * 结构化静态数据校验诊断条目。
 * 职责：精确定位任意加载或校验失败的「文件路径 + 条目 ID + 字段名 + 失败原因」。
 */
struct HEROKILLDATA_API FHeroKillDataDiagnostic
{
	/** 出错文件的路径（相对路径或规范化完整路径）。 */
	FString FilePath;

	/** 出错条目稳定 ID（顶层或文件级错误使用 <root>）。 */
	FString EntryId;

	/** 出错字段名称（文件级错误使用 <file> 或 <json>）。 */
	FString FieldName;

	/** 面向开发者与测试断言的中文失败原因说明。 */
	FString Reason;
};

/**
 * 静态数据批次加载请求。
 * 职责：指定相对于 GameData 根目录的规则、卡牌与牌表 JSON 相对路径。
 */
struct HEROKILLDATA_API FHeroKillDataBatchRequest
{
	/** 规则与效果处理器注册表 JSON 相对路径。 */
	FString RulesRelativePath = TEXT("Rules/demo_rules.json");

	/** 卡牌静态定义 JSON 相对路径。 */
	FString CardsRelativePath = TEXT("Cards/demo_cards.json");

	/** 牌表分布 JSON 相对路径。 */
	FString DecksRelativePath = TEXT("Decks/demo_deck.json");

	/** 英雄定义 JSON 相对路径。默认指向冻结的 Step 02 演示文件。 */
	FString HeroesRelativePath = TEXT("Heroes/demo_heroes.json");

	/** 技能定义 JSON 相对路径。默认指向冻结的 Step 02 演示文件。 */
	FString SkillsRelativePath = TEXT("Skills/demo_skills.json");

	/** 主印定义 JSON 相对路径。 */
	FString MainSealsRelativePath = TEXT("Seals/Main/demo_main_seals.json");

	/** 辅印定义 JSON 相对路径。 */
	FString SupportSealsRelativePath = TEXT("Seals/Support/demo_support_seals.json");

	/** 是否加载英雄定义文件（默认 true；分步增量加载正式牌库时可显式置 false）。 */
	bool bLoadHeroes = true;

	/** 是否加载主印定义文件（默认 true）。 */
	bool bLoadMainSeals = true;

	/** 是否加载辅印定义文件（默认 true）。 */
	bool bLoadSupportSeals = true;
};

/**
 * 牌表按份数展开后的牌量与花色/点数分布核对摘要。
 * 职责：记录展开总牌数及四花色、1..13 点数各自的实体牌张数分布，供上层与测试核验。
 */
struct HEROKILLDATA_API FHeroKillDeckDistributionSummary
{
	/** 对应牌表的稳定 ID。 */
	FString DeckId;

	/** 按份数展开后的实体牌总张数。 */
	int32 TotalExpandedCards = 0;

	/** 各具体花色对应的展开牌数分布。 */
	TMap<EHeroKillCardSuit, int32> SuitCounts;

	/** 1..13 各实体点数对应的展开牌数分布。 */
	TMap<int32, int32> RankCounts;
};

/**
 * 整批原子校验通过后生成的只读静态数据快照。
 * 职责：承载已校验通过的规则元数据、效果处理器白名单、卡牌定义表、牌表定义表与展开分布摘要。
 * 生命周期边界：构造完成后以 const 共享指针发布，后续对局仅只读访问，绝不原地修改。
 */
struct HEROKILLDATA_API FHeroKillGameDataSnapshot
{
	/** 数据格式版本号（当前冻结为 1）。 */
	int32 FormatVersion = 0;

	/** 内容快照版本号（如 0.1.0-demo）。 */
	FString ContentVersion;

	/** 数据作用域（DEMO 或 OFFICIAL）。 */
	FString DataScope;

	/** 规则集稳定 ID。 */
	FString RuleSetId;

	/** 开局每位张数，来自规则 JSON 的 initialHandSize。 */
	int32 InitialHandSize = 0;

	/** 每回合摸牌张数，来自规则 JSON 的 drawPerTurn。 */
	int32 DrawPerTurn = 0;

	/**
	 * 轮末满轮平局的轮数上限。来自规则 JSON 的 maxRounds。
	 * 字段缺失时用计划默认值 200，不把旧演示文件判失败。
	 */
	int32 MaxRounds = 200;

	/**
	 * 单次操作可派发的事件上限。来自规则 JSON 的 eventStackBudget。
	 * 字段缺失时用计划默认值 256，不把旧演示文件判失败。
	 */
	int32 EventStackBudget = 256;

	/** 已注册的合法效果处理器 ID 集合。 */
	TSet<FString> RegisteredEffectHandlers;

	/** 卡牌静态定义字典（按 CardId 索引）。 */
	TMap<FString, FHeroKillCardDefinition> CardsById;

	/** 牌表静态定义字典（按 DeckId 索引）。 */
	TMap<FString, FHeroKillDeckDefinition> DecksById;

	/** 牌表按份数展开后的分布核对摘要字典（按 DeckId 索引）。 */
	TMap<FString, FHeroKillDeckDistributionSummary> DeckSummariesById;

	/** 英雄定义字典（按 HeroId 索引）。进入对局前由调用方再深拷贝。 */
	TMap<FString, FHeroKillHeroDefinition> HeroesById;

	/** 技能定义字典（按 SkillId 索引）。校验失败时整批不发布。 */
	TMap<FString, FHeroKillSkillDefinition> SkillsById;

	/** 主印定义字典（按 SealId 索引）。 */
	TMap<FString, FHeroKillMainSealDefinition> MainSealsById;

	/** 辅印定义字典（按 SealId 索引）。 */
	TMap<FString, FHeroKillSupportSealDefinition> SupportSealsById;
};

/**
 * 单次批次加载与校验的完整返回结果。
 * 职责：同时返回成功标志、不可变快照指针（仅成功时有效）及全部结构化诊断条目。
 */
struct HEROKILLDATA_API FHeroKillDataLoadResult
{
	/** 仅当整批全部文件通过解析与跨文件原子校验时为 true。 */
	bool bSuccess = false;

	/** 新生成的只读数据快照（失败时为空指针）。 */
	TSharedPtr<const FHeroKillGameDataSnapshot> Snapshot;

	/** 失败时收集到的结构化诊断列表（成功时为空）。 */
	TArray<FHeroKillDataDiagnostic> Diagnostics;
};
