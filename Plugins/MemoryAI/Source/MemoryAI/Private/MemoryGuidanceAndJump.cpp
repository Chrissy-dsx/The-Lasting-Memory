#include "MemoryCharacters.h"
#include "MemoryItems.h"
#include "MemoryNarrative.h"
#include "MemorySpiritMovement.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Animation/AnimationAsset.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Engine/World.h"

float ATuanziCompanion::GetCallCooldownRemaining() const
{return GetWorld()?FMath::Max(0.f,static_cast<float>(CallReadyAt-GetWorld()->TimeSeconds)):0;}

bool ATuanziCompanion::PlayRecallCue()
{
    const double Now=GetWorld()->GetTimeSeconds();
    if(Now<CallReadyAt)return false;
    CallReadyAt=Now+FMath::Max(1.f,CallCooldownSeconds);
    PlayBell(true);
    return true;
}

bool ATuanziCompanion::IsBesidePlayer(const APawn* Pawn) const
{
    if(!IsValid(Pawn) || Pawn->GetWorld()!=GetWorld())return false;
    const UCapsuleComponent* Capsule=GetCapsuleComponent();
    const double Half=Capsule->GetScaledCapsuleHalfHeight();
    const FVector CatFeet=GetActorLocation()-FVector::UpVector*Half;
    const FVector PlayerFeet=Pawn->GetActorLocation()-FVector::UpVector*Pawn->GetSimpleCollisionHalfHeight();
    constexpr double SideDistance=135.;
    const double Step=GetCharacterMovement()->MaxStepHeight+8.;
    if(FVector::DistSquared2D(CatFeet,PlayerFeet)>FMath::Square(SideDistance) ||
        FMath::Abs(CatFeet.Z-PlayerFeet.Z)>Step)return false;

    return MemorySpiritMovement::CanWalkStraight(*this,CatFeet,PlayerFeet);
}

void ATuanziCompanion::BeginPlayerSummon(APawn* Pawn, bool bPlayCue)
{
    if(!IsValid(Pawn) || Pawn->GetWorld()!=GetWorld())return;
    bSearchNearestChapterItem=false;
    ResetRecallGuidance();
    bPlayerSummonHeld=true;
    RecallPauseUntil=0.;
    if(bPlayCue)PlayRecallCue();
    if(IsBesidePlayer(Pawn))
    {
        EndPlayerSummon(Pawn);
        return;
    }
    bReturningToPlayer=GetCharacterMovement()->MovementMode!=MOVE_None && MoveToRecallPoint(Pawn);
    if(!bReturningToPlayer)
        if(auto* AI=Cast<AAIController>(GetController()))AI->StopMovement();
    NextRecallRequestAt=GetWorld()->GetTimeSeconds()+.4;
}

void ATuanziCompanion::EndPlayerSummon(APawn* Pawn)
{
    if(!bPlayerSummonHeld)return;
    bPlayerSummonHeld=false;
    if(IsBesidePlayer(Pawn))
    {
        bReturningToPlayer=false;
        RecallPauseUntil=GetWorld()->GetTimeSeconds()+.9;
        WaitBesideTarget(Pawn);
        UE_LOG(LogTemp,Display,TEXT("TUANZI_V13_RECALL_ARRIVED distance=%.0f"),FVector::Dist2D(GetActorLocation(),Pawn->GetActorLocation()));
    }
}

bool ATuanziCompanion::CallTuanzi()
{
    APawn* Pawn=Player();
    if(!IsValid(Pawn) || !MoveToRecallPoint(Pawn))return false;
    ResetRecallGuidance();
    bReturningToPlayer=true;
    RecallPauseUntil=0.;

    PlayRecallCue();
    UE_LOG(LogTemp,Display,TEXT("TUANZI_V13_CALL route=%s"),*RecallGoal.ToCompactString());
    return true;
}

void ATuanziCompanion::ResetRecallGuidance()
{
    SetWaitingMemoryItem(nullptr);
    GuidedFragment=nullptr;
    ItemSeat.Reset();
    LeadGoal=FVector::ZeroVector;
    bWaitingForPlayer=bOrbitingMemory=bDangerWaiting=false;
}

bool ATuanziCompanion::IsSettlingAfterRecall() const
{
    return GetWorld() && RecallPauseUntil>GetWorld()->GetTimeSeconds();
}

