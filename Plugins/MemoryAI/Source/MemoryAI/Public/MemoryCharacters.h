#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/Actor.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MemoryCharacters.generated.h"

class UMemoryShadowEchoComponent;
class UNavigationSystemV1;
class UAnimationAsset;
class AMemoryFragment;
class AMemoryRoomPCG;
class AMemoryChapterPCG;
class UPCGGraph;
class UStaticMesh;
class UStaticMeshComponent;
class UNiagaraSystem;
class UNiagaraComponent;
class UMemoryPlayerInventory;
class UBehaviorTree;
class UProceduralMeshComponent;
class UTextRenderComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UAudioComponent;
class UAnimSequence;
class AAIController;

UENUM(BlueprintType)
enum class EMemoryShadowContactPhase : uint8 { Active, Blackout, Smoke, Hidden };

UENUM(BlueprintType)
enum class EMemoryShadowState : uint8 { Patrol=0, Chase=1, Search=2, Suspicion=3, Return=4 };

// Runtime-only inspectable route payload used by the V1.3 Blackboard object key.
UCLASS(BlueprintType)
class MEMORYAI_API UMemoryPatrolRouteData : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Patrol") TArray<FVector> Points;
};

UCLASS(Blueprintable)
class MEMORYAI_API AMemorySpirit : public ACharacter
{
    GENERATED_BODY()
public:
    AMemorySpirit();
    bool RequestSpiritMove(const FVector& Goal,float AcceptanceRadius);
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Appearance") TObjectPtr<USkeletalMeshComponent> SpiritVisual;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance") float VisualHeight=150.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance") float HoverAmplitude=9.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance") float HoverFrequency=1.8f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance") float HoverOffset=28.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance|Animation") TObjectPtr<UAnimationAsset> IdleAnimation;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance|Animation") TObjectPtr<UAnimationAsset> MoveAnimation;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance|Animation") TObjectPtr<UAnimationAsset> FastMoveAnimation;
protected:
    virtual void UpdateLocomotionAnimation();
    FVector BaseVisualLocation=FVector::ZeroVector;
    float ThinkClock=0.f;
    TWeakObjectPtr<AMemoryChapterPCG> SpiritChapter;
    FVector LastSpiritMoveGoal=FVector::ZeroVector;
    double NextSpiritRouteCheck=0.;
    TWeakObjectPtr<UAnimationAsset> ActiveAnimation;
    bool MoveToward(const FVector& Location, float AcceptanceRadius);
    APawn* Player() const;
};

