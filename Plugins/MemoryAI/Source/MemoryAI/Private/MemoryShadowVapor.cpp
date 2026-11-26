#include "MemoryCharacters.h"
#include "MemoryShadowEchoComponent.h"
#include "Materials/MaterialInterface.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
// Each puff is a soft, irregular density field. The individual billows occupy
// different depths in world space, rise at different speeds and expand with age.
constexpr int32 CloudPuffs=11;
constexpr int32 CloudGrid=16;
constexpr double CloudLifetime=1.72;

struct FCloudPuff
{
    FVector Start,Drift;
    double Radius,Life,Delay,Stretch,Angle;
    TArray<float> Density,Luminance;
};

const TArray<FCloudPuff>& GetCloudPuffs()
{
    static const TArray<FCloudPuff> Puffs=[]
    {
        TArray<FCloudPuff> Result;
        FRandomStream Random(15971);
        for(int32 I=0;I<CloudPuffs;++I)
        {
            FCloudPuff& P=Result.AddDefaulted_GetRef();
            const double Azimuth=I*2.39996+Random.FRandRange(-.26f,.26f);
            const FVector Out=FVector(FMath::Cos(Azimuth),FMath::Sin(Azimuth),0.);
            P.Start=Out*Random.FRandRange(9.f,29.f)+FVector::UpVector*Random.FRandRange(-45.f,31.f);
            P.Drift=Out*Random.FRandRange(17.f,55.f)+FVector::UpVector*Random.FRandRange(38.f,91.f);
            P.Radius=Random.FRandRange(35.f,54.f);
            P.Stretch=Random.FRandRange(.87f,1.16f);
            P.Angle=Random.FRandRange(-1.1f,1.1f);
            P.Life=Random.FRandRange(1.04f,1.43f);
            P.Delay=I<4 ? 0. : Random.FRandRange(.03f,.23f);
            const FVector2D Seed(Random.FRandRange(5.f,83.f),Random.FRandRange(5.f,83.f));
            for(int32 Y=0;Y<=CloudGrid;++Y)for(int32 X=0;X<=CloudGrid;++X)
            {
                const FVector2D UV(2.*X/CloudGrid-1.,2.*Y/CloudGrid-1.);
                const float Large=FMath::PerlinNoise2D(Seed+UV*1.95);
                const float Fine=FMath::PerlinNoise2D(Seed*1.34+UV*4.9);
                const float Radius=static_cast<float>(UV.Size());
                const float Field=.86f-Radius+.38f*Large+.13f*Fine;
                const float Edge=FMath::SmoothStep(0.f,.34f,Field);
                const bool Border=X==0 || X==CloudGrid || Y==0 || Y==CloudGrid;
                P.Density.Add(Border?0.f:Edge*FMath::Clamp(.70f+.52f*Large+.25f*Fine,.23f,1.f));
                P.Luminance.Add(FMath::Clamp(.51f-.28f*static_cast<float>(UV.Y)+.43f*Large+.31f*Fine+.16f*Radius,0.f,1.f));
            }
        }
        return Result;
    }();
    return Puffs;
}
}

