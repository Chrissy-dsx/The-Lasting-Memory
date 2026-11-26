#include "MemoryPlayer.h"
#include "MemoryItems.h"
#include "MemoryNarrative.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/PlatformTime.h"
#include "Components/SceneComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Styling/SlateBrush.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
const FVector InspectionCameraOffset(95.f, -205.f, 68.f);
constexpr float InspectionModelRadius = 58.f;
constexpr float InspectionFOV = 38.f;
constexpr float InspectionLightIntensity = 1400.f;
constexpr float InspectionLightRadius = 700.f;

FVector MemoryPreviewOffset(const UStaticMesh* Model,FRotator Rotation,FVector DefaultOffset)
{
    if(!Model)return DefaultOffset;
    const FVector Extent=Model->GetBounds().BoxExtent;
    const double Largest=Extent.GetMax();
    if(Largest<=1. || Extent.GetMin()>=Largest*.16)return DefaultOffset;
    // Imported OBJ files may change their up axis. Look along the actual thin
    // dimension after authored rotation, so books/photos do not start edge-on.
    const int32 Axis=Extent.X<=Extent.Y&&Extent.X<=Extent.Z?0:Extent.Y<=Extent.Z?1:2;
    FVector Normal=FVector::ZeroVector;Normal[Axis]=1.;
    Normal=Rotation.RotateVector(Normal).GetSafeNormal();
    if(FVector::DotProduct(Normal,DefaultOffset)<0.)Normal*=-1.;
    return (Normal+DefaultOffset.GetSafeNormal()*.08).GetSafeNormal()*DefaultOffset.Size();
}

TArray<FVector> MemoryPreviewLightOffsets(const FVector& ViewOffset)
{
    const FVector Facing=ViewOffset.GetSafeNormal();
    FVector Right=FVector::CrossProduct(FVector::UpVector,Facing).GetSafeNormal();
    if(Right.IsNearlyZero())Right=FVector::RightVector;
    const FVector Up=FVector::CrossProduct(Facing,Right).GetSafeNormal();
    // Keep the key and fill on the visible face after the camera is aligned
    // to an imported paper/photo plane; fixed world lights can light its back.
    return {Facing*160.+Up*100.-Right*75.,Facing*125.+Right*115.-Up*35.,-Facing*120.+Up*115.};
}
}

UMemoryPlayerInventory::UMemoryPlayerInventory()
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.bTickEvenWhenPaused=true;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> IconMaterial(TEXT("/Game/WJYcomponent/MemoryItems/UI/M_MemoryInventoryIcon.M_MemoryInventoryIcon"));
    ThumbnailBaseMaterial=IconMaterial.Object;
}
UMemoryPlayerInventory* UMemoryPlayerInventory::FindOrCreate(APlayerController* PC)
{
    if(!IsValid(PC))return nullptr;
    if(auto* Existing=PC->FindComponentByClass<UMemoryPlayerInventory>())return Existing;
    auto* Inventory=NewObject<UMemoryPlayerInventory>(PC,TEXT("MemoryPlayerInventory"));
    PC->AddInstanceComponent(Inventory);Inventory->RegisterComponent();return Inventory;
}
void UMemoryFirstPersonCamera::GetCameraView(float DeltaTime, FMinimalViewInfo& DesiredView)
{
    Super::GetCameraView(DeltaTime, DesiredView);
    const auto* Character = Cast<ACharacter>(GetOwner());
    if (!Character || !GetAttachParent()) return;

    constexpr double Duration = .6;
    const double Now = GetWorld()->GetTimeSeconds();
    const float HalfHeight = Character->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    const float EyeHeight = Character->BaseEyeHeight;
    if (!bStanceInitialized)
    {
        PreviousCapsuleHeight = HalfHeight;
        StanceStartHeight = StanceTargetHeight = EyeHeight;
        bStanceInitialized = true;
    }

    const float Alpha = static_cast<float>(FMath::Clamp((Now - StanceStarted) / Duration, 0., 1.));
    float AnimatedEye = FMath::Lerp(StanceStartHeight, StanceTargetHeight, FMath::SmoothStep(0.f, 1.f, Alpha));
    if (HalfHeight != PreviousCapsuleHeight || EyeHeight != StanceTargetHeight)
    {
        // Grounded crouch moves the capsule center instantly while keeping its base in place.
        if (Character->GetCharacterMovement()->bCrouchMaintainsBaseLocation)
            AnimatedEye += PreviousCapsuleHeight - HalfHeight;
        PreviousCapsuleHeight = HalfHeight;
        StanceStartHeight = AnimatedEye;
        StanceTargetHeight = EyeHeight;
        StanceStarted = Now;
    }
    DesiredView.Rotation += WalkSway;
    const float Offset = AnimatedEye + EyeBob - GetRelativeLocation().Z;
    DesiredView.Location += GetAttachParent()->GetComponentTransform().TransformVector(FVector(0, 0, Offset));
}

