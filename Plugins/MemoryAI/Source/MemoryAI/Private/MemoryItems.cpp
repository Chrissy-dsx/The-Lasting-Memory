#include "MemoryItems.h"
#include "MemoryLocalization.h"
#include "MemoryCharacters.h"
#include "MemoryPlayer.h"
#include "MemoryNarrative.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "PhysicsEngine/BodySetup.h"

AMemoryFragment::AMemoryFragment()
{
    PrimaryActorTick.bCanEverTick=true;
    PickupTrigger=CreateDefaultSubobject<USphereComponent>(TEXT("PickupTrigger"));SetRootComponent(PickupTrigger);
    PickupTrigger->SetSphereRadius(PickupRadius);PickupTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    PickupTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);PickupTrigger->SetCollisionResponseToChannel(ECC_Pawn,ECR_Overlap);
    PickupTrigger->SetGenerateOverlapEvents(true);PickupTrigger->SetCanEverAffectNavigation(false);
    PickupTrigger->OnComponentBeginOverlap.AddDynamic(this,&AMemoryFragment::OnPickupOverlap);
    ItemMesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));ItemMesh->SetupAttachment(PickupTrigger);
    ItemMesh->SetMobility(EComponentMobility::Movable);
    ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);ItemMesh->SetCanEverAffectNavigation(false);
    ItemMesh->SetRenderCustomDepth(false);
    ItemMesh->SetCustomDepthStencilValue(0);
    Tags.Add(TEXT("MemoryFragment"));
}
void AMemoryFragment::RefreshPickupTrigger()
{
    DisablePickupHighlight();
    ItemMesh->SetMobility(EComponentMobility::Movable);
    if (bNarrativePickup)
    {
        PickupTrigger->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        const UBodySetup* Body = ItemMesh->GetBodySetup();
        const bool bHasSimpleCollision = Body && Body->AggGeom.GetElementCount() > 0 &&
            Body->CollisionTraceFlag != CTF_UseComplexAsSimple;
        ItemMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
        ItemMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
        ItemMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        ItemMesh->SetGenerateOverlapEvents(false);
        ItemMesh->SetCollisionEnabled(bHasSimpleCollision && !bCollected ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
        return;
    }
    // The pickup sphere remains an overlap. Only the inner visible mesh blocks pawns.
    ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    ItemMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
    ItemMesh->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
    PickupTrigger->SetSphereRadius(PickupRadius);
}
void AMemoryFragment::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    if (bNarrativePickup) ApplyNarrativeAppearance();
    RefreshPickupTrigger();
}
void AMemoryFragment::BeginPlay()
{
    Super::BeginPlay();
    if (bNarrativePickup) ApplyNarrativeAppearance();
    RefreshPickupTrigger();
}
void AMemoryFragment::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(bCollected)return;
    constexpr float RoomPickupDegreesPerSecond=45.f;
    const float SpinSpeed=bRotateRoomPickup?RoomPickupDegreesPerSecond:RotationDegreesPerSecond;
    if((bRotateRoomPickup || (bRotateItem && !bKnownMemory)) && !FMath::IsNearlyZero(SpinSpeed))
        AddActorWorldRotation(FRotator(0,SpinSpeed*DeltaSeconds,0));
    if (bNarrativePickup)
    {
        const float Bob = bKnownMemory ? 0.f : FMath::Sin(GetGameTimeSinceCreation()*PI)*3.f;
        ItemMesh->SetRelativeLocation(BaseMeshLocation+FVector(0,0,Bob));
    }
}
void AMemoryFragment::OnPickupOverlap(UPrimitiveComponent*,AActor* Other,UPrimitiveComponent*,int32,bool,const FHitResult&)
{
    if (!bNarrativePickup) Collect(Cast<APawn>(Other));
}
bool AMemoryFragment::Collect(APawn* Collector)
{
    if(bNarrativePickup || bCollected || !IsValid(Collector) || !Collector->IsPlayerControlled())return false;
    // SpawnActor dispatches initial overlaps before PCG's post-spawn callback
    // can configure a chapter fragment for hold-to-pick-up.
    if(const auto* Narrative=GetWorld()->GetSubsystem<UMemoryNarrativeSubsystem>();
        Narrative && Narrative->IsPlacingChapterItems())return false;
    if(FVector::DistSquared(GetActorLocation(),Collector->GetActorLocation())>FMath::Square(PickupRadius+100.f))return false;
    bCollected=true;PickupTrigger->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if(auto* PC=Cast<APlayerController>(Collector->GetController()))
        if(auto* Inventory=UMemoryPlayerInventory::FindOrCreate(PC))Inventory->AddFragment(this);
    if(GEngine)GEngine->AddOnScreenDebugMessage(-1,2,FColor::Yellow,MemoryLocalization::String(TEXT("已拾取记忆碎片")));
    UE_LOG(LogTemp,Display,TEXT("MEMORY_FRAGMENT_COLLECTED %s"),*GetName());Destroy();return true;
}

