#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PCGSettings.h"
#include "PCGPoint.h"
#include "MemoryRoomPlanner.h"
#include "MemoryChapterPCG.generated.h"
class UPCGComponent;
class UPCGGraph;
class FMemoryPlayerReachability;
class AMemorySpirit;
class UStaticMeshComponent;
class UPointLightComponent;

UCLASS(BlueprintType)
class MEMORYAI_API AMemoryChapterCeiling : public AActor
{
    GENERATED_BODY()
public:
    AMemoryChapterCeiling();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory") TObjectPtr<UStaticMeshComponent> Ceiling;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory") TObjectPtr<UPointLightComponent> RoomFill;
};

/** Custom planner emits data only: room/cap/ceiling instances are native PCG Spawn Actor outputs. */
UCLASS(BlueprintType)
class MEMORYAI_API UMemoryChapterLayoutSettings : public UPCGSettings
{
    GENERATED_BODY()
public:
    virtual bool UseSeed() const override { return true; }
#if WITH_EDITOR
    virtual FName GetDefaultNodeName() const override { return TEXT("StageCoverageLayout"); }
    virtual FText GetDefaultNodeTitle() const override { return FText::FromString(TEXT("Stage manifest: full coverage + backtracking")); }
    virtual EPCGSettingsType GetType() const override { return EPCGSettingsType::Spatial; }
#endif
protected:
    virtual TArray<FPCGPinProperties> InputPinProperties() const override { return {}; }
    virtual TArray<FPCGPinProperties> OutputPinProperties() const override;
    virtual FPCGElementPtr CreateElement() const override;
};

UCLASS(BlueprintType)
class MEMORYAI_API AMemoryChapterPCG : public AActor
{
    GENERATED_BODY()
public:
    AMemoryChapterPCG();
    bool FindSpiritDetour(const AMemorySpirit& Spirit,const FVector& From,const FVector& To,TArray<FVector>& Out) const;
    virtual void Tick(float DeltaSeconds) override;
    const TArray<FVector>& GetPlayerWalkFloors(const AActor* Room) const;
    bool IsPlayerFloorReachable(const AActor* Room, const FVector& Floor) const;
    const TArray<FVector>* GetFallbackItemFloors(const AActor* Room) const;
    bool bUsingFallbackLayout = false;
    TArray<TArray<FVector>> FallbackItemFloors;
    FTransform FallbackEntry;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory") TObjectPtr<UPCGComponent> PCGComponent;
    UPROPERTY(Transient,BlueprintReadOnly,Category="Memory") TObjectPtr<UMemoryRoomCatalog> Catalog;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory") bool bReady=false;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory") bool bFailed=false;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory") FString FailureReason;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory") FString CoverageReport;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory") TArray<TObjectPtr<AActor>> Rooms;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory") TArray<TObjectPtr<AActor>> Caps;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory") TArray<TObjectPtr<AActor>> Ceilings;
    /** Thin independent threshold geometry; never counted as room output. */
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory") TArray<TObjectPtr<UStaticMeshComponent>> DoorwayThresholds;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory") FTransform EntryTransform;
    TWeakObjectPtr<AActor> PlayerEntryRoom;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory") int32 Stage=1;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory") int32 TargetRooms=0;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory") int32 Seed=0;
    UPROPERTY() TArray<FMemoryChapterPlacement> PlannedRooms;
    TArray<FTransform> PlannedCaps;
    TArray<int32> PlannedCapRoomIndices;
    TArray<FTransform> PlannedCeilings;
    TArray<int32> PlannedCeilingRoomIndices;
    void RefreshPrintedLanguage();
    bool PrepareLayout();
    void Initialize(AActor* InOwner,UMemoryRoomCatalog* InCatalog,int32 InStage,int32 Count,int32 InSeed,UPCGGraph* Graph);
    UFUNCTION(BlueprintCallable,Category="Memory|PCG") void Cleanup();
private:
    void ConfigurePlaygroundTreeCollision(AActor& Room, const TArray<UStaticMeshComponent*>& Meshes) const;
    UFUNCTION() void OnGraphGenerated(UPCGComponent* Component);
    TSharedPtr<FMemoryPlayerReachability> PlayerWalk;
    UFUNCTION() void OnGraphCancelled(UPCGComponent* Component);
    double GraphStartedAt=0.;
    bool bWaitingForGraph=false;
    bool bPrepared=false;
    bool bCleaning=false;
};

UCLASS()
class MEMORYAI_API UMemoryChapterPCGSetup : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable,Category="Memory|PCG")
    static AMemoryChapterPCG* StartChapterPCG(AActor* Owner,UMemoryRoomCatalog* Catalog,int32 Stage,int32 TargetRooms,int32 Seed,bool bUseFallback=false);
    UFUNCTION(BlueprintCallable,Category="Memory|PCG|Editor")
    static FString ConfigureRoomGraph(UPCGGraph* Graph,TSubclassOf<AActor> EndWallClass);
};

