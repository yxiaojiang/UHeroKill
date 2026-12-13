// 版权与工程归属：HeroKill
// 职责：实现 GameData 防路径穿越路径解析与规则/卡牌/牌表 JSON 的整批原子读取、反序列化及全量校验。
// 依赖：HeroKillGameDataLoader.h、HeroKillCore 卡牌/牌表模型、UE Core 与 UE Json。
// 生命周期边界：纯同步无状态函数，校验全部通过才产出只读快照，任一失败返回结构化诊断列表。

#include "StaticData/HeroKillGameDataLoader.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace HeroKillDataLoaderInternal
{
	/**
	 * 向诊断列表追加一条结构化错误记录（文件路径 + 条目 ID + 字段名 + 中文原因）。
	 */
	void AddDiagnostic(
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		const FString& FilePath,
		const FString& EntryId,
		const FString& FieldName,
		const FString& Reason)
	{
		FHeroKillDataDiagnostic Diag;
		Diag.FilePath = FilePath;
		Diag.EntryId = EntryId;
		Diag.FieldName = FieldName;
		Diag.Reason = Reason;
		OutDiagnostics.Add(MoveTemp(Diag));
	}

	/** 严格读取必填字符串字段（可选允许空串），类型不符或缺失时记录结构化诊断。 */
	bool ReadStringField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		FString& OutValue,
		bool bAllowEmpty = false)
	{
		const TSharedPtr<FJsonValue> Val = Obj.IsValid() ? Obj->TryGetField(FieldName) : nullptr;
		if (!Val.IsValid() || Val->Type != EJson::String || !Val->TryGetString(OutValue))
		{
			AddDiagnostic(OutDiagnostics, FilePath, EntryId, FieldName, TEXT("必填字符串字段缺失或类型错误"));
			return false;
		}
		if (!bAllowEmpty && OutValue.IsEmpty())
		{
			AddDiagnostic(OutDiagnostics, FilePath, EntryId, FieldName, TEXT("必填字符串字段不得为空"));
			return false;
		}
		return true;
	}

	/**
	 * 基于 JSON 原始数字文本执行无损严格整数解析：
	 * 在转换为任何浮点或窄化整数前，按 RFC 8259 数字语法精确判断数学整数语义（不丢失任意位数精度）并核验 int32 范围。
	 */
	bool TryParseExactJsonIntegerToInt32(
		const FString& RawNumberText,
		int32& OutValue,
		FString& OutReason)
	{
		const int32 Len = RawNumberText.Len();
		if (Len == 0)
		{
			OutReason = TEXT("数字文本为空");
			return false;
		}

		int32 Pos = 0;
		bool bNegative = false;
		if (RawNumberText[Pos] == TEXT('-'))
		{
			bNegative = true;
			++Pos;
		}

		// 解析整数部分（必填，至少 1 位十进制数字）
		const int32 IntStart = Pos;
		while (Pos < Len && RawNumberText[Pos] >= TEXT('0') && RawNumberText[Pos] <= TEXT('9'))
		{
			++Pos;
		}
		if (Pos == IntStart)
		{
			OutReason = FString::Printf(TEXT("非法数字格式 %s"), *RawNumberText);
			return false;
		}

		FString Digits;
		Digits.Reserve(Len);
		for (int32 i = IntStart; i < Pos; ++i)
		{
			Digits.AppendChar(RawNumberText[i]);
		}

		// 解析可选小数部分
		int64 FracLen = 0;
		if (Pos < Len && RawNumberText[Pos] == TEXT('.'))
		{
			++Pos;
			const int32 FracStart = Pos;
			while (Pos < Len && RawNumberText[Pos] >= TEXT('0') && RawNumberText[Pos] <= TEXT('9'))
			{
				Digits.AppendChar(RawNumberText[Pos]);
				++Pos;
			}
			if (Pos == FracStart)
			{
				OutReason = FString::Printf(TEXT("非法小数格式 %s"), *RawNumberText);
				return false;
			}
			FracLen = static_cast<int64>(Pos - FracStart);
		}

		// 解析可选科学计数法指数部分（使用饱和累加防止超大指数溢出 int64）
		int64 Exponent = 0;
		if (Pos < Len && (RawNumberText[Pos] == TEXT('e') || RawNumberText[Pos] == TEXT('E')))
		{
			++Pos;
			bool bExpNegative = false;
			if (Pos < Len && (RawNumberText[Pos] == TEXT('+') || RawNumberText[Pos] == TEXT('-')))
			{
				bExpNegative = (RawNumberText[Pos] == TEXT('-'));
				++Pos;
			}
			const int32 ExpStart = Pos;
			constexpr int64 ExpClamp = 1000000000LL;
			while (Pos < Len && RawNumberText[Pos] >= TEXT('0') && RawNumberText[Pos] <= TEXT('9'))
			{
				const int64 Digit = static_cast<int64>(RawNumberText[Pos] - TEXT('0'));
				if (Exponent < ExpClamp)
				{
					Exponent = FMath::Min(ExpClamp, Exponent * 10 + Digit);
				}
				++Pos;
			}
			if (Pos == ExpStart)
			{
				OutReason = FString::Printf(TEXT("非法科学计数法指数格式 %s"), *RawNumberText);
				return false;
			}
			if (bExpNegative)
			{
				Exponent = -Exponent;
			}
		}

		if (Pos != Len)
		{
			OutReason = FString::Printf(TEXT("数字文本包含非法后缀字符 %s"), *RawNumberText);
			return false;
		}

		// 规范化有效数字位：去除前导零与尾随零，并以 10^Scale 表示精确值
		int32 FirstNonZero = 0;
		while (FirstNonZero < Digits.Len() && Digits[FirstNonZero] == TEXT('0'))
		{
			++FirstNonZero;
		}
		// 全部数字位均为 0（如 0、-0、0.000、0e-999）在数学上精确等于整数 0
		if (FirstNonZero == Digits.Len())
		{
			OutValue = 0;
			return true;
		}

		int32 LastNonZero = Digits.Len() - 1;
		while (LastNonZero > FirstNonZero && Digits[LastNonZero] == TEXT('0'))
		{
			--LastNonZero;
		}
		const int64 TrailingZeros = static_cast<int64>((Digits.Len() - 1) - LastNonZero);
		const int64 Scale = Exponent - FracLen + TrailingZeros;

		// 若 10 的幂次仍为负，说明存在非零小数位（例如 4.0000000000000001），严格拒绝
		if (Scale < 0)
		{
			OutReason = FString::Printf(TEXT("字段必须为精确整数，检测到非整数值 %s"), *RawNumberText);
			return false;
		}

		// int32 最大十进制位数为 10 位，超过 10 位必然越界
		const int64 SigLen = static_cast<int64>(LastNonZero - FirstNonZero + 1);
		if (Scale > 10 || (SigLen + Scale) > 10)
		{
			OutReason = FString::Printf(TEXT("整数字段 %s 超出 int32 合法范围"), *RawNumberText);
			return false;
		}

		uint64 Magnitude = 0;
		for (int32 i = FirstNonZero; i <= LastNonZero; ++i)
		{
			Magnitude = Magnitude * 10ULL + static_cast<uint64>(Digits[i] - TEXT('0'));
		}
		for (int64 i = 0; i < Scale; ++i)
		{
			Magnitude *= 10ULL;
		}

		constexpr uint64 MaxPosInt32 = static_cast<uint64>(TNumericLimits<int32>::Max());
		constexpr uint64 MaxNegInt32Abs = MaxPosInt32 + 1ULL;
		if (bNegative)
		{
			if (Magnitude > MaxNegInt32Abs)
			{
				OutReason = FString::Printf(TEXT("整数字段 %s 超出 int32 合法范围"), *RawNumberText);
				return false;
			}
			OutValue = (Magnitude == MaxNegInt32Abs) ? TNumericLimits<int32>::Min() : -static_cast<int32>(Magnitude);
		}
		else
		{
			if (Magnitude > MaxPosInt32)
			{
				OutReason = FString::Printf(TEXT("整数字段 %s 超出 int32 合法范围"), *RawNumberText);
				return false;
			}
			OutValue = static_cast<int32>(Magnitude);
		}
		return true;
	}

	/**
	 * 共用严格整数校验：要求 JSON 值为 Number 且保留的原始数字文本在数学上为精确整数并落在 int32 范围内。
	 */
	bool TryExtractStrictInt32(
		const TSharedPtr<FJsonValue>& Val,
		int32& OutValue,
		FString& OutReason)
	{
		FString RawNumberText;
		if (!Val.IsValid() || Val->Type != EJson::Number || !Val->TryGetString(RawNumberText))
		{
			OutReason = TEXT("必填整数字段缺失或类型错误");
			return false;
		}
		return TryParseExactJsonIntegerToInt32(RawNumberText, OutValue, OutReason);
	}

	/** 严格读取必填整数字段（复用共用严格整数校验，拒绝小数、字符串与布尔隐式转换）。 */
	bool ReadIntField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		int32& OutValue)
	{
		const TSharedPtr<FJsonValue> Val = Obj.IsValid() ? Obj->TryGetField(FieldName) : nullptr;
		FString Reason;
		if (!TryExtractStrictInt32(Val, OutValue, Reason))
		{
			AddDiagnostic(OutDiagnostics, FilePath, EntryId, FieldName, Reason);
			return false;
		}
		return true;
	}

	/** 严格读取必填布尔字段。 */
	bool ReadBoolField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		bool& OutValue)
	{
		const TSharedPtr<FJsonValue> Val = Obj.IsValid() ? Obj->TryGetField(FieldName) : nullptr;
		if (!Val.IsValid() || Val->Type != EJson::Boolean || !Val->TryGetBool(OutValue))
		{
			AddDiagnostic(OutDiagnostics, FilePath, EntryId, FieldName, TEXT("必填布尔字段缺失或类型错误"));
			return false;
		}
		return true;
	}

	/** 严格读取必填数组字段（可选要求非空）。 */
	bool ReadArrayField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		const TArray<TSharedPtr<FJsonValue>>*& OutArray,
		bool bRequireNonEmpty = false)
	{
		const TSharedPtr<FJsonValue> Val = Obj.IsValid() ? Obj->TryGetField(FieldName) : nullptr;
		if (!Val.IsValid() || Val->Type != EJson::Array || !Val->TryGetArray(OutArray) || OutArray == nullptr)
		{
			AddDiagnostic(OutDiagnostics, FilePath, EntryId, FieldName, TEXT("必填数组字段缺失或类型错误"));
			return false;
		}
		if (bRequireNonEmpty && OutArray->Num() == 0)
		{
			AddDiagnostic(OutDiagnostics, FilePath, EntryId, FieldName, TEXT("数组字段不得为空"));
			return false;
		}
		return true;
	}

	/**
	 * 读取、反序列化单个 JSON 文件，并校验顶层元数据（formatVersion/contentVersion/dataScope）。
	 */
	bool LoadAndValidateJsonFile(
		const FString& FullPath,
		const FString& LogicalFilePath,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		TSharedPtr<FJsonObject>& OutRoot,
		int32& OutFormatVersion,
		FString& OutContentVersion,
		FString& OutDataScope)
	{
		FString RawText;
		if (!FFileHelper::LoadFileToString(RawText, *FullPath))
		{
			AddDiagnostic(OutDiagnostics, LogicalFilePath, TEXT("<root>"), TEXT("<file>"), TEXT("静态数据文件缺失或无法读取"));
			return false;
		}

		// 启用 StoreNumbersAsStrings 保留 JSON 原始数字文本，避免反序列化阶段先转 double 丢失小数精度
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(RawText);
		if (!FJsonSerializer::Deserialize(Reader, OutRoot, FJsonSerializer::EFlags::StoreNumbersAsStrings) || !OutRoot.IsValid())
		{
			AddDiagnostic(OutDiagnostics, LogicalFilePath, TEXT("<root>"), TEXT("<json>"), TEXT("JSON 语法损坏，反序列化失败"));
			return false;
		}

		bool bHeaderOk = true;
		if (ReadIntField(OutRoot, TEXT("formatVersion"), LogicalFilePath, TEXT("<root>"), OutDiagnostics, OutFormatVersion))
		{
			if (OutFormatVersion != FHeroKillGameDataLoader::SupportedFormatVersion)
			{
				AddDiagnostic(
					OutDiagnostics,
					LogicalFilePath,
					TEXT("<root>"),
					TEXT("formatVersion"),
					FString::Printf(TEXT("不支持的格式版本 %d（当前仅支持 %d）"), OutFormatVersion, FHeroKillGameDataLoader::SupportedFormatVersion));
				bHeaderOk = false;
			}
		}
		else
		{
			bHeaderOk = false;
		}

		if (!ReadStringField(OutRoot, TEXT("contentVersion"), LogicalFilePath, TEXT("<root>"), OutDiagnostics, OutContentVersion))
		{
			bHeaderOk = false;
		}

		if (ReadStringField(OutRoot, TEXT("dataScope"), LogicalFilePath, TEXT("<root>"), OutDiagnostics, OutDataScope))
		{
			// 严格区分大小写校验作用域枚举值，避免 UE FString 默认不区分大小写放过 demo/official
			if (!OutDataScope.Equals(TEXT("DEMO"), ESearchCase::CaseSensitive) &&
				!OutDataScope.Equals(TEXT("OFFICIAL"), ESearchCase::CaseSensitive))
			{
				AddDiagnostic(
					OutDiagnostics,
					LogicalFilePath,
					TEXT("<root>"),
					TEXT("dataScope"),
					FString::Printf(TEXT("非法数据作用域 %s（仅允许 DEMO 或 OFFICIAL）"), *OutDataScope));
				bHeaderOk = false;
			}
		}
		else
		{
			bHeaderOk = false;
		}

		return bHeaderOk;
	}

	/**
	 * 将 JSON 效果参数对象解析为纯 C++ 强类型 FHeroKillEffectParamValue 字典。
	 */
	void ParseEffectParams(
		const TSharedPtr<FJsonObject>& ParamsObj,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		TMap<FString, FHeroKillEffectParamValue>& OutParams)
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : ParamsObj->Values)
		{
			if (Pair.Key.IsEmpty() || !Pair.Value.IsValid())
			{
				AddDiagnostic(OutDiagnostics, FilePath, EntryId, TEXT("params"), TEXT("效果参数名或参数值为空"));
				continue;
			}

			switch (Pair.Value->Type)
			{
			case EJson::Number:
			{
				int32 StrictInt = 0;
				FString Reason;
				if (!TryExtractStrictInt32(Pair.Value, StrictInt, Reason))
				{
					AddDiagnostic(OutDiagnostics, FilePath, EntryId, FString::Printf(TEXT("params.%s"), *Pair.Key), Reason);
					break;
				}
				OutParams.Add(Pair.Key, FHeroKillEffectParamValue::MakeInt(StrictInt));
				break;
			}
			case EJson::String:
			{
				FString StrVal;
				Pair.Value->TryGetString(StrVal);
				OutParams.Add(Pair.Key, FHeroKillEffectParamValue::MakeString(MoveTemp(StrVal)));
				break;
			}
			case EJson::Boolean:
			{
				bool bVal = false;
				Pair.Value->TryGetBool(bVal);
				OutParams.Add(Pair.Key, FHeroKillEffectParamValue::MakeBool(bVal));
				break;
			}
			default:
				AddDiagnostic(OutDiagnostics, FilePath, EntryId, FString::Printf(TEXT("params.%s"), *Pair.Key), TEXT("不支持的效果参数 JSON 类型（仅支持整数、字符串、布尔）"));
				break;
			}
		}
	}
}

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

