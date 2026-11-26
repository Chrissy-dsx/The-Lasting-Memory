#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MemoryItemLibrary.h"
#include "MemoryItems.generated.h"
class UStaticMeshComponent;
class USphereComponent;
class APlayerController;
class UPointLightComponent;
class UAudioComponent;

DECLARE_MULTICAST_DELEGATE_TwoParams(FMemoryNarrativePickup, APlayerController*, const FMemoryItemDefinition&);

UCLASS(Blueprintable)
class MEMORYAI_API AMemoryFragment : public AActor
{
    GENERATED_BODY()
public:
    AMemoryFragment();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void OnConstruction(const FTransform& Transform) override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,Category="Memory") TObjectPtr<UStaticMeshComponent> ItemMesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,Category="Memory") TObjectPtr<USphereComponent> PickupTrigger;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Item") float PickupRadius=95.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Item|Rotation") bool bRotateItem=true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Item|Rotation") float RotationDegreesPerSecond=60.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory Item") bool bCollected=false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory Item") TObjectPtr<AActor> SourceRoom;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Item|Narrative") bool bNarrativePickup=false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Memory Item|Narrative", meta=(ClampMin="0")) float NarrativePickupDistance=250.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,Category="Memory") float RecallProgress=0.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Memory Item|Narrative") FMemoryItemDefinition NarrativeItem;
    UFUNCTION(BlueprintCallable, Category="Memory Item") bool Collect(APawn* Collector);
    UFUNCTION(BlueprintCallable, Category="Memory Item|Narrative") bool TryCollect(APlayerController* Collector);
    UFUNCTION(BlueprintPure, Category="Memory Item|Narrative") bool IsNarrativeItem() const { return bNarrativePickup; }
    UFUNCTION(BlueprintCallable, Category="Memory Item|Narrative") bool ConfigureNarrativeItem(const FMemoryItemDefinition& Item);
    UFUNCTION(BlueprintCallable, CallInEditor, Category="Memory Item|PCG") void InitializeFromPCG();
    static FMemoryNarrativePickup& OnNarrativeCollected();
    void RefreshPickupTrigger();
    void SetNarrativeVisualState(bool bKnown, bool bFocused, float Highlight);
    void SetNarrativeDay(int32 DayModifier);
    void SetSeatPickupRider(APlayerController* Rider);
    bool CanBeCollectedBy(const APlayerController* Collector) const;
    void EnableRoomPickupRotation() { bRotateRoomPickup=true; }
    bool bMisplacedMemory=false;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> MemoryGlow;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> MemoryTone;
private:
    void DisablePickupHighlight();
    void ApplyNarrativeAppearance();
    FVector BaseMeshLocation=FVector::ZeroVector;
    bool bKnownMemory=false;
    bool bRotateRoomPickup=false;
    bool bSeatPickup=false;
    TWeakObjectPtr<APlayerController> SeatPickupRider;
    float ChimeVolumeScale=1.f;
    UFUNCTION() void OnPickupOverlap(UPrimitiveComponent* Overlapped,AActor* Other,UPrimitiveComponent* OtherComponent,int32 BodyIndex,bool bFromSweep,const FHitResult& Sweep);
};

UCLASS()
class MEMORYAI_API UMemoryItemsSetup : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable,Category="Memory Items|Validation",meta=(WorldContext="WorldContextObject")) static FString RunChecks(UObject* WorldContextObject);
};
