#pragma once

#include "CoreMinimal.h"

class ACharacter;
class AMemoryFragment;
class APlayerController;
class APawn;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

enum class EMemoryPlaygroundAction : uint8 { None, Swing, Seesaw, Stand };

// One puzzle per generated playground room. All anchors move with its room.
class FMemoryPlayground
{
public:
    bool Initialize(AActor& Room);
    EMemoryPlaygroundAction Focus(
        const APlayerController& Player, const FVector& Eye, const FVector& ViewDirection) const;
    FVector GetInteractionPoint(EMemoryPlaygroundAction Action) const;
    UStaticMeshComponent* GetChild() const { return Child.Get(); }
    bool IsSeated() const { return RiderController.IsValid(); }
    bool IsOnSeesaw() const { return bOnSeesaw; }
    bool IsRewardUnlocked() const { return bRewardUnlocked; }
    bool IsNearSeesaw(const APawn& Pawn) const;
    AMemoryFragment* FindRaisedPinwheel(const APlayerController& Player, const FVector& Eye, const FVector& Direction) const;
    FVector GetHorseMouthLocation() const;
    void MountPinwheel(AMemoryFragment& Pinwheel);
    bool HasMountedPinwheel() const;
    void Interact(APlayerController& Player, EMemoryPlaygroundAction Action);
    void Tick(float DeltaSeconds);
    void StandUp();

private:
    enum class EChildSeat : uint8 { None, Swing, Seesaw };

    void SetSeatPose();
    void SetBeamAngle(double Degrees);
    void UpdateChild(float DeltaSeconds);

    TWeakObjectPtr<UStaticMeshComponent> SwingSeat;
    TWeakObjectPtr<UStaticMeshComponent> ChildSwing;
    TWeakObjectPtr<UStaticMeshComponent> Beam;
    TWeakObjectPtr<UStaticMeshComponent> SwingQuestion;
    TWeakObjectPtr<UStaticMeshComponent> SeesawQuestion;
    TWeakObjectPtr<UStaticMeshComponent> Horse;
    TWeakObjectPtr<AMemoryFragment> MountedPinwheel;
    TWeakObjectPtr<UStaticMeshComponent> Child;
    TWeakObjectPtr<UMaterialInstanceDynamic> ChildMaterial;
    TWeakObjectPtr<ACharacter> Rider;
    TWeakObjectPtr<APlayerController> RiderController;
    FTransform RestBeam;
    FVector StandingFootLocation = FVector::ZeroVector;
    double LiftTime = 0;
    EChildSeat ChildSeat = EChildSeat::None;
    EChildSeat RequestedChildSeat = EChildSeat::None;
    float ChildFade = 0.f;
    bool bOnSeesaw = false;
    bool bRewardUnlocked = false;
};
