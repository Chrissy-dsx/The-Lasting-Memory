#include "MemoryCharacters.h"
#include "MemorySpiritMovement.h"
#include "MemoryItems.h"
#include "MemoryPlayer.h"
#include "MemoryBehaviorTree.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Texture2D.h"
#include "TimerManager.h"
#include "MemoryNarrative.h"
#include "MemoryChapterPCG.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "ProceduralMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWaveProcedural.h"
#include "Sound/SoundAttenuation.h"
#include "Components/AudioComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimationAsset.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Modules/ModuleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/UnrealType.h"
#if WITH_EDITOR
#include "Editor.h"
#include "ActorFactories/ActorFactory.h"
#include "AssetRegistry/AssetData.h"
#include "Builders/CubeBuilder.h"
#include "Model.h"
#include "Engine/Polys.h"
#include "Components/BrushComponent.h"
#endif
void TickMemoryItemsValidation(UWorld* World);
void TickGroundContactValidation(UWorld* World);
class FMemoryAIModule : public FDefaultModuleImpl
{
    FDelegateHandle ValidationHandle;
public:
    virtual void StartupModule() override
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("NPCGroundContactValidate")))
        {
            ValidationHandle=FWorldDelegates::OnWorldPostActorTick.AddLambda([](UWorld* W,ELevelTick,float){if(W && W->IsGameWorld())TickGroundContactValidation(W);});
            return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("MemoryItemsValidate")))
        {
            ValidationHandle=FWorldDelegates::OnWorldPostActorTick.AddLambda([](UWorld* W,ELevelTick,float){if(W && W->IsGameWorld())TickMemoryItemsValidation(W);});
            return;
        }
        if(!FParse::Param(FCommandLine::Get(),TEXT("RoomGenerationValidate")))return;
        ValidationHandle=FWorldDelegates::OnWorldPostActorTick.AddLambda([](UWorld* W,ELevelTick,float)
        {
            if(!W || !W->IsGameWorld() || W->TimeSeconds<2)return;
            bool Complete=false;
            for(TActorIterator<AActor> It(W);It;++It)if(It->GetClass()->GetName().StartsWith(TEXT("GENERATER_C")))
                if(FBoolProperty* P=FindFProperty<FBoolProperty>(It->GetClass(),TEXT("complete")))Complete=P->GetPropertyValue_InContainer(*It);
            if(Complete)
            {
                UE_LOG(LogTemp,Display,TEXT("ROOM_GENERATION_RUNTIME_RESULT complete=1 %s"),*UMemoryAISetup::ValidateGeneratedRooms(W));
                FPlatformMisc::RequestExit(false);
            }
        });
    }
    virtual void ShutdownModule() override{if(ValidationHandle.IsValid())FWorldDelegates::OnWorldPostActorTick.Remove(ValidationHandle);}
};
IMPLEMENT_MODULE(FMemoryAIModule, MemoryAI)

AMemorySpirit::AMemorySpirit()
{
    PrimaryActorTick.bCanEverTick=true;
    AIControllerClass=AAIController::StaticClass();
    AutoPossessAI=EAutoPossessAI::PlacedInWorldOrSpawned;
    bUseControllerRotationYaw=false;
    GetCapsuleComponent()->InitCapsuleSize(26.f,70.f);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
    GetCharacterMovement()->bOrientRotationToMovement=true;
    GetCharacterMovement()->RotationRate=FRotator(0,220,0);
    GetCharacterMovement()->bUseRVOAvoidance=true;
    GetCharacterMovement()->AvoidanceConsiderationRadius=300;
    GetCharacterMovement()->MaxStepHeight=45;
    GetMesh()->SetVisibility(false);
    SpiritVisual=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SpiritVisual"));
    SpiritVisual->SetupAttachment(GetRootComponent());
    SpiritVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SpiritVisual->SetCanEverAffectNavigation(false);
    SpiritVisual->SetRelativeRotation(FRotator(0,-90,0));
}
void AMemorySpirit::BeginPlay()
{
    Super::BeginPlay();
    UCapsuleComponent* Body=GetCapsuleComponent();
    Body->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
    for(TActorIterator<AMemoryChapterPCG> It(GetWorld());It;++It)
    {
        if(!It->bReady || It->bFailed || It->IsActorBeingDestroyed())continue;
        SpiritChapter=*It;
        Body->SetCollisionObjectType(MemorySpiritMovement::Channel);
        Body->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
        Body->SetCollisionResponseToChannel(MemorySpiritMovement::Channel,ECR_Ignore);
        GetCharacterMovement()->SetAvoidanceEnabled(false);
        break;
    }
    if (USkeletalMesh* VisualMesh=SpiritVisual->GetSkeletalMeshAsset())
    {
        const FBoxSphereBounds B=VisualMesh->GetBounds();
        const float Scale=VisualHeight/FMath::Max(1.f,B.BoxExtent.Z*2.f);
        SpiritVisual->SetRelativeScale3D(FVector(Scale));
        BaseVisualLocation=FVector(0,0,-GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+HoverOffset-(B.Origin.Z-B.BoxExtent.Z)*Scale);
    }
    SpiritVisual->SetRelativeLocation(BaseVisualLocation);
}
void AMemorySpirit::Tick(float Dt)
{
    Super::Tick(Dt);
    SpiritVisual->SetRelativeLocation(BaseVisualLocation+FVector(0,0,FMath::Sin(GetWorld()->TimeSeconds*HoverFrequency)*HoverAmplitude));
    UpdateLocomotionAnimation();
}

