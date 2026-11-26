#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/AnimationAsset.h"
#include "Components/SkeletalMeshComponent.h"

void FMemoryNarrativeSession::ValidateCatDiscovery()
{
    ATuanziCompanion* Cat=Spawner->SpawnedCompanion.Get();
    APawn* Pawn=Player->GetPawn();
    const double Now=World.GetTimeSeconds();
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("MEMORY_CAT_DISCOVERY_FAIL step=%d %s room=%s cat=%s player=%s item=%s speed=%.0f"),
            TuanziTestStep,Why,*GetNameSafe(DiscoveryItem.IsValid()?DiscoveryItem->SourceRoom.Get():nullptr),
            *GetNameSafe(Cat),*GetNameSafe(Pawn),*GetNameSafe(DiscoveryItem.Get()),DiscoveryPeakSpeed);
        if(IsValid(Cat) && IsValid(Pawn))UE_LOG(LogTemp,Error,TEXT("MEMORY_CAT_POS cat=%s player=%s waiting=%d catchup=%d"),
            *Cat->GetActorLocation().ToCompactString(),*Pawn->GetActorLocation().ToCompactString(),
            Cat->GetWaitingMemoryItem()!=nullptr,Cat->IsCatchingUpToPlayer());
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    auto Next=[&](int32 Step){TuanziTestStep=Step;DiscoveryPhaseAt=Now;};
    auto PlacePlayer=[&](FVector Floor,FVector Look)
    {
        const double Half=Pawn->GetSimpleCollisionHalfHeight();
        const FVector Center=Floor+FVector(0,0,Half+2.);
        MovePawn(Center,(Look-(Center+FVector(0,0,Pawn->BaseEyeHeight))).Rotation());
        LastSafe=Center;
        Player->PlayerCameraManager->UpdateCamera(0);
    };
    if(!IsValid(Cat) || !IsValid(Pawn) || !ChapterPCG.IsValid()){Fail(TEXT("actors missing"));return;}
    if(TuanziTestStep && Now-DiscoveryPhaseAt>20.)
    {
        const FVector Feet=Cat->GetActorLocation()-FVector::UpVector*Cat->GetSimpleCollisionHalfHeight();
        const FVector PlayerFeet=Pawn->GetActorLocation()-FVector::UpVector*Pawn->GetSimpleCollisionHalfHeight();
        FVector Goal=PlayerFeet;
        const bool Found=MemorySpiritMovement::FindPlayerApproachFloor(*Cat,*Pawn,Goal);
        auto* AI=Cast<AAIController>(Cat->GetController());
        UE_LOG(LogTemp,Error,TEXT("MEMORY_CAT_TIMEOUT_GEOMETRY cat=%s player=%s ground=%s found=%d direct=%d speed=%.0f moveStatus=%d"),
            *Feet.ToCompactString(),*PlayerFeet.ToCompactString(),*Goal.ToCompactString(),Found,
            Found && MemorySpiritMovement::CanWalkStraight(*Cat,Feet,Goal),Cat->GetVelocity().Size2D(),AI?int32(AI->GetMoveStatus()):-1);
        Fail(TEXT("timed out awaiting next behaviour"));return;
    }

    if(TuanziTestStep==0)
    {
        for(const auto& Shadow:Spawner->SpawnedRoomShadows)if(IsValid(Shadow))Shadow->bStoryMode=true;
        // Use an actual chapter item and player-reachable points in its own room.
        for(AMemoryFragment* Item:Spawner->SpawnedFragments)
        {
            if(!IsValid(Item) || !IsValid(Item->SourceRoom) || Item->NarrativeItem.bHidden || Item->NarrativeItem.bIsKeyMemory)continue;
            const FVector Target=Item->GetActorLocation();
            const auto& Floors=ChapterPCG->GetPlayerWalkFloors(Item->SourceRoom);
            const FVector *Near=nullptr,*Far=nullptr,*CatStart=nullptr;
            for(const FVector& Floor:Floors)
            {
                if(FMath::Abs(Floor.Z-Target.Z)>35.)continue;
                const double D=FVector::Dist2D(Target,Floor);
                if(!Near && D>230. && D<340.)Near=&Floor;
                if(!Far && D>1050. && D<1210.)Far=&Floor;
                if(!CatStart && D>165. && D<240.)CatStart=&Floor;
            }
            if(!Near || !Far || !CatStart)continue;
            DiscoveryItem=Item;DiscoveryNear=*Near;DiscoveryFar=*Far;
            PlacePlayer(*Near,Item->ItemMesh->Bounds.Origin);
            if(auto* AI=Cast<AAIController>(Cat->GetController()))AI->StopMovement();
            Cat->GetCharacterMovement()->StopMovementImmediately();
            Cat->SetActorLocation(*CatStart+FVector(0,0,Cat->GetSimpleCollisionHalfHeight()+2.),false,nullptr,ETeleportType::TeleportPhysics);
            Cat->ForceGuideNext();Next(1);
            return;
        }
        Fail(TEXT("no suitable chapter item and 10m walkable test span"));return;
    }
    if(TuanziTestStep==1 || TuanziTestStep==4)
    {
        AMemoryFragment* Item=Cat->GetWaitingMemoryItem();
        if(!Item || !View.bCatWaitingAtItem)return;
        if(Item!=DiscoveryItem.Get()){Fail(TEXT("cat did not choose the local item"));return;}
        if(Cat->IsCatchingUpToPlayer() || Cat->GetVelocity().Size2D()>20.)return;
        auto* SitNode=Cat->SpiritVisual->GetSingleNodeInstance();
        const auto* Pose=SitNode?SitNode->GetCurrentAsset():nullptr;
        if(!Pose || Pose->GetFName()!=TEXT("A_Cat_Rest_Sit_Idle"))
        {Fail(TEXT("cat is waiting without its seated animation"));return;}
        if(Cat->GetItemMeowDuration()<=0.){Fail(TEXT("meow audio resource missing"));return;}
        if(FParse::Param(FCommandLine::Get(),TEXT("MemoryTestAudio")) && !Cat->IsItemMeowActive())return;
        if(TuanziTestStep==4)
        {
            for(const FVector& Floor:ChapterPCG->GetPlayerWalkFloors(Item->SourceRoom))
            {
                const double Range=FVector::Dist2D(Floor,Item->GetActorLocation());
                if(Range<50. || Range>150. || FMath::Abs(Floor.Z-Item->GetActorLocation().Z)>60.)continue;
                PlacePlayer(Floor,Item->ItemMesh->Bounds.Origin);
                FindInteraction();
                if(FocusedItem.Get()==Item && !FocusedPlayground){Interact();break;}
            }
            if(!Item->bCollected && !Item->IsActorBeingDestroyed()){Fail(TEXT("normal E interaction did not pick up item beside cat"));return;}
            Next(5);return;
        }
        TuanziRecallStart=Cat->GetActorLocation();Next(2);return;
    }
    if(TuanziTestStep==2)
    {
        if(Cat->GetWaitingMemoryItem()!=DiscoveryItem.Get() || !View.bCatWaitingAtItem ||
            FVector::Dist2D(TuanziRecallStart,Cat->GetActorLocation())>20.)
        {Fail(TEXT("cat left the item or hid its notification"));return;}
        if(FParse::Param(FCommandLine::Get(),TEXT("MemoryTestAudio")) && !Cat->IsItemMeowActive())
        {Fail(TEXT("loop stopped while the cat was seated"));return;}
        if(Capture(TEXT("TuanziFoundMemory"),0.15))return;
        const double Duration=FMath::Max(3.,double(Cat->GetItemMeowDuration())+.5);
        if(Now-DiscoveryPhaseAt<Duration)return;
        UE_LOG(LogTemp,Display,TEXT("MEMORY_CAT_ITEM_WAIT item=%s stationary=1 hud=1 loopSeconds=%.2f waited=%.2f audioActive=%d"),
            *GetNameSafe(DiscoveryItem.Get()),Cat->GetItemMeowDuration(),Now-DiscoveryPhaseAt,Cat->IsItemMeowActive());
        PlacePlayer(DiscoveryFar,Cat->GetActorLocation());
        Next(3);return;
    }
    if(TuanziTestStep==3)
    {
        DiscoveryPeakSpeed=FMath::Max(DiscoveryPeakSpeed,Cat->GetVelocity().Size2D());
        const double Distance=FVector::Dist(Cat->GetActorLocation(),Pawn->GetActorLocation());
        if(Now-DiscoveryPhaseAt<.45)return;
        if(View.bCatWaitingAtItem || Cat->GetWaitingMemoryItem() || Cat->IsItemMeowActive())
        {Fail(TEXT("item waiting did not yield to distant player"));return;}
        if(Distance>345. || Cat->IsCatchingUpToPlayer())return;
        if(DiscoveryPeakSpeed<=BaseRunSpeed){Fail(TEXT("cat did not sprint to catch the player"));return;}
        UE_LOG(LogTemp,Display,TEXT("MEMORY_CAT_PRIORITY_FOLLOW distance=%.1f speed=%.1f old_item_still_present=%d"),
            Distance,DiscoveryPeakSpeed,DiscoveryItem.IsValid());
        if(!DiscoveryItem.IsValid()){Fail(TEXT("item changed although player only walked away"));return;}
        PlacePlayer(DiscoveryNear,DiscoveryItem->ItemMesh->Bounds.Origin);
        Next(4);return;
    }
    if(Now-DiscoveryPhaseAt<.6)return;
    if(Cat->GetWaitingMemoryItem() || View.bCatWaitingAtItem || Cat->IsItemMeowActive())
    {Fail(TEXT("collected target still emitting guidance"));return;}
    UE_LOG(LogTemp,Display,TEXT("MEMORY_CAT_DISCOVERY_PASS seat=1 hud=1 loop=1 catchup=1 pickup_stops=1"));
    FPlatformMisc::RequestExit(false);
}
