// 版权与工程归属：HeroKill
// 职责：实现槽位无关的 int64 汇总，以及每个来源一次独立抽数。
// 依赖：HeroKillProbPipeline.h、HeroKillPermyriad.h、HeroKillBattleRng.h。
// 生命周期边界：溢出、相对和小于 -10000 或取高大于取低时不给出最终阈值。

#include "Probability/HeroKillProbPipeline.h"

#include "Probability/HeroKillBattleRng.h"

namespace HeroKillProbPipelineInternal
{
	bool Add64(int64 Left, int64 Right, int64& Out)
	{
		if (Right > 0)
		{
			if (Left > MAX_int64 - Right)
			{
				return false;
			}
		}
		else if (Right < 0)
		{
			if (Right == MIN_int64)
			{
				return Left < 0 ? false : (Out = Left + Right, true);
			}
			if (Left < MIN_int64 - Right)
			{
				return false;
			}
		}
		Out = Left + Right;
		return true;
	}

	bool Mul64(int64 Left, int64 Right, int64& Out)
	{
		if (Left == 0 || Right == 0)
		{
			Out = 0;
			return true;
		}
		if (Left == MIN_int64 || Right == MIN_int64)
		{
			return false;
		}
		if (Left > 0 && Right > 0 && Left > MAX_int64 / Right)
		{
			return false;
		}
		if (Left > 0 && Right < 0 && Right < MIN_int64 / Left)
		{
			return false;
		}
		if (Left < 0 && Right > 0 && Left < MIN_int64 / Right)
		{
			return false;
		}
		if (Left < 0 && Right < 0 && Left < MAX_int64 / Right)
		{
			return false;
		}
		Out = Left * Right;
		return true;
	}

	int64 Abs64(int64 Value)
	{
		if (Value >= 0)
		{
			return Value;
		}
		if (Value == MIN_int64)
		{
			return MAX_int64;
		}
		return -Value;
	}

	bool LessKey(const FHeroKillProbModifier& Left, const FHeroKillProbModifier& Right)
	{
		if (Left.StableSourceKey != Right.StableSourceKey)
		{
			return Left.StableSourceKey < Right.StableSourceKey;
		}
		return Left.ModifierId < Right.ModifierId;
	}

	const TCHAR* OpName(uint8 Op)
	{
		switch (Op)
		{
		case 0: return TEXT("固定");
		case 1: return TEXT("相对");
		case 2: return TEXT("取高");
		case 3: return TEXT("取低");
		case 4: return TEXT("覆盖");
		default: return TEXT("未知");
		}
	}
}