void AMemorySpirit::UpdateLocomotionAnimation()
{
    const auto* GuidanceCat=Cast<ATuanziCompanion>(this);
    if(MoveAnimation && !(GuidanceCat && (GuidanceCat->bOrbitingMemory || GuidanceCat->bDangerWaiting || GuidanceCat->IsSettlingAfterRecall())))
    {
        const bool Moving=GetVelocity().SizeSquared2D()>25.f;
        const AForgettingShadow* Shadow=Cast<AForgettingShadow>(this);
        const ATuanziCompanion* Cat=Cast<ATuanziCompanion>(this);
        const bool Fast=(Shadow && Shadow->State==EMemoryShadowState::Chase) || (Cat && GetVelocity().Size2D()>Cat->FollowSpeed*1.15f);
        UAnimationAsset* Desired=Moving?((Fast && FastMoveAnimation)?FastMoveAnimation.Get():MoveAnimation.Get()):IdleAnimation.Get();
        if(!Desired)Desired=MoveAnimation;
        if(ActiveAnimation.Get()!=Desired){SpiritVisual->PlayAnimation(Desired,true);ActiveAnimation=Desired;}
        SpiritVisual->SetPlayRate((Moving || IdleAnimation)?1.f:0.f);
    }
}
APawn* AMemorySpirit::Player() const {return UGameplayStatics::GetPlayerPawn(this,0);}
bool AMemorySpirit::MoveToward(const FVector& Goal,float Radius)
{
    return RequestSpiritMove(Goal,Radius);
}
namespace
{
void SetSignalTint(UMaterialInstanceDynamic* Material,const FLinearColor& Color,float Opacity)
{
    if(Material){Material->SetVectorParameterValue(TEXT("Tint"),Color);Material->SetScalarParameterValue(TEXT("Opacity"),Opacity);}
}
USoundWaveProcedural* MakeTuanziBellSound(UObject* Owner)
{
    auto* Wave=NewObject<USoundWaveProcedural>(Owner);Wave->SetSampleRate(22050);Wave->NumChannels=1;
    constexpr float Seconds=.28f;Wave->Duration=Seconds;Wave->bLooping=false;
    TArray<int16> PCM;PCM.SetNum(static_cast<int32>(22050*Seconds));
    for(int32 I=0;I<PCM.Num();++I)
    {
        const float T=I/22050.f;
        const float Value=(.11f*FMath::Sin(2*PI*1750*T)+.035f*FMath::Sin(2*PI*2880*T))*FMath::Exp(-14*T);
        PCM[I]=static_cast<int16>(FMath::Clamp(Value,-1.f,1.f)*32767);
    }
    Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*sizeof(int16));return Wave;
}
USoundAttenuation* AIAttenuation(UObject* Owner,float Radius)
{
    auto* Att=NewObject<USoundAttenuation>(Owner);Att->Attenuation.bAttenuate=true;Att->Attenuation.bSpatialize=true;
    Att->Attenuation.AttenuationShape=EAttenuationShape::Sphere;Att->Attenuation.AttenuationShapeExtents=FVector(100);
    Att->Attenuation.FalloffDistance=Radius;return Att;
}
}
AForgettingShadow::AForgettingShadow()
{
    // Chapter PCG already tested world geometry. Touching an ignored prop at BeginPlay
    // must not let the default APawn spawn policy silently drop a room's only shadow.
    SpawnCollisionHandlingMethod=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    VisualHeight=150;AIControllerClass=AMemoryShadowController::StaticClass();Tags.Add(TEXT("ForgettingShadow"));
    GhostEyes=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GhostEyes"));GhostEyes->SetupAttachment(SpiritVisual,TEXT("eyes"));
    GhostEyes->SetCollisionEnabled(ECollisionEnabled::NoCollision);GhostEyes->SetCanEverAffectNavigation(false);GhostEyes->SetCastShadow(false);
    SightCone=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("V13WallClippedSightCone"));SightCone->SetupAttachment(GetRootComponent());
    SightCone->SetCollisionEnabled(ECollisionEnabled::NoCollision);SightCone->SetCanEverAffectNavigation(false);SightCone->SetCastShadow(false);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> TrailSurface(
        TEXT("/Game/WJYcomponent/MemoryAI/SHADOW_OF_FORGETTING/BodyMist/M_ShadowSoulMoteSurface.M_ShadowSoulMoteSurface"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> EchoSurface(
        TEXT("/Game/WJYcomponent/MemoryAI/SHADOW_OF_FORGETTING/BodyMist/MI_GhostOpenSeams.MI_GhostOpenSeams"));
    ShadowTrailMaterial=TrailSurface.Object;
    ShadowEchoMaterial=EchoSurface.Object;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Signal(TEXT("/Game/WJYcomponent/AI/M_V13_AISignal.M_V13_AISignal"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> SightSurface(TEXT("/Game/WJYcomponent/AI/M_ShadowSightRange.M_ShadowSightRange"));
    if(SightSurface.Succeeded())SightCone->SetMaterial(0,SightSurface.Object);
    ShadowBillboard=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("V13CameraFacingPaperShadow"));ShadowBillboard->SetupAttachment(GetRootComponent());
    ShadowBillboard->SetCollisionEnabled(ECollisionEnabled::NoCollision);ShadowBillboard->SetCanEverAffectNavigation(false);ShadowBillboard->SetCastShadow(false);ShadowBillboard->SetVisibility(false);
    StateSymbol=CreateDefaultSubobject<UTextRenderComponent>(TEXT("V13StateSymbol"));StateSymbol->SetupAttachment(GetRootComponent());
    StateSymbol->SetCollisionEnabled(ECollisionEnabled::NoCollision);StateSymbol->SetHorizontalAlignment(EHTA_Center);StateSymbol->SetWorldSize(33);StateSymbol->SetCastShadow(false);
    AwarenessBar=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("V13AwarenessBar"));AwarenessBar->SetupAttachment(GetRootComponent());
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));AwarenessBar->SetStaticMesh(Cube.Object);
    if(Signal.Succeeded())AwarenessBar->SetMaterial(0,Signal.Object);
    AwarenessBar->SetCollisionEnabled(ECollisionEnabled::NoCollision);AwarenessBar->SetCanEverAffectNavigation(false);AwarenessBar->SetCastShadow(false);
}
void AForgettingShadow::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);GhostEyes->SetStaticMesh(EyesMesh);GhostEyes->SetVisibility(EyesMesh && SpiritVisual->DoesSocketExist(TEXT("eyes")));
}
void AForgettingShadow::BeginPlay()
{
    // Visual growth is isolated from the original 26 x 70 capsule and nav agent.
    VisualHeight*=1.2f*FMath::Clamp(VisualScaleV13,1.2f,1.3f);bEnableObstacleJump=false;
    GetCharacterMovement()->bOrientRotationToMovement=false;GetCharacterMovement()->bUseControllerDesiredRotation=true;
    bUseControllerRotationPitch=false;
    bUseControllerRotationRoll=false;
    HoverAmplitude=0.f;
    PreviousVisualYaw=GetActorRotation().Yaw;
    Super::BeginPlay();
    if(IdleAnimation)
    {
        SpiritVisual->PlayAnimation(IdleAnimation,true);
        SpiritVisual->SetPosition(0.f,false);
        ActiveAnimation=IdleAnimation;
    }
    SpiritVisual->bPauseAnims=true;
    GhostEyes->SetStaticMesh(EyesMesh);GhostEyes->SetVisibility(EyesMesh && SpiritVisual->DoesSocketExist(TEXT("eyes")));
    BirthLocation=Player()?Player()->GetActorLocation():GetActorLocation()-FVector(1000,0,0);
    LastSeenLocation=GetActorLocation();PatrolRoute={GetActorLocation()};RefreshPatrolRouteSnapshot();
    if(auto* Material=SightCone->GetMaterial(0))
    {
        ConeMaterial=UMaterialInstanceDynamic::Create(Material,this);SightCone->SetMaterial(0,ConeMaterial);
        ConeOutlineMaterial=UMaterialInstanceDynamic::Create(Material,this);SightCone->SetMaterial(1,ConeOutlineMaterial);
        if(auto* BadgeMaterial=AwarenessBar->GetMaterial(0))
            AwarenessBar->SetMaterial(0,UMaterialInstanceDynamic::Create(BadgeMaterial,this));
    }
    else {UE_LOG(LogTemp,Error,TEXT("MEMORY_V13_SIGNAL_MATERIAL_MISSING"));SightCone->SetVisibility(false);}
    InitializeShadowAppearance();ConfigureV13Phase(1);StartV13Brain();
}
void AForgettingShadow::UpdateLocomotionAnimation()
{
    const float Yaw=GetActorRotation().Yaw;
    const float YawStep=FMath::Abs(FMath::FindDeltaAngleDegrees(PreviousVisualYaw,Yaw));
    PreviousVisualYaw=Yaw;
    const AController* ControllerNow=GetController();
    const bool PivotPending=ControllerNow && FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw,ControllerNow->GetControlRotation().Yaw))>1.f;
    const double Now=GetWorld()->GetTimeSeconds();
    if(YawStep>.01f || PivotPending)
    {
        // Carry the draped cloth through the same yaw without adding rotational inertia.
        SpiritVisual->ForceClothNextUpdateTeleport();
        ResumeWalkingPoseAt=Now+.10;
    }

    // Carry the current pose through a pivot. Switching to idle here lifts the shoulders.
    const bool HoldPose=GetVelocity().SizeSquared2D()<=25.f || Now<ResumeWalkingPoseAt;
    SpiritVisual->bPauseAnims=HoldPose;
    if(!HoldPose)
        Super::UpdateLocomotionAnimation();
}

