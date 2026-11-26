#include "MemoryChapterPCG.h"
#include "MemoryLocalization.h"
#include "MemorySpiritMovement.h"
#include "MemoryChapterFallback.h"
#include "HAL/PlatformTime.h"
#include "MemoryPlayerReachability.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "PCGComponent.h"
#include "PCGContext.h"
#include "PCGElement.h"
#include "PCGGraph.h"
#include "PCGNode.h"
#include "Data/PCGPointData.h"
#include "Metadata/PCGMetadata.h"
#include "Metadata/PCGMetadataAttributeTpl.h"
#include "Elements/PCGSpawnActor.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "KismetProceduralMeshLibrary.h"
#include "ProceduralMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/Material.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/CollisionProfile.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AMemoryChapterCeiling::AMemoryChapterCeiling()
{
    PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickInterval=.15f;
    Ceiling=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ceiling"));SetRootComponent(Ceiling);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    Ceiling->SetStaticMesh(Cube.Object);Ceiling->SetMobility(EComponentMobility::Movable);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Plaster(
        TEXT("/Game/SYXcomponent/Narrative/PCG/M_ChapterCeilingPlaster.M_ChapterCeilingPlaster"));
    if(Plaster.Succeeded())Ceiling->SetMaterial(0,Plaster.Object);
    Ceiling->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Ceiling->SetCollisionResponseToAllChannels(ECR_Block);Ceiling->SetCanEverAffectNavigation(false);
    RoomFill=CreateDefaultSubobject<UPointLightComponent>(TEXT("RoomFill"));RoomFill->SetupAttachment(Ceiling);
    RoomFill->SetMobility(EComponentMobility::Movable);RoomFill->SetUsingAbsoluteLocation(true);RoomFill->SetUsingAbsoluteScale(true);
    RoomFill->SetIntensityUnits(ELightUnits::Lumens);RoomFill->SetIntensity(3150.f);
    RoomFill->SetUseInverseSquaredFalloff(true);RoomFill->SetAttenuationRadius(1550.f);RoomFill->SetSourceRadius(85.f);RoomFill->SetSoftSourceRadius(110.f);
    RoomFill->SetSpecularScale(.40f);
    RoomFill->SetLightColor(FLinearColor(1.f,.76f,.53f),false);RoomFill->SetCastShadows(false);
    RoomFill->SetCanEverAffectNavigation(false);
    Tags.Add(TEXT("MemoryChapterCeiling"));
}
void AMemoryChapterCeiling::BeginPlay()
{
    Super::BeginPlay();
    // Physical light radius/location stay in world centimetres even though the
    // ceiling cube is scaled to the complete room footprint.
    RoomFill->SetWorldLocation(GetActorLocation()-FVector(0,0,110));
}
void AMemoryChapterCeiling::Tick(float Dt)
{
    Super::Tick(Dt);
    if(Ceiling->ComponentHasTag(TEXT("MemoryOpenSky")))return;
    const APlayerCameraManager* Camera=UGameplayStatics::GetPlayerCameraManager(this,0);
    if(!Camera)return;
    const FVector P=Ceiling->GetComponentTransform().InverseTransformPosition(Camera->GetCameraLocation());
    const double DistanceZ=FMath::Abs(P.Z*Ceiling->GetComponentScale().Z);
    const double HalfThickness=50.*FMath::Abs(Ceiling->GetComponentScale().Z);
    Ceiling->SetVisibility(!(FMath::Abs(P.X)<53 && FMath::Abs(P.Y)<53 && DistanceZ<HalfThickness+8.));
}

namespace
{
void WidenToyRoomTunnel(AActor& Room, const TArray<UStaticMeshComponent*>& Meshes)
{
    if (Room.GetClass()->GetFName() != FName(TEXT("roomFJH3_C"))) return;

    UStaticMeshComponent* Floor = nullptr;
    TArray<UStaticMeshComponent*> Roof;
    TArray<UStaticMeshComponent*> Walls;
    for (UStaticMeshComponent* Component : Meshes)
    {
        if (Component->GetFName() == FName(TEXT("Floor_0"))) Floor = Component;
        if (Component->GetStaticMesh() && Component->GetStaticMesh()->GetFName() == FName(TEXT("back_cushion")))
        {
            if (FMath::Abs(Component->GetUpVector().Z) > .8) Roof.Add(Component);
            else Walls.Add(Component);
        }
    }
    if (!Floor || Roof.IsEmpty() || Walls.IsEmpty()) return;

    const FTransform RoomTransform = Room.GetActorTransform();
    const double FloorZ = Floor->Bounds.GetBox().Max.Z;
    double LowestRoofZ = TNumericLimits<double>::Max();
    for (UStaticMeshComponent* Cover : Roof)
    {
        FVector Scale = Cover->GetRelativeScale3D();
        Scale.Y *= 1.6;
        Cover->SetRelativeScale3D(Scale);
        LowestRoofZ = FMath::Min(LowestRoofZ, Cover->Bounds.GetBox().Min.Z);
    }
    // Preserve the gameplay clearance for crouching and the stagger between covers.
    constexpr double CrouchTunnelClearance = 156.0;
    const double RoofLift = FloorZ + CrouchTunnelClearance * RoomTransform.GetScale3D().Z - LowestRoofZ;
    for (UStaticMeshComponent* Cover : Roof) Cover->AddWorldOffset(FVector(0, 0, RoofLift));

    const FVector Centerline(655, 144, 0);
    const FVector Side(-.76, .65, 0);
    for (UStaticMeshComponent* Wall : Walls)
    {
        FVector LocalPosition = RoomTransform.InverseTransformPosition(Wall->GetComponentLocation());
        LocalPosition += Side * ((LocalPosition - Centerline | Side) < 0 ? -23 : 23);
        Wall->SetWorldLocation(RoomTransform.TransformPosition(LocalPosition));

        UStaticMeshComponent* NearestCover = Roof[0];
        for (UStaticMeshComponent* Cover : Roof)
        {
            if (FVector::DistSquared2D(Wall->Bounds.Origin, Cover->Bounds.Origin) <
                FVector::DistSquared2D(Wall->Bounds.Origin, NearestCover->Bounds.Origin))
                NearestCover = Cover;
        }
        // Both surfaces taper. Extend the rounded top into the cover so their visible edges meet.
        const double SupportTopZ = NearestCover->Bounds.Origin.Z + .2 * NearestCover->Bounds.BoxExtent.Z;
        const double Height = Wall->Bounds.GetBox().GetSize().Z;
        if (Height <= UE_SMALL_NUMBER || SupportTopZ <= FloorZ) continue;
        FVector Scale = Wall->GetRelativeScale3D();
        Scale.Y *= (SupportTopZ - FloorZ) / Height; // The upright cushion's local Y is vertical.
        Wall->SetRelativeScale3D(Scale);
        Wall->AddWorldOffset(FVector(0, 0, FloorZ - Wall->Bounds.GetBox().Min.Z));
    }
}

void InstancePartyBalloons(AActor& Room, const TArray<UStaticMeshComponent*>& Meshes)
{
    if (Room.GetClass()->GetFName() != FName(TEXT("roomFJH1_C"))) return;

    struct FBalloonGroup
    {
        TArray<UStaticMeshComponent*> Components;
        TArray<UMaterialInterface*> Materials;
    };
    TArray<FBalloonGroup> Groups;
    USceneComponent* Root = Room.GetRootComponent();
    for (UStaticMeshComponent* Balloon : Meshes)
    {
        UStaticMesh* Mesh = Balloon->GetStaticMesh();
        if (!Mesh || Mesh->GetFName() != FName(TEXT("party_balloon")) ||
            !Balloon->GetAttachChildren().IsEmpty() ||
            Balloon->IsSimulatingPhysics())
            continue;

        auto Materials = Balloon->GetMaterials();
        FBalloonGroup* Group = Groups.FindByPredicate([&](const FBalloonGroup& Candidate)
        {
            const UStaticMeshComponent* Sample = Candidate.Components[0];
            return Sample->GetStaticMesh() == Mesh && Candidate.Materials == Materials &&
                Sample->Mobility == Balloon->Mobility &&
                Sample->CastShadow == Balloon->CastShadow &&
                Sample->IsVisible() == Balloon->IsVisible() &&
                Sample->bHiddenInGame == Balloon->bHiddenInGame &&
                Sample->GetCollisionProfileName() == Balloon->GetCollisionProfileName() &&
                Sample->GetCollisionObjectType() == Balloon->GetCollisionObjectType() &&
                Sample->GetCollisionEnabled() == Balloon->GetCollisionEnabled() &&
                Sample->GetCollisionResponseToChannels() == Balloon->GetCollisionResponseToChannels() &&
                Sample->GetGenerateOverlapEvents() == Balloon->GetGenerateOverlapEvents() &&
                Sample->CanEverAffectNavigation() == Balloon->CanEverAffectNavigation();
        });
        if (!Group)
        {
            Group = &Groups.AddDefaulted_GetRef();
            Group->Materials = MoveTemp(Materials);
        }
        Group->Components.Add(Balloon);
    }

    TMap<UMaterialInterface*, UMaterialInterface*> InstanceMaterials;
    int32 Converted = 0, BatchCount = 0;
    for (const FBalloonGroup& Group : Groups)
    {
        TArray<UMaterialInterface*> Materials = Group.Materials;
        bool bMaterialsReady = true;
        for (UMaterialInterface*& Material : Materials)
        {
            if (!Material || Material->GetMaterial()->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes)) continue;
            UMaterialInterface*& InstanceMaterial = InstanceMaterials.FindOrAdd(Material);
            if (!InstanceMaterial && Material->GetPathName().StartsWith(TEXT("/Game/FJHcomponent/M_Balloon")))
            {
                const FString Name = Material->GetName();
                InstanceMaterial = LoadObject<UMaterialInterface>(nullptr,
                    *FString::Printf(TEXT("/Game/FJHcomponent/PartyBalloons/%s.%s"), *Name, *Name));
            }
            if (!InstanceMaterial || !InstanceMaterial->GetMaterial()->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes))
            {
                bMaterialsReady = false;
                break;
            }
            Material = InstanceMaterial;
        }
        // Keep the source components if a material cannot be drawn by an instance batch.
        if (!bMaterialsReady) continue;
        const UStaticMeshComponent* Sample = Group.Components[0];
        auto* Batch = NewObject<UInstancedStaticMeshComponent>(&Room);
        Room.AddInstanceComponent(Batch);
        Batch->SetupAttachment(Root);
        Batch->SetMobility(Sample->Mobility);
        Batch->SetStaticMesh(Sample->GetStaticMesh());
        for (int32 Slot = 0; Slot < Materials.Num(); ++Slot)
            Batch->SetMaterial(Slot, Materials[Slot]);
        Batch->SetCastShadow(Sample->CastShadow);
        Batch->SetVisibility(Sample->IsVisible());
        Batch->SetHiddenInGame(Sample->bHiddenInGame);
        Batch->SetForceDisableNanite(Sample->IsForceDisableNanite());
        Batch->SetCollisionProfileName(Sample->GetCollisionProfileName());
        Batch->SetCollisionObjectType(Sample->GetCollisionObjectType());
        Batch->SetCollisionEnabled(Sample->GetCollisionEnabled());
        Batch->SetCollisionResponseToChannels(Sample->GetCollisionResponseToChannels());
        Batch->SetGenerateOverlapEvents(Sample->GetGenerateOverlapEvents());
        Batch->SetCanEverAffectNavigation(Sample->CanEverAffectNavigation());

        TArray<FTransform> Transforms;
        Transforms.Reserve(Group.Components.Num());
        const FTransform RootTransform = Root->GetComponentTransform();
        for (const UStaticMeshComponent* Balloon : Group.Components)
            Transforms.Add(Balloon->GetComponentTransform().GetRelativeTransform(RootTransform));
        Batch->AddInstances(Transforms, false, false, false);
        Batch->RegisterComponent();
        for (UStaticMeshComponent* Balloon : Group.Components) Balloon->DestroyComponent();
        Converted += Transforms.Num();
        ++BatchCount;
    }
    UE_LOG(LogTemp, Display, TEXT("FJH1_BALLOON_INSTANCING room=%s balloons=%d batches=%d"), *Room.GetName(), Converted, BatchCount);
}

constexpr double ChapterWallThickness=100.;
constexpr double MinimumWallSpan=.2;

bool IsWJYRoom(const AActor& Room)
{
    FString Name=Room.GetClass()->GetName();
    return Name.RemoveFromStart(TEXT("roomWJY")) && Name.RemoveFromEnd(TEXT("_C")) && Name.IsNumeric();
}

