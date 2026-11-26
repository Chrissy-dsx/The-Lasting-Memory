#include "MemoryStorage.h"
#include "MemoryEraAlbum.h"

#include "Components/BoxComponent.h"
#include "Components/WidgetComponent.h"
#include "MemoryLocalization.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/Level.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UObjectGlobals.h"

namespace
{
const FVector StorageOrigin(0, 0, 80000);
const FVector SpawnPoint(-85, -205, 105);
const FVector MenuEye(-302.49, -267.25, 236.88);
const FVector MenuAim(105, 5, 136);
const FVector ChestPoint(130, 85, 0);
const FVector TablePoint(130, -140, 0);
const FVector AlbumPoint(125, -142, 92);
const FVector RecordPoint(129, -192, 90);
const FVector RecorderPoint(120, -99, 101);

// Slate-backed world labels can display Chinese as well as Latin. TextRender's
// default baked distance-field atlas contains Latin glyphs only.
FSlateFontInfo StorageLabelFont(float Size)
{
#if PLATFORM_WINDOWS
    const FString WindowsFonts=FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR"))/TEXT("Fonts");
    const FString FontPath=WindowsFonts/TEXT("simhei.ttf");
    if(FPaths::FileExists(FontPath))return FSlateFontInfo(FontPath,Size);
    const FString Fallback=WindowsFonts/TEXT("msyh.ttc");
    if(FPaths::FileExists(Fallback))return FSlateFontInfo(Fallback,Size);
#endif
    return FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),Size);
}
void SetAlbumTitle(UWidgetComponent* Component,const FText& Text)
{
    if(!Component)return;
    FSlateFontInfo Font=StorageLabelFont(86.f);
    Font.OutlineSettings.OutlineSize=4;
    Font.OutlineSettings.OutlineColor=FLinearColor(FColor(58,37,22));
    Component->SetSlateWidget(SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(STextBlock).Text(Text).Justification(ETextJustify::Center)
            .Font(Font).ColorAndOpacity(FLinearColor(FColor(255,236,182)))
            .ShadowOffset(FVector2D(2.f,3.f)).ShadowColorAndOpacity(FLinearColor(.08f,.045f,.02f,.85f))]);
    Component->RequestRedraw();
}
void ConfigureStorageLabel(UWidgetComponent* Component,FVector2D DrawSize,float WorldScale)
{
    Component->SetMobility(EComponentMobility::Movable);
    Component->SetWidgetSpace(EWidgetSpace::World);Component->SetBlendMode(EWidgetBlendMode::Transparent);
    Component->SetDrawSize(DrawSize);Component->SetPivot(FVector2D(.5f,.5f));
    Component->SetBackgroundColor(FLinearColor::Transparent);Component->SetTwoSided(true);
    Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);Component->SetCanEverAffectNavigation(false);
    Component->SetRelativeScale3D(FVector(WorldScale));Component->SetManuallyRedraw(true);
    Component->SetTickWhenOffscreen(true);Component->PrimaryComponentTick.bTickEvenWhenPaused=true;
}

#define WJY_OLD TEXT("/Game/WJYcomponent/roomWJY1components/")
#define WJY_LIFE TEXT("/Game/WJYcomponent/GrandmaLifeRooms/")
#define WJY_WEST TEXT("/Game/WJYcomponent/OldWestV614097b70135V2/data/Content/OldWest/VOL5/Meshes/")
#define FJH_PROPS TEXT("/Game/FJHcomponent/Props/")

template <typename T> T* LoadStorageAsset(const TCHAR* Path)
{
    return LoadObject<T>(nullptr, Path);
}

UMaterialInterface* MakeFrostedWindowMaterial(AActor* Owner, UMaterialInterface* Fallback)
{
    // Suggest a pale sky and distant foliage through frosted glass. The small
    // procedural texture keeps the local window plate independent of the map's sky.
    constexpr int32 Width = 96, Height = 96;
    TArray64<uint8> Pixels;
    Pixels.SetNumUninitialized(Width * Height * 4);
    for (int32 Y = 0; Y < Height; ++Y)
    {
        const float V = static_cast<float>(Y) / (Height - 1);
        for (int32 X = 0; X < Width; ++X)
        {
            const float U = static_cast<float>(X) / (Width - 1);
            const float Ridge = .57f + .09f * FMath::Sin(U * 8.6f) + .034f * FMath::Sin(U * 23.0f);
            const float Haze = FMath::Clamp((V - Ridge) / .23f, 0.f, 1.f);
            const float SoftHaze = Haze * Haze * (3.f - 2.f * Haze);
            const FLinearColor Sky = FMath::Lerp(FLinearColor(.44f, .57f, .64f), FLinearColor(.82f, .79f, .65f), V);
            const FLinearColor Foliage(.31f, .40f, .31f);
            const FColor Color = FMath::Lerp(Sky, Foliage, SoftHaze * .64f).ToFColor(true);
            const int32 Offset = (Y * Width + X) * 4;
            Pixels[Offset] = Color.B;
            Pixels[Offset + 1] = Color.G;
            Pixels[Offset + 2] = Color.R;
            Pixels[Offset + 3] = 255;
        }
    }

    auto* Base = LoadStorageAsset<UMaterialInterface>(TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
    if (!Base) return Fallback;
    auto* Texture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8, NAME_None,
        TConstArrayView64<uint8>(Pixels.GetData(), Pixels.Num()));
    if (!Texture) return Fallback;
    Texture->SRGB = true;
    Texture->NeverStream = true;
    Texture->UpdateResource();
    auto* Material = UMaterialInstanceDynamic::Create(Base, Owner);
    if (!Material) return Fallback;
    Material->SetTextureParameterValue(TEXT("Texture"), Texture);
    Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.2f, 1.2f, 1.2f));
    return Material;
}

struct FPlacedMesh
{
    UStaticMeshComponent* Component = nullptr;
    FBox Bounds = FBox(ForceInit);

    double Top(double Fallback) const { return Component ? Bounds.Max.Z : Fallback; }
};

class FStorageBuilder
{
public:
    FStorageBuilder(AActor* InActor, USceneComponent* InRoot, UStaticMesh* InCube)
        : Actor(InActor), Root(InRoot), Cube(InCube) {}

    template <typename T> T* Create(const TCHAR* Name, USceneComponent* Parent = nullptr)
    {
        const FName UniqueName = MakeUniqueObjectName(Actor, T::StaticClass(), FName(Name));
        T* Component = NewObject<T>(Actor, UniqueName, RF_Transient);
        Actor->AddInstanceComponent(Component);
        Component->SetupAttachment(Parent ? Parent : Root);
        return Component;
    }

    UBoxComponent* Barrier(const TCHAR* Name, const FVector& Center, const FVector& Dimensions,
        const FRotator& Rotation = FRotator::ZeroRotator)
    {
        auto* Box = Create<UBoxComponent>(Name);
        Box->SetMobility(EComponentMobility::Static);
        Box->SetRelativeLocationAndRotation(Center, Rotation);
        Box->SetBoxExtent(Dimensions * .5);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Box->SetGenerateOverlapEvents(false);
        Box->SetCanEverAffectNavigation(false);
        Box->RegisterComponent();
        return Box;
    }

    UStaticMeshComponent* Visual(const TCHAR* Name, UStaticMesh* Mesh, const FVector& Center,
        const FVector& Scale, const FRotator& Rotation, UMaterialInterface* Material = nullptr)
    {
        if (!Mesh) return nullptr;
        auto* Component = Create<UStaticMeshComponent>(Name);
        Component->SetMobility(EComponentMobility::Static);
        Component->SetStaticMesh(Mesh);
        if (Material) Component->SetMaterial(0, Material);
        if (Component->GetMaterials().ContainsByPredicate([](const UMaterialInterface* Slot)
            { return Slot && IsTranslucentBlendMode(Slot->GetBlendMode()); }))
            Component->SetForceDisableNanite(true);
        Component->SetRelativeLocationAndRotation(Center, Rotation);
        Component->SetRelativeScale3D(Scale);
        Component->SetCollisionProfileName(TEXT("NoCollision"));
        Component->SetGenerateOverlapEvents(false);
        Component->SetCanEverAffectNavigation(false);
        Component->RegisterComponent();
        return Component;
    }

    UStaticMeshComponent* Block(const TCHAR* Name, const FVector& Center, const FVector& Dimensions,
        UMaterialInterface* Material, bool bBlocks = false, const FRotator& Rotation = FRotator::ZeroRotator)
    {
        if (bBlocks) Barrier(Name, Center, Dimensions, Rotation);
        return Visual(Name, Cube, Center, Dimensions * .01, Rotation, Material);
    }

    FPlacedMesh Prop(const TCHAR* Name, UStaticMesh* Mesh, const FVector& Foot,
        double LongestXY, const FRotator& Rotation = FRotator::ZeroRotator, bool bBlocks = false)
    {
        if (!Mesh) return {};
        const FBoxSphereBounds Native = Mesh->GetBounds();
        const double NativeXY = FMath::Max(Native.BoxExtent.X, Native.BoxExtent.Y) * 2;
        const double Scale = LongestXY > 0 && NativeXY > UE_SMALL_NUMBER ? LongestXY / NativeXY : 1;
        const FBox Rotated = Native.GetBox().TransformBy(FTransform(Rotation, FVector::ZeroVector, FVector(Scale)));
        const FVector Center = Rotated.GetCenter();
        const FVector Offset = Foot - FVector(Center.X, Center.Y, Rotated.Min.Z);
        FPlacedMesh Result;
        Result.Component = Visual(Name, Mesh, Offset, FVector(Scale), Rotation);
        Result.Bounds = Rotated.ShiftBy(Offset);
        if (bBlocks)
        {
            // Boxes provide reliable walking collision even for imported Nanite props.
            // Preserve the native footprint's rotation so an angled crate does not
            // have an unexpectedly large, axis-aligned invisible corner.
            const FVector Size = Native.BoxExtent * (Scale * 2.);
            const FVector NativeCenter = Offset + Rotation.RotateVector(Native.Origin * Scale);
            Barrier(Name, NativeCenter, FVector(FMath::Max(10., Size.X - 3.),
                FMath::Max(10., Size.Y - 3.), FMath::Max(10., Size.Z)), Rotation);
        }
        return Result;
    }

    void Point(const TCHAR* Name, const FVector& Center, const FLinearColor& Color,
        float Lumens, float Radius, bool bShadows)
    {
        auto* Light = Create<UPointLightComponent>(Name);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetRelativeLocation(Center);
        Light->SetIntensityUnits(ELightUnits::Lumens);
        Light->SetIntensity(Lumens);
        Light->SetLightColor(Color, false);
        Light->SetAttenuationRadius(Radius);
        Light->SetSourceRadius(42);
        Light->SetSoftSourceRadius(54);
        Light->SetCastShadows(bShadows);
        Light->RegisterComponent();
    }

    void WindowLight(const FVector& Center, const FVector& Aim)
    {
        auto* Light = Create<URectLightComponent>(TEXT("StorageWindowDaylight"));
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetRelativeLocationAndRotation(Center, (Aim - Center).Rotation());
        Light->SetIntensityUnits(ELightUnits::Lumens);
        Light->SetIntensity(2900);
        Light->SetUseTemperature(true);
        Light->SetTemperature(5550.f);
        Light->SetAttenuationRadius(880);
        Light->SetSourceWidth(152);
        Light->SetSourceHeight(105);
        Light->SetSpecularScale(.22f);
        Light->SetBarnDoorAngle(70);
        Light->SetBarnDoorLength(16);
        Light->SetCastShadows(true);
        Light->RegisterComponent();
    }

    void Exposure()
    {
        auto* Bounds = Create<UBoxComponent>(TEXT("StorageExposureBounds"));
        Bounds->SetRelativeLocation(FVector(0, 0, 150));
        Bounds->SetBoxExtent(FVector(461, 344, 168));
        Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Bounds->SetGenerateOverlapEvents(false);
        Bounds->SetCanEverAffectNavigation(false);
        Bounds->RegisterComponent();
        auto* Post = Create<UPostProcessComponent>(TEXT("StorageExposure"), Bounds);
        Post->bEnabled = true;
        Post->bUnbound = false;
        Post->Priority = 25;
        Post->BlendRadius = 90;
        Post->BlendWeight = 1;
        Post->Settings.bOverride_AutoExposureMinBrightness = true;
        Post->Settings.bOverride_AutoExposureMaxBrightness = true;
        Post->Settings.AutoExposureMinBrightness = 2.8f;
        Post->Settings.AutoExposureMaxBrightness = 3.6f;
        Post->Settings.bOverride_AutoExposureBias = true;
        Post->Settings.AutoExposureBias = .18f;
        Post->Settings.bOverride_LocalExposureHighlightContrastScale = true;
        Post->Settings.LocalExposureHighlightContrastScale = .72f;
        Post->Settings.bOverride_LocalExposureShadowContrastScale = true;
        Post->Settings.LocalExposureShadowContrastScale = .70f;
        Post->Settings.bOverride_VignetteIntensity = true;
        Post->Settings.VignetteIntensity = .08f;
        Post->RegisterComponent();
    }

private:
    AActor* Actor;
    USceneComponent* Root;
    UStaticMesh* Cube;
};