FMemoryNarrativePickup& AMemoryFragment::OnNarrativeCollected()
{
    static FMemoryNarrativePickup Event;
    return Event;
}

bool AMemoryFragment::ConfigureNarrativeItem(const FMemoryItemDefinition& Item)
{
    if (bCollected || IsActorBeingDestroyed() || !Item.IsUsable())
    {
        return false;
    }
    bNarrativePickup = true;
    NarrativeItem = Item;
    ApplyNarrativeAppearance();
    RefreshPickupTrigger();
    return true;
}

void AMemoryFragment::ApplyNarrativeAppearance()
{
    if (!NarrativeItem.IsUsable())
    {
        return;
    }

    UStaticMesh* Mesh = NarrativeItem.Mesh.Get();
    const FBoxSphereBounds Bounds = Mesh->GetBounds();
    const float Scale = NarrativeItem.DisplaySize / (2.f * Bounds.BoxExtent.GetMax());
    const FQuat Rotation = NarrativeItem.DisplayRotation.Quaternion();
    const FBox RotatedBounds = FBox(Bounds.Origin - Bounds.BoxExtent, Bounds.Origin + Bounds.BoxExtent)
        .TransformBy(FTransform(Rotation, FVector::ZeroVector, FVector(Scale)));
    const FVector Center = RotatedBounds.GetCenter();

    // Imported meshes can have distant pivots; the actor remains at the sampled ground point.
    // Move the visible bounds above it and remove the legacy star's Blueprint overrides.
    ItemMesh->SetStaticMesh(Mesh);
    ItemMesh->EmptyOverrideMaterials();
    ItemMesh->SetForceDisableNanite(ItemMesh->GetMaterials().ContainsByPredicate([](const UMaterialInterface* Material)
        { return Material && IsTranslucentBlendMode(Material->GetBlendMode()); }));
    ItemMesh->SetRelativeTransform(FTransform(Rotation, FVector(-Center.X, -Center.Y, 28.0 - RotatedBounds.Min.Z), FVector(Scale)));
    RotationDegreesPerSecond = 30.f;
    BaseMeshLocation=ItemMesh->GetRelativeLocation()-FVector(0,0,8.f);
    if(!MemoryTone && GetWorld() && GetWorld()->IsGameWorld())
    {
        USoundBase* Tone=LoadObject<USoundBase>(nullptr,TEXT("/Game/WJYcomponent/Narrative/V13/Audio/S_ItemChime.S_ItemChime"));
        if(Tone)
        {
            MemoryTone=NewObject<UAudioComponent>(this,TEXT("MemoryTone"));AddInstanceComponent(MemoryTone);
            MemoryTone->SetupAttachment(PickupTrigger);MemoryTone->SetSound(Tone);MemoryTone->bAutoDestroy=false;
            MemoryTone->bOverrideAttenuation=true;MemoryTone->AttenuationOverrides.bAttenuate=true;
            MemoryTone->AttenuationOverrides.AttenuationShapeExtents=FVector(100);
            MemoryTone->AttenuationOverrides.FalloffDistance=900;MemoryTone->SetVolumeMultiplier(.075f);
            MemoryTone->RegisterComponent();MemoryTone->Play();
        }
    }
}


void AMemoryFragment::DisablePickupHighlight()
{
    // Clear effects inherited from the legacy memory-star Blueprint before applying our own.
    TInlineComponentArray<UPrimitiveComponent*> Primitives(this);
    for (UPrimitiveComponent* Primitive : Primitives)
    {
        Primitive->SetRenderCustomDepth(false);
        Primitive->SetCustomDepthStencilValue(0);
    }
    TInlineComponentArray<UPointLightComponent*> Lights(this);
    for (UPointLightComponent* Light : Lights)
    {
        if (Light->GetName().StartsWith(TEXT("MemoryGlow")))
        {
            Light->SetIntensity(0.f);
            Light->SetVisibility(false);
        }
    }
    if (MemoryGlow)
    {
        MemoryGlow->SetIntensity(0.f);
        MemoryGlow->SetVisibility(false);
        MemoryGlow->DestroyComponent();
        MemoryGlow=nullptr;
    }
}

