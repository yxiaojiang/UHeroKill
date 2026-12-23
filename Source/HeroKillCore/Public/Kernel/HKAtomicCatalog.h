// 版权与工程归属：HeroKill
// 职责：定义 HK-CORE-006 全部 13 族 164 项原子时刻枚举、唯一归属与写点目录、旧时机字符串映射与目录完整性校验接口。
// 依赖：仅依赖 UE Core 与 HeroKillSkillCapabilityQuery.h。零 UObject、零浮点、零 I/O。
// 生命周期边界：纯只读静态目录与值类型查询，线程安全且无运行期可变全局状态。

#pragma once

#include "CoreMinimal.h"

/**
 * 原子时刻所属 13 族分类。
 */
enum class EHKAtomicFamily : uint8
{
	None = 0,
	G, // 开局与局轮 (8)
	T, // 回合与六阶段 (14)
	D, // 摸牌与回收 (8)
	M, // 移牌与归属 (19)
	C, // 出牌与响应 (15)
	A, // 指定与攻防 (19)
	H, // 伤害与体力 (17)
	L, // 濒死死亡与复活 (12)
	J, // 判定及延时 (11)
	N, // 锦囊与反制 (15)
	S, // 技能、交互与状态 (17)
	P, // 概率与统计 (4)
	Q  // 调度控制 (5)
};

/**
 * 原子时刻四分类（前/后/查/记）。
 * 职责：严格区分可派发触发窗口（Before/After）与零发动只读/内部记录（Query/Record）。
 */
enum class EHKAtomicCategory : uint8
{
	Before = 0, // 前：有明文资格才能改写的规则窗口
	After,      // 后：不可回滚的事实或其投影
	Query,      // 查：只读规则计算，不能发动效果
	Record      // 记：内部记录或终止信号，禁止订阅
};

/**
 * 13 族 164 项业务原子时刻封闭枚举（外加受限测试事实保留项，不计入 164 目录）。
 */
enum class EHKAtomicMoment : uint16
{
	None = 0,

	// G 族：开局与局轮 (8)
	G01, G02, G03, G04, G05, G06, G07, G08,

	// T 族：回合与六阶段 (14)
	T01, T02, T03, T04, T05, T06, T07, T08, T09, T10, T11, T12, T13, T14,

	// D 族：摸牌与回收 (8)
	D01, D02, D03, D04, D05, D06, D07, D08,

	// M 族：移牌与归属 (19)
	M01, M02, M03, M04, M05, M06, M07, M08, M09, M10,
	M11, M12, M13, M14, M15, M16, M17, M18, M19,

	// C 族：出牌与响应 (15)
	C01, C02, C03, C04, C05, C06, C07, C08, C09, C10,
	C11, C12, C13, C14, C15,

	// A 族：指定与攻防 (19)
	A01, A02, A03, A04, A05, A06, A07, A08, A09, A10,
	A11, A12, A13, A14, A15, A16, A17, A18, A19,

	// H 族：伤害与体力 (17)
	H01, H02, H03, H04, H05, H06, H07, H08, H09, H10,
	H11, H12, H13, H14, H15, H16, H17,

	// L 族：濒死死亡与复活 (12)
	L01, L02, L03, L04, L05, L06, L07, L08, L09, L10,
	L11, L12,

	// J 族：判定及延时 (11)
	J01, J02, J03, J04, J05, J06, J07, J08, J09, J10,
	J11,

	// N 族：锦囊与反制 (15)
	N01, N02, N03, N04, N05, N06, N07, N08, N09, N10,
	N11, N12, N13, N14, N15,

	// S 族：技能、交互与状态 (17)
	S01, S02, S03, S04, S05, S06, S07, S08, S09, S10,
	S11, S12, S13, S14, S15, S16, S17,

	// P 族：概率与统计 (4)
	P01, P02, P03, P04,

	// Q 族：调度控制 (5)
	Q01, Q02, Q03, Q04, Q05,

