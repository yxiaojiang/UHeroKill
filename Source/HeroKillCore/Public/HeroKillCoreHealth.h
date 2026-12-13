// 版权与工程归属：HeroKill
// 职责：提供 Step 01 最小纯 C++ 核心健康检查数据结构与查询接口。
// 依赖：仅依赖 UE Core（CoreMinimal.h），零 UObject/UWorld/UI 依赖。
// 生命周期边界：纯值类型与无状态静态查询，可在任意线程与无头测试环境中安全调用。

#pragma once

#include "CoreMinimal.h"

/**
 * 核心模块健康检查结果快照（纯值类型）。
 * 职责：向调用方与自动化测试暴露核心模块版本号、就绪标志与诊断标识。
 */
struct HEROKILLCORE_API FHeroKillCoreHealthInfo
{
	/** 核心模块是否处于健康就绪状态。 */
	bool bHealthy = false;

	/** 核心规则契约版本号（Step 01 初始基线为 1）。 */
	int32 CoreVersion = 0;

	/** 供日志与自动化测试核验的纯文本诊断标识。 */
	FString DiagnosticTag;
};

/**
 * HeroKillCore 最小健康检查工具类。
 * 职责：验证纯 C++ 核心模块加载、导出符号与基础无状态调用链路。
 * 依赖：仅依赖 FHeroKillCoreModule 与 FModuleManager（UE Core）。
 * 生命周期边界：全静态无状态接口，不分配堆对象。
 */
class HEROKILLCORE_API FHeroKillCoreHealth
{
public:
	/**
	 * 执行核心模块最小健康检查。
	 * 返回值：包含模块启动状态、基线版本号与诊断标识的快照对象；不抛出异常。
	 */
	static FHeroKillCoreHealthInfo CheckHealth();
};