FHeroKillDataLoadResult FHeroKillGameDataLoader::LoadAndValidateBatch(
	const FString& GameDataRootDir,
	const FHeroKillDataBatchRequest& Request)
{
	using namespace HeroKillDataLoaderInternal;

	FHeroKillDataLoadResult Result;
	TArray<FHeroKillDataDiagnostic>& Diagnostics = Result.Diagnostics;

	// 1. 先执行全部路径的安全边界解析，阻止任意路径穿越
	FString RulesFullPath;
	FString CardsFullPath;
	FString DecksFullPath;
	FHeroKillDataDiagnostic PathDiag;

	const bool bRulesPathOk = FHeroKillGameDataPathResolver::TryResolveSafePath(GameDataRootDir, Request.RulesRelativePath, RulesFullPath, PathDiag);
	if (!bRulesPathOk)
	{
		Diagnostics.Add(PathDiag);
	}

	const bool bCardsPathOk = FHeroKillGameDataPathResolver::TryResolveSafePath(GameDataRootDir, Request.CardsRelativePath, CardsFullPath, PathDiag);
	if (!bCardsPathOk)
	{
		Diagnostics.Add(PathDiag);
	}

	const bool bDecksPathOk = FHeroKillGameDataPathResolver::TryResolveSafePath(GameDataRootDir, Request.DecksRelativePath, DecksFullPath, PathDiag);
	if (!bDecksPathOk)
	{
		Diagnostics.Add(PathDiag);
	}

	if (!bRulesPathOk || !bCardsPathOk || !bDecksPathOk)
	{
		return Result;
	}

	// 2. 加载并校验三类 JSON 的语法与顶层版本元数据
	TSharedPtr<FJsonObject> RulesRoot;
	TSharedPtr<FJsonObject> CardsRoot;
	TSharedPtr<FJsonObject> DecksRoot;

	int32 RulesFormat = 0, CardsFormat = 0, DecksFormat = 0;
	FString RulesContentVer, CardsContentVer, DecksContentVer;
	FString RulesScope, CardsScope, DecksScope;

	const bool bRulesLoaded = LoadAndValidateJsonFile(RulesFullPath, Request.RulesRelativePath, Diagnostics, RulesRoot, RulesFormat, RulesContentVer, RulesScope);
	const bool bCardsLoaded = LoadAndValidateJsonFile(CardsFullPath, Request.CardsRelativePath, Diagnostics, CardsRoot, CardsFormat, CardsContentVer, CardsScope);
	const bool bDecksLoaded = LoadAndValidateJsonFile(DecksFullPath, Request.DecksRelativePath, Diagnostics, DecksRoot, DecksFormat, DecksContentVer, DecksScope);

	if (!bRulesLoaded || !bCardsLoaded || !bDecksLoaded)
	{
		return Result;
	}

	// 2.5 跨文件批次元数据一致性校验：严格区分大小写比对 contentVersion 与 dataScope，禁止混批发布
	if (!CardsContentVer.Equals(RulesContentVer, ESearchCase::CaseSensitive))
	{
		AddDiagnostic(
			Diagnostics,
			Request.CardsRelativePath,
			TEXT("<root>"),
			TEXT("contentVersion"),
			FString::Printf(TEXT("批次内容版本不一致：卡牌文件为 %s，与规则文件 %s 不匹配"), *CardsContentVer, *RulesContentVer));
	}
	if (!DecksContentVer.Equals(RulesContentVer, ESearchCase::CaseSensitive))
	{
		AddDiagnostic(
			Diagnostics,
			Request.DecksRelativePath,
			TEXT("<root>"),
			TEXT("contentVersion"),
			FString::Printf(TEXT("批次内容版本不一致：牌表文件为 %s，与规则文件 %s 不匹配"), *DecksContentVer, *RulesContentVer));
	}
	if (!CardsScope.Equals(RulesScope, ESearchCase::CaseSensitive))
	{
		AddDiagnostic(
			Diagnostics,
			Request.CardsRelativePath,
			TEXT("<root>"),
			TEXT("dataScope"),
			FString::Printf(TEXT("批次数据作用域不一致：卡牌文件为 %s，与规则文件 %s 不匹配"), *CardsScope, *RulesScope));
	}
	if (!DecksScope.Equals(RulesScope, ESearchCase::CaseSensitive))
	{
		AddDiagnostic(
			Diagnostics,
			Request.DecksRelativePath,
			TEXT("<root>"),
			TEXT("dataScope"),
			FString::Printf(TEXT("批次数据作用域不一致：牌表文件为 %s，与规则文件 %s 不匹配"), *DecksScope, *RulesScope));
	}

	TSharedRef<FHeroKillGameDataSnapshot> Snapshot = MakeShared<FHeroKillGameDataSnapshot>();
	Snapshot->FormatVersion = RulesFormat;
	Snapshot->ContentVersion = RulesContentVer;
	Snapshot->DataScope = RulesScope;

	// 3. 解析规则注册表与已注册效果处理器白名单
	ReadStringField(RulesRoot, TEXT("ruleSetId"), Request.RulesRelativePath, TEXT("<root>"), Diagnostics, Snapshot->RuleSetId);

	const TArray<TSharedPtr<FJsonValue>>* HandlersArray = nullptr;
	if (ReadArrayField(RulesRoot, TEXT("effectHandlers"), Request.RulesRelativePath, TEXT("<root>"), Diagnostics, HandlersArray, true))
	{
		for (int32 Idx = 0; Idx < HandlersArray->Num(); ++Idx)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			const FString EntryTag = FString::Printf(TEXT("effectHandlers[%d]"), Idx);
			if (!(*HandlersArray)[Idx].IsValid() || (*HandlersArray)[Idx]->Type != EJson::Object || !(*HandlersArray)[Idx]->TryGetObject(Obj))
			{
				AddDiagnostic(Diagnostics, Request.RulesRelativePath, EntryTag, TEXT("effectHandlers"), TEXT("效果处理器条目必须为 JSON 对象"));
				continue;
			}
			FString HandlerId;
			if (ReadStringField(*Obj, TEXT("handlerId"), Request.RulesRelativePath, EntryTag, Diagnostics, HandlerId))
			{
				bool bDuplicate = false;
				Snapshot->RegisteredEffectHandlers.Add(HandlerId, &bDuplicate);
				if (bDuplicate)
				{
					AddDiagnostic(Diagnostics, Request.RulesRelativePath, HandlerId, TEXT("handlerId"), TEXT("存在重复的效果处理器 ID"));
				}
			}
		}
	}

	// 4. 解析并校验卡牌定义（第一遍收集全部唯一 cardId，第二遍校验字段与跨文件处理器/响应牌引用）
	const TArray<TSharedPtr<FJsonValue>>* CardsArray = nullptr;
	TSet<FString> CollectedCardIds;
	if (ReadArrayField(CardsRoot, TEXT("cards"), Request.CardsRelativePath, TEXT("<root>"), Diagnostics, CardsArray, true))
	{
		for (int32 Idx = 0; Idx < CardsArray->Num(); ++Idx)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			const FString EntryTag = FString::Printf(TEXT("cards[%d]"), Idx);
			if (!(*CardsArray)[Idx].IsValid() || (*CardsArray)[Idx]->Type != EJson::Object || !(*CardsArray)[Idx]->TryGetObject(Obj))
			{
				AddDiagnostic(Diagnostics, Request.CardsRelativePath, EntryTag, TEXT("cards"), TEXT("卡牌条目必须为 JSON 对象"));
				continue;
			}
			FString CardId;
			if (ReadStringField(*Obj, TEXT("cardId"), Request.CardsRelativePath, EntryTag, Diagnostics, CardId))
			{
				bool bDuplicate = false;
				CollectedCardIds.Add(CardId, &bDuplicate);
				if (bDuplicate)
				{
					AddDiagnostic(Diagnostics, Request.CardsRelativePath, CardId, TEXT("cardId"), TEXT("存在重复的卡牌稳定 ID"));
				}
			}
		}

		for (int32 Idx = 0; Idx < CardsArray->Num(); ++Idx)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!(*CardsArray)[Idx].IsValid() || (*CardsArray)[Idx]->Type != EJson::Object || !(*CardsArray)[Idx]->TryGetObject(Obj))
			{
				continue;
			}

			FHeroKillCardDefinition CardDef;
			(*Obj)->TryGetStringField(TEXT("cardId"), CardDef.CardId);
			const FString EntryId = CardDef.CardId.IsEmpty() ? FString::Printf(TEXT("cards[%d]"), Idx) : CardDef.CardId;

			const int32 DiagCountBeforeCard = Diagnostics.Num();

			ReadStringField(*Obj, TEXT("name"), Request.CardsRelativePath, EntryId, Diagnostics, CardDef.Name);

			FString CategoryStr;
			if (ReadStringField(*Obj, TEXT("category"), Request.CardsRelativePath, EntryId, Diagnostics, CategoryStr))
			{
				if (!FHeroKillCardDefinition::TryParseCategory(CategoryStr, CardDef.Category))
				{
					AddDiagnostic(Diagnostics, Request.CardsRelativePath, EntryId, TEXT("category"), FString::Printf(TEXT("非法卡牌主类型 %s"), *CategoryStr));
				}
			}

			ReadStringField(*Obj, TEXT("subCategory"), Request.CardsRelativePath, EntryId, Diagnostics, CardDef.SubCategory);
			ReadStringField(*Obj, TEXT("timing"), Request.CardsRelativePath, EntryId, Diagnostics, CardDef.Timing);

			const bool bMinTargetsRead = ReadIntField(*Obj, TEXT("minTargets"), Request.CardsRelativePath, EntryId, Diagnostics, CardDef.MinTargets);
			if (bMinTargetsRead && CardDef.MinTargets < 0)
			{
				AddDiagnostic(Diagnostics, Request.CardsRelativePath, EntryId, TEXT("minTargets"), FString::Printf(TEXT("目标下限 minTargets(%d) 不得小于 0"), CardDef.MinTargets));
			}

			const bool bMaxTargetsRead = ReadIntField(*Obj, TEXT("maxTargets"), Request.CardsRelativePath, EntryId, Diagnostics, CardDef.MaxTargets);
			if (bMaxTargetsRead && bMinTargetsRead && CardDef.MaxTargets < CardDef.MinTargets)
			{
				AddDiagnostic(Diagnostics, Request.CardsRelativePath, EntryId, TEXT("maxTargets"), FString::Printf(TEXT("目标上限 maxTargets(%d) 不得小于 minTargets(%d)"), CardDef.MaxTargets, CardDef.MinTargets));
			}
			else if (bMaxTargetsRead && CardDef.MaxTargets < 0)
			{
				AddDiagnostic(Diagnostics, Request.CardsRelativePath, EntryId, TEXT("maxTargets"), FString::Printf(TEXT("目标上限 maxTargets(%d) 不得小于 0"), CardDef.MaxTargets));
			}

			if (ReadIntField(*Obj, TEXT("baseDistance"), Request.CardsRelativePath, EntryId, Diagnostics, CardDef.BaseDistance) && CardDef.BaseDistance < 0)
			{
				AddDiagnostic(Diagnostics, Request.CardsRelativePath, EntryId, TEXT("baseDistance"), FString::Printf(TEXT("基础距离 baseDistance(%d) 不得小于 0"), CardDef.BaseDistance));
			}

			if (ReadIntField(*Obj, TEXT("limitPerTurn"), Request.CardsRelativePath, EntryId, Diagnostics, CardDef.LimitPerTurn) && CardDef.LimitPerTurn < 0)
			{
				AddDiagnostic(Diagnostics, Request.CardsRelativePath, EntryId, TEXT("limitPerTurn"), FString::Printf(TEXT("每回合限次 limitPerTurn(%d) 不得小于 0"), CardDef.LimitPerTurn));
			}

			ReadBoolField(*Obj, TEXT("enabled"), Request.CardsRelativePath, EntryId, Diagnostics, CardDef.bEnabled);

			if ((*Obj)->HasField(TEXT("grantedSkillId")))
			{
				ReadStringField(*Obj, TEXT("grantedSkillId"), Request.CardsRelativePath, EntryId, Diagnostics, CardDef.GrantedSkillId, true);
			}

			const TArray<TSharedPtr<FJsonValue>>* RespArray = nullptr;
			if (ReadArrayField(*Obj, TEXT("responseCardIds"), Request.CardsRelativePath, EntryId, Diagnostics, RespArray))
			{
				for (int32 RespIdx = 0; RespIdx < RespArray->Num(); ++RespIdx)
				{
					FString RespId;
					const TSharedPtr<FJsonValue>& RespVal = (*RespArray)[RespIdx];
					if (!RespVal.IsValid() || RespVal->Type != EJson::String || !RespVal->TryGetString(RespId) || RespId.IsEmpty())
					{
						AddDiagnostic(Diagnostics, Request.CardsRelativePath, EntryId, FString::Printf(TEXT("responseCardIds[%d]"), RespIdx), TEXT("响应牌 ID 必须为非空字符串"));
						continue;
					}
					if (!CollectedCardIds.Contains(RespId))
					{
						AddDiagnostic(Diagnostics, Request.CardsRelativePath, EntryId, TEXT("responseCardIds"), FString::Printf(TEXT("引用的响应牌 %s 不存在"), *RespId));
						continue;
					}
					CardDef.ResponseCardIds.Add(MoveTemp(RespId));
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* EffectsArray = nullptr;
			if (ReadArrayField(*Obj, TEXT("effects"), Request.CardsRelativePath, EntryId, Diagnostics, EffectsArray, true))
			{
				for (int32 EffIdx = 0; EffIdx < EffectsArray->Num(); ++EffIdx)
				{
					const TSharedPtr<FJsonObject>* EffObj = nullptr;
					const FString EffField = FString::Printf(TEXT("effects[%d]"), EffIdx);
					if (!(*EffectsArray)[EffIdx].IsValid() || (*EffectsArray)[EffIdx]->Type != EJson::Object || !(*EffectsArray)[EffIdx]->TryGetObject(EffObj))
					{
						AddDiagnostic(Diagnostics, Request.CardsRelativePath, EntryId, EffField, TEXT("卡牌效果元素必须为 JSON 对象"));
						continue;
					}

					FHeroKillEffectSpec EffectSpec;
					if (ReadStringField(*EffObj, TEXT("handlerId"), Request.CardsRelativePath, EntryId, Diagnostics, EffectSpec.HandlerId))
					{
						if (!Snapshot->RegisteredEffectHandlers.Contains(EffectSpec.HandlerId))
						{
							AddDiagnostic(
								Diagnostics,
								Request.CardsRelativePath,
								EntryId,
								TEXT("handlerId"),
								FString::Printf(TEXT("引用了未知或未注册的效果处理器 %s"), *EffectSpec.HandlerId));
						}
					}

					const TSharedPtr<FJsonValue> ParamsVal = (*EffObj)->TryGetField(TEXT("params"));
					const TSharedPtr<FJsonObject>* ParamsObj = nullptr;
					if (!ParamsVal.IsValid() || ParamsVal->Type != EJson::Object || !ParamsVal->TryGetObject(ParamsObj) || ParamsObj == nullptr || !(*ParamsObj).IsValid())
					{
						AddDiagnostic(Diagnostics, Request.CardsRelativePath, EntryId, TEXT("params"), TEXT("效果 params 必须为 JSON 对象"));
					}
					else
					{
						ParseEffectParams(*ParamsObj, Request.CardsRelativePath, EntryId, Diagnostics, EffectSpec.Params);
					}

					CardDef.Effects.Add(MoveTemp(EffectSpec));
				}
			}

			// 若字段级校验已无报错，再复用 HeroKillCore 静态自检作为兜底防线
			FString CoreCardError;
			if (Diagnostics.Num() == DiagCountBeforeCard)
			{
				if (!CardDef.Validate(CoreCardError))
				{
					AddDiagnostic(Diagnostics, Request.CardsRelativePath, EntryId, TEXT("<card>"), CoreCardError);
				}
				else if (!Snapshot->CardsById.Contains(CardDef.CardId))
				{
					Snapshot->CardsById.Add(CardDef.CardId, MoveTemp(CardDef));
				}
			}
		}
	}

	// 5. 解析并校验牌表定义，按份数展开核对总牌量与花色/点数分布
	const TArray<TSharedPtr<FJsonValue>>* DecksArray = nullptr;
	if (ReadArrayField(DecksRoot, TEXT("decks"), Request.DecksRelativePath, TEXT("<root>"), Diagnostics, DecksArray, true))
	{
		for (int32 DeckIdx = 0; DeckIdx < DecksArray->Num(); ++DeckIdx)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			const FString DeckTag = FString::Printf(TEXT("decks[%d]"), DeckIdx);
			if (!(*DecksArray)[DeckIdx].IsValid() || (*DecksArray)[DeckIdx]->Type != EJson::Object || !(*DecksArray)[DeckIdx]->TryGetObject(Obj))
			{
				AddDiagnostic(Diagnostics, Request.DecksRelativePath, DeckTag, TEXT("decks"), TEXT("牌表条目必须为 JSON 对象"));
				continue;
			}

			FHeroKillDeckDefinition DeckDef;
			ReadStringField(*Obj, TEXT("deckId"), Request.DecksRelativePath, DeckTag, Diagnostics, DeckDef.DeckId);
			const FString DeckEntryId = DeckDef.DeckId.IsEmpty() ? DeckTag : DeckDef.DeckId;

			if (!DeckDef.DeckId.IsEmpty() && Snapshot->DecksById.Contains(DeckDef.DeckId))
			{
				AddDiagnostic(Diagnostics, Request.DecksRelativePath, DeckEntryId, TEXT("deckId"), TEXT("存在重复的牌表稳定 ID"));
			}

			ReadStringField(*Obj, TEXT("name"), Request.DecksRelativePath, DeckEntryId, Diagnostics, DeckDef.Name);
			ReadStringField(*Obj, TEXT("version"), Request.DecksRelativePath, DeckEntryId, Diagnostics, DeckDef.Version);
			ReadBoolField(*Obj, TEXT("shuffle"), Request.DecksRelativePath, DeckEntryId, Diagnostics, DeckDef.bShuffle);
			ReadBoolField(*Obj, TEXT("allowDiscardRecycle"), Request.DecksRelativePath, DeckEntryId, Diagnostics, DeckDef.bAllowDiscardRecycle);
			if (ReadIntField(*Obj, TEXT("expectedTotalCount"), Request.DecksRelativePath, DeckEntryId, Diagnostics, DeckDef.ExpectedTotalCount))
			{
				if (DeckDef.ExpectedTotalCount <= 0)
				{
					AddDiagnostic(Diagnostics, Request.DecksRelativePath, DeckEntryId, TEXT("expectedTotalCount"), TEXT("预期总牌数必须大于 0"));
				}
			}

			FHeroKillDeckDistributionSummary Summary;
			Summary.DeckId = DeckDef.DeckId;
			int64 ExpandedTotal = 0;

			const TArray<TSharedPtr<FJsonValue>>* EntriesArray = nullptr;
			if (ReadArrayField(*Obj, TEXT("entries"), Request.DecksRelativePath, DeckEntryId, Diagnostics, EntriesArray, true))
			{
				for (int32 EntryIdx = 0; EntryIdx < EntriesArray->Num(); ++EntryIdx)
				{
					const TSharedPtr<FJsonObject>* EntryObj = nullptr;
					const FString ItemId = FString::Printf(TEXT("%s.entries[%d]"), *DeckEntryId, EntryIdx);
					if (!(*EntriesArray)[EntryIdx].IsValid() || (*EntriesArray)[EntryIdx]->Type != EJson::Object || !(*EntriesArray)[EntryIdx]->TryGetObject(EntryObj))
					{
						AddDiagnostic(Diagnostics, Request.DecksRelativePath, ItemId, TEXT("entries"), TEXT("牌表明细必须为 JSON 对象"));
						continue;
					}

					FHeroKillDeckEntry Entry;
					if (ReadStringField(*EntryObj, TEXT("cardId"), Request.DecksRelativePath, ItemId, Diagnostics, Entry.CardId))
					{
						if (!CollectedCardIds.Contains(Entry.CardId))
						{
							AddDiagnostic(
								Diagnostics,
								Request.DecksRelativePath,
								ItemId,
								TEXT("cardId"),
								FString::Printf(TEXT("牌表引用了不存在的卡牌 ID %s"), *Entry.CardId));
						}
					}

					FString SuitStr;
					if (ReadStringField(*EntryObj, TEXT("suit"), Request.DecksRelativePath, ItemId, Diagnostics, SuitStr))
					{
						if (!FHeroKillCardAttributeRules::TryParseConcreteSuit(SuitStr, Entry.Suit))
						{
							AddDiagnostic(
								Diagnostics,
								Request.DecksRelativePath,
								ItemId,
								TEXT("suit"),
								FString::Printf(TEXT("非法花色 %s（必须为 Spade/Heart/Club/Diamond）"), *SuitStr));
						}
					}

					int32 RawRank = 0;
					if (ReadIntField(*EntryObj, TEXT("rank"), Request.DecksRelativePath, ItemId, Diagnostics, RawRank))
					{
						if (!FHeroKillCardRank::TryCreatePhysical(RawRank, Entry.Rank))
						{
							AddDiagnostic(
								Diagnostics,
								Request.DecksRelativePath,
								ItemId,
								TEXT("rank"),
								FString::Printf(TEXT("非法点数 %d（实体牌点数必须在 1..13 之间）"), RawRank));
						}
					}

					if (ReadIntField(*EntryObj, TEXT("count"), Request.DecksRelativePath, ItemId, Diagnostics, Entry.Count))
					{
						if (Entry.Count <= 0)
						{
							AddDiagnostic(
								Diagnostics,
								Request.DecksRelativePath,
								ItemId,
								TEXT("count"),
								FString::Printf(TEXT("牌表明细份数 %d 必须大于 0"), Entry.Count));
						}
						else
						{
							ExpandedTotal += static_cast<int64>(Entry.Count);
							if (ExpandedTotal > TNumericLimits<int32>::Max())
							{
								AddDiagnostic(Diagnostics, Request.DecksRelativePath, ItemId, TEXT("count"), TEXT("牌表展开总牌数超出 int32 上限"));
							}
							else
							{
								if (FHeroKillCardAttributeRules::IsConcreteSuit(Entry.Suit))
								{
									Summary.SuitCounts.FindOrAdd(Entry.Suit) += Entry.Count;
								}
								int32 ValidRankNum = 0;
								if (Entry.Rank.TryGetValue(ValidRankNum))
								{
									Summary.RankCounts.FindOrAdd(ValidRankNum) += Entry.Count;
								}
							}
						}
					}

					DeckDef.Entries.Add(MoveTemp(Entry));
				}
			}

			if (ExpandedTotal <= TNumericLimits<int32>::Max())
			{
				Summary.TotalExpandedCards = static_cast<int32>(ExpandedTotal);
				if (DeckDef.ExpectedTotalCount > 0 && Summary.TotalExpandedCards != DeckDef.ExpectedTotalCount)
				{
					AddDiagnostic(
						Diagnostics,
						Request.DecksRelativePath,
						DeckEntryId,
						TEXT("expectedTotalCount"),
						FString::Printf(TEXT("展开总牌数（%d）与 expectedTotalCount（%d）不一致"), Summary.TotalExpandedCards, DeckDef.ExpectedTotalCount));
				}
			}

			FString CoreDeckError;
			if (Diagnostics.Num() == 0 && !DeckDef.Validate(CoreDeckError))
			{
				AddDiagnostic(Diagnostics, Request.DecksRelativePath, DeckEntryId, TEXT("<deck>"), CoreDeckError);
			}

			if (!DeckDef.DeckId.IsEmpty() && !Snapshot->DecksById.Contains(DeckDef.DeckId))
			{
				Snapshot->DecksById.Add(DeckDef.DeckId, MoveTemp(DeckDef));
				Snapshot->DeckSummariesById.Add(Summary.DeckId, MoveTemp(Summary));
			}
		}
	}

	// 6. 原子发布：仅当整批零诊断错误时才返回新快照
	if (Diagnostics.Num() == 0)
	{
		Result.bSuccess = true;
		Result.Snapshot = Snapshot;
	}
	return Result;
}
