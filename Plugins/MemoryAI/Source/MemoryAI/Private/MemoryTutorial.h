#pragma once
#include "CoreMinimal.h"
class AActor;
class APawn;
class UWorld;
class UAnimationAsset;
class AMemoryFragment;
class ATuanziCompanion;
class AForgettingShadow;

// Fixed storage-room lesson. It deliberately uses authored swept cat waypoints:
// the remote storage set is outside the randomly generated dungeon's nav bounds.
// The demonstration shadow never starts a decision tree or catches the player.
class FMemoryTutorialScene
{
public:
    void Build(UWorld* InWorld,TSubclassOf<ATuanziCompanion> CatClass,TSubclassOf<AForgettingShadow> ShadowClass,const TArray<AMemoryFragment*>& Items);
    void Reset();
    void Tick(APawn* Player,float DeltaSeconds,float RecallProgress);
    bool CanFocus(const AMemoryFragment* Item) const;
    void NotifyPickup(FName ItemID);
    void NotifyInspectionClosed();
    bool CallCat();
    ATuanziCompanion* GetCat() const;
    bool ConsumeRecallInterruption();
    bool IsComplete() const;
    int32 GetLessonIndex() const {return static_cast<int32>(Lesson);}
    bool WasRecallInterrupted() const {return bInterrupted;}
    FText GetHint() const;
    const TArray<TWeakObjectPtr<AActor>>& GetActors() const {return Actors;}
private:
    enum class ELesson:uint8 {Movement,Hairpin,Inspect,Frame,Call,LastItem,Cover,Complete};
    void SetLesson(ELesson Next);
    void GuideCat(APawn* Player,float DeltaSeconds,const FVector& Goal,bool bSit);
    void ShowDemonstration(bool bVisible,const FVector& Location,const FRotator& Rotation,bool bSuspicious=false);
    TWeakObjectPtr<UWorld> World;
    TArray<TWeakObjectPtr<AMemoryFragment>> Fragments;
    TWeakObjectPtr<ATuanziCompanion> Cat;
    TWeakObjectPtr<AForgettingShadow> Demonstrator;
    TWeakObjectPtr<AActor> Cover;
    TWeakObjectPtr<UAnimationAsset> CatPose;
    TArray<TWeakObjectPtr<AActor>> Actors;
    ELesson Lesson=ELesson::Movement;
    FVector LastPlayerLocation=FVector::ZeroVector,LastCoverLocation=FVector::ZeroVector;
    float Walked=0,Looked=0,Ran=0,LessonTime=0,InterruptCooldown=0,HideWalked=0,HideTime=0;
    float LastYaw=0;
    int32 CatWaypoint=0;
    bool bPlayerInitialized=false,bInterrupted=false,bPendingInterruption=false,bBellCue=false;
};