UCLASS(Blueprintable)
class MEMORYAI_API AForgettingShadow : public AMemorySpirit
{
    GENERATED_BODY()
public:
    AForgettingShadow();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance") TObjectPtr<UStaticMesh> EyesMesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Appearance") TObjectPtr<UStaticMeshComponent> GhostEyes;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance", meta=(ClampMin="1",ClampMax="1.5")) float VisualScaleV13=1.25f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Perception") float DetectionDistance=500.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Perception") float FieldOfViewDegrees=45.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Perception") float LoseTargetDistance=1000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Perception") float LoseSightSeconds=.8f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Perception") float AwarenessFillSeconds=.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Perception") float SearchSeconds=.55f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement") float PatrolRadius=1500.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement") float PatrolSpeed=135.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement") float ChaseSpeed=315.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement") float MaxRouteChaseDistance=1000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement") float BirthSafeRadius=500.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory AI") TObjectPtr<UBehaviorTree> BehaviorAsset;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="State") EMemoryShadowState State=EMemoryShadowState::Patrol;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="State") float Awareness=0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="State") bool bPatrolReady=false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="State") bool bTutorialDemonstrator=false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="State") bool bStoryMode=false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="State") bool bExtendedStay=false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="State") TObjectPtr<APawn> TargetPlayer;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="State") TObjectPtr<AActor> AssignedRoom;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Patrol") TArray<FVector> PatrolRoute;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Patrol") FVector BirthLocation=FVector::ZeroVector;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Patrol") FVector LastSeenLocation=FVector::ZeroVector;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Appearance") TObjectPtr<UProceduralMeshComponent> SightCone;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Appearance") TObjectPtr<UProceduralMeshComponent> ShadowBillboard;
    // Canonical approved PNG is 1132x1389; async texture builds may report 64x64 at BeginPlay.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance", meta=(ClampMin="0.1",ClampMax="3.0")) float ShadowBillboardAspectRatio=1132.f/1389.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Appearance") TObjectPtr<UTextRenderComponent> StateSymbol;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Appearance") TObjectPtr<UStaticMeshComponent> AwarenessBar;
    UFUNCTION(BlueprintCallable, CallInEditor, Category="Memory AI|PCG") void InitializeFromPCG();
    // Birth is the player entry/safe-zone center, not this ghost's spawn.
    UFUNCTION(BlueprintCallable, Category="Memory AI|PCG") void ConfigurePCGPatrol(const TArray<FVector>& Route,FVector Birth,bool bHoldUntilReady=true);
    UFUNCTION(BlueprintCallable, Category="Memory AI|PCG") void ActivatePCGPatrol();
    void ApplyChapterPatrol(const AMemoryRoomPCG& Room);
    UFUNCTION(BlueprintCallable, Category="Memory AI") void ConfigureV13Phase(int32 Chapter,float PlayerRunSpeed=420.f,bool bInStoryMode=false);
    UFUNCTION(BlueprintCallable, Category="Memory AI") void SetExtendedStay(bool bExtended);
    UFUNCTION(BlueprintPure, Category="Perception") bool CanSeePlayer(APawn* Candidate,bool bAcquiring=true) const;
    bool HasPlayerInSight() const {return bPatrolReady && bVisible && ContactPhase==EMemoryShadowContactPhase::Active;}
    UFUNCTION(BlueprintCallable, Category="AI") void ReturnToPatrol();
    UFUNCTION(BlueprintCallable, Category="AI") void UpdateAwareness(APawn* Candidate,float Now);
    // Only the BT perception service calls SenseV13. Tick never chooses a state or goal.
    void SenseV13(float Step);
    EMemoryShadowState SelectV13State() const;
    void EnterV13State(EMemoryShadowState NewState);
    void ExecuteV13State(float Step);
    void StartV13Brain();
    UFUNCTION(BlueprintPure, Category="Memory AI|Debug") UMemoryPatrolRouteData* GetPatrolRouteData() const {return PatrolRouteData;}
    UFUNCTION(BlueprintPure, Category="Memory AI|Debug") int32 GetPatrolIndex() const {return RouteIndex;}
    FVector GetPatrolDoorOutward() const {return PatrolDoorOutward;}
    bool IsPatrolScanningDoor() const {return State==EMemoryShadowState::Patrol && DoorScanUntil>0.;}
    UFUNCTION(BlueprintPure, Category="Memory AI|Debug") FVector GetHomeLocation() const {return PatrolRoute.IsEmpty()?GetActorLocation():PatrolRoute[0];}
    UFUNCTION(BlueprintPure, Category="Memory AI|Debug") float GetSearchElapsed() const;
    UFUNCTION(BlueprintPure, Category="Memory AI|Debug") float GetReturnCooldown() const;
    UFUNCTION(BlueprintPure, Category="Memory AI|Debug") FVector GetInvestigationLocation() const {return InvestigationLocation;}
    bool IsActivelyChasing() const;
    UFUNCTION(BlueprintCallable, Category="Movement|Jump") bool TryObstacleJump(FVector Goal,bool bStalled=false);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement|Jump") bool bEnableObstacleJump=false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement|Jump") float MaxObstacleHeight=45.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement|Jump") float MaxJumpDistance=150.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement|Jump") float ObstacleJumpSpeed=350.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Movement|Jump") int32 ObstacleJumps=0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contact") TObjectPtr<UNiagaraSystem> DisappearSmoke;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Contact") bool bDissipating=false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Contact") bool bContactTriggered=false;
    UFUNCTION(BlueprintCallable, Category="Contact") bool TryTouchPlayer(APawn* Candidate);
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Contact") EMemoryShadowContactPhase ContactPhase=EMemoryShadowContactPhase::Active;
    UProceduralMeshComponent* GetContactVapor() const;
    void ForceV13Return();
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    void UpdateLocomotionAnimation() override;
    float PreviousVisualYaw=0.f;
    double ResumeWalkingPoseAt=0.;
    void UpdateV13Visuals(float DeltaSeconds);
    void InitializeShadowAppearance();
    void UpdateShadowBillboard();
    bool bPaperBillboard=false;
    void RefreshPatrolRouteSnapshot();
    void ResetPatrolPause();
    void TickPatrolRoute(AAIController& AI,double Now);
    void RequestPatrolMove(AAIController& AI,double Now);
    FVector PatrolDoorOutward=FVector::ZeroVector;
    TOptional<ECollisionResponse> PendingPatrolPawnResponse;
    double DoorScanUntil=0.;
    double NextPatrolMoveAt=0.;
    double PatrolProgressAt=-1.;
    FVector PatrolProgressLocation=FVector::ZeroVector;
    int32 BlockedPatrolPoints=0;
    UPROPERTY(Transient) TObjectPtr<UMemoryPatrolRouteData> PatrolRouteData;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ConeMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ConeOutlineMaterial;
    float LastClippedYaw=0.f;
    void UpdateRunningFootstep(APawn* Candidate, double Now);
    bool MoveToClue(const FVector& Goal, float Radius, double Now);
    FVector InvestigationLocation=FVector::ZeroVector;
    FVector SearchDirection=FVector::ForwardVector;
    FVector LastMovementGoal=FVector::ZeroVector;
    double VisibleSince=-1.;
    double ChaseDeadline=0.;
    double LastCheckedFootstep=-1.;
    double NextLegacyFootstep=0.;
    double InvestigationDeadline=0.;
    double InvestigationLookUntil=0.;
    double NextClueMove=0.;
    double LastSeenTime=-100;
    double SearchUntil=0;
    double ReturnUntil=0;
    void UpdateShadowTrail();
    void UpdateShadowEcho(double Now, bool bMoving, float Visibility);
    void ClearShadowEchoes();
    struct FShadowTrailParticle
    {
        FVector Origin, Drift, Direction;
        double BornAt;
        float Lifetime, Width, Length;
        bool bStreak;
    };
    UPROPERTY() TObjectPtr<UMaterialInterface> ShadowTrailMaterial;
    UPROPERTY() TObjectPtr<UMaterialInterface> ShadowEchoMaterial;
    TWeakObjectPtr<UProceduralMeshComponent> ShadowTrail;
    struct FShadowEchoPose
    {
        TWeakObjectPtr<UMemoryShadowEchoComponent> Mesh;
        TWeakObjectPtr<UMaterialInstanceDynamic> FadeMaterial;
        double CapturedAt=-1.;
        FVector Position=FVector::ZeroVector;
    };
    static constexpr int32 ShadowEchoCount=4;
    FShadowEchoPose ShadowEchoes[ShadowEchoCount];
    int32 NextShadowEcho=0;
    TArray<FShadowTrailParticle> ShadowTrailParticles;
    FVector LastTrailPosition=FVector::ZeroVector;
    double LastTrailUpdate=-1.;
    double NextTrailEmission=0.;
    double LastEchoAt=-1.;
    FVector LastEchoPosition=FVector::ZeroVector;
    int32 TrailEmissionIndex=0;
    void StartContactVapor();
    void UpdateContactVapor(double Now);
    void ClearContactVapor();
    TWeakObjectPtr<UProceduralMeshComponent> ContactVapor;
    double VaporStartedAt=0.;
    void TickShadowContact();
    void BeginContactSmoke();
    bool FindContactHome(FVector& Center) const;
    TWeakObjectPtr<UNiagaraComponent> ContactSmoke;
    TWeakObjectPtr<UMemoryPlayerInventory> ContactInventory;
    TArray<TPair<TWeakObjectPtr<UMaterialInstanceDynamic>,float>> ContactDissolveMaterials;
    bool bEyesBeforeDissolve=false;
    double ContactPhaseAt=0.;
    double ContactRespawnAt=0.;
    double ContactViewClearedAt=-1.;
    double ContactUntil=0;
    float VisualClock=0;
    float BaseV13Range=500;
    float BaseV13Chase=315;
    int32 RouteIndex=0;
    bool bVisible=false;
    bool bInvestigatingNoise=false;
    bool bChaseConfirmed=false;
    bool bReturnRequired=false;
    bool bSearchRequired=false;
};

