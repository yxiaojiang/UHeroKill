// 版权与工程归属：HeroKill
// 职责：提供纯 C++ 带世代校验的帧上下文槽位池 THKFrameContextPool，支持槽位复用、释放时清理大字段并统计容量、活跃峰值与实际分配字节。
// 依赖：仅依赖 UE Core（CoreMinimal.h）。零 UObject、零浮点、零 I/O。
// 生命周期边界：由战斗内核持有，单局重置时全量清空，与历史事实日志 PublishedFacts 严格分离。

#pragma once

#include "CoreMinimal.h"

namespace HKFramePoolInternal
{
	template <typename T>
	static auto QueryInnerAllocatedBytesImpl(const T& Item, int) -> decltype(Item.GetInnerAllocatedBytes())
	{
		return Item.GetInnerAllocatedBytes();
	}

	template <typename T>
	static SIZE_T QueryInnerAllocatedBytesImpl(const T&, ...)
	{
		return 0;
	}

	template <typename T>
	SIZE_T QueryInnerAllocatedBytes(const T& Item)
	{
		return QueryInnerAllocatedBytesImpl(Item, 0);
	}
}

/**
 * 带世代号与空闲链表的帧上下文槽位池。
 * 职责：复用已释放的帧上下文槽位、释放时销毁内部动态容器以防长局内存单调膨胀，并在访问/释放时校验世代号。
 */
template <typename TContext>
class THKFrameContextPool
{
public:
	/** 清空所有槽位、世代与统计计数。 */
	void Reset()
	{
		Slots.Reset();
		Generations.Reset();
		FreeList.Reset();
		ActiveCount = 0;
		PeakActiveCount = 0;
	}

	/** 申请一个活跃槽位（优先复用空闲槽并递增世代），返回新建上下文引用及索引/世代。 */
	TContext& Acquire(int32& OutIndex, uint32& OutGeneration)
	{
		if (FreeList.Num() > 0)
		{
			const int32 ReuseIdx = FreeList.Pop(EAllowShrinking::No);
			uint32 NextGen = Generations[ReuseIdx] + 1U;
			if (NextGen == 0U)
			{
				NextGen = 1U;
			}
			Generations[ReuseIdx] = NextGen;
			Slots[ReuseIdx] = TContext();
			Slots[ReuseIdx].bActive = true;
			++ActiveCount;
			if (ActiveCount > PeakActiveCount)
			{
				PeakActiveCount = ActiveCount;
			}
			OutIndex = ReuseIdx;
			OutGeneration = NextGen;
			return Slots[ReuseIdx];
		}

		const int32 NewIdx = Slots.AddDefaulted();
		Generations.Add(1U);
		Slots[NewIdx].bActive = true;
		++ActiveCount;
		if (ActiveCount > PeakActiveCount)
		{
			PeakActiveCount = ActiveCount;
		}
		OutIndex = NewIdx;
		OutGeneration = 1U;
		return Slots[NewIdx];
	}

	/** 按索引与世代释放槽位：重置默认对象以释放内部数组/映射内存，递增世代防旧柄复用，并回收到空闲列表。 */
	bool Release(int32 Index, uint32 ExpectedGeneration)
	{
		if (!Slots.IsValidIndex(Index) || Generations[Index] != ExpectedGeneration || !Slots[Index].bActive)
		{
			return false;
		}
		Slots[Index] = TContext();
		Slots[Index].bActive = false;
		uint32 NextGen = Generations[Index] + 1U;
		if (NextGen == 0U)
		{
			NextGen = 1U;
		}
		Generations[Index] = NextGen;
		FreeList.Add(Index);
		ActiveCount = FMath::Max(0, ActiveCount - 1);
		return true;
	}

	/** 校验索引、活跃态与世代后返回可变上下文指针，不匹配返回 nullptr。 */
	TContext* Find(int32 Index, uint32 ExpectedGeneration)
	{
		if (!Slots.IsValidIndex(Index) || Generations[Index] != ExpectedGeneration || !Slots[Index].bActive)
		{
			return nullptr;
		}
		return &Slots[Index];
	}

	/** 校验索引、活跃态与世代后返回只读上下文指针，不匹配返回 nullptr。 */
	const TContext* Find(int32 Index, uint32 ExpectedGeneration) const
	{
		if (!Slots.IsValidIndex(Index) || Generations[Index] != ExpectedGeneration || !Slots[Index].bActive)
		{
			return nullptr;
		}
		return &Slots[Index];
	}

	int32 GetActiveCount() const { return ActiveCount; }
	int32 GetPeakActiveCount() const { return PeakActiveCount; }
	int32 GetSlotCapacity() const { return Slots.Num(); }

	/** 统计池容器本身与所有槽位内部动态字段的实际分配字节数。 */
	SIZE_T GetAllocatedBytes() const
	{
		SIZE_T Total = Slots.GetAllocatedSize() + Generations.GetAllocatedSize() + FreeList.GetAllocatedSize();
		for (const TContext& Slot : Slots)
		{
			Total += HKFramePoolInternal::QueryInnerAllocatedBytes(Slot);
		}
		return Total;
	}

private:
	TArray<TContext> Slots;
	TArray<uint32> Generations;
	TArray<int32> FreeList;
	int32 ActiveCount = 0;
	int32 PeakActiveCount = 0;
};