double WallTop(const FMemoryRoomDefinition& Definition)
{
    double Top=DBL_MAX;
    for(const FMemoryRoomFootprint& Roof:Definition.Ceilings)
        Top=FMath::Min(Top,Roof.LocalTransform.GetLocation().Z-Roof.HalfExtent.Z);
    return Top==DBL_MAX ? Definition.FloorHeight+360. : Top;
}

UMaterialInterface* NearestWallMaterial(const AActor& Room, const FVector& Centre, const FVector& Normal, bool bExcludeAtlas=false)
{
    TArray<UStaticMeshComponent*> Meshes;
    Room.GetComponents(Meshes);
    UMaterialInterface* BestMaterial=nullptr;
    double BestScore=DBL_MAX;
    for(UStaticMeshComponent* Mesh:Meshes)
    {
        if(!Mesh->GetStaticMesh() || Mesh->bHiddenInGame || !Mesh->IsVisible() ||
            Mesh->ComponentHasTag(TEXT("MemoryWallRepair")))continue;
        const FBox Box=Mesh->Bounds.GetBox();
        const FVector Extent=Box.GetExtent();
        const double Depth=FVector::DotProduct(Normal.GetAbs(),Extent);
        if(Extent.Z<55. || Depth>165. || FMath::Max(Extent.X,Extent.Y)<75.)continue;
        for(UMaterialInterface* Material:Mesh->GetMaterials())
        {
            if(!Material || Material->GetBlendMode()!=BLEND_Opaque ||
                Material->GetShadingModels().HasShadingModel(MSM_SingleLayerWater) ||
                Material->GetPathName().StartsWith(TEXT("/Engine/")) ||
                (bExcludeAtlas && Material->GetPathName().StartsWith(TEXT("/Game/TripoModels/"))))continue;
            const FString Name=Material->GetName();
            const bool bWall=Mesh->GetName().Contains(TEXT("Wall")) || Name.Contains(TEXT("Wall")) ||
                Name.Contains(TEXT("Brick")) || Name.Contains(TEXT("Plaster")) || Name.Contains(TEXT("墙"));
            if(Name.Contains(TEXT("Door")) || Name.Contains(TEXT("Frame")) || Name.Contains(TEXT("Trim")))continue;
            const double Score=Box.ComputeSquaredDistanceToPoint(Centre)+(bWall?0.:FMath::Square(260.));
            if(Score<BestScore){BestScore=Score;BestMaterial=Material;}
        }
    }
    return BestMaterial;
}

void AddChapterWall(AActor& Owner, UStaticMesh* Cube, const FVector& Centre, const FVector& Normal,
    double Width, double Height, UMaterialInterface* Material, bool bBacking=false,
    double Thickness=ChapterWallThickness)
{
    UStaticMeshComponent* Wall=NewObject<UStaticMeshComponent>(&Owner);
    Wall->SetupAttachment(Owner.GetRootComponent());
    Owner.AddInstanceComponent(Wall);
    Wall->SetMobility(EComponentMobility::Movable);
    Wall->SetStaticMesh(Cube);
    if(Material)Wall->SetMaterial(0,Material);
    Wall->SetAbsolute(false,true,true);
    Wall->SetWorldLocation(Centre);
    Wall->SetWorldRotation(Normal.Rotation());
    Wall->SetWorldScale3D(FVector(Thickness,Width,Height)/100.);
    Wall->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
    Wall->SetGenerateOverlapEvents(false);
    Wall->SetCanEverAffectNavigation(true);
    Wall->SetHiddenInGame(true);
    Wall->ComponentTags.Add(TEXT("MemoryWallRepair"));
    if(bBacking)Wall->ComponentTags.Add(TEXT("MemoryWJYBacking"));
    Wall->RegisterComponent();

    // The collision keeps the original simple box. The visible faces tile
    // independently of the opening's width, including on short infill strips.
    auto* Surface=NewObject<UProceduralMeshComponent>(&Owner);
    Surface->SetupAttachment(Owner.GetRootComponent());
    Owner.AddInstanceComponent(Surface);
    Surface->SetMobility(EComponentMobility::Movable);
    Surface->SetAbsolute(false,true,true);
    Surface->SetWorldLocationAndRotation(Centre,Normal.Rotation());
    Surface->SetWorldScale3D(FVector::OneVector);
    Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Surface->SetCanEverAffectNavigation(false);

    TArray<FVector> Vertices,Normals;
    TArray<int32> Triangles;
    TArray<FVector2D> UVs;
    TArray<FProcMeshTangent> Tangents;
    UKismetProceduralMeshLibrary::GenerateBoxMesh(FVector(Thickness,Width,Height)*.5,
        Vertices,Triangles,Normals,UVs,Tangents);
    constexpr double TextureRepeat=200.;
    for(int32 I=0;I<UVs.Num();++I)
    {
        const FVector& Face=Normals[I];
        const double Horizontal=FMath::Abs(Face.Y)>.5?Thickness:Width;
        const double Vertical=FMath::Abs(Face.Z)>.5?Thickness:Height;
        UVs[I]*=FVector2D(Horizontal,Vertical)/TextureRepeat;
    }
    Surface->CreateMeshSection_LinearColor(0,Vertices,Triangles,Normals,UVs,{},Tangents,false);
    Surface->SetMaterial(0,Material?Material:Cube->GetMaterial(0));
    Surface->RegisterComponent();
}

double FitBoundaryCap(const AActor& Room, const FVector& Normal, double Bottom, double Top,
    FVector& Centre, double& Width)
{
    const double Scale=FMath::Abs(Room.GetActorScale3D().X);
    const FTransform Frame(Normal.Rotation(),Centre);
    TArray<UStaticMeshComponent*> Meshes;
    Room.GetComponents(Meshes);

    // The marker follows the room footprint; look for the actual wall faces
    // immediately to its left and right before placing the visible panel.
    FBox Left(ForceInit),Right(ForceInit);
    double LeftError=120.*Scale,RightError=120.*Scale;
    const double Half=Width*.5;
    for(UStaticMeshComponent* Mesh:Meshes)
    {
        if(!Mesh->GetStaticMesh() || Mesh->bHiddenInGame || !Mesh->IsVisible() ||
            Mesh->ComponentHasTag(TEXT("MemoryWallRepair")))continue;
        const FBox Box=Mesh->GetStaticMesh()->GetBoundingBox().TransformBy(
            Mesh->GetComponentTransform().GetRelativeTransform(Frame));
        const FVector Size=Box.GetSize();
        if(Size.X<3.*Scale || Size.X>210.*Scale || Size.Y<70.*Scale ||
            Size.Z<(Top-Bottom)*.45 || Box.Min.Z+Centre.Z>Bottom+(Top-Bottom)*.25 ||
            Box.Max.Z+Centre.Z<Top-(Top-Bottom)*.25 ||
            Box.Min.X>80.*Scale || Box.Max.X<-150.*Scale)continue;
        const double PlaneError=FMath::Abs(Box.Max.X)*.25;
        const double A=FMath::Abs(Box.Max.Y+Half)+PlaneError;
        const double B=FMath::Abs(Box.Min.Y-Half)+PlaneError;
        if(Box.Max.Y<-.5*Half && A<LeftError){Left=Box;LeftError=A;}
        if(Box.Min.Y>.5*Half && B<RightError){Right=Box;RightError=B;}
    }
    if(Left.IsValid && Right.IsValid &&
        FMath::Abs(Left.Min.X-Right.Min.X)<=20.*Scale && FMath::Abs(Left.Max.X-Right.Max.X)<=20.*Scale)
    {
        const double Low=Left.Max.Y-1.5;
        const double High=Right.Min.Y+1.5;
        Centre+=Frame.GetUnitAxis(EAxis::Y)*((Low+High)*.5);
        Width=High-Low;
    }

    else Width+=44.*Scale;

    const FBox& Wall=LeftError<=RightError || !Right.IsValid?Left:Right;
    if(!Wall.IsValid)
    {
        const double Thickness=ChapterWallThickness*Scale;
        Centre-=Normal*(Thickness*.5);
        return Thickness;
    }
    Centre+=Normal*Wall.GetCenter().X;
    return Wall.GetSize().X;
}

UStaticMeshComponent* FindPortalCollision(const AActor& Room)
{
    TInlineComponentArray<UStaticMeshComponent*> Meshes(&Room);
    for(auto* Mesh:Meshes)
        if(Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Game/SYXcomponent/Collision/SM_Portal_")))
            return Mesh;
    return nullptr;
}

bool AddHospitalPortalCap(AActor& Cap, const AActor& Room, UStaticMesh* Cube,
    const FVector& Outward, double FloorBottom)
{
    const FName RoomName=Room.GetClass()->GetFName();
    if(RoomName!=TEXT("roomS_C") && RoomName!=TEXT("roomS1_C"))return false;

    TInlineComponentArray<UStaticMeshComponent*> Meshes(&Room);
    for(const UStaticMeshComponent* Wall:Meshes)
    {
        const UStaticMesh* Mesh=Wall->GetStaticMesh();
        if(!Mesh || Mesh->GetFName()!=TEXT("SM_Portal_98efb532dfdd") ||
            FVector::DotProduct(Wall->GetRightVector(),Outward)<.95)continue;

        // Both hospital variants use this door mesh at each end, rotated in
        // opposite directions. These are the measured opening limits in its
        // asset space. Local +Y faces outwards and local X spans the jambs.
        constexpr double Jamb=15.10;
        constexpr double DoorHead=60.75;
        constexpr double InsideFace=-3.75;
        constexpr double OutsideFace=3.75;
        constexpr double PaintLine=34.5;
        const FTransform& Transform=Wall->GetComponentTransform();
        const FVector Scale=Transform.GetScale3D().GetAbs();
        const double Head=Transform.TransformPosition(FVector(0,0,DoorHead)).Z;
        const double Band=Transform.TransformPosition(FVector(0,0,PaintLine)).Z;
        if(FloorBottom>=Band || Band>=Head)continue;

        auto* Plaster=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/WJYcomponent/roomWJY1components/Architecture/Materials/M_Office_OriginalPlaster.M_Office_OriginalPlaster"));
        auto* Paint=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/WJYcomponent/roomWJY1components/Architecture/Materials/M_Office_OriginalGreenPaint.M_Office_OriginalGreenPaint"));
        const FVector Centre=Transform.TransformPosition(FVector(0,(InsideFace+OutsideFace)*.5,0));
        const double Width=2.*Jamb*Scale.X;
        const double Thickness=(OutsideFace-InsideFace)*Scale.Y;
        auto AddPanel=[&](double Low,double High,UMaterialInterface* Material)
        {
            FVector Position=Centre;
            Position.Z=(Low+High)*.5;
            AddChapterWall(Cap,Cube,Position,Wall->GetRightVector(),Width,High-Low,Material,false,Thickness);
        };
        if(Paint && Plaster)
        {
            AddPanel(FloorBottom,Band,Paint);
            AddPanel(Band,Head,Plaster);
        }
        else AddPanel(FloorBottom,Head,Plaster?Plaster:Paint);
        return true;
    }
    return false;
}

bool FitPortalOpening(UStaticMeshComponent& Portal, const FVector& Normal, double Bottom,
    double& Top, FVector& Centre, double& Width, double& Thickness)
{
    const double Scale=Portal.GetOwner()->GetActorScale3D().GetAbs().X;
    const FVector Along=FVector::CrossProduct(FVector::UpVector,Normal).GetSafeNormal();
    FVector Origin=Centre;
    Origin.Z=Bottom;
    const double RayDepth=420.*Scale;
    const double Step=12.*Scale;
    const int32 Samples=FMath::CeilToInt(FMath::Max(Width*1.5,580.*Scale)/Step);
    const double ProbeHeight=FMath::Min(145.*Scale,(Top-Bottom)*.35);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(MemoryPortalCapFit),true);
    auto Trace=[&](double Offset,double Height,bool bFromInside,FHitResult& Hit)
    {
        const FVector Point=Origin+Along*Offset+FVector(0,0,Height);
        const FVector Delta=Normal*(bFromInside?-RayDepth:RayDepth);
        return Portal.LineTraceComponent(Hit,Point+Delta,Point-Delta,Query);
    };
    auto Blocked=[&](double Offset,double Height)
    {
        FHitResult Hit;
        return Trace(Offset,Height,false,Hit) || Trace(Offset,Height,true,Hit);
    };

    int32 OpenStart=0;
    bool bSawWall=false,bOpen=false;
    double BestScore=DBL_MAX,Left=0.,Right=0.;
    for(int32 I=-Samples;I<=Samples;++I)
    {
        if(!Blocked(I*Step,ProbeHeight))
        {
            if(bSawWall && !bOpen){OpenStart=I;bOpen=true;}
            continue;
        }
        bSawWall=true;
        if(!bOpen)continue;
        bOpen=false;
        const double Low=OpenStart*Step,High=(I-1)*Step;
        if(High-Low<90.*Scale || High-Low>Width*2.5)continue;
        const double Distance=FMath::Max(Low,FMath::Max(0.,-High));
        if(Distance>Width*.8)continue;
        const double Score=Distance+FMath::Abs(Low+High)*.2;
        if(Score<BestScore){BestScore=Score;Left=Low;Right=High;}
    }
    if(BestScore==DBL_MAX)return false;

    auto FindEdge=[&](double Open,double Closed)
    {
        for(int32 I=0;I<8;++I)
        {
            const double Mid=(Open+Closed)*.5;
            if(Blocked(Mid,ProbeHeight))Closed=Mid;
            else Open=Mid;
        }
        return (Open+Closed)*.5;
    };
    Left=FindEdge(Left,Left-Step);
    Right=FindEdge(Right,Right+Step);
    const double Mid=(Left+Right)*.5;

    double InsidePlane=DBL_MAX,OutsidePlane=-DBL_MAX;
    for(double Offset:{Left-Step*.5,Right+Step*.5})
    {
        FHitResult Hit;
        if(Trace(Offset,ProbeHeight,true,Hit))
            InsidePlane=FMath::Min(InsidePlane,FVector::DotProduct(Hit.ImpactPoint-Origin,Normal));
        if(Trace(Offset,ProbeHeight,false,Hit))
            OutsidePlane=FMath::Max(OutsidePlane,FVector::DotProduct(Hit.ImpactPoint-Origin,Normal));
    }
    if(InsidePlane==DBL_MAX && OutsidePlane==-DBL_MAX)return false;
    constexpr double FallbackThickness=24.;
    if(InsidePlane==DBL_MAX)InsidePlane=OutsidePlane-FallbackThickness*Scale;
    if(OutsidePlane==-DBL_MAX || OutsidePlane-InsidePlane<2.*Scale || OutsidePlane-InsidePlane>160.*Scale)
        OutsidePlane=InsidePlane+FallbackThickness*Scale;

    // Furniture and the distant ceiling never determine the door head. The
    // portal proxy contains the shell, so its first solid row is the lintel.
    for(double Height=ProbeHeight+Step;Height<Top-Bottom;Height+=Step)
    {
        if(!Blocked(Mid,Height))continue;
        double Low=Height-Step,High=Height;
        for(int32 I=0;I<7;++I)
        {
            const double At=(Low+High)*.5;
            if(Blocked(Mid,At))High=At;
            else Low=At;
        }
        Top=Bottom+High+1.5;
        break;
    }
    Width=Right-Left+3.;
    Thickness=OutsidePlane-InsidePlane;
    Centre=Origin+Along*Mid+Normal*((InsidePlane+OutsidePlane)*.5);
    Centre.Z=(Bottom+Top)*.5;
    return true;
}

