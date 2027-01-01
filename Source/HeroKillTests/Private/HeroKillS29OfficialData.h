// 职责：提供正式四表的共用加载请求，依赖 HeroKillData，限编辑器自动化测试。
#pragma once
#include "StaticData/HeroKillGameDataLoader.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace HeroKillS29OfficialData
{
	/** 构造正式牌库与装备技能的四表请求，无参数，返回关闭英雄与主辅印的路径配置。 */
	inline FHeroKillDataBatchRequest OfficialRequest()
	{
		FHeroKillDataBatchRequest Req;
		Req.RulesRelativePath = TEXT("Rules/official_rules.json");
		Req.CardsRelativePath = TEXT("Cards/official_cards.json");
		Req.DecksRelativePath = TEXT("Decks/official_deck.json");
		Req.SkillsRelativePath = TEXT("Skills/official_skills.json");

		Req.bLoadHeroes = false;
		Req.bLoadMainSeals = false;
		Req.bLoadSupportSeals = false;
		return Req;
	}
}

#endif
