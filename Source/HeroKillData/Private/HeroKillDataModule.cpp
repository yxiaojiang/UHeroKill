// 版权与工程归属：HeroKill
// 职责：实现 HeroKillData 运行时模块入口并注册至 UE 模块系统。
// 依赖：HeroKillDataModule.h。
// 生命周期边界：模块加载与卸载期间执行，不持有全局可变业务状态。

#include "HeroKillDataModule.h"

void FHeroKillDataModule::StartupModule()
{
}

void FHeroKillDataModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FHeroKillDataModule, HeroKillData)
