// 版权与工程归属：HeroKill
// 职责：实现 28C-01 目录闭合、引用可达与分类派发职责的只读校验。
// 依赖：HeroKillS28C01Expected.h。
// 生命周期边界：纯内存检查，失败时返回首个可定位编号，不改目录表。

#include "HeroKillS28C01Expected.h"

FString HeroKillS28C01_CategoryText(EHeroKillS28C01Category Category)
{
	switch (Category)
	{
	case EHeroKillS28C01Category::Pre:
		return TEXT("前");
	case EHeroKillS28C01Category::Post:
		return TEXT("后");
	case EHeroKillS28C01Category::Query:
		return TEXT("查");
	default:
		return TEXT("记");
	}
}

bool HeroKillS28C01_HasDispatchDuty(EHeroKillS28C01Category Category)
{
	return Category == EHeroKillS28C01Category::Pre || Category == EHeroKillS28C01Category::Post;
}

FHeroKillS28C01CheckResult HeroKillS28C01_ValidateCatalog(const TArray<FHeroKillS28C01MomentExpect>& Catalog)
{
	FHeroKillS28C01CheckResult Result;
	TMap<FString, int32> Seen;
	TSet<FString> Families;
	int32 PreCount = 0;
	int32 PostCount = 0;
	int32 QueryCount = 0;
	int32 RecordCount = 0;

	for (const FHeroKillS28C01MomentExpect& Item : Catalog)
	{
		if (Item.Id.IsEmpty())
		{
			Result.bOk = false;
			Result.ErrorId = TEXT("EMPTY");
			Result.Message = TEXT("目录项编号为空");
			return Result;
		}
		if (const int32* Existing = Seen.Find(Item.Id))
		{
			Result.bOk = false;
			Result.ErrorId = Item.Id;
			Result.Message = FString::Printf(TEXT("同号重复：%s 首次位于 %d"), *Item.Id, *Existing);
			return Result;
		}
		Seen.Add(Item.Id, Seen.Num());
		Families.Add(Item.Family);
		if (Item.Unit.IsEmpty() || Item.RequiredFields.IsEmpty() || Item.ProductionEntry.IsEmpty() || Item.NextAction.IsEmpty())
		{
			Result.bOk = false;
			Result.ErrorId = Item.Id;
			Result.Message = FString::Printf(TEXT("%s 缺少单位、必含字段、生产入口或下一动作"), *Item.Id);
			return Result;
		}
		switch (Item.Category)
		{
		case EHeroKillS28C01Category::Pre: ++PreCount; break;
		case EHeroKillS28C01Category::Post: ++PostCount; break;
		case EHeroKillS28C01Category::Query: ++QueryCount; break;
		default: ++RecordCount; break;
		}
	}

	const TArray<FHeroKillS28C01MomentExpect>& Frozen = HeroKillS28C01_ExpectedCatalog();
	for (const FHeroKillS28C01MomentExpect& Expected : Frozen)
	{
		if (!Seen.Contains(Expected.Id))
		{
			Result.bOk = false;
			Result.ErrorId = Expected.Id;
			Result.Message = FString::Printf(TEXT("缺项目录编号 %s"), *Expected.Id);
			return Result;
		}
	}
	if (Catalog.Num() != 164)
	{
		Result.bOk = false;
		Result.ErrorId = TEXT("COUNT");
		Result.Message = FString::Printf(TEXT("目录项数应为 164，实际 %d"), Catalog.Num());
		return Result;
	}
	if (Families.Num() != 13)
	{
		Result.bOk = false;
		Result.ErrorId = TEXT("FAMILY");
		Result.Message = FString::Printf(TEXT("事件族应为 13，实际 %d"), Families.Num());
		return Result;
	}
	if (PreCount != 40 || PostCount != 104 || QueryCount != 6 || RecordCount != 14)
	{
		Result.bOk = false;
		Result.ErrorId = TEXT("CLASS");
		Result.Message = FString::Printf(TEXT("分类计数不符 前%d 后%d 查%d 记%d"), PreCount, PostCount, QueryCount, RecordCount);
		return Result;
	}
	return Result;
}

FHeroKillS28C01CheckResult HeroKillS28C01_ValidateMomentRefs(
	const TArray<FHeroKillS28C01MomentExpect>& Catalog,
	const TArray<FHeroKillS28C01MomentRef>& Refs)
{
	FHeroKillS28C01CheckResult Result;
	TSet<FString> Ids;
	for (const FHeroKillS28C01MomentExpect& Item : Catalog)
	{
		Ids.Add(Item.Id);
	}
	for (const FHeroKillS28C01MomentRef& Ref : Refs)
	{
		if (Ref.MomentIds.Num() == 0)
		{
			Result.bOk = false;
			Result.ErrorId = Ref.ObjectName;
			Result.Message = FString::Printf(TEXT("%s 没有时刻引用"), *Ref.ObjectName);
			return Result;
		}
		for (const FString& MomentId : Ref.MomentIds)
		{
			if (!Ids.Contains(MomentId))
			{
				Result.bOk = false;
				Result.ErrorId = MomentId;
				Result.Message = FString::Printf(TEXT("%s 引用悬空时刻 %s"), *Ref.ObjectName, *MomentId);
				return Result;
			}
		}
	}
	return Result;
}

