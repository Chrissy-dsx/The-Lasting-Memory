#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "MemoryProgress.generated.h"

UCLASS()
class MEMORYAI_API UMemoryProgress : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) int32 FormatVersion = 13;
    UPROPERTY(SaveGame) int32 Day = 1;
    UPROPERTY(SaveGame) int32 UnlockedStage = 1;
    UPROPERTY(SaveGame) TSet<FName> Collection;
    UPROPERTY(SaveGame) TSet<FName> Details;
    UPROPERTY(SaveGame) TSet<FName> SeenHints;
    UPROPERTY(SaveGame) TArray<int32> StageRuns = {0, 0, 0};
    UPROPERTY(SaveGame) TArray<int32> KeyDrought = {0, 0, 0};
    UPROPERTY(SaveGame) bool bTutorialComplete = false;
    UPROPERTY(SaveGame) bool bCleanChildRun = false;
    UPROPERTY(SaveGame) bool bNormalEnding = false;
    UPROPERTY(SaveGame) bool bTrueEnding = false;
    UPROPERTY(SaveGame) bool bPlaygroundPhotoCollected = false;
};
