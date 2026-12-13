// 版权与工程归属：HeroKill
// 职责：实现 GameData 根目录定位和防路径穿越解析。从整批加载文件拆出，避免加载器继续堆高。
// 依赖：HeroKillGameDataLoader.h、UE Core 路径工具。
// 生命周期边界：无状态静态函数。失败时清空输出路径并写入诊断。

#include "StaticData/HeroKillGameDataLoader.h"

#include "Misc/Paths.h"

FString FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir()
{
	FString RootDir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectContentDir(), TEXT("GameData")));
	FPaths::CollapseRelativeDirectories(RootDir);
	FPaths::NormalizeDirectoryName(RootDir);
	return RootDir;
}

bool FHeroKillGameDataPathResolver::TryResolveSafePath(
	const FString& BaseRootDir,
	const FString& RelativePath,
	FString& OutFullPath,
	FHeroKillDataDiagnostic& OutDiagnostic)
{
	OutFullPath.Reset();

	if (BaseRootDir.IsEmpty())
	{
		OutDiagnostic = { RelativePath, TEXT("<root>"), TEXT("relativePath"), TEXT("GameData 根目录路径为空") };
		return false;
	}

	if (RelativePath.IsEmpty())
	{
		OutDiagnostic = { RelativePath, TEXT("<root>"), TEXT("relativePath"), TEXT("相对路径不得为空") };
		return false;
	}

	// 严禁绝对路径、盘符、UNC 路径或前导斜杠绕过根目录限制
	if (!FPaths::IsRelative(RelativePath) ||
		RelativePath.StartsWith(TEXT("/")) ||
		RelativePath.StartsWith(TEXT("\\")) ||
		RelativePath.Contains(TEXT(":")))
	{
		OutDiagnostic = { RelativePath, TEXT("<root>"), TEXT("relativePath"), TEXT("禁止绝对路径或盘符路径越权访问 GameData 外部目录") };
		return false;
	}

	// 逐段校验相对路径：禁止末尾斜杠、空段以及 . / .. 目录跳转段
	FString SlashRelative = RelativePath;
	SlashRelative.ReplaceInline(TEXT("\\"), TEXT("/"));
	if (SlashRelative.EndsWith(TEXT("/")))
	{
		OutDiagnostic = { RelativePath, TEXT("<root>"), TEXT("relativePath"), TEXT("相对路径必须指向具体文件，不得以目录分隔符结尾") };
		return false;
	}
	TArray<FString> Segments;
	SlashRelative.ParseIntoArray(Segments, TEXT("/"), false);
	for (const FString& Seg : Segments)
	{
		if (Seg.IsEmpty() || Seg == TEXT(".") || Seg == TEXT(".."))
		{
			OutDiagnostic = { RelativePath, TEXT("<root>"), TEXT("relativePath"), TEXT("检测到非法相对路径段（空段、. 或 ..），已拒绝访问") };
			return false;
		}
	}

	// 规范化根目录并强制补齐结尾斜杠，避免兄弟目录前缀碰撞（如 GameData2 伪装 GameData）
	FString NormalizedRoot = FPaths::ConvertRelativePathToFull(BaseRootDir);
	FPaths::CollapseRelativeDirectories(NormalizedRoot);
	FPaths::NormalizeDirectoryName(NormalizedRoot);
	const FString RootPrefixWithSlash = NormalizedRoot + TEXT("/");

	// 组合并折叠相对路径后，必须严格位于 RootPrefixWithSlash 内部
	FString CandidatePath = FPaths::ConvertRelativePathToFull(FPaths::Combine(NormalizedRoot, RelativePath));
	if (!FPaths::CollapseRelativeDirectories(CandidatePath))
	{
		OutDiagnostic = { RelativePath, TEXT("<root>"), TEXT("relativePath"), TEXT("相对路径包含非法目录跳转，无法安全规范化") };
		return false;
	}
	FPaths::NormalizeFilename(CandidatePath);

	// 同时拦截含 .. 段残留或折叠后逃逸出根目录的路径
	if (CandidatePath.Contains(TEXT("/../")) ||
		CandidatePath.EndsWith(TEXT("/..")) ||
		!CandidatePath.StartsWith(RootPrefixWithSlash, ESearchCase::IgnoreCase) ||
		CandidatePath.Len() <= RootPrefixWithSlash.Len())
	{
		OutDiagnostic = { RelativePath, TEXT("<root>"), TEXT("relativePath"), TEXT("检测到越界相对路径（路径穿越），已拒绝访问 GameData 根目录之外的文件") };
		return false;
	}

	OutFullPath = MoveTemp(CandidatePath);
	return true;
}
