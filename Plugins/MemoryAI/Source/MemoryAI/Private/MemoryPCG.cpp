#include "MemoryPCG.h"
#include "MemoryCharacters.h"
#include "MemorySpiritMovement.h"
#include "MemoryItems.h"
#include "MemoryItemLibrary.h"
#include "MemoryNarrative.h"
#include "MemoryChapterPCG.h"
#include "PCGSubgraph.h"
#include "NavigationPath.h"
#include "PCGComponent.h"
#include "PCGContext.h"
#include "PCGElement.h"
#include "PCGGraph.h"
#include "PCGModule.h"
#include "PCGNode.h"
#include "Data/PCGPointData.h"
#include "Elements/PCGSpawnActor.h"
#include "Components/BoxComponent.h"
#include "Components/ArrowComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "NavigationData.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"

class FMemoryRoomPointsElement final : public IPCGElement
{
public:
    virtual bool CanExecuteOnlyOnMainThread(FPCGContext*) const override {return true;}
    virtual bool IsCacheable(const UPCGSettings*) const override {return false;}
protected:
    virtual bool ExecuteInternal(FPCGContext* Context) const override
    {
        AMemoryRoomPCG* Room=Cast<AMemoryRoomPCG>(Context->GetTargetActor(nullptr));
        if(!IsValid(Room) || !IsValid(Room->SourceRoom))return true;
        if(!Room->SampleGroundPoints(Context->GetInputSettings<UMemoryRoomPointsSettings>()))
        {
            // A pending main-thread task otherwise stays at the head of PCG's
            // active queue and can starve the other rooms it is waiting for.
            // Match the engine Wait node: pause safely until the next PCG tick.
            Context->bIsPaused=true;
            FPCGModule::GetPCGModuleChecked().ExecuteNextTick([Handle=Context->GetOrCreateHandle()]()
            {
                FPCGContext::FSharedContext<FPCGContext> Shared(Handle);
                if(FPCGContext* Pending=Shared.Get())Pending->bIsPaused=false;
            });
            return false;
        }
        if(Room->bSamplingFailed)return true;
        auto Emit=[&](FName Pin,const TArray<FPCGPoint>& Points)
        {
            UPCGPointData* Data=NewObject<UPCGPointData>();
            Data->GetMutablePoints()=Points;
            FPCGTaggedData& Out=Context->OutputData.TaggedData.Emplace_GetRef();Out.Pin=Pin;Out.Data=Data;
        };
        const TArray<FPCGPoint> Empty;
        const bool bRepair=Room->ShadowRepairComponent && Context->ExecutionSource.GetObject()==Room->ShadowRepairComponent.Get();
        bool bOmitTestShadow=false;
#if !UE_BUILD_SHIPPING
        if(!bRepair && Room->Spawner->NarrativeLayout.IsValid() && FParse::Param(FCommandLine::Get(),TEXT("MemoryTestRepairShadow")))
        {
            const auto* TestRoom=Room->Spawner->NarrativeLayout->Rooms.FindByPredicate([Room](AActor* Candidate)
                {return IsValid(Candidate) && Room->Spawner->NarrativeShadowTargets.Contains(Candidate);});
            bOmitTestShadow=TestRoom && *TestRoom==Room->SourceRoom;
        }
#endif
        TArray<FPCGPoint> MissingShadows;
        if(bRepair)
            for(const FPCGPoint& Point:Room->ShadowPoints)
                if(!Room->Spawner->SpawnedRoomShadows.ContainsByPredicate([&](const AForgettingShadow* Shadow)
                {
                    return IsValid(Shadow) && !Shadow->IsActorBeingDestroyed() && Shadow->AssignedRoom==Room->SourceRoom &&
                        FVector::DistSquared2D(Shadow->GetActorLocation(),Point.Transform.GetLocation())<FMath::Square(80.);
                }))
                    MissingShadows.Add(Point);
        Emit(TEXT("Shadows"),bRepair?MissingShadows:bOmitTestShadow?Empty:Room->ShadowPoints);
        Emit(TEXT("Stars"),bRepair?Empty:Room->StarPoints);
        return true;
    }
};

TArray<FPCGPinProperties> UMemoryRoomPointsSettings::OutputPinProperties() const
{return {FPCGPinProperties(TEXT("Shadows"),EPCGDataType::Point),FPCGPinProperties(TEXT("Stars"),EPCGDataType::Point)};}
FPCGElementPtr UMemoryRoomPointsSettings::CreateElement() const {return MakeShared<FMemoryRoomPointsElement>();}

AMemoryRoomPCG::AMemoryRoomPCG()
{
    PrimaryActorTick.bCanEverTick=false;
    RoomBounds=CreateDefaultSubobject<UBoxComponent>(TEXT("RoomBounds"));SetRootComponent(RoomBounds);
    RoomBounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);RoomBounds->SetCanEverAffectNavigation(false);
    PCGComponent=CreateDefaultSubobject<UPCGComponent>(TEXT("RoomPopulationPCG"));
    PCGComponent->GenerationTrigger=EPCGComponentGenerationTrigger::GenerateOnDemand;
    PCGComponent->OnPCGGraphGeneratedExternal.AddDynamic(this,&AMemoryRoomPCG::OnGraphGenerated);
    Tags.Add(TEXT("MemoryRoomPCG"));
}
void AMemoryRoomPCG::Initialize(AMemoryAISpawner* InSpawner,AActor* Room,UBoxComponent* Box,int32 Seed)
{
    Spawner=InSpawner;SourceRoom=Room;Random.Initialize(Seed);PCGComponent->Seed=Seed;
    SetActorTransform(Box->GetComponentTransform());RoomBounds->SetBoxExtent(Box->GetUnscaledBoxExtent());
    bGenerateStars=Spawner->bSpawnMemoryFragments && Spawner->FragmentClass;
    bGenerateShadow=Spawner->bSpawnShadow && Spawner->ShadowClass && (Spawner->bOneShadowPerRoom || Spawner->RoomPCGActors.IsEmpty());
    const int32 Min=FMath::Clamp(Spawner->MinFragmentsPerRoom,2,30);
    TargetStars=bGenerateStars?Random.RandRange(Min,FMath::Clamp(Spawner->MaxFragmentsPerRoom,Min,30)):0;
    if (Spawner->bNarrativePopulation)
    {
        TargetStars = Spawner->NarrativeRoomTargets.FindRef(Room);
        bGenerateStars = TargetStars > 0;
        bGenerateShadow=Spawner->bSpawnShadow && Spawner->ShadowClass && Spawner->NarrativeShadowTargets.FindRef(Room)>0;
    }
    PCGComponent->SetGraph(Spawner->RoomPopulationGraph);
    PCGComponent->GenerateLocal(true);
}

