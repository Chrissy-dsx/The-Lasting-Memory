#include "MemoryRoomPlanner.h"
#include "MemoryNarrative.h"
#include "Components/BoxComponent.h"
#include "Components/ArrowComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "AI/Navigation/NavCollisionBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UnrealType.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "UObject/StrongObjectPtr.h"
#if WITH_EDITOR
#include "Editor.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_Event.h"
#include "K2Node_CallFunction.h"
#include "K2Node_Self.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#endif

namespace MemoryRoomPlanning
{
struct FPlacementBox { FTransform Transform; FVector Extent; };
struct FExit { int32 Room; int32 Exit; };
struct FPlacement { int32 Definition; FTransform Transform; int32 Parent=INDEX_NONE; int32 ParentExit=INDEX_NONE; };
struct FOption { int32 OpenExit; int32 Definition; };

bool Intersects(const FPlacementBox& A,const FPlacementBox& B)
{
    const FVector EA=A.Extent*A.Transform.GetScale3D().GetAbs(),EB=B.Extent*B.Transform.GetScale3D().GetAbs();
    const FVector2D AX(A.Transform.GetUnitAxis(EAxis::X)),AY(A.Transform.GetUnitAxis(EAxis::Y));
    const FVector2D BX(B.Transform.GetUnitAxis(EAxis::X)),BY(B.Transform.GetUnitAxis(EAxis::Y));
    const FVector2D Delta(B.Transform.GetLocation()-A.Transform.GetLocation());
    for(const FVector2D& Axis:{AX,AY,BX,BY})
    {
        if(Axis.IsNearlyZero())continue;
        const double RA=EA.X*FMath::Abs(FVector2D::DotProduct(AX,Axis))+EA.Y*FMath::Abs(FVector2D::DotProduct(AY,Axis));
        const double RB=EB.X*FMath::Abs(FVector2D::DotProduct(BX,Axis))+EB.Y*FMath::Abs(FVector2D::DotProduct(BY,Axis));
        if(FMath::Abs(FVector2D::DotProduct(Delta,Axis))>=RA+RB-2.)return false;
    }
    return true;
}
FTransform UnitTransform(FTransform T){T.SetScale3D(FVector::OneVector);return T;}
double ChapterRoomScale(const FMemoryRoomDefinition& Definition)
{
    static const TSet<FName> HalfScaleRooms{
        TEXT("room_Sun04_C"), TEXT("roomS_C"), TEXT("roomS1_C"), TEXT("roomSYX1_C"),
        TEXT("roomSun_C"), TEXT("roomSYX_C"), TEXT("room_Sun02_C")};
    return Definition.RoomClass && HalfScaleRooms.Contains(Definition.RoomClass->GetFName()) ? .5 : 1.;
}
bool CanConnectThroughChapterRoom(const FMemoryRoomDefinition& Definition)
{
    // At half scale the furnished hospital variant has a walkable entrance
    // but its central aisle is too tight to link the two doorway nav areas.
    return Definition.RoomClass && Definition.RoomClass->GetFName()!=TEXT("roomS1_C");
}
TArray<FPlacementBox> Bounds(const FMemoryRoomDefinition& Definition,const FTransform& World)
{
    TArray<FPlacementBox> Result;
    for(const FMemoryRoomFootprint& B:Definition.Footprints)Result.Add({B.LocalTransform*World,B.HalfExtent});
    return Result;
}
struct FSearch
{
    const UMemoryRoomCatalog& Catalog;
    FRandomStream Random;
    TArray<FPlacement> Rooms;
    TArray<FExit> Open;
    TArray<FPlacementBox> Occupied;
    int32 Target=0,Checks=0,Rejected=0,Backtracks=0,Limit=100000; bool bRequireCoverage=false;
    bool bUseChapterRoomScales=false;
    FSearch(const UMemoryRoomCatalog& C,int32 Seed):Catalog(C),Random(Seed){}
    double ScaleOf(const FMemoryRoomDefinition& Definition)const
    {
        return bUseChapterRoomScales ? ChapterRoomScale(Definition) : 1.;
    }
    FTransform FitAtExit(const FPlacement& Parent,int32 ParentExit,const FMemoryRoomDefinition& Child)const
    {
        const FMemoryRoomDefinition& Source=Catalog.Rooms[Parent.Definition];
        FTransform World=Source.Exits[ParentExit]*Parent.Transform;
        const double Scale=ScaleOf(Child);
        World.SetScale3D(FVector(Scale));
        // Match floor surfaces across the connection, including mixed room scales.
        World.AddToTranslation(FVector(0,0,Source.FloorHeight*Parent.Transform.GetScale3D().Z-Child.FloorHeight*Scale));
        return World;
    }
    bool Extend()
    {
        TSet<int32> Missing;
        if(bRequireCoverage) { for(int32 D:Catalog.RoomPool)Missing.Add(D); for(const FPlacement& R:Rooms)Missing.Remove(R.Definition); }
        if(Rooms.Num()==Target)return Missing.IsEmpty();
        if(Target-Rooms.Num()<Missing.Num())return false;
        TArray<FOption> Options;
        for(int32 I=0;I<Open.Num();I++)
        {
            if(bUseChapterRoomScales && !CanConnectThroughChapterRoom(Catalog.Rooms[Rooms[Open[I].Room].Definition]))continue;
            for(int32 Definition:Catalog.RoomPool)
                if(Target-Rooms.Num()>Missing.Num() || Missing.Contains(Definition))Options.Add({I,Definition});
        }
        for(int32 I=Options.Num()-1;I>0;I--)Options.Swap(I,Random.RandRange(0,I));
        if(bRequireCoverage)Options.StableSort([&](const FOption& A,const FOption& B){return Missing.Contains(A.Definition) && !Missing.Contains(B.Definition);});
        for(const FOption& Option:Options)
        {
            if(++Checks>Limit)return false;
            if(!Catalog.Rooms.IsValidIndex(Option.Definition))continue;
            const FExit Port=Open[Option.OpenExit];
            const FPlacement& Parent=Rooms[Port.Room];
            const FMemoryRoomDefinition& Definition=Catalog.Rooms[Option.Definition];
            const FTransform World=FitAtExit(Parent,Port.Exit,Definition);
            const TArray<FPlacementBox> Candidate=Bounds(Definition,World);
            bool Blocked=Candidate.IsEmpty();
            for(const FPlacementBox& Box:Candidate)
            {
                for(const FPlacementBox& Other:Occupied)if(Intersects(Box,Other)){Blocked=true;break;}
                if(Blocked)break;
            }
            if(Blocked){Rejected++;continue;}
            const TArray<FExit> PriorOpen=Open;
            const int32 PriorBounds=Occupied.Num(),Index=Rooms.Num();
            Open.RemoveAt(Option.OpenExit);
            Rooms.Add({Option.Definition,World,Port.Room,Port.Exit});Occupied.Append(Candidate);
            for(int32 I=0;I<Definition.Exits.Num();I++)Open.Add({Index,I});
            if(Extend())return true;
            // Roll back only the in-memory proposal; no room Actor exists yet.
            Rooms.Pop();Occupied.SetNum(PriorBounds);Open=PriorOpen;Backtracks++;
            if(Checks>Limit)return false;
        }
        return false;
    }
    bool Plan(int32 Count,const FTransform& Origin,const TArray<FPlacementBox>& Obstacles={})
    {
        Target=Count;
        if(Count<1 || Count>256 || !Catalog.Rooms.IsValidIndex(Catalog.StartRoom) || (Count>1 && Catalog.RoomPool.IsEmpty()))return false;
        const FMemoryRoomDefinition& Start=Catalog.Rooms[Catalog.StartRoom];
        FTransform World=Origin;
        World.SetScale3D(FVector(ScaleOf(Start)));
        const TArray<FPlacementBox> StartBounds=Bounds(Start,World);
        if(StartBounds.IsEmpty())return false;
        for(const FPlacementBox& A:StartBounds)for(const FPlacementBox& B:Obstacles)if(Intersects(A,B))return false;
        Rooms.Add({Catalog.StartRoom,World});Occupied=Obstacles;Occupied.Append(StartBounds);
        for(int32 I=0;I<Start.Exits.Num();I++)Open.Add({0,I});
        return Extend();
    }
    bool Verify()const
    {
        if(Rooms.Num()!=Target)return false;
        if(bRequireCoverage)for(int32 D:Catalog.RoomPool)
            if(!Rooms.ContainsByPredicate([D](const FPlacement& P){return P.Definition==D;}))return false;
        for(int32 I=0;I<Rooms.Num();I++)
        {
            const FPlacement& Room=Rooms[I];
            const FMemoryRoomDefinition& Definition=Catalog.Rooms[Room.Definition];
            if(!Room.Transform.GetScale3D().Equals(FVector(ScaleOf(Definition))))return false;
            if(I>0)
            {
                if(Room.Parent<0 || Room.Parent>=I)return false;
                const FPlacement& Parent=Rooms[Room.Parent];
                if(!FitAtExit(Parent,Room.ParentExit,Definition).Equals(Room.Transform,.001f))return false;
            }
            for(int32 J=0;J<I;J++)
                for(const FPlacementBox& A:Bounds(Catalog.Rooms[Room.Definition],Room.Transform))
                    for(const FPlacementBox& B:Bounds(Catalog.Rooms[Rooms[J].Definition],Rooms[J].Transform))if(Intersects(A,B))return false;
        }
        return true;
    }
};
TArray<UClass*> ReadRoomPool(AActor* Generator)
{
    TArray<UClass*> Result;
    FArrayProperty* Property=FindFProperty<FArrayProperty>(Generator->GetClass(),TEXT("room list"));
    if(!Property)return Result;
    FObjectPropertyBase* Inner=CastField<FObjectPropertyBase>(Property->Inner);if(!Inner)return Result;
    FScriptArrayHelper Array(Property,Property->ContainerPtrToValuePtr<void>(Generator));
    for(int32 I=0;I<Array.Num();I++)if(UClass* Class=Cast<UClass>(Inner->GetObjectPropertyValue(Array.GetRawPtr(I))))Result.Add(Class);
    return Result;
}
#if WITH_EDITOR
void BakeBoundaryOpenings(AActor* Room,FMemoryRoomDefinition& Definition)
{
    TArray<UStaticMeshComponent*> Meshes;Room->GetComponents(Meshes);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(MemoryBoundaryBake),true);
    auto Blocked=[&](const FVector& A,const FVector& B)->bool
    {
        const FBox RayBounds(A.ComponentMin(B)-FVector(1),A.ComponentMax(B)+FVector(1));
        for(UStaticMeshComponent* M:Meshes)if(M->GetStaticMesh())
        {
            const FBox Bounds=M->Bounds.GetBox();if(!Bounds.Intersect(RayBounds))continue;
            FHitResult Hit;if(M->LineTraceComponent(Hit,A,B,Query))return true;
            const FVector E=Bounds.GetExtent();
            if(E.Z>120 && FMath::Min(E.X,E.Y)<125 && FMath::Max(E.X,E.Y)>120)return true;
        }
        return false;
    };
    for(const FMemoryRoomFootprint& Footprint:Definition.Footprints)
    {
        const FVector Ext=Footprint.HalfExtent;const float Floor=Definition.FloorHeight;
        for(int32 Side=0;Side<4;++Side)
        {
            const FVector N=Side==0?FVector(1,0,0):Side==1?FVector(0,1,0):Side==2?FVector(-1,0,0):FVector(0,-1,0);
            const FVector T(-N.Y,N.X,0);const float Half=Side%2==0?Ext.Y:Ext.X;
            const FVector Edge=N*(Side%2==0?Ext.X:Ext.Y);
            const int32 Cells=FMath::Max(1,FMath::CeilToInt(Half*2/65.f));const float Step=Half*2/Cells;
            int32 OpenStart=INDEX_NONE;
            auto Finish=[&](int32 End)
            {
                if(OpenStart==INDEX_NONE)return;
                const float Width=(End-OpenStart)*Step;
                if(Width>=100)
                {
                    const float Along=-Half+(OpenStart+End)*Step*.5f;
                    FMemoryRoomFootprint Gap;
                    FVector P=Footprint.LocalTransform.TransformPosition(Edge+T*Along);P.Z=0;
                    const FVector Outward=Footprint.LocalTransform.TransformVectorNoScale(N);
                    Gap.LocalTransform=FTransform(Outward.Rotation(),P);
                    Gap.HalfExtent=FVector(25,Width*.5f+12,350);Definition.BoundaryOpenings.Add(Gap);
                }
                OpenStart=INDEX_NONE;
            };
            for(int32 I=0;I<=Cells;++I)
            {
                bool Open=I<Cells;
                if(Open)
                {
                    const FVector P=Footprint.LocalTransform.TransformPosition(Edge+T*(-Half+(I+.5f)*Step));
                    const FVector Normal=Footprint.LocalTransform.TransformVectorNoScale(N),Outside=P+Normal*120;
                    for(const FMemoryRoomFootprint& Other:Definition.Footprints)
                    {
                        if(&Other==&Footprint)continue;
                        const FVector In=Other.LocalTransform.InverseTransformPosition(Outside);
                        if(FMath::Abs(In.X)<Other.HalfExtent.X-20 && FMath::Abs(In.Y)<Other.HalfExtent.Y-20){Open=false;break;}
                    }
                    if(Open)for(float Height:{45.f,125.f,205.f})
                    {
                        FVector A=P-Normal*210,B=P+Normal*210;A.Z=B.Z=Floor+Height;
                        if(Blocked(A,B)){Open=false;break;}
                    }
                }
                if(Open && OpenStart==INDEX_NONE)OpenStart=I;
                if(!Open)Finish(I);
            }
        }
    }
    FString Gaps;
    for(const FMemoryRoomFootprint& Gap:Definition.BoundaryOpenings)
        Gaps+=FString::Printf(TEXT(" (%s yaw=%.0f width=%.0f)"),*Gap.LocalTransform.GetLocation().ToString(),Gap.LocalTransform.Rotator().Yaw,Gap.HalfExtent.Y*2);
    UE_LOG(LogTemp,Display,TEXT("V13_BOUNDARY_GAPS room=%s openings=%d%s"),*Room->GetClass()->GetPathName(),Definition.BoundaryOpenings.Num(),*Gaps);
}