void UMemoryPlayerInventory::ConfigureFirstPerson(APawn* Pawn)
{
    if(!IsValid(Pawn))return;
    APlayerController* PC=Cast<APlayerController>(GetOwner());if(!PC)return;
    TArray<UCameraComponent*> Cameras;Pawn->GetComponents(Cameras);
    for(auto* Camera:Cameras)Camera->Deactivate();
    FirstPersonCamera=NewObject<UMemoryFirstPersonCamera>(Pawn,TEXT("MemoryFirstPersonCamera"));
    FirstPersonCamera->SetupAttachment(Pawn->GetRootComponent());
    FirstPersonCamera->SetRelativeLocation(FVector(8,0,Pawn->BaseEyeHeight));
    FirstPersonCamera->bUsePawnControlRotation=true;FirstPersonCamera->SetFieldOfView(90);
    Pawn->AddInstanceComponent(FirstPersonCamera);FirstPersonCamera->RegisterComponent();FirstPersonCamera->Activate();
    Pawn->bUseControllerRotationYaw=true;
    if(ACharacter* Character=Cast<ACharacter>(Pawn))
    {
        Character->GetCharacterMovement()->bOrientRotationToMovement=false;
        Character->GetCharacterMovement()->bUseControllerDesiredRotation=false;
        Character->GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch=true;
    }
    TArray<UPrimitiveComponent*> Primitives;Pawn->GetComponents(Primitives);
    for(auto* Primitive:Primitives)if(!Primitive->IsA<UCapsuleComponent>())Primitive->SetOwnerNoSee(true);
    PC->SetViewTarget(Pawn);
    if(PC->PlayerCameraManager){PC->PlayerCameraManager->ViewPitchMin=-85;PC->PlayerCameraManager->ViewPitchMax=85;}
    ConfiguredPawn=Pawn;
}
void UMemoryPlayerInventory::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Function)
{
    Super::TickComponent(Dt,Type,Function);
    APlayerController* PC=Cast<APlayerController>(GetOwner());
    if(!PC || !PC->IsLocalController())return;
    if(PC->GetPawn() && ConfiguredPawn.Get()!=PC->GetPawn())ConfigureFirstPerson(PC->GetPawn());
    if(PC->GetPawn() && !Cast<AMemoryInventoryHUD>(PC->GetHUD()))PC->ClientSetHUD(AMemoryInventoryHUD::StaticClass());
    const double PreviewClock = FPlatformTime::Seconds();
    TickFootsteps(PC, PreviewClock);
    if (IsContactBlackoutActive() && PC->PlayerCameraManager)
    {
        const double Elapsed=PreviewClock-ContactBlackoutStartedReal;
        const float Alpha=Elapsed<.10?static_cast<float>(Elapsed/.10):Elapsed<.30?1.f:
            FMath::Clamp(static_cast<float>((2.-Elapsed)/1.70),0.f,1.f);
        PC->PlayerCameraManager->SetManualCameraFade(Alpha,FLinearColor::Black,false);
        if(Elapsed>=2.){PC->PlayerCameraManager->StopCameraFade();ContactBlackoutStartedReal=-1.;}
    }
    if (IsValid(InspectionCapture) && PreviewClock >= NextInspectionCaptureReal &&
        (bInspectionCaptureDirty || PreviewClock < InspectionWarmupUntilReal))
    {
        const bool bMoved = bInspectionCaptureDirty;
        InspectionCapture->CaptureScene();
        bInspectionCaptureDirty = false;
        NextInspectionCaptureReal = PreviewClock + (bMoved ? 1. / 30. : .1);
    }
    if (PreviewClock >= NextThumbnailCaptureReal)
    {
        for (auto& Entry : Entries)
        {
            if (IsValid(Entry.ThumbnailCapture) && PreviewClock < Entry.ThumbnailWarmupUntilReal) Entry.ThumbnailCapture->CaptureScene();
            else if (IsValid(Entry.PreviewActor)) { Entry.PreviewActor->Destroy(); Entry.PreviewActor=nullptr; Entry.ThumbnailCapture=nullptr; }
        }
        // Round robin keeps opening a 36-item journal from issuing 36 captures in one frame.
        for (int32 I=0; I<FMath::Min(4,NarrativeThumbnails.Num()); ++I)
        {
            auto& Entry=NarrativeThumbnails[ThumbnailCaptureCursor++ % NarrativeThumbnails.Num()];
            if (Entry.ThumbnailWarmupUntilReal == 0.)
                Entry.ThumbnailWarmupUntilReal = PreviewClock + 2.;
            if (IsValid(Entry.ThumbnailCapture) && PreviewClock < Entry.ThumbnailWarmupUntilReal) Entry.ThumbnailCapture->CaptureScene();
            else if (IsValid(Entry.PreviewActor)) { Entry.PreviewActor->Destroy(); Entry.PreviewActor=nullptr; Entry.ThumbnailCapture=nullptr; }
        }
        NextThumbnailCaptureReal = PreviewClock + .1;
    }
    if (UMemoryNarrativeSubsystem::UsesNarrative(GetWorld()) && FirstPersonCamera && PC->GetPawn() && !UGameplayStatics::IsGamePaused(this))
    {
        const APawn* Pawn = PC->GetPawn();
        const float Speed = Pawn->GetVelocity().Size2D();
        const float Clock = GetWorld()->TimeSeconds;
        const auto* Character=Cast<ACharacter>(Pawn);
        const bool bGrounded=Character && Character->GetCharacterMovement()->IsMovingOnGround();
        const float Strength=FMath::Clamp(BobStrength,0.f,1.f);
        const float TargetWeight=bAllowCameraBob && bGrounded && Speed>8.f?
            FMath::Clamp(Speed/FMath::Max(1.f,WalkSpeed),0.f,1.2f):0.f;
        WalkBobWeight=FMath::FInterpTo(WalkBobWeight,TargetWeight,Dt,8.f);
        if(TargetWeight>0.f)
        {
            const float Stride=FMath::Max(1.f,WalkSpeed*.94f);
            WalkBobPhase=FMath::Fmod(WalkBobPhase+Dt*Speed*(UE_TWO_PI/Stride),UE_TWO_PI);
        }
        const float Height=FMath::Cos(WalkBobPhase*2.f)*WalkBobWeight*Strength*3.2f;
        const float Sway=FMath::Sin(WalkBobPhase)*WalkBobWeight*Strength*1.6f;
        const float ContactTime=FMath::Max(0.f,ContactShakeUntil-Clock);
        const float ContactBob=bAllowCameraBob?FMath::Sin(Clock*53.f)*ContactTime*Strength*3.f:0.f;
        FirstPersonCamera->SetRelativeLocation(FVector(8.f,Sway,Pawn->BaseEyeHeight+Height+ContactBob));
        if(auto* Camera=Cast<UMemoryFirstPersonCamera>(FirstPersonCamera.Get()))
        {
            Camera->EyeBob=Height+ContactBob;
            const float Weight=WalkBobWeight*Strength;
            Camera->WalkSway=FRotator(FMath::Sin(WalkBobPhase*2.f)*Weight*.72f,0.f,
                FMath::Sin(WalkBobPhase)*Weight*.85f);
        }
    }
}
bool UMemoryPlayerInventory::AddFragment(const AMemoryFragment* Fragment)
{
    UStaticMesh* Model=Fragment?Fragment->ItemMesh->GetStaticMesh():nullptr;if(!Model)return false;
    AcquisitionOrder.Add(Model);
    for(auto& Entry:Entries)if(Entry.Model==Model){Entry.Count++;return true;}
    FMemoryInventoryEntry& Entry=Entries.AddDefaulted_GetRef();Entry.Model=Model;Entry.Count=1;
    CreateThumbnail(Entry,Fragment);return true;
}
int32 UMemoryPlayerInventory::GetCount(UStaticMesh* Model) const
{for(const auto& Entry:Entries)if(Entry.Model==Model)return Entry.Count;return 0;}
int32 UMemoryPlayerInventory::GetTotalCount() const
{int32 Total=0;for(const auto& Entry:Entries)Total+=Entry.Count;return Total;}
bool UMemoryPlayerInventory::RemoveRandomCollectedModel()
{
    TArray<int32> Held;
    for (int32 I=0; I<Entries.Num(); ++I) if (Entries[I].Count>0) Held.Add(I);
    return !Held.IsEmpty() && RemoveAtIndex(Held[FMath::RandRange(0,Held.Num()-1)], true);
}