bool AMemoryRoomPCG::SampleDoorPatrol(const AForgettingShadow& Shadow, UNavigationSystemV1* Navigation,const ANavigationData* NavData,
    const FCollisionQueryParams& GroundQuery)
{
    struct FDoorway
    {
        FVector Centre;
        FVector Outward;
    };
    TArray<FDoorway> Doors;
    const FVector Entry=Spawner->NarrativeEntry;
    for(const auto& RoomTarget:Spawner->NarrativeRoomTargets)
    {
        AActor* Room=RoomTarget.Key.Get();
        if(!IsValid(Room))continue;
        TInlineComponentArray<UArrowComponent*> Arrows(Room);
        for(const UArrowComponent* Exit:Arrows)
        {
            const auto* Parent=Exit->GetAttachParent();
            if(!Parent || Parent->GetName()!=TEXT("exits folder"))continue;
            const FVector Port=Exit->GetComponentLocation();
            const FVector Direction=Exit->GetForwardVector().GetSafeNormal2D();
            if(Room!=SourceRoom)
            {
                if(FVector::DistSquared2D(Port,SourceRoom->GetActorLocation())<16.)
                    Doors.Add({Port,-Direction});
                continue;
            }
            for(const auto& OtherTarget:Spawner->NarrativeRoomTargets)
            {
                const AActor* Other=OtherTarget.Key.Get();
                if(IsValid(Other) && Other!=Room && FVector::DistSquared2D(Port,Other->GetActorLocation())<16.)
                {
                    Doors.Add({Port,Direction});
                    break;
                }
            }
        }
    }
    Doors.Sort([Interior=RoutePoints[0]](const FDoorway& A,const FDoorway& B)
        {return FVector::DistSquared2D(Interior,A.Centre)<FVector::DistSquared2D(Interior,B.Centre);});

    TInlineComponentArray<UBoxComponent*> RoomBoxes(SourceRoom.Get());
    RoomBoxes.RemoveAll([](const UBoxComponent* Box){return !Box->GetName().StartsWith(TEXT("overlapbox"));});
    auto InsideRoom=[&RoomBoxes](const FVector& Point)
    {
        for(const UBoxComponent* Box:RoomBoxes)
        {
            const FVector Local=Box->GetComponentTransform().InverseTransformPosition(Point);
            const FVector Extent=Box->GetUnscaledBoxExtent();
            if(FMath::Abs(Local.X)<Extent.X && FMath::Abs(Local.Y)<Extent.Y)return true;
        }
        return false;
    };
    const bool InSafeRoom=FVector::DistSquared2D(RoutePoints[0],Entry)<FMath::Square(Shadow.BirthSafeRadius);
    bool bProtectItemClearance=true;
    auto ValidSegment=[&](const FVector& From,const FVector& To)
    {
        // The route may pass through props, but it must stay inside this room and
        // away from chapter entry. A room entirely inside the safe zone stays harmless.
        const FVector A(From.X,From.Y,0.),B(To.X,To.Y,0.),Safe(Entry.X,Entry.Y,0.);
        if(!InSafeRoom && FMath::PointDistToSegment(Safe,A,B)<Shadow.BirthSafeRadius)return false;
        if(bProtectItemClearance)for(const FPCGPoint& Star:StarPoints)
            if(FMath::PointDistToSegment(Star.Transform.GetLocation(),From,To)<300.)return false;
        const int32 Count=FMath::Max(1,FMath::CeilToInt(FVector::Dist2D(A,B)/80.));
        for(int32 Part=0;Part<=Count;++Part)
            if(!InsideRoom(FMath::Lerp(A,B,double(Part)/Count)))return false;
        return MemorySpiritMovement::CanWalkStraight(Shadow,From,To);
    };
    auto FindClearPath=[&](const FVector& From,const FVector& To)->FNavPathSharedPtr
    {
        if(!Navigation || !NavData)return nullptr;
        FPathFindingQuery Query(this,*NavData,From,To);
        Query.SetAllowPartialPaths(false);
        ++PathQueries;
        const FPathFindingResult Found=Navigation->FindPathSync(Query,EPathFindingMode::Regular);
        if(!Found.IsSuccessful() || !Found.Path.IsValid() || Found.Path->IsPartial())return nullptr;
        const auto& Path=Found.Path->GetPathPoints();
        if(Path.Num()<2)return nullptr;
        for(int32 I=1;I<Path.Num();++I)
            if(!ValidSegment(Path[I-1].Location,Path[I].Location))return nullptr;
        return Found.Path;
    };
    auto PathBothWays=[&](const FVector& From,const FVector& To)
    {
        if(ValidSegment(From,To) && ValidSegment(To,From))
        {
            PatrolPathPoints={From,To,From};
            return true;
        }
        const FNavPathSharedPtr Outbound=FindClearPath(From,To);
        if(!Outbound)return false;
        const FNavPathSharedPtr Inbound=FindClearPath(To,From);
        if(!Inbound)return false;
        PatrolPathPoints.Reset();
        for(const FNavPathPoint& Point:Outbound->GetPathPoints())PatrolPathPoints.Add(Point.Location);
        for(const FNavPathPoint& Point:Inbound->GetPathPoints())PatrolPathPoints.Add(Point.Location);
        return true;
    };
    for(int32 InteriorIndex=0;InteriorIndex<RoutePoints.Num();++InteriorIndex)
    {
        const FVector Interior=RoutePoints[InteriorIndex];
        for(const FDoorway& Door:Doors)
        {
          const FVector Side=FVector::CrossProduct(FVector::UpVector,Door.Outward);
          for(double Inset:{90.,140.,200.,260.,310.})
            for(double Offset:{0.,-55.,55.,-100.,100.})
            {
                FVector Sample=Door.Centre-Door.Outward*Inset+Side*Offset;
                Sample.Z=Interior.Z;
                FNavLocation Stand;
                if(!MemorySpiritMovement::FindFloor(Shadow,Sample,Stand.Location,140.) || !InsideRoom(Stand.Location))continue;
                if(FVector::DotProduct(Stand.Location-Door.Centre,Door.Outward)>-45. ||
                    FVector::DistSquared2D(Stand.Location,Interior)<FMath::Square(150.) ||
                    (!InSafeRoom && FVector::DistSquared2D(Stand.Location,Entry)<FMath::Square(Shadow.BirthSafeRadius)))continue;

                const FVector Eye=Stand.Location+FVector(0,0,85);
                FVector Outside=Door.Centre+Door.Outward*110.;Outside.Z=Eye.Z;
                if(GetWorld()->LineTraceTestByChannel(Eye,Outside,ECC_Visibility,GroundQuery))continue;

                if(!PathBothWays(Interior,Stand.Location))continue;

                RoutePoints.Swap(0,InteriorIndex);
                DoorPatrolPoint=Stand.Location;
                DoorPatrolOutward=Door.Outward;
                UE_LOG(LogTemp,Display,TEXT("MEMORY_V13_DOOR_PATROL room=%s interior=%s door=%s outward=%s"),
                    *SourceRoom->GetName(),*Interior.ToCompactString(),*Stand.Location.ToCompactString(),*Door.Outward.ToCompactString());
                return true;
            }
        }
    }
    for(int32 Start=0;Start<RoutePoints.Num();++Start)
        for(int32 End=Start+1;End<RoutePoints.Num();++End)
        {
            if(!PathBothWays(RoutePoints[Start],RoutePoints[End]))continue;
            RoutePoints.Swap(0,Start);
            RoutePoints.Swap(1,End);
            UE_LOG(LogTemp,Display,TEXT("MEMORY_V13_DOOR_PATROL_FALLBACK room=%s connected_doors=%d"),*SourceRoom->GetName(),Doors.Num());
            return true;
        }
    // In a small room an item can occupy the entire available patrol area.
    // Keep the door and normal routes clear of it when possible, then permit
    // a short interior patrol while still applying the same wall/entry checks.
    bProtectItemClearance=false;
    for(int32 End=1;End<RoutePoints.Num();++End)
    {
        if(!PathBothWays(RoutePoints[0],RoutePoints[End]))continue;
        RoutePoints.Swap(1,End);
        return true;
    }
    return false;
}