bool BakeRoom(UMemoryRoomCatalog* Catalog, UClass* Class)
{
    if (!Class || !GEditor) return false;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AActor* Room = GEditor->GetEditorWorldContext().World()->SpawnActor<AActor>(Class, FTransform::Identity, Params);
    if (!Room) return false;
    FMemoryRoomDefinition Definition;
    Definition.RoomClass = Class;
    TArray<UBoxComponent*> Boxes;
    Room->GetComponents(Boxes);
    for (UBoxComponent* Box : Boxes)
        if (Box->GetName().StartsWith(TEXT("overlapbox")))
            Definition.Footprints.Add({Box->GetComponentTransform().GetRelativeTransform(Room->GetActorTransform()), Box->GetUnscaledBoxExtent()});
    TArray<UArrowComponent*> Arrows;
    Room->GetComponents(Arrows);
    for (UArrowComponent* Arrow : Arrows)
        if (Arrow->GetAttachParent() && Arrow->GetAttachParent()->GetName() == TEXT("exits folder"))
            Definition.Exits.Add(UnitTransform(Arrow->GetComponentTransform().GetRelativeTransform(Room->GetActorTransform())));
    // Prefer a broad structural surface close to the standard 50cm floor.
    // This ignores small furniture/rugs and lower decorative underlays.
    TArray<UStaticMeshComponent*> FloorMeshes;Room->GetComponents(FloorMeshes);
    double FloorScore=DBL_MAX;
    for(UStaticMeshComponent* Mesh:FloorMeshes)if(Mesh->GetStaticMesh())
    {
        const FBox B=Mesh->Bounds.GetBox();const FVector E=B.GetExtent();
        if(E.X<250 || E.Y<250 || E.Z>120 || B.Max.Z>250 || B.Max.Z<-350)continue;
        bool Broad=false;
        for(const FMemoryRoomFootprint& F:Definition.Footprints)
            if(E.X*E.Y>F.HalfExtent.X*F.HalfExtent.Y*.3){Broad=true;break;}
        if(!Broad)continue;
        const double Score=FMath::Abs(B.Max.Z-50.);
        if(Score<FloorScore){FloorScore=Score;Definition.FloorHeight=B.Max.Z;}
    }
    if(!Room->ActorHasTag(TEXT("MemoryOpenAir")))
    {
        constexpr double RoofThickness=12.0;
        const double Floor=Definition.FloorHeight;
        for(const FMemoryRoomFootprint& Footprint:Definition.Footprints)
        {
            double NamedTop=0.0, StructuralTop=0.0;
            for(UStaticMeshComponent* Mesh:FloorMeshes)
            {
                if(!Mesh->GetStaticMesh() || !Mesh->IsVisible() || Mesh->bHiddenInGame)continue;
                const FBox Box=Mesh->Bounds.GetBox();
                const FVector Extent=Box.GetExtent();
                const FVector Center=Footprint.LocalTransform.InverseTransformPosition(Box.GetCenter());
                const FQuat InverseRotation=Footprint.LocalTransform.GetRotation().Inverse();
                const FVector X=InverseRotation.RotateVector(FVector(Extent.X,0,0)).GetAbs();
                const FVector Y=InverseRotation.RotateVector(FVector(0,Extent.Y,0)).GetAbs();
                const FVector Projected=X+Y;
                const bool OverlapsX=FMath::Abs(Center.X)<Footprint.HalfExtent.X+Projected.X+100;
                const bool OverlapsY=FMath::Abs(Center.Y)<Footprint.HalfExtent.Y+Projected.Y+100;
                const bool NearX=FMath::Abs(FMath::Abs(Center.X)-Footprint.HalfExtent.X)<Projected.X+160;
                const bool NearY=FMath::Abs(FMath::Abs(Center.Y)-Footprint.HalfExtent.Y)<Projected.Y+160;
                if(!OverlapsX || !OverlapsY || !(NearX || NearY) || Box.Max.Z<Floor+210)continue;

                const FString Name=Mesh->GetName();
                const double Length=FMath::Max(Extent.X,Extent.Y);
                const double Depth=FMath::Min(Extent.X,Extent.Y);
                if(Name.Contains(TEXT("WallTopTrim")) || (Name.Contains(TEXT("Wall")) && Name.Contains(TEXT("TopCap"))))
                    NamedTop=FMath::Max(NamedTop,Box.Max.Z);
                else if(Length>=90 && Depth<=FMath::Min(160.0,Length*.38) && Extent.Z>=100 && Box.Min.Z<=Floor+120)
                    StructuralTop=FMath::Max(StructuralTop,Box.Max.Z);
            }
            const double Top=NamedTop>0 ? NamedTop : StructuralTop>0 ? StructuralTop : Floor+350;
            FMemoryRoomFootprint Roof;
            Roof.LocalTransform=Footprint.LocalTransform;
            Roof.LocalTransform.SetRotation(FRotator(0,Footprint.LocalTransform.Rotator().Yaw,0).Quaternion());
            FVector Position=Roof.LocalTransform.GetLocation();
            Position.Z=Top+RoofThickness*.5-2;
            Roof.LocalTransform.SetLocation(Position);
            Roof.HalfExtent=FVector(Footprint.HalfExtent.X,Footprint.HalfExtent.Y,RoofThickness*.5);
            Definition.Ceilings.Add(Roof);
            UE_LOG(LogTemp,Display,TEXT("SYX_CEILING_BAKED room=%s floor=%.1f wall_top=%.1f source=%s"),
                *Class->GetName(),Floor,Top,NamedTop>0?TEXT("trim"):StructuralTop>0?TEXT("wall"):TEXT("fallback"));
        }
    }
    BakeBoundaryOpenings(Room,Definition);
    Room->Destroy();
    if (Definition.Footprints.IsEmpty()) return false;
    // A class can stay the same while its components move. Replace its baked
    // geometry only after a successful bake; never reuse a stale footprint.
    const int32 Existing=Catalog->Rooms.IndexOfByPredicate([Class](const FMemoryRoomDefinition& D){return D.RoomClass==Class;});
    if(Existing!=INDEX_NONE)Catalog->Rooms[Existing]=MoveTemp(Definition);
    else Catalog->Rooms.Add(MoveTemp(Definition));
    return true;
}
#endif
struct FBuildSession
{
    TStrongObjectPtr<UMemoryRoomCatalog> Catalog;
    TWeakObjectPtr<AActor> Generator;
    TWeakObjectPtr<UWorld> World;
    TArray<FPlacement> Rooms;
    TArray<FExit> Open;
    TArray<TWeakObjectPtr<AActor>> Spawned;
    FTimerHandle Timer;
    int32 Index=0,Seed=0,Rejected=0,Backtracks=0,Restarts=0;
    bool bFailed=false;
    double Started=0;
    explicit FBuildSession(UMemoryRoomCatalog* C):Catalog(C){}
    void Advance()
    {
        UWorld* W=World.Get();AActor* G=Generator.Get();
        if(!W)return;
        if(!IsValid(G)){W->GetTimerManager().ClearTimer(Timer);return;}
        const FPlacement& Placement=Rooms[Index];
        FActorSpawnParameters Params;Params.Owner=G;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Params.TransformScaleMethod=ESpawnActorScaleMethod::OverrideRootScale;
        AActor* Room=W->SpawnActor<AActor>(Catalog->Rooms[Placement.Definition].RoomClass,Placement.Transform,Params);
        if(!Room)
        {
            bFailed=true;
            for(TWeakObjectPtr<AActor> Prior:Spawned)if(Prior.IsValid())Prior->Destroy();
            W->GetTimerManager().ClearTimer(Timer);G->Tags.Remove(TEXT("MemoryRoomsPlanned"));
            UE_LOG(LogTemp,Error,TEXT("ROOM_PLAN_FAILED actor creation; layout transaction cancelled"));return;
        }
        Room->SetActorScale3D(FVector::OneVector);Room->Tags.Add(TEXT("MemoryPlannedRoom"));Spawned.Add(Room);Index++;
        if(Index<Rooms.Num())return;
        W->GetTimerManager().ClearTimer(Timer);
        if(Catalog->EndWallClass)for(const FExit& Exit:Open)
        {
            const FPlacement& Parent=Rooms[Exit.Room];
            W->SpawnActor<AActor>(Catalog->EndWallClass,UnitTransform(Catalog->Rooms[Parent.Definition].Exits[Exit.Exit]*Parent.Transform),Params);
        }
        if(FIntProperty* Amount=FindFProperty<FIntProperty>(G->GetClass(),TEXT("Room Amount")))Amount->SetPropertyValue_InContainer(G,0);
        if(FBoolProperty* Complete=FindFProperty<FBoolProperty>(G->GetClass(),TEXT("complete")))Complete->SetPropertyValue_InContainer(G,true);
        UE_LOG(LogTemp,Display,TEXT("ROOM_PLAN_RESULT success=1 seed=%d target=%d planned=%d spawned=%d rejected=%d backtracks=%d restarts=%d open_caps=%d interval=%.3f elapsed=%.3f"),Seed,Rooms.Num(),Rooms.Num(),Spawned.Num(),Rejected,Backtracks,Restarts,Open.Num(),Catalog->SpawnInterval,W->TimeSeconds-Started);
    }
};
}

