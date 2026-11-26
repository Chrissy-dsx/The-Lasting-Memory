#include "MemoryPlayground.h"
#include "MemoryItems.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
// Authored mesh-space seat centers and the hinge on roomFJH2's separate beam.
const FVector SwingAnchor(-66, 0, 41);
const FVector ChildSwingAnchor(66, 0, 41);
const FVector LowAnchor(-130, 0, 37);
const FVector HighAnchor(128, 0, 112);
const FVector BeamPivot(0, 0, 55);
constexpr double LiftDuration = 2.6;
constexpr double LiftAngle = -25;
constexpr float ChildFadeIn = .85f;
constexpr float ChildFadeOut = .65f;
const FName ChildPresence(TEXT("ChildPresence"));

UStaticMeshComponent* FindPart(AActor& Room, const FName Name)
{
    TInlineComponentArray<UStaticMeshComponent*> Parts(&Room);
    for (UStaticMeshComponent* Part : Parts)
        if (Part->GetFName() == Name) return Part;
    return nullptr;
}
}

bool FMemoryPlayground::Initialize(AActor& Room)
{
    if (Room.GetClass()->GetFName() != FName(TEXT("roomFJH2_C"))) return false;
    SwingSeat = FindPart(Room, TEXT("SwingPart1"));
    ChildSwing = FindPart(Room, TEXT("SwingPart2"));
    Beam = FindPart(Room, TEXT("SeesawPart0"));
    Horse = FindPart(Room, TEXT("RockingHorsePart0"));
    if (!SwingSeat.IsValid() || !ChildSwing.IsValid() || !Beam.IsValid() || !Horse.IsValid())
        return false;

    UStaticMesh* ChildMesh = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/FJHcomponent/Playground/SM_PlaygroundChild.SM_PlaygroundChild"));
    UMaterialInterface* GhostMaterial = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/FJHcomponent/Playground/M_PlaygroundChildFade.M_PlaygroundChildFade"));
    if (!ChildMesh || !GhostMaterial)
    {
        UE_LOG(LogTemp, Error, TEXT("FJH playground child mesh or material is missing"));
        return false;
    }

    RestBeam = Beam->GetRelativeTransform();
    Beam->SetCanEverAffectNavigation(false);
    // The former in-game model was 3.6x; enlarge that model and keep its feet on the room floor.
    Horse->SetRelativeScale3D(Horse->GetRelativeScale3D() * (3.6 * 1.2 / 7.0));
    Horse->SetWorldLocation(Room.GetActorTransform().TransformPosition(FVector(1025., -185., 53.)));
    if (auto* FormerReward = FindPart(Room, TEXT("HorsePhoto")))
    {
        FormerReward->SetVisibility(false);
        FormerReward->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }

    SwingQuestion = FindPart(Room, TEXT("QuestionOnSwing"));
    SeesawQuestion = FindPart(Room, TEXT("QuestionOnSeesaw"));
    for (UStaticMeshComponent* Part : { SwingQuestion.Get(), SeesawQuestion.Get() })
    {
        if (Part)
        {
            Part->SetVisibility(true);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
    }

    UStaticMeshComponent* Ghost = NewObject<UStaticMeshComponent>(&Room);
    Room.AddInstanceComponent(Ghost);
    Ghost->SetupAttachment(Room.GetRootComponent());
    Ghost->SetMobility(EComponentMobility::Movable);
    Ghost->SetStaticMesh(ChildMesh);
    ChildMaterial = UMaterialInstanceDynamic::Create(GhostMaterial, Ghost);
    ChildMaterial->SetScalarParameterValue(ChildPresence, 0.f);
    for (int32 Index = 0; Index < Ghost->GetNumMaterials(); ++Index)
        Ghost->SetMaterial(Index, ChildMaterial.Get());
    Ghost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Ghost->SetCanEverAffectNavigation(false);
    Ghost->SetCastShadow(false);
    Ghost->SetVisibility(false);
    Ghost->RegisterComponent();
    Child = Ghost;
    return true;
}

EMemoryPlaygroundAction FMemoryPlayground::Focus(const APlayerController& Player,
    const FVector& Eye, const FVector& ViewDirection) const
{
    if (!Beam.IsValid()) return EMemoryPlaygroundAction::None;
    auto LooksAt = [&](const UStaticMeshComponent& Part, const FVector& Point, double Range, double Dot)
    {
        const FVector Delta = Point - Eye;
        if (Delta.SizeSquared() > FMath::Square(Range) || (Delta.GetSafeNormal() | ViewDirection) < Dot)
            return false;
        FHitResult Hit;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(PlaygroundFocus), true, Player.GetPawn());
        if (!Part.GetWorld()->LineTraceSingleByChannel(Hit, Eye, Point, ECC_Visibility, Query)) return true;
        return Hit.Component.Get() == &Part || Hit.Component.Get() == Part.GetAttachParent();
    };
    if (IsSeated()) return EMemoryPlaygroundAction::Stand;
    if (LiftTime <= 0)
    {
        const FVector Seat = GetInteractionPoint(EMemoryPlaygroundAction::Seesaw);
        if (LooksAt(*Beam, Seat, 215, .70)) return EMemoryPlaygroundAction::Seesaw;
    }
    if (SwingSeat.IsValid())
    {
        const FVector Seat = GetInteractionPoint(EMemoryPlaygroundAction::Swing);
        if (LooksAt(*SwingSeat, Seat, 200, .75)) return EMemoryPlaygroundAction::Swing;
    }
    return EMemoryPlaygroundAction::None;
}

