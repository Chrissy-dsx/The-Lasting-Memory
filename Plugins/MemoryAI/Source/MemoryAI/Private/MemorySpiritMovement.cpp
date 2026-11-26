#include "MemorySpiritMovement.h"
#include "MemoryCharacters.h"
#include "MemoryChapterPCG.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationData.h"

namespace
{
bool BlocksSpirit(const UStaticMeshComponent& Part, const FMemoryRoomDefinition& Def, const AActor& Room)
{
    if(!Part.GetStaticMesh())return false;
    if(Part.ComponentHasTag(TEXT("MemorySpiritWall")) || Part.ComponentHasTag(TEXT("MemorySpiritFloor")) ||
        Part.ComponentHasTag(TEXT("MemoryWallRepair")) || Part.ComponentHasTag(TEXT("MemoryDoorwayThreshold")))return true;
    const FString Name=Part.GetName(),Mesh=Part.GetStaticMesh()->GetName();
    if(Mesh.StartsWith(TEXT("SM_Portal_")) || Mesh.StartsWith(TEXT("BlockWall_")) || Mesh==TEXT("SM_FJH_WallPanel") ||
        Mesh==TEXT("SM_FJH_Floor") || Name.Contains(TEXT("_Finish_Floor_")) || Name.EndsWith(TEXT("_FloorFinish")) ||
        Name.StartsWith(TEXT("WJY_ExteriorWallBase")) || Name.EndsWith(TEXT("_SourceWallSkirt")) ||
        Name.EndsWith(TEXT("_UpperWall")) || Name.EndsWith(TEXT("_BelowWindow")) || Name.EndsWith(TEXT("_AboveWindow")) ||
        Name.EndsWith(TEXT("_WindowSidePier")) || Name.EndsWith(TEXT("_WindowGlass")) ||
        Name.EndsWith(TEXT("_SourceWoodWindowJamb")) || Name.EndsWith(TEXT("_SourceWoodWindowRail")) ||
        Name.Contains(TEXT("PartitionWall")))return true;

    // The pool has a recessed basin, bank and steps. Keep these actual surfaces:
    // a full-room proxy floor would incorrectly cover the open water.
    if(Room.GetClass()->GetFName()==TEXT("room_Sun03_C") &&
        (Mesh.StartsWith(TEXT("平面")) || Mesh==TEXT("立方体")))return true;

    // Some environment packs use UUID mesh names. Identify their broad base slab
    // and full-height perimeter panels in footprint space, independently of room scale/yaw.
    const FBox MeshBox=Part.GetStaticMesh()->GetBoundingBox();
    for(const auto& Area:Def.Footprints)
    {
        const FTransform Footprint=Area.LocalTransform*Room.GetActorTransform();
        const FBox B=MeshBox.TransformBy(Part.GetComponentTransform().GetRelativeTransform(Footprint).ToMatrixWithScale());
        const FVector C=B.GetCenter(),E=B.GetExtent(),H=Area.HalfExtent;
        if(H.X<=0 || H.Y<=0)continue;
        const FVector FootInRoom=Room.GetActorTransform().TransformPosition(FVector(0,0,Def.FloorHeight));
        const double Floor=Footprint.InverseTransformPosition(FootInRoom).Z;
        if(Mesh==TEXT("Cube") && E.X>=H.X*.65 && E.Y>=H.Y*.65 && FMath::Abs(B.Max.Z-Floor)<=12.)return true;
        if(B.Min.Z>Floor+38. || B.Max.Z<Floor+150.)continue;
        // Full imported side panels, or the smaller sections of template cube walls on either side of a door.
        const double Fraction=Mesh==TEXT("Cube")?.24:.72;
        if(FMath::Abs(FMath::Abs(C.X)-H.X)<=H.X*.13+15. && E.Y>=H.Y*Fraction && E.X<=H.X*.085)return true;
        if(FMath::Abs(FMath::Abs(C.Y)-H.Y)<=H.Y*.13+15. && E.X>=H.X*Fraction && E.Y<=H.Y*.085)return true;
    }
    return false;
}
}