bool ATuanziCompanion::TeleportInFrontOf(APawn* Pawn)
{
    if(!IsValid(Pawn) || Pawn->GetWorld()!=GetWorld())return false;
    const UCapsuleComponent* Capsule=GetCapsuleComponent();
    UCharacterMovementComponent* Movement=GetCharacterMovement();
    const float Half=Capsule->GetScaledCapsuleHalfHeight(),Radius=Capsule->GetScaledCapsuleRadius();
    const auto Shape=FCollisionShape::MakeCapsule(Radius,Half);
    const auto Channel=MemorySpiritMovement::Channel;
    const FCollisionResponseParams Responses=FCollisionResponseParams::DefaultResponseParam;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(TuanziTeleportRecall),false,this);
    Query.AddIgnoredActor(Pawn);

    // The player may be jumping when the three-second hold expires.
    FVector Feet=Pawn->GetActorLocation()-FVector::UpVector*Pawn->GetSimpleCollisionHalfHeight();
    const ACharacter* PlayerCharacter=Cast<ACharacter>(Pawn);
    if(PlayerCharacter && PlayerCharacter->GetCharacterMovement()->IsFalling())
    {
        FHitResult Ground;
        if(GetWorld()->LineTraceSingleByChannel(Ground,Feet+FVector::UpVector*4.,Feet-FVector::UpVector*300.,Channel,Query,Responses)
            && !Ground.bStartPenetrating && Movement->IsWalkable(Ground) && !Cast<APawn>(Ground.GetActor()))
            Feet.Z=Ground.ImpactPoint.Z;
    }
    const FVector Forward=FRotator(0,Pawn->GetControlRotation().Yaw,0).Vector();
    const FVector Eye=Pawn->GetPawnViewLocation();
    const double Step=Movement->MaxStepHeight+4.;
    const double Clearance=2.4;
    const FVector PlayerSide=Feet+FVector::UpVector*(Half+Clearance);
    for(double Angle:{0.,24.,-24.,48.,-48.,72.,-72.,84.,-84.,108.,-108.,132.,-132.,156.,-156.,180.})
    {
        const FVector Facing=Forward.RotateAngleAxis(Angle,FVector::UpVector);
        for(double Range:{105.,82.,68.,128.})
        {
            if(Range<Pawn->GetSimpleCollisionRadius()+Radius+5.)continue;
            const FVector Probe=PlayerSide+Facing*Range;
            FHitResult Floor;
            if(!GetWorld()->SweepSingleByChannel(Floor,Probe+FVector::UpVector*Step,Probe-FVector::UpVector*Step,
                FQuat::Identity,Channel,Shape,Query,Responses) || Floor.bStartPenetrating || !Movement->IsWalkable(Floor) || Cast<APawn>(Floor.GetActor()))continue;
            const FVector Destination=Floor.Location+FVector::UpVector*Clearance;
            if(GetWorld()->OverlapBlockingTestByChannel(Destination,FQuat::Identity,Channel,Shape,Query,Responses) ||
                GetWorld()->SweepTestByChannel(PlayerSide,Destination,FQuat::Identity,Channel,Shape,Query,Responses) ||
                GetWorld()->LineTraceTestByChannel(Eye,Destination,Channel,Query))continue;
            const FRotator TowardPlayer(0,(Feet-Destination).Rotation().Yaw,0);
            if(!TeleportTo(Destination,TowardPlayer,false,true))continue;

            ResetRecallGuidance();
            GuidanceRoom.Reset();
            bReturningToPlayer=false;
            bPlayerSummonHeld=false;
            RecallPauseUntil=GetWorld()->GetTimeSeconds()+.9;
            WaitBesideTarget(Pawn);
            Movement->StopMovementImmediately();
            Movement->ClearAccumulatedForces();
            if(Movement->MovementMode!=MOVE_None)Movement->SetMovementMode(MOVE_Walking);
            LastPaw=Destination;
            LastPawAt=GetWorld()->GetTimeSeconds();
            UE_LOG(LogTemp,Display,TEXT("TUANZI_HELD_RECALL_TELEPORT destination=%s"),*Destination.ToCompactString());
            return true;
        }
    }
    return false;
}

