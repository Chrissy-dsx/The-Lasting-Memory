#include "MemoryShadowBodyMistComponent.h"
#include "MemoryCharacters.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

UMemoryShadowBodyMistComponent::UMemoryShadowBodyMistComponent()
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.TickGroup=TG_PostPhysics;
}

void UMemoryShadowBodyMistComponent::BeginPlay()
{
    Super::BeginPlay();
    Shadow=Cast<AForgettingShadow>(GetOwner());
    if(!Shadow.IsValid() || !VolumeMesh || !InnerVolume || !RobeWithSeams || !SeamWisps)
    { SetComponentTickEnabled(false); return; }
    auto* Rig=Shadow->SpiritVisual.Get();
    auto* Mesh=Rig ? Rig->GetSkeletalMeshAsset() : nullptr;
    if(!Mesh || !Rig->DoesSocketExist(TEXT("spine_02")) || !Rig->DoesSocketExist(TEXT("head")))
    { SetComponentTickEnabled(false); return; }
    Rig->SetMaterial(0,RobeWithSeams);
    VolumeMaterial=UMaterialInstanceDynamic::Create(InnerVolume,this);
    VolumeMaterial->SetScalarParameterValue(TEXT("MistPhase"),GetOwner()->GetUniqueID()%73*.32f);
    // Placement is authored in the ghost's reference mesh space (+Y faces forward).
    // Convert just once to socket space so the fog follows both the pose and the character.
    auto Place=[&](USceneComponent* Part,FName Bone,const FVector& Centre,const FVector& Scale)
    {
        const FTransform Rest(Mesh->GetComposedRefPoseMatrix(Bone));
        const FTransform Shape(FQuat::Identity,Centre,Scale);
        GetOwner()->AddInstanceComponent(Part);
        Part->SetupAttachment(Rig,Bone);
        Part->SetRelativeTransform(Shape.GetRelativeTransform(Rest));
        Part->RegisterComponent();
    };
    auto AddVolume=[&](const TCHAR* Name,FName Bone,const FVector& Centre,const FVector& Scale)
    {
        auto* Part=NewObject<UStaticMeshComponent>(GetOwner(),Name);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
        Part->bReceivesDecals=false;
        Part->SetStaticMesh(VolumeMesh);
        Part->SetMaterial(0,VolumeMaterial);
        Place(Part,Bone,Centre,Scale);
    };
    AddVolume(TEXT("MistWithinChest"),TEXT("spine_02"),FVector(0,4,123),FVector(.57,.40,.75));
    AddVolume(TEXT("MistWithinHood"),TEXT("head"),FVector(0,4,155),FVector(.28,.23,.31));
    auto AddWisps=[&](const TCHAR* Name,FName Bone,const FVector& Centre,float Scale)
    {
        auto* Part=NewObject<UNiagaraComponent>(GetOwner(),Name);
        Part->SetAutoActivate(false);
        Part->SetAsset(SeamWisps);
        Part->SetForceSolo(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
        Place(Part,Bone,Centre,FVector(Scale));
        Part->Activate();
        Wisps.Add(Part);
    };
    AddWisps(TEXT("MistCollar"),TEXT("spine_03"),FVector(0,13,147),.57f);
    AddWisps(TEXT("MistLeftCuff"),TEXT("lowerarm_l"),FVector(49,2,111),.46f);
    AddWisps(TEXT("MistRightCuff"),TEXT("lowerarm_r"),FVector(-49,2,109),.42f);
}

void UMemoryShadowBodyMistComponent::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt,Type,Tick);
    if(!Shadow.IsValid() || !VolumeMaterial)return;
    const bool bVisible=Shadow->ContactPhase!=EMemoryShadowContactPhase::Smoke &&
                        Shadow->ContactPhase!=EMemoryShadowContactPhase::Hidden;
    if(bWispsVisible!=bVisible)
    {
        for(UNiagaraComponent* Part:Wisps)
            if(bVisible)Part->Activate(true);else Part->DeactivateImmediate();
        bWispsVisible=bVisible;
    }
    const float Target=FMath::Clamp(FVector::DotProduct(Shadow->GetVelocity(),Shadow->GetActorForwardVector())/150.f,0.f,1.4f);
    WalkBlend=FMath::FInterpTo(WalkBlend,Target,Dt,3.5f);
    Density=FMath::FInterpTo(Density,bVisible ? 1.f : 0.f,Dt,7.f);
    VolumeMaterial->SetScalarParameterValue(TEXT("Walking"),WalkBlend);
    VolumeMaterial->SetScalarParameterValue(TEXT("MistDensity"),Density);
}
