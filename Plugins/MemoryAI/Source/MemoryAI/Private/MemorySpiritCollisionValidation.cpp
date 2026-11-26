#include "MemorySpiritMovement.h"
#if !UE_BUILD_SHIPPING
#include "MemoryChapterPCG.h"
#include "MemoryCharacters.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

bool MemorySpiritMovement::Validate(AMemoryChapterPCG& Chapter, AMemorySpirit& Cat, AMemorySpirit& Shadow, FString& Error)
{
    UWorld* World=Chapter.GetWorld();
    int32 RealWalls=0, PassableProps=0;
    for(AActor* Room:Chapter.Rooms)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(Room);
        int32 Structure=0;
        for(auto* Part:Parts)
        {
            if(!Part->IsQueryCollisionEnabled())continue;
            if(Part->GetCollisionResponseToChannel(Channel)==ECR_Block)
            {
                ++Structure;
                if(Part->Bounds.BoxExtent.Z>=80.)++RealWalls;
            }
            else if(Part->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block)++PassableProps;
        }
        if(!Structure){Error=FString::Printf(TEXT("no spirit structure in %s"),*Room->GetName());return false;}
    }
    if(!RealWalls || !PassableProps){Error=TEXT("actual chapter wall or furniture missing");return false;}

    // Exercise the chapter's real doorway tree as well as isolated capsule response.
    // A straight line must actually hit a wall before this qualifies as a detour.
    int32 VerifiedDetours=0;
    for(auto* Spirit:{&Cat,&Shadow})
    {
        bool Verified=false;
        for(int32 A=0;A<Chapter.Rooms.Num() && !Verified;++A)
            for(int32 B=A+1;B<Chapter.Rooms.Num() && !Verified;++B)
            {
                const auto& In=Chapter.GetPlayerWalkFloors(Chapter.Rooms[A]);
                const auto& Out=Chapter.GetPlayerWalkFloors(Chapter.Rooms[B]);
                if(In.IsEmpty() || Out.IsEmpty())continue;
                FVector Start,End;
                if(!FindFloor(*Spirit,In[In.Num()/2],Start,220.) || !FindFloor(*Spirit,Out[Out.Num()/2],End,220.))continue;
                if(CanWalkStraight(*Spirit,Start,End))continue;
                FHitResult WallHit;
                FCollisionQueryParams Q(SCENE_QUERY_STAT(MemorySpiritRealDoor),false,Spirit);
                if(!World->LineTraceSingleByChannel(WallHit,Start+FVector(0,0,60.),End+FVector(0,0,60.),Channel,Q))continue;
                TArray<FVector> Detour;
                if(!Chapter.FindSpiritDetour(*Spirit,Start,End,Detour) || Detour.Num()<3)continue;
                Verified=true;
                for(int32 I=1;I<Detour.Num();++I)
                    if(!CanWalkStraight(*Spirit,Detour[I-1],Detour[I])){Verified=false;break;}
                if(Verified)++VerifiedDetours;
            }
        if(!Verified){Error=FString::Printf(TEXT("no physical inter-room detour for %s"),*Spirit->GetName());return false;}
    }


    const FVector Origin(400000.,400000.,10000.);
    FActorSpawnParameters Params;
    Params.ObjectFlags|=RF_Transient;
    AActor* Fixture=World->SpawnActor<AActor>(AActor::StaticClass(),Origin,FRotator::ZeroRotator,Params);
    if(!Fixture){Error=TEXT("unable to create collision test fixture");return false;}
    auto Box=[&](const FVector& Pos,const FVector& Extent,ECollisionResponse Response)
    {
        auto* Component=NewObject<UBoxComponent>(Fixture);
        Fixture->AddInstanceComponent(Component);
        if(!Fixture->GetRootComponent())Fixture->SetRootComponent(Component);
        else Component->SetupAttachment(Fixture->GetRootComponent());
        Component->SetBoxExtent(Extent);
        Component->SetCollisionProfileName(TEXT("BlockAll"));
        Component->SetCollisionResponseToChannel(Channel,Response);
        Component->SetCanEverAffectNavigation(false);
        Component->RegisterComponent();
        Component->SetWorldLocation(Origin+Pos);
        return Component;
    };
    Box(FVector(0,0,-10),FVector(850,250,10),ECR_Block);
    auto* Prop=Box(FVector(0,0,100),FVector(18,220,100),ECR_Ignore);
    auto* Wall=Box(FVector(300,0,120),FVector(18,220,120),ECR_Block);
    for(auto* Spirit:{&Cat,&Shadow})
    {
        auto* Body=Spirit->GetCapsuleComponent();
        const FTransform Saved=Spirit->GetActorTransform();
        const FVector Src=Origin+FVector(-165,0,Body->GetScaledCapsuleHalfHeight()+3.);
        FVector Ground;
        FHitResult Hit;
        const bool UsesChannel=Body->GetCollisionObjectType()==Channel && Body->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Ignore;
        Spirit->SetActorLocation(Src,false,nullptr,ETeleportType::TeleportPhysics);
        const bool FloorOK=FindFloor(*Spirit,Origin,Ground,45.) && FMath::Abs(Ground.Z-Origin.Z)<2.;
        const bool Direct=CanWalkStraight(*Spirit,Origin-FVector(165,0,0),Origin+FVector(165,0,0));
        Spirit->SetActorLocation(Src+FVector(330,0,0),true,&Hit);
        const bool Through=!Hit.bBlockingHit && Spirit->GetActorLocation().X>=Origin.X+160;
        Spirit->SetActorLocation(Src+FVector(640,0,0),true,&Hit);
        const bool Stopped=Hit.bBlockingHit && Hit.GetComponent()==Wall && Spirit->GetActorLocation().X<Origin.X+283.;
        Spirit->SetActorTransform(Saved,false,nullptr,ETeleportType::TeleportPhysics);
        if(!UsesChannel || !FloorOK || !Direct || !Through || !Stopped)
        {
            Error=FString::Printf(TEXT("%s channel=%d floor=%d direct=%d through=%d stopped=%d"),
                *Spirit->GetName(),UsesChannel,FloorOK,Direct,Through,Stopped);
            Fixture->Destroy();return false;
        }
    }
    FHitResult PlayerHit;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(MemorySpiritPlayerFixture),false);
    World->LineTraceSingleByChannel(PlayerHit,Origin+FVector(-165,0,65),Origin+FVector(165,0,65),ECC_Pawn,Q);
    const bool PlayerBlocked=PlayerHit.GetComponent()==Prop;
    Fixture->Destroy();
    if(!PlayerBlocked){Error=TEXT("player furniture collision changed");return false;}
    UE_LOG(LogTemp,Display,TEXT("MEMORY_SPIRIT_WALLS_PASS stage=%d rooms=%d realWallParts=%d passablePlayerBlockers=%d catAndShadowFloor=1 throughProps=1 stoppedByWall=1 playerBlocked=1 interroomDetours=%d"),
        Chapter.Stage,Chapter.Rooms.Num(),RealWalls,PassableProps,VerifiedDetours);
    return true;
}
#endif