bool ATuanziCompanion::MoveToRecallPoint(APawn* Pawn)
{
    auto* AI=Cast<AAIController>(GetController());
    if(!AI)return false;
    RecallPlayerLocation=Pawn->GetActorLocation();
    const FVector Feet=RecallPlayerLocation-FVector::UpVector*Pawn->GetSimpleCollisionHalfHeight();
    const FRotator Direction(0,Pawn->GetControlRotation().Yaw,0);
    const FVector Ahead=Direction.Vector(), Right=FVector::CrossProduct(FVector::UpVector,Ahead);
    const FVector Offsets[]={Ahead*85.+Right*45.,Ahead*85.-Right*45.,Right*95.,-Right*95.,-Ahead*95.};
    for(const FVector& Offset:Offsets)
    {
        FVector Ground;
        if(!MemorySpiritMovement::FindFloor(*this,Feet+Offset,Ground,65.) ||
            !MemorySpiritMovement::CanWalkStraight(*this,Feet,Ground) ||
            !RequestSpiritMove(Ground,15.f))continue;
        AI->ClearFocus(EAIFocusPriority::Gameplay);
        GetCharacterMovement()->MaxWalkSpeed=CatchUpSpeed;
        RecallGoal=Ground;
        return true;
    }
    return false;
}

bool ATuanziCompanion::UpdateRecall(APawn* Pawn)
{
    const double Now=GetWorld()->GetTimeSeconds();
    if(RecallPauseUntil>Now)return true;
    RecallPauseUntil=0.;
    if(!bReturningToPlayer && !bPlayerSummonHeld)return false;
    if(IsBesidePlayer(Pawn))
    {
        bReturningToPlayer=false;
        bPlayerSummonHeld=false;
        RecallPauseUntil=Now+.9;
        WaitBesideTarget(Pawn);
        UE_LOG(LogTemp,Display,TEXT("TUANZI_V13_RECALL_ARRIVED distance=%.0f"),FVector::Dist2D(GetActorLocation(),Pawn->GetActorLocation()));
        return true;
    }

    const auto* AI=Cast<AAIController>(GetController());
    const bool HasActiveRoute=AI && AI->GetMoveStatus()!=EPathFollowingStatus::Idle;
    const bool PlayerMoved=FVector::DistSquared2D(Pawn->GetActorLocation(),RecallPlayerLocation)>FMath::Square(110.);
    if(Now>=NextRecallRequestAt && (PlayerMoved || (bPlayerSummonHeld && !HasActiveRoute)))
    {
        NextRecallRequestAt=Now+.4;
        bReturningToPlayer=MoveToRecallPoint(Pawn);
    }
    else if(!HasActiveRoute)
    {
        bReturningToPlayer=false;
    }
    return bReturningToPlayer || bPlayerSummonHeld;
}

void ATuanziCompanion::WaitBesideTarget(AActor* Target)
{
    if(auto* AI=Cast<AAIController>(GetController()))
    {
        AI->StopMovement();
        AI->SetFocus(Target);
    }
    static const TSoftObjectPtr<UAnimationAsset> SitAsset(FSoftObjectPath(TEXT("/Game/WJYcomponent/MemoryAI/DANGO/Content/AnimX/_Common/CatMannequin/Anim/Rest/A_Cat_Rest_Sit_Idle.A_Cat_Rest_Sit_Idle")));
    if(auto* Sit=SitAsset.LoadSynchronous();Sit && ActiveAnimation.Get()!=Sit)
    {
        SpiritVisual->PlayAnimation(Sit,true);
        ActiveAnimation=Sit;
    }
}

AMemoryFragment* ATuanziCompanion::GetWaitingMemoryItem() const
{
    AMemoryFragment* Item=WaitingMemoryItem.Get();
    return IsValid(Item) && !Item->bCollected && !Item->IsActorBeingDestroyed()?Item:nullptr;
}

bool ATuanziCompanion::IsItemMeowActive() const
{
    return ItemMeow && ItemMeow->IsPlaying();
}

float ATuanziCompanion::GetItemMeowDuration() const
{
    return ItemMeow && ItemMeow->Sound?ItemMeow->Sound->Duration:0.f;
}

void ATuanziCompanion::SetItemMeowEffectsVolume(float Volume)
{
    if(ItemMeow)ItemMeow->SetVolumeMultiplier(1.20f*FMath::Clamp(Volume,0.f,1.f));
}

