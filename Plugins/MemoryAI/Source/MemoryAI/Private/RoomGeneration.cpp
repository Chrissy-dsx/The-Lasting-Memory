#include "MemoryCharacters.h"
#include "Components/BoxComponent.h"
#include "Components/ArrowComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "UObject/UnrealType.h"
#if WITH_EDITOR
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"
#include "Engine/InheritableComponentHandler.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_CallFunction.h"
#include "K2Node_SpawnActorFromClass.h"
#include "K2Node_Self.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Editor.h"
#endif

namespace
{
bool IsPlacementBox(const UBoxComponent* Box)
{
    return Box && Box->GetName().StartsWith(TEXT("overlapbox"));
}
// Test room footprints directly, including rotated/scaled rooms. Ignore floor-height
// offsets because rooms belong to one connected layout, and tall walls may intersect
// even when the thin floor-level detector volumes do not intersect vertically.
bool FootprintsIntersect(const UBoxComponent* A,const UBoxComponent* B)
{
    const FTransform TA=A->GetComponentTransform(),TB=B->GetComponentTransform();
    const FVector EA=A->GetScaledBoxExtent(),EB=B->GetScaledBoxExtent();
    const FVector2D AX(TA.GetUnitAxis(EAxis::X)),AY(TA.GetUnitAxis(EAxis::Y));
    const FVector2D BX(TB.GetUnitAxis(EAxis::X)),BY(TB.GetUnitAxis(EAxis::Y));
    const FVector2D D(B->GetComponentLocation()-A->GetComponentLocation());
    const FVector2D Axes[4]={AX,AY,BX,BY};
    for(const FVector2D& Axis:Axes)
    {
        if(Axis.IsNearlyZero())continue;
        const float RA=EA.X*FMath::Abs(FVector2D::DotProduct(AX,Axis))+EA.Y*FMath::Abs(FVector2D::DotProduct(AY,Axis));
        const float RB=EB.X*FMath::Abs(FVector2D::DotProduct(BX,Axis))+EB.Y*FMath::Abs(FVector2D::DotProduct(BY,Axis));
        // Shared edges and tiny numerical errors at doorway seams are allowed.
        if(FMath::Abs(FVector2D::DotProduct(D,Axis))>=RA+RB-2.f)return false;
    }
    return true;
}
}

