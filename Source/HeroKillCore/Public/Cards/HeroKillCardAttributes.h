// 版权与工程归属：HeroKill
// 职责：定义卡牌花色、颜色、点数静态纯 C++ 模型及确定性映射与语义隔离比较规则。
// 依赖：仅依赖 UE Core（CoreMinimal.h），零 UObject/UWorld/UI/JSON 依赖。
// 生命周期边界：纯值类型与无状态规则函数，可在热路径与无头自动化测试中零堆分配使用。

#pragma once

#include "CoreMinimal.h"

/**
 * 卡牌花色枚举。
 * 职责：覆盖实体牌四花色与虚拟牌专用的「无花色」状态。
 */
enum class EHeroKillCardSuit : uint8
{
	/** 无花色（仅用于 0 底牌或混花色虚拟牌，绝不匹配任何具体花色）。 */
	None = 0,

	/** 黑桃（黑色）。 */
	Spade,

	/** 红桃（红色）。 */
	Heart,

	/** 梅花（黑色）。 */
	Club,

	/** 方块（红色）。 */
	Diamond
};

/**
 * 卡牌颜色枚举。
 * 职责：覆盖红、黑与虚拟牌专用的「无色」状态。
 */
enum class EHeroKillCardColor : uint8
{
	/** 无色（仅用于无花色或红黑混色虚拟牌，绝不匹配红或黑）。 */
	None = 0,

	/** 红色（红桃 / 方块）。 */
	Red,

	/** 黑色（黑桃 / 梅花）。 */
	Black
};

/**
 * 点数大小比较结果枚举。
 * 职责：显式表达「无点数不可比较」语义，避免把无点数退化为数字 0。
 */
enum class EHeroKillRankCompareResult : uint8
{
	/** 至少一方为无点数，禁止按数值大小比较。 */
	Incomparable = 0,

	/** 左操作数点数严格小于右操作数。 */
	Less,

	/** 双方均为合法实体点数且数值相等。 */
	Equal,

	/** 左操作数点数严格大于右操作数。 */
	Greater
};

/**
 * 卡牌点数静态值类型。
 * 职责：封装合法实体点数（1..13）与虚拟牌专用的「无点数」状态，禁止外部构造越界点数。
 * 依赖：仅依赖 UE Core 基础整数类型。
 * 生命周期边界：轻量值类型，支持按值传递与拷贝，无动态内存分配。
 */
struct HEROKILLCORE_API FHeroKillCardRank
{
public:
	/** 合法实体点数下界（A = 1）。 */
	static constexpr int32 MinPhysicalRank = 1;

	/** 合法实体点数上界（K = 13）。 */
	static constexpr int32 MaxPhysicalRank = 13;

	/** 默认构造为虚拟牌专用的「无点数」状态。 */
	FHeroKillCardRank() = default;

	/**
	 * 构造虚拟牌专用的「无点数」状态（不等于数字 0）。
	 * 返回值：无点数实例。
	 */
	static FHeroKillCardRank NoRank();

	/**
	 * 校验并构造合法实体点数（仅接受 1..13）。
	 * 参数：
	 *   InRank - 待校验的整数点数；
	 *   OutRank - 成功时输出实体点数，失败时强制重置为 NoRank()。
	 * 返回值：InRank 在 [1, 13] 内时返回 true，越界（如 0、负数、14）时返回 false。
	 */
	static bool TryCreatePhysical(int32 InRank, FHeroKillCardRank& OutRank);

	/** 返回当前是否持有合法实体点数（1..13）。 */
	bool HasRank() const { return bHasRank; }

	/** 返回当前是否处于「无点数」状态。 */
	bool IsNoRank() const { return !bHasRank; }

	/**
	 * 读取实体点数值。
	 * 参数：OutValue - 仅当 HasRank() 为 true 时写入 1..13；无点数时不修改 OutValue。
	 * 返回值：存在合法实体点数时返回 true，无点数时返回 false。
	 */
	bool TryGetValue(int32& OutValue) const;

	/**
	 * 判断当前点数是否等于指定实体整数点数。
	 * 说明：无点数状态永远返回 false（即使传入 0 也返回 false），防止无点数被误当成 0。
	 */
	bool EqualsPhysicalRank(int32 PhysicalRank) const;