void ATuanziCompanion::SetWaitingMemoryItem(AMemoryFragment* Item)
{
    if(Item && WaitingMemoryItem.Get()==Item)return;
    if(AMemoryFragment* Old=WaitingMemoryItem.Get())
        Old->OnDestroyed.RemoveDynamic(this,&ATuanziCompanion::WaitingItemDestroyed);
    WaitingMemoryItem=Item;
    if(ItemMeow && ItemMeow->IsPlaying())ItemMeow->Stop();
    if(Item)
    {
        Item->OnDestroyed.AddUniqueDynamic(this,&ATuanziCompanion::WaitingItemDestroyed);
        if(ItemMeow && ItemMeow->Sound)ItemMeow->Play();
        UE_LOG(LogTemp,Display,TEXT("TUANZI_FOUND_ITEM_WAIT item=%s meow=%s"),*GetNameSafe(Item),*GetNameSafe(ItemMeow?ItemMeow->Sound.Get():nullptr));
    }
}

void ATuanziCompanion::WaitingItemDestroyed(AActor*)
{
    bSearchNearestChapterItem=false;
    ResetRecallGuidance();
}

bool ATuanziCompanion::UpdateCatchUp(APawn* Pawn)
{
    const FVector Feet=GetActorLocation()-FVector::UpVector*GetSimpleCollisionHalfHeight();
    const FVector PlayerFeet=Pawn->GetActorLocation()-FVector::UpVector*Pawn->GetSimpleCollisionHalfHeight();
    if(!bCatchingUp && FVector::DistSquared(Feet,PlayerFeet)<=FMath::Square(800.))return false;
    FVector Approach=PlayerFeet;
    const bool HasGround=MemorySpiritMovement::FindPlayerApproachFloor(*this,*Pawn,Approach);
    const double DistanceSquared=FVector::DistSquared(Feet,Approach);
    if(!bCatchingUp && DistanceSquared<=FMath::Square(800.))return false;

    auto* AI=Cast<AAIController>(GetController());
    if(!bCatchingUp)
    {
        bCatchingUp=true;
        ResetRecallGuidance();
        RecallPauseUntil=0.;
        if(AI){AI->StopMovement();AI->ClearFocus(EAIFocusPriority::Gameplay);}
        LastCatchUpGoal=FVector::ZeroVector;
        UE_LOG(LogTemp,Display,TEXT("TUANZI_CATCH_UP_BEGIN separation=%.0f"),FMath::Sqrt(DistanceSquared));
    }
    if(HasGround && DistanceSquared<=FMath::Square(300.) && MemorySpiritMovement::CanWalkStraight(*this,Feet,Approach))
    {
        bCatchingUp=false;
        if(AI)AI->StopMovement();
        GetCharacterMovement()->MaxWalkSpeed=FollowSpeed;
        if(bReturningToPlayer || bPlayerSummonHeld)bReturningToPlayer=MoveToRecallPoint(Pawn);
        UE_LOG(LogTemp,Display,TEXT("TUANZI_CATCH_UP_END separation=%.0f"),FMath::Sqrt(DistanceSquared));
        return false;
    }
    GetCharacterMovement()->MaxWalkSpeed=FMath::Max(950.f,CatchUpSpeed);
    if(AI && (AI->GetMoveStatus()==EPathFollowingStatus::Idle ||
        FVector::DistSquared(LastCatchUpGoal,Approach)>FMath::Square(60.)))
    {
        if(RequestSpiritMove(Approach,70.f))LastCatchUpGoal=Approach;
    }
    return true;
}

namespace
{
FVector ChooseItemSeat(const ATuanziCompanion& Cat,const APawn& Player,const AMemoryFragment& Item,const FVector& ItemFloor)
{
    UWorld* World=Cat.GetWorld();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MemoryItemSeat), false, &Cat);
    Query.AddIgnoredActor(&Item);
    Query.AddIgnoredActor(&Player);
    const FVector TowardsPlayer=(Player.GetActorLocation()-ItemFloor).GetSafeNormal2D(UE_SMALL_NUMBER,FVector::ForwardVector);
    const FVector Eye=Player.GetPawnViewLocation();
    // Reserve space for the seated mesh, including a little tolerance for the approach.
    const float Radius=FMath::Max(33.f,Cat.GetSimpleCollisionRadius()+12.f);
    const float HalfHeight=FMath::Max(42.f,Radius+5.f);
    const auto Space=FCollisionShape::MakeCapsule(Radius,HalfHeight);
    TOptional<FVector> ClearSeat;
    for(const double Ring:{70.,100.,135.,180.})
    {
        for(const double Angle:{0.,45.,-45.,90.,-90.,135.,-135.,180.})
        {
            const FVector XY=ItemFloor+Ring*TowardsPlayer.RotateAngleAxis(Angle,FVector::UpVector);
            FVector Floor;
            if(!MemorySpiritMovement::FindFloor(Cat,XY,Floor,65.) ||
               !MemorySpiritMovement::CanWalkStraight(Cat,ItemFloor,Floor))continue;
            const FVector Center=Floor+FVector(0,0,HalfHeight+5.);
            if(World->OverlapBlockingTestByChannel(Center,FQuat::Identity,ECC_Pawn,Space,Query))continue;
            if(!ClearSeat.IsSet())ClearSeat=Floor;
            if(!World->LineTraceTestByChannel(Eye,Center,ECC_Visibility,Query))return Floor;
        }
    }
    return ClearSeat.Get(ItemFloor);
}
}

