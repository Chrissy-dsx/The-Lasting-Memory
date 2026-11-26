#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Actor.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MemoryRoomPlanner.generated.h"
class UStaticMesh;

USTRUCT(BlueprintType)
struct FMemoryRoomFootprint
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") FTransform LocalTransform;
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") FVector HalfExtent=FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct FMemoryRoomDefinition
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") TSubclassOf<AActor> RoomClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") TArray<FMemoryRoomFootprint> Footprints;
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") TArray<FTransform> Exits;
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") TArray<FMemoryRoomFootprint> Ceilings;
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") TArray<FMemoryRoomFootprint> BoundaryOpenings;
    /** Authored walkable floor height relative to the incoming room origin. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") float FloorHeight=50.f;
};

USTRUCT(BlueprintType)
struct FMemoryStageRoomList
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") FString SourceDirectory;
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") TArray<TSoftClassPtr<AActor>> RoomClasses;
};

USTRUCT(BlueprintType)
struct FMemoryChapterPlacement
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly,Category="Memory") TSubclassOf<AActor> RoomClass;
    UPROPERTY(BlueprintReadOnly,Category="Memory") FTransform Transform;
    UPROPERTY(BlueprintReadOnly,Category="Memory") int32 ParentRoom=INDEX_NONE;
    UPROPERTY(BlueprintReadOnly,Category="Memory") int32 ParentExit=INDEX_NONE;
};
UCLASS(BlueprintType)
class MEMORYAI_API UMemoryRoomCatalog : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") TArray<FMemoryRoomDefinition> Rooms;
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") TArray<FMemoryStageRoomList> Stages;
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") TArray<int32> RoomPool;
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") int32 StartRoom=INDEX_NONE;
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") TSubclassOf<AActor> EndWallClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") float SpawnInterval=0.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") float BoundaryCapWidth=400.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="Memory") float BoundaryCapCenterY=0.f;
};

UCLASS()
class MEMORYAI_API UMemoryRoomPlanner : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Rooms|Placement") static bool GeneratePlannedRooms(AActor* Generator, UMemoryRoomCatalog* Catalog);
    static bool GenerateNarrativeRooms(AActor* Owner, UMemoryRoomCatalog* Catalog, FName StartClass, const TArray<FName>& Classes, int32 Count, int32 Seed, TArray<TWeakObjectPtr<AActor>>& OutRooms, TArray<TWeakObjectPtr<AActor>>& OutCaps);
    static bool BuildStagePlan(UMemoryRoomCatalog* Catalog, int32 Stage, int32 Count, int32 Seed, const FTransform& Origin,
        TArray<FMemoryChapterPlacement>& Rooms, TArray<FTransform>& Caps, FString& Failure, TArray<int32>* CapRooms=nullptr);
    static bool RestoreStageCaps(const UMemoryRoomCatalog& Catalog, int32 Stage, int32 Count,
        const TArray<FMemoryChapterPlacement>& Rooms, TArray<FTransform>& Caps, TArray<int32>& CapRooms, FString& Failure);
    UFUNCTION(BlueprintCallable, Category="Rooms|Editor") static FString BakeAdditionalRooms(UMemoryRoomCatalog* Catalog, const TArray<TSubclassOf<AActor>>& Classes);
    /** Rebuild the stage manifest and geometry from the current authored folders. */
    UFUNCTION(BlueprintCallable, Category="Rooms|Editor") static FString RefreshStageCatalog(UMemoryRoomCatalog* Catalog);
    /** Commandlet-safe repair for project-owned triangle-collision portal variants. */
    UFUNCTION(BlueprintCallable, Category="Rooms|Editor") static FString RebuildTriangleNavigation(UStaticMesh* Mesh);
    UFUNCTION(BlueprintCallable, Category="Rooms|Editor") static FString InstallPlanner(UObject* GeneratorBlueprint, UMemoryRoomCatalog* Catalog, TSubclassOf<AActor> StartRoomClass, TSubclassOf<AActor> EndWallClass);
    UFUNCTION(BlueprintCallable, Category="Rooms|Validation") static FString ValidateStagePlans(UMemoryRoomCatalog* Catalog,int32 Iterations=6);
    UFUNCTION(BlueprintCallable, Category="Rooms|Validation") static FString ValidatePlans(UMemoryRoomCatalog* Catalog, int32 Iterations=1000, int32 AdditionalRooms=10);
};
