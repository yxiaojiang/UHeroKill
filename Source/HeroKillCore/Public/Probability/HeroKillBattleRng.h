// 版权与工程归属：HeroKill
// 职责：定义对局三路隔离随机管理器，用同一局初始种子搭配三个固定且互异的 StreamId 驱动洗牌流、技能判定流与电脑决策流。
// 依赖：HeroKillPcg32.h。
// 生命周期边界：纯 C++ 值类型，随单局对局状态创建与销毁，三路流彼此完全隔离、独立推进并各自记录消费偏移。

#pragma once

#include "CoreMinimal.h"
#include "Probability/HeroKillPcg32.h"

/**
 * 对局内三路隔离随机流类型枚举。
 * 职责：明确区分洗牌、技能判定与电脑决策三类互不干扰的随机通道。
 * 依赖：无。
 * 生命周期边界：编译期枚举常量。
 */
enum class EHeroKillRngStream : uint8
{
	/** 洗牌流：专用于牌堆洗牌与弃牌回收重洗。 */
	Shuffle = 0,

	/** 技能判定流：专用于万分比概率技能与印记触发判定。 */
	Skill = 1,

	/** 电脑决策流：专用于简单电脑对手的分支与目标选择。 */
	AI = 2
};

/**
 * 对局随机管理器（三路流隔离）。
 * 职责：用单局初始 BattleSeed 分别初始化 Shuffle / Skill / AI 三路独立 PCG32 随机流，确保任一流的抽取绝不改变其他两路序列。
 * 依赖：FHeroKillPcg32。
 * 生命周期边界：纯 C++ 值类型，绑定单局对局生命周期，支持按种子重置或整体拷贝快照。
 */
class HEROKILLCORE_API FHeroKillBattleRng
{
public:
	/** 洗牌流固定 StreamId（与技能流、AI 流低 63 位严格互异）。 */
	static constexpr uint64 ShuffleStreamId = 1ULL;

	/** 技能判定流固定 StreamId（与洗牌流、AI 流低 63 位严格互异）。 */
	static constexpr uint64 SkillStreamId = 2ULL;

	/** 电脑决策流固定 StreamId（与洗牌流、技能流低 63 位严格互异）。 */
	static constexpr uint64 AiStreamId = 3ULL;

	/**
	 * 使用指定对局种子初始化三路隔离随机流。
	 * @param InBattleSeed 本局初始随机种子（uint64）。
	 */
	explicit FHeroKillBattleRng(uint64 InBattleSeed = 0ULL);

	/**
	 * 以新种子重置三路隔离随机流并将三路消费偏移归零。
	 * @param InBattleSeed 新的对局初始种子。
	 */
	void Reset(uint64 InBattleSeed);

	/** 获取本局初始随机种子。 */
	uint64 GetBattleSeed() const { return BattleSeed; }

	/** 获取底层随机算法固定版本号。 */
	static constexpr uint32 GetAlgorithmVersion() { return FHeroKillPcg32::AlgorithmVersion; }

	/**
	 * 获取指定流类型的固定 StreamId。
	 * @param Stream 目标随机流枚举。
	 * @return 对应流的固定 StreamId。
	 */
	static uint64 GetFixedStreamId(EHeroKillRngStream Stream);

	/** 获取洗牌流（可变引用）。 */
	FHeroKillPcg32& GetShuffleStream() { return ShuffleStream; }

	/** 获取洗牌流（只读引用）。 */
	const FHeroKillPcg32& GetShuffleStream() const { return ShuffleStream; }

	/** 获取技能判定流（可变引用）。 */
	FHeroKillPcg32& GetSkillStream() { return SkillStream; }

	/** 获取技能判定流（只读引用）。 */
	const FHeroKillPcg32& GetSkillStream() const { return SkillStream; }

	/** 获取电脑决策流（可变引用）。 */
	FHeroKillPcg32& GetAiStream() { return AiStream; }

	/** 获取电脑决策流（只读引用）。 */
	const FHeroKillPcg32& GetAiStream() const { return AiStream; }

	/**
	 * 按枚举获取对应随机流（可变引用）。
	 * @param Stream 目标随机流枚举。
	 * @return 对应 PCG32 实例引用。
	 */
	FHeroKillPcg32& GetStream(EHeroKillRngStream Stream);

	/**
	 * 按枚举获取对应随机流（只读引用）。
	 * @param Stream 目标随机流枚举。
	 * @return 对应 PCG32 实例只读引用。
	 */
	const FHeroKillPcg32& GetStream(EHeroKillRngStream Stream) const;

	/**
	 * 查询指定随机流当前已消费的底层 uint32 偏移量。
	 * @param Stream 目标随机流枚举。
	 * @return 该流累计消费的底层 uint32 次数。
	 */
	uint64 GetStreamConsumedDraws(EHeroKillRngStream Stream) const;

private:
	uint64 BattleSeed = 0ULL;
	FHeroKillPcg32 ShuffleStream;
	FHeroKillPcg32 SkillStream;
	FHeroKillPcg32 AiStream;
};
