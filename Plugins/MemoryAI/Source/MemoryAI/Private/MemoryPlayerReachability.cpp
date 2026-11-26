#include "MemoryPlayerReachability.h"
#include "MemorySpiritMovement.h"
#include "MemoryChapterPCG.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformTime.h"

bool FMemoryPlayerReachability::Begin(AMemoryChapterPCG& Chapter, AActor& EntryRoom, FString& Error)
{
    World = Chapter.GetWorld();
    Player = UGameplayStatics::GetPlayerCharacter(World, 0);
    Movement = Player ? Player->GetCharacterMovement() : nullptr;
    if (!Player || !Player->GetCapsuleComponent() || !Movement)
    {
        Error = TEXT("Chapter has no walking player capsule"); return false;
    }
    UCapsuleComponent* Component = Player->GetCapsuleComponent();
    Radius = Component->GetScaledCapsuleRadius();
    Half = Component->GetScaledCapsuleHalfHeight();
    Step = FMath::Max(0.f, Movement->MaxStepHeight);
    Grid = FMath::Clamp(Radius * 1.55, 48., 76.);
    Capsule = FCollisionShape::MakeCapsule(Radius, Half);
    Channel = Component->GetCollisionObjectType();
    Response = FCollisionResponseParams(Component->GetCollisionResponseToChannels());
    Params = FCollisionQueryParams(SCENE_QUERY_STAT(MemoryPlayerWalk), Component->bTraceComplexOnMove);
    for (TActorIterator<APawn> It(World); It; ++It) Params.AddIgnoredActor(*It);
    int32 EntryIndex = INDEX_NONE;
    for (const FMemoryChapterPlacement& P : Chapter.PlannedRooms)
    {
        const auto* Match = Chapter.Rooms.FindByPredicate([&](const AActor* A)
            { return A->GetClass() == P.RoomClass && A->GetActorLocation().Equals(P.Transform.GetLocation(), 1.); });
        const FMemoryRoomDefinition* Def = Chapter.Catalog->Rooms.FindByPredicate([&](const FMemoryRoomDefinition& D)
            { return D.RoomClass == P.RoomClass; });
        if (!Match || !Def || Def->Footprints.IsEmpty()) { Error = TEXT("Missing player room footprint"); return false; }
        int32 Index = Rooms.AddDefaulted();
        FRoom& R = Rooms[Index];
        R.Actor = Match->Get();
        if (R.Actor == &EntryRoom) EntryIndex = Index;
        for (const FMemoryRoomFootprint& F : Def->Footprints)
            R.Areas.Add({F.LocalTransform * P.Transform, F.HalfExtent});
    }
    for (int32 Child = 1; Child < Rooms.Num(); ++Child)
    {
        const FMemoryChapterPlacement& P = Chapter.PlannedRooms[Child];
        if (!Chapter.PlannedRooms.IsValidIndex(P.ParentRoom)) { Error = TEXT("Missing parent room"); return false; }
        const FMemoryChapterPlacement& Parent = Chapter.PlannedRooms[P.ParentRoom];
        const auto* Def = Chapter.Catalog->Rooms.FindByPredicate([&](const FMemoryRoomDefinition& D)
            { return D.RoomClass == Parent.RoomClass; });
        if (!Def || !Def->Exits.IsValidIndex(P.ParentExit)) { Error = TEXT("Missing parent doorway"); return false; }
        const FTransform Door = Def->Exits[P.ParentExit] * Parent.Transform;
        const double Width = FMath::Max(100., Chapter.Catalog->BoundaryCapWidth * .5 * FMath::Abs(Door.GetScale3D().Y));
        const int32 Link = Links.Add({P.ParentRoom, Child, Door.GetLocation(), Door.GetRotation().GetForwardVector().GetSafeNormal2D(), Width, false});
        Rooms[P.ParentRoom].Links.Add(Link);
        Rooms[Child].Links.Add(Link);
    }
#if !UE_BUILD_SHIPPING
    if (!Chapter.bUsingFallbackLayout && Links.Num() && FParse::Param(FCommandLine::Get(), TEXT("MemoryBlockChapterDoor")))
    {
        const FLink& L = Links[0];
        UBoxComponent* Wall = NewObject<UBoxComponent>(&Chapter);
        Chapter.AddInstanceComponent(Wall);
        Wall->SetupAttachment(Chapter.GetRootComponent());
        Wall->SetBoxExtent(FVector(55., L.HalfWidth + 160., 900.));
        Wall->SetCollisionProfileName(TEXT("BlockAll"));
        Wall->SetCanEverAffectNavigation(false);
        Wall->SetGenerateOverlapEvents(false);
        Wall->RegisterComponent();
        Wall->SetWorldLocationAndRotation(L.Center + FVector(0,0,120), L.Forward.Rotation());
        UE_LOG(LogTemp, Display, TEXT("MEMORY_TEST_BLOCKED_DOOR %s -> %s"), *Rooms[L.Parent].Actor->GetName(), *Rooms[L.Child].Actor->GetName());
    }
#endif
    Origin = Chapter.EntryTransform.GetLocation();
    if (EntryIndex == INDEX_NONE || !AreaContains(EntryIndex, Origin, 5.))
    {
        EntryIndex = INDEX_NONE;
        for (int32 I=0; I<Rooms.Num(); ++I) if (AreaContains(I, Origin, 5.)) { EntryIndex=I; break; }
    }
    FVector Feet;
    if (EntryIndex == INDEX_NONE || !Land(Origin, Origin.Z - Half, 8., Step + 16., Feet))
    { Error = TEXT("Chapter entry is outside the authored floor or player capsule cannot stand"); return false; }
    Visit(EntryIndex, FIntPoint::ZeroValue, Feet);
    return true;
}