void MemorySpiritMovement::ConfigureChapter(AMemoryChapterPCG& Chapter)
{
    for(AActor* Room:Chapter.Rooms)
    {
        if(!IsValid(Room))continue;
        const auto* Def=Chapter.Catalog->Rooms.FindByPredicate([&](const auto& D){return D.RoomClass==Room->GetClass();});
        if(!Def)continue;
        int32 Solid=0, Pass=0;
        TInlineComponentArray<UPrimitiveComponent*> Parts(Room);
        for(UPrimitiveComponent* Part:Parts)
        {
            if(!Part->IsQueryCollisionEnabled())continue;
            const auto* Mesh=Cast<UStaticMeshComponent>(Part);
            const bool Structure=Part->ComponentHasTag(TEXT("MemorySpiritWall")) ||
                Part->ComponentHasTag(TEXT("MemorySpiritFloor")) || (Mesh && BlocksSpirit(*Mesh,*Def,*Room));
            Part->SetCollisionResponseToChannel(Channel,Structure?ECR_Block:ECR_Ignore);
            if(Structure)++Solid;else ++Pass;
        }
        UE_LOG(LogTemp,Display,TEXT("MEMORY_SPIRIT_ROOM_COLLISION room=%s structure=%d pass=%d"),*Room->GetName(),Solid,Pass);
    }
    for(AActor* Cap:Chapter.Caps)if(IsValid(Cap))
    {
        TInlineComponentArray<UPrimitiveComponent*> Parts(Cap);
        for(UPrimitiveComponent* Part:Parts)
            if(Part->IsQueryCollisionEnabled())Part->SetCollisionResponseToChannel(Channel,ECR_Block);
    }
    for(UStaticMeshComponent* Threshold:Chapter.DoorwayThresholds)
        if(IsValid(Threshold))Threshold->SetCollisionResponseToChannel(Channel,ECR_Block);
    for(AActor* A:Chapter.Ceilings)if(auto* Roof=Cast<AMemoryChapterCeiling>(A))
        Roof->Ceiling->SetCollisionResponseToChannel(Channel,ECR_Block);
}

bool MemorySpiritMovement::FindFloor(const AMemorySpirit& Spirit, const FVector& Near, FVector& Floor, double Extent)
{
    FHitResult Hit;
    const auto* C=Spirit.GetCapsuleComponent();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(MemorySpiritFloor),false,&Spirit);
    const auto Response=FCollisionResponseParams(C->GetCollisionResponseToChannels());
    const FVector Up(0,0,FMath::Min(Extent,double(Spirit.GetCharacterMovement()->MaxStepHeight)+2.));
    const FVector Down(0,0,Extent);
    if(!Spirit.GetWorld()->LineTraceSingleByChannel(Hit,Near+Up,Near-Down,C->GetCollisionObjectType(),Query,Response) ||
        Hit.bStartPenetrating || !Spirit.GetCharacterMovement()->IsWalkable(Hit))return false;
    Floor=Hit.ImpactPoint;
    return true;
}

bool MemorySpiritMovement::FindPlayerApproachFloor(const AMemorySpirit& Spirit,const APawn& Player,FVector& Result)
{
    const FVector PlayerFeet=Player.GetActorLocation()-FVector::UpVector*Player.GetSimpleCollisionHalfHeight();
    const auto* Capsule=Spirit.GetCapsuleComponent();
    const double Half=Capsule->GetScaledCapsuleHalfHeight(), Radius=Capsule->GetScaledCapsuleRadius();
    const FCollisionShape Shape=FCollisionShape::MakeCapsule(Radius,Half);
    const auto Response=FCollisionResponseParams(Capsule->GetCollisionResponseToChannels());
    FCollisionQueryParams Q(SCENE_QUERY_STAT(SpiritPlayerSide),false,&Spirit);
    Q.AddIgnoredActor(&Player);
    const FVector ToSpirit=(Spirit.GetActorLocation()-PlayerFeet).GetSafeNormal2D();
    const FVector Forward=ToSpirit.IsNearlyZero()?FVector::ForwardVector:ToSpirit;
    for(double Range:{0.,80.,155.,220.})
    {
        const int32 Directions=Range==0.?1:8;
        for(int32 I=0;I<Directions;++I)
        {
            FVector Floor;
            const FVector Offset=Range*Forward.RotateAngleAxis(45.*I,FVector::UpVector);
            if(!FindFloor(Spirit,PlayerFeet+Offset,Floor,900.))continue;
            const FVector Center=Floor+FVector(0,0,Half+2.5);
            if(Spirit.GetWorld()->OverlapBlockingTestByChannel(Center,FQuat::Identity,Channel,Shape,Q,Response))continue;
            // Check at the companion's head height. This also works when the player
            // stands on a cabinet, while requiring an opening to their side of a wall.
            const FVector OnPlayerSide(PlayerFeet.X,PlayerFeet.Y,Center.Z);
            if(Range>0. && Spirit.GetWorld()->LineTraceTestByChannel(OnPlayerSide,Center,Channel,Q,Response))continue;
            Result=Floor;
            return true;
        }
    }
    return false;
}