FVector FMemoryPlayground::GetInteractionPoint(EMemoryPlaygroundAction Action) const
{
    switch (Action)
    {
    case EMemoryPlaygroundAction::Swing:
        return SwingSeat->GetComponentTransform().TransformPosition(SwingAnchor);
    case EMemoryPlaygroundAction::Seesaw:
        return Beam->GetComponentTransform().TransformPosition(LowAnchor);
    default:
        return FVector::ZeroVector;
    }
}

FVector FMemoryPlayground::GetHorseMouthLocation() const
{
    // Local to the actual rocking_horse mesh, at the lower front lip.
    return Horse->GetComponentTransform().TransformPosition(FVector(0., 38.2, 60.4));
}

bool FMemoryPlayground::HasMountedPinwheel() const
{
    return MountedPinwheel.IsValid();
}

bool FMemoryPlayground::IsNearSeesaw(const APawn& Pawn) const
{
    return Beam.IsValid() && !IsSeated() &&
        FVector::DistSquared(Pawn.GetActorLocation(), GetInteractionPoint(EMemoryPlaygroundAction::Seesaw)) <= FMath::Square(300.);
}

AMemoryFragment* FMemoryPlayground::FindRaisedPinwheel(
    const APlayerController& Player, const FVector& Eye, const FVector& Direction) const
{
    auto* Pinwheel = MountedPinwheel.Get();
    if (!Pinwheel || !Horse.IsValid() || Pinwheel->bCollected || !Pinwheel->CanBeCollectedBy(&Player)) return nullptr;
    const FVector Target = Pinwheel->ItemMesh->Bounds.Origin;
    const FVector Delta = Target - Eye;
    if (Delta.SizeSquared() > FMath::Square(Pinwheel->NarrativePickupDistance) ||
        (Delta.GetSafeNormal() | Direction) < .94) return nullptr;

    FHitResult Hit;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(PlaygroundPinwheelFocus), true, Player.GetPawn());
    if (Pinwheel->GetWorld()->LineTraceSingleByChannel(Hit, Eye, Target, ECC_Visibility, Query) &&
        Hit.GetActor() != Pinwheel &&
        !(Hit.GetComponent() == Horse.Get() && FVector::DistSquared(Target, Hit.ImpactPoint) <= FMath::Square(20.)))
        return nullptr;
    return Pinwheel;
}