	/** 受限测试受控事实类别（006-05.26 隔离保留，不占 164 业务目录，业务构造入口一律拒绝）。 */
	TestControlledFact = 250
};

/**
 * 写点接入状态（区分新内核已接入、待 M3～M5 接入与仅夹具）。
 */
enum class EHKWritePointStatus : uint8
{
	ImplementedInKernel = 0,
	PlannedForM3,
	PlannedForM4,
	PlannedForM5,
	FixtureOnly
};

/**
 * 单个原子时刻的目录元数据描述。
 * 职责：记录唯一编号、分类、判定单位、唯一写点发布者、接入状态、首次验证里程碑与正式复验步。
 */
struct HEROKILLCORE_API FHKAtomicMomentDescriptor
{
	EHKAtomicMoment Moment = EHKAtomicMoment::None;
	EHKAtomicFamily Family = EHKAtomicFamily::None;
	EHKAtomicCategory Category = EHKAtomicCategory::Record;
	FString Code;
	FString Semantic;
	FString Unit;
	FString WritePointOwner;
	EHKWritePointStatus WritePointStatus = EHKWritePointStatus::ImplementedInKernel;
	FString FirstVerifyMilestone;
	FString FormalReverifyStep;
	bool bFixtureOnly = false;

	/** 前/后两类拥有触发派发职责，查/记两类严格零发动。 */
	bool HasDispatchResponsibility() const
	{
		return Category == EHKAtomicCategory::Before || Category == EHKAtomicCategory::After;
	}
};

/**
 * 13 族 164 项原子时刻唯一目录与校验入口。
 */
class HEROKILLCORE_API FHKAtomicCatalog
{
public:
	static constexpr int32 ExpectedCatalogCount = 164;

	/** 返回完整只读 164 项原子时刻目录。 */
	static const TArray<FHKAtomicMomentDescriptor>& GetAllEntries();

	/** 按枚举查找目录项；TestControlledFact 或 None 返回 nullptr。 */
	static const FHKAtomicMomentDescriptor* FindByMoment(EHKAtomicMoment Moment);

	/** 按规范编号（如 "G01"、"M07"、"Q05"）查找目录项。 */
	static const FHKAtomicMomentDescriptor* FindByCode(const FString& Code);

	/** 判断给定枚举是否属于合法的 164 项业务目录之一。 */
	static bool IsBusinessMoment(EHKAtomicMoment Moment);

	/**
	 * 校验一组目录条目是否精确闭合 164 项、编号唯一、单位非空、归属合法且无悬空引用。
	 * 参数：Entries - 待检目录集；OutErrors - 失败诊断明细。
	 * 返回值：全部合法返回 true；任意缺项、重号或非法定义返回 false。
	 */
	static bool ValidateCatalogEntries(
		const TArray<FHKAtomicMomentDescriptor>& Entries,
		TArray<FString>& OutErrors);

	/**
	 * 校验一组时刻引用（如技能订阅或追踪项）是否全部指向已注册业务时刻。
	 * 参数：Codes - 待检时刻编号列表；OutErrors - 悬空引用诊断。
	 * 返回值：全部可达返回 true。
	 */
	static bool ValidateMomentReferences(
		const TArray<FString>& Codes,
		TArray<FString>& OutErrors);

	/**
	 * 将旧时机字符串或规范时刻编号集中映射到 EHKAtomicMoment。
	 * 参数：
	 * - TimingText：输入时机文本（空串按旧主动技语义标记 bOutIsEmptyActive = true）。
	 * - OutMoment：解析结果。
	 * - bOutIsEmptyActive：输入为空串时为 true。
	 * - OutError：未知或测试保留时机时返回中文诊断。
	 * 返回值：解析合法返回 true；非法或测试保留时机返回 false。
	 */
	static bool TryParseBusinessTiming(
		const FString& TimingText,
		EHKAtomicMoment& OutMoment,
		bool& bOutIsEmptyActive,
		FString& OutError);
};
