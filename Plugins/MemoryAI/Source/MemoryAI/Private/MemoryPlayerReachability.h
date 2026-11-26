#pragma once
#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"

class AMemoryChapterPCG;
class ACharacter;
class AMemorySpirit;
class UCharacterMovementComponent;
class UWorld;

/** A connected component of walkable capsule positions in the actual generated collision scene. */
class FMemoryPlayerReachability
{
public:
    bool Begin(AMemoryChapterPCG& Chapter, AActor& EntryRoom, FString& Error);
    bool FindSpiritDetour(const AMemorySpirit& Spirit,const FVector& From,const FVector& To,TArray<FVector>& Out) const;
    enum class EStatus { Working, Passed, Failed };
    EStatus Advance(double TimeBudget, FString& Report);
    const TArray<FVector>& Floors(const AActor* Actor) const;
    bool Reaches(const AActor* Actor, const FVector& Floor) const;
private:
    struct FArea
    {
        FTransform Pose;
        FVector Extent;
    };
    struct FRoom
    {
        AActor* Actor = nullptr;
        TArray<FArea> Areas;
        TArray<int32> Links;
        TMap<FIntPoint,TArray<float,TInlineAllocator<2>>> Heights;
        TArray<FVector> Floors;
    };
    struct FLink
    {
        int32 Parent, Child;
        FVector Center, Forward;
        double HalfWidth;
        bool bCrossed = false;
    };
    struct FNode { int32 Room; FIntPoint Cell; FVector Floor; int32 Parent; };
    TArray<FRoom> Rooms;
    TArray<FLink> Links;
    TArray<FNode> Queue;
    FCollisionQueryParams Params;
    FCollisionResponseParams Response;
    FCollisionShape Capsule;
    ECollisionChannel Channel = ECC_Pawn;
    UWorld* World = nullptr;
    ACharacter* Player = nullptr;
    UCharacterMovementComponent* Movement = nullptr;
    FVector Origin;
    double Half = 0, Radius = 0, Step = 0, Grid = 0;
    int32 Cursor = 0;
    bool Land(const FVector& XY, double LastZ, double Up, double Down, FVector& Floor) const;
    bool CanWalk(const FVector& From, const FVector& To) const;
    bool StepTo(const FVector& From, const FVector& XY, FVector& To) const;
    bool AreaContains(int32 Room, const FVector& Point, double Margin) const;
    bool AtPortal(const FLink& Link, const FVector& Point, double Depth) const;
    bool Seen(int32 Room, FIntPoint Cell, double Height) const;
    void Visit(int32 Room, FIntPoint Cell, const FVector& Floor);
    void Expand(const FNode& Node);
};
