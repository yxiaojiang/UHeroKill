// 版权与工程归属：HeroKill
// 职责：实现 HeroKillData 共用严格 JSON 字段读取、无损整数解析、顶层元数据校验与效果参数解析。
// 依赖：HeroKillGameDataReader.h、UE Core 文件读取与 UE Json。
// 生命周期边界：纯同步无状态辅助函数，仅追加诊断或写入输出参数。

#include "HeroKillGameDataReader.h"

#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace HeroKillDataLoaderInternal
{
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

	bool ReadStringField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		FString& OutValue,
		bool bAllowEmpty)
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

	bool ReadArrayField(
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& FilePath,
		const FString& EntryId,
		TArray<FHeroKillDataDiagnostic>& OutDiagnostics,
		const TArray<TSharedPtr<FJsonValue>>*& OutArray,
		bool bRequireNonEmpty)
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