bool FMemoryPlayerReachability::Land(const FVector& XY, double LastZ, double Up, double Down, FVector& Floor) const
{
    const FVector Base(XY.X, XY.Y, LastZ + Half);
    const FVector Bottom = Base - FVector(0,0,Down + 2.);
    auto Probe = [&](double Lift)
    {
        FHitResult Hit;
        if (!World->SweepSingleByChannel(Hit, Base + FVector(0,0,Lift + 2.), Bottom, FQuat::Identity, Channel, Capsule, Params, Response)
            || Hit.bStartPenetrating || !Movement->IsWalkable(Hit)) return false;
        Floor = Hit.Location - FVector(0,0,Half);
        return Floor.Z <= LastZ + Up + 1. && Floor.Z >= LastZ - Down - 1.;
    };
    return Probe(Up) || (Up > 3. && Probe(1.));
}

bool FMemoryPlayerReachability::CanWalk(const FVector& From, const FVector& To) const
{
    const FVector Offset(0,0,Half + 2.2);
    FHitResult Hit;
    auto Blocked = [&](const FVector& A, const FVector& B)
    { return World->SweepSingleByChannel(Hit, A + Offset, B + Offset, FQuat::Identity, Channel, Capsule, Params, Response); };
    if (!Blocked(From, To)) return true;
    if (Hit.bStartPenetrating || !Hit.Component.IsValid() || !Hit.Component->CanCharacterStepUp(Player)) return false;
    // Walk up a riser only when there is room to lift the whole capsule and return onto the target support.
    const double LiftZ = FMath::Max(From.Z, To.Z) + FMath::Max(0., Step - FMath::Max(0., To.Z - From.Z));
    const FVector RaisedFrom(From.X,From.Y,LiftZ), RaisedTo(To.X,To.Y,LiftZ);
    return !Blocked(From, RaisedFrom) && !Blocked(RaisedFrom, RaisedTo) && !Blocked(RaisedTo, To);
}

bool FMemoryPlayerReachability::StepTo(const FVector& From, const FVector& XY, FVector& To) const
{
    // The midpoint also needs walkable support. This prevents a capsule sweep across open air
    // from certifying a doorway between two disconnected floor slabs.
    FVector Mid;
    if (!Land((From+XY)*.5, From.Z, Step, Step, Mid) || !CanWalk(From, Mid)) return false;
    return Land(XY, Mid.Z, Step, Step, To) && CanWalk(Mid, To);
}

bool FMemoryPlayerReachability::AreaContains(int32 Room, const FVector& Point, double Margin) const
{
    for (const FArea& A : Rooms[Room].Areas)
    {
        const FVector Local = A.Pose.InverseTransformPosition(Point);
        const FVector Scale = A.Pose.GetScale3D().GetAbs();
        if ((FMath::Abs(Local.X)-A.Extent.X)*Scale.X <= Margin && (FMath::Abs(Local.Y)-A.Extent.Y)*Scale.Y <= Margin) return true;
    }
    return false;
}

