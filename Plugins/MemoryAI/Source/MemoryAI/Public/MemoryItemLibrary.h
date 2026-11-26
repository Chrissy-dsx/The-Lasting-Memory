#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MemoryItemLibrary.generated.h"

class UStaticMesh;

/** An item can carry one optional memory line regardless of which chapter it appears in. */
USTRUCT(BlueprintType)
struct MEMORYAI_API FMemoryItemDefinition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Memory Item") FName ItemID;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Memory Item") int32 Stage = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Memory Item") bool bHidden = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Memory Item") FText PickupLine;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Memory Item") FText DetailLine;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Memory Item") FText ItemName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Memory Item") TObjectPtr<UStaticMesh> Mesh = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Memory Item") bool bIsKeyMemory = false;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Memory Item") FText KeyMemoryLine;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Memory Item") float SpawnWeight = 1.f;

    /** Target longest dimension, independent of the source mesh units. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Memory Item") float DisplaySize = 40.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Memory Item") FRotator DisplayRotation = FRotator::ZeroRotator;

    bool IsUsable() const;
};

/** Keeps source assets referenced and loaded while shared definitions are in use. */
UCLASS()
class MEMORYAI_API UMemoryItemLibrary : public UDataAsset
{
    GENERATED_BODY()

public:
    UMemoryItemLibrary();

    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") TArray<FMemoryItemDefinition> Items;
};

class MEMORYAI_API FMemoryItemLibrary
{
public:
    static const TArray<FMemoryItemDefinition>& GetItems();
    static const FMemoryItemDefinition* FindByID(FName ItemID);

    /** Draw from the same library for all chapters. Excluded IDs are never drawn again. */
    static bool DrawWeighted(FRandomStream& Random, const TSet<FName>& ExcludedIDs, FMemoryItemDefinition& OutItem);
};