bool UMemoryPlayerInventory::RemoveAtIndex(int32 Index, bool bRestoreInWorld)
{
    if (!Entries.IsValidIndex(Index) || Entries[Index].Count <= 0) return false;
    FMemoryInventoryEntry& Entry = Entries[Index];
    UStaticMesh* LostModel = Entry.Model;
    // Commit the inventory change only after the same item can be picked up in the world.
    if (bRestoreInWorld && UMemoryNarrativeSubsystem::UsesNarrative(GetWorld()))
    {
        auto* Narrative=GetWorld()->GetSubsystem<UMemoryNarrativeSubsystem>();
        if (!Narrative || !Narrative->RestoreLostItem(Cast<APlayerController>(GetOwner()),LostModel))return false;
    }
    --Entry.Count;
    for (int32 I=AcquisitionOrder.Num()-1; I>=0; --I)
        if (AcquisitionOrder[I]==LostModel) { AcquisitionOrder.RemoveAt(I); break; }
    UE_LOG(LogTemp,Display,TEXT("MEMORY_INVENTORY_LOST model=%s remaining=%d"),*GetNameSafe(LostModel),Entry.Count);
    if (Entry.Count==0)
    {
        if (IsValid(Entry.PreviewActor)) Entry.PreviewActor->Destroy();
        Entries.RemoveAt(Index);
    }
    return true;
}

bool UMemoryPlayerInventory::DropLatestCollectedModel(bool bRestoreInWorld)
{
    while (!AcquisitionOrder.IsEmpty())
    {
        UStaticMesh* Model = AcquisitionOrder.Last();
        const int32 Index = Entries.IndexOfByPredicate([Model](const FMemoryInventoryEntry& Entry) { return Entry.Model==Model && Entry.Count>0; });
        if (Index != INDEX_NONE) return RemoveAtIndex(Index, bRestoreInWorld);
        AcquisitionOrder.Pop();
    }
    return false;
}