bool FMemoryPlayerReachability::AtPortal(const FLink& L, const FVector& P, double Depth) const
{
    const FVector D = P-L.Center;
    return FMath::Abs(FVector::DotProduct(D, L.Forward)) <= Depth &&
        FMath::Abs(D.X*L.Forward.Y-D.Y*L.Forward.X) <= L.HalfWidth;
}

bool FMemoryPlayerReachability::Seen(int32 Room, FIntPoint Cell, double Height) const
{
    const auto* H = Rooms[Room].Heights.Find(Cell);
    return H && H->ContainsByPredicate([&](float Known) {return FMath::Abs(Known-Height) < FMath::Max(12., Step+2.);});
}

void FMemoryPlayerReachability::Visit(int32 Room, FIntPoint Cell, const FVector& Floor)
{
    FRoom& R = Rooms[Room];
    R.Heights.FindOrAdd(Cell).Add(Floor.Z);
    Queue.Add({Room,Cell,Floor,Cursor-1});
    if (AreaContains(Room,Floor,-Radius) && !R.Links.ContainsByPredicate([&](int32 I){return AtPortal(Links[I],Floor,Radius*2.5);}))
        R.Floors.Add(Floor);
}

void FMemoryPlayerReachability::Expand(const FNode& Node)
{
    static const FIntPoint Dirs[] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
    const FRoom& R = Rooms[Node.Room];
    for (FIntPoint Dir : Dirs)
    {
        const FIntPoint Cell = Node.Cell + Dir;
        const FVector XY(Origin.X+Cell.X*Grid, Origin.Y+Cell.Y*Grid, Node.Floor.Z);
        bool Inside = AreaContains(Node.Room,XY,0.);
        TArray<int32,TInlineAllocator<2>> Crossings;
        for (int32 Id : R.Links)
        {
            const FLink& L = Links[Id];
            if (!AtPortal(L,XY,Grid*3.)) continue;
            const bool Parent = Node.Room==L.Parent;
            const double Sign = Parent ? 1. : -1.;
            const double OldD = Sign * FVector::DotProduct(Node.Floor-L.Center,L.Forward);
            const double NewD = Sign * FVector::DotProduct(XY-L.Center,L.Forward);
            if (NewD<=.01) Inside=true;
            if (OldD<=.01 && NewD>=-.01 && NewD>OldD+.01)
            {
                const FVector At = FMath::Lerp(Node.Floor,XY,FMath::Clamp(-OldD/(NewD-OldD),0.,1.));
                const int32 Other = Parent ? L.Child : L.Parent;
                if (AtPortal(L,At,1.) && (!L.bCrossed || !Seen(Other,Cell,Node.Floor.Z))) Crossings.Add(Id);
            }
        }
        const bool NeedInside = Inside && !Seen(Node.Room,Cell,Node.Floor.Z);
        if (!NeedInside && Crossings.IsEmpty()) continue;
        FVector Ground;
        if (!StepTo(Node.Floor,XY,Ground)) continue;
        if (NeedInside && !Seen(Node.Room,Cell,Ground.Z)) Visit(Node.Room,Cell,Ground);
        for (int32 Id : Crossings)
        {
            FLink& L = Links[Id];
            const int32 Other = L.Parent == Node.Room ? L.Child : L.Parent;
            L.bCrossed=true;
            if (!Seen(Other,Cell,Ground.Z)) Visit(Other,Cell,Ground);
        }
    }
}

FMemoryPlayerReachability::EStatus FMemoryPlayerReachability::Advance(double TimeBudget, FString& Report)
{
    const double End = FPlatformTime::Seconds()+TimeBudget;
    while (Cursor<Queue.Num() && FPlatformTime::Seconds()<End)
    {
        // Expand appends to Queue; take a copy before its storage can grow.
        const FNode N = Queue[Cursor++];
        Expand(N);
    }
    if (Cursor<Queue.Num()) return EStatus::Working;
    const FLink* Missing = Links.FindByPredicate([](const FLink& L){return !L.bCrossed;});
    const FRoom* Empty = Rooms.FindByPredicate([](const FRoom& R){return R.Floors.IsEmpty();});
    if (Missing || Empty)
    {
        const auto* A = Missing ? Rooms[Missing->Parent].Actor : nullptr;
        const auto* B = Missing ? Rooms[Missing->Child].Actor : Empty->Actor;
        Report = FString::Printf(TEXT("No capsule walk route: first unverified seam=%s -> %s position=%s reached=%d/%d nodes=%d"), *GetNameSafe(A),*GetNameSafe(B),
            Missing ? *Missing->Center.ToCompactString() : TEXT("interior"), Rooms.FilterByPredicate([](const FRoom& R){return !R.Floors.IsEmpty();}).Num(), Rooms.Num(), Queue.Num());
        return EStatus::Failed;
    }
    Report = FString::Printf(TEXT("player_walk rooms=%d seams=%d nodes=%d"),Rooms.Num(),Links.Num(),Queue.Num());
    return EStatus::Passed;
}