bool UMemoryRoomPlanner::GeneratePlannedRooms(AActor* Generator,UMemoryRoomCatalog* Catalog)
{
    using namespace MemoryRoomPlanning;
    if(!Generator || !Catalog || Generator->Tags.Contains(TEXT("MemoryRoomsPlanned")))return false;
    if (UMemoryNarrativeSubsystem::UsesNarrative(Generator->GetWorld())) return true;
    FIntProperty* Amount=FindFProperty<FIntProperty>(Generator->GetClass(),TEXT("Room Amount"));
    const int32 Additional=Amount?Amount->GetPropertyValue_InContainer(Generator):10;
    if(Additional<0 || Additional>255){UE_LOG(LogTemp,Error,TEXT("ROOM_PLAN_FAILED invalid additional count=%d"),Additional);return false;}
    // Preserve the generator instance's room selection/weights, including overrides.
    UMemoryRoomCatalog* Active=DuplicateObject<UMemoryRoomCatalog>(Catalog,GetTransientPackage());
    const TArray<UClass*> Pool=ReadRoomPool(Generator);
    if(!Pool.IsEmpty())
    {
        Active->RoomPool.Reset();
        for(UClass* Class:Pool)
        {
            const int32 Index=Active->Rooms.IndexOfByPredicate([Class](const FMemoryRoomDefinition& D){return D.RoomClass==Class;});
            if(Index==INDEX_NONE){UE_LOG(LogTemp,Error,TEXT("ROOM_PLAN_FAILED room not baked: %s"),*Class->GetPathName());return false;}
            Active->RoomPool.Add(Index);
        }
    }
    TArray<FPlacementBox> Obstacles;
    for(TActorIterator<AActor> It(Generator->GetWorld());It;++It)
    {
        if(It->IsActorBeingDestroyed())continue;
        TArray<UBoxComponent*> Boxes;It->GetComponents(Boxes);
        for(UBoxComponent* Box:Boxes)if(Box->GetName().StartsWith(TEXT("overlapbox")))Obstacles.Add({Box->GetComponentTransform(),Box->GetUnscaledBoxExtent()});
    }
    int32 Seed=FMath::Rand();FParse::Value(FCommandLine::Get(),TEXT("RoomPlannerSeed="),Seed);
    TUniquePtr<FSearch> Search;
    int32 Restarts=0;
    for(;Restarts<8;Restarts++)
    {
        Search=MakeUnique<FSearch>(*Active,Seed+Restarts);
        if(Search->Plan(Additional+1,Generator->GetActorTransform(),Obstacles) && Search->Verify())break;
    }
    if(Restarts==8){UE_LOG(LogTemp,Error,TEXT("ROOM_PLAN_FAILED target=%d; no partial rooms spawned"),Additional+1);return false;}
    Generator->Tags.Add(TEXT("MemoryRoomsPlanned"));
    if(FBoolProperty* Complete=FindFProperty<FBoolProperty>(Generator->GetClass(),TEXT("complete")))Complete->SetPropertyValue_InContainer(Generator,false);
    TSharedRef<FBuildSession> Session=MakeShared<FBuildSession>(Active);
    Session->Generator=Generator;Session->World=Generator->GetWorld();Session->Started=Generator->GetWorld()->TimeSeconds;
    Session->Rooms=Search->Rooms;Session->Open=Search->Open;Session->Seed=Seed;Session->Rejected=Search->Rejected;Session->Backtracks=Search->Backtracks;Session->Restarts=Restarts;
    Session->Advance();
    if(!Session->bFailed && Session->Index<Session->Rooms.Num())
    {
        if(Active->SpawnInterval>0)
            Generator->GetWorld()->GetTimerManager().SetTimer(Session->Timer,FTimerDelegate::CreateLambda([Session](){const TSharedRef<FBuildSession> KeepAlive=Session;KeepAlive->Advance();}),Active->SpawnInterval,true);
        else while(!Session->bFailed && Session->Index<Session->Rooms.Num())Session->Advance();
    }
    return true;
}