void UMemoryPlayerInventory::ClearInventory()
{
    if(IsContactBlackoutActive())
    {
        if(auto* PC=Cast<APlayerController>(GetOwner());PC && PC->PlayerCameraManager)
            PC->PlayerCameraManager->StopCameraFade();
        ContactBlackoutStartedReal=-1.;
    }
    for (const auto& Entry : Entries) if (IsValid(Entry.PreviewActor)) Entry.PreviewActor->Destroy();
    Entries.Reset();
    AcquisitionOrder.Reset();
    EndInspection();
}

float UMemoryPlayerInventory::TriggerShadowContact()
{
    const bool bNarrative = UMemoryNarrativeSubsystem::UsesNarrative(GetWorld());
    const float Now = GetWorld()->TimeSeconds;
    if (bNarrative && Now < InvulnerableUntil) return BlackoutEndTime;
    APlayerController* PC = Cast<APlayerController>(GetOwner());
    if (bNarrative)
    {
        InvulnerableUntil = Now + 3.f;
        if(auto* Narrative=GetWorld()->GetSubsystem<UMemoryNarrativeSubsystem>())Narrative->NotifyShadowContact(PC);
        DropLatestCollectedModel(true);
        ContactShakeUntil = Now + .24f;
    }
    else RemoveRandomCollectedModel();
    BlackoutEndTime = Now + (bNarrative ? 2.f : .65f);
    if (PC && PC->PlayerCameraManager)
    {
        APlayerCameraManager* Camera = PC->PlayerCameraManager;
        const FLinearColor Color=FLinearColor::Black;
        if (bNarrative)
        {
            // The camera recovers even when a pause or item inspection stops world time.
            GetWorld()->GetTimerManager().ClearTimer(RestoreScreenTimer);
            ContactBlackoutStartedReal=FPlatformTime::Seconds();
            Camera->SetManualCameraFade(0.f,Color,false);
        }
        else
        {
            Camera->StartCameraFade(Camera->FadeAmount,1,.12f,Color,false,true);
            GetWorld()->GetTimerManager().SetTimer(RestoreScreenTimer,FTimerDelegate::CreateWeakLambda(Camera,[Camera,Color]()
            { Camera->StartCameraFade(1,0,.35f,Color,false,false); }),.3f,false);
        }
    }
    return BlackoutEndTime;
}

UTextureRenderTarget2D* UMemoryPlayerInventory::SetInspectionModel(UStaticMesh* Model,
    const TArray<UMaterialInterface*>& Materials, FRotator Rotation, bool bTransparent)
{
    EndInspection();
    APlayerController* PC = Cast<APlayerController>(GetOwner());
    if (!Model || !PC || !PC->IsLocalController() || !GetWorld()) return nullptr;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Params.ObjectFlags |= RF_Transient;
    InspectionOrigin = FVector(850000,850000,450000);
    InspectionActor = GetWorld()->SpawnActor<AActor>(InspectionOrigin,FRotator::ZeroRotator,Params);
    if (!InspectionActor) return nullptr;
    USceneComponent* Root = NewObject<USceneComponent>(InspectionActor);
    InspectionActor->SetRootComponent(Root);
    InspectionActor->AddInstanceComponent(Root);
    Root->RegisterComponent(); Root->SetWorldLocation(InspectionOrigin);
    InspectionMesh = NewObject<UStaticMeshComponent>(InspectionActor);
    InspectionMesh->SetupAttachment(Root);
    InspectionActor->AddInstanceComponent(InspectionMesh);
    InspectionMesh->SetMobility(EComponentMobility::Movable);
    InspectionMesh->SetStaticMesh(Model);
    InspectionMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    InspectionMesh->SetCanEverAffectNavigation(false);
    const float Scale = InspectionModelRadius / FMath::Max(1.f,Model->GetBounds().SphereRadius);
    InspectionMesh->SetRelativeScale3D(FVector(Scale));
    for (int32 I=0; I<Materials.Num(); ++I) if (Materials[I]) InspectionMesh->SetMaterial(I,Materials[I]);
    InspectionMesh->RegisterComponent();
    InspectionBaseRotation = Rotation;
    InspectionViewOffset=MemoryPreviewOffset(Model,Rotation,InspectionCameraOffset);
    InspectionYaw = InspectionPitch = 0.f; InspectionZoom = 1.f;
    for (const FVector& Offset : MemoryPreviewLightOffsets(InspectionViewOffset))
    {
        UPointLightComponent* Light = NewObject<UPointLightComponent>(InspectionActor);
        Light->SetupAttachment(Root);
        InspectionActor->AddInstanceComponent(Light);
        Light->SetIntensity(InspectionLightIntensity); Light->SetAttenuationRadius(InspectionLightRadius); Light->SetCastShadows(false);
        Light->RegisterComponent(); Light->SetWorldLocation(InspectionOrigin+Offset);
    }
    InspectionTexture = NewObject<UTextureRenderTarget2D>(this);
    InspectionTexture->RenderTargetFormat = bTransparent ? RTF_RGBA16f : RTF_RGBA8;
    InspectionTexture->ClearColor = bTransparent ? FLinearColor(0,0,0,1) : FLinearColor(.035f,.026f,.019f,1.f);
    InspectionTexture->InitAutoFormat(768,768);
    InspectionTexture->UpdateResourceImmediate(true);
    InspectionCapture = NewObject<USceneCaptureComponent2D>(InspectionActor);
    InspectionCapture->SetupAttachment(Root);
    InspectionActor->AddInstanceComponent(InspectionCapture);
    InspectionCapture->TextureTarget = InspectionTexture;
    InspectionCapture->CaptureSource = bTransparent ? SCS_SceneColorHDR : SCS_FinalColorLDR;
    InspectionCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    InspectionCapture->ShowOnlyComponents.Add(InspectionMesh);
    InspectionCapture->bCaptureEveryFrame = false;
    InspectionCapture->bCaptureOnMovement = false;
    InspectionCapture->PrimaryComponentTick.bTickEvenWhenPaused = true;
    InspectionCapture->ShowFlags.SetAtmosphere(false);
    InspectionCapture->ShowFlags.SetFog(false);
    InspectionCapture->ShowFlags.SetBloom(false);
    InspectionCapture->PostProcessSettings.bOverride_AutoExposureMethod = true;
    InspectionCapture->PostProcessSettings.AutoExposureMethod = AEM_Manual;
    InspectionCapture->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    InspectionCapture->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
    InspectionCapture->FOVAngle = InspectionFOV;
    InspectionCapture->RegisterComponent();
    InspectionWarmupUntilReal = FPlatformTime::Seconds() + 2.;
    NextInspectionCaptureReal = 0.;
    UpdateInspectionCapture();
    return InspectionTexture;
}

