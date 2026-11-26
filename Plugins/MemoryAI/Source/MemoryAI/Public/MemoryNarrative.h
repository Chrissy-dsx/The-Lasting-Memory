#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MemoryNarrative.generated.h"

class APlayerController;
class UStaticMesh;
class AMemoryFragment;
struct FMemoryNarrativeSession;

UCLASS()
class MEMORYAI_API UMemoryNarrativeSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    UMemoryNarrativeSubsystem();
    virtual ~UMemoryNarrativeSubsystem() override;
    virtual void OnWorldBeginPlay(UWorld& World) override;
    virtual void Deinitialize() override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMemoryNarrativeSubsystem, STATGROUP_Tickables); }

    static bool UsesNarrative(const UWorld* World);
    bool AllowsShadowContact() const;
    void NotifyShadowContact(APlayerController* PC);
    float ShadowRespawnDelay() const;
    bool IsPlacingChapterItems() const;
    bool ShowsInventory() const;
    bool ConfigureGeneratedFragment(AMemoryFragment* Fragment);
    bool IsKnownItem(FName ItemID) const;
    bool IsStoryMode() const;
    bool RestoreLostItem(APlayerController* Player, UStaticMesh* Model);

private:
    TSharedPtr<FMemoryNarrativeSession> Session;
};