bool AMemoryRoomPCG::SampleChapterGroundPoints(const UMemoryRoomPointsSettings& Settings)
{
    AMemoryChapterPCG* Layout=Spawner->NarrativeLayout.Get();
    if(!Layout || !Layout->bReady)return false;
    const TArray<FVector>& Floors=Layout->GetPlayerWalkFloors(SourceRoom);
    const TArray<FVector>* Fixed=Layout->GetFallbackItemFloors(SourceRoom);
    bReachableAnchor=!Floors.IsEmpty();

    auto AddPoint=[this](TArray<FPCGPoint>& Points,const FVector& Location)
    {
        FPCGPoint& Point=Points.AddDefaulted_GetRef();
        Point.Transform=FTransform(FRotator(0,Random.FRandRange(-180.f,180.f),0),Location);
        Point.Seed=Random.RandHelper(MAX_int32);
    };
    const TArray<FVector>& Candidates=Fixed?*Fixed:Floors;
    const int32 Start=Fixed?0:Random.RandHelper(Candidates.Num());
    for(int32 Index=0;Index<Candidates.Num() && StarPoints.Num()<TargetStars;++Index)
    {
        const FVector Floor=Candidates[(Start+Index)%Candidates.Num()];
        if(Fixed && !Layout->IsPlayerFloorReachable(SourceRoom,Floor))continue;
        if(StarPoints.ContainsByPredicate([&](const FPCGPoint& Point)
            {return FVector::DistSquared2D(Point.Transform.GetLocation(),Floor)<FMath::Square(Settings.StarSpacing);}))continue;
        AddPoint(StarPoints,Floor+FVector(0,0,2));
    }
    if(StarPoints.Num()!=TargetStars)
    {
        bSamplingFailed=true;
        SamplingPhase=TEXT("MissingPlayerItemFloor");
        UE_LOG(LogTemp,Warning,TEXT("MEMORY_PLAYER_ITEM_FLOOR_MISSING room=%s requested=%d placed=%d candidates=%d fixed=%d"),
            *SourceRoom->GetName(),TargetStars,StarPoints.Num(),Candidates.Num(),Fixed!=nullptr);
        return true;
    }

    if(bGenerateShadow)
    {
        // Use physically reachable floor samples and a distinct birth location for each shadow.
        check(!Floors.IsEmpty()); // bReady guarantees a reachable interior in every room.
        const auto* Defaults=Spawner->ShadowClass.GetDefaultObject();
        const double Half=Defaults->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(MemoryRoomShadowSpawn),false,this);
        const float Radius=Defaults->GetCapsuleComponent()->GetScaledCapsuleRadius();
        const FCollisionShape Shape=FCollisionShape::MakeCapsule(Radius,Half);
        TInlineComponentArray<UBoxComponent*> RoomBoxes(SourceRoom.Get());
        RoomBoxes.RemoveAll([](const UBoxComponent* Box){return !Box->GetName().StartsWith(TEXT("overlapbox"));});
        auto InRoom=[&](const FVector& Point)
        {
            return RoomBoxes.ContainsByPredicate([&](const UBoxComponent* Box)
            {
                const FVector Local=Box->GetComponentTransform().InverseTransformPosition(Point);
                const FVector Extent=Box->GetUnscaledBoxExtent();
                return FMath::Abs(Local.X)<Extent.X && FMath::Abs(Local.Y)<Extent.Y;
            });
        };
        const int32 TargetShadows=Spawner->NarrativeShadowTargets.FindRef(SourceRoom);
        const double Separation=FMath::Max(155.,2.*Radius+30.);
        for(int32 Index=0;Index<TargetShadows;++Index)
        {
            FVector Chosen=Floors[0];
            double Best=-1.;
            for(const FVector& Floor:Floors)
            {
                if(ShadowPoints.ContainsByPredicate([&](const FPCGPoint& Point)
                    {return FVector::DistSquared2D(Point.Transform.GetLocation(),Floor)<FMath::Square(Separation);}))continue;
                const double Distance=FVector::Dist2D(Floor,Spawner->NarrativeEntry);
                // Vary placements across runs/rooms without placing shadows by the
                // player when safe points farther than the entry radius are available.
                double Score=Distance;
                if(Distance>=Defaults->BirthSafeRadius)
                    Score=Defaults->BirthSafeRadius+Random.FRandRange(0.f,1000.f);
                for(const FPCGPoint& Star:StarPoints)
                    if(Distance>=Defaults->BirthSafeRadius && FVector::DistSquared2D(Star.Transform.GetLocation(),Floor)<FMath::Square(300.))
                    {Score=Defaults->BirthSafeRadius;break;}
                // Prefer a clear start with a walkable local leg, even when props
                // leave the player floor sample concentrated in a doorway.
                constexpr double MobileBonus=1000000.;
                if(Distance>=Defaults->BirthSafeRadius)Score+=2.*MobileBonus;
                if(Score+MobileBonus<=Best)continue;
                FHitResult Support;
                if(!GetWorld()->LineTraceSingleByChannel(Support,Floor+FVector(0,0,20.),
                    Floor-FVector(0,0,450.),MemorySpiritMovement::Channel,Query) || Support.ImpactNormal.Z<.71)continue;
                if(GetWorld()->OverlapBlockingTestByChannel(Support.ImpactPoint+FVector(0,0,Half+3.),
                    FQuat::Identity,MemorySpiritMovement::Channel,Shape,Query))continue;
                const FVector Lift(0,0,Half+3.);
                for(int32 Direction=0;Direction<8;++Direction)
                {
                    const FVector End=Support.ImpactPoint+FVector(155.,0,0).RotateAngleAxis(Direction*45.,FVector::UpVector);
                    if(!InRoom(End) || !InRoom((End+Support.ImpactPoint)*.5))continue;
                    FHitResult Ground;
                    if(!GetWorld()->LineTraceSingleByChannel(Ground,End+FVector(0,0,30.),End-FVector(0,0,30.),MemorySpiritMovement::Channel,Query) ||
                        Ground.ImpactNormal.Z<.71 || GetWorld()->SweepTestByChannel(Support.ImpactPoint+Lift,Ground.ImpactPoint+Lift,
                        FQuat::Identity,MemorySpiritMovement::Channel,Shape,Query))continue;
                    if(Distance>=Defaults->BirthSafeRadius && FVector::Dist2D(Ground.ImpactPoint,Spawner->NarrativeEntry)<Defaults->BirthSafeRadius)continue;
                    Score+=MobileBonus;
                    break;
                }
                if(Score>Best){Best=Score;Chosen=Support.ImpactPoint;}
            }
            if(Index>0 && Best<0.)
            {
                bSamplingFailed=true;
                SamplingPhase=TEXT("MissingDistinctShadowFloor");
                UE_LOG(LogTemp,Warning,TEXT("MEMORY_SHADOW_FLOOR_MISSING room=%s target=%d placed=%d"),
                    *GetNameSafe(SourceRoom),TargetShadows,ShadowPoints.Num());
                return true;
            }
            AddPoint(ShadowPoints,Chosen+FVector(0,0,Half+3.));
        }
    }
    bSamplingComplete=true;
    SamplingPhase=TEXT("Complete");
    return true;
}

