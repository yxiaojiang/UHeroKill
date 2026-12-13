// 版权与工程归属：HeroKill
// 职责：配置纯原生 C++ 规则核心模块 HeroKillCore 的构建依赖。
// 依赖：仅允许依赖 UE Core，严禁引入 CoreUObject/Engine/UMG/Slate/GameplayAbilities。
// 生命周期边界：仅在 UBT 构建生成阶段被加载解析。

using UnrealBuildTool;

/// <summary>
/// HeroKillCore 纯原生 C++ 规则核心模块构建规则。
/// </summary>
public class HeroKillCore : ModuleRules
{
	/// <summary>
	/// 构造模块依赖，强制保持最小依赖红线（仅 Core）。
	/// </summary>
	/// <param name="Target">UBT 传入的只读目标信息。</param>
	public HeroKillCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// 核心硬边界：仅依赖 UE Core，确保热路径零 UObject 分配与完全无头可测
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core"
		});
	}
}