void UMemoryPlayerInventory::UpdateInspectionCapture()
{
    if (!IsValid(InspectionMesh) || !IsValid(InspectionCapture) || !InspectionMesh->GetStaticMesh()) return;
    const FQuat Rotation = FRotator(InspectionPitch,InspectionYaw,0.f).Quaternion() * InspectionBaseRotation.Quaternion();
    InspectionMesh->SetRelativeRotation(Rotation);
    const FVector Center = InspectionMesh->GetStaticMesh()->GetBounds().Origin * InspectionMesh->GetRelativeScale3D();
    InspectionMesh->SetRelativeLocation(-Rotation.RotateVector(Center));
    const FVector CameraOffset = InspectionViewOffset*InspectionZoom;
    InspectionCapture->SetWorldLocation(InspectionOrigin+CameraOffset);
    InspectionCapture->SetWorldRotation((-CameraOffset).Rotation());
    bInspectionCaptureDirty = true;
}

void UMemoryPlayerInventory::RotateInspection(FVector2D Delta)
{
    InspectionYaw += Delta.X*.45f;
    InspectionPitch = FMath::Clamp(InspectionPitch + Delta.Y*.45f,-85.f,85.f);
    UpdateInspectionCapture();
}

void UMemoryPlayerInventory::ZoomInspection(float Delta)
{
    InspectionZoom = FMath::Clamp(InspectionZoom - Delta*.08f,.55f,1.75f);
    UpdateInspectionCapture();
}

void UMemoryPlayerInventory::EndInspection()
{
    if (IsValid(InspectionActor)) InspectionActor->Destroy();
    InspectionActor=nullptr; InspectionMesh=nullptr; InspectionCapture=nullptr; InspectionTexture=nullptr;
    bInspectionCaptureDirty=false; InspectionWarmupUntilReal=0.; NextInspectionCaptureReal=0.;
}