bool AMemoryRoomPCG::TryAssignChapterPatrol(AForgettingShadow& Shadow)
{
    const AMemoryChapterPCG* Layout=Spawner->NarrativeLayout.Get();
    if(!Layout || !Layout->bReady)return false;
    UNavigationSystemV1* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    const ANavigationData* Data=Nav?Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate):nullptr;
    const TArray<FVector>& Floors=Layout->GetPlayerWalkFloors(SourceRoom);
    if(Floors.IsEmpty())return false;
    RoutePoints.Reset();
    PatrolPathPoints.Reset();
    DoorPatrolOutward=FVector::ZeroVector;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MemoryLocalShadowPatrol),false,&Shadow);
    const float Height=Shadow.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const FVector Feet=Shadow.GetActorLocation()-FVector(0,0,Height);
    FVector Start;
    if(!MemorySpiritMovement::FindFloor(Shadow,Feet,Start,150.))return false;
    RoutePoints.Add(Start);
    const double SafeSq=FMath::Square(Shadow.BirthSafeRadius);
    const bool StartSafe=FVector::DistSquared2D(Start,Spawner->NarrativeEntry)<SafeSq;
    const int32 Offset=Random.RandHelper(Floors.Num());
    const int32 Probes=FMath::Min(96,Floors.Num());
    for(int32 I=0;I<Probes && RoutePoints.Num()<5;++I)
    {
        const FVector Floor=Floors[(Offset+I*Floors.Num()/Probes)%Floors.Num()];
        if(!StartSafe && FVector::DistSquared2D(Floor,Spawner->NarrativeEntry)<SafeSq)continue;
        if(RoutePoints.ContainsByPredicate([&](const FVector& Other){return FVector::DistSquared2D(Floor,Other)<FMath::Square(125.f);}))continue;
        FVector Point;
        if(!MemorySpiritMovement::FindFloor(Shadow,Floor,Point,115.) ||
            !MemorySpiritMovement::CanWalkStraight(Shadow,Start,Point))continue;
        RoutePoints.Add(Point);
    }
    // The player's reachable floor grid deliberately excludes props. Spirits
    // can pass them, so also probe real structure in all directions nearby.
    const int32 DirectionOffset=Random.RandHelper(8);
    for(double Radius:{175.,260.,125.})
        for(int32 D=0;D<8;++D)
        {
            if(RoutePoints.Num()>=10)break;
            const FVector P=Start+FVector(Radius,0,0).RotateAngleAxis(45.*(D+DirectionOffset),FVector::UpVector);
            if(!StartSafe && FVector::DistSquared2D(P,Spawner->NarrativeEntry)<SafeSq)continue;
            FVector Floor;
            if(MemorySpiritMovement::FindFloor(Shadow,P,Floor,75.) && MemorySpiritMovement::CanWalkStraight(Shadow,Start,Floor))
                RoutePoints.Add(Floor);
        }
    if(RoutePoints.Num()<2 || !SampleDoorPatrol(Shadow,Nav,Data,Query))
    {
        RoutePoints.Reset();return false;
    }
    // Movement begins at the PCG spawn position. Assigning or retrying a patrol
    // never teleports the character across an interior wall or into another room.
    Shadow.AssignedRoom=SourceRoom;
    Shadow.SetOwner(SourceRoom);
    Shadow.ApplyChapterPatrol(*this);
    return Shadow.PatrolRoute.Num()>=2;
}