bool ATuanziCompanion::GuideToChapterItem(APawn* Pawn)
{
    const FVector CatFeet=GetActorLocation()-FVector::UpVector*GetSimpleCollisionHalfHeight();
    const FVector PlayerFeet=Pawn->GetActorLocation()-FVector::UpVector*Pawn->GetSimpleCollisionHalfHeight();
    const double Range=FMath::Min(650.f,MemoryDetectionRadius);
    const double Now=GetWorld()->GetTimeSeconds();
    auto Eligible=[&](const AMemoryFragment* Item)
    {
        return IsValid(Item) && !Item->IsActorBeingDestroyed() && !Item->bCollected && Item->IsNarrativeItem() &&
            (bSearchNearestChapterItem || FVector::DistSquared(Item->GetActorLocation(),PlayerFeet)<=FMath::Square(Range)) &&
            (Item!=FailedItem.Get() || Now>=RetryFailedItemAt);
    };
    if(!Eligible(GuidedFragment))
    {
        ResetRecallGuidance();
        bool BestLocal=false;
        double BestDistance=DBL_MAX;
        for(TActorIterator<AMemoryFragment> It(GetWorld());It;++It)
        {
            AMemoryFragment* Candidate=*It;
            if(!Eligible(Candidate))continue;
            bool Local=false;
            if(!bSearchNearestChapterItem && IsValid(Candidate->SourceRoom))
            {
                TInlineComponentArray<UBoxComponent*> Boxes(Candidate->SourceRoom.Get());
                for(const UBoxComponent* Box:Boxes)
                {
                    if(!Box->GetName().StartsWith(TEXT("overlapbox")))continue;
                    const FVector Offset=Box->GetComponentTransform().InverseTransformPosition(PlayerFeet).GetAbs();
                    const FVector Extent=Box->GetUnscaledBoxExtent();
                    if(Offset.X<Extent.X && Offset.Y<Extent.Y && Offset.Z<Extent.Z+240.){Local=true;break;}
                }
            }
            const double Distance=FVector::DistSquared(CatFeet,Candidate->GetActorLocation());
            if((Local && !BestLocal) || (Local==BestLocal && Distance<BestDistance))
            {
                BestLocal=Local;BestDistance=Distance;GuidedFragment=Candidate;
            }
        }
        if(!GuidedFragment)return false;
        ++GuidanceSelections;
    }
    if(!ItemSeat.IsSet())
    {
        FVector ItemFloor;
        if(!MemorySpiritMovement::FindFloor(*this,GuidedFragment->GetActorLocation(),ItemFloor,260.))
        {
            FailedItem=GuidedFragment;RetryFailedItemAt=Now+1.;
            ResetRecallGuidance();
            return false;
        }
        ItemSeat=ChooseItemSeat(*this,*Pawn,*GuidedFragment,ItemFloor);
    }
    const FVector Seat=ItemSeat.GetValue();
    if(FVector::DistSquared2D(CatFeet,Seat)<=FMath::Square(26.) && FMath::Abs(CatFeet.Z-Seat.Z)<55. &&
        MemorySpiritMovement::CanWalkStraight(*this,CatFeet,Seat))
    {
        if(!GetWaitingMemoryItem())
        {
            GetCharacterMovement()->StopMovementImmediately();
            WaitBesideTarget(GuidedFragment);
            SetWaitingMemoryItem(GuidedFragment);
        }
        bOrbitingMemory=bWaitingForPlayer=true;
        return true;
    }
    SetWaitingMemoryItem(nullptr);
    bWaitingForPlayer=bOrbitingMemory=bDangerWaiting=false;
    auto* AI=Cast<AAIController>(GetController());
    if(!AI)return false;
    AI->ClearFocus(EAIFocusPriority::Gameplay);
    GetCharacterMovement()->MaxWalkSpeed=FollowSpeed;
    if(AI->GetMoveStatus()!=EPathFollowingStatus::Idle && LeadGoal.Equals(Seat,8.))return true;
    if(RequestSpiritMove(Seat,14.f)){LeadGoal=Seat;return true;}
    FailedItem=GuidedFragment;RetryFailedItemAt=Now+1.;
    ResetRecallGuidance();
    return false;
}


