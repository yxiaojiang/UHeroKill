// 版权与工程归属：HeroKill
// 职责：声明 GameData 安全路径解析器（防路径穿越）与静态 JSON 整批原子加载校验器。
// 依赖：HeroKillGameDataTypes.h（UE Core + HeroKillCore）。
// 生命周期边界：全静态无状态加载校验接口，不持有全局快照，每次调用独立产出结果。

#pragma once

#include "CoreMinimal.h"
#include "StaticData/HeroKillGameDataTypes.h"

/**
 * GameData 静态数据安全路径解析器。
 * 职责：统一通过 ProjectContentDir()/GameData 解析根目录，并严格阻止任何越出根目录的路径穿越访问。
 */
class HEROKILLDATA_API FHeroKillGameDataPathResolver
{
public:
	/**
	 * 获取当前工程默认的静态数据根目录（FPaths::ProjectContentDir() / TEXT("GameData") 的规范化绝对路径）。
	 * 返回值：规范化后的 GameData 根目录完整路径。
	 */
	static FString GetDefaultGameDataRootDir();

	/**
	 * 将相对路径安全解析至 BaseRootDir 内部，严禁绝对路径、盘符前缀与任何越出根目录的相对跳转（..）。
	 * 参数：
	 *   BaseRootDir - 允许访问的 GameData 根目录；
	 *   RelativePath - 待解析的相对路径；
	 *   OutFullPath - 校验通过时输出规范化后的完整路径，失败时清空；
	 *   OutDiagnostic - 校验失败时输出结构化诊断（字段名为 relativePath）。
	 * 返回值：路径安全且严格位于 BaseRootDir 内部时返回 true，否则返回 false。
	 */
	static bool TryResolveSafePath(
		const FString& BaseRootDir,
		const FString& RelativePath,
		FString& OutFullPath,
		FHeroKillDataDiagnostic& OutDiagnostic);
};

/**
 * 静态 JSON 整批原子加载与校验器。
 * 职责：读取并反序列化规则、卡牌与牌表 JSON，执行格式版本、字段类型、唯一性、跨文件引用与牌表展开全量校验。
 */
class HEROKILLDATA_API FHeroKillGameDataLoader
{
public:
	/** 当前支持的顶层数据格式主版本号（与 Step 02 冻结 Schema 保持一致）。 */
	static constexpr int32 SupportedFormatVersion = 1;

	/**
	 * 从指定 GameData 根目录执行整批静态数据加载与原子校验。
	 * 参数：
	 *   GameDataRootDir - GameData 根目录路径（可注入隔离测试目录）；
	 *   Request - 本批次包含的规则、卡牌与牌表相对路径配置。
	 * 返回值：全部通过时返回携带只读快照的成功结果；任一环节失败则返回精确定位的诊断列表且快照为空。
	 */
	static FHeroKillDataLoadResult LoadAndValidateBatch(
		const FString& GameDataRootDir,
		const FHeroKillDataBatchRequest& Request);
};