bool FHeroKillProbPipeline::TryEvaluate(int32 Base, const TArray<FHeroKillProbModifier>& Modifiers, FHeroKillProbPipelineResult& OutResult, FString& OutError)
{
	using namespace HeroKillProbPipelineInternal;
	OutResult = FHeroKillProbPipelineResult();
	int64 SignedD = 0;
	int64 SignedR = 0;
	int64 AbsD = 0;
	int64 AbsR = 0;
	bool bHasLower = false;
	bool bHasUpper = false;
	int64 Lower = 0;
	int64 Upper = 0;
	const FHeroKillProbModifier* ChosenOverride = nullptr;

	for (const FHeroKillProbModifier& Modifier : Modifiers)
	{
		if (Modifier.Op > 4)
		{
			OutError = TEXT("未知的修正种类");
			return false;
		}
		if (Modifier.Op == 0)
		{
			if (!Add64(SignedD, Modifier.Amount, SignedD) || !Add64(AbsD, Abs64(Modifier.Amount), AbsD))
			{
				OutError = TEXT("固定增量求和溢出");
				return false;
			}
		}
		else if (Modifier.Op == 1)
		{
			if (!Add64(SignedR, Modifier.Amount, SignedR) || !Add64(AbsR, Abs64(Modifier.Amount), AbsR))
			{
				OutError = TEXT("相对增量求和溢出");
				return false;
			}
		}
		else if (Modifier.Op == 2)
		{
			if (!bHasLower || Modifier.Amount > Lower)
			{
				Lower = Modifier.Amount;
				bHasLower = true;
			}
		}
		else if (Modifier.Op == 3)
		{
			if (!bHasUpper || Modifier.Amount < Upper)
			{
				Upper = Modifier.Amount;
				bHasUpper = true;
			}
		}
		else if (ChosenOverride == nullptr || Modifier.Priority > ChosenOverride->Priority || (Modifier.Priority == ChosenOverride->Priority && LessKey(Modifier, *ChosenOverride)))
		{
			// 同优先级不看槽位先后，只看 (来源键, 修正 ID) 的字典序。
			ChosenOverride = &Modifier;
		}
	}

	if (SignedR < -10000)
	{
		OutError = TEXT("相对增量之和小于 -10000");
		return false;
	}
	if (bHasLower && bHasUpper && Lower > Upper)
	{
		OutError = TEXT("取高大于取低，修正冲突");
		return false;
	}

	int64 WorstBase = 0;
	int64 WorstScale = 0;
	if (!Add64(Abs64(Base), AbsD, WorstBase) || !Add64(10000, AbsR, WorstScale))
	{
		OutError = TEXT("最坏中间积的绝对值求和溢出");
		return false;
	}
	if (WorstScale != 0 && WorstBase > MAX_int64 / WorstScale)
	{
		OutError = TEXT("最坏中间积会溢出");
		return false;
	}

	int64 BasePlus = 0;
	int64 Scale = 0;
	int64 Num = 0;
	if (!Add64(Base, SignedD, BasePlus) || !Add64(10000, SignedR, Scale) || !Mul64(BasePlus, Scale, Num))
	{
		OutError = TEXT("分子计算溢出");
		return false;
	}
	int64 Rounded = 0;
	if (Num >= 0)
	{
		int64 Shifted = 0;
		if (!Add64(Num, 5000, Shifted))
		{
			OutError = TEXT("正数四舍五入溢出");
			return false;
		}
		Rounded = Shifted / 10000;
	}
	else
	{
		int64 Shifted = 0;
		if (!Add64(Num, -5000, Shifted))
		{
			OutError = TEXT("负数四舍五入溢出");
			return false;
		}
		// 负数除法向零截断。先减去 5000，半值才会远离零。
		Rounded = Shifted / 10000;
	}

	int64 Limited = Rounded;
	if (bHasLower && Limited < Lower)
	{
		Limited = Lower;
	}
	if (bHasUpper && Limited > Upper)
	{
		Limited = Upper;
	}
	if (ChosenOverride != nullptr)
	{
		Limited = ChosenOverride->Amount;
	}
	int64 Final = Limited;
	if (Final < 0)
	{
		Final = 0;
	}
	else if (Final > 10000)
	{
		Final = 10000;
	}

	TArray<FHeroKillProbModifier> Ordered = Modifiers;
	Ordered.Sort([](const FHeroKillProbModifier& Left, const FHeroKillProbModifier& Right)
	{
		return LessKey(Left, Right);
	});
	for (const FHeroKillProbModifier& Modifier : Ordered)
	{
		OutResult.Log.Add(FString::Printf(
			TEXT("键=%s/%s 操作=%s 数值=%d 优先级=%d"),
			*Modifier.StableSourceKey,
			*Modifier.ModifierId,
			OpName(Modifier.Op),
			Modifier.Amount,
			Modifier.Priority));
	}
	OutResult.Log.Add(FString::Printf(TEXT("求和d=%lld"), SignedD));
	OutResult.Log.Add(FString::Printf(TEXT("求和r=%lld"), SignedR));
	OutResult.Log.Add(FString::Printf(TEXT("分子=%lld"), Num));
	OutResult.Log.Add(FString::Printf(TEXT("四舍五入=%lld"), Rounded));
	OutResult.Log.Add(bHasLower ? FString::Printf(TEXT("取高=%lld"), Lower) : FString(TEXT("取高=无")));
	OutResult.Log.Add(bHasUpper ? FString::Printf(TEXT("取低=%lld"), Upper) : FString(TEXT("取低=无")));
	OutResult.Log.Add(ChosenOverride != nullptr
		? FString::Printf(TEXT("覆盖=%s/%s"), *ChosenOverride->StableSourceKey, *ChosenOverride->ModifierId)
		: FString(TEXT("覆盖=无")));
	OutResult.Log.Add(FString::Printf(TEXT("最终=%lld"), Final));
	OutResult.bOk = true;
	OutResult.Rounded = Rounded;
	OutResult.Final = static_cast<int32>(Final);
	OutError.Reset();
	return true;
}

bool FHeroKillProbPipeline::TryResolveIndependent(
	FHeroKillBattleRng& Rng,
	const TArray<FHeroKillIndependentSource>& Sources,
	FHeroKillNaturalRollStats& Stats,
	TArray<FHeroKillIndependentRecord>& OutRecords,
	FString& OutError)
{
	OutRecords.Reset();
	for (const FHeroKillIndependentSource& Source : Sources)
	{
		FHeroKillProbPipelineResult Evaluated;
		if (!TryEvaluate(Source.Base, Source.Modifiers, Evaluated, OutError))
		{
			return false;
		}
		FHeroKillPermyriadRequest Request;
		Request.Threshold = Evaluated.Final;
		Request.SkillId = Source.SourceId;
		Request.EventId = Source.SourceId;
		Request.Force = Source.Force;
		Request.ForcedSample = Source.ForcedSample;
		FHeroKillPermyriadResult Rolled;
		if (!FHeroKillPermyriad::TryRoll(Rng, Request, Stats, Rolled, OutError))
		{
			return false;
		}
		FHeroKillIndependentRecord Record;
		Record.SourceId = Source.SourceId;
		Record.Threshold = Evaluated.Final;
		Record.bSuccess = Rolled.bSuccess;
		Record.bEffectTriggered = Rolled.bSuccess;
		Record.EffectId = Rolled.bSuccess ? Source.EffectId : FString();
		Record.Diagnostic = Rolled.Diagnostic;
		Record.Log = Evaluated.Log;
		OutRecords.Add(MoveTemp(Record));
	}
	OutError.Reset();
	return true;
}