// Authored Grandpas_Attic scene, sampled by inspect_attic.py after UE asset
// migration. Geometry is rebuilt as transient components in the game's existing
// storage scene; this never loads another UWorld or switches the active level.
// Original material slots and each prop's authored transform are retained.
// Use the authored dimensions and all original static mesh placements.
bool BuildAuthoredAttic(FStorageBuilder& Room,TArray<TWeakObjectPtr<UStaticMeshComponent>>& FrontWalls)
{
    if(!LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Unique_Props/Attic.Attic")))return false;
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Unique_Props/Attic_Wall.Attic_Wall"));
        auto* Part=Room.Visual(TEXT("SYXAttic_0"),Mesh,FVector(0.00000000,322.70147705,-5.96407676),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wood_Generic.Wood_Generic")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Window_Glass.Window_Glass")))Part->SetMaterial(1,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Plywood.Plywood")))Part->SetMaterial(2,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Metal_Generic.Metal_Generic")))Part->SetMaterial(3,Material);
            Part->SetCollisionProfileName(TEXT("BlockAll"));
            Part->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Unique_Props/Attic_Wall.Attic_Wall"));
        auto* Part=Room.Visual(TEXT("SYXAttic_1"),Mesh,FVector(0.00000000,-329.54986572,-5.96407676),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-179.99975586,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wood_Generic.Wood_Generic")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Window_Glass.Window_Glass")))Part->SetMaterial(1,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Plywood.Plywood")))Part->SetMaterial(2,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Metal_Generic.Metal_Generic")))Part->SetMaterial(3,Material);
            Part->SetCollisionProfileName(TEXT("BlockAll"));
            Part->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            FrontWalls.Add(Part);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Chesterfield_Seat.Chesterfield_Seat"));
        auto* Part=Room.Visual(TEXT("SYXAttic_2"),Mesh,FVector(316.10363770,11.65609741,-1.46511436),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,167.22923279,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Chesterfield_Seat.Chesterfield_Seat")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(315.87539206,11.70781545,73.07987618),FVector(106.32537069,111.17503029,149.21115112));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Antique_Side_Table.Antique_Side_Table"));
        auto* Part=Room.Visual(TEXT("SYXAttic_3"),Mesh,FVector(297.59033203,-94.43568420,-1.46519065),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,63.35976410,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Antique_Side_Table.Antique_Side_Table")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(297.59034226,-94.43568934,34.43151498),FVector(141.86107286,141.86107965,71.79344940));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Files_Cabinet.Files_Cabinet"));
        auto* Part=Room.Visual(TEXT("SYXAttic_4"),Mesh,FVector(318.91317749,-215.68025970,-1.46529746),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,85.63555145,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Files_Cabinet.Files_Cabinet")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(333.00722396,-215.88764693,79.66856790),FVector(62.86347439,47.36726188,162.26774597));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Antique_Desk_Chair.Antique_Desk_Chair"));
        auto* Part=Room.Visual(TEXT("SYXAttic_5"),Mesh,FVector(-188.57586670,154.13894653,-3.17345023),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,155.29139709,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Antique_Desk_Chair.Antique_Desk_Chair")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-188.57586510,154.13895000,55.56381249),FVector(119.49089921,119.49089921,114.27371979));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Dogbed.Dogbed"));
        auto* Part=Room.Visual(TEXT("SYXAttic_6"),Mesh,FVector(-88.37379456,258.82049561,2.55837274),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-176.02241516,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Dogbed.Dogbed")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Rocking_Horse.Rocking_Horse"));
        auto* Part=Room.Visual(TEXT("SYXAttic_7"),Mesh,FVector(239.96887207,-155.59213257,-1.46442771),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-12.07673454,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Rocking_Horse.Rocking_Horse")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(241.04139256,-155.82133053,48.59048104),FVector(118.87055208,56.30394156,100.10983276));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Antique_Desk_Lamp.Antique_Desk_Lamp"));
        auto* Part=Room.Visual(TEXT("SYXAttic_8"),Mesh,FVector(-298.65243530,238.72650146,131.24411416),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-53.74060059,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Antique_Desk_Lamp.Antique_Desk_Lamp")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Folded_Chair.Folded_Chair"));
        auto* Part=Room.Visual(TEXT("SYXAttic_9"),Mesh,FVector(155.15238953,278.34216309,-1.46461082),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(1.39802349,-32.71447754,8.61815739));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Folded_Chair.Folded_Chair")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(158.09560817,285.16387705,48.13446027),FVector(54.77322798,47.22395413,101.87555018));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Radiator.Radiator"));
        auto* Part=Room.Visual(TEXT("SYXAttic_10"),Mesh,FVector(220.74655151,286.95361328,0.59453607),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Radiator.Radiator")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(220.50114059,286.95360088,39.53101754),FVector(114.70969391,10.80848885,80.36624146));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Cardboard_Litter.Cardboard_Litter"));
        auto* Part=Room.Visual(TEXT("SYXAttic_11"),Mesh,FVector(295.08822632,240.80450439,-1.46487021),
            FVector(0.75000000,0.75000000,0.75000000),FRotator(0.00000000,-99.97438049,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Cardboard_Litter.Cardboard_Litter")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Radiator.Radiator"));
        auto* Part=Room.Visual(TEXT("SYXAttic_12"),Mesh,FVector(-198.16122437,283.48181152,-1.46496177),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Radiator.Radiator")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-198.40663528,283.48179913,37.47151971),FVector(114.70969391,10.80848885,80.36624146));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Mic_Stand_Folded.Mic_Stand_Folded"));
        auto* Part=Room.Visual(TEXT("SYXAttic_13"),Mesh,FVector(148.88200378,270.06317139,-1.46512961),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-16.76522446,108.36005402,1.81575549));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Mic_Stand.Mic_Stand")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(141.23168357,286.75539707,59.12220474),FVector(26.73550883,43.65637994,125.30206159));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Mic_Stand_Folded.Mic_Stand_Folded"));
        auto* Part=Room.Visual(TEXT("SYXAttic_14"),Mesh,FVector(220.23152161,-363.64355850,-1.33821177),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(3.34071183,83.95116425,-20.58471489));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Mic_Stand.Mic_Stand")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(242.00519586,-369.42377010,57.82663543),FVector(52.27583749,19.39050857,124.11346517));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Acoustic_Guitar.Acoustic_Guitar"));
        auto* Part=Room.Visual(TEXT("SYXAttic_15"),Mesh,FVector(291.48394775,120.25534058,35.70083642),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-76.47810364,-88.83619690,-9.12693119));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Acoustic_Guitar.Acoustic_Guitar")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(290.20200975,121.86849407,71.78155387),FVector(54.47646399,52.82885722,150.84838366));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_Open_1.Moving_Box_Open_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_16"),Mesh,FVector(389.32608032,-269.46810913,-1.46529746),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,101.91871643,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes_Open.Moving_Boxes_Open")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_1.Moving_Box_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_17"),Mesh,FVector(359.83679199,96.36193848,-1.46488547),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-93.10633087,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_2.Moving_Box_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_18"),Mesh,FVector(359.28552246,95.84295654,42.81117654),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-98.54108429,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_Open_3.Moving_Box_Open_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_19"),Mesh,FVector(297.68539429,253.46166992,118.19371438),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-79.07004547,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes_Open.Moving_Boxes_Open")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_Open_1.Moving_Box_Open_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_20"),Mesh,FVector(294.63848877,254.60137939,146.83453774),
            FVector(0.90856445,0.94108605,1.00000000),FRotator(0.00000000,-79.07009125,13.85659122));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes_Open.Moving_Boxes_Open")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_5.Moving_Box_5"));
        auto* Part=Room.Visual(TEXT("SYXAttic_21"),Mesh,FVector(83.84721375,271.72125244,-4.76255870),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-95.25375366,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(83.92422178,271.75201378,31.84345937),FVector(109.50144956,51.91178273,73.21203613));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_4.Moving_Box_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_22"),Mesh,FVector(396.23257446,256.28717041,-1.46454978),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,88.95261383,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_Open_2.Moving_Box_Open_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_23"),Mesh,FVector(395.61715698,256.12829590,43.89210153),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-82.12640381,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes_Open.Moving_Boxes_Open")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_1.White_Box_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_24"),Mesh,FVector(-307.42559814,89.52880859,98.18304086),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,79.30789948,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_3.White_Box_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_25"),Mesh,FVector(-272.73648071,30.75088501,87.08691812),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-95.42665863,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_2.White_Box_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_26"),Mesh,FVector(-273.20465088,35.05847168,119.15267587),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,80.50637817,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Antique_Desk_Lamp.Antique_Desk_Lamp"));
        auto* Part=Room.Visual(TEXT("SYXAttic_27"),Mesh,FVector(330.71929932,-82.50608826,70.32823586),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,144.27085876,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Antique_Desk_Lamp.Antique_Desk_Lamp")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Files_Cabinet_Small.Files_Cabinet_Small"));
        auto* Part=Room.Visual(TEXT("SYXAttic_28"),Mesh,FVector(-262.75976562,29.70639038,-1.46500754),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-95.17828369,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Files_Cabinet.Files_Cabinet")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-276.83367136,30.03701989,43.00023293),FVector(63.36147843,48.14784788,88.93048096));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Rug.Rug"));
        auto* Part=Room.Visual(TEXT("SYXAttic_29"),Mesh,FVector(142.65594482,12.05548096,-1.46514487),
            FVector(1.20000005,1.20000005,1.00000000),FRotator(0.00000000,-98.16594696,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Rug_1.Rug_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Rug.Rug"));
        auto* Part=Room.Visual(TEXT("SYXAttic_30"),Mesh,FVector(-156.62760925,-120.86393738,-1.46508384),
            FVector(1.01917422,0.99855393,1.00000000),FRotator(0.00000000,-93.71436310,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Rug_2.Rug_2")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_3.White_Box_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_31"),Mesh,FVector(-298.31344604,234.88153076,98.09732461),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-99.78643036,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_1.White_Box_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_32"),Mesh,FVector(279.92648315,-55.85278320,-1.46511436),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-104.34889221,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_4.Moving_Box_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_33"),Mesh,FVector(-298.36315918,-387.83537292,77.65151620),
            FVector(0.63555789,0.63555789,0.63555789),FRotator(0.00000000,93.37746429,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Old_Computer.Old_Computer"));
        auto* Part=Room.Visual(TEXT("SYXAttic_34"),Mesh,FVector(-271.96685791,156.73825073,98.45289254),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-103.10703278,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Old_Computer.Old_Computer")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_3.Moving_Box_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_35"),Mesh,FVector(-341.46267700,11.95831299,-1.46503806),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,3.32253289,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_2.Moving_Box_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_36"),Mesh,FVector(-339.25903320,10.58609009,42.70292306),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,1.22664344,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_Open_1.Moving_Box_Open_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_37"),Mesh,FVector(-347.27743530,28.14349365,86.84020638),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-96.77951050,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes_Open.Moving_Boxes_Open")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Paper_Litter_3.Paper_Litter_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_38"),Mesh,FVector(222.29029846,299.03131104,-1.46499228),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,177.26110840,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Paper_Litter.Paper_Litter")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Paper_Litter_2.Paper_Litter_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_39"),Mesh,FVector(-272.51278687,228.22192383,-1.46487021),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-78.88956451,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Paper_Litter.Paper_Litter")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Paper_Litter_3.Paper_Litter_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_40"),Mesh,FVector(-311.59225464,10.25027466,-1.46507621),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,174.70452881,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Paper_Litter.Paper_Litter")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Paper_Litter_2.Paper_Litter_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_41"),Mesh,FVector(-341.88717651,-31.73883057,-1.46531272),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-19.00788116,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Paper_Litter.Paper_Litter")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Paper_Litter_2.Paper_Litter_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_42"),Mesh,FVector(360.99856567,-98.83332825,-1.46517539),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Paper_Litter.Paper_Litter")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Paper_Litter_1.Paper_Litter_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_43"),Mesh,FVector(355.97006226,98.24679565,-1.46505332),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Paper_Litter.Paper_Litter")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_3.Moving_Box_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_44"),Mesh,FVector(-369.90667725,237.91571045,-1.46503806),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-3.85188150,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_2.Moving_Box_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_45"),Mesh,FVector(-367.89166260,236.27911377,42.70292306),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-5.94782639,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_3.Moving_Box_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_46"),Mesh,FVector(-381.19168091,124.02603149,-1.46503806),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-178.10517883,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_2.Moving_Box_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_47"),Mesh,FVector(-383.36041260,125.45275879,42.70292306),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,179.79872131,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_Open_2.Moving_Box_Open_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_48"),Mesh,FVector(-365.57699585,239.70141602,87.08713174),
            FVector(0.88647574,0.87058061,1.00000000),FRotator(0.00000000,-1.35757744,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes_Open.Moving_Boxes_Open")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_1.White_Box_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_49"),Mesh,FVector(-376.08547974,143.52648926,86.84020638),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-98.95517731,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Paper_Litter_2.Paper_Litter_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_50"),Mesh,FVector(-304.72503662,112.25256348,98.45294595),
            FVector(0.47598502,0.47598502,0.47598502),FRotator(0.00000000,-53.99319458,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Paper_Litter.Paper_Litter")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Paper_Litter_2.Paper_Litter_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_51"),Mesh,FVector(-294.70141602,205.57061768,98.45294595),
            FVector(0.47598499,0.47598499,0.47598499),FRotator(0.00000000,-14.79213428,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Paper_Litter.Paper_Litter")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Cable_Reel.Cable_Reel"));
        auto* Part=Room.Visual(TEXT("SYXAttic_52"),Mesh,FVector(310.98199463,-351.77046585,90.07991433),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,5.79704237,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Cable_Reel.Cable_Reel")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Cables.Cables")))Part->SetMaterial(1,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_Assembly_4.Book_Assembly_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_53"),Mesh,FVector(-363.25354004,149.49761963,119.64526772),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-17.48781586,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_2.Books_2")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_4.Book_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_54"),Mesh,FVector(-290.46810913,112.41879272,99.26555276),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-9.03253269,-98.79076385,1.59376740));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_1.Books_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_5.Book_5"));
        auto* Part=Room.Visual(TEXT("SYXAttic_55"),Mesh,FVector(-283.75366211,91.71636963,133.52876687),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(90.00000000,-28.14001465,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_2.Books_2")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_3.Book_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_56"),Mesh,FVector(-293.90460205,210.45843506,99.26517129),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(9.79696751,-98.72722626,-1.08620465));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_2.Books_2")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_Assembly_3.Book_Assembly_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_57"),Mesh,FVector(227.27880859,230.39215088,-1.48329902),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-152.71916199,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_1.Books_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_Assembly_4.Book_Assembly_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_58"),Mesh,FVector(201.49023438,257.40374756,-1.21178699),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-109.80245972,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_2.Books_2")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_5.Book_5"));
        auto* Part=Room.Visual(TEXT("SYXAttic_59"),Mesh,FVector(189.70440674,269.87524414,34.68938088),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-90.00000000,-43.82357788,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_2.Books_2")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Dogtoy_Bone.Dogtoy_Bone"));
        auto* Part=Room.Visual(TEXT("SYXAttic_60"),Mesh,FVector(-70.86428833,245.86151123,16.06319833),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-5.51357269,-21.94106102,-9.76537895));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_2.Books_2")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Dogtoy_Holeball.Dogtoy_Holeball"));
        auto* Part=Room.Visual(TEXT("SYXAttic_61"),Mesh,FVector(-113.56777954,207.47064209,10.66104722),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(14.47509766,0.00000000,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_1.Books_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Cable_Stack.Cable_Stack"));
        auto* Part=Room.Visual(TEXT("SYXAttic_62"),Mesh,FVector(225.09239197,-362.98381042,-1.46528983),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-41.77304459,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Cables.Cables")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Laundry_Basket.Laundry_Basket")))Part->SetMaterial(1,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_4.Moving_Box_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_63"),Mesh,FVector(392.39028931,-125.76370239,-1.46503043),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-10.45915699,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_3.Moving_Box_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_64"),Mesh,FVector(392.81668091,-99.91625977,44.71776605),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-0.01102800,-92.32968903,0.51221424));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_1.White_Box_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_65"),Mesh,FVector(376.98080444,-155.81285095,88.07790017),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,86.25302887,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_2.Moving_Box_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_66"),Mesh,FVector(385.86141968,-152.03237915,44.63241220),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-92.14714050,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_Open_3.Moving_Box_Open_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_67"),Mesh,FVector(382.32058716,-107.17070007,88.83890176),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-96.36026001,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes_Open.Moving_Boxes_Open")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_Assembly_3.Book_Assembly_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_68"),Mesh,FVector(404.40155029,-114.75473022,90.12842202),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-91.17794037,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_1.Books_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_Assembly_4.Book_Assembly_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_69"),Mesh,FVector(399.18106079,-114.23320007,112.44312692),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,97.87094879,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_2.Books_2")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_Assembly_4.Book_Assembly_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_70"),Mesh,FVector(368.20739746,-100.67550659,90.18748116),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,81.72070312,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_2.Books_2")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_5.Book_5"));
        auto* Part=Room.Visual(TEXT("SYXAttic_71"),Mesh,FVector(375.07388306,-87.53311157,125.93927407),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(90.00000000,52.21270752,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_1.Books_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_4.Moving_Box_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_72"),Mesh,FVector(375.59265137,108.49087524,86.95206094),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,98.23944092,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_1.Moving_Box_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_73"),Mesh,FVector(425.64935303,103.51815796,-1.46458793),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-172.12408447,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_2.Moving_Box_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_74"),Mesh,FVector(425.03488159,103.96057129,42.81147408),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-177.55938721,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_Assembly_2.Book_Assembly_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_75"),Mesh,FVector(-301.21688843,-236.31822205,77.57828927),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-88.83579254,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_2.Books_2")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Cable_Reel.Cable_Reel"));
        auto* Part=Room.Visual(TEXT("SYXAttic_76"),Mesh,FVector(-319.65356445,-276.54336166,11.82321572),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-97.00479126,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Cable_Reel.Cable_Reel")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Cables.Cables")))Part->SetMaterial(1,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-319.73978543,-277.24509005,33.17182755),FVector(24.73247188,18.38538019,42.57268524));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Antique_Side_Table.Antique_Side_Table"));
        auto* Part=Room.Visual(TEXT("SYXAttic_77"),Mesh,FVector(-419.79574585,-27.51818848,-1.46516013),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,63.35976410,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Antique_Side_Table.Antique_Side_Table")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-419.79573562,-27.51819361,34.43154550),FVector(141.86107286,141.86107965,71.79344940));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_5.Moving_Box_5"));
        auto* Part=Room.Visual(TEXT("SYXAttic_78"),Mesh,FVector(-357.99530029,-337.71418762,-1.46535850),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-80.37747192,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-357.92877082,-337.66468685,35.14065957),FVector(112.02067570,59.87375273,73.21203613));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Paper_Litter_3.Paper_Litter_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_79"),Mesh,FVector(-345.81250000,-306.65122986,-1.46529794),
            FVector(0.90345800,0.90345800,0.90345800),FRotator(0.00000000,-94.75782013,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Paper_Litter.Paper_Litter")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Paper_Litter_2.Paper_Litter_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_80"),Mesh,FVector(49.04047394,282.37121582,-1.46493125),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,22.22386551,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Paper_Litter.Paper_Litter")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Paper_Litter_2.Paper_Litter_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_81"),Mesh,FVector(320.27334595,-217.36103058,-1.46529746),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Paper_Litter.Paper_Litter")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Leather_Suitcase.Leather_Suitcase"));
        auto* Part=Room.Visual(TEXT("SYXAttic_82"),Mesh,FVector(-319.10012817,-182.70152283,-1.46531272),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-10.48089600,-89.85758972,-0.08848277));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Leather_Suitcase.Leather_Suitcase")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-320.00470204,-184.38259385,22.25184036),FVector(60.08617962,26.07576378,50.88478406));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Livingroom_Lamp.Livingroom_Lamp"));
        auto* Part=Room.Visual(TEXT("SYXAttic_83"),Mesh,FVector(-302.18164062,-11.20825195,-1.46508384),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-6.64779663,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Livingroom_Lamp.Livingroom_Lamp")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-302.18163223,-11.20817996,90.86953378),FVector(58.45102252,58.82528616,184.66925049));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Paper_Litter_2.Paper_Litter_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_84"),Mesh,FVector(315.24478149,57.66064453,-1.46505332),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,8.99406815,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Paper_Litter.Paper_Litter")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_Open_3.Moving_Box_Open_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_85"),Mesh,FVector(-318.77069092,-68.90386963,-1.46516013),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-9.54290390,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes_Open.Moving_Boxes_Open")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Curtains.Curtains"));
        auto* Part=Room.Visual(TEXT("SYXAttic_86"),Mesh,FVector(0.21327370,291.59692383,295.25259805),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Curtains.Curtains")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Rope.Rope")))Part->SetMaterial(1,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wood_Generic.Wood_Generic")))Part->SetMaterial(2,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_1.Moving_Box_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_87"),Mesh,FVector(-322.70196533,-232.31282043,11.82323098),
            FVector(0.95904237,0.95904237,0.95904237),FRotator(0.00000000,-90.99028778,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-322.20281159,-231.67609194,33.88079392),FVector(66.77581848,47.63601105,44.11512588));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Paper_Litter_2.Paper_Litter_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_88"),Mesh,FVector(-331.31341553,-174.88543701,-1.46526694),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Paper_Litter.Paper_Litter")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_Assembly_4.Book_Assembly_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_89"),Mesh,FVector(-312.65234375,-213.98786163,153.73744607),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,7.92542076,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_2.Books_2")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Cable_Reel.Cable_Reel"));
        auto* Part=Room.Visual(TEXT("SYXAttic_90"),Mesh,FVector(112.78712463,278.01788330,66.10033059),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-3.33938599,90.55899048,-0.03256226));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Cable_Reel.Cable_Reel")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Cables.Cables")))Part->SetMaterial(1,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Unique_Props/Cable_1.Cable_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_91"),Mesh,FVector(-254.95240784,-311.55764771,277.61734414),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Cables.Cables")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Stool.Wooden_Stool"));
        auto* Part=Room.Visual(TEXT("SYXAttic_92"),Mesh,FVector(273.17517090,-272.38717651,-1.46519065),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-95.26638794,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Stool.Wooden_Stool")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(273.17517280,-272.38717669,29.68821359),FVector(44.42749091,44.42749091,62.30680466));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Stool.Wooden_Stool"));
        auto* Part=Room.Visual(TEXT("SYXAttic_93"),Mesh,FVector(-377.73260498,-149.02401733,-1.46526694),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-87.27774048,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Stool.Wooden_Stool")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-377.73260308,-149.02401724,29.68813729),FVector(42.51719697,42.51719697,62.30680466));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_Open_3.Moving_Box_Open_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_94"),Mesh,FVector(-369.20040894,-143.10490417,60.77385354),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-95.02136993,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes_Open.Moving_Boxes_Open")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Unique_Props/Attic.Attic"));
        auto* Part=Room.Visual(TEXT("SYXAttic_95"),Mesh,FVector(0.00000000,-14.00000000,-5.96407676),
            FVector(1.00000000,0.51999999,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wood_Generic.Wood_Generic")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Planks_Ceiling.Wooden_Planks_Ceiling")))Part->SetMaterial(1,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wood_Generic.Wood_Generic")))Part->SetMaterial(2,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Plywood.Plywood")))Part->SetMaterial(3,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Metal_Generic.Metal_Generic")))Part->SetMaterial(4,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Plywood.Plywood")))Part->SetMaterial(5,Material);
            Part->SetCollisionProfileName(TEXT("BlockAll"));
            Part->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Unique_Props/Attic_Plateau.Attic_Plateau"));
        auto* Part=Room.Visual(TEXT("SYXAttic_96"),Mesh,FVector(0.00000000,92.53845215,331.88415933),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wood_Generic.Wood_Generic")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Planks_Ceiling.Wooden_Planks_Ceiling")))Part->SetMaterial(1,Material);
            Part->SetCollisionProfileName(TEXT("BlockAll"));
            Part->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_2.Moving_Box_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_97"),Mesh,FVector(125.62995911,-14.30545044,339.52359414),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,4.58143663,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_4.Moving_Box_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_98"),Mesh,FVector(68.40114594,-6.31756592,339.52359414),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,6.11176252,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_5.Moving_Box_5"));
        auto* Part=Room.Visual(TEXT("SYXAttic_99"),Mesh,FVector(-15.82152557,-7.74423218,337.21292520),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-2.15136719,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Leather_Suitcase.Leather_Suitcase"));
        auto* Part=Room.Visual(TEXT("SYXAttic_100"),Mesh,FVector(25.26773834,-36.58959961,339.52359414),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-7.82912922,4.79476643,-0.42138070));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Leather_Suitcase.Leather_Suitcase")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_Open_3.Moving_Box_Open_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_101"),Mesh,FVector(50.79790878,-36.46795654,385.62106729),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-6.97500610,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes_Open.Moving_Boxes_Open")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_1.Moving_Box_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_102"),Mesh,FVector(-100.35005188,-32.12316895,339.52359414),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,76.55383301,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Stool.Wooden_Stool"));
        auto* Part=Room.Visual(TEXT("SYXAttic_103"),Mesh,FVector(-63.82042694,28.45941162,342.37158608),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,6.98937464,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Stool.Wooden_Stool")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_3.Moving_Box_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_104"),Mesh,FVector(279.53091431,-343.19692230,-1.46512961),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-178.41067505,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_1.Moving_Box_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_105"),Mesh,FVector(277.99728394,-339.25051880,42.73538613),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-177.27043152,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Livingroom_Lamp.Livingroom_Lamp"));
        auto* Part=Room.Visual(TEXT("SYXAttic_106"),Mesh,FVector(316.38827515,-278.96314240,-1.46503806),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,141.38073730,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Livingroom_Lamp.Livingroom_Lamp")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(316.38822991,-278.96319902,90.86957955),FVector(75.88029748,75.94733074,184.66925049));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_2.White_Box_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_107"),Mesh,FVector(273.04586792,-269.70767593,60.72530770),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,165.74249268,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_5.Book_5"));
        auto* Part=Room.Visual(TEXT("SYXAttic_108"),Mesh,FVector(269.30813599,-396.52191925,88.99599099),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-87.66575623,15.66381836,-38.13232422));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_1.Books_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_4.Book_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_109"),Mesh,FVector(245.37754822,-404.24763489,88.85173440),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-76.02290344,-5.90034246,1.52278304));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_1.Books_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_1.Binder_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_110"),Mesh,FVector(306.89312744,-358.43099976,133.40262246),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.09444939,129.57421875,-0.42475572));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_3.Binder_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_111"),Mesh,FVector(301.30688477,-337.80798912,138.50932717),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(6.15448427,-62.93304825,-0.86902881));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_2.Binder_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_112"),Mesh,FVector(330.93374634,-375.19462585,134.39293313),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-160.37399292,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_3.Binder_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_113"),Mesh,FVector(-267.11178589,61.41387939,98.45297647),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,76.36260223,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_2.Binder_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_114"),Mesh,FVector(-287.88555908,45.56652832,150.73912454),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(1.65215516,-24.06789589,0.00000005));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_3.Binder_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_115"),Mesh,FVector(-169.83268738,-379.31675720,168.63747048),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000683,-83.37234497,90.00007629));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_2.Binder_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_116"),Mesh,FVector(-162.43388367,-378.33324432,168.63745522),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00002049,-88.17091370,90.00010681));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_Assembly_2.Book_Assembly_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_117"),Mesh,FVector(-202.41671753,-376.08680725,153.73762918),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-4.17663956,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_2.Books_2")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_1.Binder_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_118"),Mesh,FVector(280.26483154,-285.51811790,93.20292306),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,133.99229431,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_1.Binder_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_119"),Mesh,FVector(149.59802246,249.50299072,31.08113122),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-0.24657722,20.52187729,0.61140859));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_2.Moving_Box_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_120"),Mesh,FVector(37.75271225,87.96960449,339.52359414),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-2.84043789,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Moving_Box_4.Moving_Box_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_121"),Mesh,FVector(-17.96480560,103.28305054,339.52359414),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-1.31011200,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Moving_Boxes.Moving_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Fairy_Lights.Fairy_Lights"));
        auto* Part=Room.Visual(TEXT("SYXAttic_122"),Mesh,FVector(274.71463013,92.79125977,219.35345864),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Cables.Cables")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Light_Bulb.Light_Bulb")))Part->SetMaterial(1,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_2.Binder_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_123"),Mesh,FVector(265.29214478,-96.84614563,69.32826638),
            FVector(1.27999997,1.27999997,1.27999997),FRotator(0.00000000,80.00006104,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_1.Binder_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_124"),Mesh,FVector(332.24774170,-220.54437256,160.87497354),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-0.19187662,170.88818359,-0.39049721));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_3.Binder_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_125"),Mesh,FVector(312.54306030,-212.21390533,165.96860147),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(5.87394857,-1.43170166,1.03070021));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_2.Binder_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_126"),Mesh,FVector(312.96597290,-209.65842438,173.24539590),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-0.32969865,-3.91617584,1.76499188));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_1.Book_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_127"),Mesh,FVector(368.82785034,-154.09098816,121.96588540),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(59.80479431,-87.00483704,2.48904085));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_1.Books_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Dresser.Dresser"));
        auto* Part=Room.Visual(TEXT("SYXAttic_128"),Mesh,FVector(305.37911987,200.93145752,-1.46528220),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,93.42173767,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Dresser.Dresser")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(296.17010291,200.91187949,58.63280892),FVector(101.57072763,140.87178708,120.20163727));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Dresser_Drawer_4.Dresser_Drawer_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_129"),Mesh,FVector(288.37054486,199.91415363,101.08617043),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,93.42173767,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Dresser.Dresser")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(296.17010291,200.91187949,58.63280892),FVector(101.57072763,140.87178708,120.20163727));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Dresser_Drawer_3.Dresser_Drawer_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_130"),Mesh,FVector(285.05926538,199.71685642,78.27972817),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,93.16596061,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Dresser.Dresser")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(296.17010291,200.91187949,58.63280892),FVector(101.57072763,140.87178708,120.20163727));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Dresser_Drawer_2.Dresser_Drawer_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_131"),Mesh,FVector(296.75787337,200.41577132,53.94256997),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,92.53367221,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Dresser.Dresser")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(296.17010291,200.91187949,58.63280892),FVector(101.57072763,140.87178708,120.20163727));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Dresser_Drawer_1.Dresser_Drawer_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_132"),Mesh,FVector(292.37399324,199.99853472,29.97375512),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,94.60389507,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Dresser.Dresser")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(296.17010291,200.91187949,58.63280892),FVector(101.57072763,140.87178708,120.20163727));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_4.Book_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_133"),Mesh,FVector(263.40390015,189.19815063,104.27232766),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(28.98311424,2.78779030,90.74053192));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_1.Books_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_2.Binder_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_134"),Mesh,FVector(257.86196899,163.12832642,111.00734353),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-39.82984161,2.88501763,0.00000014));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Cable_Stack.Cable_Stack"));
        auto* Part=Room.Visual(TEXT("SYXAttic_135"),Mesh,FVector(295.53295898,177.46838379,21.48761773),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-3.90933228,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Cables.Cables")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Laundry_Basket.Laundry_Basket")))Part->SetMaterial(1,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_5.Book_5"));
        auto* Part=Room.Visual(TEXT("SYXAttic_136"),Mesh,FVector(273.19006348,241.80120850,24.33566117),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(38.60214233,1.55539513,10.54624176));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_1.Books_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_3.Binder_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_137"),Mesh,FVector(285.62017822,180.02105713,70.46859384),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-97.86458588,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Mic_Stand_Folded.Mic_Stand_Folded"));
        auto* Part=Room.Visual(TEXT("SYXAttic_138"),Mesh,FVector(293.43927002,249.17010498,24.33152795),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-10.16283035,-21.47088814,-78.50184631));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Mic_Stand.Mic_Stand")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_2.Book_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_139"),Mesh,FVector(260.47308350,223.58795166,74.59702706),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-90.00000000,9.99987793,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_1.Books_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Antique_Desk.Antique_Desk"));
        auto* Part=Room.Visual(TEXT("SYXAttic_140"),Mesh,FVector(-281.05172729,158.31445312,-1.46483970),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-0.00000000,-5.46676636,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Antique_Desk.Antique_Desk")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-271.03524604,158.49445563,48.49406075),FVector(139.22611282,208.13848249,99.91780090));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Antique_Desk_Drawer_1.Antique_Desk_Drawer_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_141"),Mesh,FVector(-225.38687073,226.60119778,26.22612023),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-6.21884155,-5.46676464,0.00000001));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Antique_Desk.Antique_Desk")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-271.03524604,158.49445563,48.49406075),FVector(139.22611282,208.13848249,99.91780090));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Antique_Desk_Drawer_2.Antique_Desk_Drawer_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_142"),Mesh,FVector(-245.79675438,228.55443716,48.51437783),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-0.00000000,-5.46676636,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Antique_Desk.Antique_Desk")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-271.03524604,158.49445563,48.49406075),FVector(139.22611282,208.13848249,99.91780090));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Antique_Desk_Drawer_3.Antique_Desk_Drawer_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_143"),Mesh,FVector(-244.33042997,228.41430381,67.31450295),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-0.00000000,-5.46676636,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Antique_Desk.Antique_Desk")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-271.03524604,158.49445563,48.49406075),FVector(139.22611282,208.13848249,99.91780090));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Antique_Desk_Drawer_4.Antique_Desk_Drawer_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_144"),Mesh,FVector(-245.17912347,228.49548857,87.37167764),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-0.00000000,-5.46676636,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Antique_Desk.Antique_Desk")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-271.03524604,158.49445563,48.49406075),FVector(139.22611282,208.13848249,99.91780090));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Antique_Desk_Drawer_5.Antique_Desk_Drawer_5"));
        auto* Part=Room.Visual(TEXT("SYXAttic_145"),Mesh,FVector(-248.55224692,81.58990489,26.33812356),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-0.00000000,-5.46676636,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Antique_Desk.Antique_Desk")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-271.03524604,158.49445563,48.49406075),FVector(139.22611282,208.13848249,99.91780090));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Antique_Desk_Drawer_6.Antique_Desk_Drawer_6"));
        auto* Part=Room.Visual(TEXT("SYXAttic_146"),Mesh,FVector(-261.31124814,82.81112604,48.94573998),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-0.00000000,-5.46676636,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Antique_Desk.Antique_Desk")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-271.03524604,158.49445563,48.49406075),FVector(139.22611282,208.13848249,99.91780090));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Antique_Desk_Drawer_7.Antique_Desk_Drawer_7"));
        auto* Part=Room.Visual(TEXT("SYXAttic_147"),Mesh,FVector(-257.63751164,82.45962796,67.20580697),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-3.69500732,-5.46676636,0.00000002));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Antique_Desk.Antique_Desk")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-271.03524604,158.49445563,48.49406075),FVector(139.22611282,208.13848249,99.91780090));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Antique_Desk_Drawer_8.Antique_Desk_Drawer_8"));
        auto* Part=Room.Visual(TEXT("SYXAttic_148"),Mesh,FVector(-254.91361695,82.19861169,87.24583077),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-2.43347168,-5.46676636,0.00000003));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Antique_Desk.Antique_Desk")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-271.03524604,158.49445563,48.49406075),FVector(139.22611282,208.13848249,99.91780090));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Antique_Desk_Drawer_9.Antique_Desk_Drawer_9"));
        auto* Part=Room.Visual(TEXT("SYXAttic_149"),Mesh,FVector(-253.54771478,155.68215960,87.16138864),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-0.00000000,-5.46676636,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Antique_Desk.Antique_Desk")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-271.03524604,158.49445563,48.49406075),FVector(139.22611282,208.13848249,99.91780090));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_Assembly_3.Book_Assembly_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_150"),Mesh,FVector(-242.46092224,95.03097534,18.99081826),
            FVector(0.75357866,0.75357866,0.75357866),FRotator(0.00000000,-9.86991215,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_1.Books_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_5.Book_5"));
        auto* Part=Room.Visual(TEXT("SYXAttic_151"),Mesh,FVector(-246.30619812,61.80694580,19.58336282),
            FVector(0.80238926,0.80238926,0.80238926),FRotator(56.56702423,-99.99320221,0.00008058));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_1.Books_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_1.White_Box_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_152"),Mesh,FVector(-250.57518005,-17.60897827,-1.46491599),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,87.32241821,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_1.White_Box_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_153"),Mesh,FVector(-268.65426636,-68.71304321,-1.46511436),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-0.22479248,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_3.White_Box_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_154"),Mesh,FVector(-269.94201660,-47.75686646,31.40290475),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,169.54092407,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_1.Binder_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_155"),Mesh,FVector(-252.02075195,-16.80215454,34.26265359),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(71.46685791,-99.02999115,0.87059379));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Crate_2.Wooden_Crate_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_156"),Mesh,FVector(-311.14736938,-264.41441345,153.73746133),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,96.32600403,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Crates.Wooden_Crates")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Crate_2.Wooden_Crate_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_157"),Mesh,FVector(351.69650269,102.68066406,132.84598184),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-7.94201708,0.53418803));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Crates.Wooden_Crates")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Crate_2.Wooden_Crate_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_158"),Mesh,FVector(268.28689575,-107.73104858,-1.46519065),
            FVector(0.79411793,0.79411793,0.79411793),FRotator(0.00000000,-117.02578735,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Crates.Wooden_Crates")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Crate_2.Wooden_Crate_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_159"),Mesh,FVector(-317.51147461,-390.39035034,153.73746133),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,80.75505066,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Crates.Wooden_Crates")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Monstera.Monstera"));
        auto* Part=Room.Visual(TEXT("SYXAttic_160"),Mesh,FVector(-246.73513794,234.05438232,98.45285439),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,118.65193939,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Plant_Pot.Plant_Pot")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Monstera.Monstera")))Part->SetMaterial(1,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Monstera.Monstera"));
        auto* Part=Room.Visual(TEXT("SYXAttic_161"),Mesh,FVector(291.24850464,-127.85046387,70.32201028),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-65.98607635,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Plant_Pot.Plant_Pot")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Monstera.Monstera")))Part->SetMaterial(1,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Sled.Sled"));
        auto* Part=Room.Visual(TEXT("SYXAttic_162"),Mesh,FVector(227.28334045,-256.47035599,-1.46531272),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,169.61387634,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Sled.Sled")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Cable_Stack.Cable_Stack"));
        auto* Part=Room.Visual(TEXT("SYXAttic_163"),Mesh,FVector(236.74638367,-202.97186279,36.37707925),
            FVector(0.68657619,0.68657619,0.68657619),FRotator(0.00000000,-84.77127075,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Cables.Cables")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Laundry_Basket.Laundry_Basket")))Part->SetMaterial(1,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_1.White_Box_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_164"),Mesh,FVector(225.13992310,-251.47662354,36.37711740),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-104.27539825,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_1.Binder_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_165"),Mesh,FVector(223.82174683,-274.02532196,39.94307733),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(79.75534058,79.91142273,2.83340859));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Crate_2.Wooden_Crate_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_166"),Mesh,FVector(239.39530945,-249.17375183,69.12833810),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-113.54077911,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Crates.Wooden_Crates")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_3.Binder_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_167"),Mesh,FVector(232.46502686,-310.70649123,6.17155957),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-5.25083351,80.79592133,19.56326866));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Paper_Litter_2.Paper_Litter_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_168"),Mesh,FVector(219.52420044,-267.31072998,-1.46503806),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Paper_Litter.Paper_Litter")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Tricycle_Tricycle.Tricycle_Tricycle"));
        auto* Part=Room.Visual(TEXT("SYXAttic_169"),Mesh,FVector(-170.33268704,-96.52801251,-1.46524024),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-0.00000000,-135.60220337,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Tricycle.Tricycle")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-191.72329843,-118.71881612,38.34714396),FVector(94.38723180,91.43658622,88.88872429));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Tricycle_Steer.Tricycle_Steer"));
        auto* Part=Room.Visual(TEXT("SYXAttic_170"),Mesh,FVector(-174.31215185,-100.42489547,48.10534310),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-5.93531990,-173.66462326,3.72620010));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Tricycle.Tricycle")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-191.72329843,-118.71881612,38.34714396),FVector(94.38723180,91.43658622,88.88872429));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Book_1.Book_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_171"),Mesh,FVector(311.89694214,163.90264893,119.71863198),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(11.79862881,-89.68865967,-1.16308594));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_1.Books_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_2.White_Box_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_172"),Mesh,FVector(155.08874512,240.05432129,-0.55793881),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-17.95676231,1.71056437));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Chair.Wooden_Chair"));
        auto* Part=Room.Visual(TEXT("SYXAttic_173"),Mesh,FVector(-268.89804077,-127.51535034,-0.40201926),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-105.35605621,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Chair.Wooden_Chair")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-267.63911740,-127.86107703,54.52205300),FVector(67.05910719,68.46437411,110.37090302));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Road_Case.Road_Case"));
        auto* Part=Room.Visual(TEXT("SYXAttic_174"),Mesh,FVector(406.07986450,-2.07592773,-1.46506906),
            FVector(0.89999998,0.89999998,0.89999998),FRotator(0.00000000,-4.92236137,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Road_Case.Road_Case")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(406.07986332,-2.07594142,40.81183107),FVector(68.96596943,132.06139688,84.55382772));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_1.White_Box_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_175"),Mesh,FVector(396.19958496,-46.07904053,81.29425454),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-103.63531494,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_3.White_Box_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_176"),Mesh,FVector(397.27636719,38.43325806,81.14793038),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Dogtoy_Bone.Dogtoy_Bone"));
        auto* Part=Room.Visual(TEXT("SYXAttic_177"),Mesh,FVector(-259.72616577,-36.27395630,67.04999948),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-0.00000000,35.70611191,-0.97372437));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Books_1.Books_1")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Unique_Props/Attic_Floor.Attic_Floor"));
        auto* Part=Room.Visual(TEXT("SYXAttic_178"),Mesh,FVector(0.00000000,0.00000000,-5.96407676),
            FVector(1.00000000,0.52000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Planks_Floor.Wooden_Planks_Floor")))Part->SetMaterial(0,Material);
            Part->SetCollisionProfileName(TEXT("BlockAll"));
            Part->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_1.Binder_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_179"),Mesh,FVector(295.80099487,183.48294067,150.61014199),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(1.12396216,128.92993164,-1.15824687));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Binders.Binders")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/White_Box_2.White_Box_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_180"),Mesh,FVector(301.78915405,191.66381836,118.30815530),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-0.02801079,90.46714020,-0.52752739));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/White_Boxes.White_Boxes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Toys_Stack.Wooden_Toys_Stack"));
        auto* Part=Room.Visual(TEXT("SYXAttic_181"),Mesh,FVector(157.43806458,-239.71939087,-0.40206504),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,19.28872490,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Toys.Wooden_Toys")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Toys_Plane.Wooden_Toys_Plane"));
        auto* Part=Room.Visual(TEXT("SYXAttic_182"),Mesh,FVector(102.81924438,-203.81390381,-0.11698508),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,46.67502594,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Toys.Wooden_Toys")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Toys_Car_1.Wooden_Toys_Car_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_183"),Mesh,FVector(159.89903259,-85.49557495,0.19369388),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-5.68136597,-23.66353035,-2.24418211));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Toys.Wooden_Toys")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Toys_Car_2.Wooden_Toys_Car_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_184"),Mesh,FVector(146.45281982,176.60421753,-0.28276038),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-119.80154419,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Toys.Wooden_Toys")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Toys_Car_1.Wooden_Toys_Car_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_185"),Mesh,FVector(60.69970322,157.52606201,-0.73508811),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-85.92501831,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Toys.Wooden_Toys")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Toys_Plane.Wooden_Toys_Plane"));
        auto* Part=Room.Visual(TEXT("SYXAttic_186"),Mesh,FVector(-270.11172485,-62.19715881,63.56435037),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-145.49902344,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Toys.Wooden_Toys")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Toys_Car_2.Wooden_Toys_Car_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_187"),Mesh,FVector(282.43359375,150.51516724,118.73364663),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,46.00393677,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Toys.Wooden_Toys")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Metal_Shelfcase.Metal_Shelfcase"));
        auto* Part=Room.Visual(TEXT("SYXAttic_188"),Mesh,FVector(-315.95523071,-248.18098450,-1.46535850),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,90.87399292,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Metal_Shelfcase.Metal_Shelfcase")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(-317.74219892,-248.20824512,110.31388497),FVector(53.44067229,96.78184036,231.28091431));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Photoframe_1.Photoframe_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_189"),Mesh,FVector(-217.48278809,304.12536621,137.23569131),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-90.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Photoframe.Photoframe")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Photoframe_2.Photoframe_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_190"),Mesh,FVector(180.64787292,301.44500732,213.09592080),
            FVector(0.85603034,0.85603034,0.85603034),FRotator(0.00000000,0.00000000,-90.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Photoframe.Photoframe")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Photoframe_5.Photoframe_5"));
        auto* Part=Room.Visual(TEXT("SYXAttic_191"),Mesh,FVector(-222.40629578,304.13421631,207.91232705),
            FVector(0.90639651,0.90639651,0.90639651),FRotator(-90.00000000,-89.99961350,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Photoframe.Photoframe")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Photoframe_4.Photoframe_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_192"),Mesh,FVector(321.38903809,74.18093872,44.25219369),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000683,-22.18478012,-85.30316162));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Photoframe.Photoframe")))Part->SetMaterial(0,Material);
        }
        Room.Barrier(TEXT("SYXAtticFurnitureCollision"),FVector(320.78343055,72.69581523,44.38396551),FVector(47.90835518,23.33820452,77.18654850));
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Photoframe_3.Photoframe_3"));
        auto* Part=Room.Visual(TEXT("SYXAttic_193"),Mesh,FVector(-133.65299988,304.19323730,188.21030068),
            FVector(1.03564918,1.03564918,1.03564918),FRotator(0.00000000,0.00000000,-90.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Photoframe.Photoframe")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Photoframe_4.Photoframe_4"));
        auto* Part=Room.Visual(TEXT("SYXAttic_194"),Mesh,FVector(127.79531860,304.31732178,166.98946023),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000700,0.00000000,-90.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Photoframe.Photoframe")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Wooden_Toys_Car_2.Wooden_Toys_Car_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_195"),Mesh,FVector(-188.70570374,-27.42312622,5.04271626),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-80.93177032,60.19351196,-179.99911499));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wooden_Toys.Wooden_Toys")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Kids_Drawings.Kids_Drawings"));
        auto* Part=Room.Visual(TEXT("SYXAttic_196"),Mesh,FVector(-52.65103912,100.15618896,281.26611733),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Kids_Drawings.Kids_Drawings")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Wood_Generic.Wood_Generic")))Part->SetMaterial(1,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Rope.Rope")))Part->SetMaterial(2,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Metal_Hook.Metal_Hook"));
        auto* Part=Room.Visual(TEXT("SYXAttic_197"),Mesh,FVector(179.50280762,62.87149048,319.94098306),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,179.99993896,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Metal_Generic.Metal_Generic")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Metal_Hook.Metal_Hook"));
        auto* Part=Room.Visual(TEXT("SYXAttic_198"),Mesh,FVector(179.50280762,-45.16744995,319.94098306),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,179.99993896,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Metal_Generic.Metal_Generic")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Metal_Hook.Metal_Hook"));
        auto* Part=Room.Visual(TEXT("SYXAttic_199"),Mesh,FVector(-210.14845276,-91.73504639,309.04840493),
            FVector(0.69480264,0.69480264,0.69480264),FRotator(60.00004578,-0.00033569,-0.00023746));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Metal_Generic.Metal_Generic")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Metal_Hook.Metal_Hook"));
        auto* Part=Room.Visual(TEXT("SYXAttic_200"),Mesh,FVector(-210.14851379,111.72320557,309.04840493),
            FVector(0.69480300,0.69480300,0.69480300),FRotator(60.00004578,-0.00033569,-0.00023700));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Metal_Generic.Metal_Generic")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Metal_Hook.Metal_Hook"));
        auto* Part=Room.Visual(TEXT("SYXAttic_201"),Mesh,FVector(-209.00744629,292.13824463,309.25159097),
            FVector(0.69480300,0.69480300,0.69480300),FRotator(60.00004578,-0.00033569,-0.00023700));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Metal_Generic.Metal_Generic")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Metal_Hook.Metal_Hook"));
        auto* Part=Room.Visual(TEXT("SYXAttic_202"),Mesh,FVector(-195.19589233,-294.57127571,323.33914590),
            FVector(0.69480300,0.69480300,0.69480300),FRotator(60.00004578,-0.00033569,-0.00023700));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Metal_Generic.Metal_Generic")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Metal_Hook.Metal_Hook"));
        auto* Part=Room.Visual(TEXT("SYXAttic_203"),Mesh,FVector(-210.14845276,-633.60885620,309.04840493),
            FVector(0.69480300,0.69480300,0.69480300),FRotator(60.00004578,-0.00033569,-0.00023700));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Metal_Generic.Metal_Generic")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Fairy_Lights.Fairy_Lights"));
        auto* Part=Room.Visual(TEXT("SYXAttic_204"),Mesh,FVector(-273.47445679,25.42272949,219.35345864),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,179.99977112,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Cables.Cables")))Part->SetMaterial(0,Material);
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Light_Bulb.Light_Bulb")))Part->SetMaterial(1,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Ground_Cloth_1.Ground_Cloth_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_205"),Mesh,FVector(35.27942657,249.40417480,-1.11779380),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,10.00001240,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Clothes.Clothes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Ground_Cloth_2.Ground_Cloth_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_206"),Mesh,FVector(207.17272949,-252.78836823,-1.81908011),
            FVector(0.85164243,0.85164243,0.85164243),FRotator(0.00000000,70.00003815,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Clothes.Clothes")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Pillow_2.Pillow_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_207"),Mesh,FVector(327.25122070,25.42749023,63.58043313),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-6.81373310,-13.47401905,-21.27166939));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Pillows.Pillows")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Pillow_1.Pillow_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_208"),Mesh,FVector(-265.38638306,-128.42199707,60.91058755),
            FVector(1.00000000,1.00000000,0.76008600),FRotator(0.00000000,-16.70240402,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Pillows.Pillows")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Pillow_1.Pillow_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_209"),Mesh,FVector(220.05290222,-101.15605164,7.87926126),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-14.30265331,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Pillows.Pillows")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Pillow_2.Pillow_2"));
        auto* Part=Room.Visual(TEXT("SYXAttic_210"),Mesh,FVector(-130.35163879,-250.21798706,8.81175828),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-20.58599854,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Pillows.Pillows")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Rope_Beam.Rope_Beam"));
        auto* Part=Room.Visual(TEXT("SYXAttic_211"),Mesh,FVector(-133.68399048,-295.52784157,325.99155068),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,0.00000000,-0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Rope.Rope")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Rope_Beam.Rope_Beam"));
        auto* Part=Room.Visual(TEXT("SYXAttic_212"),Mesh,FVector(130.62901306,-46.79971313,325.99155068),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(0.00000000,-0.00024414,0.00000000));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Rope.Rope")))Part->SetMaterial(0,Material);
        }
    }
    {
        auto* Mesh=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Pillow_1.Pillow_1"));
        auto* Part=Room.Visual(TEXT("SYXAttic_213"),Mesh,FVector(-163.04440308,-221.18744659,9.59073377),
            FVector(1.00000000,1.00000000,1.00000000),FRotator(-6.05345392,60.66706085,5.65800190));
        if(Part)
        {
            if(auto* Material=LoadStorageAsset<UMaterialInterface>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Materials/Instances/Pillows.Pillows")))Part->SetMaterial(0,Material);
        }
    }
    // A continuous support floor and outer seals do not depend on marketplace
    // simple collision hulls. The sloping roof uses the migrated mesh's complex
    // collision rather than an invisible horizontal ceiling through the attic.
    Room.Barrier(TEXT("SYXAtticFloorSupport"),FVector(0,0,-10),FVector(950,644,20));
    Room.Barrier(TEXT("SYXAtticWestBoundary"),FVector(-481,0,280),FVector(12,656,560));
    Room.Barrier(TEXT("SYXAtticEastBoundary"),FVector(481,0,280),FVector(12,656,560));
    Room.Barrier(TEXT("SYXAtticNorthBoundary"),FVector(0,326,280),FVector(962,12,560));
    // South boundary keeps the existing story doorway and reunion vestibule.
    Room.Barrier(TEXT("SYXAtticSouthLeft"),FVector(-391,-330,280),FVector(182,12,560));
    Room.Barrier(TEXT("SYXAtticSouthRight"),FVector(145,-330,280),FVector(670,12,560));
    return true;
}