void AForgettingShadow::InitializeShadowAppearance()
{
    if(SpiritVisual->GetSkeletalMeshAsset())
    {
        // The eyes of SKM_Ghost face mesh +Y. Actor +X is the perception axis.
        SpiritVisual->SetRelativeRotation(FRotator(0,-90.f,0));
        SpiritVisual->SetVisibility(true);
        GhostEyes->SetVisibility(EyesMesh && SpiritVisual->DoesSocketExist(TEXT("eyes")));
        ShadowBillboard->SetVisibility(false);
        return;
    }
    // A meshless subclass can still use the original image facing actor +X.
    auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/WJYcomponent/Narrative/V13/Materials/M_ShadowBillboard.M_ShadowBillboard"),nullptr,LOAD_NoWarn);
    auto* Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/WJYcomponent/Narrative/V13/Art/T_ShadowBillboard.T_ShadowBillboard"),nullptr,LOAD_NoWarn);
    if(!Material || !Texture)return;
    const float Height=VisualHeight;
    const float Width=Height*FMath::Max(.1f,ShadowBillboardAspectRatio);
    const TArray<FVector> Vertices={FVector(0,-Width*.5f,-Height*.5f),FVector(0,Width*.5f,-Height*.5f),FVector(0,Width*.5f,Height*.5f),FVector(0,-Width*.5f,Height*.5f)};
    const TArray<int32> Triangles={0,1,2,0,2,3};
    const TArray<FVector> Normals={FVector::ForwardVector,FVector::ForwardVector,FVector::ForwardVector,FVector::ForwardVector};
    // Viewed from +X, local +Y is screen-left, so U increases toward -Y.
    const TArray<FVector2D> UV={FVector2D(1,1),FVector2D(0,1),FVector2D(0,0),FVector2D(1,0)};
    const TArray<FLinearColor> Colors={FLinearColor::White,FLinearColor::White,FLinearColor::White,FLinearColor::White};
    const TArray<FProcMeshTangent> Tangents={FProcMeshTangent(0,-1,0),FProcMeshTangent(0,-1,0),FProcMeshTangent(0,-1,0),FProcMeshTangent(0,-1,0)};
    ShadowBillboard->CreateMeshSection_LinearColor(0,Vertices,Triangles,Normals,UV,Colors,Tangents,false);
    ShadowBillboard->SetMaterial(0,Material);ShadowBillboard->SetVisibility(true);bPaperBillboard=true;
    SpiritVisual->SetVisibility(false,true);GhostEyes->SetVisibility(false);UpdateShadowBillboard();
    UE_LOG(LogTemp,Display,TEXT("V13_SHADOW_PAPER_BILLBOARD height=%.1f width=%.1f capsule=%.1fx%.1f"),Height,Width,GetCapsuleComponent()->GetScaledCapsuleRadius(),GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}
void AForgettingShadow::UpdateShadowBillboard()
{
    if(!bPaperBillboard || !ShadowBillboard)return;
    const FVector Foot=GetActorLocation()-FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    const FVector Center=Foot+FVector(0,0,HoverOffset+VisualHeight*.5f+FMath::Sin(GetWorld()->TimeSeconds*HoverFrequency)*HoverAmplitude);
    ShadowBillboard->SetWorldLocationAndRotation(Center,GetActorRotation());
}
void AForgettingShadow::StartV13Brain()
{
    if(!Cast<AMemoryShadowController>(GetController()))
    {
        if(auto* Existing=Cast<AAIController>(GetController())){Existing->UnPossess();Existing->Destroy();}
        AIControllerClass=AMemoryShadowController::StaticClass();SpawnDefaultController();
    }
    if(auto* AI=Cast<AMemoryShadowController>(GetController()))AI->StartShadowTree();
}

void AForgettingShadow::ResetPatrolPause()
{
    DoorScanUntil=0.;
    NextPatrolMoveAt=0.;
    PatrolProgressAt=-1.;
    BlockedPatrolPoints=0;
}

void AForgettingShadow::RequestPatrolMove(AAIController& AI,double Now)
{
    constexpr double StallSeconds=2.5;
    const FVector Position=GetActorLocation();
    if(PatrolProgressAt<0. || FVector::DistSquared2D(Position,PatrolProgressLocation)>=FMath::Square(35.))
    {
        PatrolProgressAt=Now;
        PatrolProgressLocation=Position;
        BlockedPatrolPoints=0;
    }
    if(Now-PatrolProgressAt>=StallSeconds)
    {
        AI.StopMovement();
        const int32 BlockedIndex=RouteIndex;
        RouteIndex=(RouteIndex+1)%PatrolRoute.Num();
        PatrolProgressAt=Now;
        PatrolProgressLocation=Position;
        NextPatrolMoveAt=0.;
        UE_LOG(LogTemp,Display,TEXT("MEMORY_SHADOW_PATROL_RECOVERY shadow=%s room=%s state=%d blocked=%d next=%d"),
            *GetName(),*GetNameSafe(AssignedRoom),static_cast<int32>(State),BlockedIndex,RouteIndex);
        if(++BlockedPatrolPoints>=PatrolRoute.Num())
        {
            // Only relocate after every point fails, using the same grounded checks as a respawn.
            FVector SafeLocation;
            const APawn* PlayerPawn=Player();
            if(FindContactHome(SafeLocation) &&
                (!PlayerPawn || FVector::Dist2D(SafeLocation,PlayerPawn->GetActorLocation())>350.) &&
                TeleportTo(SafeLocation,GetActorRotation()))
            {
                PatrolProgressLocation=GetActorLocation();
                BlockedPatrolPoints=0;
            }
        }
    }
    if(Now<NextPatrolMoveAt || AI.GetMoveStatus()!=EPathFollowingStatus::Idle)return;
    NextPatrolMoveAt=Now+.25;
    RequestSpiritMove(PatrolRoute[RouteIndex],40.f);
}

void AForgettingShadow::TickPatrolRoute(AAIController& AI,double Now)
{
    constexpr double DoorWatchSeconds=.5;
    constexpr float ArrivalRadius=55.f;
    const FVector Goal=PatrolRoute[RouteIndex];
    const FVector Position=GetActorLocation();
    if(DoorScanUntil>0.)
    {
        if(Now<DoorScanUntil)
        {
            const double Progress=1.-(DoorScanUntil-Now)/DoorWatchSeconds;
            const double Sweep=FMath::Lerp(-24.,24.,Progress);
            const FVector Look=PatrolDoorOutward.RotateAngleAxis(Sweep,FVector::UpVector);
            AI.SetFocalPoint(Position+Look*500.);
            return;
        }
        ResetPatrolPause();
        RouteIndex=0;
        AI.ClearFocus(EAIFocusPriority::Gameplay);
    }
    else if(FVector::DistSquared2D(Position,Goal)<=FMath::Square(ArrivalRadius))
    {
        AI.StopMovement();
        if(RouteIndex==1 && !PatrolDoorOutward.IsNearlyZero())
        {
            DoorScanUntil=Now+DoorWatchSeconds;
            AI.SetFocalPoint(Position+PatrolDoorOutward*500.);
            UE_LOG(LogTemp,Verbose,TEXT("MEMORY_V13_DOOR_SCAN shadow=%s room=%s"),*GetName(),*GetNameSafe(AssignedRoom));
            return;
        }
        RouteIndex=(RouteIndex+1)%PatrolRoute.Num();
        ResetPatrolPause();
    }
    RequestPatrolMove(AI,Now);
}

void AForgettingShadow::ConfigureV13Phase(int32 Chapter,float PlayerRunSpeed,bool bInStoryMode)
{
    const int32 I=FMath::Clamp(Chapter,1,3)-1;
    const float Ranges[]={500,700,800},Angles[]={45,60,75},Ratios[]={.75f,.85f,.90f},Limits[]={1000,1500,1800};
    DetectionDistance=BaseV13Range=Ranges[I];FieldOfViewDegrees=Angles[I];
    AwarenessFillSeconds=.5f;LoseSightSeconds=.8f;SearchSeconds=.55f;
    MaxRouteChaseDistance=LoseTargetDistance=Limits[I];
    PatrolSpeed=135.f+I*9.f;ChaseSpeed=BaseV13Chase=FMath::Max(200.f,PlayerRunSpeed)*Ratios[I];bStoryMode=bInStoryMode;
    SetExtendedStay(bExtendedStay);
}
void AForgettingShadow::SetExtendedStay(bool Extended)
{
    bExtendedStay=Extended;DetectionDistance=BaseV13Range*(Extended?1.12f:1.f);ChaseSpeed=BaseV13Chase*(Extended?1.035f:1.f);
}
void AForgettingShadow::ConfigurePCGPatrol(const TArray<FVector>& Route,FVector Birth,bool Hold)
{
    BirthLocation=Birth;PatrolRoute.Reset();
    PatrolDoorOutward=FVector::ZeroVector;
    ResetPatrolPause();
    const auto OutsideEntry=[&](const FVector& Point){return FVector::DistSquared2D(Point,Birth)>=FMath::Square(BirthSafeRadius);};
    // A small entry room may sit entirely inside the safe zone. Its shadow can
    // patrol locally; the separate sight, chase and contact guards still protect the player.
    const bool LocalSafePatrol=IsValid(AssignedRoom) && Route.Num()>=2 && !Route.ContainsByPredicate(OutsideEntry);
    for(const FVector& P:Route)if(LocalSafePatrol || OutsideEntry(P))PatrolRoute.Add(P);
    RefreshPatrolRouteSnapshot();
    RouteIndex=0;Awareness=0;
    bVisible=bInvestigatingNoise=bChaseConfirmed=bSearchRequired=bReturnRequired=false;
    VisibleSince=-1.;ChaseDeadline=0.;LastCheckedFootstep=-1.;
    bPatrolReady=!Hold && PatrolRoute.Num()>=2;
    if(auto* AI=Cast<AAIController>(GetController()))AI->StopMovement();
    StartV13Brain();
}
void AForgettingShadow::RefreshPatrolRouteSnapshot()
{
    if(!PatrolRouteData)PatrolRouteData=NewObject<UMemoryPatrolRouteData>(this,NAME_None,RF_Transient);
    PatrolRouteData->Points=PatrolRoute;
}
float AForgettingShadow::GetSearchElapsed() const
{
    if(State!=EMemoryShadowState::Search || SearchUntil<=0 || !GetWorld())return 0.f;
    return FMath::Clamp(SearchSeconds-static_cast<float>(SearchUntil-GetWorld()->TimeSeconds),0.f,SearchSeconds);
}
float AForgettingShadow::GetReturnCooldown() const
{
    return State==EMemoryShadowState::Return && GetWorld()?FMath::Max(0.f,static_cast<float>(ReturnUntil-GetWorld()->TimeSeconds)):0.f;
}
void AForgettingShadow::ActivatePCGPatrol()
{
    bPatrolReady=PatrolRoute.Num()>=2;
    if(!bPatrolReady)UE_LOG(LogTemp,Error,TEXT("MEMORY_V13_ROUTE_NOT_READY %s points=%d"),*GetName(),PatrolRoute.Num());
}
bool AForgettingShadow::CanSeePlayer(APawn* Candidate,bool bAcquiring) const
{
    if(ContactPhase!=EMemoryShadowContactPhase::Active || !IsValid(Candidate) || FVector::DistSquared2D(Candidate->GetActorLocation(),BirthLocation)<FMath::Square(BirthSafeRadius))return false;
    const FVector Eye=GetActorLocation()+FVector(0,0,35);FVector PlayerEye;FRotator Rotation;Candidate->GetActorEyesViewPoint(PlayerEye,Rotation);
    const FVector Delta=PlayerEye-Eye;
    const float Range=DetectionDistance*(State==EMemoryShadowState::Return?.5f:1.f);
    if(Delta.SizeSquared()>FMath::Square(Range))return false;
    if(FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),Delta.GetSafeNormal2D())<FMath::Cos(FMath::DegreesToRadians(FieldOfViewDegrees*.5f)))return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(V13ShadowSight),false,this);Query.AddIgnoredActor(Candidate);
    for(TActorIterator<AMemorySpirit> It(GetWorld());It;++It)Query.AddIgnoredActor(*It);
    FHitResult Hit;return !GetWorld()->LineTraceSingleByChannel(Hit,Eye,PlayerEye,ECC_Visibility,Query);
}
void AForgettingShadow::UpdateAwareness(APawn*,float)
{
    // Compatibility entry point: the blackboard service owns perception and transitions.
    // External callers cannot force a chase outside the behavior tree.
}
void AForgettingShadow::UpdateRunningFootstep(APawn* Candidate,double Now)
{
    if(!IsValid(Candidate))return;
    double FootstepTime=-1.;
    FVector Location;
    if(UMemoryNarrativeSubsystem::UsesNarrative(GetWorld()))
    {
        const auto* PlayerController=Candidate->GetController();
        const auto* Inventory=PlayerController?PlayerController->FindComponentByClass<UMemoryPlayerInventory>():nullptr;
        if(!Inventory)return;
        Inventory->GetLastRunningFootstep(FootstepTime,Location);
    }
    else if(Now>=NextLegacyFootstep && !Candidate->ActorHasTag(TEXT("MemorySilentWalk")))
    {
        const double Speed=Candidate->GetVelocity().Size2D();
        if(Speed<80. || (Speed<320. && !Candidate->ActorHasTag(TEXT("MemoryPlayerRunning"))))return;
        NextLegacyFootstep=Now+.33;
        FootstepTime=Now;
        Location=Candidate->GetActorLocation();
    }
    if(FootstepTime<=LastCheckedFootstep)return;
    LastCheckedFootstep=FootstepTime;
    if(Now-FootstepTime>.4 || bVisible || bInvestigatingNoise)return;
    const FVector Offset=Location-GetActorLocation();
    if(Offset.SizeSquared2D()>FMath::Square(400.) || FMath::Abs(Offset.Z)>180. ||
        FVector::DistSquared2D(Location,BirthLocation)<FMath::Square(BirthSafeRadius))return;
    InvestigationLocation=Location;
    InvestigationDeadline=Now+4.;
    InvestigationLookUntil=0.;
    bInvestigatingNoise=true;
}

