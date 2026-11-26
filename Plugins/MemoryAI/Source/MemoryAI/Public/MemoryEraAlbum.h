#pragma once

#include "Engine/DataAsset.h"
#include "MemoryEraAlbum.generated.h"

class UMaterialInterface;
class UStaticMesh;

/** The model and optional cover material for one chapter album on the attic console. */
UCLASS()
class MEMORYAI_API UMemoryEraAlbum : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category="Album")
    TObjectPtr<UStaticMesh> AlbumMesh;

    /** Applied to material slot 0. Clear to display the mesh's own materials. */
    UPROPERTY(EditAnywhere, Category="Album")
    TObjectPtr<UMaterialInterface> CoverMaterial;
};
