#pragma once

#include "Memory.h"

#define RequireAsset(Condition) do { if (!(Condition)) throw #Condition; } while (0)

internal void *PushAssetSize(memory_arena *Arena, memory_size Size, memory_size Alignment = DEFAULT_ALIGNMENT)
{
    memory_size Remaining = Arena->Size - Arena->Used;
    memory_size Padding = GetAlignmentOffset(Arena, Alignment);
    RequireAsset(Padding <= Remaining && Size <= Remaining - Padding);
    return PushSize_(Arena, Size, Alignment);
}

template <typename T>
internal T *PushAssetArray(memory_arena *Arena, memory_size Count)
{
    RequireAsset(Count <= Arena->Size / sizeof(T));
    return (T *)PushAssetSize(Arena, Count * sizeof(T), alignof(T));
}
