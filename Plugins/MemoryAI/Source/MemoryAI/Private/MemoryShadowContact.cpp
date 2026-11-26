#include "MemoryCharacters.h"
#include "MemoryChapterPCG.h"
#include "MemoryNarrative.h"
#include "MemoryPlayer.h"
#include "MemorySpiritMovement.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace
{
constexpr double ClearViewBeforeSmoke=.15;
constexpr double DissolveSeconds=.70;
constexpr double NonNarrativeHiddenSeconds=3.;
const FName DissolveParameter(TEXT("dissolve"));
}

bool AForgettingShadow::TryTouchPlayer(APawn* Candidate)
{
    if(ContactPhase!=EMemoryShadowContactPhase::Active || !bPatrolReady || bStoryMode ||
        State!=EMemoryShadowState::Chase || !IsValid(Candidate) || !Candidate->IsPlayerControlled())return false;
    if(FVector::DistSquared2D(Candidate->GetActorLocation(),BirthLocation)<FMath::Square(BirthSafeRadius))return false;
    const double Now=GetWorld()->TimeSeconds;
    if(Now<ContactUntil)return false;
    auto* PC=Cast<APlayerController>(Candidate->GetController());if(!PC)return false;
    auto* Inventory=UMemoryPlayerInventory::FindOrCreate(PC);if(!Inventory || Now<Inventory->InvulnerableUntil)return false;
    if(const auto* Narrative=GetWorld()->GetSubsystem<UMemoryNarrativeSubsystem>();Narrative && !Narrative->AllowsShadowContact())return false;
    float Radius=0,Half=0;Candidate->GetSimpleCollisionCylinder(Radius,Half);const auto* Capsule=GetCapsuleComponent();
    const FVector Delta=Candidate->GetActorLocation()-GetActorLocation();
    const float Segment=FMath::Max(0.f,Half-Radius)+Capsule->GetScaledCapsuleHalfHeight()-Capsule->GetScaledCapsuleRadius();
    const float VerticalGap=FMath::Max(0.f,FMath::Abs(Delta.Z)-Segment);
    if(Delta.SizeSquared2D()+FMath::Square(VerticalGap)>FMath::Square(Radius+Capsule->GetScaledCapsuleRadius()+3))return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(V13ShadowContact),false,this);Query.AddIgnoredActor(Candidate);FHitResult Hit;
    if(GetWorld()->LineTraceSingleByChannel(Hit,GetActorLocation(),Candidate->GetActorLocation(),ECC_Visibility,Query))return false;

    // A contact may drop a held object synchronously. Mark it consumed before invoking inventory callbacks.
    ContactPhase=EMemoryShadowContactPhase::Blackout;
    bContactTriggered=true;
    ContactUntil=Now+3.;
    ContactInventory=Inventory;
    const bool bNarrative=UMemoryNarrativeSubsystem::UsesNarrative(GetWorld());
    const auto* Narrative=GetWorld()->GetSubsystem<UMemoryNarrativeSubsystem>();
    ContactRespawnAt=bNarrative && Narrative?Now+Narrative->ShadowRespawnDelay():0.;
    ContactPhaseAt=Inventory->TriggerShadowContact();
    ContactViewClearedAt=-1.;
    ForceV13Return();
    EnterV13State(EMemoryShadowState::Return);
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->ClearAccumulatedForces();
    GetCharacterMovement()->DisableMovement();
    if(bNarrative)BeginContactSmoke();
    UpdateV13Visuals(0.f);
    UE_LOG(LogTemp,Display,TEXT("MEMORY_SHADOW_BLACKOUT actor=%s room=%s invulnerable=3"),*GetName(),*GetNameSafe(AssignedRoom));
    return true;
}

void AForgettingShadow::BeginContactSmoke()
{
    ContactPhase=EMemoryShadowContactPhase::Smoke;
    ContactPhaseAt=GetWorld()->GetTimeSeconds();
    bDissipating=true;
    bEyesBeforeDissolve=GhostEyes->IsVisible();
    for(int32 Slot=0;Slot<SpiritVisual->GetNumMaterials();++Slot)
    {
        UMaterialInterface* Material=SpiritVisual->GetMaterial(Slot);
        float Start=0.f;
        if(Material && Material->GetScalarParameterValue(FMaterialParameterInfo(DissolveParameter),Start))
            if(auto* Dynamic=SpiritVisual->CreateDynamicMaterialInstance(Slot))
                ContactDissolveMaterials.Emplace(Dynamic,Start);
    }
    StartContactVapor();
    if(DisappearSmoke)
    {
        const FVector Center=GetActorLocation()+FVector::UpVector*(VisualHeight*.52f-GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        ContactSmoke=UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,DisappearSmoke,Center,GetActorRotation(),FVector(1.5f),
            true,true,ENCPoolMethod::None,false);
    }
    UE_LOG(LogTemp,Display,TEXT("MEMORY_SHADOW_SMOKE actor=%s fx=%s niagaraActive=%d visibleCloud=%d materialSlots=%d"),
        *GetName(),*GetNameSafe(DisappearSmoke),ContactSmoke.IsValid() && ContactSmoke->IsActive(),GetContactVapor()!=nullptr,ContactDissolveMaterials.Num());
}