FHeroKillS28C01CheckResult HeroKillS28C01_ValidateObservedWriteCalls(
	const TArray<FHeroKillS28C01WritePoint>& RegisteredWrites,
	const TArray<FHeroKillS28C01ObservedWriteCall>& ObservedCalls)
{
	FHeroKillS28C01CheckResult Result;
	for (const FHeroKillS28C01ObservedWriteCall& Call : ObservedCalls)
	{
		if (Call.CalleeToken == TEXT("DiscardCards"))
		{
			const bool bIsSelfDef =
				(Call.RelativePath == TEXT("Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp")) &&
				(Call.CallerSymbol == TEXT("DiscardCards"));
			if (!bIsSelfDef)
			{
				Result.bOk = false;
				Result.ErrorId = Call.CallerSymbol;
				Result.Message = FString::Printf(
					TEXT("DiscardCards 不得出现生产调用方：%s:%d (%s -> %s)"),
					*Call.RelativePath, Call.LineNumber, *Call.CallerSymbol, *Call.CalleeToken);
				return Result;
			}
			continue;
		}

		// HeroKillDrawRecycle.cpp 的静态内部辅助 DrawPrefixInto 仅由已登记的 DrawCards / DrawCardsToSettlement 调用。
		if (Call.RelativePath == TEXT("Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp") &&
			Call.CallerSymbol == TEXT("DrawPrefixInto"))
		{
			bool bHasDraw = false;
			bool bHasSettle = false;
			for (const FHeroKillS28C01WritePoint& Item : RegisteredWrites)
			{
				if (Item.RelativePath == Call.RelativePath && Item.Symbol == TEXT("DrawCards"))
				{
					bHasDraw = true;
				}
				if (Item.RelativePath == Call.RelativePath && Item.Symbol == TEXT("DrawCardsToSettlement"))
				{
					bHasSettle = true;
				}
			}
			if (bHasDraw && bHasSettle)
			{
				continue;
			}
		}

		bool bMatched = false;
		for (const FHeroKillS28C01WritePoint& Item : RegisteredWrites)
		{
			if (Item.RelativePath == Call.RelativePath && Item.Symbol == Call.CallerSymbol)
			{
				const bool bCommitMatches =
					(Item.CommitSymbol == Call.CalleeToken) ||
					Item.CommitSymbol.EndsWith(FString(TEXT(".")) + Call.CalleeToken) ||
					(Item.Symbol == Call.CalleeToken);
				if (bCommitMatches)
				{
					bMatched = true;
					break;
				}
			}
		}
		if (!bMatched)
		{
			Result.bOk = false;
			Result.ErrorId = Call.CallerSymbol;
			Result.Message = FString::Printf(
				TEXT("未登记调用关系：%s:%d (%s -> %s)"),
				*Call.RelativePath, Call.LineNumber, *Call.CallerSymbol, *Call.CalleeToken);
			return Result;
		}
	}
	return Result;
}

FHeroKillS28C01CheckResult HeroKillS28C01_ValidateCallChainPublish(
	const TArray<FHeroKillS28C01WritePoint>& RegisteredWrites,
	const TArray<FHeroKillS28C01CallChainPair>& CallChainPairs)
{
	FHeroKillS28C01CheckResult Result;
	auto FindById = [&RegisteredWrites](const FString& Id) -> const FHeroKillS28C01WritePoint*
	{
		for (const FHeroKillS28C01WritePoint& Item : RegisteredWrites)
		{
			if (Item.Id == Id)
			{
				return &Item;
			}
		}
		return nullptr;
	};

	for (const FHeroKillS28C01CallChainPair& Pair : CallChainPairs)
	{
		const FHeroKillS28C01WritePoint* Caller = FindById(Pair.CallerId);
		const FHeroKillS28C01WritePoint* Callee = FindById(Pair.CalleeId);
		if (Caller == nullptr || Callee == nullptr)
		{
			Result.bOk = false;
			Result.ErrorId = (Caller == nullptr) ? Pair.CallerId : Pair.CalleeId;
			Result.Message = FString::Printf(TEXT("调用链唯一发布检查缺少写点：%s -> %s"), *Pair.CallerId, *Pair.CalleeId);
			return Result;
		}
		if (Caller->bUniquePublisher && Callee->bUniquePublisher &&
			Caller->FactIds.Contains(Pair.SharedFactId) && Callee->FactIds.Contains(Pair.SharedFactId))
		{
			Result.bOk = false;
			Result.ErrorId = Pair.SharedFactId;
			Result.Message = FString::Printf(
				TEXT("同次提交调用链双重唯一发布冲突：%s 与 %s 同时声明 %s"),
				*Pair.CallerId, *Pair.CalleeId, *Pair.SharedFactId);
			return Result;
		}
	}
	return Result;
}
