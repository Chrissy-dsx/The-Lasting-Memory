#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"

class AMemoryChapterPCG;
class AMemorySpirit;
class APawn;

namespace MemorySpiritMovement
{
    inline constexpr ECollisionChannel Channel = ECC_GameTraceChannel2;
    void ConfigureChapter(AMemoryChapterPCG& Chapter);
    bool FindFloor(const AMemorySpirit& Spirit, const FVector& NearFloor, FVector& OutFloor, double VerticalExtent=100.);
    bool FindPlayerApproachFloor(const AMemorySpirit& Spirit,const APawn& Player,FVector& OutFloor);
    bool CanWalkStraight(const AMemorySpirit& Spirit, const FVector& FromFloor, const FVector& ToFloor);
#if !UE_BUILD_SHIPPING
    bool Validate(AMemoryChapterPCG& Chapter, AMemorySpirit& Cat, AMemorySpirit& Shadow, FString& Error);
#endif
}