FTransform UMemoryAISetup::RoomSpawnTransform(const FTransform& ExitTransform)
{
    FTransform Result=ExitTransform;Result.SetScale3D(FVector::OneVector);return Result;
}
void UMemoryAISetup::GetRoomPlacementOverlaps(UPrimitiveComponent* Detector,TArray<UPrimitiveComponent*>& OutOverlappingComponents)
{
    OutOverlappingComponents.Reset();UBoxComponent* Candidate=Cast<UBoxComponent>(Detector);
    if(!IsPlacementBox(Candidate) || !Candidate->GetWorld())return;
    for(TActorIterator<AActor> It(Candidate->GetWorld());It;++It)
    {
        AActor* Other=*It;
        if(Other==Candidate->GetOwner() || Other->IsActorBeingDestroyed())continue;
        TArray<UBoxComponent*> Boxes;Other->GetComponents(Boxes);
        for(UBoxComponent* Box:Boxes)if(IsPlacementBox(Box) && FootprintsIntersect(Candidate,Box))OutOverlappingComponents.AddUnique(Box);
    }
}
FString UMemoryAISetup::ValidateGeneratedRooms(UObject* WorldContextObject)
{
    UWorld* W=GEngine->GetWorldFromContextObject(WorldContextObject,EGetWorldErrorMode::ReturnNull);
    if(!W)return TEXT("FAIL: no world");
    TArray<UBoxComponent*> Boxes;int32 BadScale=0,Disabled=0,OverlapPairs=0;
    for(TActorIterator<AActor> It(W);It;++It)
    {
        if(It->IsActorBeingDestroyed())continue;
        TArray<UBoxComponent*> Components;It->GetComponents(Components);
        bool IsRoom=false;
        for(UBoxComponent* Box:Components)if(IsPlacementBox(Box))
        {Boxes.Add(Box);IsRoom=true;if(Box->GetCollisionEnabled()==ECollisionEnabled::NoCollision)Disabled++;}
        if(IsRoom && !It->GetActorScale3D().Equals(FVector::OneVector,.001f))BadScale++;
    }
    for(int32 i=0;i<Boxes.Num();i++)for(int32 j=i+1;j<Boxes.Num();j++)if(Boxes[i]->GetOwner()!=Boxes[j]->GetOwner() && FootprintsIntersect(Boxes[i],Boxes[j]))OverlapPairs++;
    return FString::Printf(TEXT("rooms=%d nonunit_scale=%d disabled_detectors=%d overlap_pairs=%d"),Boxes.Num(),BadScale,Disabled,OverlapPairs);
}
void UMemoryAISetup::RetireBlockedExit(AActor* Generator)
{
    if(!Generator)return;
    FObjectPropertyBase* Selected=FindFProperty<FObjectPropertyBase>(Generator->GetClass(),TEXT("selected exits point"));
    FArrayProperty* Exits=FindFProperty<FArrayProperty>(Generator->GetClass(),TEXT("exits list"));
    if(!Selected || !Exits)return;
    UObject* Exit=Selected->GetObjectPropertyValue_InContainer(Generator);
    static TMap<TWeakObjectPtr<UObject>,int32> Failures;
    if(!Exit || ++Failures.FindOrAdd(Exit)<9)return;
    FObjectPropertyBase* Inner=CastField<FObjectPropertyBase>(Exits->Inner);if(!Inner)return;
    FScriptArrayHelper Array(Exits,Exits->ContainerPtrToValuePtr<void>(Generator));
    for(int32 i=Array.Num()-1;i>=0;i--)if(Inner->GetObjectPropertyValue(Array.GetRawPtr(i))==Exit)Array.RemoveValues(i);
}
FString UMemoryAISetup::RepairRoomGeneration(UObject* GeneratorObject,const TArray<UObject*>& RoomObjects)
{
#if WITH_EDITOR
    UBlueprint* Generator=Cast<UBlueprint>(GeneratorObject);if(!Generator)return TEXT("FAIL: missing generator blueprint");
    int32 Normalizers=0,Queries=0,Detectors=0;
    TArray<UEdGraph*> Graphs;Generator->GetAllGraphs(Graphs);
    for(UEdGraph* Graph:Graphs)
    {
        // Modify authoring graphs only, never transient compiler-generated graphs.
        if(!Generator->UbergraphPages.Contains(Graph))continue;
        const UEdGraphSchema_K2* Schema=GetDefault<UEdGraphSchema_K2>();
        const TArray<TObjectPtr<UEdGraphNode>> Nodes=Graph->Nodes;
        bool HasRetirement=false;
        for(UEdGraphNode* Node:Nodes)if(UK2Node_CallFunction* Call=Cast<UK2Node_CallFunction>(Node))if(Call->FunctionReference.GetMemberName()==GET_FUNCTION_NAME_CHECKED(UMemoryAISetup,RetireBlockedExit))HasRetirement=true;
        for(UEdGraphNode* Raw:Nodes)
        {
            if(UK2Node_SpawnActorFromClass* Spawn=Cast<UK2Node_SpawnActorFromClass>(Raw))
            {
                UEdGraphPin* Input=Spawn->FindPin(TEXT("SpawnTransform"));
                if(!Input || Input->LinkedTo.Num()!=1)continue;
                UEdGraphPin* Source=Input->LinkedTo[0];
                UK2Node_CallFunction* Existing=Cast<UK2Node_CallFunction>(Source->GetOwningNode());
                if(Existing && Existing->FunctionReference.GetMemberName()==GET_FUNCTION_NAME_CHECKED(UMemoryAISetup,RoomSpawnTransform))continue;
                UK2Node_CallFunction* Normalize=NewObject<UK2Node_CallFunction>(Graph);
                Graph->AddNode(Normalize,false,false);Normalize->CreateNewGuid();
                Normalize->SetFromFunction(StaticClass()->FindFunctionByName(GET_FUNCTION_NAME_CHECKED(UMemoryAISetup,RoomSpawnTransform)));
                Normalize->NodePosX=Spawn->NodePosX-220;Normalize->NodePosY=Spawn->NodePosY+260;
                Normalize->AllocateDefaultPins();Input->BreakAllPinLinks();
                check(Schema->TryCreateConnection(Source,Normalize->FindPinChecked(TEXT("ExitTransform"))));
                check(Schema->TryCreateConnection(Normalize->GetReturnValuePin(),Input));
                if(UEdGraphPin* Scale=Spawn->FindPin(TEXT("TransformScaleMethod")))Schema->TrySetDefaultValue(*Scale,TEXT("OverrideRootScale"));
                Normalizers++;
            }
            if(UK2Node_CallFunction* Call=Cast<UK2Node_CallFunction>(Raw))
            {
                if(Call->FunctionReference.GetMemberName()==TEXT("OpenLevel"))
                    if(UEdGraphPin* Level=Call->FindPin(TEXT("LevelName")))Schema->TrySetDefaultValue(*Level,TEXT("/Game/ThirdPerson/Lvl_ThirdPerson"));
                if(Call->FunctionReference.GetMemberName()==TEXT("K2_DestroyActor") && !HasRetirement)
                {
                    UEdGraphPin* Execute=Call->FindPinChecked(UEdGraphSchema_K2::PN_Execute);
                    const TArray<UEdGraphPin*> Prior=Execute->LinkedTo;
                    UK2Node_CallFunction* Retire=NewObject<UK2Node_CallFunction>(Graph);Graph->AddNode(Retire,false,false);Retire->CreateNewGuid();
                    Retire->SetFromFunction(StaticClass()->FindFunctionByName(GET_FUNCTION_NAME_CHECKED(UMemoryAISetup,RetireBlockedExit)));
                    Retire->AllocateDefaultPins();Retire->NodePosX=Call->NodePosX-220;Retire->NodePosY=Call->NodePosY+160;
                    UK2Node_Self* Self=NewObject<UK2Node_Self>(Graph);Graph->AddNode(Self,false,false);Self->CreateNewGuid();Self->AllocateDefaultPins();Self->NodePosX=Retire->NodePosX-160;Self->NodePosY=Retire->NodePosY+100;
                    Execute->BreakAllPinLinks();
                    for(UEdGraphPin* Source:Prior)check(Schema->TryCreateConnection(Source,Retire->FindPinChecked(UEdGraphSchema_K2::PN_Execute)));
                    check(Schema->TryCreateConnection(Retire->FindPinChecked(UEdGraphSchema_K2::PN_Then),Execute));
                    check(Schema->TryCreateConnection(Self->FindPinChecked(UEdGraphSchema_K2::PN_Self),Retire->FindPinChecked(TEXT("Generator"))));
                    HasRetirement=true;
                }
                if(Call->FunctionReference.GetMemberName()!=TEXT("GetOverlappingComponents"))continue;
                UEdGraphPin* OldInput=Call->FindPinChecked(TEXT("self"));
                UEdGraphPin* OldOutput=Call->FindPinChecked(TEXT("OutOverlappingComponents"));
                const TArray<UEdGraphPin*> Sources=OldInput->LinkedTo,Targets=OldOutput->LinkedTo;
                UK2Node_CallFunction* Query=NewObject<UK2Node_CallFunction>(Graph);
                Graph->AddNode(Query,false,false);Query->CreateNewGuid();
                Query->SetFromFunction(StaticClass()->FindFunctionByName(GET_FUNCTION_NAME_CHECKED(UMemoryAISetup,GetRoomPlacementOverlaps)));
                Query->NodePosX=Call->NodePosX;Query->NodePosY=Call->NodePosY;Query->AllocateDefaultPins();
                Call->BreakAllNodeLinks();
                for(UEdGraphPin* Source:Sources)check(Schema->TryCreateConnection(Source,Query->FindPinChecked(TEXT("Detector"))));
                for(UEdGraphPin* Target:Targets)check(Schema->TryCreateConnection(Query->FindPinChecked(TEXT("OutOverlappingComponents")),Target));
                FBlueprintEditorUtils::RemoveNode(Generator,Call,true);Queries++;
            }
        }
        Graph->NotifyGraphChanged();
    }
    for(UObject* Object:RoomObjects)
    {
        UBlueprint* BP=Cast<UBlueprint>(Object);if(!BP || !BP->GeneratedClass)continue;
        TSet<FName> Seen;
        for(UClass* C=BP->GeneratedClass;C;C=C->GetSuperClass())
        {
            UBlueprintGeneratedClass* BGC=Cast<UBlueprintGeneratedClass>(C);
            if(!BGC || !BGC->SimpleConstructionScript)continue;
            for(USCS_Node* Node:BGC->SimpleConstructionScript->GetAllNodes())
            {
                UBoxComponent* Box=Cast<UBoxComponent>(Node->ComponentTemplate);
                if(!IsPlacementBox(Box) || Seen.Contains(Node->GetVariableName()))continue;
                Seen.Add(Node->GetVariableName());
                if(C!=BP->GeneratedClass)Box=Cast<UBoxComponent>(BP->GetInheritableComponentHandler(true)->CreateOverridenComponentTemplate(FComponentKey(Node)));
                if(!Box)continue;Box->Modify();
                Box->SetGenerateOverlapEvents(true);Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
                Box->SetCollisionObjectType(ECC_WorldDynamic);Box->SetCollisionResponseToAllChannels(ECR_Ignore);
                Box->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Overlap);Detectors++;
            }
        }
        FBlueprintEditorUtils::MarkBlueprintAsModified(BP);FKismetEditorUtilities::CompileBlueprint(BP);
        // Some variants moved their boundary exits inward without resizing the
        // inherited detector. Fit detector edges to those authored boundaries.
        UWorld* EditorWorld=GEditor?GEditor->GetEditorWorldContext().World():nullptr;
        if(EditorWorld)
        {
            FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AActor* Instance=EditorWorld->SpawnActor<AActor>(BP->GeneratedClass,FTransform::Identity,Params);
            if(Instance)
            {
                TArray<UBoxComponent*> LiveBoxes;Instance->GetComponents(LiveBoxes);
                TArray<UArrowComponent*> Arrows;Instance->GetComponents(Arrows);
                for(UBoxComponent* Live:LiveBoxes)if(IsPlacementBox(Live))
                {
                    const FVector Center=Live->GetComponentLocation(),Extent=Live->GetScaledBoxExtent();
                    float MinX=FMath::Max(0.f,float(Center.X-Extent.X)),MaxX=Center.X+Extent.X;
                    float MinY=Center.Y-Extent.Y,MaxY=Center.Y+Extent.Y;
                    for(UArrowComponent* Arrow:Arrows)
                    {
                        const FVector Position=Arrow->GetComponentLocation();
                        if(Arrow->GetName()==TEXT("Arrow4") && Position.X>MinX+100)MaxX=Position.X;
                        if(Arrow->GetName()==TEXT("Arrow2") && Position.Y>MinY+100)MaxY=Position.Y;
                        if(Arrow->GetName()==TEXT("Arrow3") && Position.Y<MaxY-100)MinY=Position.Y;
                    }
                    if(MaxX<=MinX || MaxY<=MinY)continue;
                    const FTransform Parent=Live->GetAttachParent()?Live->GetAttachParent()->GetComponentTransform():FTransform::Identity;
                    const FVector ParentScale=Parent.GetScale3D().GetAbs();
                    UBoxComponent* Template=nullptr;
                    for(UClass* C=BP->GeneratedClass;C && !Template;C=C->GetSuperClass())
                        if(UBlueprintGeneratedClass* GC=Cast<UBlueprintGeneratedClass>(C))if(GC->SimpleConstructionScript)
                            for(USCS_Node* Node:GC->SimpleConstructionScript->GetAllNodes())if(Node->GetVariableName()==Live->GetFName())
                                Template=Cast<UBoxComponent>(Node->GetActualComponentTemplate(Cast<UBlueprintGeneratedClass>(BP->GeneratedClass)));
                    if(!Template)continue;
                    Template->Modify();
                    Template->SetRelativeLocation(Parent.InverseTransformPosition(FVector((MinX+MaxX)*.5f,(MinY+MaxY)*.5f,Center.Z)));
                    Template->SetRelativeRotation(Parent.GetRotation().Inverse());Template->SetRelativeScale3D(FVector::OneVector);
                    Template->SetBoxExtent(FVector((MaxX-MinX)*.5f/FMath::Max(.001,ParentScale.X),(MaxY-MinY)*.5f/FMath::Max(.001,ParentScale.Y),Extent.Z/FMath::Max(.001,ParentScale.Z)));
                }
                Instance->Destroy();
                FBlueprintEditorUtils::MarkBlueprintAsModified(BP);FKismetEditorUtilities::CompileBlueprint(BP);
            }
        }
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Generator);FKismetEditorUtilities::CompileBlueprint(Generator);
    return FString::Printf(TEXT("normalizers=%d footprint_queries=%d detectors=%d"),Normalizers,Queries,Detectors);
#else
    return TEXT("FAIL: editor required");
#endif
}
