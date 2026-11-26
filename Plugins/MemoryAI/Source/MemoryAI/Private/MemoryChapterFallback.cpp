#include "MemoryChapterFallback.h"
#include "MemoryChapterPCG.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
using FJson = TSharedPtr<FJsonObject>;
using FValues = TArray<TSharedPtr<FJsonValue>>;

bool ReadNumbers(const FValues& Values, TArrayView<double> Out)
{
    if (Values.Num() != Out.Num()) return false;
    for (int32 I = 0; I < Out.Num(); ++I)
        if (!Values[I] || !Values[I]->TryGetNumber(Out[I]) || !FMath::IsFinite(Out[I])) return false;
    return true;
}

bool ReadPosition(const FValues& Numbers, FVector& Out)
{
    double V[3];
    if (!ReadNumbers(Numbers, MakeArrayView(V))) return false;
    Out = FVector(V[0], V[1], V[2]);
    return true;
}

bool ReadTransform(const FJson& Object, FTransform& Out)
{
    const FValues *Position = nullptr, *Rotation = nullptr, *Scale = nullptr;
    FVector T, S;
    double Q[4];
    if (!Object || !Object->TryGetArrayField(TEXT("position"), Position) || !ReadPosition(*Position,T)
        || !Object->TryGetArrayField(TEXT("rotation"),Rotation) || !ReadNumbers(*Rotation, MakeArrayView(Q))
        || !Object->TryGetArrayField(TEXT("scale"),Scale) || !ReadPosition(*Scale,S)) return false;
    const FQuat Quat(Q[0], Q[1], Q[2], Q[3]);
    if (!Quat.IsNormalized() || S.GetMin() <= 0.) return false;
    Out = FTransform(Quat, T, S);
    return true;
}

#if !UE_BUILD_SHIPPING
FValues Numbers(std::initializer_list<double> List)
{
    FValues Result;
    for (double V : List) Result.Add(MakeShared<FJsonValueNumber>(V));
    return Result;
}
FValues PositionArray(const FVector& P) { return Numbers({P.X,P.Y,P.Z}); }

FValues FixedPickupPoints(const TArray<FVector>& Samples, const FTransform& Room)
{
    // Choose only measured positions. Start near the middle of the walkable
    // area, then keep well-separated alternatives for each item placement.
    FVector Mean=FVector::ZeroVector;
    for (const FVector& Floor : Samples) Mean+=Floor;
    Mean/=double(Samples.Num());
    int32 Next=0;
    for (int32 I=1; I<Samples.Num(); ++I)
        if (FVector::DistSquared(Samples[I],Mean)<FVector::DistSquared(Samples[Next],Mean)) Next=I;
    TArray<double> Nearest;
    Nearest.Init(TNumericLimits<double>::Max(),Samples.Num());
    FValues Points;
    while (Points.Num()<16)
    {
        const FVector& Selected=Samples[Next];
        Points.Add(MakeShared<FJsonValueArray>(PositionArray(Room.InverseTransformPosition(Selected))));
        Next=0;
        for (int32 I=0; I<Samples.Num(); ++I)
        {
            Nearest[I]=FMath::Min(Nearest[I],FVector::DistSquared2D(Samples[I],Selected));
            if (Nearest[I]>Nearest[Next]) Next=I;
        }
        if (Nearest[Next]<1.) break;
    }
    return Points;
}

TSharedRef<FJsonObject> TransformObject(const FTransform& T)
{
    const FQuat Q = T.GetRotation();
    TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
    Object->SetArrayField(TEXT("position"), PositionArray(T.GetLocation()));
    Object->SetArrayField(TEXT("rotation"), Numbers({Q.X,Q.Y,Q.Z,Q.W}));
    Object->SetArrayField(TEXT("scale"), PositionArray(T.GetScale3D()));
    return Object;
}
#endif
}