void SetVisible(const TArray<TWeakObjectPtr<UStaticMeshComponent>>& Meshes, bool bVisible)
{
    for (const TWeakObjectPtr<UStaticMeshComponent>& Mesh : Meshes)
    {
        if (auto* Component = Mesh.Get()) Component->SetHiddenInGame(!bVisible);
    }
}
}

bool FMemoryStorageScene::LoadOriginalAttic(UWorld& World)
{
    constexpr const TCHAR* Map=TEXT("/Game/SYXcomponent/Grandpas_Attic/Maps/Grandpas_Attic");
    // Identical translation to the authored room's gameplay collision.
    const FVector Offset=StorageOrigin-FVector(0,309,5.96407675743103);
    ULevelStreamingDynamic::FLoadLevelInstanceParams Params(&World,Map,FTransform(Offset));
    bool bLoaded=false;
    auto* Stream=ULevelStreamingDynamic::LoadLevelInstance(Params,bLoaded);
    if(!bLoaded || !Stream)return false;
    World.FlushLevelStreaming(EFlushLevelStreamingType::Full);
    ULevel* Level=Stream->GetLoadedLevel();
    if(!Level)
    {
        Stream->SetIsRequestingUnloadAndRemoval(true);
        return false;
    }

    for(TActorIterator<AActor> It(&World);It;++It)
    {
        if(It->GetLevel()!=World.PersistentLevel)continue;
        if(auto* Volume=Cast<APostProcessVolume>(*It);Volume && Volume->bEnabled && Volume->bUnbound)
            MainPostProcess.Add(Volume);
        TArray<USceneComponent*> Components;
        It->GetComponents(Components);
        for(auto* Part:Components)
            if(Part->IsVisible() && (Part->IsA<UDirectionalLightComponent>() || Part->IsA<USkyLightComponent>() ||
                Part->IsA<UExponentialHeightFogComponent>() || Part->IsA<USkyAtmosphereComponent>()))
                MainEnvironment.Add(Part);
    }
    auto* DaylitGlass = LoadStorageAsset<UMaterialInterface>(
        TEXT("/Game/WJYcomponent/Narrative/AtticLighting/M_AtticDaylitGlass.M_AtticDaylitGlass"));
    int32 PostProcessVolumeCount=0;
    for(AActor* Actor:Level->Actors)
    {
        if(!IsValid(Actor))continue;
        // The gameplay shell already supplies collision and its door openings.
        Actor->SetActorEnableCollision(false);
        if (Actor->GetFName() == TEXT("Moving_Box_Open_0")) JournalBox = Actor;
        if (auto* Sun = Actor->FindComponentByClass<UDirectionalLightComponent>())
        {
            // Preserve the window beam without washing out the attic in the player view.
            Sun->SetVolumetricScatteringIntensity(Sun->VolumetricScatteringIntensity * 0.15f);
        }
        if (auto* Volume = Cast<APostProcessVolume>(Actor))
        {
            ++PostProcessVolumeCount;
            Volume->Settings.bOverride_AutoExposureBias = true;
            Volume->Settings.AutoExposureBias -= 0.70f;
            Volume->Settings.bOverride_ColorGainMidtones = true;
            Volume->Settings.ColorGainMidtones.X *= 0.90f;
            Volume->Settings.bOverride_ColorSaturationMidtones = true;
            Volume->Settings.ColorSaturationMidtones.W *= 0.94f;
        }
        if (DaylitGlass)
        {
            if (auto* Wall = Actor->FindComponentByClass<UStaticMeshComponent>(); Wall && Wall->GetStaticMesh() &&
                Wall->GetStaticMesh()->GetFName() == TEXT("Attic_Wall") && Wall->GetComponentLocation().Y > StorageOrigin.Y)
            {
                for (int32 Slot = 0; Slot < Wall->GetNumMaterials(); ++Slot)
                {
                    if (const auto* Material = Wall->GetMaterial(Slot); Material && Material->GetFName() == TEXT("Window_Glass"))
                        Wall->SetMaterial(Slot, DaylitGlass);
                }
            }
        }
        if(Actor->GetFName()==TEXT("Attic_Wall2"))
        {
            TArray<UStaticMeshComponent*> Parts;
            Actor->GetComponents(Parts);
            for(auto* Part:Parts)OriginalFrontWalls.Add(Part);
        }
    }
    OriginalAttic=Stream;
    SetOriginalAtticVisible(true);
    UE_LOG(LogTemp,Display,TEXT("SYX_ORIGINAL_ATTIC actors=%d post_process=%d front_walls=%d baked_data=%d"),
        Level->Actors.Num(),PostProcessVolumeCount,OriginalFrontWalls.Num(),Level->MapBuildData!=nullptr);
    return true;
}