// The stock trim projects beyond the wall by a few centimetres. Keep the
// room-facing profile and give the X trim ownership of its corner returns.
void FitWJYTopTrim(const AActor& Room, const FVector& Min, const FVector& Max,
    const TArray<UStaticMeshComponent*>& Meshes)
{
    const FTransform Transform=Room.GetActorTransform();
    for(UStaticMeshComponent* Mesh:Meshes)
    {
        const FString Name=Mesh->GetName();
        if(!Mesh->GetStaticMesh() || !Name.StartsWith(TEXT("WJY")) ||
            (!Name.EndsWith(TEXT("_WallTopTrim")) && !Name.EndsWith(TEXT("_TopCap"))))continue;
        const FBox Box=Mesh->Bounds.GetBox().TransformBy(Transform.Inverse());
        const int32 Axis=Box.GetSize().X<Box.GetSize().Y?0:1;
        const double Inset=Axis==1 ? ChapterWallThickness+4. : 0.;
        FBox Fixed=Box;
        Fixed.Min.X=FMath::Max(Box.Min.X,Min.X+Inset);
        Fixed.Max.X=FMath::Min(Box.Max.X,Max.X-Inset);
        Fixed.Min.Y=FMath::Max(Box.Min.Y,Min.Y);
        Fixed.Max.Y=FMath::Min(Box.Max.Y,Max.Y);
        const FVector Sizes=Fixed.GetSize();
        if(Sizes.X<=0. || Sizes.Y<=0. || Sizes.Equals(Box.GetSize(),.05))continue;
        const FQuat Rotation=Transform.GetRotation().Inverse()*Mesh->GetComponentQuat();
        const FVector LocalScale=Sizes/Box.GetSize();
        FVector Scale=Mesh->GetComponentScale();
        for(int32 ComponentAxis=0;ComponentAxis<3;++ComponentAxis)
        {
            FVector Unit=FVector::ZeroVector;
            Unit[ComponentAxis]=1.;
            Scale[ComponentAxis]*=FVector::DotProduct(Rotation.RotateVector(Unit).GetAbs(),LocalScale);
        }
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetWorldScale3D(Scale);
        const FVector Target=Transform.TransformPosition(Fixed.GetCenter());
        Mesh->AddWorldOffset(Target-Mesh->Bounds.Origin);
    }
}

// Represent the coverage on a side in horizontal-distance/height coordinates.
// Splitting at authored edges retains narrow seams that a sampled trace misses.
int32 RepairWJYRoom(AActor& Room, const FMemoryRoomDefinition& Definition,
    const TArray<FTransform>& Doors, double DoorHalfWidth, UStaticMesh* Cube)
{
    if(Definition.Footprints.Num()!=1)return 0;
    const FMemoryRoomFootprint& Footprint=Definition.Footprints[0];
    const FVector Min=Footprint.LocalTransform.GetLocation()-Footprint.HalfExtent;
    const FVector Max=Footprint.LocalTransform.GetLocation()+Footprint.HalfExtent;
    const double Bottom=Definition.FloorHeight-.5;
    const double Top=WallTop(Definition)+.5;
    if(Top-Bottom<200.)return 0;
    const FTransform RoomTransform=Room.GetActorTransform();
    TArray<UStaticMeshComponent*> Meshes;
    Room.GetComponents(Meshes);
    int32 Patches=0;
    for(int32 Axis:{0,1})for(double Sign:{-1.,1.})
    {
        const int32 Along=1-Axis;
        const double Edge=Sign<0.?Min[Axis]:Max[Axis];
        // The X walls own the four corner returns. Y walls stop at them.
        const double Inset=Axis==0?0.:ChapterWallThickness;
        const FBox2D Side(FVector2D(Min[Along]+Inset,Bottom),FVector2D(Max[Along]-Inset,Top));
        if(Side.Min.X>=Side.Max.X)continue;
        TArray<FBox2D> Coverage;
        TArray<double> Heights{Bottom,Top};
        auto Cover=[&](double Left,double Right,double Low,double High)
        {
            const FVector2D A(FMath::Max(Left,Side.Min.X),FMath::Max(Low,Bottom));
            const FVector2D B(FMath::Min(Right,Side.Max.X),FMath::Min(High,Top));
            if(B.X<=A.X || B.Y<=A.Y)return;
            Coverage.Emplace(A,B);
            Heights.AddUnique(A.Y);
            Heights.AddUnique(B.Y);
        };
        for(UStaticMeshComponent* Mesh:Meshes)
        {
            if(!Mesh->GetStaticMesh() || Mesh->bHiddenInGame || !Mesh->IsVisible())continue;
            const FString Name=Mesh->GetName();
            if(!Name.StartsWith(TEXT("WJY")))continue;
            const FBox Box=Mesh->Bounds.GetBox().TransformBy(RoomTransform.Inverse());
            const double Depth=Box.Max[Axis]-Box.Min[Axis];
            const double AlongSize=Box.Max[Along]-Box.Min[Along];
            const double InnerFace=Sign<0.?Box.Max[Axis]:Box.Min[Axis];
            const bool bGlass=Name.Contains(TEXT("WindowGlass"));
            const double InnerDepth=Sign*(Edge-InnerFace);
            const bool bBacking=Depth>=90. && FMath::Abs(InnerDepth-ChapterWallThickness)<16.;
            const double CentreDepth=Sign*(Edge-Box.GetCenter()[Axis]);
            if((bGlass && CentreDepth>=0. && CentreDepth<ChapterWallThickness) ||
                (bBacking && AlongSize>MinimumWallSpan))
            {
                // Include the small frame reveal around each glass pane.
                const double Reveal=bGlass?12.:0.;
                Cover(Box.Min[Along]-Reveal,Box.Max[Along]+Reveal,Box.Min.Z-Reveal,Box.Max.Z+Reveal);
            }
        }
        for(const FTransform& Door:Doors)
        {
            const FVector Local=Door.GetLocation();
            if(FMath::Abs(Local[Axis]-Edge)>40. || Sign*Door.GetRotation().GetForwardVector()[Axis]<.8)continue;
            Cover(Local[Along]-DoorHalfWidth,Local[Along]+DoorHalfWidth,Bottom,Bottom+310.);
        }
        Heights.Sort();
        TArray<FBox2D> Gaps;
        for(int32 Row=1;Row<Heights.Num();++Row)
        {
            const double Low=Heights[Row-1],High=Heights[Row],Mid=(Low+High)*.5;
            TArray<FVector2D> Spans;
            for(const FBox2D& Box:Coverage)if(Mid>Box.Min.Y && Mid<Box.Max.Y)
                Spans.Emplace(Box.Min.X,Box.Max.X);
            Spans.Sort([](const FVector2D& A,const FVector2D& B){return A.X<B.X;});
            auto AddGap=[&](double Left,double Right)
            {
                if(Right-Left<MinimumWallSpan)return;
                if(FBox2D* Previous=Gaps.FindByPredicate([&](const FBox2D& B)
                    {return B.Min.X==Left && B.Max.X==Right && B.Max.Y==Low;}))
                    Previous->Max.Y=High;
                else Gaps.Emplace(FVector2D(Left,Low),FVector2D(Right,High));
            };
            double Left=Side.Min.X;
            for(const FVector2D& Span:Spans)
            {
                AddGap(Left,Span.X);
                Left=FMath::Max(Left,Span.Y);
            }
            AddGap(Left,Side.Max.X);
        }
        FVector Direction=FVector::ZeroVector;
        Direction[Axis]=Sign;
        const FVector Normal=RoomTransform.TransformVectorNoScale(Direction);
        for(const FBox2D& Gap:Gaps)
        {
            const FVector2D Size=Gap.GetSize();
            if(Size.Y<MinimumWallSpan)continue;
            FVector Position(0,0,Gap.GetCenter().Y);
            Position[Axis]=Edge-Sign*ChapterWallThickness*.5;
            Position[Along]=Gap.GetCenter().X;
            const FVector Centre=RoomTransform.TransformPosition(Position);
            AddChapterWall(Room,Cube,Centre,Normal,Size.X,Size.Y,NearestWallMaterial(Room,Centre,Normal),true);
            ++Patches;
        }
    }
    return Patches;
}

