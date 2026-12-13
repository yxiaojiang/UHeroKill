// 版权与工程归属：HeroKill
// 职责：定义纯 C++ 牌表静态定义结构体（牌表元数据与牌种/花色/点数/份数明细）及其基础结构校验。
// 依赖：HeroKillCardAttributes.h（UE Core），零 UObject/UWorld/JSON 依赖。
// 生命周期边界：只读牌表配置快照，由数据层构建后供牌堆展开与洗牌模块使用。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillCardAttributes.h"

/**
 * 牌表单条分布明细。
 * 职责：声明某一牌种在指定实体花色与合法实体点数（1..13）下的配置份数。
 */
struct HEROKILLCORE_API FHeroKillDeckEntry
{
	/** 引用的卡牌静态定义稳定 ID（如 CARD_DEMO_STRIKE）。 */
	FString CardId;

	/** 实体牌花色（必须为四具体花色之一，禁止 None）。 */
	EHeroKillCardSuit Suit = EHeroKillCardSuit::None;

	/** 实体牌点数（必须为 1..13 的有效实体点数，禁止 NoRank）。 */
	FHeroKillCardRank Rank;

	/** 展开份数（必须 > 0）。 */
	int32 Count = 0;

	/**
	 * 校验单条牌表明细的字段合法性（非空 CardId、具体花色、实体点数、份数 > 0）。
	 * 参数：OutError - 校验失败时输出中文诊断信息。
	 * 返回值：合法返回 true，否则返回 false。
	 */
	bool Validate(FString& OutError) const;
};

/**
 * 牌表静态定义结构体（纯 C++ 模型）。
 * 职责：承载整套牌表的版本、洗牌与弃牌回收开关、预期总牌数与全部明细条目。
 * 依赖：FHeroKillDeckEntry 与 UE Core 容器。
 * 生命周期边界：值类型静态快照，不持有任何局内动态牌堆实例。
 */
struct HEROKILLCORE_API FHeroKillDeckDefinition
{
	/** 牌表稳定 ID（如 DECK_DEMO_V1）。 */
	FString DeckId;

	/** 牌表显示名称。 */
	FString Name;

	/** 牌表内容版本号（如 0.1.0-demo）。 */
	FString Version;

	/** 开局展开后是否使用洗牌流洗牌（测试态可设为 false 按固定牌序发牌）。 */
	bool bShuffle = true;

	/** 摸牌堆耗尽时是否允许回收并重洗弃牌堆。 */
	bool bAllowDiscardRecycle = true;

	/** 配置声明的预期展开总牌数（必须 > 0 且与 Entries 份数之和一致）。 */
	int32 ExpectedTotalCount = 0;

	/** 牌种 + 花色 + 点数 + 份数明细列表。 */
	TArray<FHeroKillDeckEntry> Entries;

	/**
	 * 安全汇总全部明细的份数之和（防止累加溢出）。
	 * 参数：OutTotalCount - 成功时输出总牌数；发生非正份数或整数溢出时输出 0。
	 * 返回值：所有条目份数均 > 0 且总和未溢出 int32 时返回 true，否则返回 false。
	 */
	bool TryComputeTotalCardCount(int32& OutTotalCount) const;

	/**
	 * 校验牌表自身结构完整性与预期总牌数一致性。
	 * 参数：OutError - 校验失败时写入中文诊断信息（含 DeckId 与具体条目/字段）。
	 * 返回值：合法返回 true，否则返回 false。
	 */
	bool Validate(FString& OutError) const;
};