void FMemoryStorageScene::SetOriginalAtticVisible(bool bVisible)
{
    auto* Stream=OriginalAttic.Get();
    if(!Stream || bOriginalAtticVisible==bVisible)return;
    bOriginalAtticVisible=bVisible;
#if WITH_EDITOR
    // The interactive props sit in front of a streamed baked room. Keep the
    // editor's projected "Preview" label out of the player's PIE view.
    if (auto* ViewWorld=Stream->GetWorld(); ViewWorld && ViewWorld->WorldType==EWorldType::PIE)
    {
        if (auto* Viewport=ViewWorld->GetGameViewport())
        {
            if (bVisible)
            {
                SavedAtticPreviewShadowFlag=(Viewport->EngineShowFlags.PreviewShadowsIndicator!=0);
                Viewport->EngineShowFlags.SetPreviewShadowsIndicator(false);
            }
            else if (SavedAtticPreviewShadowFlag.IsSet())
            {
                Viewport->EngineShowFlags.SetPreviewShadowsIndicator(SavedAtticPreviewShadowFlag.GetValue());
                SavedAtticPreviewShadowFlag.Reset();
            }
        }
    }
#endif
    for(const auto& Part:MainEnvironment)if(Part.IsValid())Part->SetVisibility(!bVisible);
    for(const auto& Volume:MainPostProcess)if(Volume.IsValid())Volume->bEnabled=!bVisible;
    if (auto* Label = JournalLabel.Get()) Label->SetVisibility(bVisible);
    Stream->SetShouldBeVisible(bVisible);
    if(auto* World=Stream->GetWorld();World && !World->bIsTearingDown)
        World->FlushLevelStreaming(EFlushLevelStreamingType::Visibility);
    UE_LOG(LogTemp,Display,TEXT("SYX_ORIGINAL_ATTIC_VISIBLE enabled=%d"),bVisible);
}

