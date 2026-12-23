// 版权与工程归属：HeroKill
// 职责：实现卡牌定义 JSON 段落的两遍解析与校验（唯一 ID 收集、字段校验、响应牌/处理器交叉检查与核心自检）。
// 依赖：HeroKillGameDataReader.h、HeroKillCardDefinition。
// 生命周期边界：纯同步无状态函数，仅写入待发布快照、收集的卡牌 ID 集合与诊断列表。

#include "HeroKillGameDataReader.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"

namespace HeroKillDataLoaderInternal
{
	void ParseCardsSection(
		const TSharedPtr<FJsonObject>& CardsRoot,
		const FString& LogicalPath,
		FHeroKillGameDataSnapshot& OutSnapshot,
		TSet<FString>& OutCollectedCardIds,
		TArray<FHeroKillDataDiagnostic>& Diagnostics)
	{
		const TArray<TSharedPtr<FJsonValue>>* CardsArray = nullptr;
		if (!ReadArrayField(CardsRoot, TEXT("cards"), LogicalPath, TEXT("<root>"), Diagnostics, CardsArray, true))
		{
			return;
		}

		// 第一遍收集全部唯一 cardId，供后续响应牌跨引用校验。
		for (int32 Idx = 0; Idx < CardsArray->Num(); ++Idx)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			const FString EntryTag = FString::Printf(TEXT("cards[%d]"), Idx);
			if (!(*CardsArray)[Idx].IsValid() || (*CardsArray)[Idx]->Type != EJson::Object || !(*CardsArray)[Idx]->TryGetObject(Obj))
			{
				AddDiagnostic(Diagnostics, LogicalPath, EntryTag, TEXT("cards"), TEXT("卡牌条目必须为 JSON 对象"));
				continue;
			}
			FString CardId;
			if (ReadStringField(*Obj, TEXT("cardId"), LogicalPath, EntryTag, Diagnostics, CardId))
			{
				bool bDuplicate = false;
				OutCollectedCardIds.Add(CardId, &bDuplicate);
				if (bDuplicate)
				{
					AddDiagnostic(Diagnostics, LogicalPath, CardId, TEXT("cardId"), TEXT("存在重复的卡牌稳定 ID"));
				}
			}
		}