void UMemoryPlayerInventory::TickFootsteps(APlayerController* PC, double RealTime)
{
    const APawn* Pawn=PC?PC->GetPawn():nullptr;
    const auto* Character=Cast<ACharacter>(Pawn);
    const bool bMoving=Character && FirstPersonCamera && PC->GetViewTarget()==Pawn && !PC->IsMoveInputIgnored() &&
        !UGameplayStatics::IsGamePaused(this) && Character->GetCharacterMovement()->IsMovingOnGround() && Pawn->GetVelocity().Size2D()>25.f;
    bRunningNoise=bMoving && !bSilentWalking && Pawn->ActorHasTag(TEXT("MemoryPlayerRunning"));
    if (!bMoving || bSilentWalking || !UMemoryNarrativeSubsystem::UsesNarrative(GetWorld()))
    {
        NextFootstepReal=0.;
        if (IsValid(FootstepAudio) && FootstepAudio->IsPlaying())FootstepAudio->Stop();
        return;
    }
    if (RealTime<NextFootstepReal)return;
    NextFootstepReal=RealTime+(bRunningNoise?.33:.47);
    if(bRunningNoise && !Pawn->ActorHasTag(TEXT("MemorySilentWalk")))
    {
        LastRunningFootstepTime=GetWorld()->GetTimeSeconds();
        LastRunningFootstepLocation=Pawn->GetActorLocation();
    }
    auto& Samples=bUseWoodFootsteps?WoodFootsteps:HardFloorFootsteps;
    if (Samples.IsEmpty() && RealTime>=NextFootstepLoadReal)
    {
        const TCHAR* Surface=bUseWoodFootsteps?TEXT("Wood"):TEXT("Concrete");
        for(int32 Index=1;Index<=3;++Index)
        {
            const FString Name=FString::Printf(TEXT("S_Footstep_%s_%d"),Surface,Index);
            const FString Path=TEXT("/Game/SYXcomponent/Narrative/Audio/Footsteps/")+Name+TEXT(".")+Name;
            if(auto* Sample=LoadObject<USoundWave>(nullptr,*Path,nullptr,LOAD_NoWarn))Samples.Add(Sample);
        }
        if(Samples.IsEmpty())NextFootstepLoadReal=RealTime+10.;
    }
    if(Samples.IsEmpty())return;
    int32 Step=FMath::RandHelper(Samples.Num());
    if(Samples.Num()>1 && Step==PreviousFootstep)Step=(Step+1)%Samples.Num();
    PreviousFootstep=Step;
    if (!IsValid(FootstepAudio))
    {
        FootstepAudio=NewObject<UAudioComponent>(GetOwner(),TEXT("MemoryPlayerFootsteps"));
        FootstepAudio->bAutoActivate=false;FootstepAudio->bAutoDestroy=false;FootstepAudio->bAllowSpatialization=false;
        GetOwner()->AddInstanceComponent(FootstepAudio);FootstepAudio->RegisterComponent();
    }
    // Rain suppresses AI hearing separately; its footsteps remain softly audible to the player.
    const float Weather=Pawn->ActorHasTag(TEXT("MemorySilentWalk"))?.55f:1.f;
    FootstepAudio->SetVolumeMultiplier(FMath::Clamp(FootstepVolume,0.f,1.f)*Weather*(bRunningNoise?.42f:.25f));
    FootstepAudio->SetSound(Samples[Step]);
    FootstepAudio->SetPitchMultiplier(FMath::FRandRange(.96f,1.04f));FootstepAudio->Play();
}

const FSlateBrush* UMemoryPlayerInventory::GetNarrativeItemImage(FName ItemID,UStaticMesh* Model,FRotator Rotation,bool bSilhouette,const FSlateBrush** BookIcon)
{
    if (BookIcon) *BookIcon = nullptr;
    if (ItemID.IsNone() || !IsValid(Model))return nullptr;
    UMaterialInterface* SilhouetteMaterial=nullptr;
    if(bSilhouette)
    {
        SilhouetteMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/WJYcomponent/Narrative/V13/Materials/M_MemorySilhouette.M_MemorySilhouette"),nullptr,LOAD_NoWarn);
        if(!SilhouetteMaterial)return nullptr; // Never expose original details when the override is unavailable.
    }
    const int32* ExistingIndex=NarrativeThumbnailIndices.Find(ItemID);
    const bool bExisting=ExistingIndex&&NarrativeThumbnails.IsValidIndex(*ExistingIndex);
    if(bExisting && NarrativeThumbnails[*ExistingIndex].Model==Model && NarrativeThumbnails[*ExistingIndex].bSilhouette==bSilhouette)
        if(const auto* Existing=NarrativeThumbnailBrushes.Find(ItemID))
        {
            if(BookIcon && bSilhouette)*BookIcon=NarrativeBookBrushes.FindRef(ItemID).Get();
            return Existing->Get();
        }
    if(!bExisting && NarrativeThumbnails.Num()>=36)return nullptr;
    const int32 Index=bExisting?*ExistingIndex:NarrativeThumbnails.Num();
    FMemoryInventoryEntry Entry;
    Entry.Model=Model;
    Entry.bSilhouette=bSilhouette;
    TArray<UMaterialInterface*> Materials;
    if(bSilhouette)Materials.Init(SilhouetteMaterial,FMath::Max(1,Model->GetStaticMaterials().Num()));
    static const TSoftObjectPtr<UMaterialInterface> PreviewMaterial(FSoftObjectPath(
        TEXT("/Game/UI/LM_UI/Inspect/M_Inspect_PhotoPreview.M_Inspect_PhotoPreview")));
    auto* TransparentMaterial=PreviewMaterial.LoadSynchronous();
    CreateModelThumbnail(Entry,Rotation,Materials,!TransparentMaterial,Index+9,!bSilhouette);
    if(!Entry.Thumbnail)return nullptr;
    // Revealed items appear in the HUD immediately. Masked thumbnails are
    // captured in small batches when the album first opens.
    if (!bSilhouette) Entry.ThumbnailCapture->CaptureScene();
    else Entry.ThumbnailWarmupUntilReal=0.;
    if(TransparentMaterial)
    {
        Entry.ThumbnailMaterial=UMaterialInstanceDynamic::Create(TransparentMaterial,this);
        Entry.ThumbnailMaterial->SetTextureParameterValue(TEXT("IconTexture"),Entry.Thumbnail);
    }
    TSharedPtr<FSlateBrush>& Brush=NarrativeThumbnailBrushes.FindOrAdd(ItemID);
    if(!Brush)Brush=MakeShared<FSlateBrush>();
    Brush->SetResourceObject(TransparentMaterial?static_cast<UObject*>(Entry.ThumbnailMaterial.Get()):Entry.Thumbnail.Get());
    Brush->ImageSize=FVector2D(256,256);Brush->DrawAs=ESlateBrushDrawType::Image;
    static const TSoftObjectPtr<UMaterialInterface> BookMaterial(FSoftObjectPath(
        TEXT("/Game/UI/LM_UI/Codex/M_Codex_Silhouette.M_Codex_Silhouette")));
    if(bSilhouette && TransparentMaterial)
        if(auto* IconMaterial=BookMaterial.LoadSynchronous())
        {
            Entry.BookIconMaterial=UMaterialInstanceDynamic::Create(IconMaterial,this);
            Entry.BookIconMaterial->SetTextureParameterValue(TEXT("IconTexture"),Entry.Thumbnail);
            TSharedPtr<FSlateBrush>& Mask=NarrativeBookBrushes.FindOrAdd(ItemID);
            if(!Mask)Mask=MakeShared<FSlateBrush>();
            Mask->SetResourceObject(Entry.BookIconMaterial);
            Mask->ImageSize=FVector2D(256,256);Mask->DrawAs=ESlateBrushDrawType::Image;
            if(BookIcon)*BookIcon=Mask.Get();
        }
    if (!Entry.BookIconMaterial)
        if (const auto* OldMask = NarrativeBookBrushes.Find(ItemID))
            (*OldMask)->SetResourceObject(nullptr);

    if (bExisting)
    {
        if (IsValid(NarrativeThumbnails[Index].PreviewActor))
            NarrativeThumbnails[Index].PreviewActor->Destroy();
        NarrativeThumbnails[Index]=MoveTemp(Entry);
    }
    else
    {
        NarrativeThumbnails.Add(MoveTemp(Entry));
        NarrativeThumbnailIndices.Add(ItemID,Index);
    }
    return Brush.Get();
}