bool AForgettingShadow::IsActivelyChasing() const
{
    return State==EMemoryShadowState::Chase && bPatrolReady && bChaseConfirmed && !bStoryMode && !bReturnRequired &&
        GetWorld() && GetWorld()->GetTimeSeconds()<ChaseDeadline;
}

void AForgettingShadow::SenseV13(float)
{
    if(ContactPhase!=EMemoryShadowContactPhase::Active || !bPatrolReady)return;
    const double Now=GetWorld()->GetTimeSeconds();
    APawn* P=Player();
    if(bReturnRequired || State==EMemoryShadowState::Return)return;
    if(ChaseDeadline>0. && Now>=ChaseDeadline){ForceV13Return();return;}

    bVisible=CanSeePlayer(P,true);
    UpdateRunningFootstep(P,Now);
    if(bVisible)
    {
        if(VisibleSince<0.)VisibleSince=Now;
        const double ConfirmTime=FMath::Max(.1f,AwarenessFillSeconds);
        const double SeenFor=Now-VisibleSince;
        LastSeenTime=Now;
        LastSeenLocation=P->GetActorLocation();
        TargetPlayer=P;
        if(!bStoryMode && !bChaseConfirmed && (ChaseDeadline>0. || SeenFor>=ConfirmTime))
        {
            if(ChaseDeadline<=0.)ChaseDeadline=Now+5.;
            bChaseConfirmed=true;
            bSearchRequired=false;
        }
        if(bChaseConfirmed)bInvestigatingNoise=false;
        Awareness=bChaseConfirmed?1.f:static_cast<float>(.12+.88*FMath::Clamp(SeenFor/ConfirmTime,0.,1.));
    }
    else
    {
        VisibleSince=-1.;
        Awareness=bChaseConfirmed?1.f:(bInvestigatingNoise || bSearchRequired)?.24f:0.f;
    }
    if(bChaseConfirmed)
    {
        float RouteDistance=TNumericLimits<float>::Max();
        for(const FVector& Point:PatrolRoute)RouteDistance=FMath::Min(RouteDistance,static_cast<float>(FVector::Dist2D(Point,GetActorLocation())));
        if(RouteDistance>MaxRouteChaseDistance || (IsValid(P) && FVector::DistSquared2D(P->GetActorLocation(),BirthLocation)<FMath::Square(BirthSafeRadius)))ForceV13Return();
        else if(!bVisible && Now-LastSeenTime>=LoseSightSeconds)
        {
            bChaseConfirmed=false;
            bSearchRequired=true;
            Awareness=.24f;
        }
    }
}
EMemoryShadowState AForgettingShadow::SelectV13State() const
{
    if(bReturnRequired)return EMemoryShadowState::Return;
    if(bChaseConfirmed && !bStoryMode)return EMemoryShadowState::Chase;
    if(bSearchRequired)return EMemoryShadowState::Search;
    if(bVisible || bInvestigatingNoise)return EMemoryShadowState::Suspicion;
    return EMemoryShadowState::Patrol;
}
void AForgettingShadow::EnterV13State(EMemoryShadowState Next)
{
    if(State==Next)return;
    ResetPatrolPause();
    State=Next;const double Now=GetWorld()->TimeSeconds;
    NextClueMove=0.;
    if(auto* AI=Cast<AAIController>(GetController())){AI->StopMovement();AI->ClearFocus(EAIFocusPriority::Gameplay);}
    if(Next==EMemoryShadowState::Search){SearchUntil=0.;SearchDirection=GetActorForwardVector();}
    if(Next==EMemoryShadowState::Patrol)TargetPlayer=nullptr;
    if(Next==EMemoryShadowState::Return)
    {
        float Best=MAX_flt;for(int32 I=0;I<PatrolRoute.Num();++I){float D=FVector::DistSquared2D(GetActorLocation(),PatrolRoute[I]);if(D<Best){Best=D;RouteIndex=I;}}
        ReturnUntil=Now+1.2f;
    }
    UE_LOG(LogTemp,Display,TEXT("MEMORY_V13_SHADOW_STATE %s state=%d awareness=%.2f"),*GetName(),static_cast<int32>(State),Awareness);
}
void AForgettingShadow::ForceV13Return()
{
    bReturnRequired=true;
    bVisible=bChaseConfirmed=bSearchRequired=bInvestigatingNoise=false;
    VisibleSince=-1.;ChaseDeadline=0.;TargetPlayer=nullptr;Awareness=0;
    if(auto* AI=Cast<AAIController>(GetController()))AI->StopMovement();
}
void AForgettingShadow::ReturnToPatrol(){ForceV13Return();}