UMaterialInterface* FindCeilingWallMaterial(const AActor& Room, const UStaticMeshComponent& Ceiling)
{
    const FTransform RoofTransform=Ceiling.GetComponentTransform();
    const FVector Origin=RoofTransform.GetLocation();
    const FQuat Rotation=RoofTransform.GetRotation();
    const FVector RoofExtent=Ceiling.GetComponentScale().GetAbs()*50.;
    TArray<UStaticMeshComponent*> Meshes;
    Room.GetComponents(Meshes);
    UMaterialInterface* Selected=nullptr;
    double Best=DBL_MAX;
    for(UStaticMeshComponent* Mesh:Meshes)
    {
        if(!Mesh->GetStaticMesh() || !Mesh->IsVisible() || Mesh->bHiddenInGame)continue;
        const FString Part=Mesh->GetName();
        if(Part.Contains(TEXT("Trim")) || Part.Contains(TEXT("Skirt")) ||
            Part.Contains(TEXT("TopCap")) || Part.Contains(TEXT("ChairRail")))continue;
        const FBox Bounds=Mesh->Bounds.GetBox();
        const FVector Extent=Bounds.GetExtent();
        const double Span=FMath::Max(Extent.X,Extent.Y);
        if(Extent.Z<45. || Span<65.)continue;
        const bool WallShape=Extent.Z>=65. && FMath::Min(Extent.X,Extent.Y)<=FMath::Min(170.,Span*.4);

        const FVector Offset=Rotation.UnrotateVector(Bounds.GetCenter()-Origin);
        const FVector LocalExtent=Rotation.UnrotateVector(FVector(Extent.X,0,0)).GetAbs()
            +Rotation.UnrotateVector(FVector(0,Extent.Y,0)).GetAbs();
        const bool AlongX=FMath::Abs(Offset.X)<=RoofExtent.X+LocalExtent.X+60.;
        const bool AlongY=FMath::Abs(Offset.Y)<=RoofExtent.Y+LocalExtent.Y+60.;
        const bool OnEdgeX=FMath::Abs(FMath::Abs(Offset.X)-RoofExtent.X)<=LocalExtent.X+200.;
        const bool OnEdgeY=FMath::Abs(FMath::Abs(Offset.Y)-RoofExtent.Y)<=LocalExtent.Y+200.;
        if(!(AlongX && AlongY && (OnEdgeX || OnEdgeY)))continue;

        // Measure to the wall surface, not to the centre of a long wall segment.
        const double DX=FMath::Max(0.,FMath::Abs(Origin.X-Bounds.GetCenter().X)-Extent.X);
        const double DY=FMath::Max(0.,FMath::Abs(Origin.Y-Bounds.GetCenter().Y)-Extent.Y);
        const double HeightGap=FMath::Abs(Origin.Z-RoofExtent.Z-Bounds.Max.Z);
        const double Distance=FMath::Sqrt(DX*DX+DY*DY)+HeightGap*.6;
        for(UMaterialInterface* Material:Mesh->GetMaterials())
        {
            if(!Material || Material->GetBlendMode()!=BLEND_Opaque ||
                Material->GetShadingModels().HasShadingModel(MSM_SingleLayerWater) ||
                Material->GetPathName().StartsWith(TEXT("/Engine/")))continue;
            const FString Name=Material->GetName();
            const bool NamedWall=Part.Contains(TEXT("Wall")) || Name.Contains(TEXT("Wall")) ||
                Name.Contains(TEXT("Brick")) || Name.Contains(TEXT("Plaster")) || Name.Contains(TEXT("Concrete"));
            if(!WallShape && !NamedWall)continue;
            double Score=Distance+(WallShape?0.:150.);
            if(Name.Contains(TEXT("Wall")) || Name.Contains(TEXT("Plaster")) ||
                Name.Contains(TEXT("Brick")) || Name.Contains(TEXT("Concrete")))Score-=65.;
            if(Name.Contains(TEXT("Trim")) || Name.Contains(TEXT("Handle")) ||
                Name.Contains(TEXT("Frame")) || Name.Contains(TEXT("Glass")))Score+=260.;
            if(Score<Best){Best=Score;Selected=Material;}
        }
    }
    return Selected;
}
}

class FMemoryChapterLayoutElement final:public IPCGElement
{
public:
    virtual bool CanExecuteOnlyOnMainThread(FPCGContext*) const override {return true;}
    virtual bool IsCacheable(const UPCGSettings*) const override {return false;}
protected:
    virtual bool ExecuteInternal(FPCGContext* Context) const override
    {
        AMemoryChapterPCG* Chapter=Cast<AMemoryChapterPCG>(Context->GetTargetActor(nullptr));
        if(!Chapter || !Chapter->PrepareLayout())return true;
        auto Emit=[&](FName Pin,const TArray<FTransform>& Transforms,const TArray<FString>& Classes)
        {
            UPCGPointData* Data=NewObject<UPCGPointData>();
            FPCGMetadataAttribute<FString>* Class=Data->MutableMetadata()->CreateAttribute<FString>(TEXT("RoomClass"),FString(),false,true);
            for(int32 I=0;I<Transforms.Num();++I)
            {
                FPCGPoint& P=Data->GetMutablePoints().AddDefaulted_GetRef();P.Transform=Transforms[I];P.Seed=HashCombine(GetTypeHash(Chapter->Seed),GetTypeHash(I));
                Data->MutableMetadata()->InitializeOnSet(P.MetadataEntry);
                if(Classes.IsValidIndex(I))Class->SetValue(P.MetadataEntry,Classes[I]);
            }
            FPCGTaggedData& Out=Context->OutputData.TaggedData.Emplace_GetRef();Out.Pin=Pin;Out.Data=Data;
        };
        TArray<FTransform> Transforms;TArray<FString> Classes;
        for(const FMemoryChapterPlacement& P:Chapter->PlannedRooms){Transforms.Add(P.Transform);Classes.Add(P.RoomClass->GetPathName());}
        Emit(TEXT("Rooms"),Transforms,Classes);
        Emit(TEXT("Caps"),Chapter->PlannedCaps,{});
        Emit(TEXT("Ceilings"),Chapter->PlannedCeilings,{});
        return true;
    }
};
TArray<FPCGPinProperties> UMemoryChapterLayoutSettings::OutputPinProperties()const
{return {FPCGPinProperties(TEXT("Rooms"),EPCGDataType::Point),FPCGPinProperties(TEXT("Caps"),EPCGDataType::Point),FPCGPinProperties(TEXT("Ceilings"),EPCGDataType::Point)};}
FPCGElementPtr UMemoryChapterLayoutSettings::CreateElement()const{return MakeShared<FMemoryChapterLayoutElement>();}

AMemoryChapterPCG::AMemoryChapterPCG()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=false;
    UBoxComponent* ChapterBounds=CreateDefaultSubobject<UBoxComponent>(TEXT("ChapterBounds"));
    ChapterBounds->SetBoxExtent(FVector(200000,200000,2000));ChapterBounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ChapterBounds->SetCanEverAffectNavigation(false);SetRootComponent(ChapterBounds);
    PCGComponent=CreateDefaultSubobject<UPCGComponent>(TEXT("ChapterRoomsPCG"));
    PCGComponent->GenerationTrigger=EPCGComponentGenerationTrigger::GenerateOnDemand;
    PCGComponent->OnPCGGraphGeneratedExternal.AddDynamic(this,&AMemoryChapterPCG::OnGraphGenerated);
    PCGComponent->OnPCGGraphCancelledExternal.AddDynamic(this,&AMemoryChapterPCG::OnGraphCancelled);
}
void AMemoryChapterPCG::ConfigurePlaygroundTreeCollision(AActor& Room, const TArray<UStaticMeshComponent*>& Meshes) const
{
    if(Room.GetClass()->GetFName()!=FName(TEXT("roomFJH2_C")))return;
    UStaticMesh* TreeTrunkCylinderMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if(!TreeTrunkCylinderMesh)return;
    const auto* TreePart=Meshes.FindByPredicate([](const UStaticMeshComponent* Part)
        {return Part->GetFName()==FName(TEXT("TreePart0"));});
    if(!TreePart)return;
    UStaticMeshComponent* Tree=*TreePart;

    // The imported convex hull spans the canopy. Fit an upright cylinder to the lower trunk in world centimetres.
    const FVector Center=Tree->GetComponentLocation()+Tree->GetComponentQuat().RotateVector(FVector(4,-8,113));
    const FVector Extent=TreeTrunkCylinderMesh->GetBounds().BoxExtent;
    const FVector HalfSize(62,62,115);
    const FTransform WorldTransform(Room.GetActorQuat(),Center,HalfSize/Extent);
    USceneComponent* Root=Room.GetRootComponent();
    auto* Trunk=NewObject<UStaticMeshComponent>(&Room,TEXT("TreeTrunkCollision"));
    Room.AddInstanceComponent(Trunk);
    Trunk->SetupAttachment(Root);
    Trunk->SetMobility(EComponentMobility::Movable);
    Trunk->SetStaticMesh(TreeTrunkCylinderMesh);
    Trunk->SetRelativeTransform(WorldTransform.GetRelativeTransform(Root->GetComponentTransform()));
    Trunk->SetCollisionProfileName(TEXT("BlockAll"));
    Trunk->SetGenerateOverlapEvents(false);
    Trunk->SetVisibility(false);
    Trunk->SetHiddenInGame(true);
    Trunk->SetCastShadow(false);
    Trunk->RegisterComponent();

    Tree->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Tree->SetCanEverAffectNavigation(false);
}