bool UMemoryRoomPlanner::GenerateNarrativeRooms(AActor* Owner, UMemoryRoomCatalog* Catalog, FName StartClass,
    const TArray<FName>& Classes, int32 Count, int32 Seed,
    TArray<TWeakObjectPtr<AActor>>& OutRooms, TArray<TWeakObjectPtr<AActor>>& OutCaps)
{
    using namespace MemoryRoomPlanning;
    if (!IsValid(Owner) || !Catalog || Count < 2 || Classes.IsEmpty()) return false;
    TStrongObjectPtr<UMemoryRoomCatalog> Active(DuplicateObject<UMemoryRoomCatalog>(Catalog, GetTransientPackage()));
    Active->StartRoom = Active->Rooms.IndexOfByPredicate([StartClass](const FMemoryRoomDefinition& Definition)
    {
        return Definition.RoomClass && Definition.RoomClass->GetFName() == StartClass;
    });
    if (Active->StartRoom == INDEX_NONE) return false;
    Active->RoomPool.Reset();
    for (FName ClassName : Classes)
    {
        const int32 Index = Active->Rooms.IndexOfByPredicate([ClassName](const FMemoryRoomDefinition& Definition)
        {
            return Definition.RoomClass && Definition.RoomClass->GetFName() == ClassName;
        });
        if (Index == INDEX_NONE)
        {
            UE_LOG(LogTemp, Error, TEXT("MEMORY_CHAPTER missing room definition %s"), *ClassName.ToString());
            return false;
        }
        Active->RoomPool.Add(Index);
    }
    TArray<FPlacementBox> Obstacles;
    for (TActorIterator<AActor> It(Owner->GetWorld()); It; ++It)
    {
        if (It->IsActorBeingDestroyed()) continue;
        TArray<UBoxComponent*> Boxes;
        It->GetComponents(Boxes);
        for (UBoxComponent* Box : Boxes)
            if (Box->GetName().StartsWith(TEXT("overlapbox")))
                Obstacles.Add({Box->GetComponentTransform(), Box->GetUnscaledBoxExtent()});
    }
    for (int32 Attempt = 0; Attempt < 8; ++Attempt)
    {
        FSearch Search(*Active, Seed + Attempt);
        if (!Search.Plan(Count, Owner->GetActorTransform(), Obstacles) || !Search.Verify()) continue;
        FActorSpawnParameters Params;
        Params.Owner = Owner;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Params.TransformScaleMethod = ESpawnActorScaleMethod::OverrideRootScale;
        for (const FPlacement& Placement : Search.Rooms)
        {
            AActor* Room = Owner->GetWorld()->SpawnActor<AActor>(Active->Rooms[Placement.Definition].RoomClass, Placement.Transform, Params);
            if (!Room)
            {
                for (const auto& Prior : OutRooms) if (Prior.IsValid()) Prior->Destroy();
                OutRooms.Reset();
                return false;
            }
            Room->SetActorScale3D(FVector::OneVector);
            Room->Tags.Add(TEXT("MemoryPlannedRoom"));
            TArray<UArrowComponent*> Arrows;
            Room->GetComponents(Arrows);
            for (UArrowComponent* Arrow : Arrows) Arrow->SetHiddenInGame(true);
            TArray<UStaticMeshComponent*> Meshes;
            Room->GetComponents(Meshes);
            for (UStaticMeshComponent* Mesh : Meshes)
                if (Mesh->GetStaticMesh() && Mesh->GetMaterials().ContainsByPredicate([](const UMaterialInterface* Material)
                    { return Material && IsTranslucentBlendMode(Material->GetBlendMode()); }))
                    Mesh->SetForceDisableNanite(true);
            OutRooms.Add(Room);
        }
        if (Active->EndWallClass)
            for (const FExit& Exit : Search.Open)
            {
                const FPlacement& Parent = Search.Rooms[Exit.Room];
                AActor* Cap = Owner->GetWorld()->SpawnActor<AActor>(Active->EndWallClass,
                    UnitTransform(Active->Rooms[Parent.Definition].Exits[Exit.Exit] * Parent.Transform), Params);
                if (Cap) OutCaps.Add(Cap);
            }
        UE_LOG(LogTemp, Display, TEXT("MEMORY_CHAPTER_PLAN seed=%d rooms=%d caps=%d overlap_rejects=%d start=%s"),
            Seed + Attempt, OutRooms.Num(), OutCaps.Num(), Search.Rejected, *StartClass.ToString());
        return true;
    }
    return false;
}

