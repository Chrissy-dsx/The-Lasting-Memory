#include "MemoryCharacters.h"
#include "MemoryItems.h"
#include "MemoryPlayer.h"
#include "Camera/CameraComponent.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "HighResScreenshot.h"
#include "Misc/Paths.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "UObject/UObjectIterator.h"

// Opt-in integration fixture; never runs in ordinary Play or Simulate.
void TickGroundContactValidation(UWorld* W)
{
    static int32 Stage=0;static float Started=0;
    static bool Passed=true,Black=false,Animated=false,DelayedSmoke=false;
    static bool PreBlackChecked=false,IconShot=false;static int32 Contacts=0;
    static TWeakObjectPtr<AForgettingShadow> Shadow;
    static TWeakObjectPtr<ATuanziCompanion> Cat;
    static TWeakObjectPtr<UNiagaraComponent> Smoke;
    static float LastAnimTime=0;
    auto Check=[&](bool OK,const TCHAR* Label){Passed &= OK;UE_LOG(LogTemp,Display,TEXT("NPC_GROUND_CONTACT_CHECK %s %s"),Label,OK?TEXT("PASS"):TEXT("FAIL"));};
    APlayerController* PC=UGameplayStatics::GetPlayerController(W,0);
    APawn* Player=PC?PC->GetPawn():nullptr;
    if(Stage==0 && W->TimeSeconds>3 && Player && PC->PlayerCameraManager)
    {
        FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        const FVector Origin(100000,100000,10000);
        AStaticMeshActor* Floor=W->SpawnActor<AStaticMeshActor>(Origin-FVector(0,0,50),FRotator::ZeroRotator,Params);
        Floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
        Floor->SetActorScale3D(FVector(20,20,1));Floor->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Player->SetActorLocation(Origin+FVector(0,0,Player->GetSimpleCollisionHalfHeight()+3));
        auto* Inventory=UMemoryPlayerInventory::FindOrCreate(PC);
        Check(Inventory->FirstPersonCamera && Inventory->FirstPersonCamera->IsActive() && Inventory->FirstPersonCamera->GetAttachParent()==Player->GetRootComponent(),TEXT("first_person_camera"));
        Check(Cast<AMemoryInventoryHUD>(PC->GetHUD())!=nullptr,TEXT("inventory_hud"));
        Check(Inventory->GetTotalCount()==0 && Inventory->Entries.IsEmpty(),TEXT("empty_inventory_hidden"));
        UClass* FragmentClass=LoadClass<AMemoryFragment>(nullptr,TEXT("/Game/WJYcomponent/MemoryItems/BP_MemoryFragment.BP_MemoryFragment_C"));
        for(int32 I=0;I<3;I++)
        {
            AMemoryFragment* Item=W->SpawnActor<AMemoryFragment>(FragmentClass,Player->GetActorLocation()+FVector(180,0,0),FRotator::ZeroRotator,Params);
            if(I==2)Item->ItemMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
            Check(Item->Collect(Player),TEXT("pickup_adds_inventory"));
            Check(!Item->Collect(Player),TEXT("duplicate_pickup_rejected"));
        }
        Check(Inventory->GetTotalCount()==3 && Inventory->Entries.Num()==2,TEXT("counts_group_by_model"));
        Check(Inventory->Entries.Num()==2 && Inventory->Entries[0].ThumbnailMaterial && Inventory->Entries[1].ThumbnailMaterial,TEXT("model_thumbnail_materials"));
        UClass* CatClass=LoadClass<ATuanziCompanion>(nullptr,TEXT("/Game/WJYcomponent/MemoryAI/DANGO/Blueprints/BP_Tuanzi.BP_Tuanzi_C"));
        Cat=W->SpawnActor<ATuanziCompanion>(CatClass,Origin+FVector(200,0,48),FRotator::ZeroRotator,Params);
        if(!Cat.IsValid()){Check(false,TEXT("cat_spawn"));FPlatformMisc::RequestExit(false);return;}
        Check(Cat->HoverOffset==0 && Cat->HoverAmplitude==0,TEXT("grounded_no_hover"));
        const auto Bounds=Cat->SpiritVisual->GetSkeletalMeshAsset()->GetBounds();
        const float Bottom=Cat->SpiritVisual->GetRelativeLocation().Z+(Bounds.Origin.Z-Bounds.BoxExtent.Z)*Cat->SpiritVisual->GetRelativeScale3D().Z;
        Check(FMath::Abs(Bottom+Cat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())<.1f,TEXT("mesh_at_capsule_floor"));
        for(int32 I=0;I<3;I++)
        {
            Cat->GetCharacterMovement()->Velocity=FVector(I==0?0.f:(I==1?200.f:500.f),0,0);Cat->Tick(.01f);
            UAnimSingleNodeInstance* Anim=Cat->SpiritVisual->GetSingleNodeInstance();
            Check(Anim && Anim->GetAnimationAsset()==(I==0?Cat->IdleAnimation.Get():(I==1?Cat->MoveAnimation.Get():Cat->FastMoveAnimation.Get())),I==0?TEXT("idle_asset"):(I==1?TEXT("walk_asset"):TEXT("run_asset")));
        }
        LastAnimTime=Cat->SpiritVisual->GetSingleNodeInstance()->GetCurrentTime();
        UClass* GhostClass=LoadClass<AForgettingShadow>(nullptr,TEXT("/Game/WJYcomponent/MemoryAI/SHADOW_OF_FORGETTING/Blueprints/BP_ForgettingShadow.BP_ForgettingShadow_C"));
        Shadow=W->SpawnActor<AForgettingShadow>(GhostClass,Origin+FVector(500,0,73),FRotator::ZeroRotator,Params);
        Check(Shadow.IsValid(),TEXT("shadow_spawn"));if(!Shadow.IsValid()){FPlatformMisc::RequestExit(false);return;}
        Check(!Shadow->TryTouchPlayer(Player),TEXT("distant_no_contact"));
        Check(!Shadow->TryTouchPlayer(Cat.Get()),TEXT("companion_not_player"));
        // Allow the two thumbnail captures to render before taking a HUD screenshot.
        Started=W->TimeSeconds;Stage=3;
    }
    if(Stage==3 && W->TimeSeconds-Started>1.5f)
    {
        auto* Inventory=UMemoryPlayerInventory::FindOrCreate(PC);int32 Index=0;
        for(const auto& Entry:Inventory->Entries)
        {
            TArray<FColor> Pixels;Entry.Thumbnail->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
            int32 Colored=0,MinA=255,MaxA=0;
            for(const auto& Pixel:Pixels){Colored+=(Pixel.R>3 || Pixel.G>3 || Pixel.B>3);MinA=FMath::Min(MinA,int32(Pixel.A));MaxA=FMath::Max(MaxA,int32(Pixel.A));}
            UE_LOG(LogTemp,Display,TEXT("MEMORY_THUMBNAIL_PIXELS index=%d colored=%d alpha=%d..%d"),Index,Colored,MinA,MaxA);
            Check(Colored>200,TEXT("thumbnail_has_model_pixels"));
            TArray<uint8> PNG;FImageUtils::CompressImageArray(256,256,Pixels,PNG);
            FFileHelper::SaveArrayToFile(PNG,*(FPaths::ProjectSavedDir()/FString::Printf(TEXT("MemoryInventoryIcon%d.png"),Index++)));
        }
        if(!IconShot){FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("MemoryInventoryHUD.png"),true,false);IconShot=true;Started=W->TimeSeconds;Stage=4;}
    }
    if(Stage==4 && W->TimeSeconds-Started>.3f)
    {
        const FVector Home=Shadow->GetActorLocation()-FVector::UpVector*Shadow->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        Shadow->ConfigurePCGPatrol({Home,Home+FVector(140,0,0)},Player->GetActorLocation()-FVector(1500,0,0),false);
        Shadow->State=EMemoryShadowState::Chase;
        Shadow->SetActorLocation(Player->GetActorLocation());
        Check(Shadow->TryTouchPlayer(Player),TEXT("player_contact"));
        Check(!Shadow->TryTouchPlayer(Player),TEXT("contact_once"));
        auto* Inventory=UMemoryPlayerInventory::FindOrCreate(PC);
        Check(Inventory->GetTotalCount()==2,TEXT("contact_loses_exactly_one"));
        Check(Shadow->bContactTriggered && !Shadow->bDissipating,TEXT("wait_for_blackout_before_smoke"));
        Check(!Shadow->TryObstacleJump(Player->GetActorLocation(),true),TEXT("no_contact_jump"));
        Check(Shadow->GetVelocity().IsNearlyZero(),TEXT("contact_stops_velocity"));
        Contacts=1;Started=W->TimeSeconds;Stage=1;
    }
    if(Stage==1)
    {
        const float Elapsed=W->TimeSeconds-Started;
        if(PC && PC->PlayerCameraManager)Black |= PC->PlayerCameraManager->FadeAmount>.9f;
        if(Elapsed>.2f && Elapsed<.6f && !PreBlackChecked)
        {Check(Shadow.IsValid() && !Shadow->bDissipating,TEXT("no_smoke_during_blackout"));PreBlackChecked=true;}
        if(Shadow.IsValid() && Shadow->bDissipating && !DelayedSmoke)
        {
            Check(PC->PlayerCameraManager->FadeAmount<.01f,TEXT("smoke_after_screen_restored"));
            for(TObjectIterator<UNiagaraComponent> It;It;++It)if(It->GetWorld()==W && It->GetAsset()==Shadow->DisappearSmoke){Smoke=*It;break;}
            Check(Shadow->GetContactVapor()!=nullptr,TEXT("delayed_smoke_spawned"));DelayedSmoke=true;
        }
        if(Cat.IsValid())if(auto* Anim=Cat->SpiritVisual->GetSingleNodeInstance())Animated |= FMath::Abs(Anim->GetCurrentTime()-LastAnimTime)>.01f;
        if(Elapsed>4.9f)
        {
            Check(Animated,TEXT("animation_time_advances"));Check(Black,TEXT("black_flash"));
            Check(PC && PC->PlayerCameraManager && PC->PlayerCameraManager->FadeAmount<.01f,TEXT("screen_restored"));
            Check(Shadow.IsValid() && Shadow->ContactPhase==EMemoryShadowContactPhase::Active && !Shadow->IsHidden(),TEXT("same_shadow_returned_to_patrol"));Check(!Smoke.IsValid() && Shadow.IsValid() && Shadow->GetContactVapor()==nullptr,TEXT("smoke_cleaned_up"));
            auto* Inventory=UMemoryPlayerInventory::FindOrCreate(PC);
            FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            UClass* GhostClass=LoadClass<AForgettingShadow>(nullptr,TEXT("/Game/WJYcomponent/MemoryAI/SHADOW_OF_FORGETTING/Blueprints/BP_ForgettingShadow.BP_ForgettingShadow_C"));
            for(int32 I=0;I<3;I++)
            {
                AForgettingShadow* Extra=W->SpawnActor<AForgettingShadow>(GhostClass,Player->GetActorLocation()+FVector(500,0,0),FRotator::ZeroRotator,Params);
                const FVector Floor=Extra->GetActorLocation()-FVector::UpVector*Extra->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
                Extra->ConfigurePCGPatrol({Floor,Floor+FVector(140,0,0)},Player->GetActorLocation()-FVector(1500,0,0),false);
                Extra->State=EMemoryShadowState::Chase;
                Extra->SetActorLocation(Player->GetActorLocation());
                const int32 Before=Inventory->GetTotalCount();
                Check(Extra->TryTouchPlayer(Player),TEXT("repeat_contact"));
                Check(Inventory->GetTotalCount()==FMath::Max(0,Before-1),TEXT("repeat_contact_count"));
                Check(!Extra->TryTouchPlayer(Player),TEXT("repeat_contact_only_once"));Contacts++;
            }
            Check(Inventory->Entries.IsEmpty() && Inventory->GetTotalCount()==0,TEXT("zero_models_removed_from_hud"));
            Started=W->TimeSeconds;Stage=5;
        }
    }
    if(Stage==5 && W->TimeSeconds-Started>5.1f)
    {
        Check(PC->PlayerCameraManager->FadeAmount<.01f,TEXT("consecutive_contacts_restore_screen"));
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("MemoryInventoryEmptyHUD.png"),true,false);
        UE_LOG(LogTemp,Display,TEXT("NPC_GROUND_CONTACT_RESULT %s contacts=%d"),Passed?TEXT("PASS"):TEXT("FAIL"),Contacts);Stage=6;Started=W->TimeSeconds;
    }
    if(Stage==6 && W->TimeSeconds-Started>.2f){Stage=2;FPlatformMisc::RequestExit(false);}
    if(W->TimeSeconds>60 && Stage<2){UE_LOG(LogTemp,Error,TEXT("NPC_GROUND_CONTACT_RESULT TIMEOUT"));FPlatformMisc::RequestExit(false);}
}