	/**
	 * 比较两个点数的大小关系。
	 * 说明：任意一方为无点数时一律返回 EHeroKillRankCompareResult::Incomparable。
	 */
	static EHeroKillRankCompareResult Compare(const FHeroKillCardRank& Lhs, const FHeroKillCardRank& Rhs);

	/** 仅当双方均为实体点数且 Lhs < Rhs 时返回 true；任一方无点数返回 false。 */
	static bool IsLess(const FHeroKillCardRank& Lhs, const FHeroKillCardRank& Rhs);

	/** 仅当双方均为实体点数且 Lhs <= Rhs 时返回 true；任一方无点数返回 false。 */
	static bool IsLessOrEqual(const FHeroKillCardRank& Lhs, const FHeroKillCardRank& Rhs);

	/** 仅当双方均为实体点数且 Lhs > Rhs 时返回 true；任一方无点数返回 false。 */
	static bool IsGreater(const FHeroKillCardRank& Lhs, const FHeroKillCardRank& Rhs);

	/** 仅当双方均为实体点数且 Lhs >= Rhs 时返回 true；任一方无点数返回 false。 */
	static bool IsGreaterOrEqual(const FHeroKillCardRank& Lhs, const FHeroKillCardRank& Rhs);

	/** 仅当双方均为实体点数且数值相等时返回 true；两个无点数不视为数值相等（返回 false）。 */
	static bool HasEqualNumericRank(const FHeroKillCardRank& Lhs, const FHeroKillCardRank& Rhs);

	/** 结构状态一致性比较（两个无点数状态相同，或同为实体点数且数值相等）。 */
	static bool HasSameState(const FHeroKillCardRank& Lhs, const FHeroKillCardRank& Rhs);

private:
	/** 仅内部工厂可调用的私有构造函数，保证外部无法绕过 1..13 边界校验。 */
	explicit FHeroKillCardRank(int32 ValidatedRank)
		: bHasRank(true)
		, Value(ValidatedRank)
	{
	}

	/** 标记是否持有合法实体点数；false 表示无点数。 */
	bool bHasRank = false;

	/** 实体点数值（仅在 bHasRank == true 时有效，范围为 1..13）。 */
	int32 Value = 0;
};

/**
 * 花色与颜色确定性映射及匹配规则集合。
 * 职责：集中提供花色→颜色映射、具体花色/颜色判定与无色/无花色隔离匹配规则。
 * 依赖：仅依赖本头文件枚举定义与 UE Core。
 * 生命周期边界：全静态无状态函数，线程安全。
 */
class HEROKILLCORE_API FHeroKillCardAttributeRules
{
public:
	/**
	 * 由花色确定性派生颜色。
	 * 映射规则：红桃/方块 → 红；黑桃/梅花 → 黑；无花色 → 无色。
	 */
	static EHeroKillCardColor DeriveColorFromSuit(EHeroKillCardSuit Suit);

	/** 判断给定花色是否为四具体实体花色之一（非 None）。 */
	static bool IsConcreteSuit(EHeroKillCardSuit Suit);

	/** 判断给定颜色是否为具体红/黑之一（非 None）。 */
	static bool IsConcreteColor(EHeroKillCardColor Color);

	/**
	 * 判断实际花色是否满足目标具体花色条件。
	 * 说明：无花色（None）永远不匹配任何具体花色；要求条件本身为 None 时亦返回 false。
	 */
	static bool MatchesConcreteSuit(EHeroKillCardSuit ActualSuit, EHeroKillCardSuit RequiredSuit);

	/**
	 * 判断实际颜色是否满足目标具体颜色条件。
	 * 说明：无色（None）永远不匹配红或黑；要求条件本身为 None 时亦返回 false。
	 */
	static bool MatchesConcreteColor(EHeroKillCardColor ActualColor, EHeroKillCardColor RequiredColor);

	/**
	 * 将标准英文花色标识（Spade/Heart/Club/Diamond）解析为具体花色枚举。
	 * 参数：
	 *   SuitText - 配置中的花色名称；
	 *   OutSuit - 解析成功时输出具体花色，失败时置为 EHeroKillCardSuit::None。
	 * 返回值：匹配四具体花色之一时返回 true，其余返回 false。
	 */
	static bool TryParseConcreteSuit(const FString& SuitText, EHeroKillCardSuit& OutSuit);
};
