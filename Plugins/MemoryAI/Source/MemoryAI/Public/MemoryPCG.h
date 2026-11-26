#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PCGSettings.h"
#include "PCGPoint.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MemoryPCG.generated.h"

class UPCGComponent;
class UPCGGraph;
class UBoxComponent;
class AMemoryAISpawner;
class AForgettingShadow;
class AMemoryFragment;
class ANavigationData;
class UNavigationSystemV1;
struct FCollisionQueryParams;

/** Chapter items use player-certified floors; AI patrols use local navigation. */
UCLASS(BlueprintType, ClassGroup=(Procedural))
class MEMORYAI_API UMemoryRoomPointsSettings : public UPCGSettings
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Sampling",meta=(ClampMin="50")) float StarSpacing=180.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Sampling",meta=(ClampMin="0.1",ClampMax="0.95")) float InteriorRatio=.78f;
    virtual bool UseSeed() const override {return true;}
#if WITH_EDITOR
    virtual FName GetDefaultNodeName() const override {return TEXT("MemoryRoomGroundPoints");}
    virtual FText GetDefaultNodeTitle() const override {return FText::FromString(TEXT("Room Ground Points (Navigation + Clearance)"));}
    virtual EPCGSettingsType GetType() const override {return EPCGSettingsType::Spatial;}
#endif
protected:
    virtual TArray<FPCGPinProperties> InputPinProperties() const override {return {};}
    virtual TArray<FPCGPinProperties> OutputPinProperties() const override;
    virtual FPCGElementPtr CreateElement() const override;
};

/** One on-demand PCG component per generated room; spawned actors are PCG-managed. */
UCLASS(BlueprintType)
class MEMORYAI_API AMemoryRoomPCG : public AActor
{
    GENERATED_BODY()
public:
    AMemoryRoomPCG();
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="PCG") TObjectPtr<UBoxComponent> RoomBounds;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="PCG") TObjectPtr<UPCGComponent> PCGComponent;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="PCG") TObjectPtr<AActor> SourceRoom;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="PCG") TObjectPtr<AMemoryAISpawner> Spawner;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="PCG") int32 TargetStars=0;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="PCG") bool bGenerateShadow=true;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="PCG") bool bGenerateStars=true;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="PCG") bool bSamplingComplete=false;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="PCG") bool bSamplingFailed=false;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="PCG") int32 GraphCompletions=0;
    void Initialize(AMemoryAISpawner* InSpawner,AActor* Room,UBoxComponent* Box,int32 Seed);
    bool SampleGroundPoints(const UMemoryRoomPointsSettings* Settings);
    bool TryAssignChapterPatrol(AForgettingShadow& Shadow);
    void RegisterGeneratedActor(AActor* Actor);
    void RepairShadowIfMissing();
    UPROPERTY(Transient) TObjectPtr<UPCGComponent> ShadowRepairComponent;
    void ReportPopulationStatus(bool bForce=false);
    TArray<FVector> RoutePoints;
    TArray<FVector> PatrolPathPoints;
    FVector DoorPatrolPoint=FVector::ZeroVector;
    FVector DoorPatrolOutward=FVector::ZeroVector;
    TArray<FPCGPoint> StarPoints;
    TArray<FPCGPoint> ShadowPoints;
private:
    bool SampleChapterGroundPoints(const UMemoryRoomPointsSettings& Settings);
    bool SampleDoorPatrol(const AForgettingShadow& Shadow, UNavigationSystemV1* Navigation,const ANavigationData* NavData,
        const FCollisionQueryParams& GroundQuery);
    UFUNCTION() void OnGraphGenerated(UPCGComponent* Component);
    FRandomStream Random;
    double NextSampleTime=0;
    double SamplingStartedAt=0;
    double NextPopulationHeartbeat=0;
    FName SamplingPhase=TEXT("WaitingNavigation");
    bool bReachableAnchor=false;
    TArray<FVector> CandidateRoute;
    TArray<FVector> CandidatePatrolPath;
    int32 CandidateRouteTries=0;
    int32 CandidatePathLeg=0;
    int32 RouteAttempts=0;
    int32 ItemAttempts=0;
    int32 PathQueries=0;
    TArray<TWeakObjectPtr<AActor>> GeneratedActors;
};

UCLASS()
class MEMORYAI_API UMemoryPCGSetup : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable,Category="Memory PCG|Editor") static FString ConfigureGraph(UPCGGraph* Graph,TSubclassOf<AForgettingShadow> ShadowClass,TSubclassOf<AMemoryFragment> FragmentClass);
    UFUNCTION(BlueprintCallable,Category="Memory PCG|Editor") static FString ConfigurePopulationGraphs(UPCGGraph* RootGraph,UPCGGraph* ItemsGraph,UPCGGraph* ShadowGraph,TSubclassOf<AForgettingShadow> ShadowClass,TSubclassOf<AMemoryFragment> FragmentClass);
    UFUNCTION(BlueprintCallable,Category="Memory PCG|Editor") static int32 MigrateStarSpawnSettings(UPCGGraph* Graph);
};