void UMemoryPlayerInventory::CreateThumbnail(FMemoryInventoryEntry& Entry,const AMemoryFragment* Fragment)
{
    if (!Fragment || !Fragment->ItemMesh)return;
    TArray<UMaterialInterface*> Materials;
    for (int32 I=0;I<Fragment->ItemMesh->GetNumMaterials();++I)Materials.Add(Fragment->ItemMesh->GetMaterial(I));
    CreateModelThumbnail(Entry,Fragment->ItemMesh->GetRelativeRotation(),Materials,false,Entries.Num());
}

void UMemoryPlayerInventory::CreateModelThumbnail(FMemoryInventoryEntry& Entry,FRotator Rotation,const TArray<UMaterialInterface*>& Materials,bool bOpaque,int32 Slot,bool bInspectionFraming)
{
    APlayerController* PC=Cast<APlayerController>(GetOwner());if(!PC || !PC->IsLocalController() || !Entry.Model)return;
    UMaterialInterface* Material=ThumbnailBaseMaterial;
    if(!bOpaque && !Material)Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/WJYcomponent/MemoryItems/UI/M_MemoryInventoryIcon.M_MemoryInventoryIcon"));
    if(!bOpaque && !Material)return;
    FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;Params.ObjectFlags|=RF_Transient;
    const FVector PreviewOrigin(1000000,1000000,500000+Slot*1500);
    AActor* Preview=GetWorld()->SpawnActor<AActor>(PreviewOrigin,FRotator::ZeroRotator,Params);if(!Preview)return;
    Entry.PreviewActor=Preview;
    USceneComponent* Root=NewObject<USceneComponent>(Preview);Preview->SetRootComponent(Root);Preview->AddInstanceComponent(Root);
    Root->RegisterComponent();Root->SetWorldLocation(PreviewOrigin);
    UStaticMeshComponent* Mesh=NewObject<UStaticMeshComponent>(Preview);Mesh->SetupAttachment(Root);Preview->AddInstanceComponent(Mesh);
    Mesh->SetMobility(EComponentMobility::Movable);Mesh->SetStaticMesh(Entry.Model);Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);Mesh->SetCanEverAffectNavigation(false);
    const float ObjectRadius = bInspectionFraming ? InspectionModelRadius : 60.f;
    Mesh->SetRelativeRotation(Rotation);Mesh->SetRelativeScale3D(FVector(ObjectRadius/FMath::Max(1.f,Entry.Model->GetBounds().SphereRadius)));
    for(int32 I=0;I<Materials.Num();++I)if(Materials[I])Mesh->SetMaterial(I,Materials[I]);
    Mesh->RegisterComponent();Mesh->UpdateBounds();const FVector Center=Mesh->Bounds.Origin;
    const FVector ViewOffset=MemoryPreviewOffset(Entry.Model,Rotation,bInspectionFraming ? InspectionCameraOffset : FVector(125,-200,85));
    for(const FVector& Offset:MemoryPreviewLightOffsets(ViewOffset))
    {
        UPointLightComponent* Light=NewObject<UPointLightComponent>(Preview);Light->SetupAttachment(Root);Preview->AddInstanceComponent(Light);
        Light->SetIntensity(bInspectionFraming ? InspectionLightIntensity : 16000.f);Light->SetAttenuationRadius(bInspectionFraming ? InspectionLightRadius : 600.f);Light->SetCastShadows(false);Light->RegisterComponent();Light->SetWorldLocation(Center+Offset);
    }
    Entry.Thumbnail=NewObject<UTextureRenderTarget2D>(this);Entry.Thumbnail->RenderTargetFormat=bOpaque?RTF_RGBA8:RTF_RGBA16f;
    Entry.Thumbnail->ClearColor=bOpaque?FLinearColor(.075f,.055f,.038f,1.f):FLinearColor(0,0,0,1);
    Entry.Thumbnail->InitAutoFormat(256,256);Entry.Thumbnail->UpdateResourceImmediate(true);
    USceneCaptureComponent2D* Capture=NewObject<USceneCaptureComponent2D>(Preview);Capture->SetupAttachment(Root);Preview->AddInstanceComponent(Capture);
    Capture->TextureTarget=Entry.Thumbnail;Capture->CaptureSource=bOpaque?SCS_FinalColorLDR:SCS_SceneColorHDR;
    Capture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;Capture->ShowOnlyComponents.Add(Mesh);
    Capture->bCaptureEveryFrame=false;Capture->bCaptureOnMovement=false;Capture->FOVAngle=bInspectionFraming ? InspectionFOV : 40.f;
    Capture->PrimaryComponentTick.bTickEvenWhenPaused=true;
    Capture->ShowFlags.SetAtmosphere(false);Capture->ShowFlags.SetFog(false);Capture->ShowFlags.SetBloom(false);
    if (bOpaque || bInspectionFraming)
    {
        Capture->PostProcessSettings.bOverride_AutoExposureMethod=true;Capture->PostProcessSettings.AutoExposureMethod=AEM_Manual;
        Capture->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure=true;Capture->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure=false;
    }
    Capture->RegisterComponent();
    Capture->SetWorldLocation(Center+ViewOffset);Capture->SetWorldRotation((-ViewOffset).Rotation());
    Entry.ThumbnailCapture=Capture;Entry.ThumbnailWarmupUntilReal=FPlatformTime::Seconds()+(bOpaque?3.:2.);NextThumbnailCaptureReal=0.;
    if(!bOpaque){Entry.ThumbnailMaterial=UMaterialInstanceDynamic::Create(Material,this);Entry.ThumbnailMaterial->SetTextureParameterValue(TEXT("IconTexture"),Entry.Thumbnail);}
}
void UMemoryPlayerInventory::EndPlay(const EEndPlayReason::Type Reason)
{
    ClearInventory();
    if (IsValid(FootstepAudio)){FootstepAudio->Stop();FootstepAudio->DestroyComponent();FootstepAudio=nullptr;}
    for (const auto& Entry:NarrativeThumbnails)if(IsValid(Entry.PreviewActor))Entry.PreviewActor->Destroy();
    NarrativeBookBrushes.Reset();NarrativeThumbnailBrushes.Reset();NarrativeThumbnailIndices.Reset();NarrativeThumbnails.Reset();
    Super::EndPlay(Reason);
}
void AMemoryInventoryHUD::DrawHUD()
{
    Super::DrawHUD();if(!Canvas || !PlayerOwner)return;
    // Narrative play presents current-run progress in Slate.
    if(UMemoryNarrativeSubsystem::UsesNarrative(GetWorld()))return;
    auto* Inventory=PlayerOwner->FindComponentByClass<UMemoryPlayerInventory>();if(!Inventory)return;
    if(GetWorld()->TimeSeconds<Inventory->BlackoutEndTime)return;
    const float Scale=FMath::Clamp(Canvas->ClipY/720.f,.75f,2.f),Width=154*Scale,Height=58*Scale,Margin=20*Scale;
    const int32 Rows=FMath::Max(1,FMath::FloorToInt((Canvas->ClipY-2*Margin)/Height));int32 I=0;
    for(const auto& Entry:Inventory->Entries)
    {
        if(Entry.Count<=0)continue;
        const float X=Canvas->ClipX-Margin-Width-(I/Rows)*(Width+8*Scale),Y=Margin+(I%Rows)*Height;
        DrawRect(FLinearColor(.025f,.04f,.065f,.72f),X,Y,Width,Height-4*Scale);
        const float IconSize = 50.f * Scale;
        if(Entry.ThumbnailMaterial)DrawMaterial(Entry.ThumbnailMaterial,X+3*Scale,Y+2*Scale,IconSize,IconSize,0,0,1,1);
        DrawText(FString::Printf(TEXT(": %d"),Entry.Count),FLinearColor::White,X+IconSize+11*Scale,Y+15*Scale,GEngine->GetMediumFont(),1.25f*Scale);
        I++;
    }
}
bool UMemoryPlayerWorldSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{return Type==EWorldType::Game || Type==EWorldType::PIE;}
void UMemoryPlayerWorldSubsystem::Tick(float)
{
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It)
        if(APlayerController* PC=It->Get();PC && PC->IsLocalController())UMemoryPlayerInventory::FindOrCreate(PC);
}