void FMemoryStorageScene::SetViewLocation(const FVector& Position)
{
    SetOriginalAtticVisible(FMath::Abs(Position.Z-StorageOrigin.Z)<1500.);
}

bool FMemoryStorageScene::Build(UWorld* World, bool bForTutorial)
{
    if (!IsInGameThread() || !IsValid(World) || !World->PersistentLevel || World->bIsTearingDown) return false;
    if (IsBuilt() && SceneActor->GetWorld() == World && bTutorialLayout==bForTutorial) return true;
    Reset();
    bTutorialLayout=bForTutorial;
    const FVector LayoutChestPoint=bForTutorial?FVector(231,99,0) : ::ChestPoint;
    const FVector LayoutTablePoint=bForTutorial?FVector(306,-131,0) : ::TablePoint;

    auto* Cube = LoadStorageAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Cube) return false;
    FActorSpawnParameters Params;
    Params.ObjectFlags |= RF_Transient;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Params.OverrideLevel = World->PersistentLevel;
    AActor* Actor = World->SpawnActor<AActor>(StorageOrigin, FRotator::ZeroRotator, Params);
    if (!Actor) return false;
    SceneActor = Actor;
    Actor->Tags.Add(TEXT("MemoryNarrativeStorage"));
    Actor->SetActorTickEnabled(false);
    Actor->SetCanBeDamaged(false);

    auto* Root = NewObject<USceneComponent>(Actor, TEXT("StorageRoot"), RF_Transient);
    Actor->SetRootComponent(Root);
    Actor->AddInstanceComponent(Root);
    Root->SetMobility(EComponentMobility::Static);
    Root->SetWorldLocation(StorageOrigin);
    Root->RegisterComponent();
    FStorageBuilder Room(Actor, Root, Cube);

    auto* Floor = LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("PolyHaven/wood_floor/Materials/M_PH_wood_floor_Surface.M_PH_wood_floor_Surface"));
    auto* Plaster = LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("Materials/M_WJY_Plaster.M_WJY_Plaster"));
    auto* Wood = LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("Materials/M_WJY_Wood.M_WJY_Wood"));
    auto* DarkWood = LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("Materials/M_WJY_WoodDark.M_WJY_WoodDark"));
    auto* PaleWood = LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("Materials/M_WJY_WoodLight.M_WJY_WoodLight"));
    auto* Paper = LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("Materials/M_WJY_Paper.M_WJY_Paper"));
    auto* Red = LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("Materials/M_WJY_Red.M_WJY_Red"));
    auto* InkMaterial = LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("Materials/M_WJY_Ink.M_WJY_Ink"));
    auto* BrassMaterial = LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("Materials/M_WJY_Brass.M_WJY_Brass"));
    auto* Cloth = LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("Materials/M_WJY_Cloth.M_WJY_Cloth"));
    auto* Glass = LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("Architecture/Materials/M_WJY_WindowGlass.M_WJY_WindowGlass"));
    auto* Glow = LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("Materials/M_WJY_Glow.M_WJY_Glow"));
    auto* Photo = LoadStorageAsset<UMaterialInterface>(FJH_PROPS TEXT("old_photo/old_photo/Materials/old_photo_front.old_photo_front"));

    const bool bAuthoredAttic=!bForTutorial && BuildAuthoredAttic(Room,AtticFrontWalls);
    if(!bAuthoredAttic)
    {
    // Enclosed 8.8 × 6.5 m room. Wall segments leave a real aperture behind the sash.
    Room.Block(TEXT("StorageFloor"), FVector(0, 0, -12), FVector(906, 676, 24), Floor, true);
    Room.Block(TEXT("StorageCeiling"), FVector(0, 0, 310), FVector(902, 674, 20), Plaster, true);
    Room.Block(TEXT("StorageWestWall"), FVector(-446, 0, 150), FVector(12, 674, 300), Plaster, true);
    Room.Block(TEXT("StorageNorthWall"), FVector(0, 331, 150), FVector(892, 12, 300), Plaster, true);
    Room.Block(TEXT("StorageSouthLeft"), FVector(-374,-331,150),FVector(144,12,300),Plaster,true);
    Room.Block(TEXT("StorageSouthRight"), FVector(128,-331,150),FVector(636,12,300),Plaster,true);
    Room.Block(TEXT("StorageSouthDoorHead"), FVector(-246,-331,260),FVector(112,12,80),Plaster,true);
    DoorBarrier=Room.Barrier(TEXT("StorageHubDoorBarrier"),FVector(-246,-329,107),FVector(105,14,214));
    Room.Block(TEXT("StorageEastLeft"), FVector(446, -184.5, 150), FVector(12, 305, 300), Plaster, true);
    Room.Block(TEXT("StorageEastRight"), FVector(446, 244.5, 150), FVector(12, 185, 300), Plaster, true);
    Room.Block(TEXT("StorageWindowBelow"), FVector(446, 60, 55), FVector(12, 184, 110), Plaster, true);
    Room.Block(TEXT("StorageWindowAbove"), FVector(446, 60, 273), FVector(12, 184, 54), Plaster, true);
    Room.Barrier(TEXT("StorageWindowBarrier"), FVector(446, 60, 178), FVector(5, 184, 136));
    if (Glass) Room.Block(TEXT("StorageGlass"), FVector(449, 60, 178), FVector(.9, 182, 135), Glass);
    Room.Block(TEXT("StorageWindowReveal"), FVector(482, 60, 177), FVector(8, 195, 147), Plaster);
    if (auto* WindowLight = MakeFrostedWindowMaterial(Actor, Glow))
    {
        auto* Plate = Room.Block(TEXT("StorageWindowDiffuseDaylight"), FVector(475, 60, 177), FVector(1, 190, 143), WindowLight);
        Plate->SetCastShadow(false);
    }
    Room.Block(TEXT("StorageWindowSill"), FVector(433, 60, 109), FVector(31, 206, 7), Wood);
    Room.Block(TEXT("StorageWindowHead"), FVector(438, 60, 249), FVector(15, 192, 8), Wood);
    for (double Side : {-32., 152.})
        Room.Block(TEXT("StorageWindowJamb"), FVector(438, Side, 178), FVector(15, 8, 139), Wood);
    for (double Y : {14., 60., 106.})
        Room.Block(TEXT("StorageWindowMullion"), FVector(443, Y, 179), FVector(8, 4.5, 136), PaleWood);
    Room.Block(TEXT("StorageWindowMeetingRail"), FVector(442, 60, 175), FVector(10, 185, 5), PaleWood);

    for (double X : {-436., 436.})
        Room.Block(TEXT("StorageSideSkirting"), FVector(X, 0, 9), FVector(8, 650, 18), DarkWood);
    for (double Y : {-321., 321.})
        Room.Block(TEXT("StorageEndSkirting"), FVector(0, Y, 9), FVector(872, 8, 18), DarkWood);
    for (double X : {-307., 0., 307.})
        Room.Block(TEXT("StorageCeilingJoist"), FVector(X, 0, 286), FVector(17, 651, 28), DarkWood);

    }
    else
    {
        DoorBarrier=Room.Barrier(TEXT("StorageHubDoorBarrier"),FVector(-246,-329,107),FVector(105,14,214));
    }

    if(bForTutorial)
    {
        // A sealed old door is part of the setting; the chest leads to the memories.
        DoorParts.Add(Room.Block(TEXT("StorageDoorSlab"), FVector(-246, -321, 106), FVector(101, 7, 212), Wood));
        for (double X : {-301., -191.})
            Room.Block(TEXT("StorageDoorJamb"), FVector(X, -317, 111), FVector(9, 14, 222), DarkWood);
        Room.Block(TEXT("StorageDoorHead"), FVector(-246, -317, 220), FVector(117, 14, 10), DarkWood);
        for (double Z : {61., 152.})
            DoorParts.Add(Room.Block(TEXT("StorageDoorPanel"), FVector(-246, -316, Z), FVector(75, 3, 68), DarkWood));
        DoorParts.Add(Room.Block(TEXT("StorageDoorPull"), FVector(-211, -311, 97), FVector(5, 8, 18), BrassMaterial));
        for(const auto& Part:DoorParts)if(Part.IsValid()){Part->SetMobility(EComponentMobility::Movable);DoorHomes.Add(Part->GetRelativeTransform());}

        auto* Shelf = LoadStorageAsset<UStaticMesh>(WJY_LIFE TEXT("Refined/wooden_bookshelf_worn/wooden_bookshelf_worn_2k.wooden_bookshelf_worn_2k"));
        auto* Cabinet = LoadStorageAsset<UStaticMesh>(WJY_LIFE TEXT("Refined/vintage_cabinet_01/vintage_cabinet_01_2k.vintage_cabinet_01_2k"));
        auto* LowCabinet = LoadStorageAsset<UStaticMesh>(WJY_LIFE TEXT("Refined/painted_wooden_cabinet/painted_wooden_cabinet_2k.painted_wooden_cabinet_2k"));
        auto* Table = LoadStorageAsset<UStaticMesh>(WJY_LIFE TEXT("Refined/WoodenTable_03/WoodenTable_03_2k.WoodenTable_03_2k"));
        auto* Frame = LoadStorageAsset<UStaticMesh>(WJY_LIFE TEXT("Refined/standing_picture_frame_01/standing_picture_frame_01_2k.standing_picture_frame_01_2k"));
        auto* Lantern = LoadStorageAsset<UStaticMesh>(WJY_OLD TEXT("PolyHaven/Lantern_01/Meshes/SM_PH_Lantern_01.SM_PH_Lantern_01"));
        auto* Crate = LoadStorageAsset<UStaticMesh>(WJY_WEST TEXT("SM_Crate_02a.SM_Crate_02a"));
        auto* Bench = LoadStorageAsset<UStaticMesh>(WJY_WEST TEXT("SM_Bench_01a.SM_Bench_01a"));
        auto* Rug = LoadStorageAsset<UStaticMesh>(WJY_WEST TEXT("SM_Rugs_02b.SM_Rugs_02b"));
        auto* Basket = LoadStorageAsset<UStaticMesh>(WJY_OLD TEXT("PolyHaven/wicker_basket_01/Meshes/SM_PH_wicker_basket_01.SM_PH_wicker_basket_01"));
        auto* Book = LoadStorageAsset<UStaticMesh>(WJY_OLD TEXT("PolyHaven/book_encyclopedia_set_01/Meshes/SM_PH_book_encyclopedia_set_01_book_encyclopedia_set_01_book06.SM_PH_book_encyclopedia_set_01_book_encyclopedia_set_01_book06"));
        auto* Recorder = LoadStorageAsset<UStaticMesh>(WJY_LIFE TEXT("Online/portable_cassette_player/portable_cassette_player_1k.portable_cassette_player_1k"));

        const FVector CupboardFoot=bForTutorial?FVector(-381,-85,0):FVector(-150,0,0);
        const auto Cupboard = Room.Prop(TEXT("StorageLowCabinet"), LowCabinet, CupboardFoot, 111, FRotator(0, 90, 0), true);
        Room.Prop(TEXT("StorageLantern"), Lantern, CupboardFoot+FVector(4,37,Cupboard.Top(112)), 16);
        Room.Prop(TEXT("StorageCabinetPhotograph"), Frame, CupboardFoot+FVector(7,-20,Cupboard.Top(112)), 24, FRotator(0, 90, 0));
        if(!bAuthoredAttic)
        {
        Room.Prop(TEXT("StorageBackCabinet"), Cabinet, FVector(-142, 283, 0), 169, FRotator(0, 180, 0), true);
        Room.Prop(TEXT("StorageShelf"), Shelf, FVector(-390, 126, 0), 125, FRotator(0, 90, 0), true);
        Room.Prop(TEXT("StorageBench"), Bench, FVector(-38, -280, 0), 160, FRotator(0, 180, 0), true);
        Room.Prop(TEXT("StorageFloorRug"), Rug, FVector(-35, -14, .2), 284, FRotator(0, 69, 0));
        Room.Prop(TEXT("StorageBasket"), Basket, FVector(-311, 247, 0), 59, FRotator(0, -14, 0), true);

        const auto PackingCrate = Room.Prop(TEXT("StoragePackingCrate"), Crate, FVector(339, 269, 0), 92, FRotator(0, 8, 0), true);
        Room.Prop(TEXT("StorageFloorCrate"), Crate, FVector(111, 274, 0), 88, FRotator(0, -9, 0), true);
        Room.Prop(TEXT("StorageCrateBooks"), Book, FVector(332, 272, PackingCrate.Top(51) + .3), 31, FRotator(0, 23, 0));
        auto PaperBox = [&](const FVector& Foot, const FVector& Size, bool bBlocks)
        {
            Room.Block(TEXT("StoragePaperBox"), Foot + FVector(0, 0, Size.Z * .5), Size, Paper, bBlocks);
            Room.Block(TEXT("StoragePaperBoxLid"), Foot + FVector(0, 0, Size.Z - 1),
                FVector(Size.X + 2.5, Size.Y + 2.5, 6), PaleWood);
            Room.Block(TEXT("StoragePaperBoxTape"), Foot + FVector(0, 0, Size.Z + 2.1),
                FVector(Size.X + 2, 6.5, .2), Cloth);
            Room.Block(TEXT("StoragePaperBoxLabel"), Foot + FVector(-Size.X * .5 - .1, 2, Size.Z * .58),
                FVector(.2, 18, 8), Paper);
        };
        PaperBox(FVector(347, -270, 0), FVector(69, 61, 47), true);
        PaperBox(FVector(345, -267, 49), FVector(51, 43, 36), false);
        PaperBox(FVector(96, 225, 0), FVector(45, 45, 33), true);
        PaperBox(FVector(-304, 187, 0), FVector(49, 39, 34), true);
        Room.Prop(TEXT("StorageShelfBooks"), Book, FVector(-376, 134, 56), 28, FRotator(0, 80, 0));

        }

        // The story chest has a fixed collider, so changing its appearance never moves the player.
        auto* Closed = LoadStorageAsset<UStaticMesh>(WJY_WEST TEXT("SM_Chest_05c.SM_Chest_05c"));
        auto* Body = LoadStorageAsset<UStaticMesh>(WJY_WEST TEXT("SM_Chest_05a.SM_Chest_05a"));
        auto* Lid = LoadStorageAsset<UStaticMesh>(WJY_WEST TEXT("SM_Chest_05b.SM_Chest_05b"));
        const auto ClosedProp = Room.Prop(TEXT("StorageStoryChestClosed"), Closed, LayoutChestPoint, 136, FRotator::ZeroRotator, true);
        ClosedChest.Add(ClosedProp.Component);
        const auto OpenProp = Room.Prop(TEXT("StorageStoryChestOpen"), Body, LayoutChestPoint, 136);
        OpenChest.Add(OpenProp.Component);
        OpenChest.Add(Room.Prop(TEXT("StorageStoryChestLid"), Lid,
            LayoutChestPoint + FVector(39, 0, OpenProp.Top(77) - 1.5), 132, FRotator(-73, 0, 0)).Component);
        if (!ClosedProp.Component || !OpenProp.Component)
        {
            Reset();
            return false;
        }
        const FVector ChestAlbum = LayoutChestPoint + FVector(-6, 0, OpenProp.Top(77) - 16);
        auto* AtticAlbum=LoadStorageAsset<UStaticMesh>(TEXT("/Game/SYXcomponent/Grandpas_Attic/Meshes/Props/Binder_1.Binder_1"));
        // Use the actual visible target after scaling the meshes and changing the chest state.
        StoryFocus = StorageOrigin + FVector(LayoutChestPoint.X, LayoutChestPoint.Y, ClosedProp.Top(75) - 6);
        // The visible album is the interaction, not an invisible point inside a
        // closed chest. Its exact mesh bounds drive the focus/line-of-sight target.
        if(AtticAlbum)
        {
            const auto EntryAlbum=Room.Prop(TEXT("SYXStorageEntryAlbum"),AtticAlbum,
                LayoutChestPoint+FVector(-6,0,ClosedProp.Top(75)+1),43,FRotator(0,-12,0));
            if(EntryAlbum.Component){StoryFocus=StorageOrigin+EntryAlbum.Bounds.GetCenter();EntryAlbumMesh=EntryAlbum.Component;}
        }

        ChestAlbumFocus = StorageOrigin + ChestAlbum + FVector(0, 0, 3.3);
        OpenChest.Add(Room.Block(TEXT("StorageChestLining"), ChestAlbum - FVector(0, 0, 2), FVector(53, 80, 4), Cloth));
        if(AtticAlbum)
        {
            const auto InsideAlbum=Room.Prop(TEXT("SYXStorageChestAlbum"),AtticAlbum,ChestAlbum,43);
            OpenChest.Add(InsideAlbum.Component);
            if(InsideAlbum.Component)ChestAlbumFocus=StorageOrigin+InsideAlbum.Bounds.GetCenter();
        }
        else
        {
        OpenChest.Add(Room.Block(TEXT("StorageChestAlbum"), ChestAlbum + FVector(0, 0, 1.5), FVector(30, 43, 3), DarkWood));
        OpenChest.Add(Room.Block(TEXT("StorageChestAlbumLabel"), ChestAlbum + FVector(0, 0, 3.1), FVector(13, 19, .3), Photo ? Photo : Paper));
        }

        // Fixed ending artifacts, distinct from random collectible actors and their counters.
        const auto StoryTable = Room.Prop(TEXT("StorageStoryTable"), Table, LayoutTablePoint, 143, FRotator(0, 90, 0), true);
        const double Top = StoryTable.Top(89);
        if (!StoryTable.Component)
        {
            // Preserve the ending display and its interaction position if optional table art is missing.
            Room.Block(TEXT("StorageStoryTableFallbackTop"), FVector(LayoutTablePoint.X, LayoutTablePoint.Y, 86), FVector(64, 143, 6), Wood, true);
            for (double X : {LayoutTablePoint.X - 24, LayoutTablePoint.X + 24})
                for (double Y : {LayoutTablePoint.Y - 59, LayoutTablePoint.Y + 59})
                    Room.Block(TEXT("StorageStoryTableFallbackLeg"), FVector(X, Y, 43), FVector(6, 6, 86), DarkWood, true);
        }
        Room.Prop(TEXT("StorageTablePhotograph"), Frame, FVector(148, -80, Top + .2), 18, FRotator(0, -90, 0));
        const FVector AlbumAt(AlbumPoint.X, AlbumPoint.Y, Top);
        EndingAlbumFocus = StorageOrigin + AlbumAt + FVector(0, 0, 3.3);
        if(AtticAlbum)
        {
            const auto FamilyAlbum=Room.Prop(TEXT("SYXStorageFamilyAlbum"),AtticAlbum,AlbumAt,52,FRotator(0,90,0));
            EndingDisplay.Add(FamilyAlbum.Component);
            if(FamilyAlbum.Component)EndingAlbumFocus=StorageOrigin+FamilyAlbum.Bounds.GetCenter();
        }
        else
        {
        EndingDisplay.Add(Room.Block(TEXT("StorageEndingAlbumCover"), AlbumAt + FVector(0, 0, 1), FVector(34, 59, 2), DarkWood));
        EndingDisplay.Add(Room.Block(TEXT("StorageEndingAlbumSpine"), AlbumAt + FVector(0, 0, 2.3), FVector(34, 3.5, 3), Red));
        for (double Y : {-14.3, 14.3})
            EndingDisplay.Add(Room.Block(TEXT("StorageEndingAlbumPage"), AlbumAt + FVector(0, Y, 2.55), FVector(31, 25, 1.15), Paper));
        for (const FVector& Offset : {FVector(0, -14.3, 3.22), FVector(-6.7, 14.3, 3.22), FVector(7.1, 14.3, 3.22)})
            EndingDisplay.Add(Room.Block(TEXT("StorageMountedPhotograph"), AlbumAt + Offset, FVector(12.2, 17.5, .22), Photo ? Photo : Paper));

        }

        const FVector RecordAt(RecordPoint.X, RecordPoint.Y, Top);
        MedicalRecordFocus = StorageOrigin + RecordAt + FVector(0, 0, 1.5);
        EndingDisplay.Add(Room.Block(TEXT("StorageMedicalFolder"), RecordAt + FVector(0, 0, .58), FVector(25, 23, 1.12), PaleWood));
        EndingDisplay.Add(Room.Block(TEXT("StorageMedicalSheet"), RecordAt + FVector(0, 0, 1.25), FVector(22, 19, .35), Paper));
        EndingDisplay.Add(Room.Block(TEXT("StorageMedicalHeader"), RecordAt + FVector(-7.7, 0, 1.48), FVector(1.1, 14, .13), InkMaterial));
        for (int32 Line = 0; Line < 4; ++Line)
            EndingDisplay.Add(Room.Block(TEXT("StorageMedicalLine"), RecordAt + FVector(-3.5 + 2.65 * Line, -.9, 1.48), FVector(.45, 12.8 - .7 * Line, .13), InkMaterial));
        EndingDisplay.Add(Room.Block(TEXT("StorageMedicalSeal"), RecordAt + FVector(7.3, 5, 1.51), FVector(2.8, 3.8, .15), Red));
        const FVector RecorderFoot(RecorderPoint.X, RecorderPoint.Y, Top + .1);
        const auto EndingRecorder = Room.Prop(TEXT("StorageFamilyRecorder"), Recorder,
            RecorderFoot, 20, FRotator(0, -13, 0));
        EndingDisplay.Add(EndingRecorder.Component);
        RecorderFocus = StorageOrigin + (EndingRecorder.Component ? EndingRecorder.Bounds.GetCenter() : RecorderFoot);
    }

    // The authored attic only adds the console table and three era albums.
    auto* HubTableMesh=LoadStorageAsset<UStaticMesh>(WJY_OLD TEXT("PolyHaven/chinese_console_table/Meshes/SM_PH_chinese_console_table.SM_PH_chinese_console_table"));
    const auto HubTable=Room.Prop(TEXT("StorageEraAlbumConsole"),HubTableMesh,FVector(0,170,0),163,FRotator::ZeroRotator,true);
    const double HubTop=HubTable.Top(64);
    auto* Blue=LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("Materials/M_WJY_FadedBlue.M_WJY_FadedBlue"));
    const UMaterialInterface* EraCovers[3]={Red,Wood,Blue};
    const TCHAR* const AlbumAssets[] = {
        TEXT("/Game/WJYcomponent/Narrative/EraAlbums/DA_Album_Childhood.DA_Album_Childhood"),
        TEXT("/Game/WJYcomponent/Narrative/EraAlbums/DA_Album_Youth.DA_Album_Youth"),
        TEXT("/Game/WJYcomponent/Narrative/EraAlbums/DA_Album_LaterLife.DA_Album_LaterLife")
    };

    for(int32 Era=0;Era<UE_ARRAY_COUNT(AlbumAssets);++Era)
    {
        const FVector At(-55+55*Era,169,HubTop+2);
        UStaticMeshComponent* Cover=nullptr;
        double CoverTop=At.Z+2;
        const auto* Definition = LoadStorageAsset<UMemoryEraAlbum>(AlbumAssets[Era]);
        if (Definition && Definition->AlbumMesh)
        {
            const auto Album=Room.Prop(TEXT("SYXStorageEraAlbum"),Definition->AlbumMesh,At-FVector(0,0,2),36);
            Cover=Album.Component;EraAlbumTargets[Era]=StorageOrigin+Album.Bounds.GetCenter();
            CoverTop=Album.Top(CoverTop);
            if (Cover && Definition->CoverMaterial)
            {
                Cover->CreateDynamicMaterialInstance(0, Definition->CoverMaterial);
            }
        }
        else
        {
            Cover=Room.Block(TEXT("StorageEraAlbum"),At,FVector(36,45,4),const_cast<UMaterialInterface*>(EraCovers[Era]));
            EraAlbumTargets[Era]=StorageOrigin+At+FVector(0,0,2);
            Room.Block(TEXT("StorageEraAlbumPortrait"),At+FVector(0,0,2.12),FVector(21,27,.25),Photo?Photo:Paper);
        }
        EraAlbums.Add(Cover);
        auto* Label=Room.Create<UWidgetComponent>(TEXT("StorageEraAlbumTitle"));
        Label->SetRelativeLocation(FVector(At.X,156,CoverTop+22));
        Label->SetRelativeRotation(FRotator(14,-90,0));
        ConfigureStorageLabel(Label,FVector2D(640,144),.090f);Label->SetTwoSided(false);
        Label->RegisterComponent();EraAlbumLabels.Add(Label);
    }
    if(bForTutorial)
    {
        const FVector DrawerPull(-112,0,65);
        DrawerFocus=StorageOrigin+DrawerPull;AdoptionFocus=StorageOrigin+FVector(-83,-26,76);
        DrawerParts.Add(Room.Block(TEXT("StorageThreeKeyDrawer"),FVector(-117,0,69),FVector(5,86,27),DarkWood));
        DrawerParts.Add(Room.Block(TEXT("StorageDrawerPull"),DrawerPull,FVector(6,25,4),BrassMaterial));
        auto* Sphere=LoadStorageAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
        for(int32 Lock=0;Lock<3;++Lock)
        {
            const FVector At(-112,-24+24*Lock,77);
            LockLights.Add(Room.Visual(TEXT("StorageKeyholeLight"),Sphere,At,FVector(.025,.08,.08),FRotator::ZeroRotator,InkMaterial));
            Room.Block(TEXT("StorageKeyholeSlot"),At+FVector(1.8,0,-.5),FVector(.5,1.5,5),BrassMaterial);
        }
        DrawerParts.Add(Room.Block(TEXT("StorageDrawerOpenTray"),FVector(-89,0,72),FVector(58,90,4),PaleWood));
        DrawerParts.Last()->SetHiddenInGame(true);
        // Pet adoption record is a distinct page and interact target, not a random collectible.
        AdoptionParts.Add(Room.Block(TEXT("StorageAdoptionSheet"),FVector(-84,-27,75.0),FVector(27,22,.5),Paper));
        AdoptionParts.Add(Room.Block(TEXT("StorageAdoptionHeader"),FVector(-93,-27,75.4),FVector(1.2,16,.15),InkMaterial));
        for(int32 Line=0;Line<3;++Line)AdoptionParts.Add(Room.Block(TEXT("StorageAdoptionLine"),FVector(-89+4*Line,-29,75.4),FVector(.5,13,.15),InkMaterial));
        AdoptionParts.Add(Room.Block(TEXT("StorageAdoptionPawPad"),FVector(-74,-20,75.45),FVector(4,3,.15),Red));
        SetVisible(AdoptionParts,false);
        RecordHome=MedicalRecordFocus;RecorderHome=RecorderFocus;
        for(const auto& Ref:EndingDisplay)if(auto* Component=Ref.Get())
            if(Component->GetName().Contains(TEXT("Medical")) || Component->GetName().Contains(TEXT("FamilyRecorder")))
            {Component->SetMobility(EComponentMobility::Movable);StoryHomes.Add(Ref,Component->GetRelativeTransform());}
        // Small enclosed vestibule behind the door. It is outside every hub walking route.
        Room.Block(TEXT("StorageReunionFloor"),FVector(-246,-499,-12),FVector(350,348,24),Floor,true);
        Room.Block(TEXT("StorageReunionCeiling"),FVector(-246,-499,252),FVector(350,348,14),Plaster,true);
        Room.Block(TEXT("StorageReunionLeftWall"),FVector(-421,-499,121),FVector(12,348,242),Plaster,true);
        Room.Block(TEXT("StorageReunionRightWall"),FVector(-71,-499,121),FVector(12,348,242),Plaster,true);
        Room.Block(TEXT("StorageReunionBackWall"),FVector(-246,-673,121),FVector(350,12,242),Plaster,true);
        auto AddFamily=[&](const FVector& Feet,float Height,UMaterialInterface* Clothes)
        {
            // Soft toy-like carved silhouettes: no false assertion that these are authored realistic people.
            auto Figure=[&](const TCHAR* Name,const FVector& Offset,const FVector& Size,UMaterialInterface* Material)
            {auto* Part=Room.Visual(Name,Sphere,Feet+Offset,Size*.01,FRotator::ZeroRotator,Material);FamilyParts.Add(Part);};
            Figure(TEXT("StorageFamilyHead"),FVector(0,0,Height*.91),FVector(Height*.15,Height*.14,Height*.18),PaleWood);
            Figure(TEXT("StorageFamilyHair"),FVector(0,-3,Height*.955),FVector(Height*.16,Height*.13,Height*.13),DarkWood);
            Figure(TEXT("StorageFamilyTorso"),FVector(0,0,Height*.64),FVector(Height*.23,Height*.14,Height*.40),Clothes);
            Figure(TEXT("StorageFamilyLegLeft"),FVector(-Height*.065,0,Height*.24),FVector(Height*.095,Height*.10,Height*.48),DarkWood);
            Figure(TEXT("StorageFamilyLegRight"),FVector(Height*.065,0,Height*.24),FVector(Height*.095,Height*.10,Height*.48),DarkWood);
            Figure(TEXT("StorageFamilyArmLeft"),FVector(-Height*.15,Height*.015,Height*.57),FVector(Height*.07,Height*.095,Height*.39),Clothes);
            Figure(TEXT("StorageFamilyArmRight"),FVector(Height*.15,Height*.015,Height*.57),FVector(Height*.07,Height*.095,Height*.39),Clothes);
            Figure(TEXT("StorageFamilyHand"),FVector(Height*.16,Height*.07,Height*.40),FVector(Height*.06,Height*.07,Height*.08),PaleWood);
        };
        AddFamily(FVector(-292,-518,0),163,Blue?Blue:Cloth);AddFamily(FVector(-187,-474,0),118,Red);
        // The grandchild holds a four-petal paper pinwheel toward the open doorway.
        FamilyParts.Add(Room.Block(TEXT("StorageFamilyWindmillStick"),FVector(-165,-447,76),FVector(1.7,1.7,55),PaleWood));
        for(int32 Petal=0;Petal<4;++Petal)
        {
            const float Angle=45+90*Petal;const FVector Offset=FRotator(0,0,Angle).RotateVector(FVector(0,9,0));
            FamilyParts.Add(Room.Block(TEXT("StorageFamilyPaperWindmill"),FVector(-165,-445,105)+Offset,FVector(.7,13,10),Petal%2?Paper:Red,false,FRotator(0,0,Angle)));
        }
        auto* ReunionLight=Room.Create<UPointLightComponent>(TEXT("StorageReunionWarmth"));ReunionLight->SetMobility(EComponentMobility::Movable);
        ReunionLight->SetRelativeLocation(FVector(-246,-431,205));ReunionLight->SetIntensityUnits(ELightUnits::Lumens);ReunionLight->SetIntensity(1650);ReunionLight->SetAttenuationRadius(570);ReunionLight->SetLightColor(FLinearColor(1,.72f,.43f),false);ReunionLight->SetSourceRadius(32);ReunionLight->SetCastShadows(false);ReunionLight->RegisterComponent();ReunionLight->SetVisibility(false);FamilyLight=ReunionLight;
        SetVisible(FamilyParts,false);UpdateHubPresentation(1,{0,0,0});
    }

    if(bAuthoredAttic && LoadOriginalAttic(*World))
    {
        if (const AActor* Box = JournalBox.Get())
        {
            const FBox Bounds = Box->GetComponentsBoundingBox(true);
            auto* Label = Room.Create<UWidgetComponent>(TEXT("StorageJournalTitle"));
            const FVector Center = Bounds.GetCenter();
            Label->SetWorldLocation(FVector(Center.X, Center.Y, Bounds.Max.Z + 22.));
            Label->SetWorldRotation(FRotator(14, -90, 0));
            ConfigureStorageLabel(Label, FVector2D(640,144), .090f);
            Label->RegisterComponent();
            JournalLabel = Label;
            RefreshLanguage();
        }
        TArray<UStaticMeshComponent*> Parts;
        Actor->GetComponents(Parts);
        int32 SupplementalProps=0;
        for(auto* Part:Parts)
        {
            if(Part->GetName().StartsWith(TEXT("SYXAttic_")))Part->SetHiddenInGame(true);
            if(!Part->bHiddenInGame && Part->IsVisible() && !Part->IsA<UInstancedStaticMeshComponent>())++SupplementalProps;
        }
        UE_LOG(LogTemp,Display,TEXT("SYX_ATTIC_SUPPLEMENTAL_PROPS visible_meshes=%d"),SupplementalProps);
    }
    else
    {
        Room.WindowLight(bAuthoredAttic?FVector(0,303,188):FVector(421,53,225),
            bAuthoredAttic?FVector(0,30,30):FVector(193,-5,22));
        Room.Point(TEXT("StorageWindowBounce"), bAuthoredAttic?FVector(0,300,200):FVector(375,55,210),
            FLinearColor(.88f,.93f,1),1250,710,false);
        Room.Point(TEXT("StorageSoftFill"),FVector(-236,-148,229),FLinearColor(1,.92f,.83f),1080,740,false);
        Room.Point(TEXT("StorageTableLamp"),FVector(187,-199,201),FLinearColor(1,.69f,.42f),275,430,false);
        Room.Exposure();
    }

    SetEndingPresentation(false);
    UE_LOG(LogTemp, Display, TEXT("MEMORY_STORAGE_BUILT floor_z=%.0f chest=%s ending_album=%s"),
        StorageOrigin.Z, *GetStoryTarget().ToCompactString(), *GetEndingTarget().ToCompactString());
    return true;
}