bool FMemoryChapterFallback::Load(const UMemoryRoomCatalog& Catalog, int32 Stage, int32 TargetRooms, const FTransform& Origin,
    TArray<FMemoryChapterPlacement>& Rooms, TArray<FTransform>& Caps, TArray<int32>& CapRoomIndices,
    TArray<TArray<FVector>>& ItemFloors, FTransform& Entry, FString& Failure)
{
    const FString Filename = FPaths::ProjectContentDir() / TEXT("WJYcomponent/Narrative/ChapterFallbacks")
        / FString::Printf(TEXT("Stage_%d.json"), Stage);
    FString Text;
    FJson Root;
    if (!FFileHelper::LoadFileToString(Text, *Filename) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root)
    {
        Failure = TEXT("Cannot read recorded chapter: ") + Filename;
        return false;
    }
    const FJson* EntryObject = nullptr;
    const FValues* Records = nullptr;
    int32 Format, RecordedStage;
    FTransform LocalEntry;
    if (!Root->TryGetNumberField(TEXT("version"),Format) || Format != 1 ||
        !Root->TryGetNumberField(TEXT("stage"),RecordedStage) || RecordedStage != Stage ||
        !Root->TryGetObjectField(TEXT("entry"),EntryObject) || !ReadTransform(*EntryObject,LocalEntry) ||
        !Root->TryGetArrayField(TEXT("rooms"),Records) || !Catalog.Stages.IsValidIndex(Stage-1) ||
        Records->Num() != FMath::Max(TargetRooms, Catalog.Stages[Stage-1].RoomClasses.Num()))
    {
        Failure = FString::Printf(TEXT("Recorded chapter %d does not match the active chapter definition or target room count"), Stage);
        return false;
    }
    TArray<FMemoryChapterPlacement> Result;
    TArray<TArray<FVector>> Floors;
    const auto& Manifest = Catalog.Stages[Stage-1].RoomClasses;
    for (int32 Index=0; Index<Records->Num(); ++Index)
    {
        const TSharedPtr<FJsonValue>& Record = (*Records)[Index];
        const FJson* RoomObject = nullptr;
        const FValues* Points = nullptr;
        FString ClassPath;
        FTransform Local;
        FMemoryChapterPlacement& Placement = Result.AddDefaulted_GetRef();
        if (!Record || !Record->TryGetObject(RoomObject) || !RoomObject || !*RoomObject ||
            !ReadTransform(*RoomObject, Local) || !(*RoomObject)->TryGetStringField(TEXT("class"), ClassPath) ||
            !(*RoomObject)->TryGetNumberField(TEXT("parent"), Placement.ParentRoom) ||
            !(*RoomObject)->TryGetNumberField(TEXT("exit"), Placement.ParentExit) ||
            !(*RoomObject)->TryGetArrayField(TEXT("floors"),Points) || Points->IsEmpty())
        {
            Failure = FString::Printf(TEXT("Invalid recorded data for stage %d room %d"),Stage,Index);
            return false;
        }
        const auto* Ref = Manifest.FindByPredicate([&](const TSoftClassPtr<AActor>& C)
            { return C.ToSoftObjectPath().ToString() == ClassPath; });
        if (!Ref || !(Placement.RoomClass=Ref->LoadSynchronous()))
        {
            Failure = TEXT("Recorded room missing from stage catalog: ") + ClassPath;
            return false;
        }
        Placement.Transform = Local * Origin;
        TArray<FVector>& WorldFloors = Floors.AddDefaulted_GetRef();
        for (const TSharedPtr<FJsonValue>& Point : *Points)
        {
            const FValues* Coordinates = nullptr;
            FVector LocalFloor;
            if (!Point || !Point->TryGetArray(Coordinates) || !ReadPosition(*Coordinates,LocalFloor))
            {
                Failure = TEXT("Invalid recorded pickup floor: ") + ClassPath;
                return false;
            }
            WorldFloors.Add(Placement.Transform.TransformPosition(LocalFloor));
        }
    }
    TArray<FTransform> RestoredCaps;
    TArray<int32> RestoredCapOwners;
    if (!UMemoryRoomPlanner::RestoreStageCaps(Catalog,Stage,TargetRooms,Result,RestoredCaps,RestoredCapOwners,Failure)) return false;
    Rooms=MoveTemp(Result);
    Caps=MoveTemp(RestoredCaps);
    CapRoomIndices=MoveTemp(RestoredCapOwners);
    ItemFloors=MoveTemp(Floors);
    Entry=LocalEntry * Origin;
    Failure.Reset();
    return true;
}

#if !UE_BUILD_SHIPPING
bool FMemoryChapterFallback::SaveCandidate(const AMemoryChapterPCG& Chapter, const FString& Filename, FString& Failure)
{
    TArray<FTransform> UnusedCaps;
    TArray<int32> UnusedOwners;
    if (!Chapter.bReady || !Chapter.Catalog ||
        !UMemoryRoomPlanner::RestoreStageCaps(*Chapter.Catalog,Chapter.Stage,Chapter.TargetRooms,Chapter.PlannedRooms,
            UnusedCaps,UnusedOwners,Failure)) return false;
    TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
    Root->SetNumberField(TEXT("version"),1);
    Root->SetNumberField(TEXT("stage"),Chapter.Stage);
    Root->SetNumberField(TEXT("source_seed"),Chapter.Seed);
    const FTransform Origin=Chapter.GetActorTransform();
    Root->SetObjectField(TEXT("entry"),TransformObject(Chapter.EntryTransform.GetRelativeTransform(Origin)));
    FValues Records;
    for (const FMemoryChapterPlacement& Placement : Chapter.PlannedRooms)
    {
        const auto* Spawned = Chapter.Rooms.FindByPredicate([&](const TObjectPtr<AActor>& Room)
            { return IsValid(Room) && Room->GetClass()==Placement.RoomClass &&
                Room->GetActorTransform().Equals(Placement.Transform,.1); });
        if (!Spawned)
        {
            Failure = TEXT("Missing spawned instance: ") + Placement.RoomClass->GetPathName();
            return false;
        }
        const auto& Samples=Chapter.GetPlayerWalkFloors(Spawned->Get());
        if (Samples.IsEmpty())
        {
            Failure = TEXT("No physically verified pickup positions: ") + Placement.RoomClass->GetPathName();
            return false;
        }
        TSharedRef<FJsonObject> Record=TransformObject(Placement.Transform.GetRelativeTransform(Origin));
        Record->SetStringField(TEXT("class"),Placement.RoomClass->GetPathName());
        Record->SetNumberField(TEXT("parent"),Placement.ParentRoom);
        Record->SetNumberField(TEXT("exit"),Placement.ParentExit);
        Record->SetArrayField(TEXT("floors"),FixedPickupPoints(Samples,Placement.Transform));
        Records.Add(MakeShared<FJsonValueObject>(Record));
    }
    Root->SetArrayField(TEXT("rooms"),MoveTemp(Records));
    FString Text;
    const auto Writer=TJsonWriterFactory<>::Create(&Text);
    if (!FJsonSerializer::Serialize(Root,Writer) ||
        !IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename),true) ||
        !FFileHelper::SaveStringToFile(Text,*Filename,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
    {
        Failure = TEXT("Could not write verified candidate: ") + Filename;
        return false;
    }
    Failure.Reset();
    return true;
}
#endif
