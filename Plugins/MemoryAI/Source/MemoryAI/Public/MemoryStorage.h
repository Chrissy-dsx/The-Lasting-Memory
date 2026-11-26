#pragma once

#include "CoreMinimal.h"

class AActor;
class UStaticMeshComponent;
class UWorld;
class UBoxComponent;
class UWidgetComponent;
class UPointLightComponent;
class USceneComponent;
class ULevelStreamingDynamic;
class APostProcessVolume;

/** One transient storage room shared by the menu, prologue and ending. Game thread only. */
class MEMORYAI_API FMemoryStorageScene
{
public:
    bool Build(UWorld* World, bool bForTutorial=false);
    void Reset();
    bool IsBuilt() const;
    void SetViewLocation(const FVector& Position);

    // Spawn location is the capsule center, 105 cm above the finished floor.
    FVector GetSpawnLocation() const;
    FRotator GetSpawnRotation() const;
    FRotator GetEndingSpawnRotation() const;
    FVector GetMenuLocation() const;
    FRotator GetMenuRotation() const;
    FVector GetStoryTarget() const;
    FVector GetChestAlbumTarget() const;
    FVector GetEndingTarget() const;
    FVector GetMedicalRecordTarget() const;
    FVector GetRecorderTarget() const;

    void SetChestOpen(bool bOpen);
    void SetEndingPresentation(bool bEnding);
    void UpdateHubPresentation(int32 Unlocked,const TArray<int32>& KeyCounts);
    void RefreshLanguage();
    void SetTrueEndingScene(bool bEnabled);
    void SetFamilyReunion(bool bEnabled);
    void SetNormalEnding(bool bEnabled);
    FVector GetEraAlbumTarget(int32 Era) const;
    bool IsLookingAtJournalBox(const FVector& Eye, const FVector& RayEnd) const;
    FVector GetHubDrawerTarget() const;
    FVector GetAdoptionTarget() const;

private:
    bool LoadOriginalAttic(UWorld& World);
    void SetOriginalAtticVisible(bool bVisible);
    TWeakObjectPtr<AActor> SceneActor;
    TWeakObjectPtr<AActor> JournalBox;
    TWeakObjectPtr<UWidgetComponent> JournalLabel;
    TWeakObjectPtr<ULevelStreamingDynamic> OriginalAttic;
    TArray<TWeakObjectPtr<USceneComponent>> MainEnvironment;
    TArray<TWeakObjectPtr<APostProcessVolume>> MainPostProcess;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> OriginalFrontWalls;
    bool bOriginalAtticVisible=false;
#if WITH_EDITOR
    TOptional<bool> SavedAtticPreviewShadowFlag;
#endif
    bool bTutorialLayout=false;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> ClosedChest;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> OpenChest;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> EndingDisplay;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> EraAlbums;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> LockLights;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> DrawerParts;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> AdoptionParts;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> FamilyParts;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> DoorParts;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> AtticFrontWalls;
    TWeakObjectPtr<UStaticMeshComponent> EntryAlbumMesh;
    TArray<FTransform> DoorHomes;
    TMap<TWeakObjectPtr<UStaticMeshComponent>,FTransform> StoryHomes;
    TWeakObjectPtr<UBoxComponent> DoorBarrier;
    TArray<TWeakObjectPtr<UWidgetComponent>> EraAlbumLabels;
    TWeakObjectPtr<UPointLightComponent> FamilyLight;
    TWeakObjectPtr<UStaticMeshComponent> Scarf;
    FVector EraAlbumTargets[3] = {FVector::ZeroVector,FVector::ZeroVector,FVector::ZeroVector};
    FVector AdoptionFocus = FVector::ZeroVector;
    FVector DrawerFocus = FVector::ZeroVector;
    FVector RecordHome = FVector::ZeroVector;
    FVector RecorderHome = FVector::ZeroVector;
    bool bDrawerOpen=false;
    FVector StoryFocus = FVector::ZeroVector;
    FVector ChestAlbumFocus = FVector::ZeroVector;
    FVector EndingAlbumFocus = FVector::ZeroVector;
    FVector MedicalRecordFocus = FVector::ZeroVector;
    FVector RecorderFocus = FVector::ZeroVector;
};