bool MemorySpiritMovement::CanWalkStraight(const AMemorySpirit& Spirit, const FVector& FromFloor,const FVector& ToFloor)
{
    const auto* C=Spirit.GetCapsuleComponent();
    const auto* M=Spirit.GetCharacterMovement();
    const FCollisionShape Body=FCollisionShape::MakeCapsule(C->GetScaledCapsuleRadius(),C->GetScaledCapsuleHalfHeight());
    const auto ChannelId=C->GetCollisionObjectType();
    const auto Response=FCollisionResponseParams(C->GetCollisionResponseToChannels());
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(MemorySpiritDirect),false,&Spirit);
    const FVector Lift(0,0,C->GetScaledCapsuleHalfHeight()+2.5f);
    const double Step=M->MaxStepHeight+2.;
    const int32 Count=FMath::Max(1,FMath::CeilToInt(FVector::Dist2D(FromFloor,ToFloor)/55.));
    FVector Last=FromFloor;
    for(int32 I=1;I<=Count;++I)
    {
        FVector XY=FMath::Lerp(FromFloor,ToFloor,double(I)/Count),Next;
        XY.Z=Last.Z;
        if(!FindFloor(Spirit,XY,Next,Step) || FMath::Abs(Next.Z-Last.Z)>Step)return false;
        auto Blocked=[&](const FVector& A,const FVector& B)
        {return Spirit.GetWorld()->SweepTestByChannel(A+Lift,B+Lift,FQuat::Identity,ChannelId,Body,Query,Response);};
        if(Blocked(Last,Next))
        {
            // Walking performs a step-up/step-down at a lip; a diagonal capsule sweep alone
            // snags on the riser of pool steps and small joins between different floor slabs.
            if(FMath::Abs(Last.Z-Next.Z)<1.)return false;
            const double Over=FMath::Max(Last.Z,Next.Z)+2.;
            const FVector AboveLast(Last.X,Last.Y,Over),AboveNext(Next.X,Next.Y,Over);
            if(Blocked(Last,AboveLast) || Blocked(AboveLast,AboveNext) || Blocked(AboveNext,Next))return false;
        }
        Last=Next;
    }
    return FMath::Abs(Last.Z-ToFloor.Z)<=Step;
}

bool AMemorySpirit::RequestSpiritMove(const FVector& Goal,float AcceptanceRadius)
{
    auto* AI=Cast<AAIController>(GetController());
    if(!AI)return false;
    if(!SpiritChapter.IsValid())
        return AI->MoveToLocation(Goal,AcceptanceRadius,true,true,true,false,nullptr,false)!=EPathFollowingRequestResult::Failed;

    const double Now=GetWorld()->GetTimeSeconds();
    if((Now<NextSpiritRouteCheck || AI->GetMoveStatus()!=EPathFollowingStatus::Idle) && FVector::DistSquared(Goal,LastSpiritMoveGoal)<FMath::Square(10.))
        return AI->GetMoveStatus()!=EPathFollowingStatus::Idle || FVector::DistSquared2D(GetActorLocation(),Goal)<=FMath::Square(AcceptanceRadius+GetCapsuleComponent()->GetScaledCapsuleRadius());
    NextSpiritRouteCheck=Now+.3;
    LastSpiritMoveGoal=Goal;
    FVector From,To;
    const FVector Feet=GetActorLocation()-FVector::UpVector*GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    if(!MemorySpiritMovement::FindFloor(*this,Feet,From,60.))return false;
    // Goals can be a player's centre or a collectible resting on a desk.
    const bool HaveFloor=MemorySpiritMovement::FindFloor(*this,Goal,To,260.);
    TArray<FVector> Waypoints;
    if(HaveFloor && MemorySpiritMovement::CanWalkStraight(*this,From,To))
    {
        if(FVector::DistSquared(From,To)<=FMath::Square(AcceptanceRadius)){AI->StopMovement();return true;}
        Waypoints={From,To};
    }
    else if(!HaveFloor || !SpiritChapter->FindSpiritDetour(*this,From,To,Waypoints))
    {
        // Use Recast only after trying the physical doorway route: the player navmesh can
        // lead over a desk, whereas this capsule walks on the floor under it.
        return AI->MoveToLocation(HaveFloor?To:Goal,AcceptanceRadius,false,true,true,false,nullptr,false)!=EPathFollowingRequestResult::Failed;
    }
    FNavPathSharedPtr Path=MakeShared<FNavigationPath,ESPMode::ThreadSafe>();
    for(const FVector& P:Waypoints)Path->GetPathPoints().Emplace(P);
    Path->SetSourceActor(*this);
    Path->MarkReady();
    FAIMoveRequest Request(To);
    Request.SetAcceptanceRadius(AcceptanceRadius);
    Request.SetUsePathfinding(false);
    Request.SetReachTestIncludesAgentRadius(false);
    return AI->RequestMove(Request,Path).IsValid();
}