bool ATuanziCompanion::UpdateMemoryGuidance(APawn* P,float Step)
{
    if(!IsValid(P))return false;
    if(UMemoryNarrativeSubsystem::UsesNarrative(GetWorld()))return GuideToChapterItem(P);
    auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());auto* AI=Cast<AAIController>(GetController());if(!Nav || !AI)return false;
    const FVector PlayerAt=P->GetActorLocation(),CatAt=GetActorLocation();
    auto ContainsPoint=[](AActor* Room,const FVector& Point)
    {
        if(!IsValid(Room))return false;
        TArray<UBoxComponent*> Bounds;
        Room->GetComponents(Bounds);
        for(auto* Box:Bounds)if(Box->GetName().StartsWith(TEXT("overlapbox")))
        {
            const FVector Local=Box->GetComponentTransform().InverseTransformPosition(Point);
            const FVector Extent=Box->GetUnscaledBoxExtent();
            if(FMath::Abs(Local.X)<Extent.X && FMath::Abs(Local.Y)<Extent.Y &&
                FMath::Abs(Local.Z)<Extent.Z+240.)return true;
        }
        return false;
    };
    if(!ContainsPoint(GuidanceRoom.Get(),PlayerAt))
    {
        AActor* Current=nullptr;
        for(TActorIterator<AActor> It(GetWorld());It;++It)
            if(It->ActorHasTag(TEXT("MemoryPlannedRoom")) && ContainsPoint(*It,PlayerAt)){Current=*It;break;}
        if(Current!=GuidanceRoom.Get())
        {
            GuidanceRoom=Current;GuidedFragment=nullptr;LeadGoal=FVector::ZeroVector;
            bWaitingForPlayer=bOrbitingMemory=bDangerWaiting=false;
            UE_LOG(LogTemp,Display,TEXT("SYX_TUANZI_ROOM_SCAN room=%s"),*GetNameSafe(Current));
        }
    }
    auto Eligible=[&](AMemoryFragment* Item)
    {
        if(!IsValid(Item) || Item->IsActorBeingDestroyed() || Item->bCollected ||
            FVector::DistSquared2D(PlayerAt,Item->GetActorLocation())>FMath::Square(MemoryDetectionRadius))return false;
        return true;
    };
    if(!Eligible(GuidedFragment))
    {
        GuidedFragment=nullptr;bWaitingForPlayer=bOrbitingMemory=false;float Best=MAX_flt;
        bool bLocalTarget=false;
        FNavLocation PlayerGround;
        const FVector PathStart=Nav->ProjectPointToNavigation(PlayerAt,PlayerGround,FVector(85,85,200))?PlayerGround.Location:PlayerAt;
        for(TActorIterator<AMemoryFragment> It(GetWorld());It;++It)
        {
            AMemoryFragment* Item=*It;if(!Eligible(Item))continue;
            const bool bLocal=ContainsPoint(GuidanceRoom.Get(),Item->GetActorLocation());
            if(bLocalTarget && !bLocal)continue;
            FNavLocation Ground;if(!Nav->ProjectPointToNavigation(Item->GetActorLocation(),Ground,FVector(200,200,300)))continue;
            float Length=FVector::Dist(PathStart,Ground.Location);
            if(Length>75.f)
            {
                auto* Path=Nav->FindPathToLocationSynchronously(GetWorld(),PathStart,Ground.Location,this);
                if(!Path || !Path->IsValid() || Path->IsPartial())continue;
                Length=0.f;
                for(int32 I=1;I<Path->PathPoints.Num();++I)Length+=FVector::Dist(Path->PathPoints[I-1],Path->PathPoints[I]);
            }
            if((bLocal && !bLocalTarget) || Length<Best){Best=Length;GuidedFragment=Item;bLocalTarget=bLocal;}
        }
        if(GuidedFragment){++GuidanceSelections;LeadGoal=FVector::ZeroVector;UE_LOG(LogTemp,Display,TEXT("TUANZI_V13_TARGET %s room=%s"),*GuidedFragment->GetName(),*GetNameSafe(GuidedFragment->SourceRoom));}
    }
    if(!GuidedFragment){bDangerWaiting=false;return false;}
    // Wait before entering an active patrol lane. No collision or forced camera turn.
    bDangerWaiting=false;
    for(TActorIterator<AForgettingShadow> It(GetWorld());It;++It)
    {
        if(!It->bPatrolReady)continue;
        const float Distance=FVector::Dist2D(CatAt,It->GetActorLocation());
        const FVector ToShadow=(It->GetActorLocation()-CatAt).GetSafeNormal2D();
        if(Distance<520 && FVector::DotProduct((GuidedFragment->GetActorLocation()-CatAt).GetSafeNormal2D(),ToShadow)>.25f)
        {bDangerWaiting=true;AI->StopMovement();AI->SetFocus(*It);break;}
    }
    if(bDangerWaiting)
    {
        auto* Crouch=LoadObject<UAnimationAsset>(nullptr,TEXT("/Game/WJYcomponent/MemoryAI/DANGO/Content/AnimX/_Common/CatMannequin/Anim/Crouch/A_Cat_Move_Crouch_idle.A_Cat_Move_Crouch_idle"));
        if(Crouch && ActiveAnimation.Get()!=Crouch){SpiritVisual->PlayAnimation(Crouch,true);ActiveAnimation=Crouch;}
        return true;
    }
    FNavLocation ItemGround;if(!Nav->ProjectPointToNavigation(GuidedFragment->GetActorLocation(),ItemGround,FVector(180,180,350)))return false;
    if(FVector::Dist2D(CatAt,ItemGround.Location)<140)
    {
        const double Now=GetWorld()->GetTimeSeconds();
        if(!bOrbitingMemory){PlayBell(true);bOrbitingMemory=true;OrbitUntil=Now+2.8;}
        if(Now<OrbitUntil)
        {
            FVector Radial=(CatAt-ItemGround.Location).GetSafeNormal2D();
            if(Radial.IsNearlyZero())Radial=GetActorForwardVector().GetSafeNormal2D();
            const FVector Arc=ItemGround.Location+Radial.RotateAngleAxis(52,FVector::UpVector)*MemoryOrbitRadius;
            FNavLocation Around;
            if(Nav->ProjectPointToNavigation(Arc,Around,FVector(31,31,75)) &&
                FVector::DistSquared2D(Around.Location,ItemGround.Location)<FMath::Square(140.))
            {
                GetCharacterMovement()->MaxWalkSpeed=160;
                AI->ClearFocus(EAIFocusPriority::Gameplay);MoveToward(Around.Location,22);return true;
            }
        }
        bWaitingForPlayer=true;WaitBesideTarget(GuidedFragment);
        return true;
    }
    bOrbitingMemory=false;
    if(FVector::Dist2D(CatAt,PlayerAt)>1000)
    {
        FNavLocation Front;
        if(Nav->ProjectPointToNavigation(PlayerAt+P->GetActorForwardVector()*320,Front,FVector(150,150,220)))
        {LeadGoal=Front.Location;bWaitingForPlayer=false;GetCharacterMovement()->MaxWalkSpeed=CatchUpSpeed;AI->ClearFocus(EAIFocusPriority::Gameplay);MoveToward(LeadGoal,60);return true;}
    }
    if(bWaitingForPlayer && FVector::Dist2D(CatAt,PlayerAt)>200)
    {AI->StopMovement();AI->SetFocus(P);return true;}
    if(LeadGoal.IsNearlyZero() || FVector::Dist2D(CatAt,LeadGoal)<70 || FVector::Dist2D(LeadGoal,PlayerAt)<180)
    {
        auto* Path=Nav->FindPathToLocationSynchronously(GetWorld(),PlayerAt,ItemGround.Location,this);
        if(!Path || !Path->IsValid() || Path->IsPartial())return false;
        float Along=0;LeadGoal=ItemGround.Location;
        for(int32 I=1;I<Path->PathPoints.Num();++I)
        {
            const FVector A=Path->PathPoints[I-1],B=Path->PathPoints[I];const float Distance=FVector::Dist(A,B);
            if(Along+Distance>=400*LeadDistanceScale){LeadGoal=A+(B-A).GetSafeNormal()*(400*LeadDistanceScale-Along);break;}
            Along+=Distance;
            // Doorways/corners 3–5 m in front are stable places to wait and turn.
            if(Along>=300*LeadDistanceScale && Along<=500*LeadDistanceScale){LeadGoal=B;break;}
        }
        bWaitingForPlayer=false;
    }
    GetCharacterMovement()->MaxWalkSpeed=FVector::Dist2D(CatAt,PlayerAt)>600?CatchUpSpeed:FollowSpeed;
    if(FVector::Dist2D(CatAt,LeadGoal)<80)
    {bWaitingForPlayer=true;AI->StopMovement();AI->SetFocus(P);PlayBell();}
    else {AI->ClearFocus(EAIFocusPriority::Gameplay);MoveToward(LeadGoal,55);}
    return true;
}
void ATuanziCompanion::UpdateFootprints(float)
{
    const double Now=GetWorld()->TimeSeconds;
    for(int32 I=PawMarks.Num()-1;I>=0;--I)
    {
        auto* PawMesh=PawMarks[I].Mesh.Get();const double Age=Now-PawMarks[I].Created;
        if(!PawMesh || Age>=5){if(PawMesh)PawMesh->DestroyComponent();PawMarks.RemoveAtSwap(I);continue;}
        if(auto* Material=Cast<UMaterialInstanceDynamic>(PawMesh->GetMaterial(0)))Material->SetScalarParameterValue(TEXT("Opacity"),.7f*static_cast<float>(1-Age/5));
    }
    if(GetVelocity().Size2D()<35 || Now-LastPawAt<.30 || FVector::Dist2D(LastPaw,GetActorLocation())<24)return;
    LastPawAt=Now;LastPaw=GetActorLocation();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(TuanziPawFloor),false,this);FHitResult Ground;
    if(!GetWorld()->LineTraceSingleByChannel(Ground,LastPaw,LastPaw-FVector(0,0,130),ECC_Visibility,Query) || Ground.ImpactNormal.Z<.7f)return;
    auto* Sphere=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/WJYcomponent/AI/M_V13_AISignal.M_V13_AISignal"));if(!Sphere || !Base)return;
    // A pad plus three small toe marks form a readable paw; all fade for 5 s.
    const FVector Side=GetActorRightVector()*(static_cast<int32>(Now*3)%2?9.f:-9.f);
    for(int32 Toe=0;Toe<4;++Toe)
    {
        auto* Mark=NewObject<UStaticMeshComponent>(this);AddInstanceComponent(Mark);Mark->SetStaticMesh(Sphere);
        Mark->SetMobility(EComponentMobility::Movable);Mark->SetCollisionEnabled(ECollisionEnabled::NoCollision);Mark->SetCanEverAffectNavigation(false);Mark->SetCastShadow(false);
        auto* Material=UMaterialInstanceDynamic::Create(Base,this);Material->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.35f,.72f,1));Material->SetScalarParameterValue(TEXT("Opacity"),.7f);Mark->SetMaterial(0,Material);
        Mark->RegisterComponent();
        const FVector PadOffset=Toe==0?FVector::ZeroVector:GetActorForwardVector()*5+GetActorRightVector()*(Toe-2)*3.8f;
        Mark->SetWorldLocation(Ground.ImpactPoint+Side+PadOffset+FVector(0,0,.7));Mark->SetWorldScale3D(Toe==0?FVector(.065f,.05f,.005f):FVector(.025f,.024f,.004f));
        FPawMark Record;Record.Mesh=Mark;Record.Created=Now;PawMarks.Add(Record);
    }
}
bool AForgettingShadow::TryObstacleJump(FVector,bool)
{
    // V1.3 uses predictable grounded routes. Navigation failure never launches
    // the ghost over furniture or through the player's hiding cover.
    return false;
}

void ATuanziCompanion::SearchForNearestChapterItem()
{
    bSearchNearestChapterItem=true;
    bCatchingUp=false;
    ResetRecallGuidance();
}

void ATuanziCompanion::ForceGuideNext()
{
    ResetRecallGuidance();
}
void ATuanziCompanion::TickTutorialGuide(float Step,bool,bool bCue)
{
    UpdateFootprints(Step);if(bCue)PlayBell(true);
}
