// 版权与工程归属：HeroKill
// 职责：实现牌表明细与牌表静态定义结构体的安全总牌数计算及结构校验。
// 依赖：HeroKillDeckDefinition.h（UE Core）。
// 生命周期边界：纯 C++ 同步校验，无状态副作用、无 UObject 分配。

#include "Decks/HeroKillDeckDefinition.h"

bool FHeroKillDeckEntry::Validate(FString& OutError) const
{
	if (CardId.IsEmpty())
	{
		OutError = TEXT("牌表明细缺少必填字段 CardId");
		return false;
	}
	if (!FHeroKillCardAttributeRules::IsConcreteSuit(Suit))
	{
		OutError = FString::Printf(TEXT("牌表明细（CardId=%s）的花色必须为四具体花色之一，禁止无花色"), *CardId);
		return false;
	}
	if (!Rank.HasRank())
	{
		OutError = FString::Printf(TEXT("牌表明细（CardId=%s）必须具有 1..13 实体点数，禁止无点数"), *CardId);
		return false;
	}
	if (Count <= 0)
	{
		OutError = FString::Printf(TEXT("牌表明细（CardId=%s）的份数 Count(%d) 必须大于 0"), *CardId, Count);
		return false;
	}

	return true;
}

bool FHeroKillDeckDefinition::TryComputeTotalCardCount(int32& OutTotalCount) const
{
	int64 Accumulator = 0;
	for (const FHeroKillDeckEntry& Entry : Entries)
	{
		if (Entry.Count <= 0)
		{
			OutTotalCount = 0;
			return false;
		}
		Accumulator += static_cast<int64>(Entry.Count);
		if (Accumulator > TNumericLimits<int32>::Max())
		{
			OutTotalCount = 0;
			return false;
		}
	}

	OutTotalCount = static_cast<int32>(Accumulator);
	return true;
}

bool FHeroKillDeckDefinition::Validate(FString& OutError) const
{
	if (DeckId.IsEmpty())
	{
		OutError = TEXT("牌表定义缺少必填字段 DeckId");
		return false;
	}
	if (Name.IsEmpty())
	{
		OutError = FString::Printf(TEXT("牌表 %s 缺少必填字段 Name"), *DeckId);
		return false;
	}
	if (Version.IsEmpty())
	{
		OutError = FString::Printf(TEXT("牌表 %s 缺少必填字段 Version"), *DeckId);
		return false;
	}
	if (ExpectedTotalCount <= 0)
	{
		OutError = FString::Printf(TEXT("牌表 %s 的 ExpectedTotalCount(%d) 必须大于 0"), *DeckId, ExpectedTotalCount);
		return false;
	}
	if (Entries.Num() == 0)
	{
		OutError = FString::Printf(TEXT("牌表 %s 的明细列表 Entries 不得为空"), *DeckId);
		return false;
	}

	for (int32 Idx = 0; Idx < Entries.Num(); ++Idx)
	{
		FString EntryErr;
		if (!Entries[Idx].Validate(EntryErr))
		{
			OutError = FString::Printf(TEXT("牌表 %s.Entries[%d] 非法：%s"), *DeckId, Idx, *EntryErr);
			return false;
		}
	}

	int32 ComputedTotal = 0;
	if (!TryComputeTotalCardCount(ComputedTotal))
	{
		OutError = FString::Printf(TEXT("牌表 %s 的份数汇总发生异常或整数溢出"), *DeckId);
		return false;
	}
	if (ComputedTotal != ExpectedTotalCount)
	{
		OutError = FString::Printf(
			TEXT("牌表 %s 展开总牌数（%d）与预期 ExpectedTotalCount（%d）不一致"),
			*DeckId,
			ComputedTotal,
			ExpectedTotalCount);
		return false;
	}

	return true;
}