bool AMemoryRoomPCG::SampleGroundPoints(const UMemoryRoomPointsSettings* Settings)
{
    if(bSamplingComplete || bSamplingFailed)return true;
    if(!IsValid(SourceRoom) || !IsValid(Spawner) || !Settings){bSamplingFailed=true;return true;}
    if(Spawner->bNarrativePopulation)return SampleChapterGroundPoints(*Settings);
    const double Now=FPlatformTime::Seconds();
    if(SamplingStartedAt==0)SamplingStartedAt=Now;
    if(Now-SamplingStartedAt>60.0)
    {
        bSamplingFailed=true;
        UE_LOG(LogTemp,Error,TEXT("MEMORY_PCG_NAV_FAILED room=%s phase=%s real_seconds=%.1f stars=%d/%d route=%d shadow=%d route_attempts=%d item_attempts=%d paths=%d"),
            *SourceRoom->GetName(),*SamplingPhase.ToString(),Now-SamplingStartedAt,StarPoints.Num(),TargetStars,RoutePoints.Num(),ShadowPoints.Num(),RouteAttempts,ItemAttempts,PathQueries);
        ReportPopulationStatus(true);return true;
    }
    if(GetWorld()->TimeSeconds<NextSampleTime)return false;
    // All room PCG elements execute on the game thread. Share a bounded budget
    // rather than running thousands of synchronous path queries in one frame.
    static uint64 BudgetFrame=MAX_uint64;
    static double FrameSamplingSeconds=0;
    if(BudgetFrame!=GFrameCounter){BudgetFrame=GFrameCounter;FrameSamplingSeconds=0;}
    if(FrameSamplingSeconds>=.012)return false;
    const double SliceStarted=FPlatformTime::Seconds();
    const double SliceDeadline=SliceStarted+FMath::Min(.003,.012-FrameSamplingSeconds);
    ON_SCOPE_EXIT {FrameSamplingSeconds+=FPlatformTime::Seconds()-SliceStarted;};
    auto HasBudget=[&](){return FPlatformTime::Seconds()<SliceDeadline;};
    NextSampleTime=GetWorld()->TimeSeconds+.03;
    UNavigationSystemV1* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    if(!Nav){SamplingPhase=TEXT("WaitingNavigationSystem");return false;}
    const ANavigationData* Data=Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate);
    if(!Data){SamplingPhase=TEXT("WaitingNavigationData");return false;}
    const FTransform Transform=RoomBounds->GetComponentTransform();const FVector Extent=RoomBounds->GetUnscaledBoxExtent();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MemoryPCGGround),false,this);
    for(TActorIterator<AMemorySpirit> It(GetWorld());It;++It)Query.AddIgnoredActor(*It);
    auto Connected=[&](const FVector& From,const FVector& To,TArray<FVector>* Polyline=nullptr)->bool
    {
        ++PathQueries;
        FPathFindingQuery Path(this,*Data,From,To);Path.SetAllowPartialPaths(false);
        if(!Polyline)return Nav->TestPathSync(Path,EPathFindingMode::Regular);
        const FPathFindingResult Found=Nav->FindPathSync(Path,EPathFindingMode::Regular);
        if(!Found.IsSuccessful() || !Found.Path.IsValid() || Found.Path->IsPartial())return false;
        for(const FNavPathPoint& Point:Found.Path->GetPathPoints())Polyline->Add(Point.Location);
        return true;
    };
    auto GroundPoint=[&](FVector& Out)->bool
    {
        const FVector Local(Random.FRandRange(-Extent.X*Settings->InteriorRatio,Extent.X*Settings->InteriorRatio),
            Random.FRandRange(-Extent.Y*Settings->InteriorRatio,Extent.Y*Settings->InteriorRatio),0);
        FNavLocation N;if(!Nav->ProjectPointToNavigation(Transform.TransformPosition(Local),N,FVector(100,100,500)))return false;
        const FVector Inside=Transform.InverseTransformPosition(N.Location);
        if(FMath::Abs(Inside.X)>Extent.X-95 || FMath::Abs(Inside.Y)>Extent.Y-95)return false;
        FHitResult Hit;
        if(!GetWorld()->LineTraceSingleByChannel(Hit,N.Location+FVector(0,0,35),N.Location-FVector(0,0,160),ECC_Visibility,Query) || Hit.ImpactNormal.Z<.7f)return false;
        Out=Hit.ImpactPoint;return true;
    };
    if(bGenerateShadow && ShadowPoints.IsEmpty())
    {
        SamplingPhase=TEXT("ClosedShadowPatrol");
        auto ResetCandidate=[&](){CandidateRoute.Reset();CandidatePatrolPath.Reset();CandidateRouteTries=0;CandidatePathLeg=0;};
        while(HasBudget())
        {
            if(CandidateRoute.IsEmpty())
            {
                ++RouteAttempts;FVector Birth;if(!GroundPoint(Birth))continue;
                if(GetWorld()->OverlapBlockingTestByChannel(Birth+FVector(0,0,73),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(30,70),Query))continue;
                CandidateRoute.Add(Birth);
            }
            if(CandidateRoute.Num()<4)
            {
                if(++CandidateRouteTries>64){ResetCandidate();continue;}
                const FVector Offset=FVector(Random.FRandRange(160.f,410.f),0,0).RotateAngleAxis(Random.FRandRange(0.f,360.f),FVector::UpVector);
                FNavLocation N;if(!Nav->ProjectPointToNavigation(CandidateRoute[0]+Offset,N,FVector(100,100,200)))continue;
                const FVector Inside=Transform.InverseTransformPosition(N.Location);
                if(FMath::Abs(Inside.X)>Extent.X-130 || FMath::Abs(Inside.Y)>Extent.Y-130)continue;
                if(CandidateRoute.ContainsByPredicate([&](const FVector& P){return FVector::DistSquared2D(P,N.Location)<FMath::Square(140.f);}))continue;
                if(!Connected(CandidateRoute.Last(),N.Location))continue;
                CandidateRoute.Add(N.Location);continue;
            }
            if(CandidatePathLeg<4)
            {
                if(!Connected(CandidateRoute[CandidatePathLeg],CandidateRoute[(CandidatePathLeg+1)%4],&CandidatePatrolPath)){ResetCandidate();continue;}
                ++CandidatePathLeg;continue;
            }
            RoutePoints=CandidateRoute;PatrolPathPoints=CandidatePatrolPath;
            FPCGPoint P;P.Transform=FTransform(FRotator(0,Random.FRandRange(-180.f,180.f),0),RoutePoints[0]+FVector(0,0,73),FVector::OneVector);
            P.Seed=Random.RandHelper(MAX_int32);ShadowPoints.Add(P);ResetCandidate();break;
        }
        if(ShadowPoints.IsEmpty())return false;
    }
    SamplingPhase=TEXT("ReachableItemPoints");
    for(int32 Attempt=0;Attempt<24 && StarPoints.Num()<TargetStars && HasBudget();++Attempt)
    {
        ++ItemAttempts;FVector Ground;if(!GroundPoint(Ground))continue;
        bool Blocked=false;
        for(const FPCGPoint& P:StarPoints)if(FVector::DistSquared2D(P.Transform.GetLocation(),Ground)<FMath::Square(Settings->StarSpacing))Blocked=true;
        if(Blocked || GetWorld()->OverlapBlockingTestByChannel(Ground+FVector(0,0,50),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeSphere(38),Query))continue;
        FPCGPoint P;P.Transform=FTransform(FRotator(0,Random.FRandRange(-180.f,180.f),0),Ground+FVector(0,0,2),FVector::OneVector);
        P.Seed=Random.RandHelper(MAX_int32);StarPoints.Add(P);
    }
    bSamplingComplete=StarPoints.Num()==TargetStars && (!bGenerateShadow || (ShadowPoints.Num()==1 && RoutePoints.Num()==4));
    if(bSamplingComplete)SamplingPhase=TEXT("Complete");
    return bSamplingComplete;
}
void AMemoryRoomPCG::ReportPopulationStatus(bool bForce)
{
    if(!IsValid(Spawner))return;
    const double GameSeconds=GetWorld()->TimeSeconds;
    if(!bForce && GameSeconds<NextPopulationHeartbeat)return;
    NextPopulationHeartbeat=GameSeconds+10;
    int32 Complete=0,Failed=0,ItemPoints=0,ShadowPointCount=0,RouteCount=0,Registered=0,Reachable=0;
    FString Pending;
    for(AMemoryRoomPCG* P:Spawner->RoomPCGActors)if(IsValid(P))
    {
        Complete+=P->GraphCompletions>0;Failed+=P->bSamplingFailed;ItemPoints+=P->StarPoints.Num();ShadowPointCount+=P->ShadowPoints.Num();
        RouteCount+=P->RoutePoints.Num()>=2;Registered+=P->GeneratedActors.Num();Reachable+=P->bReachableAnchor;
        if(!P->bSamplingComplete && !P->bSamplingFailed)Pending+=FString::Printf(TEXT(" %s:%s"),*GetNameSafe(P->SourceRoom),*P->SamplingPhase.ToString());
    }
    UE_LOG(LogTemp,Display,TEXT("V13_PCG_STATUS game_seconds=%.1f populations=%d/%d completed=%d failed=%d reachable=%d item_points=%d registered_items=%d item_counter=%d shadow_points=%d registered_shadows=%d routes=%d registered_actors=%d cat=%s graph=%s pending=%s"),
        GameSeconds,Spawner->RoomPCGActors.Num(),Spawner->NarrativeRoomTargets.Num(),Complete,Failed,Reachable,ItemPoints,Spawner->SpawnedFragments.Num(),Spawner->MemoryFragmentsGenerated,
        ShadowPointCount,Spawner->SpawnedRoomShadows.Num(),RouteCount,Registered,*GetNameSafe(Spawner->SpawnedCompanion),*GetPathNameSafe(Spawner->RoomPopulationGraph),*Pending);
}
void AMemoryRoomPCG::RegisterGeneratedActor(AActor* Actor)
{
    if(!IsValid(Actor) || GeneratedActors.Contains(Actor))return;
    GeneratedActors.AddUnique(Actor);
    Actor->SetOwner(SourceRoom);Actor->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    if(IsValid(Spawner))Spawner->RegisterPCGActor(Actor,SourceRoom);
    UE_LOG(LogTemp,Display,TEXT("V13_PCG_ACTOR_REGISTERED actor=%s room=%s population=%s"),*GetNameSafe(Actor),*GetNameSafe(SourceRoom),*GetName());
}
void AMemoryRoomPCG::RepairShadowIfMissing()
{
    if(!bGenerateShadow || !bSamplingComplete || bSamplingFailed || GraphCompletions==0 || PCGComponent->IsGenerating())return;
    if(Spawner->CountChapterRoomShadows(SourceRoom)>=Spawner->NarrativeShadowTargets.FindRef(SourceRoom))return;
    if(!ShadowRepairComponent)
    {
        // A second graph component owns just the replacement actor. Rerunning
        // the primary component would destroy the room's registered collectibles.
        ShadowRepairComponent=NewObject<UPCGComponent>(this,TEXT("MissingShadowPCG"));
        ShadowRepairComponent->GenerationTrigger=EPCGComponentGenerationTrigger::GenerateOnDemand;
        AddInstanceComponent(ShadowRepairComponent);
        ShadowRepairComponent->SetGraph(Spawner->RoomPopulationGraph);
        ShadowRepairComponent->Seed=PCGComponent->Seed;
        ShadowRepairComponent->RegisterComponent();
    }
    if(!ShadowRepairComponent->IsGenerating())
    {
        UE_LOG(LogTemp,Warning,TEXT("MEMORY_ROOM_SHADOW_PCG_RETRY room=%s"),*GetNameSafe(SourceRoom));
        ShadowRepairComponent->GenerateLocal(true);
    }
}
void AMemoryRoomPCG::OnGraphGenerated(UPCGComponent*)
{
    GraphCompletions++;
    ReportPopulationStatus(true);
    if(Spawner && !Spawner->bNarrativePopulation)
    {
        bool Complete=!bSamplingFailed && bSamplingComplete;
        for(AMemoryRoomPCG* P:Spawner->RoomPCGActors)if(IsValid(P) && (P->GraphCompletions!=1 || P->bSamplingFailed || !P->bSamplingComplete))Complete=false;
        if(Complete)Spawner->SetV13GenerationReady(true);
    }
    UE_LOG(LogTemp,Display,TEXT("MEMORY_PCG_ROOM_GENERATED room=%s stars=%d shadow=%d seed=%d"),*GetNameSafe(SourceRoom),StarPoints.Num(),ShadowPoints.Num(),PCGComponent->Seed);
}
void AMemoryRoomPCG::EndPlay(const EEndPlayReason::Type Reason)
{
    // Explicitly retire mobile/detached outputs as well when their room is removed.
    if(Reason==EEndPlayReason::Destroyed)
    {
        if(ShadowRepairComponent)
        {
            ShadowRepairComponent->CancelGeneration();
            ShadowRepairComponent->CleanupLocalImmediate(true);
        }
        PCGComponent->CancelGeneration();
        for(TWeakObjectPtr<AActor> Actor:GeneratedActors)if(Actor.IsValid())Actor->Destroy();
        PCGComponent->CleanupLocalImmediate(true);
    }
    Super::EndPlay(Reason);
}
void AForgettingShadow::ApplyChapterPatrol(const AMemoryRoomPCG& Room)
{
    TArray<FVector> Points;
    const bool bHasDoor=!Room.DoorPatrolOutward.IsNearlyZero();
    if(Room.RoutePoints.Num()>=2)Points={Room.RoutePoints[0],bHasDoor?Room.DoorPatrolPoint:Room.RoutePoints[1]};
    ConfigurePCGPatrol(Points,Room.Spawner->NarrativeEntry,!Room.Spawner->bV13GenerationReady);
    if(bHasDoor && PatrolRoute.Num()==2)PatrolDoorOutward=Room.DoorPatrolOutward;
    UCapsuleComponent* Capsule=GetCapsuleComponent();
    if(PatrolRoute.Num()<2)
    {
        if(!PendingPatrolPawnResponse.IsSet())PendingPatrolPawnResponse=Capsule->GetCollisionResponseToChannel(ECC_Pawn);
        Capsule->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    }
    else if(PendingPatrolPawnResponse.IsSet())
    {
        Capsule->SetCollisionResponseToChannel(ECC_Pawn,PendingPatrolPawnResponse.GetValue());
        PendingPatrolPawnResponse.Reset();
    }
}
void AForgettingShadow::InitializeFromPCG()
{
    if(AMemoryRoomPCG* Room=Cast<AMemoryRoomPCG>(GetAttachParentActor()))
    {
        AssignedRoom=Room->SourceRoom;
        if(Room->Spawner && Room->Spawner->bNarrativePopulation)
        {
            if(!Room->TryAssignChapterPatrol(*this))ApplyChapterPatrol(*Room);
        }
        if(Room->Spawner && !Room->Spawner->bNarrativePopulation)
        {
            const APawn* P=UGameplayStatics::GetPlayerPawn(this,0);
            ConfigurePCGPatrol(Room->RoutePoints,P?P->GetActorLocation():GetActorLocation()-FVector(1000,0,0),true);
        }
        Room->RegisterGeneratedActor(this);
    }
}
void AMemoryFragment::InitializeFromPCG()
{RefreshPickupTrigger();if(AMemoryRoomPCG* Room=Cast<AMemoryRoomPCG>(GetAttachParentActor())){SourceRoom=Room->SourceRoom;Room->RegisterGeneratedActor(this);}}
void AMemoryAISpawner::RegisterPCGActor(AActor* Actor,AActor* Room)
{
    if(AForgettingShadow* Shadow=Cast<AForgettingShadow>(Actor))
    {
        Shadow->AssignedRoom=Room;
        if (bNarrativePopulation)
        {
            if(SpawnedRoomShadows.Contains(Shadow))return;
            if(CountChapterRoomShadows(Room)>=NarrativeShadowTargets.FindRef(Room)){Shadow->Destroy();return;}
            Shadow->bExtendedStay=bExtendedStay;
            Shadow->ConfigureV13Phase(NarrativeChapter,NarrativeBaseRunSpeed,bStoryMode);
            if(NarrativeDay==1)Shadow->DetectionDistance*=.8f;
            if(NarrativeDay==3)Shadow->DetectionDistance*=1.1f;
        }
        SpawnedRoomShadows.AddUnique(Shadow);if(!IsValid(SpawnedShadow))SpawnedShadow=Shadow;
    }
    if(AMemoryFragment* Fragment=Cast<AMemoryFragment>(Actor))
    {
        Fragment->SourceRoom=Room;
        if (bNarrativePopulation)
        {
            UMemoryNarrativeSubsystem* Narrative=GetWorld()->GetSubsystem<UMemoryNarrativeSubsystem>();
            if(!Narrative || !Narrative->ConfigureGeneratedFragment(Fragment)){Fragment->Destroy();return;}
            NarrativeDrawnItems.Add(Fragment->NarrativeItem.ItemID);
        }
        SpawnedFragments.AddUnique(Fragment);MemoryFragmentsGenerated++;
    }
}
void AMemoryAISpawner::ClearNarrativePopulation()
{
    for (AMemoryRoomPCG* Population : RoomPCGActors) if (IsValid(Population)) Population->Destroy();
    for (AMemoryFragment* Fragment : SpawnedFragments) if (IsValid(Fragment)) Fragment->Destroy();
    for (AForgettingShadow* Shadow : SpawnedRoomShadows) if (IsValid(Shadow)) Shadow->Destroy();
    if (IsValid(SpawnedCompanion)) SpawnedCompanion->Destroy();
    RoomPCGActors.Reset();
    SpawnedFragments.Reset();
    SpawnedRoomShadows.Reset();
    NarrativeRoomTargets.Reset();
    NarrativeShadowTargets.Reset();
    NarrativeDrawnItems.Reset();
    NarrativeLayout.Reset();
    SetV13GenerationReady(false);
    SpawnedCompanion = nullptr;
    SpawnedShadow = nullptr;
    MemoryFragmentsGenerated = 0;
    PCGScanClock = 0;
    Elapsed = 0;
    RetryClock = 0;
}
int32 AMemoryAISpawner::CountChapterRoomShadows(const AActor* Room) const
{
    int32 Count=0;
    for(const AForgettingShadow* Shadow:SpawnedRoomShadows)
        if(IsValid(Shadow) && !Shadow->IsActorBeingDestroyed() && Shadow->AssignedRoom==Room)++Count;
    return Count;
}
bool AMemoryAISpawner::HasAllChapterShadows() const
{
    if(NarrativeShadowTargets.IsEmpty())return false;
    int32 Expected=0;
    for(const auto& Target:NarrativeShadowTargets)
    {
        if(CountChapterRoomShadows(Target.Key.Get())!=Target.Value)return false;
        Expected+=Target.Value;
    }
    return SpawnedRoomShadows.Num()==Expected;
}
void AMemoryAISpawner::UpdateRoomPCG()
{
    for(AMemoryRoomPCG* Population:RoomPCGActors)if(IsValid(Population) && (!IsValid(Population->SourceRoom) || Population->SourceRoom->IsActorBeingDestroyed()))Population->Destroy();
    RoomPCGActors.RemoveAll([](const AMemoryRoomPCG* P){return !IsValid(P) || P->IsActorBeingDestroyed();});
    SpawnedRoomShadows.RemoveAll([](const AForgettingShadow* S){return !IsValid(S) || S->IsActorBeingDestroyed();});
    SpawnedShadow=SpawnedRoomShadows.IsEmpty()?nullptr:SpawnedRoomShadows[0];
    if(!RoomPCGActors.IsEmpty() && IsValid(RoomPCGActors[0]))RoomPCGActors[0]->ReportPopulationStatus();
    if(!RoomPopulationGraph || Elapsed<InitialDelay || PCGScanClock<1.f)return;
    PCGScanClock=0;
    if(bNarrativePopulation)
    {
        if(!NarrativeLayout.IsValid() || !NarrativeLayout->bReady)return;
        if(!bV13GenerationReady)
            for(AMemoryRoomPCG* P:RoomPCGActors)if(IsValid(P))P->RepairShadowIfMissing();
        for(AForgettingShadow* Shadow:SpawnedRoomShadows)
        {
            if(!IsValid(Shadow) || Shadow->PatrolRoute.Num()>=2)continue;
            const auto* Population=RoomPCGActors.FindByPredicate([Shadow](const AMemoryRoomPCG* P)
                {return IsValid(P) && P->SourceRoom==Shadow->AssignedRoom;});
            if(Population && (*Population)->bSamplingComplete && (*Population)->TryAssignChapterPatrol(*Shadow))
                UE_LOG(LogTemp,Display,TEXT("MEMORY_SHADOW_LOCAL_ROUTE room=%s"),*GetNameSafe(Shadow->AssignedRoom));
        }
    }
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        AActor* Room=*It;if(Room->IsActorBeingDestroyed() || Room->GetGameTimeSinceCreation()<.4f)continue;
        if (bNarrativePopulation && !NarrativeRoomTargets.Contains(Room)) continue;
        if(RoomPCGActors.ContainsByPredicate([Room](const AMemoryRoomPCG* P){return P->SourceRoom==Room;}))continue;
        TArray<UBoxComponent*> Boxes;Room->GetComponents(Boxes);UBoxComponent* Box=nullptr;
        for(UBoxComponent* Candidate:Boxes)if(Candidate->GetName().StartsWith(TEXT("overlapbox"))){Box=Candidate;break;}
        if(!Box)continue;
        FActorSpawnParameters Params;Params.Owner=Room;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AMemoryRoomPCG* Population=GetWorld()->SpawnActor<AMemoryRoomPCG>(AMemoryRoomPCG::StaticClass(),Box->GetComponentTransform(),Params);
        if(!Population)continue;
        Population->Initialize(this,Room,Box,bNarrativePopulation?int32(HashCombine(GetTypeHash(Room->GetActorLocation()),GetTypeHash(NarrativeChapter))):FMath::Rand());RoomPCGActors.Add(Population);
    }
}