void FMemoryStorageScene::Reset()
{
    if (!IsInGameThread()) return;
    if(auto* Stream=OriginalAttic.Get())
    {
        SetOriginalAtticVisible(false);
        Stream->SetIsRequestingUnloadAndRemoval(true);
    }
    JournalLabel.Reset();
    OriginalAttic.Reset();JournalBox.Reset();OriginalFrontWalls.Reset();MainEnvironment.Reset();MainPostProcess.Reset();
    bOriginalAtticVisible=false;
    if (auto* Actor = SceneActor.Get())
    {
        UWorld* World = Actor->GetWorld();
        if (World && !World->bIsTearingDown && !Actor->IsActorBeingDestroyed()) Actor->Destroy();
    }
    SceneActor.Reset();
    EraAlbums.Reset();LockLights.Reset();DrawerParts.Reset();AdoptionParts.Reset();FamilyParts.Reset();DoorParts.Reset();DoorHomes.Reset();StoryHomes.Reset();
    AtticFrontWalls.Reset();DoorBarrier.Reset();EraAlbumLabels.Reset();FamilyLight.Reset();Scarf.Reset();bDrawerOpen=false;
    EntryAlbumMesh.Reset();ClosedChest.Reset();
    OpenChest.Reset();
    EndingDisplay.Reset();
    StoryFocus = ChestAlbumFocus = EndingAlbumFocus = MedicalRecordFocus = RecorderFocus = FVector::ZeroVector;
}

