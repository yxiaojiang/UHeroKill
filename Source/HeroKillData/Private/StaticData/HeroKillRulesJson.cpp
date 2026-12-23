// 版权与工程归属：HeroKill
// 职责：实现规则集 JSON 段落的解析与校验（含开局手牌、摸牌数、最大轮数、事件预算与已注册效果处理器白名单）。
// 依赖：HeroKillGameDataReader.h。
// 生命周期边界：纯同步无状态函数，仅写入待发布快照与诊断列表。

#include "HeroKillGameDataReader.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"

namespace HeroKillDataLoaderInternal
{
	void ParseRulesSection(
		const TSharedPtr<FJsonObject>& RulesRoot,
		const FString& LogicalPath,
		FHeroKillGameDataSnapshot& OutSnapshot,
		TArray<FHeroKillDataDiagnostic>& Diagnostics)
	{
		ReadStringField(RulesRoot, TEXT("ruleSetId"), LogicalPath, TEXT("<root>"), Diagnostics, OutSnapshot.RuleSetId);
		if (ReadIntField(RulesRoot, TEXT("initialHandSize"), LogicalPath, TEXT("<root>"), Diagnostics, OutSnapshot.InitialHandSize)
			&& OutSnapshot.InitialHandSize <= 0)
		{
			AddDiagnostic(Diagnostics, LogicalPath, TEXT("<root>"), TEXT("initialHandSize"), TEXT("开局手牌张数必须大于 0"));
		}
		if (ReadIntField(RulesRoot, TEXT("drawPerTurn"), LogicalPath, TEXT("<root>"), Diagnostics, OutSnapshot.DrawPerTurn)
			&& OutSnapshot.DrawPerTurn <= 0)
		{
			AddDiagnostic(Diagnostics, LogicalPath, TEXT("<root>"), TEXT("drawPerTurn"), TEXT("每回合摸牌张数必须大于 0"));
		}
		OutSnapshot.MaxRounds = 200;
		OutSnapshot.EventStackBudget = 256;
		if (RulesRoot->HasField(TEXT("maxRounds")))
		{
			int32 MaxRounds = 0;
			if (ReadIntField(RulesRoot, TEXT("maxRounds"), LogicalPath, TEXT("<root>"), Diagnostics, MaxRounds) && MaxRounds <= 0)
			{
				AddDiagnostic(Diagnostics, LogicalPath, TEXT("<root>"), TEXT("maxRounds"), TEXT("最大轮数必须为正整数"));
			}
			else if (MaxRounds > 0)
			{
				OutSnapshot.MaxRounds = MaxRounds;
			}
		}
		if (RulesRoot->HasField(TEXT("eventStackBudget")))
		{
			int32 Budget = 0;
			if (ReadIntField(RulesRoot, TEXT("eventStackBudget"), LogicalPath, TEXT("<root>"), Diagnostics, Budget) && Budget <= 0)
			{
				AddDiagnostic(Diagnostics, LogicalPath, TEXT("<root>"), TEXT("eventStackBudget"), TEXT("事件预算必须为正整数"));
			}
			else if (Budget > 0)
			{
				OutSnapshot.EventStackBudget = Budget;
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* HandlersArray = nullptr;
		if (ReadArrayField(RulesRoot, TEXT("effectHandlers"), LogicalPath, TEXT("<root>"), Diagnostics, HandlersArray, true))
		{
			for (int32 Idx = 0; Idx < HandlersArray->Num(); ++Idx)
			{
				const TSharedPtr<FJsonObject>* Obj = nullptr;
				const FString EntryTag = FString::Printf(TEXT("effectHandlers[%d]"), Idx);
				if (!(*HandlersArray)[Idx].IsValid() || (*HandlersArray)[Idx]->Type != EJson::Object || !(*HandlersArray)[Idx]->TryGetObject(Obj))
				{
					AddDiagnostic(Diagnostics, LogicalPath, EntryTag, TEXT("effectHandlers"), TEXT("效果处理器条目必须为 JSON 对象"));
					continue;
				}
				FString HandlerId;
				if (ReadStringField(*Obj, TEXT("handlerId"), LogicalPath, EntryTag, Diagnostics, HandlerId))
				{
					if (FHeroKillSkillCapabilityQuery::IsReservedTestHandlerId(HandlerId))
					{
						AddDiagnostic(Diagnostics, LogicalPath, HandlerId, TEXT("handlerId"), TEXT("规则集禁止登记测试保留效果处理器 ID"));
						continue;
					}
					bool bDuplicate = false;
					OutSnapshot.RegisteredEffectHandlers.Add(HandlerId, &bDuplicate);
					if (bDuplicate)
					{
						AddDiagnostic(Diagnostics, LogicalPath, HandlerId, TEXT("handlerId"), TEXT("存在重复的效果处理器 ID"));
					}
				}
			}
		}
	}
}