FString UMemoryRoomPlanner::RebuildTriangleNavigation(UStaticMesh* Mesh)
{
#if WITH_EDITOR
    if(!Mesh || !Mesh->GetOutermost()->GetName().StartsWith(TEXT("/Game/SYXcomponent/Collision/SM_Portal_")))
        return TEXT("FAIL: only SYX triangle portal collision variants may be rebuilt");
    UBodySetup* Body=Mesh->GetBodySetup();
    if(!Body || Body->GetCollisionTraceFlag()!=CTF_UseComplexAsSimple)
        return TEXT("FAIL: portal must already use triangle physical collision");
    Mesh->Modify();Body->Modify();
    const int32 Before=Body->AggGeom.GetElementCount();
    // This regenerates BodySetupGuid and clears cooked physics DDC, then
    // removes only the obsolete simple hulls. Complex pawn collision remains.
    Body->RemoveSimpleCollision();Body->CollisionTraceFlag=CTF_UseComplexAsSimple;
    Body->CreatePhysicsMeshes();
    if(Body->AggGeom.GetElementCount()!=0 || Body->TriMeshGeometries.Num()==0)
        return TEXT("FAIL: empty aggregate hulls AND valid triangle physics are required");
    Mesh->bHasNavigationData=true;
    // Force a new navigation collision object so both copied in-memory hulls
    // and serialized/DDC data tied to the old GUID are discarded.
    Mesh->RecreateNavCollision();Mesh->CreateNavCollision(true);
    UNavCollisionBase* Navigation=Mesh->GetNavCollision();
    // If there is no cached export, Recast falls back to the component BodySetup triangles.
    if(Navigation && Navigation->GetConvexCollision().IndexBuffer.Num()!=0)
        return TEXT("FAIL: obsolete navigation convex geometry still present");
    Mesh->BroadcastNavCollisionChange();Mesh->MarkPackageDirty();
    const FString Result=FString::Printf(TEXT("PASS: %s aggregate_before=%d exactAggHull=0 physics_tri_meshes=%d nav_tri_indices=%d nav_convex_indices=0"),
        *Mesh->GetPathName(),Before,Body->TriMeshGeometries.Num(),Navigation ? Navigation->GetTriMeshCollision().IndexBuffer.Num() : 0);
    UE_LOG(LogTemp,Display,TEXT("SYX_TRIANGLE_NAV_REBUILT %s"),*Result);
    return Result;
#else
    return TEXT("FAIL: editor or editor commandlet required");
#endif
}