bool FMemoryStorageScene::IsBuilt() const { return SceneActor.IsValid(); }
FVector FMemoryStorageScene::GetSpawnLocation() const { return StorageOrigin + (bTutorialLayout?FVector(-292,-206,105):SpawnPoint); }
FRotator FMemoryStorageScene::GetSpawnRotation() const
{
    if(bTutorialLayout)return FVector(523,305,0).Rotation();
    return (FVector(ChestPoint.X, ChestPoint.Y, SpawnPoint.Z) - SpawnPoint).Rotation();
}
FRotator FMemoryStorageScene::GetEndingSpawnRotation() const
{
    return (FVector(AlbumPoint.X, AlbumPoint.Y, SpawnPoint.Z) - SpawnPoint).Rotation();
}
FVector FMemoryStorageScene::GetMenuLocation() const { return StorageOrigin + MenuEye; }
FRotator FMemoryStorageScene::GetMenuRotation() const { return (MenuAim - MenuEye).Rotation(); }
FVector FMemoryStorageScene::GetStoryTarget() const { return IsBuilt() ? StoryFocus : StorageOrigin + ChestPoint + FVector(0, 0, 75); }
FVector FMemoryStorageScene::GetChestAlbumTarget() const { return IsBuilt() ? ChestAlbumFocus : StorageOrigin + ChestPoint + FVector(-6, 0, 64); }
FVector FMemoryStorageScene::GetEndingTarget() const { return IsBuilt() ? EndingAlbumFocus : StorageOrigin + AlbumPoint; }
FVector FMemoryStorageScene::GetMedicalRecordTarget() const { return IsBuilt() ? MedicalRecordFocus : StorageOrigin + RecordPoint; }
FVector FMemoryStorageScene::GetRecorderTarget() const { return IsBuilt() ? RecorderFocus : StorageOrigin + RecorderPoint; }