void FMemoryPlayground::MountPinwheel(AMemoryFragment& Pinwheel)
{
    // Its shaft is mesh-local +Z. Put the lower end between the lips, with the
    // wheel clear of the muzzle and angled toward a player standing in front.
    const FVector Grip(0., -1.54, 3.);
    const FQuat Orientation = Horse->GetComponentQuat() *
        FRotationMatrix::MakeFromZY(FVector(.68, .62, -.38), FVector::RightVector).ToQuat();
    MountedPinwheel = &Pinwheel;
    Pinwheel.SetSeatPickupRider(bOnSeesaw && LiftTime >= LiftDuration ? RiderController.Get() : nullptr);
    Pinwheel.SetActorTickEnabled(false); // Floor pickups normally bob and spin about their root.
    Pinwheel.SetActorLocationAndRotation(GetHorseMouthLocation(), Orientation);
    Pinwheel.AttachToComponent(Horse.Get(), FAttachmentTransformRules::KeepWorldTransform);
    Pinwheel.ItemMesh->SetRelativeRotation(FRotator::ZeroRotator);
    Pinwheel.ItemMesh->SetRelativeLocation(-Grip * Pinwheel.ItemMesh->GetRelativeScale3D());
}

void FMemoryPlayground::Interact(APlayerController& Player, EMemoryPlaygroundAction Action)
{
    if (Action == EMemoryPlaygroundAction::Stand)
    {
        StandUp();
        return;
    }
    ACharacter* Character = Cast<ACharacter>(Player.GetPawn());
    if (!Character || (Action != EMemoryPlaygroundAction::Swing && Action != EMemoryPlaygroundAction::Seesaw))
        return;

    Rider = Character;
    RiderController = &Player;
    StandingFootLocation = Character->GetActorLocation() - FVector(0, 0, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    Character->UnCrouch();
    Character->GetCharacterMovement()->DisableMovement();
    Player.SetIgnoreMoveInput(true);
    bOnSeesaw = Action == EMemoryPlaygroundAction::Seesaw;
    if (UStaticMeshComponent* Question = (bOnSeesaw ? SeesawQuestion : SwingQuestion).Get())
        Question->SetVisibility(false);
    RequestedChildSeat = bOnSeesaw ? EChildSeat::Seesaw : EChildSeat::Swing;
    UpdateChild(0.f);
    SetSeatPose();

    const FVector Target = bOnSeesaw ? Beam->GetComponentTransform().TransformPosition(HighAnchor) + FVector(0, 0, 65)
        : ChildSwing->GetComponentTransform().TransformPosition(ChildSwingAnchor) + FVector(0, 0, 55);
    Player.SetControlRotation((Target - Character->GetPawnViewLocation()).GetSafeNormal().Rotation());
}

void FMemoryPlayground::SetSeatPose()
{
    if (!Rider.IsValid()) return;
    const FTransform Parent = bOnSeesaw ? Beam->GetComponentTransform() : SwingSeat->GetComponentTransform();
    const FVector Seat = Parent.TransformPosition(bOnSeesaw ? LowAnchor : SwingAnchor);
    const double SeatHeight = Rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * .52;
    // The first-person view is slightly forward of the swing's chains.
    const FVector ViewOffset = bOnSeesaw ? FVector::ZeroVector : ChildSwing->GetRightVector().GetSafeNormal2D() * 22;
    Rider->SetActorLocation(Seat + ViewOffset + FVector(0, 0, SeatHeight), false, nullptr, ETeleportType::TeleportPhysics);
}

void FMemoryPlayground::UpdateChild(float DeltaSeconds)
{
    if (!Child.IsValid() || !ChildMaterial.IsValid() || !ChildSwing.IsValid() || !Beam.IsValid()) return;
    if (ChildSeat == EChildSeat::None && RequestedChildSeat == EChildSeat::None) return;
    if (ChildFade == 0.f) ChildSeat = RequestedChildSeat;
    const bool bFadingIn = ChildSeat == RequestedChildSeat && ChildSeat != EChildSeat::None;
    const float PreviousFade = ChildFade;
    ChildFade = FMath::FInterpConstantTo(ChildFade, bFadingIn ? 1.f : 0.f, DeltaSeconds,
        1.f / (bFadingIn ? ChildFadeIn : ChildFadeOut));
    // Change seats only once the ghost is fully transparent.
    if (ChildFade == 0.f) ChildSeat = RequestedChildSeat;
    if (ChildFade != PreviousFade)
        ChildMaterial->SetScalarParameterValue(ChildPresence, FMath::SmoothStep(0.f, 1.f, ChildFade));
    Child->SetVisibility(ChildSeat != EChildSeat::None);
    if (ChildSeat == EChildSeat::None) return;

    const bool bChildOnSeesaw = ChildSeat == EChildSeat::Seesaw;
    const FTransform SeatTransform = bChildOnSeesaw ? Beam->GetComponentTransform() : ChildSwing->GetComponentTransform();
    const FVector Seat = SeatTransform.TransformPosition(bChildOnSeesaw ? HighAnchor : ChildSwingAnchor);
    const FVector Facing = bChildOnSeesaw ? SeatTransform.TransformPosition(LowAnchor) - Seat : ChildSwing->GetRightVector();
    Child->SetWorldLocationAndRotation(Seat, FRotator(0, Facing.Rotation().Yaw, 0));
}

void FMemoryPlayground::SetBeamAngle(double Degrees)
{
    const FQuat Tilt = FRotator(Degrees, 0, 0).Quaternion();
    FTransform Transform = RestBeam;
    Transform.SetRotation(RestBeam.GetRotation() * Tilt);
    Transform.SetLocation(RestBeam.TransformPosition(BeamPivot - Tilt.RotateVector(BeamPivot)));
    Beam->SetRelativeTransform(Transform);
}

void FMemoryPlayground::Tick(float DeltaSeconds)
{
    if (IsSeated() && (!Rider.IsValid() || RiderController->GetPawn() != Rider.Get() ||
        !Beam.IsValid() || !SwingSeat.IsValid() || !ChildSwing.IsValid() || !Child.IsValid()))
    {
        StandUp();
        return;
    }
    const double PreviousLift = LiftTime;
    if (bOnSeesaw && ChildSeat == EChildSeat::Seesaw && ChildFade == 1.f)
    {
        LiftTime = FMath::Min(LiftDuration, LiftTime + DeltaSeconds);
        bRewardUnlocked |= LiftTime >= LiftDuration;
    }
    else if (!bOnSeesaw)
        LiftTime = FMath::Max(0., LiftTime - 4. * DeltaSeconds);
    if (Beam.IsValid() && LiftTime != PreviousLift)
    {
        const double Alpha = LiftTime / LiftDuration;
        SetBeamAngle(LiftAngle * FMath::SmoothStep(0.0, 1.0, Alpha));
    }
    if (auto* Pinwheel = MountedPinwheel.Get())
        Pinwheel->SetSeatPickupRider(bOnSeesaw && LiftTime >= LiftDuration ? RiderController.Get() : nullptr);
    if (IsSeated()) SetSeatPose();
    UpdateChild(DeltaSeconds);
}

void FMemoryPlayground::StandUp()
{
    if (auto* Pinwheel = MountedPinwheel.Get()) Pinwheel->SetSeatPickupRider(nullptr);
    if (bOnSeesaw)
        RequestedChildSeat = EChildSeat::None;
    if (ACharacter* Character = Rider.Get())
    {
        const FVector StandingLocation = StandingFootLocation + FVector(0, 0, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        Character->SetActorLocation(StandingLocation, false, nullptr, ETeleportType::TeleportPhysics);
        Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }
    if (RiderController.IsValid()) RiderController->SetIgnoreMoveInput(false);
    Rider.Reset();
    RiderController.Reset();
    bOnSeesaw = false;
}