void AMemoryChapterPCG::Initialize(AActor* InOwner,UMemoryRoomCatalog* InCatalog,int32 InStage,int32 Count,int32 InSeed,UPCGGraph* Graph)
{
    SetOwner(InOwner);Catalog=InCatalog;Stage=InStage;TargetRooms=Count;Seed=InSeed;
    PCGComponent->Seed=Seed;PCGComponent->SetGraph(Graph);
    GraphStartedAt=FPlatformTime::Seconds();
    bWaitingForGraph=true;
    SetActorTickEnabled(true);
    PCGComponent->GenerateLocal(true);
}
bool AMemoryChapterPCG::PrepareLayout()
{
    if(bPrepared)return !bFailed;
    bPrepared=true;
    const bool Planned = bUsingFallbackLayout
        ? FMemoryChapterFallback::Load(*Catalog,Stage,TargetRooms,GetActorTransform(),PlannedRooms,PlannedCaps,PlannedCapRoomIndices,FallbackItemFloors,FallbackEntry,FailureReason)
        : UMemoryRoomPlanner::BuildStagePlan(Catalog,Stage,TargetRooms,Seed,GetActorTransform(),PlannedRooms,PlannedCaps,FailureReason,&PlannedCapRoomIndices);
    if(!Planned)
    {bFailed=true;return false;}
    TargetRooms=PlannedRooms.Num();
    const int32 DeclaredCaps=PlannedCaps.Num();
    int32 PlacementIndex=0;
    for(const FMemoryChapterPlacement& Placement:PlannedRooms)
    {
        const FMemoryRoomDefinition* Definition=Catalog->Rooms.FindByPredicate([&](const FMemoryRoomDefinition& D){return D.RoomClass==Placement.RoomClass;});
        if(!Definition){bFailed=true;FailureReason=TEXT("Missing baked room definition");return false;}
        const int32 RoomIndex=PlacementIndex++;
        const double RoomScale=Placement.Transform.GetScale3D().X;
        auto FitsOpening=[](const FMemoryRoomFootprint& Gap,const FTransform& Door)
        {
            const FVector In=Gap.LocalTransform.InverseTransformPosition(Door.GetLocation());
            return FMath::Abs(In.X)<250 && FMath::Abs(In.Y)<Gap.HalfExtent.Y+150 &&
                FVector::DotProduct(Gap.LocalTransform.GetRotation().GetForwardVector(),Door.GetRotation().GetForwardVector())>.5f;
        };
        const FTransform Incoming(FRotator(0,180,0),FVector::ZeroVector);
        auto CapTransform=[&](const FMemoryRoomFootprint& Gap)
        {
            FTransform World=Gap.LocalTransform*Placement.Transform;
            const double ScaleY=FMath::Max(double(KINDA_SMALL_NUMBER),Gap.HalfExtent.Y*2*RoomScale/FMath::Max(80.f,Catalog->BoundaryCapWidth));
            World.SetScale3D(FVector(RoomScale,ScaleY,RoomScale));
            World.SetLocation(World.TransformPosition(FVector(0,-Catalog->BoundaryCapCenterY,0)));
            return World;
        };
        auto AddCap=[&](const FMemoryRoomFootprint& Gap)
        {
            PlannedCaps.Add(CapTransform(Gap));
            PlannedCapRoomIndices.Add(RoomIndex);
        };
        // A doorway with a measured opening uses that opening's centre and
        // width. A span shared by several ports is still split around them.
        auto SinglePortGap=[&](const FTransform& Door)
        {
            return Definition->BoundaryOpenings.FindByPredicate([&](const FMemoryRoomFootprint& Gap)
            {
                if(!FitsOpening(Gap,Door))return false;
                int32 Ports=FitsOpening(Gap,Incoming)?1:0;
                for(const FTransform& Exit:Definition->Exits)Ports+=FitsOpening(Gap,Exit)?1:0;
                return Ports==1;
            });
        };
        TSet<const FMemoryRoomFootprint*> SealedOpenings;
        for(int32 Cap=0;Cap<DeclaredCaps;++Cap)
        {
            if(PlannedCapRoomIndices[Cap]!=RoomIndex)continue;
            const FTransform Local=PlannedCaps[Cap].GetRelativeTransform(Placement.Transform);
            if(const auto* Gap=SinglePortGap(Local))
            {
                PlannedCaps[Cap]=CapTransform(*Gap);
                SealedOpenings.Add(Gap);
            }
        }
        const float PassageHalfWidth=FMath::Clamp(Catalog->BoundaryCapWidth*.5f,170.f,300.f);
        if(RoomIndex==0)
        {
            if(const auto* Gap=SinglePortGap(Incoming))
            {
                AddCap(*Gap);
                SealedOpenings.Add(Gap);
            }
            else
            {
                FMemoryRoomFootprint RootIncoming;
                RootIncoming.LocalTransform=Incoming;
                RootIncoming.HalfExtent=FVector(25,PassageHalfWidth,350);
                AddCap(RootIncoming);
            }
        }
        for(const FMemoryRoomFootprint& Gap:Definition->BoundaryOpenings)
        {
            if(SealedOpenings.Contains(&Gap))continue;
            TArray<FMemoryRoomFootprint> Remaining{Gap};
            auto KeepDoor=[&](const FTransform& Door)
            {
                TArray<FMemoryRoomFootprint> Next;
                for(const FMemoryRoomFootprint& Part:Remaining)
                {
                    if(!FitsOpening(Part,Door)){Next.Add(Part);continue;}
                    const float Center=Part.LocalTransform.InverseTransformPosition(Door.GetLocation()).Y;
                    const float Lo=-Part.HalfExtent.Y,Hi=Part.HalfExtent.Y;
                    auto KeepSpan=[&](float A,float B)
                    {
                        if(B-A<MinimumWallSpan)return;
                        FMemoryRoomFootprint Section=Part;Section.HalfExtent.Y=(B-A)*.5f;
                        Section.LocalTransform.SetLocation(Part.LocalTransform.TransformPosition(FVector(0,(A+B)*.5f,0)));Next.Add(Section);
                    };
                    KeepSpan(Lo,FMath::Min(Hi,Center-PassageHalfWidth));
                    KeepSpan(FMath::Max(Lo,Center+PassageHalfWidth),Hi);
                }
                Remaining=MoveTemp(Next);
            };
            // Carve only the doorway width, not a whole open side. Incoming
            // connections and declared exits retain their exact original lane.
            KeepDoor(Incoming);
            for(const FTransform& Exit:Definition->Exits)KeepDoor(Exit);
            for(const FMemoryRoomFootprint& Part:Remaining)AddCap(Part);
        }
        for(const FMemoryRoomFootprint& Roof:Definition->Ceilings)
        {
            FTransform World=Roof.LocalTransform*Placement.Transform;
            World.SetScale3D(World.GetScale3D()*Roof.HalfExtent/50.);
            PlannedCeilings.Add(World);
            PlannedCeilingRoomIndices.Add(int32(&Placement-PlannedRooms.GetData()));
        }
    }
    UE_LOG(LogTemp,Display,TEXT("V13_BOUNDARY_CAP_PLAN declared=%d additional=%d root_incoming=1 cap_width=%.1f"),DeclaredCaps,PlannedCaps.Num()-DeclaredCaps,Catalog->BoundaryCapWidth);
    return true;
}
void AMemoryChapterPCG::OnGraphCancelled(UPCGComponent*)
{
    if(bCleaning || bFailed || !bWaitingForGraph)return;
    bWaitingForGraph=false;
    bFailed=true;
    FailureReason=TEXT("Room PCG cancelled before generating chapter actors");
    SetActorTickEnabled(false);
}
void AMemoryChapterPCG::OnGraphGenerated(UPCGComponent*)
{
    if(bCleaning || bFailed || !bWaitingForGraph)return;
    bWaitingForGraph=false;
    TArray<AActor*> Outputs;GetAttachedActors(Outputs,true,false);
    TMap<UClass*,int32> Counts;
    for(AActor* Actor:Outputs)
    {
        if(!IsValid(Actor))continue;
        if(Actor->ActorHasTag(TEXT("MemoryChapterRoom")))
        {
            Rooms.Add(Actor);Counts.FindOrAdd(Actor->GetClass())++;
            Actor->Tags.AddUnique(TEXT("MemoryPlannedRoom"));
            TArray<UArrowComponent*> Arrows;Actor->GetComponents(Arrows);for(UArrowComponent* A:Arrows)A->SetHiddenInGame(true);
            TArray<UStaticMeshComponent*> Meshes;Actor->GetComponents(Meshes);
            WidenToyRoomTunnel(*Actor,Meshes);
            ConfigurePlaygroundTreeCollision(*Actor,Meshes);
            for(UStaticMeshComponent* M:Meshes)for(UMaterialInterface* Mat:M->GetMaterials())
                if(Mat && (IsTranslucentBlendMode(Mat->GetBlendMode()) || Mat->GetShadingModels().HasShadingModel(MSM_SingleLayerWater)))M->SetForceDisableNanite(true);
            InstancePartyBalloons(*Actor,Meshes);
        }
        else if(Actor->ActorHasTag(TEXT("MemoryChapterCap")))
        {
            Caps.Add(Actor);
            TArray<UPrimitiveComponent*> Parts;
            Actor->GetComponents(Parts);
            for(UPrimitiveComponent* Part:Parts)
            {
                Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Part->SetCanEverAffectNavigation(false);
                Part->SetHiddenInGame(true);
            }
        }
        else if(Actor->IsA<AMemoryChapterCeiling>())Ceilings.Add(Actor);
    }
    if (MemoryLocalization::IsEnglish()) RefreshPrintedLanguage();
    TArray<AActor*> RoomByPlacement;
    for(const FMemoryChapterPlacement& Placement:PlannedRooms)
    {
        const auto* Match=Rooms.FindByPredicate([&](const AActor* Room)
        {
            return Room->GetClass()==Placement.RoomClass &&
                Room->GetActorLocation().Equals(Placement.Transform.GetLocation(),1.);
        });
        RoomByPlacement.Add(Match ? Match->Get() : nullptr);
    }
    UStaticMesh* WallMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    UMaterialInterface* ChristmasWood=nullptr;
    if(RoomByPlacement.ContainsByPredicate([](const AActor* Room)
        {return IsValid(Room) && Room->GetClass()->GetFName()==TEXT("roomChristmas_C");}))
        ChristmasWood=LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/DreamscapeSeries/DreamscapeFarm/Materials/Buildings/MI_Farm_ExteriorWoodTrim_01.MI_Farm_ExteriorWoodTrim_01"));
    int32 CapWalls=0,WJYRooms=0,WJYPatches=0,ReplacedCaps=0;
    TSet<AActor*> RepairedRooms;
    for(int32 Index=0;Index<RoomByPlacement.Num();++Index)
    {
        AActor* Room=RoomByPlacement[Index];
        if(!Room || !IsWJYRoom(*Room))continue;
        const auto* Definition=Catalog->Rooms.FindByPredicate([&](const FMemoryRoomDefinition& D)
            {return D.RoomClass==Room->GetClass();});
        if(!Definition || Definition->Footprints.Num()!=1)continue;
        TArray<FTransform> Doors;
        if(Index>0)Doors.Emplace(FRotator(0,180,0),FVector::ZeroVector);
        for(const FTransform& Exit:Definition->Exits)
        {
            const FVector Port=Room->GetActorTransform().TransformPosition(Exit.GetLocation());
            if(Rooms.ContainsByPredicate([&](const AActor* Child)
                {return Child!=Room && FVector::DistSquared2D(Child->GetActorLocation(),Port)<4.;}))
                Doors.Add(Exit);
        }
        const double HalfWidth=FMath::Clamp(Catalog->BoundaryCapWidth*.5,170.,300.);
        const int32 Patches=RepairWJYRoom(*Room,*Definition,Doors,HalfWidth,WallMesh);
        if(Patches>0)
        {
            RepairedRooms.Add(Room);
            ++WJYRooms;
            WJYPatches+=Patches;
            UE_LOG(LogTemp,Display,TEXT("SYX_WJY_WALL room=%s repairs=%d connected_ports=%d"),*Room->GetName(),Patches,Doors.Num());
        }
    }
    for(AActor* Cap:Caps)
    {
        const int32 Index=PlannedCaps.IndexOfByPredicate([&](const FTransform& Planned)
            {return Cap->GetActorTransform().Equals(Planned,.1);});
        if(!PlannedCapRoomIndices.IsValidIndex(Index))continue;
        AActor* Room=RoomByPlacement[PlannedCapRoomIndices[Index]];
        if(!Room)continue;
        if(RepairedRooms.Contains(Room)){++ReplacedCaps;continue;}
        const auto* Definition=Catalog->Rooms.FindByPredicate([&](const FMemoryRoomDefinition& D)
            {return D.RoomClass==Room->GetClass();});
        if(!Definition)continue;
        const FTransform& Planned=PlannedCaps[Index];
        const FVector Normal=Planned.GetRotation().GetForwardVector();
        FVector Centre=Planned.TransformPosition(FVector(0,Catalog->BoundaryCapCenterY,0));
        UStaticMeshComponent* Portal=Stage>1?FindPortalCollision(*Room):nullptr;
        if(Portal && Definition->BoundaryOpenings.IsEmpty())
            Centre=Planned.GetLocation();
        const FTransform& RoomTransform=Room->GetActorTransform();
        const FVector Local=RoomTransform.InverseTransformPosition(Centre);
        const FVector LocalNormal=RoomTransform.InverseTransformVectorNoScale(Normal);
        double BestEdgeDistance=200., EdgeShift=0.;
        for(const FMemoryRoomFootprint& Footprint:Definition->Footprints)
        {
            const FTransform& Foot=Footprint.LocalTransform;
            const FVector Relative=Foot.InverseTransformPosition(Local);
            const FVector Direction=Foot.InverseTransformVectorNoScale(LocalNormal);
            if(FMath::Max(FMath::Abs(Direction.X),FMath::Abs(Direction.Y))<.95)continue;
            const int32 Axis=FMath::Abs(Direction.X)>FMath::Abs(Direction.Y)?0:1;
            if(FMath::Abs(Relative[1-Axis])>Footprint.HalfExtent[1-Axis]+100.)continue;
            const double Distance=Footprint.HalfExtent[Axis]-FMath::Sign(Direction[Axis])*Relative[Axis];
            if(FMath::Abs(Distance)>=BestEdgeDistance)continue;
            BestEdgeDistance=FMath::Abs(Distance);
            EdgeShift=Distance*RoomTransform.GetScale3D().X;
        }
        Centre+=Normal*EdgeShift;
        const double Bottom=RoomTransform.TransformPosition(FVector(0,0,Definition->FloorHeight)).Z-1.;
        if(Stage==3 && AddHospitalPortalCap(*Cap,*Room,WallMesh,Normal,Bottom))
        {
            ++CapWalls;
            continue;
        }
        double CeilingBottom=DBL_MAX;
        const FVector WallPoint=RoomTransform.InverseTransformPosition(Centre);
        for(const FMemoryRoomFootprint& Roof:Definition->Ceilings)
        {
            const FVector RoofPoint=Roof.LocalTransform.InverseTransformPosition(WallPoint);
            if(FMath::Abs(RoofPoint.X)<=Roof.HalfExtent.X+50. && FMath::Abs(RoofPoint.Y)<=Roof.HalfExtent.Y+50.)
                CeilingBottom=FMath::Min(CeilingBottom,Roof.LocalTransform.GetLocation().Z-Roof.HalfExtent.Z);
        }
        if(CeilingBottom==DBL_MAX)CeilingBottom=WallTop(*Definition);
        double Top=RoomTransform.TransformPosition(FVector(0,0,CeilingBottom)).Z+1.;
        Centre.Z=(Bottom+Top)*.5;
        double Width=Catalog->BoundaryCapWidth*FMath::Abs(Planned.GetScale3D().Y);
        double Thickness=0.;
        if(!Portal || !FitPortalOpening(*Portal,Normal,Bottom,Top,Centre,Width,Thickness))
            Thickness=FitBoundaryCap(*Room,Normal,Bottom,Top,Centre,Width);
        UMaterialInterface* Material=ChristmasWood && Room->GetClass()->GetFName()==TEXT("roomChristmas_C")
            ?ChristmasWood:NearestWallMaterial(*Room,Centre,Normal,Stage>1);
        if(Stage>1 && !Material)
            Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/WJYcomponent/roomWJY1components/Architecture/Materials/M_Office_OriginalPlaster.M_Office_OriginalPlaster"));
        if(Portal && Room->GetClass()->GetFName()==TEXT("roomSun_C"))
        {
            auto* Plaster=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/WJYcomponent/roomWJY1components/Architecture/Materials/M_Office_OriginalPlaster.M_Office_OriginalPlaster"));
            auto* Paint=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/WJYcomponent/roomWJY1components/Architecture/Materials/M_Office_OriginalGreenPaint.M_Office_OriginalGreenPaint"));
            const double Band=Bottom+(Top-Bottom)*.38;
            FVector Lower=Centre,Upper=Centre;
            Lower.Z=(Bottom+Band)*.5;
            Upper.Z=(Band+Top)*.5;
            AddChapterWall(*Cap,WallMesh,Lower,Normal,Width,Band-Bottom,Paint?Paint:Material,false,Thickness);
            AddChapterWall(*Cap,WallMesh,Upper,Normal,Width,Top-Band,Plaster?Plaster:Material,false,Thickness);
        }
        else AddChapterWall(*Cap,WallMesh,Centre,Normal,Width,Top-Bottom,Material,false,Thickness);
        ++CapWalls;
    }
    // The Christmas room has openings between structural wall sections that are not all authored as door ports.
    // Measure the actual perimeter after applying the usual PCG caps and leave only connected door lanes open.
    for(int32 RoomIndex=0;RoomIndex<RoomByPlacement.Num();++RoomIndex)
    {
        AActor* Room=RoomByPlacement[RoomIndex];
        if(!IsValid(Room) || Room->GetClass()->GetFName()!=TEXT("roomChristmas_C"))continue;
        const auto* Definition=Catalog->Rooms.FindByPredicate([&](const FMemoryRoomDefinition& D)
            {return D.RoomClass==Room->GetClass();});
        if(!Definition)continue;
        const FTransform& Transform=Room->GetActorTransform();
        const double Scale=FMath::Abs(Transform.GetScale3D().X);
        const double Bottom=Transform.TransformPosition(FVector(0,0,Definition->FloorHeight)).Z-2.;
        const double Top=Transform.TransformPosition(FVector(0,0,WallTop(*Definition))).Z+2.;
        TArray<FTransform> Connections;
        if(RoomIndex>0)Connections.Add(FTransform(FRotator(0,180,0))*Transform);
        for(const auto& Child:PlannedRooms)
            if(Child.ParentRoom==RoomIndex && Definition->Exits.IsValidIndex(Child.ParentExit))
                Connections.Add(Definition->Exits[Child.ParentExit]*Transform);
        TInlineComponentArray<UStaticMeshComponent*> Walls(Room);
        for(AActor* Cap:Caps)
        {
            TInlineComponentArray<UStaticMeshComponent*> Parts(Cap);
            for(auto* Part:Parts)if(Part->ComponentHasTag(TEXT("MemoryWallRepair")))Walls.Add(Part);
        }
        const auto IsSealed=[&](const FVector& Point,const FVector& Normal)
        {
            const FVector Reach=Normal*(230.*Scale);
            const FVector A=Point-Reach,B=Point+Reach;
            const FBox Ray(A.ComponentMin(B)-FVector(2),A.ComponentMax(B)+FVector(2));
            for(auto* Wall:Walls)
            {
                const bool bRepair=Wall->ComponentHasTag(TEXT("MemoryWallRepair"));
                if(!Wall->GetStaticMesh() || (!bRepair && (!Wall->IsVisible() || Wall->bHiddenInGame)))continue;
                const FBox Bounds=Wall->Bounds.GetBox();
                if(Bounds.GetExtent().Z<(Top-Bottom)*.22 ||
                    !Bounds.Intersect(Ray))continue;
                FHitResult Hit;
                FCollisionQueryParams Query(SCENE_QUERY_STAT(ChristmasWallSurface),!bRepair);
                if(Wall->LineTraceComponent(Hit,Point-Reach,Point+Reach,Query))return true;
            }
            return false;
        };
        int32 Panels=0,OpenCells=0;
        for(const FMemoryRoomFootprint& Footprint:Definition->Footprints)
        {
            const FTransform Frame=Footprint.LocalTransform*Transform;
            for(const FVector& Axis:{FVector::ForwardVector,FVector::RightVector,-FVector::ForwardVector,-FVector::RightVector})
            {
                const bool bX=FMath::Abs(Axis.X)>.5;
                const FVector Tangent(-Axis.Y,Axis.X,0);
                const FVector Normal=Frame.TransformVectorNoScale(Axis);
                const double Half=bX?Footprint.HalfExtent.Y:Footprint.HalfExtent.X;
                const FVector Edge=Axis*(bX?Footprint.HalfExtent.X:Footprint.HalfExtent.Y);
                const int32 Cells=FMath::Max(1,FMath::CeilToInt(Half*2/42.));
                const double Step=Half*2/Cells;
                int32 Start=INDEX_NONE;
                for(int32 Cell=0;Cell<=Cells;++Cell)
                {
                    bool bGap=Cell<Cells;
                    if(bGap)
                    {
                        FVector Point=Frame.TransformPosition(Edge+Tangent*(-Half+(Cell+.5)*Step));
                        bGap=!Connections.ContainsByPredicate([&](const FTransform& Door)
                        {
                            const FVector Local=Door.InverseTransformPosition(Point);
                            return FVector::DotProduct(Door.GetUnitAxis(EAxis::X),Normal)>.8 &&
                                FMath::Abs(Local.X)<260. && FMath::Abs(Local.Y)<FMath::Clamp(Catalog->BoundaryCapWidth*.5f,170.f,300.f);
                        });
                        if(bGap)
                            for(const auto& Other:Definition->Footprints)
                            {
                                if(&Other==&Footprint)continue;
                                const FVector Local=(Other.LocalTransform*Transform).InverseTransformPosition(Point+Normal*60.).GetAbs();
                                if(Local.X<Other.HalfExtent.X && Local.Y<Other.HalfExtent.Y){bGap=false;break;}
                            }
                        if(bGap)
                        {
                            Point.Z=FMath::Lerp(Bottom,Top,.24);
                            const bool bLow=IsSealed(Point,Normal);
                            Point.Z=FMath::Lerp(Bottom,Top,.72);
                            bGap=!bLow || !IsSealed(Point,Normal);
                        }
                    }
                    if(bGap)
                    {
                        ++OpenCells;
                        if(Start==INDEX_NONE)Start=Cell;
                        continue;
                    }
                    if(Start==INDEX_NONE)continue;
                    FVector Centre=Frame.TransformPosition(Edge+Tangent*(-Half+(Start+Cell)*Step*.5))-Normal*(12.*Scale);
                    Centre.Z=(Bottom+Top)*.5;
                    auto* Material=ChristmasWood?ChristmasWood:NearestWallMaterial(*Room,Centre,Normal);
                    AddChapterWall(*Room,WallMesh,Centre,Normal,(Cell-Start)*Step*Scale+4.,Top-Bottom,Material,false,24.*Scale);
                    ++Panels;
                    UE_LOG(LogTemp,Display,TEXT("MEMORY_CHRISTMAS_EDGE_WALL room=%s samples=%d material=%s"),
                        *Room->GetName(),Cell-Start,*GetPathNameSafe(Material));
                    Start=INDEX_NONE;
                }
            }
        }
        UE_LOG(LogTemp,Display,TEXT("MEMORY_CHRISTMAS_PERIMETER room=%s filled_cells=%d panels=%d connected=%d"),
            *Room->GetName(),OpenCells,Panels,Connections.Num());
    }
    if(CapWalls+ReplacedCaps!=Caps.Num())
    {
        bFailed=true;
        FailureReason=TEXT("Generated boundary cap has no owning room");
    }
    UE_LOG(LogTemp,Display,TEXT("SYX_WALL_REPAIR stage=%d thickness=%.1f caps=%d wjy_rooms=%d wjy_patches=%d"),
        Stage,ChapterWallThickness,CapWalls,WJYRooms,WJYPatches);
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("MemoryCheckBoundaryDoors")))
    {
        int32 Closed=0,BlockedSamples=0,ExpectedSamples=0;
        for(int32 RoomIndex=0;RoomIndex<RoomByPlacement.Num();++RoomIndex)
        {
            AActor* Room=RoomByPlacement[RoomIndex];
            if(!IsValid(Room))continue;
            const auto* Definition=Catalog->Rooms.FindByPredicate([&](const FMemoryRoomDefinition& D)
                {return D.RoomClass==Room->GetClass();});
            if(!Definition)continue;
            TArray<UStaticMeshComponent*> Walls;
            Room->GetComponents(Walls);
            for(AActor* Cap:Caps)
            {
                const int32 Index=PlannedCaps.IndexOfByPredicate([&](const FTransform& T)
                    {return Cap->GetActorTransform().Equals(T,.1);});
                if(PlannedCapRoomIndices.IsValidIndex(Index) && PlannedCapRoomIndices[Index]==RoomIndex)
                {
                    TInlineComponentArray<UStaticMeshComponent*> CapParts(Cap);
                    Walls.Append(CapParts);
                }
            }
            for(int32 Port=RoomIndex==0?INDEX_NONE:0;Port<Definition->Exits.Num();++Port)
            {
                if(PlannedRooms.ContainsByPredicate([&](const FMemoryChapterPlacement& P)
                    {return P.ParentRoom==RoomIndex && P.ParentExit==Port;}))continue;
                const FTransform Door=(Port==INDEX_NONE?FTransform(FRotator(0,180,0)):Definition->Exits[Port])*Room->GetActorTransform();
                const FVector Normal=Door.GetUnitAxis(EAxis::X);
                const FVector Lateral=Door.GetUnitAxis(EAxis::Y);
                const double Floor=Room->GetActorTransform().TransformPosition(FVector(0,0,Definition->FloorHeight)).Z;
                int32 Hits=0;
                for(double Height:{72.,145.})
                    for(double Side:{-35.,0.,35.})
                    {
                        FVector Point=Door.GetLocation()+Lateral*Side;
                        Point.Z=Floor+Height;
                        FHitResult Hit;
                        ++ExpectedSamples;
                        for(UStaticMeshComponent* Wall:Walls)
                            if(Wall->ComponentHasTag(TEXT("MemoryWallRepair")) &&
                                Wall->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block &&
                                Wall->GetMaterial(0) && !Wall->GetMaterial(0)->GetPathName().StartsWith(TEXT("/Engine/")) &&
                                Wall->LineTraceComponent(Hit,Point-Normal*420.,Point+Normal*420.,FCollisionQueryParams::DefaultQueryParam))
                            {++Hits;++BlockedSamples;break;}
                    }
                if(Hits==6)++Closed;
                else UE_LOG(LogTemp,Warning,TEXT("MEMORY_BOUNDARY_DOOR_GAP stage=%d room=%s port=%d samples=%d/6 position=%s"),Stage,*Room->GetName(),Port,Hits,*Door.GetLocation().ToCompactString());
            }
        }
        UE_LOG(LogTemp,Display,TEXT("MEMORY_BOUNDARY_DOOR_AUDIT stage=%d sealed_ports=%d/%d blocked_samples=%d/%d"),
            Stage,Closed,ExpectedSamples/6,BlockedSamples,ExpectedSamples);
    }
