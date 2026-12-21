// 版权与工程归属：HeroKill
// 职责：实现养成经济配表的 JSON 严格解析、完整表校验（9 材料/2..50 级双货币/1..5 星拆印费/升星元神材料/商店定义一致/奖励无负值）。
// 依赖：HeroKillProgressionConfig.h 与 UE Json。
// 生命周期边界：解析结果先写入局部 Candidate，零诊断时才整体移动覆盖 OutConfig，保证坏表绝不替换旧配置。

#include "StaticData/HeroKillProgressionConfig.h"

#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace HeroKillProgressionJsonInternal
{
	void AddDiag(
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		const FString& FilePath,
		const FString& EntryId,
		const FString& FieldName,
		const FString& Reason)
	{
		FHeroKillDataDiagnostic& Diag = OutDiagnostics.AddDefaulted_GetRef();
		Diag.FilePath = FilePath;
		Diag.EntryId = EntryId;
		Diag.FieldName = FieldName;
		Diag.Reason = Reason;
	}

	bool IsValidFaction(const FString& Faction)
	{
		return Faction == TEXT("君") || Faction == TEXT("臣") || Faction == TEXT("民");
	}

	bool ParseCurrency(const FString& Text, EHeroKillCurrencyType& OutCurrency)
	{
		if (Text.Equals(TEXT("Gold"), ESearchCase::CaseSensitive))
		{
			OutCurrency = EHeroKillCurrencyType::Gold;
			return true;
		}
		if (Text.Equals(TEXT("Ingot"), ESearchCase::CaseSensitive))
		{
			OutCurrency = EHeroKillCurrencyType::Ingot;
			return true;
		}
		return false;
	}

	/** 严格无损整数读取（拒绝字符串、布尔、小数与超出 IEEE754 精确整数范围的数值）。 */
	bool ReadStrictInt64(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, int64& OutVal)
	{
		if (!Obj.IsValid() || !Obj->HasField(Field)) return false;
		const TSharedPtr<FJsonValue> Val = Obj->TryGetField(Field);
		if (!Val.IsValid() || Val->Type != EJson::Number) return false;
		double D = 0.0;
		if (!Val->TryGetNumber(D)) return false;
		constexpr double MaxExactInt = 9007199254740992.0; // 2^53
		if (!FMath::IsFinite(D) || FMath::FloorToDouble(D) != D || D < -MaxExactInt || D > MaxExactInt) return false;
		OutVal = static_cast<int64>(D);
		return true;
	}

	void ParseLevelCostMap(
		const TSharedPtr<FJsonObject>& Root,
		const TCHAR* FieldName,
		const FString& Path,
		TMap<int32, FHeroKillCurrencyCost>& OutMap,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Root->TryGetArrayField(FieldName, Arr) || Arr == nullptr || Arr->Num() == 0)
		{
			AddDiag(OutDiagnostics, Path, TEXT("<root>"), FieldName, TEXT("升级费用数组缺失或为空"));
			return;
		}
		TSet<int32> SeenLevels;
		for (int32 i = 0; i < Arr->Num(); ++i)
		{
			const FString EntryTag = FString::Printf(TEXT("%s[%d]"), FieldName, i);
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!(*Arr)[i].IsValid() || (*Arr)[i]->Type != EJson::Object || !(*Arr)[i]->TryGetObject(Obj) || Obj == nullptr)
			{
				AddDiag(OutDiagnostics, Path, EntryTag, FieldName, TEXT("升级条目必须为对象"));
				continue;
			}
			int64 TargetLevel = 0;
			int64 Amount = 0;
			FString CurrencyText;
			if (!ReadStrictInt64(*Obj, TEXT("targetLevel"), TargetLevel)
				|| !ReadStrictInt64(*Obj, TEXT("amount"), Amount)
				|| !(*Obj)->TryGetStringField(TEXT("currency"), CurrencyText))
			{
				AddDiag(OutDiagnostics, Path, EntryTag, FieldName, TEXT("缺少合法的严格整数 targetLevel/amount 或 currency"));
				continue;
			}
			if (TargetLevel < 2 || TargetLevel > 50)
			{
				AddDiag(OutDiagnostics, Path, EntryTag, TEXT("targetLevel"), TEXT("升级目标等级必须位于 2..50"));
				continue;
			}
			const int32 Lv = static_cast<int32>(TargetLevel);
			if (SeenLevels.Contains(Lv))
			{
				AddDiag(OutDiagnostics, Path, EntryTag, TEXT("targetLevel"), FString::Printf(TEXT("升级目标等级 %d 重复"), Lv));
				continue;
			}
			SeenLevels.Add(Lv);

			EHeroKillCurrencyType Currency = EHeroKillCurrencyType::Gold;
			if (!ParseCurrency(CurrencyText, Currency))
			{
				AddDiag(OutDiagnostics, Path, EntryTag, TEXT("currency"), TEXT("未知货币类型，仅支持 Gold/Ingot"));
				continue;
			}
			const EHeroKillCurrencyType Expected = (Lv <= 35) ? EHeroKillCurrencyType::Gold : EHeroKillCurrencyType::Ingot;
			if (Currency != Expected)
			{
				AddDiag(OutDiagnostics, Path, EntryTag, TEXT("currency"),
					FString::Printf(TEXT("目标等级 %d 必须使用 %s"), Lv, Expected == EHeroKillCurrencyType::Gold ? TEXT("Gold") : TEXT("Ingot")));
				continue;
			}
			if (Amount <= 0)
			{
				AddDiag(OutDiagnostics, Path, EntryTag, TEXT("amount"), TEXT("升级费用必须大于 0"));
				continue;
			}
			OutMap.Add(Lv, { Currency, Amount });
		}
		for (int32 Lv = 2; Lv <= 50; ++Lv)
		{
			if (!SeenLevels.Contains(Lv))
			{
				AddDiag(OutDiagnostics, Path, TEXT("<root>"), FieldName, FString::Printf(TEXT("升级费用表缺少目标等级 %d"), Lv));
			}
		}
	}
}