const TArray<FVector>& FMemoryPlayerReachability::Floors(const AActor* Actor) const
{
    static const TArray<FVector> Empty;
    const FRoom* Room = Rooms.FindByPredicate([Actor](const FRoom& R){return R.Actor==Actor;});
    return Room ? Room->Floors : Empty;
}

bool FMemoryPlayerReachability::Reaches(const AActor* Actor, const FVector& Point) const
{
    const TArray<FVector>& Reachable = Floors(Actor);
    for (const FVector& From : Reachable)
    {
        if (FVector::DistSquared2D(From,Point)>FMath::Square(Grid*1.45) || FMath::Abs(From.Z-Point.Z)>Step+8.) continue;
        FVector Actual;
        if (FVector::DistSquared2D(From,Point)<.25 && FMath::Abs(From.Z-Point.Z)<2.) return true;
        if (StepTo(From,Point,Actual) && FMath::Abs(Actual.Z-Point.Z)<8.) return true;
    }
    return false;
}

bool FMemoryPlayerReachability::FindSpiritDetour(const AMemorySpirit& Spirit,const FVector& From,const FVector& To,TArray<FVector>& Out) const
{
    // Attach each end to a nearby node with a physically clear connecting leg.
    auto Attach=[&](const FVector& End)
    {
        TArray<TPair<double,int32>> Neighbors;
        for(int32 I=0; I<Queue.Num(); ++I)
        {
            const double D=FVector::DistSquared(End,Queue[I].Floor);
            if(D<FMath::Square(1200.))Neighbors.Emplace(D,I);
        }
        Neighbors.Sort([](const auto& A,const auto& B){return A.Key<B.Key;});
        for(const auto& Candidate:Neighbors)
        {
            FVector Floor;
            if(MemorySpiritMovement::FindFloor(Spirit,Queue[Candidate.Value].Floor,Floor,220.) &&
               MemorySpiritMovement::CanWalkStraight(Spirit,End,Floor))return Candidate.Value;
        }
        return int32(INDEX_NONE);
    };
    const int32 First=Attach(From),Last=Attach(To);
    if(First==INDEX_NONE || Last==INDEX_NONE)return false;
    TArray<int32> A,B;
    for(int32 I=First;I!=INDEX_NONE;I=Queue[I].Parent)A.Add(I);
    for(int32 I=Last;I!=INDEX_NONE;I=Queue[I].Parent)B.Add(I);
    int32 Common=INDEX_NONE;
    while(!A.IsEmpty() && !B.IsEmpty() && A.Last()==B.Last()){Common=A.Pop();B.Pop();}
    if(Common==INDEX_NONE)return false;
    A.Add(Common);
    for(int32 I=B.Num()-1;I>=0;--I)A.Add(B[I]);
    TArray<FVector> Steps;
    Steps.Add(From);
    for(int32 I:A)
    {
        FVector Floor;
        if(!MemorySpiritMovement::FindFloor(Spirit,Queue[I].Floor,Floor,220.))return false;
        Steps.Add(Floor);
    }
    Steps.Add(To);

    // Remove intermediate tree nodes as long as the actual capsule still clears walls.
    Out.Reset();
    Out.Add(From);
    int32 Anchor=0;
    for(int32 I=1;I<Steps.Num();++I)
    {
        if(MemorySpiritMovement::CanWalkStraight(Spirit,Steps[Anchor],Steps[I]))continue;
        if(I==Anchor+1 || !MemorySpiritMovement::CanWalkStraight(Spirit,Steps[I-1],Steps[I]))return false;
        Out.Add(Steps[I-1]);
        Anchor=I-1;
    }
    Out.Add(To);
    return true;
}