#endif
    // Fill measured floor seams only at real connected doorways. A detector
    // can begin at the port while its authored floor starts farther inward.
    FCollisionQueryParams FloorQuery(SCENE_QUERY_STAT(MemoryDoorwaySeam),false,this);
    for(AActor* Roof:Ceilings)FloorQuery.AddIgnoredActor(Roof);
    for(TActorIterator<APawn> It(GetWorld());It;++It)FloorQuery.AddIgnoredActor(*It);
    UStaticMesh* ThresholdMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    for(AActor* Parent:Rooms)
    {
        const FMemoryRoomDefinition* Definition=Catalog->Rooms.FindByPredicate([&](const FMemoryRoomDefinition& D){return D.RoomClass==Parent->GetClass();});
        if(!Definition)continue;
        const FTransform ParentTransform=Parent->GetActorTransform();
        const double Floor=ParentTransform.TransformPosition(FVector(0,0,Definition->FloorHeight)).Z;
        for(const FTransform& Exit:Definition->Exits)
        {
            const FTransform Door=Exit*ParentTransform;
            AActor* Child=nullptr;
            for(AActor* Other:Rooms)if(Other!=Parent && FVector::DistSquared2D(Other->GetActorLocation(),Door.GetLocation())<4.){Child=Other;break;}
            if(!Child)continue;
            const FMemoryRoomDefinition* ChildDefinition=Catalog->Rooms.FindByPredicate([&](const FMemoryRoomDefinition& D){return D.RoomClass==Child->GetClass();});
            const FTransform ChildTransform=Child->GetActorTransform();
            if(!ChildDefinition || FMath::Abs(ChildTransform.TransformPosition(FVector(0,0,ChildDefinition->FloorHeight)).Z-Floor)>2.)continue;
            const double DoorScale=FMath::Min(ParentTransform.GetScale3D().X,ChildTransform.GetScale3D().X);
            const bool bScaledDoor=DoorScale<1.;
            FVector Direction=Door.GetRotation().GetForwardVector();Direction.Z=0;Direction.Normalize();
            const FVector Side(-Direction.Y,Direction.X,0);
            double MissingMin=DBL_MAX,MissingMax=-DBL_MAX;
            const int32 SearchDistance=bScaledDoor?440:240;
            auto HasFloor=[&](int32 Distance)
            {
                for(double Across:{-100.*DoorScale,0.,100.*DoorScale})
                {
                    const FVector P=Door.GetLocation()+Direction*Distance+Side*Across;
                    FHitResult Hit;
                    // The narrow trace at resized transitions ignores high props
                    // and catches surface drops too large for a walking step.
                    const double Up=bScaledDoor?42.:250.,Down=bScaledDoor?42.:100.;
                    if(!GetWorld()->LineTraceSingleByChannel(Hit,FVector(P.X,P.Y,Floor+Up),FVector(P.X,P.Y,Floor-Down),ECC_Visibility,FloorQuery) ||
                        Hit.ImpactNormal.Z<.7 || FMath::Abs(Hit.ImpactPoint.Z-Floor)>(bScaledDoor?34.:230.))return false;
                }
                return true;
            };
            for(int32 Distance=-240;Distance<=240;Distance+=10)
            {
                if(!HasFloor(Distance)){MissingMin=FMath::Min(MissingMin,double(Distance));MissingMax=FMath::Max(MissingMax,double(Distance));}
            }
            if(MissingMin==DBL_MAX)continue;
            if(bScaledDoor)
            {
                while(MissingMin>-SearchDistance && !HasFloor(int32(MissingMin)-10))MissingMin-=10;
                while(MissingMax<SearchDistance && !HasFloor(int32(MissingMax)+10))MissingMax+=10;
            }
            // Large missing floor areas are an authored-room error, not a
            // doorway seam. Never substitute a platform for an entire room.
            if(MissingMin<=-SearchDistance || MissingMax>=SearchDistance)
            {
                UE_LOG(LogTemp,Warning,TEXT("SYX_DOORWAY_LARGE_GAP parent=%s child=%s port=%s missing=%.1f..%.1f"),
                    *Parent->GetName(),*Child->GetName(),*Door.GetLocation().ToString(),MissingMin,MissingMax);
                continue;
            }
            const double Length=FMath::Max(40.,MissingMax-MissingMin+80.);
            const double Width=FMath::Clamp(double(Catalog->BoundaryCapWidth)-24.,300.,500.)*DoorScale;
            FVector Centre=Door.GetLocation()+Direction*((MissingMin+MissingMax)*.5);Centre.Z=Floor-5.5;
            UStaticMeshComponent* Threshold=NewObject<UStaticMeshComponent>(this);
            Threshold->SetupAttachment(GetRootComponent());AddInstanceComponent(Threshold);
            Threshold->SetMobility(EComponentMobility::Movable);Threshold->SetStaticMesh(ThresholdMesh);
            Threshold->SetUsingAbsoluteScale(true);Threshold->SetUsingAbsoluteRotation(true);
            Threshold->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);Threshold->SetCollisionResponseToAllChannels(ECR_Block);
            Threshold->SetCanEverAffectNavigation(true);Threshold->SetGenerateOverlapEvents(false);
            Threshold->ComponentTags.Add(TEXT("MemoryDoorwayThreshold"));Threshold->RegisterComponent();
            Threshold->SetWorldLocation(Centre);Threshold->SetWorldRotation(Direction.Rotation());
            Threshold->SetWorldScale3D(FVector(Length/100.,Width/100.,.1));
            UMaterialInterface* FloorMaterial=nullptr;double BestFloor=DBL_MAX;
            for(AActor* Source:{Parent,Child})
            {
                TArray<UStaticMeshComponent*> Meshes;Source->GetComponents(Meshes);
                for(UStaticMeshComponent* Mesh:Meshes)if(Mesh->GetStaticMesh())
                {
                    const FBox Box=Mesh->Bounds.GetBox();const FVector Ext=Box.GetExtent();
                    if(Ext.X<200 || Ext.Y<200 || Ext.Z>120 || FMath::Abs(Box.Max.Z-Floor)>30.)continue;
                    const double Score=FVector::DistSquared2D(Centre,Box.GetCenter());
                    for(UMaterialInterface* Material:Mesh->GetMaterials())if(Material && Material->GetBlendMode()==BLEND_Opaque && Score<BestFloor)
                    {FloorMaterial=Material;BestFloor=Score;break;}
                }
            }
            if(FloorMaterial)Threshold->SetMaterial(0,FloorMaterial);
            DoorwayThresholds.Add(Threshold);
            UE_LOG(LogTemp,Display,TEXT("SYX_DOORWAY_THRESHOLD parent=%s child=%s length=%.1f width=%.1f top=%.2f missing=%.1f..%.1f"),
                *Parent->GetName(),*Child->GetName(),Length,Width,Floor-.5,MissingMin,MissingMax);
        }
    }
    int32 WallMatched=0;
    for(AActor* Actor:Ceilings)if(auto* Roof=Cast<AMemoryChapterCeiling>(Actor))
    {
        const int32 Index=PlannedCeilings.IndexOfByPredicate([&](const FTransform& Planned)
            {return Roof->GetActorTransform().Equals(Planned,1.);});
        if(!PlannedCeilingRoomIndices.IsValidIndex(Index))continue;
        AActor* Room=RoomByPlacement[PlannedCeilingRoomIndices[Index]];
        if(!Room)continue;
        const FName RoomClass=Room->GetClass()->GetFName();
        if(RoomClass==TEXT("room_Sun02_C"))
        {
            // The generated ceiling sits at the structural wall height. Hide the older panels below it.
            TArray<UStaticMeshComponent*> Parts;
            Room->GetComponents(Parts);
            for(auto* Part:Parts)
                if(Part->GetFName()==TEXT("StaticMesh11") || Part->GetFName()==TEXT("StaticMesh12"))
                    Part->SetVisibility(false);
        }
        if(RoomClass==TEXT("room_Sun04_C") || (Stage!=1 && RoomClass==TEXT("room_Sun02_C")))
        {
            Roof->Ceiling->ComponentTags.AddUnique(TEXT("MemoryOpenSky"));
            Roof->Ceiling->SetVisibility(false);
            UE_LOG(LogTemp,Display,TEXT("SYX_PARK_OPEN_SKY %s"),*Room->GetName());
            continue;
        }
        if(UMaterialInterface* Material=FindCeilingWallMaterial(*Room,*Roof->Ceiling))
        {
            Roof->Ceiling->SetMaterial(0,Material);
            if(Stage==1 && RoomClass==TEXT("room_Sun02_C"))
                UE_LOG(LogTemp,Display,TEXT("MEMORY_CHILDHOOD_SUN_ROOF room=%s underside=%.1f material=%s"),
                    *Room->GetName(),Roof->Ceiling->Bounds.Origin.Z-Roof->Ceiling->Bounds.BoxExtent.Z,*Material->GetPathName());
            ++WallMatched;
        }
        else UE_LOG(LogTemp,Display,TEXT("SYX_CEILING_WALL_FALLBACK room=%s"),*Room->GetClass()->GetName());
    }
    UE_LOG(LogTemp,Display,TEXT("SYX_CEILING_WALL_MATERIAL stage=%d matched=%d roofs=%d"),Stage,WallMatched,Ceilings.Num());

    // Keep fill lights in the habitable part of tall rooms.
    if(!Rooms.IsEmpty())
    {
        const FMemoryRoomDefinition* Base=Catalog->Rooms.FindByPredicate([&](const FMemoryRoomDefinition& D)
            {return D.RoomClass==Rooms[0]->GetClass();});
        if(Base)
        {
            const double Floor=Rooms[0]->GetActorLocation().Z+Base->FloorHeight;
            for(AActor* Actor:Ceilings)if(auto* Roof=Cast<AMemoryChapterCeiling>(Actor))
            {
                FVector LightPosition=Roof->GetActorLocation();
                LightPosition.Z=FMath::Min(LightPosition.Z-100.,Floor+425.);
                Roof->RoomFill->SetWorldLocation(LightPosition);
            }
        }
    }
    const FMemoryStageRoomList& List=Catalog->Stages[Stage-1];
    bool Valid=!bFailed && Rooms.Num()==TargetRooms && Caps.Num()==PlannedCaps.Num() && Ceilings.Num()==PlannedCeilings.Num();
    FString Report=FString::Printf(TEXT("stage=%d directory=%s seed=%d expected=%d actual=%d types=%d "),Stage,*List.SourceDirectory,Seed,TargetRooms,Rooms.Num(),List.RoomClasses.Num());
    for(const TSoftClassPtr<AActor>& C:List.RoomClasses)
    {
        UClass* Class=C.Get();const int32 Count=Counts.FindRef(Class);Valid&=Count>=1;
        Report+=FString::Printf(TEXT("[%s=%d] "),*C.ToSoftObjectPath().ToString(),Count);
    }
    for(const FMemoryChapterPlacement& P:PlannedRooms)
        Valid&=Rooms.ContainsByPredicate([&](AActor* R){return R->GetClass()==P.RoomClass && R->GetActorTransform().Equals(P.Transform,.2f);});
    if(!Valid)
    {bFailed=true;FailureReason=TEXT("PCG output/coverage/boundary mismatch: ")+Report;Cleanup();UE_LOG(LogTemp,Error,TEXT("V13_ROOM_OUTPUT_FAILED %s"),*FailureReason);return;}
    AActor* First=nullptr;
    for(AActor* R:Rooms)if(R->GetClass()==PlannedRooms[0].RoomClass && R->GetActorLocation().Equals(PlannedRooms[0].Transform.GetLocation(),.2f)){First=R;break;}
    if(!First){bFailed=true;FailureReason=TEXT("PCG missing stage entry room");Cleanup();return;}
    // The first planned room remains preferred. Every fallback is an actual
    // room from the same chapter pool; no other stage or sandbox is consulted.
    TArray<AActor*> EntryRooms{First};
    for(AActor* R:Rooms)if(R!=First)EntryRooms.Add(R);
    ACharacter* Player=UGameplayStatics::GetPlayerCharacter(this,0);
    UCapsuleComponent* PlayerCapsule=Player ? Player->GetCapsuleComponent() : nullptr;
    if(!PlayerCapsule || !Player->GetCharacterMovement())
    { bFailed=true; FailureReason=TEXT("No player capsule available for chapter entry"); Cleanup(); return; }
    const auto PlayerShape=FCollisionShape::MakeCapsule(PlayerCapsule->GetScaledCapsuleRadius(),PlayerCapsule->GetScaledCapsuleHalfHeight());
    const FCollisionResponseParams PlayerResponse(PlayerCapsule->GetCollisionResponseToChannels());
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ChapterEntry),PlayerCapsule->bTraceComplexOnMove);

    for(TActorIterator<APawn> It(GetWorld());It;++It)Query.AddIgnoredActor(*It);
    FVector SafeEntry;AActor* EntryRoom=nullptr;int32 TestedFloorPoints=0;
    constexpr float Steps[]={0,.25f,-.25f,.5f,-.5f,.72f,-.72f};
    for(AActor* CandidateRoom:EntryRooms)
    {
        TArray<UBoxComponent*> Boxes;CandidateRoom->GetComponents(Boxes);
        UBoxComponent* Footprint=nullptr;
        for(UBoxComponent* B:Boxes)if(B->GetName().StartsWith(TEXT("overlapbox"))){Footprint=B;break;}
        if(!Footprint)continue;
        const FVector Ext=Footprint->GetUnscaledBoxExtent();
        const FVector WorldExt=Footprint->GetScaledBoxExtent();
        const float BaseZ=CandidateRoom->GetActorLocation().Z;
        TArray<TPair<float,float>> FloorBands;
        TArray<UStaticMeshComponent*> Meshes;CandidateRoom->GetComponents(Meshes);
        for(UStaticMeshComponent* M:Meshes)if(M->GetStaticMesh())
        {
            const FBox B=M->Bounds.GetBox();const FVector E=B.GetExtent();
            // Broad, relatively thin surfaces include snow and uneven ground.
            // Their actual trace height need not equal the model's AABB top.
            if(E.X>250 && E.Y>250 && E.X*E.Y>WorldExt.X*WorldExt.Y*.3 && E.Z<=80 && B.Max.Z<BaseZ+250 && B.Max.Z>BaseZ-350)
                FloorBands.Emplace(B.Min.Z,B.Max.Z);
        }
        const auto* Definition=Catalog->Rooms.FindByPredicate([&](const FMemoryRoomDefinition& Row)
            {return Row.RoomClass==CandidateRoom->GetClass();});
        const float DefaultFloor=BaseZ+(Definition?Definition->FloorHeight:50.)*CandidateRoom->GetActorScale3D().Z;
        FloorBands.Emplace(DefaultFloor,DefaultFloor);
        FloorBands.Sort([](const auto& A,const auto& B){return A.Value>B.Value;});
        TArray<FVector> Candidates;
        if(bUsingFallbackLayout)
        {
            const FVector Saved=FallbackEntry.GetLocation();
            const FVector Local=Footprint->GetComponentTransform().InverseTransformPosition(Saved);
            if(FMath::Abs(Local.X)<Ext.X-45 && FMath::Abs(Local.Y)<Ext.Y-45)Candidates.Add(Saved);
        }
        TArray<UArrowComponent*> Arrows;CandidateRoom->GetComponents(Arrows);
        for(UArrowComponent* Arrow:Arrows)
        {
            const USceneComponent* Parent=Arrow->GetAttachParent();
            if(!Parent || !Parent->GetName().Contains(TEXT("Spwan")))continue;
            const FVector Local=Footprint->GetComponentTransform().InverseTransformPosition(Arrow->GetComponentLocation());
            if(FMath::Abs(Local.X)<Ext.X-90 && FMath::Abs(Local.Y)<Ext.Y-90)Candidates.Add(Arrow->GetComponentLocation());
        }
        for(float X:Steps)for(float Y:Steps)
            Candidates.Add(Footprint->GetComponentTransform().TransformPosition(FVector(X*FMath::Max(0.,Ext.X-120),Y*FMath::Max(0.,Ext.Y-120),0)));
        for(const auto& Band:FloorBands)
        {
            for(const FVector& Candidate:Candidates)
            {
                ++TestedFloorPoints;FHitResult Hit;
                if(!GetWorld()->LineTraceSingleByChannel(Hit,FVector(Candidate.X,Candidate.Y,Band.Value+65),
                    FVector(Candidate.X,Candidate.Y,Band.Key-100),PlayerCapsule->GetCollisionObjectType(),Query,PlayerResponse) || !Player->GetCharacterMovement()->IsWalkable(Hit) ||
                    Hit.ImpactPoint.Z<Band.Key-14 || Hit.ImpactPoint.Z>Band.Value+14)continue;
                const FVector Center=Hit.ImpactPoint+FVector(0,0,PlayerCapsule->GetScaledCapsuleHalfHeight()+3.);
                if(GetWorld()->OverlapBlockingTestByChannel(Center,FQuat::Identity,PlayerCapsule->GetCollisionObjectType(),PlayerShape,Query,PlayerResponse))continue;
                SafeEntry=Center;EntryRoom=CandidateRoom;break;
            }
            if(EntryRoom)break;
        }
        if(EntryRoom)break;
    }
    if(!EntryRoom)
    {
        bFailed=true;FailureReason=FString::Printf(TEXT("No capsule-clear stage floor point; preferred=%s tested=%d rooms=%d"),*GetNameSafe(First),TestedFloorPoints,Rooms.Num());
        Cleanup();return;
    }
    FVector Facing=FVector::ZeroVector;
    if(const FMemoryRoomDefinition* Definition=Catalog->Rooms.FindByPredicate([&](const FMemoryRoomDefinition& D){return D.RoomClass==EntryRoom->GetClass();}))
    {
        for(const FTransform& Exit:Definition->Exits)
        {
            const FTransform Door=Exit*EntryRoom->GetActorTransform();
            const bool Connected=Rooms.ContainsByPredicate([&](AActor* Other)
                {return Other!=EntryRoom && FVector::DistSquared2D(Other->GetActorLocation(),Door.GetLocation())<4.;});
            if(Connected){Facing=Door.GetLocation()-SafeEntry;break;}
        }
        if(Facing.SizeSquared2D()<FMath::Square(100.f) && !Definition->Footprints.IsEmpty())
            Facing=(Definition->Footprints[0].LocalTransform*EntryRoom->GetActorTransform()).GetLocation()-SafeEntry;
    }
    const FRotator EntryYaw=Facing.SizeSquared2D()>FMath::Square(50.f)?FRotator(0,Facing.Rotation().Yaw,0):EntryRoom->GetActorRotation();
    const bool bUseSavedFacing=bUsingFallbackLayout && FVector::DistSquared2D(FallbackEntry.GetLocation(),SafeEntry)<1.;
    EntryTransform=FTransform(bUseSavedFacing?FallbackEntry.Rotator():EntryYaw,SafeEntry);
    PlayerEntryRoom=EntryRoom;
    Report+=FString::Printf(TEXT("entry_room=%s entry=%s floor_tests=%d "),*GetNameSafe(EntryRoom),*SafeEntry.ToString(),TestedFloorPoints);
    CoverageReport=Report+TEXT("coverage=100 ceilings=")+FString::FromInt(Ceilings.Num())+TEXT(" sealed_exits=")+FString::FromInt(Caps.Num());
    MemorySpiritMovement::ConfigureChapter(*this);
    PlayerWalk=MakeShared<FMemoryPlayerReachability>();
    if(!PlayerWalk->Begin(*this,*EntryRoom,FailureReason))
    { bFailed=true; UE_LOG(LogTemp,Warning,TEXT("MEMORY_PLAYER_WALK_FAILED %s"),*FailureReason); return; }
    SetActorTickEnabled(true);
}
void AMemoryChapterPCG::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(bReady || bFailed)return;
    if(bWaitingForGraph)
    {
        const double Elapsed=FPlatformTime::Seconds()-GraphStartedAt;
        if(Elapsed>=120. || (!PCGComponent->IsGenerating() && Elapsed>=3.))
        {
            bWaitingForGraph=false;
            bFailed=true;
            FailureReason=FString::Printf(TEXT("Room PCG did not finish spawning chapter actors (%.1fs, task active=%d)"),Elapsed,PCGComponent->IsGenerating());
            UE_LOG(LogTemp,Warning,TEXT("MEMORY_ROOM_GRAPH_INCOMPLETE %s"),*FailureReason);
            SetActorTickEnabled(false);
        }
        return;
    }
    if(!PlayerWalk)return;
    FString Report;
    const auto Status=PlayerWalk->Advance(.008,Report);
    if(Status==FMemoryPlayerReachability::EStatus::Working)return;
    SetActorTickEnabled(false);
    if(Status==FMemoryPlayerReachability::EStatus::Failed)
    {
        bFailed=true;
        FailureReason=Report;
        UE_LOG(LogTemp,Warning,TEXT("MEMORY_PLAYER_WALK_FAILED stage=%d seed=%d %s"),Stage,Seed,*Report);
        return;
    }
    CoverageReport+=TEXT(" ")+Report;
    bReady=true;
    UE_LOG(LogTemp,Display,TEXT("V13_CHAPTER_PCG_READY %s"),*CoverageReport);
}
const TArray<FVector>& AMemoryChapterPCG::GetPlayerWalkFloors(const AActor* Room) const
{
    static const TArray<FVector> Empty;
    return bReady && PlayerWalk ? PlayerWalk->Floors(Room) : Empty;
}
bool AMemoryChapterPCG::IsPlayerFloorReachable(const AActor* Room,const FVector& Floor) const
{
    return bReady && PlayerWalk && PlayerWalk->Reaches(Room,Floor);
}
const TArray<FVector>* AMemoryChapterPCG::GetFallbackItemFloors(const AActor* Room) const
{
    if(!bUsingFallbackLayout || !IsValid(Room))return nullptr;
    const int32 Index=PlannedRooms.IndexOfByPredicate([&](const FMemoryChapterPlacement& P)
        { return P.RoomClass==Room->GetClass() && P.Transform.GetLocation().Equals(Room->GetActorLocation(),1.); });
    return FallbackItemFloors.IsValidIndex(Index) ? &FallbackItemFloors[Index] : nullptr;
}
void AMemoryChapterPCG::Cleanup()
{
    if(bCleaning)return;bCleaning=true;bReady=false;
    SetActorTickEnabled(false);
    bWaitingForGraph=false;
    PlayerEntryRoom.Reset();
    PlayerWalk.Reset();
    PCGComponent->CancelGeneration();PCGComponent->CleanupLocalImmediate(true);
    for(UStaticMeshComponent* Threshold:DoorwayThresholds)if(IsValid(Threshold))Threshold->DestroyComponent();
    DoorwayThresholds.Reset();
    for(auto* Array:{&Rooms,&Caps,&Ceilings}){for(AActor* A:*Array)if(IsValid(A))A->Destroy();Array->Reset();}
    TArray<AActor*> Remaining;GetAttachedActors(Remaining,true,false);for(AActor* A:Remaining)if(IsValid(A))A->Destroy();
    bCleaning=false;
}
void AMemoryChapterPCG::EndPlay(const EEndPlayReason::Type Reason){Cleanup();Super::EndPlay(Reason);}