bool FHeroKillProgressionConfig::LoadFromJsonString(
	const FString& JsonText,
	const FString& LogicalPath,
	const TMap<FString, FHeroKillMainSealDefinition>* OptionalMainSeals,
	const TMap<FString, FHeroKillSupportSealDefinition>* OptionalSupportSeals,
	FHeroKillProgressionConfig& OutConfig,
	TArray<FHeroKillDataDiagnostic>& OutDiagnostics)
{
	using namespace HeroKillProgressionJsonInternal;

	const int32 StartDiagCount = OutDiagnostics.Num();

	// S27-R1-02：严格加载发布入口必须同时提供真实主/辅印静态定义表，防止无定义依据的非法引用替换旧已验证配置。
	if (OptionalMainSeals == nullptr || OptionalSupportSeals == nullptr)
	{
		AddDiag(OutDiagnostics, LogicalPath, TEXT("<root>"), TEXT("staticSealDefinitions"),
			TEXT("严格经济配表加载必须同时提供真实主印与辅印静态定义表，拒绝在缺少定义依据时替换活动配置"));
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		AddDiag(OutDiagnostics, LogicalPath, TEXT("<root>"), TEXT("<json>"), TEXT("养成经济 JSON 语法解析失败"));
		return false;
	}

	FHeroKillProgressionConfig Candidate;
	Root->TryGetStringField(TEXT("contentVersion"), Candidate.ContentVersion);

	// 1. 解析升星材料（严格校验君/臣/民三阵营 × 1..3 阶共 9 种）
	const TArray<TSharedPtr<FJsonValue>>* Materials = nullptr;
	if (!Root->TryGetArrayField(TEXT("materials"), Materials) || Materials == nullptr || Materials->Num() == 0)
	{
		AddDiag(OutDiagnostics, LogicalPath, TEXT("<root>"), TEXT("materials"), TEXT("materials 数组缺失或为空"));
	}
	else
	{
		TSet<FString> SeenFactionTiers;
		for (int32 i = 0; i < Materials->Num(); ++i)
		{
			const FString EntryTag = FString::Printf(TEXT("materials[%d]"), i);
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!(*Materials)[i].IsValid() || (*Materials)[i]->Type != EJson::Object || !(*Materials)[i]->TryGetObject(Obj) || Obj == nullptr)
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("materials"), TEXT("材料条目必须是对象"));
				continue;
			}
			FHeroKillMaterialDefinition Mat;
			(*Obj)->TryGetStringField(TEXT("materialId"), Mat.MaterialId);
			(*Obj)->TryGetStringField(TEXT("name"), Mat.Name);
			(*Obj)->TryGetStringField(TEXT("faction"), Mat.Faction);
			int64 Tier64 = 0;
			if (!ReadStrictInt64(*Obj, TEXT("tier"), Tier64) || Tier64 < 1 || Tier64 > 3)
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("tier"), TEXT("材料阶数必须为 1..3 的严格整数"));
				continue;
			}
			Mat.Tier = static_cast<int32>(Tier64);
			if (Mat.MaterialId.IsEmpty() || Mat.Name.IsEmpty() || Candidate.MaterialsById.Contains(Mat.MaterialId))
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("materialId"), TEXT("材料 ID 或名称为空，或 ID 重复"));
				continue;
			}
			if (!IsValidFaction(Mat.Faction))
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("faction"), FString::Printf(TEXT("非法材料阵营 %s（仅支持 君/臣/民）"), *Mat.Faction));
				continue;
			}
			const FString Key = FString::Printf(TEXT("%s_%d"), *Mat.Faction, Mat.Tier);
			if (SeenFactionTiers.Contains(Key))
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("tier"), FString::Printf(TEXT("阵营 %s 阶数 %d 材料重复"), *Mat.Faction, Mat.Tier));
				continue;
			}
			SeenFactionTiers.Add(Key);
			Candidate.MaterialsById.Add(Mat.MaterialId, MoveTemp(Mat));
		}
		if (Candidate.MaterialsById.Num() != 9)
		{
			AddDiag(OutDiagnostics, LogicalPath, TEXT("<root>"), TEXT("materials"), FString::Printf(TEXT("必须完整配置君/臣/民 9 种升星材料，当前 %d 种"), Candidate.MaterialsById.Num()));
		}
	}

	// 2. 完整解析 2..50 双货币升级表
	ParseLevelCostMap(Root, TEXT("heroLevelUpCosts"), LogicalPath, Candidate.HeroLevelUpCosts, OutDiagnostics);
	ParseLevelCostMap(Root, TEXT("supportLevelUpCosts"), LogicalPath, Candidate.SupportLevelUpCosts, OutDiagnostics);

	// 3. 完整解析 1..5 星拆印元宝费
	const TArray<TSharedPtr<FJsonValue>>* DetachArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("detachIngotFees"), DetachArr) || DetachArr == nullptr || DetachArr->Num() == 0)
	{
		AddDiag(OutDiagnostics, LogicalPath, TEXT("<root>"), TEXT("detachIngotFees"), TEXT("拆印元宝费数组缺失或为空"));
	}
	else
	{
		for (int32 i = 0; i < DetachArr->Num(); ++i)
		{
			const FString EntryTag = FString::Printf(TEXT("detachIngotFees[%d]"), i);
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!(*DetachArr)[i].IsValid() || (*DetachArr)[i]->Type != EJson::Object || !(*DetachArr)[i]->TryGetObject(Obj) || Obj == nullptr)
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("detachIngotFees"), TEXT("拆印费条目必须是对象"));
				continue;
			}
			int64 Star = 0, Fee = 0;
			if (!ReadStrictInt64(*Obj, TEXT("star"), Star) || !ReadStrictInt64(*Obj, TEXT("ingotFee"), Fee) || Star < 1 || Star > 5 || Fee < 0)
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("detachIngotFees"), TEXT("拆印费 star 必须为 1..5 且 ingotFee >= 0"));
				continue;
			}
			if (Candidate.DetachIngotFeesByStar.Contains(static_cast<int32>(Star)))
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("star"), TEXT("拆印费星级重复"));
				continue;
			}
			Candidate.DetachIngotFeesByStar.Add(static_cast<int32>(Star), Fee);
		}
		for (int32 Star = 1; Star <= 5; ++Star)
		{
			if (!Candidate.DetachIngotFeesByStar.Contains(Star))
			{
				AddDiag(OutDiagnostics, LogicalPath, TEXT("<root>"), TEXT("detachIngotFees"), FString::Printf(TEXT("缺少 %d 星拆印元宝费配置"), Star));
			}
		}
	}

	// 4. 解析升星配方（支持单/多材料与对应英雄元神消耗，拒绝负值与非法星级顺序）
	const TArray<TSharedPtr<FJsonValue>>* StarRules = nullptr;
	if (!Root->TryGetArrayField(TEXT("heroStarUpRules"), StarRules) || StarRules == nullptr || StarRules->Num() == 0)
	{
		AddDiag(OutDiagnostics, LogicalPath, TEXT("<root>"), TEXT("heroStarUpRules"), TEXT("升星规则数组缺失或为空"));
	}
	else
	{
		for (int32 i = 0; i < StarRules->Num(); ++i)
		{
			const FString EntryTag = FString::Printf(TEXT("heroStarUpRules[%d]"), i);
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!(*StarRules)[i].IsValid() || (*StarRules)[i]->Type != EJson::Object || !(*StarRules)[i]->TryGetObject(Obj) || Obj == nullptr)
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("heroStarUpRules"), TEXT("升星规则条目必须是对象"));
				continue;
			}
			FHeroKillHeroStarUpRule Rule;
			int64 FromStar = 0, ToStar = 0;
			if (!ReadStrictInt64(*Obj, TEXT("fromStar"), FromStar)
				|| !ReadStrictInt64(*Obj, TEXT("toStar"), ToStar)
				|| !ReadStrictInt64(*Obj, TEXT("goldCost"), Rule.GoldCost)
				|| FromStar < 1 || FromStar > 4 || ToStar != FromStar + 1 || Rule.GoldCost < 0)
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("heroStarUpRules"), TEXT("升星规则星级顺序非法或 goldCost 为负"));
				continue;
			}
			Rule.FromStar = static_cast<int32>(FromStar);
			Rule.ToStar = static_cast<int32>(ToStar);
			(*Obj)->TryGetStringField(TEXT("faction"), Rule.Faction);
			if (Rule.Faction.IsEmpty() || !IsValidFaction(Rule.Faction))
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("faction"), TEXT("升星规则阵营必须为 君/臣/民，禁止为空或通配"));
				continue;
			}
			// B440：已定升星元神消耗梯度严格为 20 / 50 / 120 / 250。
			static const int64 ExpectedShards[4] = { 20, 50, 120, 250 };
			const int64 ExpectedShardCount = ExpectedShards[Rule.FromStar - 1];
			if ((*Obj)->HasField(TEXT("requiredHeroShards")))
			{
				if (!ReadStrictInt64(*Obj, TEXT("requiredHeroShards"), Rule.RequiredHeroShards)
					|| Rule.RequiredHeroShards != ExpectedShardCount)
				{
					AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("requiredHeroShards"),
						FString::Printf(TEXT("%d→%d 星升星所需元神必须严格为 %lld"), Rule.FromStar, Rule.ToStar, ExpectedShardCount));
					continue;
				}
			}
			else
			{
				Rule.RequiredHeroShards = ExpectedShardCount;
			}

			TSet<FString> SeenRuleMaterials;
			auto ValidateAndAddMaterial = [&](const FHeroKillMaterialCost& Cost, const TCHAR* FieldName) -> bool
			{
				if (Cost.MaterialId.IsEmpty() || Cost.Count <= 0 || !Candidate.MaterialsById.Contains(Cost.MaterialId))
				{
					AddDiag(OutDiagnostics, LogicalPath, EntryTag, FieldName, TEXT("升星材料 ID 未知或数量 <= 0"));
					return false;
				}
				if (SeenRuleMaterials.Contains(Cost.MaterialId))
				{
					AddDiag(OutDiagnostics, LogicalPath, EntryTag, FieldName, FString::Printf(TEXT("升星配方存在重复材料 ID %s"), *Cost.MaterialId));
					return false;
				}
				if (Candidate.MaterialsById.FindChecked(Cost.MaterialId).Faction != Rule.Faction)
				{
					AddDiag(OutDiagnostics, LogicalPath, EntryTag, FieldName, TEXT("升星材料阵营与配方阵营不一致"));
					return false;
				}
				SeenRuleMaterials.Add(Cost.MaterialId);
				Rule.RequiredMaterials.Add(Cost);
				return true;
			};

			const bool bHasMatArrayField = (*Obj)->HasField(TEXT("requiredMaterials"));
			const bool bHasSingleMatField = (*Obj)->HasField(TEXT("requiredMaterialId")) || (*Obj)->HasField(TEXT("requiredMaterialCount"));
			if (bHasMatArrayField && bHasSingleMatField)
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("requiredMaterials"), TEXT("禁止同时混用 requiredMaterials 与兼容单材料字段"));
				continue;
			}
			if (bHasMatArrayField)
			{
				const TArray<TSharedPtr<FJsonValue>>* MatArr = nullptr;
				if (!(*Obj)->TryGetArrayField(TEXT("requiredMaterials"), MatArr) || MatArr == nullptr)
				{
					AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("requiredMaterials"), TEXT("requiredMaterials 字段必须为数组"));
					continue;
				}
				for (int32 m = 0; m < MatArr->Num(); ++m)
				{
					const TSharedPtr<FJsonObject>* MObj = nullptr;
					if (!(*MatArr)[m].IsValid() || (*MatArr)[m]->Type != EJson::Object || !(*MatArr)[m]->TryGetObject(MObj) || MObj == nullptr)
					{
						AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("requiredMaterials"), TEXT("升星材料项必须是对象"));
						continue;
					}
					FHeroKillMaterialCost Cost;
					(*MObj)->TryGetStringField(TEXT("materialId"), Cost.MaterialId);
					if (!ReadStrictInt64(*MObj, TEXT("count"), Cost.Count))
					{
						AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("requiredMaterials"), TEXT("升星材料 count 必须为严格整数"));
						continue;
					}
					ValidateAndAddMaterial(Cost, TEXT("requiredMaterials"));
				}
			}
			else if (bHasSingleMatField)
			{
				FHeroKillMaterialCost Cost;
				(*Obj)->TryGetStringField(TEXT("requiredMaterialId"), Cost.MaterialId);
				if (!ReadStrictInt64(*Obj, TEXT("requiredMaterialCount"), Cost.Count))
				{
					AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("requiredMaterialId"), TEXT("兼容单材料字段缺少合法严格整数 requiredMaterialCount"));
					continue;
				}
				ValidateAndAddMaterial(Cost, TEXT("requiredMaterialId"));
			}

			if (Rule.RequiredMaterials.IsEmpty())
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("requiredMaterials"), TEXT("升星规则必须至少包含一种材料"));
				continue;
			}
			const bool bDupRule = Candidate.HeroStarUpRules.ContainsByPredicate([&Rule](const FHeroKillHeroStarUpRule& Existing)
			{
				return Existing.Faction == Rule.Faction && Existing.FromStar == Rule.FromStar;
			});
			if (bDupRule)
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("heroStarUpRules"), TEXT("存在重复的阵营×星级升星规则"));
				continue;
			}
			Candidate.HeroStarUpRules.Add(MoveTemp(Rule));
		}

		// 强校验君/臣/民 × 1→2..4→5 完整 12 条升星配方齐全。
		static const TCHAR* AllFactions[3] = { TEXT("君"), TEXT("臣"), TEXT("民") };
		for (const TCHAR* FactionName : AllFactions)
		{
			for (int32 FromStar = 1; FromStar <= 4; ++FromStar)
			{
				const bool bHasRecipe = Candidate.HeroStarUpRules.ContainsByPredicate([&](const FHeroKillHeroStarUpRule& R)
				{
					return R.Faction == FactionName && R.FromStar == FromStar && R.ToStar == FromStar + 1;
				});
				if (!bHasRecipe)
				{
					AddDiag(OutDiagnostics, LogicalPath, TEXT("<root>"), TEXT("heroStarUpRules"),
						FString::Printf(TEXT("缺少阵营 %s %d→%d 星升星配方"), FactionName, FromStar, FromStar + 1));
				}
			}
		}
	}

	// 5. 解析商店价格表（1～3 星金币 / 4～5 星元宝，严格校验 itemType、引用、原生专属排除与定义星级一致）
	const TArray<TSharedPtr<FJsonValue>>* ShopArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("shopPrices"), ShopArr) || ShopArr == nullptr || ShopArr->Num() == 0)
	{
		AddDiag(OutDiagnostics, LogicalPath, TEXT("<root>"), TEXT("shopPrices"), TEXT("商店价格数组缺失或为空"));
	}
	else
	{
		for (int32 i = 0; i < ShopArr->Num(); ++i)
		{
			const FString EntryTag = FString::Printf(TEXT("shopPrices[%d]"), i);
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!(*ShopArr)[i].IsValid() || (*ShopArr)[i]->Type != EJson::Object || !(*ShopArr)[i]->TryGetObject(Obj) || Obj == nullptr)
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("shopPrices"), TEXT("商店条目必须是对象"));
				continue;
			}
			FHeroKillShopPriceEntry Entry;
			int64 Star = 0;
			FString CurrencyText;
			(*Obj)->TryGetStringField(TEXT("itemId"), Entry.ItemId);
			(*Obj)->TryGetStringField(TEXT("itemType"), Entry.ItemType);
			if (!ReadStrictInt64(*Obj, TEXT("star"), Star) || !ReadStrictInt64(*Obj, TEXT("price"), Entry.Price)
				|| !(*Obj)->TryGetStringField(TEXT("currency"), CurrencyText)
				|| Entry.ItemId.IsEmpty() || Star < 1 || Star > 5 || Entry.Price <= 0
				|| !ParseCurrency(CurrencyText, Entry.Currency))
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("shopPrices"), TEXT("商店商品条目字段非法或缺失"));
				continue;
			}
			Entry.Star = static_cast<int32>(Star);
			if (Entry.ItemType != TEXT("MainSeal") && Entry.ItemType != TEXT("SupportSeal"))
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("itemType"), FString::Printf(TEXT("非法商品类型 %s"), *Entry.ItemType));
				continue;
			}
			const EHeroKillCurrencyType Expected = (Entry.Star <= 3) ? EHeroKillCurrencyType::Gold : EHeroKillCurrencyType::Ingot;
			if (Entry.Currency != Expected)
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("currency"), TEXT("商店定价违反 1～3 星金币 / 4～5 星元宝契约"));
				continue;
			}
			if (Entry.ItemType == TEXT("MainSeal") && OptionalMainSeals != nullptr)
			{
				const FHeroKillMainSealDefinition* Def = OptionalMainSeals->Find(Entry.ItemId);
				if (Def == nullptr || !Def->bEnabled)
				{
					AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("itemId"), TEXT("商店引用了未知或已禁用的主印"));
					continue;
				}
				if (Def->bInnateExclusive)
				{
					AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("itemId"), TEXT("商店禁止上架原生专属主印"));
					continue;
				}
				if (Def->Star < 1 || Def->Star > 5 || Def->Star != Entry.Star)
				{
					AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("star"), TEXT("商店主印星级与定义不一致"));
					continue;
				}
			}
			if (Entry.ItemType == TEXT("SupportSeal") && OptionalSupportSeals != nullptr)
			{
				const FHeroKillSupportSealDefinition* Def = OptionalSupportSeals->Find(Entry.ItemId);
				if (Def == nullptr || !Def->bEnabled)
				{
					AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("itemId"), TEXT("商店引用了未知或已禁用的辅印"));
					continue;
				}
				if (Def->Star < 1 || Def->Star > 5 || Def->Star != Entry.Star)
				{
					AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("star"), TEXT("商店辅印星级与定义不一致"));
					continue;
				}
			}
			if (Candidate.ShopPricesByItemId.Contains(Entry.ItemId))
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("itemId"), TEXT("商店商品 ID 重复"));
				continue;
			}
			Candidate.ShopPricesByItemId.Add(Entry.ItemId, MoveTemp(Entry));
		}
	}

	// 6. 解析战力差奖励表（非空、范围不越界、无重叠档位）
	const TArray<TSharedPtr<FJsonValue>>* RewardArr = nullptr;
	if (!Root->TryGetArrayField(TEXT("powerDiffRewards"), RewardArr) || RewardArr == nullptr || RewardArr->Num() == 0)
	{
		AddDiag(OutDiagnostics, LogicalPath, TEXT("<root>"), TEXT("powerDiffRewards"), TEXT("战力差奖励数组缺失或为空"));
	}
	else
	{
		for (int32 i = 0; i < RewardArr->Num(); ++i)
		{
			const FString EntryTag = FString::Printf(TEXT("powerDiffRewards[%d]"), i);
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!(*RewardArr)[i].IsValid() || (*RewardArr)[i]->Type != EJson::Object || !(*RewardArr)[i]->TryGetObject(Obj) || Obj == nullptr)
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("powerDiffRewards"), TEXT("奖励档位必须是对象"));
				continue;
			}
			FHeroKillPowerDiffRewardTier Tier;
			int64 MinP = 0, MaxP = 0;
			if (!ReadStrictInt64(*Obj, TEXT("minPowerDiff"), MinP)
				|| !ReadStrictInt64(*Obj, TEXT("maxPowerDiff"), MaxP)
				|| !ReadStrictInt64(*Obj, TEXT("goldReward"), Tier.GoldReward)
				|| !ReadStrictInt64(*Obj, TEXT("ingotReward"), Tier.IngotReward)
				|| !ReadStrictInt64(*Obj, TEXT("heroShardReward"), Tier.HeroShardReward)
				|| MinP < MIN_int32 || MaxP > MAX_int32
				|| MinP > MaxP || Tier.GoldReward < 0 || Tier.IngotReward < 0 || Tier.HeroShardReward < 0)
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("powerDiffRewards"), TEXT("奖励档位范围非法、越界或存在负数奖励"));
				continue;
			}
			Tier.MinPowerDiff = static_cast<int32>(MinP);
			Tier.MaxPowerDiff = static_cast<int32>(MaxP);
			const bool bOverlap = Candidate.PowerDiffRewards.ContainsByPredicate([&Tier](const FHeroKillPowerDiffRewardTier& Existing)
			{
				return !(Tier.MaxPowerDiff < Existing.MinPowerDiff || Tier.MinPowerDiff > Existing.MaxPowerDiff);
			});
			if (bOverlap)
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("powerDiffRewards"), TEXT("战力差奖励档位存在重叠或重复"));
				continue;
			}
			(*Obj)->TryGetStringField(TEXT("dropMaterialId"), Tier.DropMaterialId);
			if ((*Obj)->HasField(TEXT("dropMaterialCount")))
			{
				if (!ReadStrictInt64(*Obj, TEXT("dropMaterialCount"), Tier.DropMaterialCount) || Tier.DropMaterialCount < 0)
				{
					AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("dropMaterialCount"), TEXT("掉落材料数量必须为非负严格整数"));
					continue;
				}
			}
			if (!Tier.DropMaterialId.IsEmpty() && !Candidate.MaterialsById.Contains(Tier.DropMaterialId))
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("dropMaterialId"),
					FString::Printf(TEXT("奖励档位引用了未知材料 %s"), *Tier.DropMaterialId));
				continue;
			}
			if (!Tier.DropMaterialId.IsEmpty() && Tier.DropMaterialCount <= 0)
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("dropMaterialCount"), TEXT("指定了掉落材料 ID 时数量必须大于 0"));
				continue;
			}
			if (Tier.DropMaterialId.IsEmpty() && Tier.DropMaterialCount > 0)
			{
				AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("dropMaterialId"), TEXT("掉落材料数量 > 0 时 dropMaterialId 不得为空"));
				continue;
			}

			// S27-R1-05：解析并严格校验 candidateDropSealIds（空数组表示该档位显式无掉印）。
			if ((*Obj)->HasField(TEXT("candidateDropSealIds")))
			{
				const TArray<TSharedPtr<FJsonValue>>* DropArr = nullptr;
				if (!(*Obj)->TryGetArrayField(TEXT("candidateDropSealIds"), DropArr) || DropArr == nullptr)
				{
					AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("candidateDropSealIds"), TEXT("candidateDropSealIds 必须为字符串数组"));
					continue;
				}
				TSet<FString> SeenDrops;
				for (int32 d = 0; d < DropArr->Num(); ++d)
				{
					FString DropSealId;
					if (!(*DropArr)[d].IsValid() || (*DropArr)[d]->Type != EJson::String
						|| !(*DropArr)[d]->TryGetString(DropSealId) || DropSealId.IsEmpty())
					{
						AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("candidateDropSealIds"), TEXT("掉印候选 ID 必须为非空字符串"));
						continue;
					}
					if (SeenDrops.Contains(DropSealId))
					{
						AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("candidateDropSealIds"),
							FString::Printf(TEXT("掉印候选 ID %s 重复"), *DropSealId));
						continue;
					}
					SeenDrops.Add(DropSealId);

					FHeroKillPreFixedSealDrop ResolvedDrop;
					if (OptionalMainSeals != nullptr || OptionalSupportSeals != nullptr)
					{
						const FHeroKillMainSealDefinition* MainDef = OptionalMainSeals != nullptr ? OptionalMainSeals->Find(DropSealId) : nullptr;
						const FHeroKillSupportSealDefinition* SupDef = OptionalSupportSeals != nullptr ? OptionalSupportSeals->Find(DropSealId) : nullptr;
						if ((MainDef != nullptr) == (SupDef != nullptr))
						{
							AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("candidateDropSealIds"),
								FString::Printf(TEXT("掉印候选 %s 未找到或同时存在于主/辅印定义表"), *DropSealId));
							continue;
						}
						if (MainDef != nullptr)
						{
							if (!MainDef->bEnabled || MainDef->bInnateExclusive || MainDef->Star < 1 || MainDef->Star > 5)
							{
								AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("candidateDropSealIds"),
									FString::Printf(TEXT("主印掉印候选 %s 已禁用、为原生专属或星级越界"), *DropSealId));
								continue;
							}
							ResolvedDrop = { MainDef->SealId, EHeroKillSealCategory::Main, MainDef->Star, 1 };
						}
						else
						{
							if (!SupDef->bEnabled || SupDef->Star < 1 || SupDef->Star > 5)
							{
								AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("candidateDropSealIds"),
									FString::Printf(TEXT("辅印掉印候选 %s 已禁用或星级越界"), *DropSealId));
								continue;
							}
							ResolvedDrop = { SupDef->SealId, EHeroKillSealCategory::Support, SupDef->Star, 1 };
						}
						if (const FHeroKillShopPriceEntry* ShopMatch = Candidate.ShopPricesByItemId.Find(DropSealId))
						{
							const FString ExpectedType = (ResolvedDrop.Category == EHeroKillSealCategory::Main) ? TEXT("MainSeal") : TEXT("SupportSeal");
							if (ShopMatch->ItemType != ExpectedType || ShopMatch->Star != ResolvedDrop.Star)
							{
								AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("candidateDropSealIds"),
									FString::Printf(TEXT("掉印候选 %s 与商店定义类别或星级不一致"), *DropSealId));
								continue;
							}
						}
					}
					else
					{
						const FHeroKillShopPriceEntry* ShopMatch = Candidate.ShopPricesByItemId.Find(DropSealId);
						if (ShopMatch == nullptr)
						{
							AddDiag(OutDiagnostics, LogicalPath, EntryTag, TEXT("candidateDropSealIds"),
								FString::Printf(TEXT("未传入静态定义表且商店配置中找不到掉印候选 %s"), *DropSealId));
							continue;
						}
						const EHeroKillSealCategory Cat = (ShopMatch->ItemType == TEXT("MainSeal"))
							? EHeroKillSealCategory::Main
							: EHeroKillSealCategory::Support;
						ResolvedDrop = { ShopMatch->ItemId, Cat, ShopMatch->Star, 1 };
					}
					Candidate.DropSealCatalogById.Add(ResolvedDrop.SealId, ResolvedDrop);
					Tier.CandidateDropSealIds.Add(MoveTemp(DropSealId));
				}
			}
			Candidate.PowerDiffRewards.Add(MoveTemp(Tier));
		}
	}

	if (OutDiagnostics.Num() > StartDiagCount)
	{
		return false;
	}
	Candidate.bSealDefinitionsVerified = true;
	OutConfig = MoveTemp(Candidate);
	return true;
}

