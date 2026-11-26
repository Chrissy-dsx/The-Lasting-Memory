#pragma once

#include "Engine/DataAsset.h"
#include "Engine/Scene.h"
#include "MemoryAtticLightingProfile.generated.h"

/** Grading and lighting method for the original, baked Grandma's Attic level. */
UCLASS()
class MEMORYAI_API UMemoryAtticLightingProfile : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category="Attic Lighting")
    FPostProcessSettings Settings;

    /** Direct daylight for the moving furniture in front of the authored window, in candelas. */
    UPROPERTY(EditAnywhere, Category="Window daylight", meta=(ClampMin="0"))
    float WindowLightCandelas = 0.f;

    UPROPERTY(EditAnywhere, Category="Window daylight", meta=(ClampMin="0"))
    float WindowVolumetricScattering = 2.f;

    UPROPERTY(EditAnywhere, Category="Window daylight", meta=(ClampMin="0"))
    float WindowFogDensity = .09f;

    /** Use only on the original glass polygons so curtains, trim and mullions keep their materials. */
    UPROPERTY(EditAnywhere, Category="Window daylight")
    TObjectPtr<class UMaterialInterface> WindowPaneMaterial;
};
