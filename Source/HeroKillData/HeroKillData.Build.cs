// 版权与工程归属：HeroKill
// 职责：配置静态数据加载与原子校验运行时模块 HeroKillData 的构建依赖。
// 依赖：公开依赖 UE Core 与 HeroKillCore，私有依赖 UE Json；不引入 UMG/Slate/Engine/GameplayAbilities。
// 生命周期边界：仅在 UBT 构建生成阶段被加载解析，作为 Runtime 模块随正式客户端与编辑器加载。

using UnrealBuildTool;

/// <summary>
/// HeroKillData 静态数据加载与持久化运行时模块构建规则。
/// </summary>
public class HeroKillData : ModuleRules
{
	/// <summary>
	/// 构造模块依赖，仅引入 Core、HeroKillCore 与内置 Json 模块。
	/// </summary>
	/// <param name="Target">UBT 传入的只读目标信息。</param>
	public HeroKillData(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"HeroKillCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Json",
			"SQLiteCore"
		});
	}
}