int32 UMemoryPCGSetup::MigrateStarSpawnSettings(UPCGGraph* Graph)
{
#if WITH_EDITOR
    if(!Graph)return -1;
    int32 Removed=0;
    for(UPCGNode* Node:Graph->GetNodes())
    {
        auto* Settings=Cast<UPCGSpawnActorSettings>(Node->GetSettings());
        if(!Settings)continue;
        Settings->Modify();
        Removed+=Settings->SpawnedActorPropertyOverrideDescriptions.RemoveAll(
            [](const FPCGObjectPropertyOverrideDescription& Override){return Override.PropertyTarget==TEXT("bCollectible");});
    }
    if(Removed>0)Graph->MarkPackageDirty();
    return Removed;
#else
    return -1;
#endif
}

FString UMemoryPCGSetup::ConfigureGraph(UPCGGraph* Graph,TSubclassOf<AForgettingShadow> ShadowClass,TSubclassOf<AMemoryFragment> FragmentClass)
{
#if WITH_EDITOR
    if(!Graph || !ShadowClass || !FragmentClass)return TEXT("FAIL: missing graph or actor class");
    const TArray<UPCGNode*> Old=Graph->GetNodes();for(UPCGNode* Node:Old)Graph->RemoveNode(Node);
    UMemoryRoomPointsSettings* PointsSettings=nullptr;UPCGNode* Points=Graph->AddNodeOfType(PointsSettings);Points->SetNodePosition(0,0);
    auto SpawnNode=[&](TSubclassOf<AActor> ActorClass,FName Pin,int32 Y)
    {
        UPCGSpawnActorSettings* Settings=nullptr;UPCGNode* Node=Graph->AddNodeOfType(Settings);
        Settings->Option=EPCGSpawnActorOption::NoMerging;Settings->SetTemplateActorClass(ActorClass);
        Settings->AttachOptions=EPCGAttachOptions::Attached;Settings->PostSpawnFunctionNames={TEXT("InitializeFromPCG")};
        Settings->TagsToAddOnActors={TEXT("MemoryPCGGenerated")};Settings->bDeleteActorsBeforeGeneration=true;
        Node->NodeTitle=Pin==TEXT("Stars")?TEXT("Spawn Memory Stars"):TEXT("Spawn Forgetting Shadow");
        Node->SetNodePosition(450,Y);Graph->AddEdge(Points,Pin,Node,PCGPinConstants::DefaultInputLabel);
        Graph->AddEdge(Node,PCGPinConstants::DefaultOutputLabel,Graph->GetOutputNode(),PCGPinConstants::DefaultOutputLabel);
    };
    SpawnNode(ShadowClass,TEXT("Shadows"),-150);SpawnNode(FragmentClass,TEXT("Stars"),180);
    Graph->GetInputNode()->SetNodePosition(-350,-250);Graph->GetOutputNode()->SetNodePosition(900,0);
    Graph->MarkPackageDirty();
    return TEXT("PASS: ground sampler -> two native PCG Spawn Actor nodes");
#else
    return TEXT("FAIL: editor only");
#endif
}