FHeroKillProgressionConfig FHeroKillProgressionConfig::MakeDefaultConfig()
{
	FHeroKillProgressionConfig Config;
	Config.ContentVersion = TEXT("0.2.0-progression-default");

	const TCHAR* Factions[] = { TEXT("君"), TEXT("臣"), TEXT("民") };
	const TCHAR* FactionCodes[] = { TEXT("JUN"), TEXT("CHEN"), TEXT("MIN") };
	for (int32 f = 0; f < 3; ++f)
	{
		for (int32 Tier = 1; Tier <= 3; ++Tier)
		{
			FHeroKillMaterialDefinition Mat;
			Mat.MaterialId = FString::Printf(TEXT("MAT_%s_T%d"), FactionCodes[f], Tier);
			Mat.Name = FString::Printf(TEXT("%s印精魄%d阶"), Factions[f], Tier);
			Mat.Faction = Factions[f];
			Mat.Tier = Tier;
			Config.MaterialsById.Add(Mat.MaterialId, MoveTemp(Mat));
		}
	}

	for (int32 Level = 2; Level <= 50; ++Level)
	{
		const bool bUseGold = (Level <= 35);
		const FHeroKillCurrencyCost Cost{
			bUseGold ? EHeroKillCurrencyType::Gold : EHeroKillCurrencyType::Ingot,
			bUseGold ? static_cast<int64>(Level * 50) : static_cast<int64>((Level - 34) * 20)
		};
		Config.HeroLevelUpCosts.Add(Level, Cost);
		Config.SupportLevelUpCosts.Add(Level, { Cost.Currency, Cost.Amount / 2 + 10 });
	}

	Config.DetachIngotFeesByStar.Add(1, 10);
	Config.DetachIngotFeesByStar.Add(2, 20);
	Config.DetachIngotFeesByStar.Add(3, 40);
	Config.DetachIngotFeesByStar.Add(4, 80);
	Config.DetachIngotFeesByStar.Add(5, 150);

	// 升星配方（B23/B440：元神 20/50/120/250 + 对应阵营材料 + 金币）
	static const int64 Shards[4] = { 20, 50, 120, 250 };
	static const int64 GoldCosts[4] = { 100, 200, 500, 1000 };
	static const int32 MatTiers[4] = { 1, 1, 2, 3 };
	static const int64 MatCounts[4] = { 2, 4, 4, 6 };
	for (int32 f = 0; f < 3; ++f)
	{
		for (int32 s = 0; s < 4; ++s)
		{
			FHeroKillHeroStarUpRule Rule;
			Rule.Faction = Factions[f];
			Rule.FromStar = s + 1;
			Rule.ToStar = s + 2;
			Rule.RequiredHeroShards = Shards[s];
			Rule.GoldCost = GoldCosts[s];
			Rule.RequiredMaterials.Add({ FString::Printf(TEXT("MAT_%s_T%d"), FactionCodes[f], MatTiers[s]), MatCounts[s] });
			Config.HeroStarUpRules.Add(MoveTemp(Rule));
		}
	}

	Config.PowerDiffRewards.Add({ -10000, 100, 100, 10, 5, TEXT("MAT_JUN_T1"), 1 });
	Config.PowerDiffRewards.Add({ 101, 100000, 200, 25, 10, TEXT("MAT_JUN_T2"), 2 });
	return Config;
}
