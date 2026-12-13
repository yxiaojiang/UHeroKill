// 版权与工程归属：HeroKill
// 职责：实现卡牌花色→颜色确定性映射、无色/无花色隔离匹配以及 1..13 与无点数语义隔离比较。
// 依赖：HeroKillCardAttributes.h（UE Core）。
// 生命周期边界：纯无状态函数实现，无全局可变状态、无 UObject 分配。

#include "Cards/HeroKillCardAttributes.h"

FHeroKillCardRank FHeroKillCardRank::NoRank()
{
	return FHeroKillCardRank();
}

bool FHeroKillCardRank::TryCreatePhysical(int32 InRank, FHeroKillCardRank& OutRank)
{
	if (InRank < MinPhysicalRank || InRank > MaxPhysicalRank)
	{
		OutRank = NoRank();
		return false;
	}

	OutRank = FHeroKillCardRank(InRank);
	return true;
}

bool FHeroKillCardRank::TryGetValue(int32& OutValue) const
{
	if (!bHasRank)
	{
		return false;
	}

	OutValue = Value;
	return true;
}

bool FHeroKillCardRank::EqualsPhysicalRank(int32 PhysicalRank) const
{
	// 严格隔离：无点数绝不等于 0 或任何实体点数
	if (!bHasRank)
	{
		return false;
	}

	return Value == PhysicalRank;
}

EHeroKillRankCompareResult FHeroKillCardRank::Compare(const FHeroKillCardRank& Lhs, const FHeroKillCardRank& Rhs)
{
	// 任意一方为无点数时拒绝参与大小比较
	if (!Lhs.bHasRank || !Rhs.bHasRank)
	{
		return EHeroKillRankCompareResult::Incomparable;
	}

	if (Lhs.Value < Rhs.Value)
	{
		return EHeroKillRankCompareResult::Less;
	}
	if (Lhs.Value > Rhs.Value)
	{
		return EHeroKillRankCompareResult::Greater;
	}
	return EHeroKillRankCompareResult::Equal;
}

bool FHeroKillCardRank::IsLess(const FHeroKillCardRank& Lhs, const FHeroKillCardRank& Rhs)
{
	return Compare(Lhs, Rhs) == EHeroKillRankCompareResult::Less;
}

bool FHeroKillCardRank::IsLessOrEqual(const FHeroKillCardRank& Lhs, const FHeroKillCardRank& Rhs)
{
	const EHeroKillRankCompareResult Result = Compare(Lhs, Rhs);
	return Result == EHeroKillRankCompareResult::Less || Result == EHeroKillRankCompareResult::Equal;
}

bool FHeroKillCardRank::IsGreater(const FHeroKillCardRank& Lhs, const FHeroKillCardRank& Rhs)
{
	return Compare(Lhs, Rhs) == EHeroKillRankCompareResult::Greater;
}

bool FHeroKillCardRank::IsGreaterOrEqual(const FHeroKillCardRank& Lhs, const FHeroKillCardRank& Rhs)
{
	const EHeroKillRankCompareResult Result = Compare(Lhs, Rhs);
	return Result == EHeroKillRankCompareResult::Greater || Result == EHeroKillRankCompareResult::Equal;
}

bool FHeroKillCardRank::HasEqualNumericRank(const FHeroKillCardRank& Lhs, const FHeroKillCardRank& Rhs)
{
	return Compare(Lhs, Rhs) == EHeroKillRankCompareResult::Equal;
}

bool FHeroKillCardRank::HasSameState(const FHeroKillCardRank& Lhs, const FHeroKillCardRank& Rhs)
{
	if (Lhs.bHasRank != Rhs.bHasRank)
	{
		return false;
	}
	return !Lhs.bHasRank || Lhs.Value == Rhs.Value;
}

EHeroKillCardColor FHeroKillCardAttributeRules::DeriveColorFromSuit(EHeroKillCardSuit Suit)
{
	switch (Suit)
	{
	case EHeroKillCardSuit::Heart:
	case EHeroKillCardSuit::Diamond:
		return EHeroKillCardColor::Red;
	case EHeroKillCardSuit::Spade:
	case EHeroKillCardSuit::Club:
		return EHeroKillCardColor::Black;
	case EHeroKillCardSuit::None:
	default:
		return EHeroKillCardColor::None;
	}
}

bool FHeroKillCardAttributeRules::IsConcreteSuit(EHeroKillCardSuit Suit)
{
	return Suit == EHeroKillCardSuit::Spade
		|| Suit == EHeroKillCardSuit::Heart
		|| Suit == EHeroKillCardSuit::Club
		|| Suit == EHeroKillCardSuit::Diamond;
}

bool FHeroKillCardAttributeRules::IsConcreteColor(EHeroKillCardColor Color)
{
	return Color == EHeroKillCardColor::Red || Color == EHeroKillCardColor::Black;
}

bool FHeroKillCardAttributeRules::MatchesConcreteSuit(EHeroKillCardSuit ActualSuit, EHeroKillCardSuit RequiredSuit)
{
	// 仅当双方均为具体实体花色且一致时才匹配，确保无花色不命中任何具体条件
	return IsConcreteSuit(ActualSuit) && IsConcreteSuit(RequiredSuit) && ActualSuit == RequiredSuit;
}

bool FHeroKillCardAttributeRules::MatchesConcreteColor(EHeroKillCardColor ActualColor, EHeroKillCardColor RequiredColor)
{
	// 仅当双方均为具体红/黑且一致时才匹配，确保无色不命中红或黑
	return IsConcreteColor(ActualColor) && IsConcreteColor(RequiredColor) && ActualColor == RequiredColor;
}

bool FHeroKillCardAttributeRules::TryParseConcreteSuit(const FString& SuitText, EHeroKillCardSuit& OutSuit)
{
	if (SuitText.Equals(TEXT("Spade"), ESearchCase::CaseSensitive))
	{
		OutSuit = EHeroKillCardSuit::Spade;
		return true;
	}
	if (SuitText.Equals(TEXT("Heart"), ESearchCase::CaseSensitive))
	{
		OutSuit = EHeroKillCardSuit::Heart;
		return true;
	}
	if (SuitText.Equals(TEXT("Club"), ESearchCase::CaseSensitive))
	{
		OutSuit = EHeroKillCardSuit::Club;
		return true;
	}
	if (SuitText.Equals(TEXT("Diamond"), ESearchCase::CaseSensitive))
	{
		OutSuit = EHeroKillCardSuit::Diamond;
		return true;
	}

	OutSuit = EHeroKillCardSuit::None;
	return false;
}
