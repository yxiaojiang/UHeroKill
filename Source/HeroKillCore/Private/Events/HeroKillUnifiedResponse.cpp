// 版权与工程归属：HeroKill
// 职责：实现统一响应的单牌适配与双重声明拒绝。
// 依赖：HeroKillUnifiedResponse.h。
// 生命周期边界：只改传入的响应副本字段，不触碰对局。

#include "Events/HeroKillUnifiedResponse.h"

bool FHeroKillUnifiedResponse::Normalize(FHeroKillResponse& InOutResponse, FString& OutError)
{
	const bool bHasLegacyCard = InOutResponse.EntityCardId != 0;
	const bool bHasBaseCards = InOutResponse.BaseEntityCardIds.Num() > 0;
	if (bHasLegacyCard && bHasBaseCards)
	{
		OutError = TEXT("响应同时声明了 EntityCardId 与 BaseEntityCardIds，拒绝双重声明");
		return false;
	}

	if (bHasLegacyCard)
	{
		InOutResponse.BaseEntityCardIds.Reset();
		InOutResponse.BaseEntityCardIds.Add(InOutResponse.EntityCardId);
	}
	else if (InOutResponse.BaseEntityCardIds.Num() == 1)
	{
		// 新载荷只交一张底牌时回填旧字段，保证 S12～S25 续体仍按单牌路径消费。
		InOutResponse.EntityCardId = InOutResponse.BaseEntityCardIds[0];
	}

	TSet<int32> Seen;
	for (const int32 CardId : InOutResponse.BaseEntityCardIds)
	{
		if (CardId <= 0)
		{
			OutError = TEXT("底牌列表包含非法实体牌号");
			return false;
		}
		bool bDup = false;
		Seen.Add(CardId, &bDup);
		if (bDup)
		{
			OutError = TEXT("底牌列表包含重复实体牌");
			return false;
		}
	}

	OutError.Reset();
	return true;
}

TArray<int32> FHeroKillUnifiedResponse::GetBaseCards(const FHeroKillResponse& Response)
{
	if (Response.BaseEntityCardIds.Num() > 0)
	{
		return Response.BaseEntityCardIds;
	}
	TArray<int32> Cards;
	if (Response.EntityCardId != 0)
	{
		Cards.Add(Response.EntityCardId);
	}
	return Cards;
}