void FMemoryStorageScene::SetChestOpen(bool bOpen)
{
    if (!IsInGameThread()) return;
    SetVisible(ClosedChest, !bOpen);
    if(EntryAlbumMesh.IsValid())EntryAlbumMesh->SetHiddenInGame(bOpen);
    SetVisible(OpenChest, bOpen);
}

void FMemoryStorageScene::SetEndingPresentation(bool bEnding)
{
    if (!IsInGameThread()) return;
    SetChestOpen(bEnding);
    SetVisible(EndingDisplay, bEnding);
}

bool FMemoryStorageScene::IsLookingAtJournalBox(const FVector& Eye, const FVector& RayEnd) const
{
    const AActor* Box = JournalBox.Get();
    if (!bOriginalAtticVisible || !Box || Box->IsHidden()) return false;
    const FBox Bounds = Box->GetComponentsBoundingBox(true);
    return Bounds.IsValid && FMath::LineBoxIntersection(Bounds, Eye, RayEnd, RayEnd - Eye);
}

FVector FMemoryStorageScene::GetEraAlbumTarget(int32 Era) const {return EraAlbumTargets[FMath::Clamp(Era,1,3)-1];}
FVector FMemoryStorageScene::GetHubDrawerTarget() const {return DrawerFocus;}
FVector FMemoryStorageScene::GetAdoptionTarget() const {return AdoptionFocus;}
void FMemoryStorageScene::UpdateHubPresentation(int32 Unlocked,const TArray<int32>& Keys)
{
    if(!IsInGameThread())return;
    RefreshLanguage();
    auto* Off=LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("Materials/M_WJY_Ink.M_WJY_Ink"));
    auto* On=LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("Materials/M_WJY_Glow.M_WJY_Glow"));
    auto* Locked=LoadStorageAsset<UMaterialInterface>(WJY_OLD TEXT("Materials/M_WJY_WoodDark.M_WJY_WoodDark"));
    for(int32 I=0;I<LockLights.Num();++I)if(LockLights[I].IsValid())LockLights[I]->SetMaterial(0,Keys.IsValidIndex(I) && Keys[I]>=3?On:Off);
    for(int32 I=0;I<EraAlbums.Num();++I)if(EraAlbums[I].IsValid())
    {
        const TCHAR* Paths[]={WJY_OLD TEXT("Materials/M_WJY_Red.M_WJY_Red"),WJY_OLD TEXT("Materials/M_WJY_Wood.M_WJY_Wood"),WJY_OLD TEXT("Materials/M_WJY_FadedBlue.M_WJY_FadedBlue")};
        if(EraAlbums[I]->GetName().StartsWith(TEXT("SYX")))
        {
            if(auto* CoverMaterial=Cast<UMaterialInstanceDynamic>(EraAlbums[I]->GetMaterial(0)))
                CoverMaterial->SetScalarParameterValue(TEXT("AlbumLocked"),I<Unlocked?0.f:1.f);
        }
        else
            EraAlbums[I]->SetMaterial(0,I<Unlocked?LoadStorageAsset<UMaterialInterface>(Paths[I]):Locked);
    }
}
void FMemoryStorageScene::RefreshLanguage()
{
    SetAlbumTitle(JournalLabel.Get(), FText::FromString(MemoryLocalization::IsEnglish() ? TEXT("Journal") : TEXT("图鉴")));
    if(!IsInGameThread())return;
    constexpr const TCHAR* EraNames[]={TEXT("童年时期"),TEXT("青年时期"),TEXT("中老年时期")};
    for(int32 I=0;I<EraAlbumLabels.Num() && I<3;++I)
        SetAlbumTitle(EraAlbumLabels[I].Get(),MemoryLocalization::Text(EraNames[I]));
}

void FMemoryStorageScene::SetTrueEndingScene(bool Enabled)
{
    if(!IsInGameThread() || !SceneActor.IsValid())return;
    SetEndingPresentation(Enabled);bDrawerOpen=Enabled;SetVisible(AdoptionParts,Enabled);
    for(int32 I=0;I<DrawerParts.Num();++I)if(DrawerParts[I].IsValid())
    {
        if(I==DrawerParts.Num()-1)DrawerParts[I]->SetHiddenInGame(!Enabled);
        else {DrawerParts[I]->SetMobility(EComponentMobility::Movable);FVector P=DrawerParts[I]->GetRelativeLocation();P.X=(I==0?-117:-112)+(Enabled?60:0);DrawerParts[I]->SetRelativeLocation(P);}
    }
    for(const auto& Lock:LockLights)if(Lock.IsValid()){Lock->SetMobility(EComponentMobility::Movable);FVector P=Lock->GetRelativeLocation();P.X=-112+(Enabled?60:0);Lock->SetRelativeLocation(P);}
    const FVector RecordDelta(-213,192,74-89.5),RecorderDelta(-210,126,74-89.5);
    for(const auto& Pair:StoryHomes)if(Pair.Key.IsValid())
    {
        FTransform At=Pair.Value;if(Enabled)At.AddToTranslation(Pair.Key->GetName().Contains(TEXT("Medical"))?RecordDelta:RecorderDelta);
        Pair.Key->SetRelativeTransform(At);
    }
    MedicalRecordFocus=RecordHome+(Enabled?RecordDelta:FVector::ZeroVector);RecorderFocus=RecorderHome+(Enabled?RecorderDelta:FVector::ZeroVector);
}
void FMemoryStorageScene::SetFamilyReunion(bool Enabled)
{
    if(!IsInGameThread())return;
    SetVisible(FamilyParts,Enabled);if(FamilyLight.IsValid())FamilyLight->SetVisibility(Enabled && !OriginalAttic.IsValid());
    for(const auto& Ref:AtticFrontWalls)if(auto* Part=Ref.Get())
    {
        Part->SetHiddenInGame(Enabled || OriginalAttic.IsValid());
        Part->SetCollisionEnabled(Enabled?ECollisionEnabled::NoCollision:ECollisionEnabled::QueryAndPhysics);
    }
    SetVisible(OriginalFrontWalls,!Enabled);
    if(DoorBarrier.IsValid())DoorBarrier->SetCollisionEnabled(Enabled?ECollisionEnabled::NoCollision:ECollisionEnabled::QueryAndPhysics);
    const FVector Hinge(-297,-321,0);const FQuat Turn(FVector::UpVector,FMath::DegreesToRadians(-92.));
    for(int32 I=0;I<DoorParts.Num();++I)if(DoorParts[I].IsValid() && DoorHomes.IsValidIndex(I))
    {
        FTransform At=DoorHomes[I];if(Enabled){At.SetLocation(Hinge+Turn.RotateVector(At.GetLocation()-Hinge));At.SetRotation(Turn*At.GetRotation());}
        DoorParts[I]->SetRelativeTransform(At);
    }
}
void FMemoryStorageScene::SetNormalEnding(bool Enabled)
{
    if(!IsInGameThread() || !SceneActor.IsValid())return;
    SetChestOpen(Enabled);
    if(Enabled && !Scarf.IsValid())
    {
        auto* Model=LoadStorageAsset<UStaticMesh>(TEXT("/Game/WJYcomponent/MemoryItems/V13/Meshes/SM_V13_M_3_05.SM_V13_M_3_05"));
        auto* Cube=LoadStorageAsset<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube.Cube"));
        if(Model && Cube){FStorageBuilder Builder(SceneActor.Get(),SceneActor->GetRootComponent(),Cube);Scarf=Builder.Prop(TEXT("StorageUnfinishedScarf"),Model,ChestPoint+FVector(-6,0,ChestAlbumFocus.Z-StorageOrigin.Z+1),49).Component;}
    }
    if(Scarf.IsValid())Scarf->SetHiddenInGame(!Enabled);
}

#undef FJH_PROPS
#undef WJY_WEST
#undef WJY_LIFE
#undef WJY_OLD
