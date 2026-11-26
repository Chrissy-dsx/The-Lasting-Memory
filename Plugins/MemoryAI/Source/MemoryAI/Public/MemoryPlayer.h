#pragma once
#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "Components/ActorComponent.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/HUD.h"
#include "MemoryPlayer.generated.h"

class AMemoryFragment;
class APlayerController;
class UStaticMesh;
class UTextureRenderTarget2D;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USceneCaptureComponent2D;
class UStaticMeshComponent;
class USoundWave;
class UAudioComponent;
struct FSlateBrush;

UCLASS()
class UMemoryFirstPersonCamera : public UCameraComponent
{
    GENERATED_BODY()
public:
    virtual void GetCameraView(float DeltaTime, FMinimalViewInfo& DesiredView) override;
    float EyeBob = 0.f;
    FRotator WalkSway = FRotator::ZeroRotator;
private:
    double StanceStarted = 0.;
    float PreviousCapsuleHeight = 0.f;
    float StanceStartHeight = 0.f;
    float StanceTargetHeight = 0.f;
    bool bStanceInitialized = false;
};

USTRUCT(BlueprintType)
struct FMemoryInventoryEntry
{
    GENERATED_BODY()
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory|Inventory") TObjectPtr<UStaticMesh> Model;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory|Inventory") int32 Count=0;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> Thumbnail;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ThumbnailMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BookIconMaterial;
    UPROPERTY(Transient) TObjectPtr<AActor> PreviewActor;
    UPROPERTY(Transient) TObjectPtr<USceneCaptureComponent2D> ThumbnailCapture;
    double ThumbnailWarmupUntilReal = 0.;
    UPROPERTY(Transient) bool bSilhouette = false;
};

/** Per-player, per-level inventory. Survives a pawn change, never shared with another player. */
UCLASS(BlueprintType, ClassGroup=(Memory), meta=(BlueprintSpawnableComponent))
class MEMORYAI_API UMemoryPlayerInventory : public UActorComponent
{
    GENERATED_BODY()
public:
    UMemoryPlayerInventory();
    static UMemoryPlayerInventory* FindOrCreate(APlayerController* PC);
    virtual void TickComponent(float Dt,ELevelTick TickType,FActorComponentTickFunction* TickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    void ConfigureFirstPerson(APawn* Pawn);
    bool AddFragment(const AMemoryFragment* Fragment);
    void ClearInventory();
    UFUNCTION(BlueprintCallable, Category="Memory Inventory") bool RemoveAtIndex(int32 Index, bool bRestoreInWorld = false);
    UFUNCTION(BlueprintCallable, Category="Memory Inventory") bool DropLatestCollectedModel(bool bRestoreInWorld = true);
    UTextureRenderTarget2D* SetInspectionModel(UStaticMesh* Model, const TArray<UMaterialInterface*>& Materials,
        FRotator Rotation = FRotator::ZeroRotator, bool bTransparent = false);
    void RotateInspection(FVector2D Delta);
    void ZoomInspection(float Delta);
    void EndInspection();
    const FSlateBrush* GetNarrativeItemImage(FName ItemID, UStaticMesh* Model, FRotator Rotation = FRotator::ZeroRotator,
        bool bSilhouette = false, const FSlateBrush** BookIcon = nullptr);
    bool IsAudibleRunning() const { return bRunningNoise; }
    void GetLastRunningFootstep(double& Time, FVector& Location) const
    {
        Time=LastRunningFootstepTime;
        Location=LastRunningFootstepLocation;
    }
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Audio") float FootstepVolume = 1.f;
    bool bUseWoodFootsteps=true;
    UTextureRenderTarget2D* GetInspectionTexture() const { return InspectionTexture; }
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory Inventory") float InvulnerableUntil = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Movement") bool bAllowCameraBob = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Movement") float BobStrength = .35f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Movement") float WalkSpeed = 255.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Movement") float RunSpeed = 600.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Movement") bool bSilentWalking = false;
    UFUNCTION(BlueprintCallable, Category="Memory Inventory") bool RemoveRandomCollectedModel();
    UFUNCTION(BlueprintPure, Category="Memory Inventory") int32 GetCount(UStaticMesh* Model) const;
    UFUNCTION(BlueprintPure, Category="Memory Inventory") int32 GetTotalCount() const;
    float TriggerShadowContact();
    bool IsContactBlackoutActive() const {return ContactBlackoutStartedReal>=0.;}
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory Inventory") TArray<FMemoryInventoryEntry> Entries;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory Inventory") float BlackoutEndTime=0;
    UPROPERTY(Transient) TObjectPtr<UCameraComponent> FirstPersonCamera;
    UPROPERTY() TObjectPtr<UMaterialInterface> ThumbnailBaseMaterial;
private:
    void CreateThumbnail(FMemoryInventoryEntry& Entry,const AMemoryFragment* Fragment);
    void CreateModelThumbnail(FMemoryInventoryEntry& Entry, FRotator Rotation, const TArray<UMaterialInterface*>& Materials, bool bOpaque, int32 Slot, bool bInspectionFraming = false);
    void TickFootsteps(APlayerController* Player, double RealTime);
    UPROPERTY(Transient) TArray<FMemoryInventoryEntry> NarrativeThumbnails;
    TMap<FName, int32> NarrativeThumbnailIndices;
    TMap<FName, TSharedPtr<FSlateBrush>> NarrativeThumbnailBrushes;
    TMap<FName, TSharedPtr<FSlateBrush>> NarrativeBookBrushes;
    UPROPERTY(Transient) TArray<TObjectPtr<USoundWave>> WoodFootsteps;
    UPROPERTY(Transient) TArray<TObjectPtr<USoundWave>> HardFloorFootsteps;
    int32 PreviousFootstep=INDEX_NONE;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> FootstepAudio;
    bool bRunningNoise = false;
    double LastRunningFootstepTime=-1.;
    FVector LastRunningFootstepLocation=FVector::ZeroVector;
    float WalkBobPhase=0.f;
    float WalkBobWeight=0.f;
    double NextFootstepReal = 0.;
    double NextFootstepLoadReal = 0.;
    double ContactBlackoutStartedReal = -1.;
    int32 ThumbnailCaptureCursor = 0;
    TWeakObjectPtr<APawn> ConfiguredPawn;
    FTimerHandle RestoreScreenTimer;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMesh>> AcquisitionOrder;
    UPROPERTY(Transient) TObjectPtr<AActor> InspectionActor;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> InspectionMesh;
    UPROPERTY(Transient) TObjectPtr<USceneCaptureComponent2D> InspectionCapture;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> InspectionTexture;
    FRotator InspectionBaseRotation;
    FVector InspectionOrigin = FVector::ZeroVector;
    FVector InspectionViewOffset = FVector(95.f,-205.f,68.f);
    float InspectionYaw = 0.f;
    float InspectionPitch = 0.f;
    float InspectionZoom = 1.f;
    float ContactShakeUntil = 0.f;
    bool bInspectionCaptureDirty = false;
    double InspectionWarmupUntilReal = 0.;
    double NextInspectionCaptureReal = 0.;
    double NextThumbnailCaptureReal = 0.;
    void UpdateInspectionCapture();
};

UCLASS()
class MEMORYAI_API AMemoryInventoryHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};

/** Installs player services in Play and PIE without changing the original input blueprints. */
UCLASS()
class MEMORYAI_API UMemoryPlayerWorldSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float Dt) override;
    virtual TStatId GetStatId() const override {RETURN_QUICK_DECLARE_CYCLE_STAT(UMemoryPlayerWorldSubsystem,STATGROUP_Tickables);}
};