		// 第二遍逐条解析字段、效果参数与核心校验。
		for (int32 Idx = 0; Idx < CardsArray->Num(); ++Idx)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!(*CardsArray)[Idx].IsValid() || (*CardsArray)[Idx]->Type != EJson::Object || !(*CardsArray)[Idx]->TryGetObject(Obj))
			{
				continue;
			}

			FHeroKillCardDefinition CardDef;
			(*Obj)->TryGetStringField(TEXT("cardId"), CardDef.CardId);
			const FString EntryId = CardDef.CardId.IsEmpty() ? FString::Printf(TEXT("cards[%d]"), Idx) : CardDef.CardId;
			const int32 DiagCountBeforeCard = Diagnostics.Num();

			ReadStringField(*Obj, TEXT("name"), LogicalPath, EntryId, Diagnostics, CardDef.Name);

			FString CategoryStr;
			if (ReadStringField(*Obj, TEXT("category"), LogicalPath, EntryId, Diagnostics, CategoryStr))
			{
				if (!FHeroKillCardDefinition::TryParseCategory(CategoryStr, CardDef.Category))
				{
					AddDiagnostic(Diagnostics, LogicalPath, EntryId, TEXT("category"), FString::Printf(TEXT("非法卡牌主类型 %s"), *CategoryStr));
				}
			}

			ReadStringField(*Obj, TEXT("subCategory"), LogicalPath, EntryId, Diagnostics, CardDef.SubCategory);
			if (ReadStringField(*Obj, TEXT("timing"), LogicalPath, EntryId, Diagnostics, CardDef.Timing)
				&& FHeroKillSkillCapabilityQuery::IsReservedTestTiming(CardDef.Timing))
			{
				AddDiagnostic(Diagnostics, LogicalPath, EntryId, TEXT("timing"), FString::Printf(TEXT("卡牌禁止使用测试保留时机 %s"), *CardDef.Timing));
			}

			const bool bMinTargetsRead = ReadIntField(*Obj, TEXT("minTargets"), LogicalPath, EntryId, Diagnostics, CardDef.MinTargets);
			if (bMinTargetsRead && CardDef.MinTargets < 0)
			{
				AddDiagnostic(Diagnostics, LogicalPath, EntryId, TEXT("minTargets"), FString::Printf(TEXT("目标下限 minTargets(%d) 不得小于 0"), CardDef.MinTargets));
			}

			const bool bMaxTargetsRead = ReadIntField(*Obj, TEXT("maxTargets"), LogicalPath, EntryId, Diagnostics, CardDef.MaxTargets);
			if (bMaxTargetsRead && bMinTargetsRead && CardDef.MaxTargets < CardDef.MinTargets)
			{
				AddDiagnostic(Diagnostics, LogicalPath, EntryId, TEXT("maxTargets"), FString::Printf(TEXT("目标上限 maxTargets(%d) 不得小于 minTargets(%d)"), CardDef.MaxTargets, CardDef.MinTargets));
			}
			else if (bMaxTargetsRead && CardDef.MaxTargets < 0)
			{
				AddDiagnostic(Diagnostics, LogicalPath, EntryId, TEXT("maxTargets"), FString::Printf(TEXT("目标上限 maxTargets(%d) 不得小于 0"), CardDef.MaxTargets));
			}

			if (ReadIntField(*Obj, TEXT("baseDistance"), LogicalPath, EntryId, Diagnostics, CardDef.BaseDistance) && CardDef.BaseDistance < 0)
			{
				AddDiagnostic(Diagnostics, LogicalPath, EntryId, TEXT("baseDistance"), FString::Printf(TEXT("基础距离 baseDistance(%d) 不得小于 0"), CardDef.BaseDistance));
			}

			if (ReadIntField(*Obj, TEXT("limitPerTurn"), LogicalPath, EntryId, Diagnostics, CardDef.LimitPerTurn) && CardDef.LimitPerTurn < 0)
			{
				AddDiagnostic(Diagnostics, LogicalPath, EntryId, TEXT("limitPerTurn"), FString::Printf(TEXT("每回合限次 limitPerTurn(%d) 不得小于 0"), CardDef.LimitPerTurn));
			}

			ReadBoolField(*Obj, TEXT("enabled"), LogicalPath, EntryId, Diagnostics, CardDef.bEnabled);

			if ((*Obj)->HasField(TEXT("grantedSkillId")))
			{
				ReadStringField(*Obj, TEXT("grantedSkillId"), LogicalPath, EntryId, Diagnostics, CardDef.GrantedSkillId, true);
			}

			const TArray<TSharedPtr<FJsonValue>>* RespArray = nullptr;
			if (ReadArrayField(*Obj, TEXT("responseCardIds"), LogicalPath, EntryId, Diagnostics, RespArray))
			{
				for (int32 RespIdx = 0; RespIdx < RespArray->Num(); ++RespIdx)
				{
					FString RespId;
					const TSharedPtr<FJsonValue>& RespVal = (*RespArray)[RespIdx];
					if (!RespVal.IsValid() || RespVal->Type != EJson::String || !RespVal->TryGetString(RespId) || RespId.IsEmpty())
					{
						AddDiagnostic(Diagnostics, LogicalPath, EntryId, FString::Printf(TEXT("responseCardIds[%d]"), RespIdx), TEXT("响应牌 ID 必须为非空字符串"));
						continue;
					}
					if (!OutCollectedCardIds.Contains(RespId))
					{
						AddDiagnostic(Diagnostics, LogicalPath, EntryId, TEXT("responseCardIds"), FString::Printf(TEXT("引用的响应牌 %s 不存在"), *RespId));
						continue;
					}
					CardDef.ResponseCardIds.Add(MoveTemp(RespId));
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* EffectsArray = nullptr;
			if (ReadArrayField(*Obj, TEXT("effects"), LogicalPath, EntryId, Diagnostics, EffectsArray, true))
			{
				for (int32 EffIdx = 0; EffIdx < EffectsArray->Num(); ++EffIdx)
				{
					const TSharedPtr<FJsonObject>* EffObj = nullptr;
					const FString EffField = FString::Printf(TEXT("effects[%d]"), EffIdx);
					if (!(*EffectsArray)[EffIdx].IsValid() || (*EffectsArray)[EffIdx]->Type != EJson::Object || !(*EffectsArray)[EffIdx]->TryGetObject(EffObj))
					{
						AddDiagnostic(Diagnostics, LogicalPath, EntryId, EffField, TEXT("卡牌效果元素必须为 JSON 对象"));
						continue;
					}

					FHeroKillEffectSpec EffectSpec;
					if (ReadStringField(*EffObj, TEXT("handlerId"), LogicalPath, EntryId, Diagnostics, EffectSpec.HandlerId))
					{
						if (FHeroKillSkillCapabilityQuery::IsReservedTestHandlerId(EffectSpec.HandlerId))
						{
							AddDiagnostic(
								Diagnostics,
								LogicalPath,
								EntryId,
								TEXT("handlerId"),
								FString::Printf(TEXT("卡牌效果禁止引用测试保留处理器 %s"), *EffectSpec.HandlerId));
						}
						else if (!OutSnapshot.RegisteredEffectHandlers.Contains(EffectSpec.HandlerId))
						{
							AddDiagnostic(
								Diagnostics,
								LogicalPath,
								EntryId,
								TEXT("handlerId"),
								FString::Printf(TEXT("引用了未知或未注册的效果处理器 %s"), *EffectSpec.HandlerId));
						}
					}

					const TSharedPtr<FJsonValue> ParamsVal = (*EffObj)->TryGetField(TEXT("params"));
					const TSharedPtr<FJsonObject>* ParamsObj = nullptr;
					if (!ParamsVal.IsValid() || ParamsVal->Type != EJson::Object || !ParamsVal->TryGetObject(ParamsObj) || ParamsObj == nullptr || !(*ParamsObj).IsValid())
					{
						AddDiagnostic(Diagnostics, LogicalPath, EntryId, TEXT("params"), TEXT("效果 params 必须为 JSON 对象"));
					}
					else
					{
						ParseEffectParams(*ParamsObj, LogicalPath, EntryId, Diagnostics, EffectSpec.Params);
						// 19B 契约：弃置与转移目标牌当前仅支持 Count == 1。
						if (EffectSpec.HandlerId == TEXT("EFF_DISCARD_TARGET_CARD") || EffectSpec.HandlerId == TEXT("EFF_TRANSFER_TARGET_CARD"))
						{
							const FHeroKillEffectParamValue* CountParam = EffectSpec.Params.Find(TEXT("Count"));
							int32 CountVal = 0;
							if (CountParam == nullptr || !CountParam->TryGetInt(CountVal) || CountVal != 1)
							{
								AddDiagnostic(Diagnostics, LogicalPath, EntryId, TEXT("params.Count"), TEXT("选牌效果的 Count 当前仅支持精确整数 1"));
							}
						}
					}

					CardDef.Effects.Add(MoveTemp(EffectSpec));
				}
			}

			// 若字段级校验已无报错，再复用 HeroKillCore 静态自检作为兜底防线。
			FString CoreCardError;
			if (Diagnostics.Num() == DiagCountBeforeCard)
			{
				if (!CardDef.Validate(CoreCardError))
				{
					AddDiagnostic(Diagnostics, LogicalPath, EntryId, TEXT("<card>"), CoreCardError);
				}
				else if (!OutSnapshot.CardsById.Contains(CardDef.CardId))
				{
					OutSnapshot.CardsById.Add(CardDef.CardId, MoveTemp(CardDef));
				}
			}
		}
	}
}
