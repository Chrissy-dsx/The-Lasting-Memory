#pragma once

#include "ActiveSoundUpdateInterface.h"
#include "Subsystems/AudioEngineSubsystem.h"
#include "MemoryEndingAudioSubsystem.generated.h"

// One filter per audio device. PIE worlds on a shared device can enter or leave
// the ending independently. The voice table is only accessed on the audio thread.
UCLASS()
class UMemoryEndingAudioSubsystem final : public UAudioEngineSubsystem, public IActiveSoundUpdateInterface
{
    GENERATED_BODY()

public:
    void BeginEnding(uint32 WorldID, uint64 SongComponentID, float MusicVolume,
        uint64 MeowComponentID,float MeowVolume);
    void EndEnding(uint32 WorldID);
    virtual void NotifyActiveSoundCreated(FActiveSound& Sound) override;

private:
    struct FEndingVoice
    {
        uint64 ComponentID;
        float MusicVolume;
        uint64 MeowComponentID;
        float MeowVolume;
    };
    TMap<uint32, FEndingVoice> EndingWorlds;
};
