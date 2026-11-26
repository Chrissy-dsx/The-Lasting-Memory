#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "ClothingSystemRuntimeTypes.h"
#include "MemoryShadowEchoComponent.generated.h"

UCLASS()
class UMemoryShadowEchoComponent : public USkeletalMeshComponent
{
    GENERATED_BODY()

public:
    bool Capture(USkeletalMeshComponent& Source);
    virtual void GetUpdateClothSimulationData_AnyThread(TMap<int32,FClothSimulData>& OutCloth,
        FMatrix& OutLocalToWorld,float& OutBlendWeight) const override;

private:
    TMap<int32,FClothSimulData> CapturedCloth;
    float CapturedBlendWeight=0.f;
};