FString UMemoryRoomPlanner::RefreshStageCatalog(UMemoryRoomCatalog* Catalog)
{
#if WITH_EDITOR
    if(!Catalog || !GEditor || !GEditor->GetEditorWorldContext().World())return TEXT("FAIL: catalog/editor world missing");
    IAssetRegistry& Registry=FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    const TArray<FString> Sources={TEXT("/Game/PROCEEDDURALDUNGEON/童年时期"),TEXT("/Game/PROCEEDDURALDUNGEON/青年时期"),TEXT("/Game/PROCEEDDURALDUNGEON/老年时期")};
    Registry.ScanPathsSynchronous(Sources,true);
    // Work transactionally: a malformed new module must not erase a usable
    // catalog or leave its stages referring to partially baked definitions.
    TStrongObjectPtr<UMemoryRoomCatalog> Fresh(DuplicateObject<UMemoryRoomCatalog>(Catalog,GetTransientPackage()));
    Fresh->Rooms.Reset();Fresh->Stages.Reset();Fresh->RoomPool.Reset();Fresh->StartRoom=INDEX_NONE;
    FString Report;
    for(const FString& Source:Sources)
    {
        TArray<FAssetData> Assets;Registry.GetAssetsByPath(FName(*Source),Assets,true);
        Assets.Sort([](const FAssetData& A,const FAssetData& B){return A.PackageName.LexicalLess(B.PackageName);});
        FMemoryStageRoomList Stage;Stage.SourceDirectory=Source;TSet<FString> Seen;
        for(const FAssetData& Asset:Assets)
        {
            if(Asset.AssetClassPath!=UBlueprint::StaticClass()->GetClassPathName())continue;
            const FString Name=Asset.AssetName.ToString();
            // Keep legacy assets editable without adding them to the Demo room pool.
            const bool bRetiredChildRoom=Source==Sources[0] &&
                (Name.Equals(TEXT("roomWJY1"),ESearchCase::IgnoreCase) || Name.Equals(TEXT("room_Sun04"),ESearchCase::IgnoreCase));
            int32 WJYNumber=0;
            if(Name.StartsWith(TEXT("roomWJY")) && Name.Mid(7).IsNumeric())WJYNumber=FCString::Atoi(*Name.Mid(7));
            if(bRetiredChildRoom || (WJYNumber>=5 && WJYNumber<=14))continue;
            UBlueprint* Blueprint=Cast<UBlueprint>(Asset.GetAsset());
            UClass* Class=Blueprint?Blueprint->GeneratedClass:nullptr;
            if(!Class || !Class->IsChildOf(AActor::StaticClass()))return TEXT("FAIL: invalid room Blueprint ")+Asset.GetObjectPathString();
            const FString Path=Class->GetPathName();
            if(!Path.StartsWith(Source+TEXT("/")))continue; // An old redirector is not a second room.
            if(Seen.Contains(Path))continue;
            Seen.Add(Path);
            if(!MemoryRoomPlanning::BakeRoom(Fresh.Get(),Class))return TEXT("FAIL: room has no valid overlapbox footprint: ")+Path;
            Stage.RoomClasses.Add(TSoftClassPtr<AActor>(FSoftObjectPath(Path)));
        }
        if(Stage.RoomClasses.IsEmpty())return TEXT("FAIL: empty stage room directory ")+Source;
        Report+=FString::Printf(TEXT(" [%s=%d]"),*Source,Stage.RoomClasses.Num());
        Fresh->Stages.Add(MoveTemp(Stage));
    }
    Catalog->Rooms=MoveTemp(Fresh->Rooms);Catalog->Stages=MoveTemp(Fresh->Stages);
    Catalog->RoomPool.Reset();Catalog->StartRoom=INDEX_NONE;
    UE_LOG(LogTemp,Display,TEXT("SYX_STAGE_CATALOG_REFRESH rooms=%d%s"),Catalog->Rooms.Num(),*Report);
    return FString::Printf(TEXT("PASS: current stage catalog rooms=%d%s"),Catalog->Rooms.Num(),*Report);
#else
    return TEXT("FAIL: editor required; refresh and save the catalog before cooking");
#endif
}

FString UMemoryRoomPlanner::BakeAdditionalRooms(UMemoryRoomCatalog* Catalog, const TArray<TSubclassOf<AActor>>& Classes)
{
#if WITH_EDITOR
    if (!Catalog || !GEditor) return TEXT("FAIL: missing catalog or editor");
    Catalog->Modify();
    if(Catalog->EndWallClass)
    {
        FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        if(AActor* Cap=GEditor->GetEditorWorldContext().World()->SpawnActor<AActor>(Catalog->EndWallClass,FTransform::Identity,Params))
        {
            FBox Bounds(ForceInit);TArray<UStaticMeshComponent*> Parts;Cap->GetComponents(Parts);
            for(UStaticMeshComponent* M:Parts)if(M->GetStaticMesh())Bounds+=M->Bounds.GetBox();
            if(Bounds.IsValid && Bounds.GetSize().Y>80)
            {
                Catalog->BoundaryCapWidth=Bounds.GetSize().Y;
                Catalog->BoundaryCapCenterY=Bounds.GetCenter().Y;
            }
            UE_LOG(LogTemp,Display,TEXT("V13_BOUNDARY_CAP_TEMPLATE parts=%d width=%.1f center_y=%.3f bounds=%s"),Parts.Num(),Catalog->BoundaryCapWidth,Catalog->BoundaryCapCenterY,*Bounds.ToString());
            Cap->Destroy();
        }
    }
    for (const TSubclassOf<AActor>& Class : Classes)
        if (!MemoryRoomPlanning::BakeRoom(Catalog, Class.Get())) return FString::Printf(TEXT("FAIL: cannot bake %s"), *GetNameSafe(Class.Get()));
    Catalog->MarkPackageDirty();
    return FString::Printf(TEXT("PASS: baked room definitions=%d"), Catalog->Rooms.Num());
#else
    return TEXT("FAIL: editor required");
#endif
}

FString UMemoryRoomPlanner::InstallPlanner(UObject* GeneratorBlueprint,UMemoryRoomCatalog* Catalog,TSubclassOf<AActor> StartRoomClass,TSubclassOf<AActor> EndWallClass)
{
#if WITH_EDITOR
    using namespace MemoryRoomPlanning;
    UBlueprint* Blueprint=Cast<UBlueprint>(GeneratorBlueprint);
    if(!Blueprint || !Blueprint->GeneratedClass || !Catalog || !StartRoomClass || !GEditor)return TEXT("FAIL: missing editor inputs");
    AActor* Defaults=Cast<AActor>(Blueprint->GeneratedClass->GetDefaultObject());
    const TArray<UClass*> Pool=ReadRoomPool(Defaults);
    TArray<UClass*> Classes=Pool;Classes.AddUnique(StartRoomClass);
    Catalog->Modify();Catalog->Rooms.Reset();Catalog->RoomPool.Reset();Catalog->EndWallClass=EndWallClass;
    Catalog->SpawnInterval=0;
    for(UEdGraph* Graph:Blueprint->UbergraphPages)for(UEdGraphNode* Node:Graph->Nodes)
        if(UK2Node_CallFunction* Call=Cast<UK2Node_CallFunction>(Node))if(Call->FunctionReference.GetMemberName()==TEXT("Delay"))
            if(UEdGraphPin* Duration=Call->FindPin(TEXT("Duration")))if(Duration->LinkedTo.IsEmpty())
                Catalog->SpawnInterval=FMath::Max(Catalog->SpawnInterval,FCString::Atof(*Duration->DefaultValue));
    for (UClass* Class : Classes)
        if (!BakeRoom(Catalog, Class)) return FString::Printf(TEXT("FAIL: cannot bake room %s"), *GetNameSafe(Class));
    for(UClass* Class:Pool)Catalog->RoomPool.Add(Catalog->Rooms.IndexOfByPredicate([Class](const FMemoryRoomDefinition& D){return D.RoomClass==Class;}));
    Catalog->StartRoom=Catalog->Rooms.IndexOfByPredicate([StartRoomClass](const FMemoryRoomDefinition& D){return D.RoomClass==StartRoomClass;});
    Catalog->MarkPackageDirty();
    int32 Patched=0;
    for(UEdGraph* Graph:Blueprint->UbergraphPages)
    {
        const UEdGraphSchema_K2* Schema=GetDefault<UEdGraphSchema_K2>();
        const TArray<TObjectPtr<UEdGraphNode>> Nodes=Graph->Nodes;
        for(UEdGraphNode* Node:Nodes)
            if(UK2Node_Event* Event=Cast<UK2Node_Event>(Node))if(Event->EventReference.GetMemberName()==TEXT("ReceiveBeginPlay"))
            {
                UEdGraphPin* Then=Event->FindPinChecked(UEdGraphSchema_K2::PN_Then);
                UK2Node_CallFunction* Call=nullptr;
                for(UEdGraphPin* Linked:Then->LinkedTo)
                    if(UK2Node_CallFunction* Existing=Cast<UK2Node_CallFunction>(Linked->GetOwningNode()))if(Existing->FunctionReference.GetMemberName()==GET_FUNCTION_NAME_CHECKED(UMemoryRoomPlanner,GeneratePlannedRooms))Call=Existing;
                if(!Call)
                {
                    Call=NewObject<UK2Node_CallFunction>(Graph);Graph->AddNode(Call,false,false);Call->CreateNewGuid();
                    Call->SetFromFunction(StaticClass()->FindFunctionByName(GET_FUNCTION_NAME_CHECKED(UMemoryRoomPlanner,GeneratePlannedRooms)));
                    Call->NodePosX=Event->NodePosX+350;Call->NodePosY=Event->NodePosY;Call->AllocateDefaultPins();
                    UK2Node_Self* Self=NewObject<UK2Node_Self>(Graph);Graph->AddNode(Self,false,false);Self->CreateNewGuid();Self->AllocateDefaultPins();
                    Self->NodePosX=Call->NodePosX-160;Self->NodePosY=Call->NodePosY+160;
                    check(Schema->TryCreateConnection(Self->FindPinChecked(UEdGraphSchema_K2::PN_Self),Call->FindPinChecked(TEXT("Generator"))));
                }
                Then->BreakAllPinLinks();check(Schema->TryCreateConnection(Then,Call->FindPinChecked(UEdGraphSchema_K2::PN_Execute)));
                Schema->TrySetDefaultObject(*Call->FindPinChecked(TEXT("Catalog")),Catalog);Patched++;
            }
        Graph->NotifyGraphChanged();
    }
    if(Patched!=1)return FString::Printf(TEXT("FAIL: expected one BeginPlay, got %d"),Patched);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);FKismetEditorUtilities::CompileBlueprint(Blueprint);
    return FString::Printf(TEXT("PASS: baked=%d pool=%d BeginPlay=%d"),Catalog->Rooms.Num(),Catalog->RoomPool.Num(),Patched);