void AForgettingShadow::StartContactVapor()
{
    UMaterialInterface* Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/WJYcomponent/AI/M_V13_AISignal.M_V13_AISignal"));
    if(!Parent)return;
    FActorSpawnParameters Params;Params.Owner=this;Params.ObjectFlags|=RF_Transient;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const FVector Origin=GetActorLocation()+FVector::UpVector*(VisualHeight*.46f-GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    AActor* Host=GetWorld()->SpawnActor<AActor>(AActor::StaticClass(),Origin,FRotator::ZeroRotator,Params);
    if(!Host)return;
    auto* VaporMesh=NewObject<UProceduralMeshComponent>(Host,TEXT("ShadowContactVapor"));
    Host->AddInstanceComponent(VaporMesh);
    Host->SetRootComponent(VaporMesh);
    VaporMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    VaporMesh->SetCanEverAffectNavigation(false);
    VaporMesh->SetCastShadow(false);
    VaporMesh->SetWorldLocation(Origin);
    VaporMesh->RegisterComponent();
    auto* Material=UMaterialInstanceDynamic::Create(Parent,VaporMesh);
    Material->SetVectorParameterValue(TEXT("Tint"),FLinearColor::White);
    Material->SetScalarParameterValue(TEXT("Opacity"),1.f);
    VaporMesh->SetMaterial(0,Material);
    ContactVapor=VaporMesh;
    VaporStartedAt=GetWorld()->GetTimeSeconds();
    UpdateContactVapor(VaporStartedAt);
}

void AForgettingShadow::UpdateContactVapor(double Now)
{
    auto* VaporMesh=ContactVapor.Get();
    if(!VaporMesh)return;
    const double Age=Now-VaporStartedAt;
    if(Age>=CloudLifetime){ClearContactVapor();return;}
    auto* Camera=UGameplayStatics::GetPlayerCameraManager(this,0);
    const FRotator View=Camera?Camera->GetCameraRotation():GetActorRotation();
    const FRotationMatrix CameraBasis(View);
    const FVector Right=CameraBasis.GetUnitAxis(EAxis::Y),Up=CameraBasis.GetUnitAxis(EAxis::Z);
    const bool Create=VaporMesh->GetNumSections()==0;
    TArray<FVector> Vertices;
    TArray<FLinearColor> Colors;
    TArray<int32> Indices;
    constexpr int32 Side=CloudGrid+1,Total=Side*Side*CloudPuffs;
    Vertices.Reserve(Total);Colors.Reserve(Total);
    if(Create)Indices.Reserve(CloudGrid*CloudGrid*CloudPuffs*6);
    const auto& Puffs=GetCloudPuffs();
    for(int32 I=0;I<Puffs.Num();++I)
    {
        const auto& P=Puffs[I];
        const float Life=FMath::Clamp(static_cast<float>((Age-P.Delay)/P.Life),0.f,1.f);
        const float Fade=.68f*FMath::SmoothStep(0.f,.14f,Life)*(1.f-FMath::SmoothStep(.38f,1.f,Life));
        const float Spread=FMath::Lerp(.45f,1.24f,FMath::Sqrt(Life));
        const FVector Center=P.Start+P.Drift*(Life*(1.36-.36*Life));
        const double Rotation=P.Angle+Life*((I%2)?-.47:.55);
        const double S=FMath::Sin(Rotation),C=FMath::Cos(Rotation);
        const FVector A=(Right*C+Up*S)*P.Radius*Spread;
        const FVector B=(-Right*S+Up*C)*P.Radius*Spread*P.Stretch;
        const int32 Base=Vertices.Num();
        for(int32 Y=0;Y<Side;++Y)for(int32 X=0;X<Side;++X)
        {
            const int32 J=Y*Side+X;
            Vertices.Add(Center+A*(2.*X/CloudGrid-1.)+B*(2.*Y/CloudGrid-1.));
            const float Shade=FMath::Lerp(.025f,.43f,P.Luminance[J]);
            Colors.Emplace(Shade*.91f,Shade*.98f,Shade*1.08f,P.Density[J]*Fade);
            if(Create && X<CloudGrid && Y<CloudGrid)
            {
                const int32 K=Base+J;
                Indices.Append({K,K+Side,K+1,K+1,K+Side,K+Side+1});
            }
        }
    }
    const TArray<FVector> Normals;
    const TArray<FVector2D> UV;
    const TArray<FProcMeshTangent> Tangents;
    if(Create)VaporMesh->CreateMeshSection_LinearColor(0,Vertices,Indices,Normals,UV,Colors,Tangents,false);
    else VaporMesh->UpdateMeshSection_LinearColor(0,Vertices,Normals,UV,Colors,Tangents);
}

void AForgettingShadow::ClearContactVapor()
{
    if(auto* VaporMesh=ContactVapor.Get())
        if(auto* Host=VaporMesh->GetOwner(); IsValid(Host))Host->Destroy();
    ContactVapor.Reset();
}

UProceduralMeshComponent* AForgettingShadow::GetContactVapor() const {return ContactVapor.Get();}

void AForgettingShadow::UpdateShadowTrail()
{
    if(!ShadowTrailMaterial || GetNetMode()==NM_DedicatedServer)return;
    const FVector Position=GetActorLocation();
    const auto* Camera=UGameplayStatics::GetPlayerCameraManager(this,0);
    const double CameraDistance=Camera?FVector::Dist(Camera->GetCameraLocation(),Position):0.;
    auto* TrailMesh=ShadowTrail.Get();
    if(ContactPhase!=EMemoryShadowContactPhase::Active || (!bPatrolReady && !bTutorialDemonstrator) || IsHidden() || !Camera ||
        CameraDistance<42. || CameraDistance>1250.)
    {
        if(TrailMesh && TrailMesh->IsVisible())TrailMesh->SetVisibility(false);
        ClearShadowEchoes();
        ShadowTrailParticles.Reset();
        LastTrailUpdate=-1.;
        return;
    }

    const double Now=GetWorld()->GetTimeSeconds();
    const double Elapsed=Now-LastTrailUpdate;
    if(Elapsed<1./30.)return;
    const FVector Displacement=Position-LastTrailPosition;
    const bool bRestart=LastTrailUpdate<0. || Elapsed>.25 || Displacement.SizeSquared()>FMath::Square(145.);
    LastTrailUpdate=Now;
    LastTrailPosition=Position;
    if(bRestart)
    {
        ShadowTrailParticles.Reset();
        NextTrailEmission=Now;
        ClearShadowEchoes();
    }
    const FVector Travel=bRestart?GetVelocity():Displacement/Elapsed;
    const bool bMoving=Travel.SizeSquared2D()>FMath::Square(35.);
    const FVector Forward=bMoving?Travel.GetSafeNormal2D():GetActorForwardVector();
    const FRotationMatrix Basis(Camera->GetCameraRotation());
    const FVector ViewForward=Basis.GetUnitAxis(EAxis::X);
    const FVector ViewUp=Basis.GetUnitAxis(EAxis::Z);
    const FVector Side=Basis.GetUnitAxis(EAxis::Y).GetSafeNormal2D();
    const FVector ToEye=(Camera->GetCameraLocation()-Position).GetSafeNormal2D();
    const FBoxSphereBounds BodyBounds=SpiritVisual->Bounds;
    const double BodyHalfWidth=FMath::Clamp(
        FMath::Abs(Side.X)*BodyBounds.BoxExtent.X+FMath::Abs(Side.Y)*BodyBounds.BoxExtent.Y,34.,63.);
    const double BodyDepth=FMath::Clamp(
        FMath::Abs(ToEye.X)*BodyBounds.BoxExtent.X+FMath::Abs(ToEye.Y)*BodyBounds.BoxExtent.Y,25.,50.);
    const double FootZ=Position.Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float EchoVisibility=FMath::SmoothStep(65.f,145.f,static_cast<float>(CameraDistance))*
        (1.f-FMath::SmoothStep(700.f,1100.f,static_cast<float>(CameraDistance)));
    UpdateShadowEcho(Now,bMoving,EchoVisibility);
    ShadowTrailParticles.RemoveAll([Now](const FShadowTrailParticle& P){return Now-P.BornAt>=P.Lifetime;});
    constexpr int32 MaxParticles=36;
    const double Interval=bMoving?.021:.034;
    for(int32 Emitted=0;Emitted<2 && Now>=NextTrailEmission && ShadowTrailParticles.Num()<MaxParticles;++Emitted)
    {
        const int32 Index=TrailEmissionIndex++;
        FRandomStream Random(GetUniqueID()+Index*131);
        const FVector Out=Side*((Index%2==0)?1.:-1.);
        const double SideDistance=BodyHalfWidth*Random.FRandRange(.55f,.90f);
        const FVector Offset=Out*SideDistance+ToEye*(BodyDepth*Random.FRandRange(.75f,1.05f))-
            Forward*Random.FRandRange(0.f,bMoving?9.f:4.f);
        auto& P=ShadowTrailParticles.AddDefaulted_GetRef();
        P.Origin=FVector(Position.X,Position.Y,FootZ+VisualHeight*Random.FRandRange(.18f,.70f))+Offset;
        P.Drift=Out*Random.FRandRange(4.f,16.f)-Forward*(bMoving?9.f:2.f)+FVector(0,0,Random.FRandRange(10.f,27.f));
        P.Direction=(bMoving?Travel.GetSafeNormal2D()*.58:FVector::ZeroVector)+FVector::UpVector+Out*.43;
        P.BornAt=FMath::Max(NextTrailEmission,Now-.07);
        P.Lifetime=bMoving?Random.FRandRange(.23f,.38f):Random.FRandRange(.30f,.49f);
        P.bStreak=Index%4==0;
        P.Width=P.bStreak?Random.FRandRange(2.5f,4.1f):Random.FRandRange(1.7f,3.7f);
        P.Length=P.Width*(P.bStreak?2.0f:1.16f);
        NextTrailEmission=P.BornAt+Interval;
    }

    if(!TrailMesh)
    {
        TrailMesh=NewObject<UProceduralMeshComponent>(this,TEXT("ShadowTrail"));
        AddInstanceComponent(TrailMesh);
        TrailMesh->SetupAttachment(GetRootComponent());
        TrailMesh->SetAbsolute(true,true,true);
        TrailMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        TrailMesh->SetGenerateOverlapEvents(false);
        TrailMesh->SetCanEverAffectNavigation(false);
        TrailMesh->SetCastShadow(false);
        TrailMesh->bReceivesDecals=false;
        TrailMesh->SetMaterial(0,ShadowTrailMaterial);
        TrailMesh->RegisterComponent();
        ShadowTrail=TrailMesh;
    }

    TrailMesh->SetWorldLocation(Position);
    TrailMesh->SetVisibility(true);
    TArray<FVector> Vertices;
    TArray<FLinearColor> Colors;
    TArray<FVector2D> UV;
    Vertices.Reserve(MaxParticles*4);
    Colors.Reserve(MaxParticles*4);
    UV.Reserve(MaxParticles*4);
    const FVector Eye=Camera->GetCameraLocation();
    // Keep the geometry bounded to one small batch, with unused slots collapsed.
    for(const auto& P:ShadowTrailParticles)
    {
        const float Age=static_cast<float>((Now-P.BornAt)/P.Lifetime);
        const FVector Center=P.Origin+P.Drift*Age;
        const float EyeDistance=FVector::Dist(Eye,Center);
        const float NearFade=FMath::SmoothStep(54.f,148.f,EyeDistance);
        const float FarFade=1.f-FMath::SmoothStep(900.f,1200.f,EyeDistance);
        const float Opacity=P.bStreak?.76f:.92f;
        const float Fade=Opacity*NearFade*FarFade*FMath::SmoothStep(0.f,.13f,Age)*(1.f-FMath::SmoothStep(.46f,1.f,Age));
        const FVector Projected=FVector::VectorPlaneProject(P.Direction,ViewForward);
        const FVector Long=Projected.GetSafeNormal(SMALL_NUMBER,ViewUp);
        const FVector Short=FVector::CrossProduct(Long,ViewForward);
        const float Spread=FMath::Lerp(1.f,.68f,Age);
        const FVector A=Short*(P.Width*Spread), B=Long*(P.Length*Spread);
        const FVector Relative=Center-Position;
        Vertices.Append({Relative-A+B,Relative+A+B,Relative-A-B,Relative+A-B});
        const FLinearColor Color=P.bStreak?FLinearColor(.43f,.105f,.76f,Fade):FLinearColor(.66f,.225f,1.f,Fade);
        Colors.Append({Color,Color,Color,Color});
        const double Tile=P.bStreak?.5:0.;
        UV.Append({FVector2D(Tile,0),FVector2D(Tile+.5,0),FVector2D(Tile,1),FVector2D(Tile+.5,1)});
    }
    while(Vertices.Num()<MaxParticles*4)
    {
        Vertices.Add(FVector::ZeroVector);
        Colors.Add(FLinearColor::Transparent);
        UV.Add(FVector2D::ZeroVector);
    }
    const TArray<FVector> Normals;
    const TArray<FProcMeshTangent> Tangents;
    if(TrailMesh->GetNumSections()==0)
    {
        TArray<int32> Indices;
        Indices.Reserve(MaxParticles*6);
        for(int32 P=0;P<MaxParticles;++P)
        {
            const int32 V=P*4;
            Indices.Append({V,V+1,V+2,V+1,V+3,V+2});
        }
        TrailMesh->CreateMeshSection_LinearColor(0,Vertices,Indices,Normals,UV,Colors,Tangents,false);
    }
    else TrailMesh->UpdateMeshSection_LinearColor(0,Vertices,Normals,UV,Colors,Tangents);
}

bool UMemoryShadowEchoComponent::Capture(USkeletalMeshComponent& Source)
{
    Source.WaitForExistingParallelClothSimulation_GameThread();
    FMatrix SourceToWorld;
    Source.GetUpdateClothSimulationData_AnyThread(CapturedCloth,SourceToWorld,CapturedBlendWeight);
    if(CapturedCloth.IsEmpty() || CapturedBlendWeight<=0.f)return false;

    SetWorldTransform(Source.GetComponentTransform());
    SetForcedLOD(Source.GetPredictedLODLevel()+1);
    MarkRenderDynamicDataDirty();
    return true;
}

void UMemoryShadowEchoComponent::GetUpdateClothSimulationData_AnyThread(
    TMap<int32,FClothSimulData>& OutCloth,FMatrix& OutLocalToWorld,float& OutBlendWeight) const
{
    OutCloth=CapturedCloth;
    OutLocalToWorld=GetComponentTransform().ToMatrixWithScale();
    OutBlendWeight=CapturedBlendWeight;
}

void AForgettingShadow::UpdateShadowEcho(double Now,bool bMoving,float Visibility)
{
    auto* BodyMaterial=ShadowEchoMaterial.Get();
    float MaterialFade=0.f;
    if(!BodyMaterial || !BodyMaterial->GetScalarParameterValue(FMaterialParameterInfo(TEXT("AfterimageFade")),MaterialFade) ||
        !SpiritVisual->GetSkeletalMeshAsset() || !SpiritVisual->IsVisible() || Visibility<=0.f)
    {
        ClearShadowEchoes();
        return;
    }
    const FVector Position=GetActorLocation();
    if(bMoving && (LastEchoAt<0. ||
        (Now-LastEchoAt>=.095 && FVector::DistSquared2D(Position,LastEchoPosition)>=FMath::Square(14.))))
    {
        FShadowEchoPose& Pose=ShadowEchoes[NextShadowEcho];
        auto* Echo=Pose.Mesh.Get();
        if(!Echo)
        {
            const FName Name(*FString::Printf(TEXT("ShadowMotionEcho%d"),NextShadowEcho));
            Echo=NewObject<UMemoryShadowEchoComponent>(this,Name);
            AddInstanceComponent(Echo);
            Echo->SetupAttachment(GetRootComponent());
            Echo->SetVisibility(false);
            Echo->SetGenerateOverlapEvents(false);
            Echo->SetAbsolute(true,true,true);
            Echo->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Echo->SetCanEverAffectNavigation(false);
            Echo->SetCastShadow(false);
            Echo->bReceivesDecals=false;
            Echo->bDisableClothSimulation=true;
            Echo->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
            Echo->SetSkeletalMesh(SpiritVisual->GetSkeletalMeshAsset());
            Echo->SetLeaderPoseComponent(SpiritVisual);
            auto* FadeMaterial=UMaterialInstanceDynamic::Create(BodyMaterial,Echo);
            FadeMaterial->SetScalarParameterValue(TEXT("AfterimageFade"),0.f);
            Echo->SetMaterial(0,FadeMaterial);
            Echo->RegisterComponent();
            Pose.Mesh=Echo;
            Pose.FadeMaterial=FadeMaterial;
        }
        // Reuse the rendered cloth pose without running a second cloth simulation.
        Pose.CapturedAt=Echo->Capture(*SpiritVisual)?Now:-1.;
        Pose.Position=Position;
        NextShadowEcho=(NextShadowEcho+1)%ShadowEchoCount;
        LastEchoAt=Now;
        LastEchoPosition=Position;
    }
    int32 VisibleEchoes=0;
    for(int32 Offset=1;Offset<=ShadowEchoCount;++Offset)
    {
        const FShadowEchoPose& Pose=ShadowEchoes[(NextShadowEcho+ShadowEchoCount-Offset)%ShadowEchoCount];
        auto* Echo=Pose.Mesh.Get();
        if(!Echo)continue;
        const float Age=static_cast<float>(Now-Pose.CapturedAt);
        const float Separation=FVector::Dist2D(Position,Pose.Position);
        // Delay display until the live body has moved beyond the newest snapshot.
        const float Opacity=.32f*Visibility*(1.f-FMath::SmoothStep(.105f,.62f,Age));
        const bool bShow=Pose.CapturedAt>=0. && Age>=.075f && Separation>=14.f && Opacity>.002f && VisibleEchoes<3;
        Echo->SetVisibility(bShow);
        if(bShow)++VisibleEchoes;
        if(auto* FadeMaterial=Pose.FadeMaterial.Get())
            FadeMaterial->SetScalarParameterValue(TEXT("AfterimageFade"),bShow?Opacity:0.f);
    }
}

void AForgettingShadow::ClearShadowEchoes()
{
    for(FShadowEchoPose& Pose:ShadowEchoes)
    {
        if(auto* EchoMesh=Pose.Mesh.Get())EchoMesh->SetVisibility(false);
        if(auto* FadeMaterial=Pose.FadeMaterial.Get())
            FadeMaterial->SetScalarParameterValue(TEXT("AfterimageFade"),0.f);
        Pose.CapturedAt=-1.;
    }
    LastEchoAt=-1.;
    NextShadowEcho=0;
}
