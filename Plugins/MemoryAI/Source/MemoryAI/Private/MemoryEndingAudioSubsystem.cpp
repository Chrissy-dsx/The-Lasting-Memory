#include "MemoryEndingAudioSubsystem.h"
#include "ActiveSound.h"
#include "AudioDevice.h"
#include "AudioThread.h"

void UMemoryEndingAudioSubsystem::BeginEnding(uint32 WorldID, uint64 SongComponentID, float MusicVolume,
    uint64 MeowComponentID,float MeowVolume)
{
    const FAudioDeviceHandle Device = GetAudioDeviceHandle();
    if (!Device.IsValid()) return;
    FAudioThread::RunCommandOnAudioThread([this, Device, WorldID, SongComponentID, MusicVolume, MeowComponentID, MeowVolume]
    {
        EndingWorlds.Add(WorldID, FEndingVoice{SongComponentID, MusicVolume, MeowComponentID, MeowVolume});
        for (FActiveSound* Sound : Device->GetActiveSounds())
        {
            if (Sound->GetWorldID() == WorldID)
                NotifyActiveSoundCreated(*Sound);
        }
    });
}

void UMemoryEndingAudioSubsystem::EndEnding(uint32 WorldID)
{
    const FAudioDeviceHandle Device = GetAudioDeviceHandle();
    if (!Device.IsValid()) return;
    FAudioThread::RunCommandOnAudioThread([this, Device, WorldID]
    {
        EndingWorlds.Remove(WorldID);
    });
}

void UMemoryEndingAudioSubsystem::NotifyActiveSoundCreated(FActiveSound& Sound)
{
    const FEndingVoice* Voice = EndingWorlds.Find(Sound.GetWorldID());
    if (!Voice) return;
    const uint64 ID=Sound.GetAudioComponentID();
    const bool bSong=ID!=0 && ID==Voice->ComponentID;
    if(bSong || (ID!=0 && ID==Voice->MeowComponentID))
    {
        // This project boosts ordinary gameplay on the device. Compensate just
        // this voice, leaving the OS/user volume and any other PIE world alone.
        const float GameplayBoost = FMath::Max(1.f, Sound.AudioDevice->GetTransientPrimaryVolume());
        Sound.SetVolume((bSong?Voice->MusicVolume:Voice->MeowVolume) / GameplayBoost);
        return;
    }
    Sound.SetVolume(0.f);
    Sound.AudioDevice->AddSoundToStop(&Sound);
}