UCLASS(Blueprintable)
class MEMORYAI_API ATuanziCompanion : public AMemorySpirit
{
    GENERATED_BODY()
public:
    ATuanziCompanion();
    AMemoryFragment* GetWaitingMemoryItem() const;
    bool IsCatchingUpToPlayer() const {return bCatchingUp;}
    bool IsItemMeowActive() const;
    float GetItemMeowDuration() const;
    void SetItemMeowEffectsVolume(float Volume);
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Follow") float FollowDistance=400.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Follow") float FollowSideOffset=90.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Follow") float FollowSpeed=260.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Follow") float CatchUpSpeed=420.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Follow") TObjectPtr<APawn> FollowingPlayer;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Guidance") float MemoryDetectionRadius=20000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Guidance") float MemoryOrbitRadius=100.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Guidance") float MemoryOrbitDegreesPerSecond=0.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory Guidance") TObjectPtr<AMemoryFragment> GuidedFragment;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory Guidance") bool bOrbitingMemory=false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory Guidance") int32 GuidanceSelections=0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory Guidance") bool bWaitingForPlayer=false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory Guidance") bool bDangerWaiting=false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory Guidance") FVector LeadGoal=FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Guidance") float CallCooldownSeconds=30.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Guidance") float LeadDistanceScale=1.f;
    UFUNCTION(BlueprintCallable, Category="Memory Guidance") void ForceGuideNext();
    void SearchForNearestChapterItem();
    void TickTutorialGuide(float Step,bool bMoved,bool bCue=false);
    bool PlayRecallCue();
    void BeginPlayerSummon(APawn* PlayerPawn, bool bPlayCue=true);
    void EndPlayerSummon(APawn* PlayerPawn);
    bool IsBesidePlayer(const APawn* PlayerPawn) const;
    bool IsPlayerSummonHeld() const { return bPlayerSummonHeld; }
    bool TeleportInFrontOf(APawn* PlayerPawn);
    UFUNCTION(BlueprintCallable, Category="Memory Guidance") bool CallTuanzi();
    UFUNCTION(BlueprintPure, Category="Memory Guidance") float GetCallCooldownRemaining() const;
    UFUNCTION(BlueprintPure, Category="Memory Guidance") bool IsReturningToPlayer() const { return bReturningToPlayer; }
    UFUNCTION(BlueprintCallable, Category="Memory Guidance") bool UpdateMemoryGuidance(APawn* PlayerPawn,float StepSeconds);
    bool IsSettlingAfterRecall() const;
