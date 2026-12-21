// 版权与工程归属：HeroKill
// 职责：定义养成经济、升星材料（君/臣/民 9 种）、2～50 级双货币升级、1～5 星拆印费、商店直购价与战力差奖励配置模型。
// 依赖：UE Core 与 HeroKillGameDataTypes.h。
// 生命周期边界：值类型只读配置，加载校验失败时旧快照零变更。

#pragma once

#include "CoreMinimal.h"
#include "StaticData/HeroKillGameDataTypes.h"

/** 货币类型。 */
enum class EHeroKillCurrencyType : uint8
{
	Gold = 0,
	Ingot
};

/** 单次货币花费。 */
struct HEROKILLDATA_API FHeroKillCurrencyCost
{
	EHeroKillCurrencyType Currency = EHeroKillCurrencyType::Gold;
	int64 Amount = 0;
};

/** 升星材料单项消耗。 */
struct HEROKILLDATA_API FHeroKillMaterialCost
{
	FString MaterialId;
	int64 Count = 0;
};

/** 升星材料定义（君/臣/民三阵营各 3 种，共 9 种）。 */
struct HEROKILLDATA_API FHeroKillMaterialDefinition
{
	FString MaterialId;
	FString Name;
	FString Faction;
	int32 Tier = 1;
};

/** 英雄升星单档配方（1->2, 2->3, 3->4, 4->5；含对应英雄元神 20/50/120/250 与多项材料）。 */
struct HEROKILLDATA_API FHeroKillHeroStarUpRule
{
	FString Faction;
	int32 FromStar = 1;
	int32 ToStar = 2;
	/** 所需对应英雄元神数量（B23/B440：20 / 50 / 120 / 250）。 */
	int64 RequiredHeroShards = 20;
	/** 所需材料清单（支持多项材料）。 */
	TArray<FHeroKillMaterialCost> RequiredMaterials;
	int64 GoldCost = 0;
};

/** 商店直购价格表（1～3 星金币，4～5 星元宝）。 */
struct HEROKILLDATA_API FHeroKillShopPriceEntry
{
	FString ItemId;
	FString ItemType; // "MainSeal" 或 "SupportSeal"
	int32 Star = 1;
	EHeroKillCurrencyType Currency = EHeroKillCurrencyType::Gold;
	int64 Price = 0;
};

/** 战力差奖励档位（仅胜利发放，败局与两类平局零奖励）。 */
struct HEROKILLDATA_API FHeroKillPowerDiffRewardTier
{
	int32 MinPowerDiff = 0;
	int32 MaxPowerDiff = 0;
	int64 GoldReward = 0;
	int64 IngotReward = 0;
	int64 HeroShardReward = 0;
	FString DropMaterialId;
	int64 DropMaterialCount = 0;
	/** 预固定掉落候选印 ID（为空时该档位无印掉落）。 */
	TArray<FString> CandidateDropSealIds;
};

/** 预固定的单次掉落印条目（配置与终局结算共用唯一值结构）。 */
struct HEROKILLDATA_API FHeroKillPreFixedSealDrop
{
	FString SealId;
	EHeroKillSealCategory Category = EHeroKillSealCategory::Support;
	int32 Star = 1;
	int32 Level = 1;
};

/** 养成经济完整只读配置表。 */
struct HEROKILLDATA_API FHeroKillProgressionConfig
{
	FString ContentVersion;
	TMap<FString, FHeroKillMaterialDefinition> MaterialsById;
	/** 英雄升级费用：键为目标等级 2..50（2..35 金币，36..50 元宝）。 */
	TMap<int32, FHeroKillCurrencyCost> HeroLevelUpCosts;
	/** 辅印升级费用：键为目标等级 2..50（2..35 金币，36..50 元宝）。 */
	TMap<int32, FHeroKillCurrencyCost> SupportLevelUpCosts;
	/** 正常模式按被拆印星级（1..5）收取的元宝拆印费。 */
	TMap<int32, int64> DetachIngotFeesByStar;
	/** 英雄升星规则列表（按 Faction + FromStar 匹配，完整覆盖 君/臣/民 × 1→2..4→5）。 */
	TArray<FHeroKillHeroStarUpRule> HeroStarUpRules;
	/** 商店直购条目（1～3 星金币，4～5 星元宝）。 */
	TMap<FString, FHeroKillShopPriceEntry> ShopPricesByItemId;
	/** 战力差奖励档位。 */
	TArray<FHeroKillPowerDiffRewardTier> PowerDiffRewards;
	/** 经校验的掉印候选目录（键为 SealId，供确定性奖励生成解析类别与星级）。 */
	TMap<FString, FHeroKillPreFixedSealDrop> DropSealCatalogById;
	/** 是否已对照真实主/辅印静态定义表完成整批 JSON 校验（无快照写入时作为受限凭证）。 */
	bool bSealDefinitionsVerified = false;

	/** 从指定 JSON 文本原子解析并严格校验养成经济配置；必须同时传入主/辅印静态定义表，失败时返回诊断列表且不修改 OutConfig。 */
	static bool LoadFromJsonString(
		const FString& JsonText,
		const FString& LogicalPath,
		const TMap<FString, FHeroKillMainSealDefinition>* OptionalMainSeals,
		const TMap<FString, FHeroKillSupportSealDefinition>* OptionalSupportSeals,
		FHeroKillProgressionConfig& OutConfig,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics);

	/** 生成与正式规则一致的内存默认隔离测试配置（含 9 种君/臣/民材料、2～50 级双货币、1～5 星拆印费与 20/50/120/250 元神升星配方）。 */
	static FHeroKillProgressionConfig MakeDefaultConfig();
};
