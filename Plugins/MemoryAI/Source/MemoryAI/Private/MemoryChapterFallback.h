#pragma once

#include "MemoryRoomPlanner.h"

class AMemoryChapterPCG;

/** A recorded, physically tested chapter; spawned by the same PCG graph as random plans. */
struct FMemoryChapterFallback
{
    static bool Load(const UMemoryRoomCatalog& Catalog, int32 Stage, int32 TargetRooms, const FTransform& Origin,
        TArray<FMemoryChapterPlacement>& Rooms, TArray<FTransform>& Caps, TArray<int32>& CapRoomIndices,
        TArray<TArray<FVector>>& ItemFloors, FTransform& Entry, FString& Failure);

#if !UE_BUILD_SHIPPING
    static bool SaveCandidate(const AMemoryChapterPCG& Chapter, const FString& Filename, FString& Failure);
#endif
};