bool AForgettingShadow::MoveToClue(const FVector& Goal,float Radius,double Now)
{
    auto* AI=Cast<AAIController>(GetController());
    if(!AI)return false;
    const bool bMoving=AI->GetMoveStatus()!=EPathFollowingStatus::Idle;
    if(Now<NextClueMove || (bMoving && FVector::DistSquared2D(LastMovementGoal,Goal)<FMath::Square(55.)))
        return bMoving;
    NextClueMove=Now+.18;
    LastMovementGoal=Goal;
    return RequestSpiritMove(Goal,Radius);
}

void AForgettingShadow::ExecuteV13State(float Dt)
{
    if(ContactPhase!=EMemoryShadowContactPhase::Active || !bPatrolReady)return;
    auto* AI=Cast<AAIController>(GetController());if(!AI)return;
    const double Now=GetWorld()->TimeSeconds;const FVector Pos=GetActorLocation();
    GetCharacterMovement()->MaxWalkSpeed=State==EMemoryShadowState::Chase?ChaseSpeed:PatrolSpeed;
    if(ChaseDeadline>0. && Now>=ChaseDeadline){ForceV13Return();return;}
    if(State==EMemoryShadowState::Chase)
    {
        if(bChaseConfirmed){AI->SetFocalPoint(LastSeenLocation);MoveToClue(LastSeenLocation,24,Now);}
        return;
    }
    if(State==EMemoryShadowState::Suspicion)
    {
        if(bVisible){AI->StopMovement();AI->SetFocalPoint(LastSeenLocation);NextClueMove=0.;return;}
        if(!bInvestigatingNoise)return;
        AI->SetFocalPoint(InvestigationLocation);
        if(Now<InvestigationDeadline && InvestigationLookUntil<=0. &&
            FVector::DistSquared2D(Pos,InvestigationLocation)>FMath::Square(78.) && MoveToClue(InvestigationLocation,42,Now))return;

        AI->StopMovement();
        if(InvestigationLookUntil<=0.)InvestigationLookUntil=Now+.5;
        if(Now>=InvestigationLookUntil)
        {
            bInvestigatingNoise=false;
            if(ChaseDeadline>0.)ForceV13Return();
        }
        return;
    }
    if(State==EMemoryShadowState::Search)
    {
        if(!bSearchRequired)return;
        if(SearchUntil<=0.)
        {
            AI->SetFocalPoint(LastSeenLocation);
            if(FVector::DistSquared2D(Pos,LastSeenLocation)>FMath::Square(90.) && MoveToClue(LastSeenLocation,52,Now))return;
            SearchUntil=Now+SearchSeconds;
            SearchDirection=(LastSeenLocation-Pos).GetSafeNormal2D();
            if(SearchDirection.IsNearlyZero())SearchDirection=GetActorForwardVector();
            AI->StopMovement();
        }
        if(Now>=SearchUntil)
        {
            if(bInvestigatingNoise && Now<InvestigationDeadline)bSearchRequired=false;
            else ForceV13Return();
            return;
        }
        const float Arc=FMath::Lerp(-42.f,42.f,GetSearchElapsed()/FMath::Max(.1f,SearchSeconds));
        AI->SetFocalPoint(Pos+SearchDirection.RotateAngleAxis(Arc,FVector::UpVector)*250.);
        return;
    }
    if(PatrolRoute.Num()<2){AI->StopMovement();return;}
    if(State==EMemoryShadowState::Return)
    {
        const FVector Goal=PatrolRoute[RouteIndex];
        if(FVector::DistSquared2D(Pos,Goal)<=FMath::Square(55.))
        {
            AI->StopMovement();
            if(Now>=ReturnUntil){bReturnRequired=false;bContactTriggered=false;Awareness=0;}
        }
        else RequestPatrolMove(*AI,Now);
        return;
    }
    TickPatrolRoute(*AI,Now);
}
void AForgettingShadow::Tick(float Dt)
{
    Super::Tick(Dt);
    UpdateShadowTrail();
    if(ContactPhase!=EMemoryShadowContactPhase::Active){TickShadowContact();return;}
    UpdateShadowBillboard();
    if(IsActivelyChasing())TryTouchPlayer(Player());
    VisualClock+=Dt;
    if(VisualClock>=.125f || FMath::Abs(FMath::FindDeltaAngleDegrees(LastClippedYaw,GetActorRotation().Yaw))>=3.f)
    {
        UpdateV13Visuals(VisualClock);
        LastClippedYaw=GetActorRotation().Yaw;
        VisualClock=0;
    }
}
void AForgettingShadow::UpdateV13Visuals(float Dt)
{
    const bool Ready=ContactPhase==EMemoryShadowContactPhase::Active && (bPatrolReady || bTutorialDemonstrator);SightCone->SetVisibility(Ready && ConeMaterial);StateSymbol->SetVisibility(Ready);AwarenessBar->SetVisibility(Ready && Awareness>.01f);
    if(!Ready)return;
    const bool bChasing=IsActivelyChasing();
    const bool bInvestigating=State==EMemoryShadowState::Suspicion || State==EMemoryShadowState::Search;
    const FLinearColor Color=FLinearColor::FromSRGBColor(bChasing?FColor(255,61,69):
        bInvestigating?FColor(255,186,64):FColor(180,154,255));
    const FLinearColor Outline=FLinearColor::FromSRGBColor(bChasing?FColor(255,155,150):
        bInvestigating?FColor(255,228,151):FColor(241,233,255));
    SetSignalTint(ConeMaterial,Color,bChasing?.34f:bInvestigating?.28f:.20f);
    SetSignalTint(ConeOutlineMaterial,Outline,bChasing?.90f:bInvestigating?.85f:.78f);
    // The sampled polygon is in actor space, so it follows the body between occlusion samples.
    SightCone->SetRelativeLocationAndRotation(FVector(0,0,-GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),FRotator::ZeroRotator);
    const FTransform ConeFrame=SightCone->GetComponentTransform();
    const FVector Foot=ConeFrame.GetLocation();
    const float Range=DetectionDistance*(State==EMemoryShadowState::Return?.5f:1.f);
    const FVector RayOrigin=bTutorialDemonstrator?Foot+FVector(0,0,45):GetActorLocation()+FVector(0,0,35);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(V13ConeClip),false,this);
    for(TActorIterator<AMemorySpirit> It(GetWorld());It;++It)Query.AddIgnoredActor(*It);if(Player())Query.AddIgnoredActor(Player());
    TArray<FVector> Vertices;TArray<int32> Triangles;TArray<FVector> Normals;TArray<FVector2D> UV;TArray<FLinearColor> Colors;TArray<FProcMeshTangent> Tangents;
    // The playable base, decorative wood floor and non-colliding confetti can
    // occupy three slightly different heights. Trace the visible triangles even
    // at the fan origin, then lift the overlay clear of the thin floor finish.
    FCollisionQueryParams FloorQuery=Query;
    FloorQuery.bTraceComplex=true;
    auto FloorVertex=[&](FVector P)
    {
        FHitResult Surface;
        if(GetWorld()->LineTraceSingleByChannel(Surface,P+FVector(0,0,42),P-FVector(0,0,150),ECC_Visibility,FloorQuery) &&
            Surface.ImpactNormal.Z>.65f)P.Z=Surface.ImpactPoint.Z;
        P.Z+=5.5;
        return ConeFrame.InverseTransformPosition(P);
    };
    Vertices.Add(FloorVertex(Foot));Normals.Add(FVector::UpVector);UV.Add(FVector2D(.5f,.5f));Colors.Add(FLinearColor::White);Tangents.Add(FProcMeshTangent(1,0,0));
    for(int32 I=0;I<=30;++I)
    {
        const float Angle=GetActorRotation().Yaw-FieldOfViewDegrees*.5f+FieldOfViewDegrees*I/30.f;
        const FVector Direction=FRotator(0,Angle,0).Vector();FHitResult Wall;
        float Distance=Range;
        if(GetWorld()->LineTraceSingleByChannel(Wall,RayOrigin,RayOrigin+Direction*Range,ECC_Visibility,Query))
            Distance=FMath::Max(8.f,Wall.Distance-8);
        Vertices.Add(FloorVertex(Foot+Direction*Distance));Normals.Add(FVector::UpVector);UV.Add(FVector2D(I/30.f,1));
        Colors.Add(FLinearColor::White);Tangents.Add(FProcMeshTangent(1,0,0));
        if(I>0){Triangles.Add(0);Triangles.Add(I);Triangles.Add(I+1);}
    }
    // The fan and rim topology is fixed. Updating only vertex data avoids rebuilding
    // the render proxy each time a moving shadow samples its field of view.
    if(SightCone->GetProcMeshSection(0))
        SightCone->UpdateMeshSection_LinearColor(0,Vertices,Normals,UV,Colors,Tangents);
    else
        SightCone->CreateMeshSection_LinearColor(0,Vertices,Triangles,Normals,UV,Colors,Tangents,false);
    // Every strip lies inside the same sight triangle that clipped the fill. This
    // preserves the edge around furniture and walls without drawing into blind areas.
    TArray<FVector> Rim;
    TArray<int32> RimTriangles;
    const FVector Origin=Vertices[0];
    const float Width=FMath::Clamp(Range*.009f,4.f,7.f);
    auto Quad=[&](FVector A,FVector B,FVector C,FVector D)
    {
        const int32 K=Rim.Num();
        constexpr double Raise=.38;
        for(FVector P:{A,B,C,D}){P.Z+=Raise;Rim.Add(P);}
        RimTriangles.Append({K,K+1,K+2,K,K+2,K+3});
    };
    auto Inset=[&](FVector P)
    {
        const double R=FVector::Dist2D(P,Origin);
        return FMath::Lerp(P,Origin,FMath::Min(.55,double(Width)/FMath::Max(1.,R)));
    };
    auto Side=[&](FVector Edge,FVector Neighbor)
    {
        const FVector Dir=(Edge-Origin).GetSafeNormal2D();
        const double Perp=FMath::Abs(FVector::CrossProduct(Dir,Neighbor-Origin).Z);
        const double Fraction=FMath::Min(1.,double(Width)/FMath::Max(.01,Perp));
        Quad(Origin,Edge,FMath::Lerp(Edge,Neighbor,Fraction),FMath::Lerp(Origin,Neighbor,Fraction));
    };
    for(int32 I=1;I+1<Vertices.Num();++I)
    {
        const FVector A=Vertices[I],B=Vertices[I+1],InnerA=Inset(A),InnerB=Inset(B);
        Quad(InnerA,A,B,InnerB);
        if(I==1)Side(InnerA,InnerB);
        if(I+2==Vertices.Num())Side(InnerB,InnerA);
    }
    if(SightCone->GetProcMeshSection(1))
        SightCone->UpdateMeshSection_LinearColor(1,Rim,{}, {}, {}, {});
    else
        SightCone->CreateMeshSection_LinearColor(1,Rim,RimTriangles,{}, {}, {}, {},false);
    const FVector Head=Foot+FVector(0,0,VisualHeight+HoverOffset+12);FRotator Facing=Player()?(Player()->GetActorLocation()-Head).Rotation():FRotator::ZeroRotator;Facing.Pitch=0;
    StateSymbol->SetWorldLocationAndRotation(Head+FVector(0,0,21),Facing);
    StateSymbol->SetText(FText::FromString(bChasing?TEXT("!"):State==EMemoryShadowState::Suspicion?TEXT("?"):State==EMemoryShadowState::Search?TEXT("..."):TEXT("")));
    StateSymbol->SetTextRenderColor(Color.ToFColor(true));
    AwarenessBar->SetWorldLocationAndRotation(Head,Facing);AwarenessBar->SetRelativeScale3D(FVector(.018f,FMath::Max(.002f,.52f*Awareness),.035f));
    SetSignalTint(Cast<UMaterialInstanceDynamic>(AwarenessBar->GetMaterial(0)),Color,.9f);
}
ATuanziCompanion::ATuanziCompanion()
{
    VisualHeight=58;HoverAmplitude=0;HoverFrequency=0;HoverOffset=0;Tags.Add(TEXT("Tuanzi"));
    GetCapsuleComponent()->InitCapsuleSize(20,45);GetCharacterMovement()->MaxWalkSpeed=260;
    ItemMeow=CreateDefaultSubobject<UAudioComponent>(TEXT("MemoryItemMeow"));
    ItemMeow->SetupAttachment(GetRootComponent());
    ItemMeow->bAutoActivate=false;
    ItemMeow->bStopWhenOwnerDestroyed=true;
    ItemMeow->bOverrideAttenuation=true;
    ItemMeow->AttenuationOverrides.bAttenuate=true;
    ItemMeow->AttenuationOverrides.bSpatialize=true;
    ItemMeow->AttenuationOverrides.AttenuationShape=EAttenuationShape::Sphere;
    ItemMeow->AttenuationOverrides.AttenuationShapeExtents=FVector(250.f);
    ItemMeow->AttenuationOverrides.FalloffDistance=1450.f;
    static ConstructorHelpers::FObjectFinder<USoundWave> Call(
        TEXT("/Game/WJYcomponent/MemoryAI/DANGO/Audio/S_DangoMemoryMeow.S_DangoMemoryMeow"));
    ItemMeow->SetSound(Call.Object);
    // Guidance never physically traps a slow player in the doorway.
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
}
void ATuanziCompanion::BeginPlay()
{
    HoverAmplitude=0;HoverOffset=0;FollowDistance=400;MemoryDetectionRadius=20000;Super::BeginPlay();
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    GetCharacterMovement()->bOrientRotationToMovement=false;GetCharacterMovement()->bUseControllerDesiredRotation=true;
    RimLight=NewObject<UPointLightComponent>(this,TEXT("TuanziRimLight"));RimLight->SetupAttachment(GetRootComponent());AddInstanceComponent(RimLight);
    RimLight->SetRelativeLocation(FVector(0,0,35));RimLight->SetLightColor(FLinearColor(.45f,.72f,1.f));RimLight->SetIntensity(30);RimLight->SetAttenuationRadius(90);RimLight->SetCastShadows(false);RimLight->RegisterComponent();
    Bell=NewObject<UStaticMeshComponent>(this,TEXT("TuanziCollarBell"));AddInstanceComponent(Bell);Bell->SetupAttachment(SpiritVisual);
    Bell->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));Bell->SetCollisionEnabled(ECollisionEnabled::NoCollision);Bell->SetCanEverAffectNavigation(false);
    Bell->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/WJYcomponent/roomWJY1components/Materials/M_WJY_Brass.M_WJY_Brass")));Bell->RegisterComponent();
    Bell->SetWorldScale3D(FVector(.035f));Bell->SetWorldLocation(GetActorLocation()+GetActorForwardVector()*18+FVector(0,0,-17));
}
void ATuanziCompanion::Tick(float Dt)
{
    Super::Tick(Dt);UpdateFootprints(Dt);ThinkClock+=Dt;if(ThinkClock<.18f)return;const float Step=ThinkClock;ThinkClock=0;
    FollowingPlayer=Player();
    if(!IsValid(FollowingPlayer)){SetWaitingMemoryItem(nullptr);return;}
    if(!bSearchNearestChapterItem && UpdateCatchUp(FollowingPlayer))return;
    if(UpdateRecall(FollowingPlayer))return;
    if(UpdateMemoryGuidance(FollowingPlayer,Step))return;
    auto* AI=Cast<AAIController>(GetController());
    if(!AI)return;
    const FVector PlayerAt=FollowingPlayer->GetActorLocation();
    const double Distance=FVector::Dist2D(GetActorLocation(),PlayerAt);
    bWaitingForPlayer=Distance<=FollowDistance*.50f;
    if(bWaitingForPlayer){AI->StopMovement();AI->SetFocus(FollowingPlayer);return;}

    const FVector Forward=FollowingPlayer->GetActorForwardVector().GetSafeNormal2D();
    const FVector Desired=PlayerAt-Forward*FollowDistance*.35f+FollowingPlayer->GetActorRightVector()*FollowSideOffset;
    AI->ClearFocus(EAIFocusPriority::Gameplay);
    GetCharacterMovement()->MaxWalkSpeed=Distance>FollowDistance*1.5f?CatchUpSpeed:FollowSpeed;
    const FVector FloorOffset=FVector::UpVector*FollowingPlayer->GetSimpleCollisionHalfHeight();
    if(!RequestSpiritMove(Desired-FloorOffset,55.f))RequestSpiritMove(PlayerAt-FloorOffset,55.f);
}
void ATuanziCompanion::PlayBell(bool Double)
{
    const double Now=GetWorld()->TimeSeconds;if(Now<NextBellAt)return;NextBellAt=Now+(Double?.42:2.2);
    UGameplayStatics::SpawnSoundAttached(MakeTuanziBellSound(this),GetRootComponent(),NAME_None,FVector::ZeroVector,EAttachLocation::KeepRelativeOffset,true,.65f,Double?.83f:1.f,0,AIAttenuation(this,1100));
    if(Double){FTimerHandle Timer;GetWorldTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(this,[this](){PlayBell(false);}),.46f,false);}
}
AMemoryAISpawner::AMemoryAISpawner(){PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickInterval=.5f;}
void AMemoryAISpawner::Tick(float Dt)
{
    Super::Tick(Dt);Elapsed+=Dt;RetryClock+=Dt;
    if(FParse::Param(FCommandLine::Get(),TEXT("RoomGenerationValidate")))
    {
        bool Complete=false;
        for(TActorIterator<AActor> It(GetWorld());It;++It)if(It->GetClass()->GetName().StartsWith(TEXT("GENERATER_C")))
        {if(FBoolProperty* Property=FindFProperty<FBoolProperty>(It->GetClass(),TEXT("complete")))Complete=Property->GetPropertyValue_InContainer(*It);}
        if((Complete && Elapsed>2) || Elapsed>10)
        {
            UE_LOG(LogTemp,Display,TEXT("ROOM_GENERATION_RUNTIME_RESULT complete=%d %s"),Complete,*UMemoryAISetup::ValidateGeneratedRooms(this));
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    const bool Validate=FParse::Param(FCommandLine::Get(),TEXT("MemoryAIValidate"));
    PCGScanClock+=Dt;UpdateRoomPCG();
    if(Validate && Elapsed>=40)
    {
        const bool Ready=SpawnedShadow && SpawnedCompanion && SpawnedShadow->GetController() && SpawnedCompanion->GetController() && SpawnedShadow->SpiritVisual->GetSkeletalMeshAsset() && SpawnedCompanion->SpiritVisual->GetSkeletalMeshAsset();
        const float Travel=SpawnedCompanion?FVector::Dist2D(ValidationCompanionStart,SpawnedCompanion->GetActorLocation()):0;
        int32 RoomCount=0,AssignedCount=0,WrongModels=0;
        for(TActorIterator<AActor> It(GetWorld());It;++It)
        {
            TArray<UBoxComponent*> Boxes;It->GetComponents(Boxes);
            for(UBoxComponent* Box:Boxes)if(Box->GetName().StartsWith(TEXT("overlapbox"))){RoomCount++;break;}
        }
        for(AForgettingShadow* Shadow:SpawnedRoomShadows)if(IsValid(Shadow))
        {
            if(IsValid(Shadow->AssignedRoom))AssignedCount++;
            const AForgettingShadow* Defaults=ShadowClass?ShadowClass->GetDefaultObject<AForgettingShadow>():nullptr;
            if(!Defaults || !Shadow->SpiritVisual->GetSkeletalMeshAsset() || Shadow->SpiritVisual->GetSkeletalMeshAsset()!=Defaults->SpiritVisual->GetSkeletalMeshAsset())WrongModels++;
        }
        const ATuanziCompanion* CompanionDefaults=CompanionClass?CompanionClass->GetDefaultObject<ATuanziCompanion>():nullptr;
        if(!CompanionDefaults || !SpawnedCompanion || !SpawnedCompanion->SpiritVisual->GetSkeletalMeshAsset() || SpawnedCompanion->SpiritVisual->GetSkeletalMeshAsset()!=CompanionDefaults->SpiritVisual->GetSkeletalMeshAsset())WrongModels++;
        UE_LOG(LogTemp,Display,TEXT("MEMORY_AI_RUNTIME_RESULT ready=%d companion_travel=%.1f player_moved=%d rooms=%d shadows=%d assigned=%d wrong_models=%d"),Ready,Travel,bValidationMoved,RoomCount,SpawnedRoomShadows.Num(),AssignedCount,WrongModels);
        FPlatformMisc::RequestExit(false);return;
    }
    if(Validate && SpawnedCompanion && !bValidationStarted){ValidationCompanionStart=SpawnedCompanion->GetActorLocation();bValidationStarted=true;}
    if(Elapsed<InitialDelay || RetryClock<1)return;RetryClock=0;
    APawn* P=UGameplayStatics::GetPlayerPawn(this,0);if(!P)return;
    UNavigationSystemV1* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    FNavLocation Near;
    const bool bHasNavigation=Nav && Nav->ProjectPointToNavigation(P->GetActorLocation(),Near,FVector(500,500,700));
    if(Validate && bHasNavigation && Elapsed>12 && !bValidationMoved)
    {
        FNavLocation Destination;
        for(int32 i=0;i<64;i++)if(Nav->GetRandomReachablePointInRadius(Near.Location,800,Destination) && FVector::Dist2D(Near.Location,Destination.Location)>400)
        {P->SetActorLocation(Destination.Location+FVector(0,0,100));bValidationMoved=true;break;}
    }
    FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    if(bSpawnCompanion && !SpawnedCompanion && CompanionClass)
    {
        for(TActorIterator<ATuanziCompanion> It(GetWorld());It;++It){SpawnedCompanion=*It;break;}
        if(!SpawnedCompanion)
        {
            FVector SpawnPosition;
            if(bNarrativePopulation)
            {
                if(!NarrativeLayout.IsValid() || !NarrativeLayout->bReady)return;
                const UCapsuleComponent* Body=CompanionClass.GetDefaultObject()->GetCapsuleComponent();
                const float Height=Body->GetScaledCapsuleHalfHeight();
                const FCollisionShape Shape=FCollisionShape::MakeCapsule(Body->GetScaledCapsuleRadius(),Height);
                FCollisionQueryParams Query(SCENE_QUERY_STAT(MemoryCompanionSpawn),false,this);
                const bool bChildhood=NarrativeChapter==1;
                const FVector Preferred=NarrativeEntry+P->GetActorForwardVector()*(bChildhood?185.:-140.)+
                    P->GetActorRightVector()*(bChildhood?0.:100.);
                FVector Eye;FRotator EyeRotation;
                P->GetActorEyesViewPoint(Eye,EyeRotation);
                FCollisionQueryParams SightQuery(SCENE_QUERY_STAT(MemoryCompanionOpeningSight),true,P);
                double Best=MAX_dbl;
                for(const auto& Room:NarrativeRoomTargets)
                    for(const FVector& Floor:NarrativeLayout->GetPlayerWalkFloors(Room.Key.Get()))
                    {
                        if(FVector::DistSquared2D(Floor,NarrativeEntry)<FMath::Square(90.f))continue;
                        const FVector Centre=Floor+FVector(0,0,Height+3.);
                        double Score=FVector::DistSquared(Floor,Preferred);
                        if(bChildhood)
                        {
                            if(Room.Key.Get()!=NarrativeLayout->PlayerEntryRoom.Get())Score+=1.e7;
                            if(Score>=Best)continue;
                            if(GetWorld()->LineTraceTestByChannel(Eye,Centre,ECC_Visibility,SightQuery))Score+=2.e7;
                        }
                        if(Score>=Best || GetWorld()->OverlapBlockingTestByChannel(Centre,FQuat::Identity,ECC_Pawn,Shape,Query))continue;
                        Best=Score;SpawnPosition=Centre;
                    }
                if(Best==MAX_dbl)return;
            }
            else
            {
                if(!bHasNavigation)return;
                SpawnPosition=Near.Location+FVector(-140,100,48);
            }
            SpawnedCompanion=GetWorld()->SpawnActor<ATuanziCompanion>(CompanionClass,SpawnPosition,FRotator::ZeroRotator,Params);
        }
        if(IsValid(SpawnedCompanion) && bNarrativePopulation)
        {
            SpawnedCompanion->MemoryDetectionRadius=20000.f;
            SpawnedCompanion->CallCooldownSeconds=NarrativeDay==4?60.f:NarrativeDay==5?15.f:30.f;
            SpawnedCompanion->LeadDistanceScale=NarrativeDay==5?.65f:1.f;
        }
        if(IsValid(SpawnedCompanion) && bNarrativePopulation && !bV13GenerationReady)
        {
            // Creation is part of readiness; guidance starts only after the unified gate.
            SpawnedCompanion->SetActorTickEnabled(false);
            SpawnedCompanion->GetCharacterMovement()->StopMovementImmediately();
            if(auto* AI=Cast<AAIController>(SpawnedCompanion->GetController()))AI->StopMovement();
        }
    }

}
AActor* UMemoryAISetup::AddNavigationBounds(FVector Center,FVector Extent)
{
#if WITH_EDITOR
    if(!GEditor)return nullptr;
    UWorld* World=GEditor->GetEditorWorldContext().World();
    if(!World)return nullptr;
    ANavMeshBoundsVolume* Volume=World->SpawnActor<ANavMeshBoundsVolume>();
    if(Volume)
    {
        Volume->SetActorLabel(TEXT("MemoryAI_NavigationBounds"));
        Volume->Brush=NewObject<UModel>(Volume,NAME_None,RF_Transactional);
        Volume->Brush->Initialize(Volume,false);
        Volume->Brush->Polys=NewObject<UPolys>(Volume->Brush,NAME_None,RF_Transactional);
        UCubeBuilder* Cube=NewObject<UCubeBuilder>(Volume,NAME_None,RF_Transactional);
        Cube->X=Extent.X*2;Cube->Y=Extent.Y*2;Cube->Z=Extent.Z*2;
        Volume->BrushBuilder=Cube;
        UBrushBuilder* Builder=Cube;Builder->Build(World,Volume);
        Volume->GetBrushComponent()->Brush=Volume->Brush;
        Volume->GetBrushComponent()->ReregisterComponent();
        Volume->SetActorLocation(Center);Volume->PostEditChange();
        if(UNavigationSystemV1* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(Volume->GetWorld()))Nav->OnNavigationBoundsUpdated(Volume);
    }
    return Volume;
#else
    return nullptr;
#endif
}
FString UMemoryAISetup::RunLogicChecks(UObject* Context)
{
    UWorld* World=GEngine->GetWorldFromContextObject(Context,EGetWorldErrorMode::ReturnNull);if(!World)return TEXT("FAIL: no world");
    int32 Count=0,Ready=0,Trees=0;
    for(TActorIterator<AForgettingShadow> It(World);It;++It){++Count;if(It->bPatrolReady && It->PatrolRoute.Num()>=2)++Ready;if(auto* AI=Cast<AMemoryShadowController>(It->GetController()))if(auto* Brain=Cast<UBehaviorTreeComponent>(AI->GetBrainComponent()))if(Brain->IsRunning())++Trees;}
    return Count>0 && Ready==Count && Trees==Count?FString::Printf(TEXT("PASS: V13 shadows=%d ready=%d behavior_trees=%d"),Count,Ready,Trees):FString::Printf(TEXT("FAIL: V13 shadows=%d ready=%d behavior_trees=%d"),Count,Ready,Trees);
}
void AMemoryAISpawner::SetV13GenerationReady(bool Ready)
{
    bV13GenerationReady=Ready;
    if(IsValid(SpawnedCompanion))
    {
        SpawnedCompanion->SetActorTickEnabled(Ready || !bNarrativePopulation);
        if(!Ready)
        {
            SpawnedCompanion->GetCharacterMovement()->StopMovementImmediately();
            if(auto* AI=Cast<AAIController>(SpawnedCompanion->GetController()))AI->StopMovement();
        }
    }
    for(AForgettingShadow* Shadow:SpawnedRoomShadows)if(IsValid(Shadow))
    {
        if(Ready && Shadow->PatrolRoute.Num()>=2)Shadow->ActivatePCGPatrol();
        else {Shadow->bPatrolReady=false;if(auto* AI=Cast<AAIController>(Shadow->GetController()))AI->StopMovement();}
    }
}
void AMemoryAISpawner::SetV13ExtendedStay(bool Extended)
{
    bExtendedStay=Extended;for(AForgettingShadow* Shadow:SpawnedRoomShadows)if(IsValid(Shadow))Shadow->SetExtendedStay(Extended);
}