#else
    return TEXT("FAIL: editor required");
#endif
}

FString UMemoryRoomPlanner::ValidatePlans(UMemoryRoomCatalog* Catalog,int32 Iterations,int32 AdditionalRooms)
{
    using namespace MemoryRoomPlanning;
    if(!Catalog || Iterations<1 || Iterations>10000)return TEXT("FAIL: invalid validation inputs");
    int32 Rejected=0,Backtracks=0;
    for(int32 Seed=0;Seed<Iterations;Seed++)
    {
        FSearch Search(*Catalog,Seed);
        const FTransform Origin(FRotator(0,(Seed%4)*90.f,0),FVector(1234,-5678,100));
        if(!Search.Plan(AdditionalRooms+1,Origin) || !Search.Verify())return FString::Printf(TEXT("FAIL: seed=%d rooms=%d target=%d"),Seed,Search.Rooms.Num(),AdditionalRooms+1);
        Rejected+=Search.Rejected;Backtracks+=Search.Backtracks;
    }
    // A terminal-room choice before the target must be undone, then replaced
    // with an extendable room. This fixture forces real search backtracking.
    UMemoryRoomCatalog* Fixture=NewObject<UMemoryRoomCatalog>();Fixture->StartRoom=0;Fixture->RoomPool={1,2};
    FMemoryRoomDefinition Extendable;FMemoryRoomFootprint B;B.LocalTransform=FTransform(FVector(50,0,0));B.HalfExtent=FVector(50,40,10);Extendable.Footprints.Add(B);Extendable.Exits.Add(FTransform(FVector(100,0,0)));
    FMemoryRoomDefinition Terminal=Extendable;Terminal.Exits.Reset();Fixture->Rooms={Extendable,Terminal,Extendable};
    int32 ForcedBacktracks=0;
    for(int32 Seed=0;Seed<32;Seed++)
    {
        FSearch Search(*Fixture,Seed);
        if(!Search.Plan(3,FTransform::Identity) || !Search.Verify())return TEXT("FAIL: dead-end backtracking fixture");
        ForcedBacktracks+=Search.Backtracks;
    }
    if(!ForcedBacktracks)return TEXT("FAIL: backtracking not exercised");
    // Fixed existing geometry must reject a candidate before any actor spawn.
    FSearch Blocked(*Fixture,0);
    const FPlacementBox Obstacle{FTransform(FVector(150,0,0)),FVector(50,40,10)};
    if(Blocked.Plan(2,FTransform::Identity,{Obstacle}))return TEXT("FAIL: blocked-layout accepted");
    return FString::Printf(TEXT("PASS: seeds=%d rooms_per_plan=%d overlaps=0 nonunit_scale=0 rejected=%d backtracks=%d forced_backtracks=%d blocked_layout=rejected"),Iterations,AdditionalRooms+1,Rejected,Backtracks,ForcedBacktracks);
}

