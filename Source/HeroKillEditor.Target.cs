// 版权与工程归属：HeroKill
// 职责：定义编辑器与无头自动化测试目标（Editor），装配运行时模块与 Editor 专属测试模块。
// 依赖：UnrealBuildTool。
// 生命周期边界：仅在 UBT 构建生成阶段被加载解析，不参与正式客户端分发。

using UnrealBuildTool;
using System.Collections.Generic;

/// <summary>
/// HeroKill 编辑器与自动化测试构建目标。
/// </summary>
public class HeroKillEditorTarget : TargetRules
{
	/// <summary>
	/// 构造编辑器目标规则，装配 HeroKillCore、HeroKill 与 HeroKillTests 三模块。
	/// </summary>
	/// <param name="Target">UBT 传入的目标上下文信息。</param>
	public HeroKillEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_4;

		ExtraModuleNames.AddRange(new string[]
		{
			"HeroKillCore",
			"HeroKillData",
			"HeroKill",
			"HeroKillTests"
		});
	}
}