private:
    bool MoveToRecallPoint(APawn* Pawn);
    bool UpdateRecall(APawn* Pawn);
    void ResetRecallGuidance();
    void WaitBesideTarget(AActor* Target);
    bool UpdateCatchUp(APawn* PlayerPawn);
    bool GuideToChapterItem(APawn* PlayerPawn);
    bool bSearchNearestChapterItem=false;
    void SetWaitingMemoryItem(AMemoryFragment* Item);
    UFUNCTION() void WaitingItemDestroyed(AActor* Item);
    UPROPERTY(VisibleAnywhere,Category="Memory Guidance") TObjectPtr<UAudioComponent> ItemMeow;
    TWeakObjectPtr<AMemoryFragment> WaitingMemoryItem;
    TOptional<FVector> ItemSeat;
    TWeakObjectPtr<AMemoryFragment> FailedItem;
    double RetryFailedItemAt=0.;
    FVector LastCatchUpGoal=FVector::ZeroVector;
    bool bCatchingUp=false;
    void UpdateFootprints(float Step);
    TWeakObjectPtr<AActor> GuidanceRoom;
    double OrbitUntil=0.;
    void PlayBell(bool bDouble=false);
    struct FPawMark {TWeakObjectPtr<UStaticMeshComponent> Mesh; double Created=0;};
    TArray<FPawMark> PawMarks;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> RimLight;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Bell;
    double CallReadyAt=0;
    double NextBellAt=0;
    bool bReturningToPlayer=false;
    bool bPlayerSummonHeld=false;
    double NextRecallRequestAt=0.;
    FVector RecallGoal=FVector::ZeroVector;
    FVector RecallPlayerLocation=FVector::ZeroVector;
    double RecallPauseUntil=0.;
    double LastPawAt=0;
    FVector LastPaw=FVector::ZeroVector;
};