bool AForgettingShadow::FindContactHome(FVector& Center) const
{
    if(PatrolRoute.IsEmpty())return false;
    const auto* Body=GetCapsuleComponent();
    const double Half=Body->GetScaledCapsuleHalfHeight();
    const double Radius=Body->GetScaledCapsuleRadius();
    const auto Shape=FCollisionShape::MakeCapsule(Radius,Half);
    const APawn* PlayerPawn=Player();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MemoryShadowHome),false,this);
    const FCollisionResponseParams Response(Body->GetCollisionResponseToChannels());
    auto TryFloor=[&](const FVector& Near)
    {
        FVector Floor;
        if(!MemorySpiritMovement::FindFloor(*this,Near,Floor,160.))return false;
        const FVector At=Floor+FVector::UpVector*(Half+3.);
        if(PlayerPawn && FVector::Dist2D(At,PlayerPawn->GetActorLocation())<Radius+PlayerPawn->GetSimpleCollisionRadius()+40. &&
            FMath::Abs(At.Z-PlayerPawn->GetActorLocation().Z)<Half+PlayerPawn->GetSimpleCollisionHalfHeight())return false;
        if(GetWorld()->OverlapBlockingTestByChannel(At,FQuat::Identity,Body->GetCollisionObjectType(),Shape,Query,Response))return false;
        Center=At;return true;
    };
    // PCG owns these world-space route points. The first one is the interior, the second is often the door.
    for(const FVector& Point:PatrolRoute)if(TryFloor(Point))return true;
    if(SpiritChapter.IsValid() && IsValid(AssignedRoom))
        for(const FVector& Floor:SpiritChapter->GetPlayerWalkFloors(AssignedRoom))
            if(TryFloor(Floor) && MemorySpiritMovement::CanWalkStraight(*this,Center-FVector::UpVector*(Half+3.),PatrolRoute[0]))return true;
    return false;
}

void AForgettingShadow::TickShadowContact()
{
    const double Now=GetWorld()->GetTimeSeconds();
    UpdateContactVapor(Now);
    if(ContactPhase==EMemoryShadowContactPhase::Blackout)
    {
        // The player camera clears in real time even when an inspection pauses the world.
        // Wait for the actual camera to clear, then show the intact ghost for a short beat.
        if(Now<ContactPhaseAt || (ContactInventory.IsValid() && ContactInventory->IsContactBlackoutActive()))return;
        if(ContactViewClearedAt<0.)ContactViewClearedAt=Now;
        if(Now-ContactViewClearedAt>=ClearViewBeforeSmoke)BeginContactSmoke();
        return;
    }
    if(ContactPhase==EMemoryShadowContactPhase::Smoke)
    {
        const float Progress=FMath::Clamp(static_cast<float>((Now-ContactPhaseAt)/DissolveSeconds),0.f,1.f);
        for(const auto& Pair:ContactDissolveMaterials)if(auto* M=Pair.Key.Get())
            M->SetScalarParameterValue(DissolveParameter,FMath::Lerp(Pair.Value,1.25f,Progress));
        if(Progress>=.52f)GhostEyes->SetVisibility(false);
        if(Progress<1.f)return;
        SetActorHiddenInGame(true);
        if(ContactSmoke.IsValid())ContactSmoke->Deactivate();
        ContactPhase=EMemoryShadowContactPhase::Hidden;ContactPhaseAt=ContactRespawnAt>0.?ContactRespawnAt:Now+NonNarrativeHiddenSeconds;
        UE_LOG(LogTemp,Display,TEXT("MEMORY_SHADOW_HIDDEN actor=%s room=%s"),*GetName(),*GetNameSafe(AssignedRoom));
        return;
    }
    if(ContactPhase!=EMemoryShadowContactPhase::Hidden || Now<ContactPhaseAt)return;
    FVector Home;
    if(!FindContactHome(Home)){ContactPhaseAt=Now+.25;return;}
    const FVector Direction=(PatrolRoute.Last()-Home).GetSafeNormal2D();
    const FRotator Facing=Direction.IsNearlyZero()?GetActorRotation():Direction.Rotation();
    SetActorLocationAndRotation(Home,Facing,false,nullptr,ETeleportType::TeleportPhysics);
    if(auto* AI=Cast<AAIController>(GetController()))AI->SetControlRotation(Facing);
    for(const auto& Pair:ContactDissolveMaterials)if(auto* M=Pair.Key.Get())M->SetScalarParameterValue(DissolveParameter,Pair.Value);
    ContactDissolveMaterials.Reset();
    if(ContactSmoke.IsValid())ContactSmoke->DestroyComponent();
    ContactSmoke.Reset();
    ContactInventory.Reset();
    GhostEyes->SetVisibility(bEyesBeforeDissolve);
    LastSpiritMoveGoal=FVector::ZeroVector;NextSpiritRouteCheck=0.;
    bDissipating=bContactTriggered=bReturnRequired=false;
    RouteIndex=0;ReturnUntil=0.;
    ContactPhase=EMemoryShadowContactPhase::Active;
    EnterV13State(EMemoryShadowState::Patrol);
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    SetActorHiddenInGame(false);
    UpdateV13Visuals(0.f);
    UE_LOG(LogTemp,Display,TEXT("MEMORY_SHADOW_HOME actor=%s room=%s position=%s"),*GetName(),*GetNameSafe(AssignedRoom),*Home.ToCompactString());
}

void AForgettingShadow::EndPlay(const EEndPlayReason::Type Reason)
{
    // The effect lives at the point of contact even if the player leaves the chapter mid-dissolve.
    ClearContactVapor();
    if(ContactSmoke.IsValid())ContactSmoke->DestroyComponent();
    Super::EndPlay(Reason);
}
