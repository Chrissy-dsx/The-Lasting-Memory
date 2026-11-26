#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MemoryShadowBodyMistComponent.generated.h"

class AForgettingShadow;
class UNiagaraComponent;
class UNiagaraSystem;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMesh;

/** Local effects for the original ghost rig. The controller never reads this component. */
UCLASS(ClassGroup=(Rendering), meta=(BlueprintSpawnableComponent))
class MEMORYAI_API UMemoryShadowBodyMistComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UMemoryShadowBodyMistComponent();
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

    UPROPERTY(EditDefaultsOnly, Category="Body Mist") TObjectPtr<UMaterialInterface> RobeWithSeams;
    UPROPERTY(EditDefaultsOnly, Category="Body Mist") TObjectPtr<UMaterialInterface> InnerVolume;
    UPROPERTY(EditDefaultsOnly, Category="Body Mist") TObjectPtr<UNiagaraSystem> SeamWisps;
    UPROPERTY(EditDefaultsOnly, Category="Body Mist") TObjectPtr<UStaticMesh> VolumeMesh;

private:
    TWeakObjectPtr<AForgettingShadow> Shadow;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> VolumeMaterial;
    UPROPERTY(Transient) TArray<TObjectPtr<UNiagaraComponent>> Wisps;
    float WalkBlend=0.f;
    float Density=1.f;
    bool bWispsVisible=true;
};
