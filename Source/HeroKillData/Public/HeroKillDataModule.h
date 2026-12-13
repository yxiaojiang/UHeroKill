// 版权与工程归属：HeroKill
// 职责：声明 HeroKillData 运行时模块入口，承载静态 JSON 加载、整批原子校验与只读数据快照管理。
// 依赖：UE Core（ModuleManager）。
// 生命周期边界：随游戏或编辑器进程加载启动，进程退出时卸载。

#pragma once

#include "Modules/ModuleManager.h"

/**
 * HeroKillData 运行时模块入口类。
 * 职责：向 UE 模块系统注册 HeroKillData 生命周期回调。
 */
class FHeroKillDataModule : public IModuleInterface
{
public:
	/** 模块启动回调。 */
	virtual void StartupModule() override;

	/** 模块卸载回调。 */
	virtual void ShutdownModule() override;
};