void AMemoryFragment::SetNarrativeVisualState(bool bKnown,bool bFocused,float Highlight)
{
    bKnownMemory=bKnown;
    if(MemoryTone) MemoryTone->SetVolumeMultiplier(bKnown?0.f:.075f*ChimeVolumeScale);

    const float Strength = FMath::Clamp(Highlight, 0.f, 1.f);
    const bool bHighlighted = bNarrativePickup && !bCollected && Strength > 0.f;
    ItemMesh->SetCustomDepthStencilValue(bHighlighted ? (NarrativeItem.bIsKeyMemory ? 2 : 1) : 0);
    ItemMesh->SetRenderCustomDepth(bHighlighted);

    if(bHighlighted && !MemoryGlow && GetWorld() && GetWorld()->IsGameWorld())
    {
        MemoryGlow = NewObject<UPointLightComponent>(this);
        AddInstanceComponent(MemoryGlow);
        MemoryGlow->SetupAttachment(PickupTrigger);
        MemoryGlow->SetRelativeLocation(PickupTrigger->GetComponentTransform().InverseTransformPosition(ItemMesh->Bounds.Origin)
            + FVector(0, 0, 22.f));
        MemoryGlow->SetMobility(EComponentMobility::Movable);
        MemoryGlow->SetCastShadows(false);
        MemoryGlow->SetUseInverseSquaredFalloff(false);
        MemoryGlow->SetLightFalloffExponent(2.f);
        MemoryGlow->SetAttenuationRadius(150.f);
        MemoryGlow->SetLightColor(NarrativeItem.bIsKeyMemory ? FLinearColor(1.f, .86f, .58f) : FLinearColor(1.f, .64f, .3f));
        MemoryGlow->RegisterComponent();
    }
    if(MemoryGlow)
    {
        MemoryGlow->SetVisibility(bHighlighted);
        MemoryGlow->SetIntensity(3.5f * Strength * (bFocused ? 1.5f : 1.f));
    }
}

void AMemoryFragment::SetNarrativeDay(int32 DayModifier)
{
    ChimeVolumeScale=DayModifier==2?.30f:1.f;
    if(MemoryTone)MemoryTone->SetVolumeMultiplier(bKnownMemory?0.f:.075f*ChimeVolumeScale);
}

void AMemoryFragment::SetSeatPickupRider(APlayerController* Rider)
{
    bSeatPickup = true;
    SeatPickupRider = Rider;
}

bool AMemoryFragment::CanBeCollectedBy(const APlayerController* Collector) const
{
    return !bSeatPickup || (SeatPickupRider.IsValid() && SeatPickupRider.Get() == Collector);
}

bool AMemoryFragment::TryCollect(APlayerController* Collector)
{
    APawn* Pawn = IsValid(Collector) ? Collector->GetPawn() : nullptr;
    if (!CanBeCollectedBy(Collector) || !bNarrativePickup || bCollected || IsActorBeingDestroyed() || !NarrativeItem.IsUsable() || !IsValid(Pawn) ||
        Pawn->GetWorld() != GetWorld() || Pawn->GetController() != Collector ||
        FVector::DistSquared(ItemMesh->Bounds.Origin, Pawn->GetActorLocation()) > FMath::Square(NarrativePickupDistance))
    {
        return false;
    }

    // Commit once before inventory work or delegates can call back into pickup code.
    bCollected = true;
    UMemoryPlayerInventory* Inventory = UMemoryPlayerInventory::FindOrCreate(Collector);
    if (!Inventory || !Inventory->AddFragment(this))
    {
        bCollected = false;
        return false;
    }

    PickupTrigger->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ItemMesh->SetVisibility(false);
    if(MemoryGlow)MemoryGlow->SetVisibility(false);
    const FMemoryItemDefinition CollectedItem = NarrativeItem;
    UE_LOG(LogTemp, Display, TEXT("MEMORY_NARRATIVE_ITEM_COLLECTED id=%s key=%d count=%d"),
        *CollectedItem.ItemID.ToString(), CollectedItem.bIsKeyMemory, Inventory->GetTotalCount());
    OnNarrativeCollected().Broadcast(Collector, CollectedItem);
    Destroy();
    return true;
}

FString UMemoryItemsSetup::RunChecks(UObject* WorldContextObject)
{
    UWorld* W=GEngine->GetWorldFromContextObject(WorldContextObject,EGetWorldErrorMode::ReturnNull);if(!W)return TEXT("FAIL: no world");
    FActorSpawnParameters P;P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ACharacter* Pawn=W->SpawnActor<ACharacter>(FVector(100000,100000,10000),FRotator::ZeroRotator,P);
    APlayerController* Controller=W->SpawnActor<APlayerController>();Controller->Possess(Pawn);
    APlayerState* PlayerState=W->SpawnActor<APlayerState>();Pawn->SetPlayerState(PlayerState);
    AMemoryFragment* Yellow=W->SpawnActor<AMemoryFragment>(Pawn->GetActorLocation()+FVector(1000,0,0),FRotator::ZeroRotator,P);
    Yellow->PickupTrigger->SetCollisionEnabled(ECollisionEnabled::NoCollision);Yellow->SetActorLocation(Pawn->GetActorLocation());
    const bool Passed=Yellow->Collect(Pawn) && Yellow->bCollected && !Yellow->Collect(Pawn);
    if(IsValid(Yellow))Yellow->Destroy();
    Controller->UnPossess();Controller->Destroy();Pawn->Destroy();PlayerState->Destroy();
    return Passed?TEXT("PASS: memory star collected once"):TEXT("FAIL: pickup rules");
}
