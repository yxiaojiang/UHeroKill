// 版权与工程归属：HeroKill
// 职责：实现 HeroKill 主游戏模块生命周期与主模块宏注册。
// 依赖：HeroKillModule.h 与 UE Core ModuleManager。
// 生命周期边界：随游戏主进程启停执行。

#include "HeroKillModule.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogHeroKill);

void FHeroKillModule::StartupModule()
{
	UE_LOG(LogHeroKill, Log, TEXT("HeroKill 主游戏模块已启动。"));
}

void FHeroKillModule::ShutdownModule()
{
	UE_LOG(LogHeroKill, Log, TEXT("HeroKill 主游戏模块已卸载。"));
}

IMPLEMENT_PRIMARY_GAME_MODULE(FHeroKillModule, HeroKill, "HeroKill");