bool UMemoryRoomPlanner::BuildStagePlan(UMemoryRoomCatalog* Catalog, int32 Stage, int32 Count, int32 Seed,
    const FTransform& Origin, TArray<FMemoryChapterPlacement>& Rooms, TArray<FTransform>& Caps, FString& Failure, TArray<int32>* CapRooms)
{
    using namespace MemoryRoomPlanning;
    Rooms.Reset(); Caps.Reset(); Failure.Reset(); if(CapRooms)CapRooms->Reset();
    if(!Catalog || !Catalog->Stages.IsValidIndex(Stage-1))
    { Failure=TEXT("Missing stage manifest"); return false; }
    const FMemoryStageRoomList& List=Catalog->Stages[Stage-1];
    const FString Expected=FString(TEXT("/Game/PROCEEDDURALDUNGEON/"))+
        (Stage==1?TEXT("童年时期"):Stage==2?TEXT("青年时期"):TEXT("老年时期"));
    if(List.SourceDirectory!=Expected || List.RoomClasses.IsEmpty())
    { Failure=TEXT("Missing or empty stage directory: ")+Expected; return false; }
    TStrongObjectPtr<UMemoryRoomCatalog> Active(DuplicateObject<UMemoryRoomCatalog>(Catalog,GetTransientPackage()));
    Active->RoomPool.Reset();
    TSet<FString> Unique;
    for(const TSoftClassPtr<AActor>& Reference:List.RoomClasses)
    {
        const FString Path=Reference.ToSoftObjectPath().ToString();
        if(!Path.StartsWith(Expected+TEXT("/")) || Unique.Contains(Path))
        { Failure=TEXT("Invalid or duplicate stage source: ")+Path; return false; }
        Unique.Add(Path);
        UClass* Class=Reference.LoadSynchronous();
        const int32 Index=Active->Rooms.IndexOfByPredicate([Class](const FMemoryRoomDefinition& R){return Class && R.RoomClass==Class;});
        if(!Class || !Active->Rooms.IsValidIndex(Index) || Active->Rooms[Index].Footprints.IsEmpty())
        { Failure=TEXT("Unloaded room or missing footprint: ")+Path; return false; }
        Active->RoomPool.Add(Index);
    }
    const int32 Target=FMath::Max(Count,Active->RoomPool.Num());
    if(Target<1 || Target>256){Failure=TEXT("Invalid target room count");return false;}
    TArray<int32> StartCandidates;
    for(int32 Index:Active->RoomPool)if(Target==1 ||
        (!Active->Rooms[Index].Exits.IsEmpty() && CanConnectThroughChapterRoom(Active->Rooms[Index])))StartCandidates.Add(Index);
    if(StartCandidates.IsEmpty()){Failure=TEXT("No extendable stage entry room");return false;}
    for(int32 Attempt=0;Attempt<24;++Attempt)
    {
        FRandomStream Order(Seed+Attempt*7919);
        Active->StartRoom=StartCandidates[Order.RandRange(0,StartCandidates.Num()-1)];
        FSearch Search(*Active,Seed+Attempt*7919);
        Search.bRequireCoverage=true;Search.bUseChapterRoomScales=true;Search.Limit=250000;
        if(!Search.Plan(Target,Origin) || !Search.Verify())continue;
        for(const FPlacement& P:Search.Rooms)
        {
            FMemoryChapterPlacement& Row=Rooms.AddDefaulted_GetRef();
            Row.RoomClass=Active->Rooms[P.Definition].RoomClass;Row.Transform=P.Transform;
            Row.ParentRoom=P.Parent;Row.ParentExit=P.ParentExit;
        }
        for(const FExit& E:Search.Open)
        {
            const FPlacement& Parent=Search.Rooms[E.Room];
            Caps.Add(Active->Rooms[Parent.Definition].Exits[E.Exit]*Parent.Transform);
            if(CapRooms)CapRooms->Add(E.Room);
        }
        UE_LOG(LogTemp,Display,TEXT("V13_ROOM_PLAN stage=%d directory=%s seed=%d expected_types=%d rooms=%d coverage=100 caps=%d backtracks=%d"),
            Stage,*Expected,Seed+Attempt*7919,Unique.Num(),Rooms.Num(),Caps.Num(),Search.Backtracks);
        return true;
    }
    Failure=FString::Printf(TEXT("Stage %d exhausted 24 planning attempts; required types:"),Stage);
    for(const TSoftClassPtr<AActor>& C:List.RoomClasses)Failure+=TEXT(" ")+C.ToSoftObjectPath().ToString();
    UE_LOG(LogTemp,Error,TEXT("V13_ROOM_PLAN_FAILED %s"),*Failure);
    return false;
}
bool UMemoryRoomPlanner::RestoreStageCaps(const UMemoryRoomCatalog& Catalog, int32 Stage, int32 Count,
    const TArray<FMemoryChapterPlacement>& Rooms, TArray<FTransform>& Caps, TArray<int32>& CapRooms, FString& Failure)
{
    using namespace MemoryRoomPlanning;
    if (!Catalog.Stages.IsValidIndex(Stage-1)) { Failure=TEXT("Invalid recorded chapter stage"); return false; }
    const auto& Manifest=Catalog.Stages[Stage-1].RoomClasses;
    const int32 Target=FMath::Max(Count,Manifest.Num());
    if (Manifest.IsEmpty() || Target<1 || Target>256 || Rooms.Num()!=Target)
    {
        Failure=TEXT("Recorded chapter room count does not match the stage");
        return false;
    }
    TSet<FString> StageClasses, Seen;
    for (const auto& Ref : Manifest) StageClasses.Add(Ref.ToSoftObjectPath().ToString());
    TSet<FIntPoint> Connections;
    FSearch Search(Catalog,0);
    Search.Target=Target;
    Search.bUseChapterRoomScales=true;
    for (int32 I=0; I<Rooms.Num(); ++I)
    {
        const FMemoryChapterPlacement& P=Rooms[I];
        const FString Path=P.RoomClass ? P.RoomClass->GetPathName() : FString();
        const int32 Definition=Catalog.Rooms.IndexOfByPredicate([&](const FMemoryRoomDefinition& D){ return D.RoomClass==P.RoomClass; });
        if (!StageClasses.Contains(Path) || Definition==INDEX_NONE || Catalog.Rooms[Definition].Footprints.IsEmpty() ||
            (I==0 && (P.ParentRoom!=INDEX_NONE || P.ParentExit!=INDEX_NONE)))
        {
            Failure=FString::Printf(TEXT("Invalid recorded stage %d room %d: %s"),Stage,I,*Path);
            return false;
        }
        if (I>0)
        {
            const FIntPoint Port(P.ParentRoom,P.ParentExit);
            if (!Search.Rooms.IsValidIndex(P.ParentRoom) || Connections.Contains(Port) ||
                !Catalog.Rooms[Search.Rooms[P.ParentRoom].Definition].Exits.IsValidIndex(P.ParentExit))
            {
                Failure=FString::Printf(TEXT("Invalid or already occupied recorded portal at room %d"),I);
                return false;
            }
            Connections.Add(Port);
        }
        Search.Rooms.Add({Definition,P.Transform,P.ParentRoom,P.ParentExit});
        Seen.Add(Path);
    }
    // Reuse the planner's scale, door fit and oriented footprint overlap tests.
    if (Seen.Num()!=StageClasses.Num() || !Search.Verify())
    {
        Failure=TEXT("Recorded room coverage, scale, geometry or portal alignment no longer matches the catalog");
        return false;
    }
    Caps.Reset();
    CapRooms.Reset();
    for (int32 I=0; I<Search.Rooms.Num(); ++I)
    {
        const FPlacement& P=Search.Rooms[I];
        const auto& Exits=Catalog.Rooms[P.Definition].Exits;
        for (int32 E=0; E<Exits.Num(); ++E)
            if (!Connections.Contains(FIntPoint(I,E)))
            {
                Caps.Add(Exits[E]*P.Transform);
                CapRooms.Add(I);
            }
    }
    Failure.Reset();
    return true;
}

FString UMemoryRoomPlanner::ValidateStagePlans(UMemoryRoomCatalog* Catalog,int32 Iterations)
{
    if(!Catalog || Catalog->Stages.Num()!=3 || Iterations<1 || Iterations>1000)return TEXT("FAIL: expected three nonempty stage manifests");
    for(int32 Stage=1;Stage<=3;++Stage)for(int32 I=0;I<Iterations;++I)
    {
        TArray<FMemoryChapterPlacement> Rooms;TArray<FTransform> Caps;FString Failure;
        if(!BuildStagePlan(Catalog,Stage,Catalog->Stages[Stage-1].RoomClasses.Num()+I%3,7919*I+113,
            FTransform(FRotator(0,I*90.f,0),FVector(60000,Stage*200000,0)),Rooms,Caps,Failure))return TEXT("FAIL: ")+Failure;
    }
    return FString::Printf(TEXT("PASS: stages=3 seeds_per_stage=%d complete_coverage=100 overlaps=0 chapter_room_scales=verified caps=all_unused_exits"),Iterations);
}