AMemoryChapterPCG* UMemoryChapterPCGSetup::StartChapterPCG(AActor* Owner,UMemoryRoomCatalog* Catalog,int32 Stage,int32 Count,int32 Seed,bool bUseFallback)
{
    if(!IsValid(Owner) || !Catalog)return nullptr;
#if WITH_EDITOR
    // Re-scan at the chapter boundary so newly added/moved room Blueprints and
    // edited geometry participate immediately. Cooked games use the saved bake.
    if(GIsEditor && !IsRunningCommandlet())
    {
        const FString Refresh=UMemoryRoomPlanner::RefreshStageCatalog(Catalog);
        if(!Refresh.StartsWith(TEXT("PASS"))){UE_LOG(LogTemp,Error,TEXT("SYX_STAGE_REFRESH_FAILED %s"),*Refresh);return nullptr;}
    }
#endif
    UPCGGraph* Graph=LoadObject<UPCGGraph>(nullptr,TEXT("/Game/SYXcomponent/Narrative/PCG/PCG_ChapterRooms.PCG_ChapterRooms"));
    if(!Graph)Graph=LoadObject<UPCGGraph>(nullptr,TEXT("/Game/WJYcomponent/Narrative/PCG/PCG_ChapterRooms.PCG_ChapterRooms"));
    if(!Graph)return nullptr;
    FActorSpawnParameters P;P.Owner=Owner;P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AMemoryChapterPCG* Chapter=Owner->GetWorld()->SpawnActor<AMemoryChapterPCG>(AMemoryChapterPCG::StaticClass(),Owner->GetActorTransform(),P);
    if(Chapter)
    {
        Chapter->bUsingFallbackLayout=bUseFallback;
        Chapter->Initialize(Owner,Catalog,Stage,Count,Seed,Graph);
    }
    return Chapter;
}
FString UMemoryChapterPCGSetup::ConfigureRoomGraph(UPCGGraph* Graph,TSubclassOf<AActor> EndWallClass)
{
#if WITH_EDITOR
    if(!Graph || !EndWallClass)return TEXT("FAIL: graph or boundary class missing");
    const TArray<UPCGNode*> Old=Graph->GetNodes();for(UPCGNode* N:Old)Graph->RemoveNode(N);
    UMemoryChapterLayoutSettings* LayoutSettings=nullptr;UPCGNode* Layout=Graph->AddNodeOfType(LayoutSettings);Layout->SetNodePosition(0,0);
    auto Spawn=[&](FName Pin,TSubclassOf<AActor> Class,FName Tag,int32 Y,bool ByAttribute)
    {
        UPCGSpawnActorSettings* S=nullptr;UPCGNode* N=Graph->AddNodeOfType(S);
        S->Option=EPCGSpawnActorOption::NoMerging;S->bSpawnByAttribute=ByAttribute;S->SpawnAttribute=TEXT("RoomClass");
        if(Class)S->SetTemplateActorClass(Class);
        S->AttachOptions=EPCGAttachOptions::Attached;S->TagsToAddOnActors={Tag};S->bDeleteActorsBeforeGeneration=true;
        N->SetNodePosition(430,Y);N->NodeTitle=FName(*(TEXT("Spawn ")+Pin.ToString()));
        Graph->AddEdge(Layout,Pin,N,PCGPinConstants::DefaultInputLabel);
        Graph->AddEdge(N,PCGPinConstants::DefaultOutputLabel,Graph->GetOutputNode(),PCGPinConstants::DefaultOutputLabel);
    };
    Spawn(TEXT("Rooms"),nullptr,TEXT("MemoryChapterRoom"),-250,true);
    Spawn(TEXT("Caps"),EndWallClass,TEXT("MemoryChapterCap"),0,false);
    Spawn(TEXT("Ceilings"),AMemoryChapterCeiling::StaticClass(),TEXT("MemoryChapterCeiling"),250,false);
    Graph->GetOutputNode()->SetNodePosition(850,0);Graph->MarkPackageDirty();
    return TEXT("PASS: full-coverage layout -> native PCG Spawn Actor rooms/caps/ceilings");
#else
    return TEXT("FAIL: editor required");
#endif
}

bool AMemoryChapterPCG::FindSpiritDetour(const AMemorySpirit& Spirit,const FVector& From,const FVector& To,TArray<FVector>& Out) const
{
    return bReady && PlayerWalk && PlayerWalk->FindSpiritDetour(Spirit,From,To,Out);
}