UCLASS(Blueprintable)
class MEMORYAI_API AMemoryAISpawner : public AActor
{
    GENERATED_BODY()
public:
    AMemoryAISpawner();
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory AI") TSubclassOf<AForgettingShadow> ShadowClass;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory AI") TSubclassOf<ATuanziCompanion> CompanionClass;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory AI") bool bSpawnShadow=true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory AI") bool bSpawnCompanion=true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory AI") bool bOneShadowPerRoom=true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory AI") float InitialDelay=4.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory AI") float ShadowSpawnDistance=1500.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory AI") TObjectPtr<AForgettingShadow> SpawnedShadow;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory AI") TObjectPtr<ATuanziCompanion> SpawnedCompanion;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory AI") TArray<TObjectPtr<AForgettingShadow>> SpawnedRoomShadows;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Memory Items") TSubclassOf<AMemoryFragment> FragmentClass;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Memory Items") bool bSpawnMemoryFragments=true;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Memory Items") int32 MinFragmentsPerRoom=4;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Memory Items") int32 MaxFragmentsPerRoom=7;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory Items") TArray<TObjectPtr<AMemoryFragment>> SpawnedFragments;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Memory Items") int32 MemoryFragmentsGenerated=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="PCG") TObjectPtr<UPCGGraph> RoomPopulationGraph;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="PCG") TArray<TObjectPtr<AMemoryRoomPCG>> RoomPCGActors;
    void RegisterPCGActor(AActor* Actor,AActor* Room);
    bool HasAllChapterShadows() const;
    int32 CountChapterRoomShadows(const AActor* Room) const;
    bool bNarrativePopulation=false;
    int32 NarrativeChapter=0;
    int32 NarrativeDay=1;
    float NarrativeBaseRunSpeed=420.f;
    TWeakObjectPtr<AMemoryChapterPCG> NarrativeLayout;
    FVector NarrativeEntry=FVector::ZeroVector;
    TMap<TWeakObjectPtr<AActor>,int32> NarrativeRoomTargets;
    TMap<TWeakObjectPtr<AActor>,int32> NarrativeShadowTargets;
    TSet<FName> NarrativeDrawnItems;
    void ClearNarrativePopulation();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="V1.3") bool bV13GenerationReady=false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="V1.3") bool bStoryMode=false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="V1.3") bool bExtendedStay=false;
    UFUNCTION(BlueprintCallable, Category="V1.3") void SetV13GenerationReady(bool bReady);
    UFUNCTION(BlueprintCallable, Category="V1.3") void SetV13ExtendedStay(bool bExtended);
private:
    void UpdateRoomPCG();
    float PCGScanClock=0;
    float Elapsed=0;
    float RetryClock=0;
    FVector ValidationCompanionStart=FVector::ZeroVector;
    bool bValidationStarted=false;
    bool bValidationMoved=false;
};

UCLASS()
class MEMORYAI_API UMemoryAISetup : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Memory AI|Editor") static AActor* AddNavigationBounds(FVector Center, FVector Extent);
    UFUNCTION(BlueprintCallable, Category="Memory AI|Validation", meta=(WorldContext="WorldContextObject")) static FString RunLogicChecks(UObject* WorldContextObject);
    UFUNCTION(BlueprintPure, Category="Rooms|Placement") static FTransform RoomSpawnTransform(const FTransform& ExitTransform);
    UFUNCTION(BlueprintPure, Category="Rooms|Placement") static void GetRoomPlacementOverlaps(UPrimitiveComponent* Detector, TArray<UPrimitiveComponent*>& OutOverlappingComponents);
    UFUNCTION(BlueprintCallable, Category="Rooms|Editor") static FString RepairRoomGeneration(UObject* GeneratorObject, const TArray<UObject*>& RoomObjects);
    UFUNCTION(BlueprintCallable, Category="Rooms|Validation", meta=(WorldContext="WorldContextObject")) static FString ValidateGeneratedRooms(UObject* WorldContextObject);
    UFUNCTION(BlueprintCallable, Category="Rooms|Placement") static void RetireBlockedExit(AActor* Generator);
};
