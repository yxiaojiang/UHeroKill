// 版权与工程归属：HeroKill
// 职责：声明 HeroKillCore 纯原生 C++ 核心模块入口与日志类别。
// 依赖：仅依赖 UE Core（Modules/ModuleManager.h、Logging/LogMacros.h）。
// 生命周期边界：随 UE 模块管理器启动与卸载，不持有任何 UObject 或场景引用。

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

DECLARE_LOG_CATEGORY_EXTERN(LogHeroKillCore, Log, All);

/**
 * HeroKillCore 纯原生 C++ 规则核心模块接口。
 * 职责：负责核心规则模块的生命周期挂载，不绑定任何 UWorld/UI 状态。
 */
class HEROKILLCORE_API FHeroKillCoreModule final : public IModuleInterface
{
public:
	/** 模块启动回调：标记核心模块进入就绪态。 */
	virtual void StartupModule() override;

	/** 模块卸载回调：清理核心模块运行态标志。 */
	virtual void ShutdownModule() override;

	/**
	 * 查询核心模块当前是否已完成启动。
	 * 返回值：true 表示模块已启动且尚未卸载。
	 */
	bool IsStarted() const { return bStarted; }

private:
	/** 记录模块当前启动状态，供健康检查与测试探针核验。 */
	bool bStarted = false;
};
