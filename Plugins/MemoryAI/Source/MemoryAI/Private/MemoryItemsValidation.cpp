#include "MemoryCharacters.h"
#include "MemoryItems.h"
#include "MemoryPCG.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void TickMemoryItemsValidation(UWorld* W)
{
    struct FCheck
    {
        int32 Stage=0;
        bool Guide=false,Orbit=false,OrbitMoved=false,Follow=false,Picked=false,Jump=false,Landed=false;
        FVector OrbitStart,JumpStart;
        TWeakObjectPtr<AMemoryFragment> Pickup;
        TWeakObjectPtr<AForgettingShadow> Jumper;
        TWeakObjectPtr<AActor> Barrier;
    };
    static FCheck Check;
    APawn* P=UGameplayStatics::GetPlayerPawn(W,0);
    AMemoryAISpawner* Spawner=nullptr;for(TActorIterator<AMemoryAISpawner> It(W);It;++It){Spawner=*It;break;}
    ATuanziCompanion* Companion=Spawner?Spawner->SpawnedCompanion.Get():nullptr;
    UNavigationSystemV1* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
    const float Time=W->TimeSeconds;
    if(Time>=7 && Check.Stage==0 && P && Companion && Nav)
    {
        for(TActorIterator<AMemoryFragment> It(W);It;++It)
        {
            bool Placed=false;
            for(int32 I=0;I<8;I++)
            {
                const FVector Offset=FVector(450,0,0).RotateAngleAxis(I*45.f,FVector::UpVector);FNavLocation Near;
                if(Nav->ProjectPointToNavigation(It->GetActorLocation()+Offset,Near,FVector(80,80,300)))
                {P->SetActorLocation(Near.Location+FVector(0,0,P->GetSimpleCollisionHalfHeight()+3));Placed=true;break;}
            }
            if(Placed){Check.Stage=1;UE_LOG(LogTemp,Display,TEXT("MEMORY_ITEMS_TEST player placed near memory star"));break;}
        }
    }
    if(Check.Stage>=1 && Companion)
    {
        Check.Guide|=IsValid(Companion->GuidedFragment);
        if(Companion->bOrbitingMemory && !Check.Orbit){Check.Orbit=true;Check.OrbitStart=Companion->GetActorLocation();}
        if(Check.Orbit && Companion->bOrbitingMemory && FVector::Dist2D(Check.OrbitStart,Companion->GetActorLocation())>60)Check.OrbitMoved=true;
    }
    if(Time>=18 && Check.Stage==1 && P && Companion)
    {
        const float Radius=Companion->MemoryDetectionRadius;Companion->MemoryDetectionRadius=0;
        Check.Follow=!Companion->UpdateMemoryGuidance(P,.25f) && !Companion->GuidedFragment;
        Companion->Tick(.3f);Check.Follow&=Companion->FollowingPlayer==P;Companion->MemoryDetectionRadius=Radius;
        for(TActorIterator<AMemoryFragment> It(W);It;++It)
        {
            Check.Pickup=*It;P->SetActorLocation(It->GetActorLocation()+FVector(0,0,P->GetSimpleCollisionHalfHeight()+3));break;
        }
        Check.Stage=2;
    }
    if(Time>=19 && Check.Stage==2){Check.Picked=Check.Pickup.IsStale() || (Check.Pickup.IsValid() && Check.Pickup->bCollected);Check.Stage=3;}
    if(Time>=21 && Check.Stage==3 && P && Nav && Spawner && Spawner->ShadowClass)
    {
        FCollisionQueryParams Query;Query.AddIgnoredActor(P);
        for(TActorIterator<AMemorySpirit> It(W);It;++It)Query.AddIgnoredActor(*It);
        FNavLocation Near;
        for(int32 Try=0;Try<64;Try++)
        {
            if(!Nav->GetRandomReachablePointInRadius(P->GetActorLocation(),900,Near))continue;
            const FVector Center=Near.Location+FVector(0,0,73);FHitResult Hit;
            if(W->SweepSingleByChannel(Hit,Center,Center+FVector(500,0,0),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(30,68),Query))continue;
            AActor* Barrier=W->SpawnActor<AActor>();UBoxComponent* Box=NewObject<UBoxComponent>(Barrier,TEXT("JumpValidationBarrier"));Barrier->SetRootComponent(Box);
            Box->SetBoxExtent(FVector(35,80,50));Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);Box->SetCollisionResponseToAllChannels(ECR_Block);Box->SetCanEverAffectNavigation(false);
            Box->SetWorldLocation(Near.Location+FVector(140,0,50));Box->RegisterComponent();Check.Barrier=Barrier;
            FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AForgettingShadow* Shadow=W->SpawnActor<AForgettingShadow>(Spawner->ShadowClass,Center,FRotator::ZeroRotator,Params);
            Shadow->SetActorTickEnabled(false);Shadow->GetCharacterMovement()->SetMovementMode(MOVE_Walking);Check.Jumper=Shadow;Check.JumpStart=Center;
            Check.Jump=Shadow->TryObstacleJump(Center+FVector(450,0,0),true);break;
        }
        Check.Stage=4;
    }
    if(Time>=26 && Check.Stage==4)
    {
        if(Check.Jumper.IsValid())
        {
            Check.Landed=Check.Jump && !Check.Jumper->GetCharacterMovement()->IsFalling() && FVector::Dist2D(Check.JumpStart,Check.Jumper->GetActorLocation())>200;
            Check.Jumper->Destroy();
        }
        if(Check.Barrier.IsValid())Check.Barrier->Destroy();Check.Stage=5;
    }
    if(Time>=35)
    {
        int32 Stars=0,GroundErrors=0,Rooms=0,AppearanceErrors=0;TSet<AActor*> Owners;
        for(TActorIterator<AMemoryFragment> It(W);It;++It)
        {
            if(It->IsActorBeingDestroyed())continue;
            Stars++;Owners.Add(It->SourceRoom);
            if(!It->ItemMesh->GetStaticMesh() || !It->ItemMesh->GetMaterial(0))AppearanceErrors++;
            FCollisionQueryParams Query;Query.AddIgnoredActor(*It);FHitResult Ground;
            if(!W->LineTraceSingleByChannel(Ground,It->GetActorLocation()+FVector(0,0,10),It->GetActorLocation()-FVector(0,0,20),ECC_Visibility,Query) || FMath::Abs(It->GetActorLocation().Z-Ground.ImpactPoint.Z-2)>2)GroundErrors++;
        }
        for(TActorIterator<AActor> It(W);It;++It)if(It->Tags.Contains(TEXT("MemoryPlannedRoom")))Rooms++;
        UE_LOG(LogTemp,Display,TEXT("MEMORY_ITEMS_RUNTIME_RESULT rooms=%d generated=%d stars=%d rooms_with_items=%d ground_errors=%d appearance_errors=%d guide=%d orbit=%d orbit_moved=%d follow_restored=%d auto_pickup=%d jump=%d landed=%d"),Rooms,Spawner?Spawner->MemoryFragmentsGenerated:0,Stars,Owners.Num(),GroundErrors,AppearanceErrors,Check.Guide,Check.Orbit,Check.OrbitMoved,Check.Follow,Check.Picked,Check.Jump,Check.Landed);
        UE_LOG(LogTemp,Display,TEXT("ROOM_GENERATION_RUNTIME_RESULT %s"),*UMemoryAISetup::ValidateGeneratedRooms(W));
        int32 Populations=0,Completed=0,Failed=0,Targets=0,PCGShadows=0,WrongAssignments=0;
        for(TActorIterator<AMemoryRoomPCG> It(W);It;++It)
        {
            Populations++;Targets+=It->TargetStars;Completed+=It->GraphCompletions==1;Failed+=It->bSamplingFailed;
            int32 Assigned=0;for(TActorIterator<AForgettingShadow> S(W);S;++S)if(S->AssignedRoom==It->SourceRoom && S->ActorHasTag(TEXT("MemoryPCGGenerated")))Assigned++;
            if(Assigned!=1)WrongAssignments++;
        }
        for(TActorIterator<AForgettingShadow> It(W);It;++It)if(It->ActorHasTag(TEXT("MemoryPCGGenerated")))PCGShadows++;
        const bool PCGPassed=Populations==Rooms && Completed==Rooms && Failed==0 && WrongAssignments==0 && PCGShadows==Rooms && Spawner && Targets==Spawner->MemoryFragmentsGenerated;
        UE_LOG(LogTemp,Display,TEXT("MEMORY_PCG_RUNTIME_RESULT passed=%d populations=%d completed=%d failed=%d targets=%d generated=%d shadows=%d wrong_assignments=%d"),PCGPassed,Populations,Completed,Failed,Targets,Spawner?Spawner->MemoryFragmentsGenerated:0,PCGShadows,WrongAssignments);
        FPlatformMisc::RequestExit(false);
    }
}
