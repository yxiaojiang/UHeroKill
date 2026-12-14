// 版权与工程归属：HeroKill
// 职责：实现牌表定义 JSON 段落的解析、跨文件卡牌引用校验与展开牌量/花色/点数分布统计。
// 依赖：HeroKillGameDataReader.h、HeroKillDeckDefinition 与 HeroKillCardAttributeRules。
// 生命周期边界：纯同步无状态函数，仅写入待发布快照与诊断列表。

#include "HeroKillGameDataReader.h"

namespace HeroKillDataLoaderInternal
{
	void ParseDecksSection(
		const TSharedPtr<FJsonObject>& DecksRoot,
		const FString& LogicalPath,
		const TSet<FString>& CollectedCardIds,
		FHeroKillGameDataSnapshot& OutSnapshot,
		TArray<FHeroKillDataDiagnostic>& Diagnostics)
	{
		const TArray<TSharedPtr<FJsonValue>>* DecksArray = nullptr;
		if (!ReadArrayField(DecksRoot, TEXT("decks"), LogicalPath, TEXT("<root>"), Diagnostics, DecksArray, true))
		{
			return;
		}

		for (int32 DeckIdx = 0; DeckIdx < DecksArray->Num(); ++DeckIdx)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			const FString DeckTag = FString::Printf(TEXT("decks[%d]"), DeckIdx);
			if (!(*DecksArray)[DeckIdx].IsValid() || (*DecksArray)[DeckIdx]->Type != EJson::Object || !(*DecksArray)[DeckIdx]->TryGetObject(Obj))
			{
				AddDiagnostic(Diagnostics, LogicalPath, DeckTag, TEXT("decks"), TEXT("牌表条目必须为 JSON 对象"));
				continue;
			}

			FHeroKillDeckDefinition DeckDef;
			ReadStringField(*Obj, TEXT("deckId"), LogicalPath, DeckTag, Diagnostics, DeckDef.DeckId);
			const FString DeckEntryId = DeckDef.DeckId.IsEmpty() ? DeckTag : DeckDef.DeckId;

			if (!DeckDef.DeckId.IsEmpty() && OutSnapshot.DecksById.Contains(DeckDef.DeckId))
			{
				AddDiagnostic(Diagnostics, LogicalPath, DeckEntryId, TEXT("deckId"), TEXT("存在重复的牌表稳定 ID"));
			}

			ReadStringField(*Obj, TEXT("name"), LogicalPath, DeckEntryId, Diagnostics, DeckDef.Name);
			ReadStringField(*Obj, TEXT("version"), LogicalPath, DeckEntryId, Diagnostics, DeckDef.Version);
			ReadBoolField(*Obj, TEXT("shuffle"), LogicalPath, DeckEntryId, Diagnostics, DeckDef.bShuffle);
			ReadBoolField(*Obj, TEXT("allowDiscardRecycle"), LogicalPath, DeckEntryId, Diagnostics, DeckDef.bAllowDiscardRecycle);
			if (ReadIntField(*Obj, TEXT("expectedTotalCount"), LogicalPath, DeckEntryId, Diagnostics, DeckDef.ExpectedTotalCount))
			{
				if (DeckDef.ExpectedTotalCount <= 0)
				{
					AddDiagnostic(Diagnostics, LogicalPath, DeckEntryId, TEXT("expectedTotalCount"), TEXT("预期总牌数必须大于 0"));
				}
			}

			FHeroKillDeckDistributionSummary Summary;
			Summary.DeckId = DeckDef.DeckId;
			int64 ExpandedTotal = 0;

			const TArray<TSharedPtr<FJsonValue>>* EntriesArray = nullptr;
			if (ReadArrayField(*Obj, TEXT("entries"), LogicalPath, DeckEntryId, Diagnostics, EntriesArray, true))
			{
				for (int32 EntryIdx = 0; EntryIdx < EntriesArray->Num(); ++EntryIdx)
				{
					const TSharedPtr<FJsonObject>* EntryObj = nullptr;
					const FString ItemId = FString::Printf(TEXT("%s.entries[%d]"), *DeckEntryId, EntryIdx);
					if (!(*EntriesArray)[EntryIdx].IsValid() || (*EntriesArray)[EntryIdx]->Type != EJson::Object || !(*EntriesArray)[EntryIdx]->TryGetObject(EntryObj))
					{
						AddDiagnostic(Diagnostics, LogicalPath, ItemId, TEXT("entries"), TEXT("牌表明细必须为 JSON 对象"));
						continue;
					}

					FHeroKillDeckEntry Entry;
					if (ReadStringField(*EntryObj, TEXT("cardId"), LogicalPath, ItemId, Diagnostics, Entry.CardId))
					{
						if (!CollectedCardIds.Contains(Entry.CardId))
						{
							AddDiagnostic(
								Diagnostics,
								LogicalPath,
								ItemId,
								TEXT("cardId"),
								FString::Printf(TEXT("牌表引用了不存在的卡牌 ID %s"), *Entry.CardId));
						}
					}

					FString SuitStr;
					if (ReadStringField(*EntryObj, TEXT("suit"), LogicalPath, ItemId, Diagnostics, SuitStr))
					{
						if (!FHeroKillCardAttributeRules::TryParseConcreteSuit(SuitStr, Entry.Suit))
						{
							AddDiagnostic(
								Diagnostics,
								LogicalPath,
								ItemId,
								TEXT("suit"),
								FString::Printf(TEXT("非法花色 %s（必须为 Spade/Heart/Club/Diamond）"), *SuitStr));
						}
					}

					int32 RawRank = 0;
					if (ReadIntField(*EntryObj, TEXT("rank"), LogicalPath, ItemId, Diagnostics, RawRank))
					{
						if (!FHeroKillCardRank::TryCreatePhysical(RawRank, Entry.Rank))
						{
							AddDiagnostic(
								Diagnostics,
								LogicalPath,
								ItemId,
								TEXT("rank"),
								FString::Printf(TEXT("非法点数 %d（实体牌点数必须在 1..13 之间）"), RawRank));
						}
					}

					if (ReadIntField(*EntryObj, TEXT("count"), LogicalPath, ItemId, Diagnostics, Entry.Count))
					{
						if (Entry.Count <= 0)
						{
							AddDiagnostic(
								Diagnostics,
								LogicalPath,
								ItemId,
								TEXT("count"),
								FString::Printf(TEXT("牌表明细份数 %d 必须大于 0"), Entry.Count));
						}
						else
						{
							ExpandedTotal += static_cast<int64>(Entry.Count);
							if (ExpandedTotal > TNumericLimits<int32>::Max())
							{
								AddDiagnostic(Diagnostics, LogicalPath, ItemId, TEXT("count"), TEXT("牌表展开总牌数超出 int32 上限"));
							}
							else
							{
								if (FHeroKillCardAttributeRules::IsConcreteSuit(Entry.Suit))
								{
									Summary.SuitCounts.FindOrAdd(Entry.Suit) += Entry.Count;
								}
								int32 ValidRankNum = 0;
								if (Entry.Rank.TryGetValue(ValidRankNum))
								{
									Summary.RankCounts.FindOrAdd(ValidRankNum) += Entry.Count;
								}
							}
						}
					}

					DeckDef.Entries.Add(MoveTemp(Entry));
				}
			}

			if (ExpandedTotal <= TNumericLimits<int32>::Max())
			{
				Summary.TotalExpandedCards = static_cast<int32>(ExpandedTotal);
				if (DeckDef.ExpectedTotalCount > 0 && Summary.TotalExpandedCards != DeckDef.ExpectedTotalCount)
				{
					AddDiagnostic(
						Diagnostics,
						LogicalPath,
						DeckEntryId,
						TEXT("expectedTotalCount"),
						FString::Printf(TEXT("展开总牌数（%d）与 expectedTotalCount（%d）不一致"), Summary.TotalExpandedCards, DeckDef.ExpectedTotalCount));
				}
			}

			FString CoreDeckError;
			if (Diagnostics.Num() == 0 && !DeckDef.Validate(CoreDeckError))
			{
				AddDiagnostic(Diagnostics, LogicalPath, DeckEntryId, TEXT("<deck>"), CoreDeckError);
			}

			if (!DeckDef.DeckId.IsEmpty() && !OutSnapshot.DecksById.Contains(DeckDef.DeckId))
			{
				OutSnapshot.DecksById.Add(DeckDef.DeckId, MoveTemp(DeckDef));
				OutSnapshot.DeckSummariesById.Add(Summary.DeckId, MoveTemp(Summary));
			}
		}
	}
}
