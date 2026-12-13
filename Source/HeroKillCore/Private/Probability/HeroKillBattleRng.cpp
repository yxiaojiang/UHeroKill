// 版权与工程归属：HeroKill
// 职责：实现对局三路隔离随机管理器 FHeroKillBattleRng 的初始化、重置与分流访问接口。
// 依赖：HeroKillBattleRng.h。
// 生命周期边界：纯 C++ 值语义，三路流独立维护内部状态与消费计数。

#include "Probability/HeroKillBattleRng.h"

FHeroKillBattleRng::FHeroKillBattleRng(uint64 InBattleSeed)
	: BattleSeed(InBattleSeed)
	, ShuffleStream(InBattleSeed, ShuffleStreamId)
	, SkillStream(InBattleSeed, SkillStreamId)
	, AiStream(InBattleSeed, AiStreamId)
{
}

void FHeroKillBattleRng::Reset(uint64 InBattleSeed)
{
	BattleSeed = InBattleSeed;
	ShuffleStream.Reset(InBattleSeed, ShuffleStreamId);
	SkillStream.Reset(InBattleSeed, SkillStreamId);
	AiStream.Reset(InBattleSeed, AiStreamId);
}

uint64 FHeroKillBattleRng::GetFixedStreamId(EHeroKillRngStream Stream)
{
	switch (Stream)
	{
	case EHeroKillRngStream::Shuffle:
		return ShuffleStreamId;
	case EHeroKillRngStream::Skill:
		return SkillStreamId;
	case EHeroKillRngStream::AI:
		return AiStreamId;
	default:
		checkNoEntry();
		return ShuffleStreamId;
	}
}

FHeroKillPcg32& FHeroKillBattleRng::GetStream(EHeroKillRngStream Stream)
{
	switch (Stream)
	{
	case EHeroKillRngStream::Shuffle:
		return ShuffleStream;
	case EHeroKillRngStream::Skill:
		return SkillStream;
	case EHeroKillRngStream::AI:
		return AiStream;
	default:
		checkNoEntry();
		return ShuffleStream;
	}
}

const FHeroKillPcg32& FHeroKillBattleRng::GetStream(EHeroKillRngStream Stream) const
{
	switch (Stream)
	{
	case EHeroKillRngStream::Shuffle:
		return ShuffleStream;
	case EHeroKillRngStream::Skill:
		return SkillStream;
	case EHeroKillRngStream::AI:
		return AiStream;
	default:
		checkNoEntry();
		return ShuffleStream;
	}
}

uint64 FHeroKillBattleRng::GetStreamConsumedDraws(EHeroKillRngStream Stream) const
{
	return GetStream(Stream).GetRawDrawsConsumed();
}