FString UMemoryPCGSetup::ConfigurePopulationGraphs(UPCGGraph* RootGraph,UPCGGraph* ItemsGraph,UPCGGraph* ShadowGraph,
    TSubclassOf<AForgettingShadow> ShadowClass,TSubclassOf<AMemoryFragment> FragmentClass)
{
#if WITH_EDITOR
    if(!RootGraph || !ItemsGraph || !ShadowGraph || !ShadowClass || !FragmentClass)return TEXT("FAIL: incomplete population graph inputs");
    auto Clear=[](UPCGGraph* G){const TArray<UPCGNode*> Old=G->GetNodes();for(UPCGNode* N:Old)G->RemoveNode(N);};
    auto Child=[&](UPCGGraph* G,TSubclassOf<AActor> Class,FName Title)
    {
        Clear(G);UPCGSpawnActorSettings* S=nullptr;UPCGNode* Spawn=G->AddNodeOfType(S);
        S->Option=EPCGSpawnActorOption::NoMerging;S->SetTemplateActorClass(Class);
        S->AttachOptions=EPCGAttachOptions::Attached;S->PostSpawnFunctionNames={TEXT("InitializeFromPCG")};
        S->TagsToAddOnActors={TEXT("MemoryPCGGenerated")};S->bDeleteActorsBeforeGeneration=true;
        Spawn->NodeTitle=Title;Spawn->SetNodePosition(200,0);
        G->AddEdge(G->GetInputNode(),PCGPinConstants::DefaultInputLabel,Spawn,PCGPinConstants::DefaultInputLabel);
        G->AddEdge(Spawn,PCGPinConstants::DefaultOutputLabel,G->GetOutputNode(),PCGPinConstants::DefaultOutputLabel);
        G->GetOutputNode()->SetNodePosition(600,0);G->MarkPackageDirty();
    };
    Child(ItemsGraph,FragmentClass,TEXT("Spawn six chapter memory items"));
    Child(ShadowGraph,ShadowClass,TEXT("Spawn route-assigned forgetting shadows"));
    Clear(RootGraph);
    UMemoryRoomPointsSettings* S=nullptr;UPCGNode* Sampler=RootGraph->AddNodeOfType(S);Sampler->SetNodePosition(0,0);
    auto Call=[&](UPCGGraph* ChildGraph,FName Pin,int32 Y)
    {
        UPCGSubgraphSettings* Settings=nullptr;UPCGNode* Node=RootGraph->AddNodeOfType(Settings);
        Settings->SetSubgraph(ChildGraph);Node->SetNodePosition(450,Y);
        RootGraph->AddEdge(Sampler,Pin,Node,PCGPinConstants::DefaultInputLabel);
        RootGraph->AddEdge(Node,PCGPinConstants::DefaultOutputLabel,RootGraph->GetOutputNode(),PCGPinConstants::DefaultOutputLabel);
    };
    Call(ShadowGraph,TEXT("Shadows"),-160);Call(ItemsGraph,TEXT("Stars"),160);
    RootGraph->GetOutputNode()->SetNodePosition(900,0);RootGraph->MarkPackageDirty();
    return TEXT("PASS: reachable ground/closed patrol sampler -> separate Items and Shadows PCG subgraphs -> native Spawn Actor");
#else
    return TEXT("FAIL: editor required");
#endif
}
