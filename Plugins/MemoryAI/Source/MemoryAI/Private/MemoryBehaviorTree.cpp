#include "MemoryBehaviorTree.h"
#include "MemoryCharacters.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Int.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Bool.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Float.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#include "BehaviorTree/Composites/BTComposite_Sequence.h"
#include "BehaviorTree/Tasks/BTTask_Wait.h"
#include "UObject/Package.h"
#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "BehaviorTreeGraph.h"
#include "BehaviorTreeGraphNode.h"
#include "BehaviorTreeGraphNode_Root.h"
#include "EdGraph/EdGraphSchema.h"
#endif

AMemoryShadowController::AMemoryShadowController()
{
    bAttachToPawn=true;
    bStartAILogicOnPossess=false;
}
void AMemoryShadowController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    StartShadowTree();
}
bool AMemoryShadowController::StartShadowTree()
{
    auto* Shadow=Cast<AForgettingShadow>(GetPawn());
    if(!Shadow)return false;
    UBehaviorTree* Tree=Shadow->BehaviorAsset;
    if(!Tree)Tree=LoadObject<UBehaviorTree>(nullptr,TEXT("/Game/WJYcomponent/AI/BT_ForgettingShadow_V13.BT_ForgettingShadow_V13"));
    if(!Tree || !Tree->BlackboardAsset || !Tree->RootNode)
    {UE_LOG(LogTemp,Error,TEXT("MEMORY_V13_BT_MISSING run install_v13_behavior.py before play"));return false;}
    UBlackboardComponent* BB=nullptr;
    if(!UseBlackboard(Tree->BlackboardAsset,BB))return false;
    Shadow->BehaviorAsset=Tree;
    BB->SetValueAsInt(TEXT("ShadowState"),-1);
    const bool Started=RunBehaviorTree(Tree);
    UE_LOG(LogTemp,Display,TEXT("MEMORY_V13_BT_RUNNING shadow=%s tree=%s running=%d"),*Shadow->GetName(),*Tree->GetPathName(),Started);
    return Started;
}
UMemoryShadowSenseService::UMemoryShadowSenseService()
{
    NodeName=TEXT("Sense sight / movement noise, integrate awareness");
    Interval=.10f;RandomDeviation=0; bNotifyTick=true;
}
void UMemoryShadowSenseService::TickNode(UBehaviorTreeComponent& Owner,uint8* Memory,float Dt)
{
    Super::TickNode(Owner,Memory,Dt);
    auto* Shadow=Owner.GetAIOwner()?Cast<AForgettingShadow>(Owner.GetAIOwner()->GetPawn()):nullptr;
    auto* BB=Owner.GetBlackboardComponent();if(!Shadow || !BB)return;
    Shadow->SenseV13(Dt);
    BB->SetValueAsBool(TEXT("PatrolReady"),Shadow->bPatrolReady);
    BB->SetValueAsFloat(TEXT("Awareness"),Shadow->Awareness);
    BB->SetValueAsVector(TEXT("LastSeen"),Shadow->LastSeenLocation);
    BB->SetValueAsObject(TEXT("Player"),Shadow->TargetPlayer);
    // Inspection mirrors only: these keys expose the actual native route/timers.
    // Existing ShadowState selection and movement decisions are unchanged.
    BB->SetValueAsObject(TEXT("PatrolRoute"),Shadow->GetPatrolRouteData());
    BB->SetValueAsInt(TEXT("PatrolIndex"),Shadow->GetPatrolIndex());
    BB->SetValueAsVector(TEXT("HomeLocation"),Shadow->GetHomeLocation());
    BB->SetValueAsFloat(TEXT("SearchElapsed"),Shadow->GetSearchElapsed());
    BB->SetValueAsFloat(TEXT("ReturnCooldown"),Shadow->GetReturnCooldown());
    BB->SetValueAsInt(TEXT("ShadowState"),Shadow->bPatrolReady?static_cast<int32>(Shadow->SelectV13State()):-1);
}
UMemoryShadowStateDecorator::UMemoryShadowStateDecorator()
{
    BlackboardKey.AddIntFilter(this,GET_MEMBER_NAME_CHECKED(UMemoryShadowStateDecorator,BlackboardKey));
    BlackboardKey.SelectedKeyName=TEXT("ShadowState");
    OperationType=static_cast<uint8>(EArithmeticKeyOperation::Equal);
    FlowAbortMode=EBTFlowAbortMode::Both;
    NotifyObserver=EBTBlackboardRestart::ValueChange;
}
void UMemoryShadowStateDecorator::Configure(int32 State)
{
    IntValue=State;NodeName=FString::Printf(TEXT("ShadowState == %d"),State);
}
UMemoryShadowAction::UMemoryShadowAction()
{
    NodeName=TEXT("Memory shadow movement");bNotifyTick=true;
}
EBTNodeResult::Type UMemoryShadowAction::ExecuteTask(UBehaviorTreeComponent& Owner,uint8*)
{
    auto* Shadow=Owner.GetAIOwner()?Cast<AForgettingShadow>(Owner.GetAIOwner()->GetPawn()):nullptr;
    if(!Shadow || !Shadow->bPatrolReady)return EBTNodeResult::Failed;
    Shadow->EnterV13State(static_cast<EMemoryShadowState>(ShadowState));
    return EBTNodeResult::InProgress;
}
void UMemoryShadowAction::TickTask(UBehaviorTreeComponent& Owner,uint8*,float Dt)
{
    auto* Shadow=Owner.GetAIOwner()?Cast<AForgettingShadow>(Owner.GetAIOwner()->GetPawn()):nullptr;
    if(!Shadow || !Shadow->bPatrolReady){FinishLatentTask(Owner,EBTNodeResult::Failed);return;}
    Shadow->ExecuteV13State(Dt);
}
EBTNodeResult::Type UMemoryShadowAction::AbortTask(UBehaviorTreeComponent& Owner,uint8*)
{
    if(Owner.GetAIOwner())Owner.GetAIOwner()->StopMovement();return EBTNodeResult::Aborted;
}
FString UMemoryBehaviorSetup::InstallV13BehaviorAssets()
{
#if WITH_EDITOR
    const TCHAR* BBPath=TEXT("/Game/WJYcomponent/AI/BB_ForgettingShadow_V13");
    const TCHAR* BTPath=TEXT("/Game/WJYcomponent/AI/BT_ForgettingShadow_V13");
    auto* BB=LoadObject<UBlackboardData>(nullptr,BBPath);
    bool NewBB=!BB;if(!BB)BB=NewObject<UBlackboardData>(CreatePackage(BBPath),TEXT("BB_ForgettingShadow_V13"),RF_Public|RF_Standalone);
    BB->Keys.Reset();
    auto Key=[&](FName Name,UClass* Class)
    {
        FBlackboardEntry Entry;Entry.EntryName=Name;Entry.KeyType=NewObject<UBlackboardKeyType>(BB,Class);BB->Keys.Add(Entry);
    };
    Key(TEXT("ShadowState"),UBlackboardKeyType_Int::StaticClass());
    Key(TEXT("PatrolReady"),UBlackboardKeyType_Bool::StaticClass());
    Key(TEXT("Awareness"),UBlackboardKeyType_Float::StaticClass());
    Key(TEXT("LastSeen"),UBlackboardKeyType_Vector::StaticClass());
    Key(TEXT("Player"),UBlackboardKeyType_Object::StaticClass());
    Key(TEXT("PatrolRoute"),UBlackboardKeyType_Object::StaticClass());
    CastChecked<UBlackboardKeyType_Object>(BB->Keys.Last().KeyType)->BaseClass=UMemoryPatrolRouteData::StaticClass();
    Key(TEXT("PatrolIndex"),UBlackboardKeyType_Int::StaticClass());
    Key(TEXT("HomeLocation"),UBlackboardKeyType_Vector::StaticClass());
    Key(TEXT("SearchElapsed"),UBlackboardKeyType_Float::StaticClass());
    Key(TEXT("ReturnCooldown"),UBlackboardKeyType_Float::StaticClass());
    if(NewBB)FAssetRegistryModule::AssetCreated(BB);BB->MarkPackageDirty();
    auto* Tree=LoadObject<UBehaviorTree>(nullptr,BTPath);
    bool NewTree=!Tree;if(!Tree)Tree=NewObject<UBehaviorTree>(CreatePackage(BTPath),TEXT("BT_ForgettingShadow_V13"),RF_Public|RF_Standalone);
    Tree->BlackboardAsset=BB;
    auto* Selector=NewObject<UBTComposite_Selector>(Tree);Selector->NodeName=TEXT("V1.3 priority: Return > Chase > Search > Suspicion > Patrol");
    Tree->RootNode=Selector;
    Selector->Services.Add(NewObject<UMemoryShadowSenseService>(Tree));
    TMap<UObject*,FIntPoint> Layout;Layout.Add(Selector,FIntPoint(1075,180));
    int32 Column=0;
    const EMemoryShadowState Order[]={EMemoryShadowState::Return,EMemoryShadowState::Chase,EMemoryShadowState::Search,EMemoryShadowState::Suspicion,EMemoryShadowState::Patrol};
    for(auto State:Order)
    {
        auto* Sequence=NewObject<UBTComposite_Sequence>(Tree);
        Sequence->NodeName=StaticEnum<EMemoryShadowState>()->GetNameStringByValue(static_cast<int64>(State));
        auto* Decorator=NewObject<UMemoryShadowStateDecorator>(Tree);Decorator->Configure(static_cast<int32>(State));
        auto* Task=NewObject<UMemoryShadowAction>(Tree);Task->ShadowState=static_cast<int32>(State);Task->NodeName=Sequence->NodeName;
        Layout.Add(Sequence,FIntPoint(Column*430,480));Layout.Add(Task,FIntPoint(Column*430,760));++Column;
        FBTCompositeChild TaskChild;TaskChild.ChildTask=Task;Sequence->Children.Add(TaskChild);
        FBTCompositeChild Branch;Branch.ChildComposite=Sequence;Branch.Decorators.Add(Decorator);Selector->Children.Add(Branch);
    }
    auto* Wait=NewObject<UBTTask_Wait>(Tree);Wait->WaitTime=.25f;Wait->RandomDeviation=0;Wait->NodeName=TEXT("Hold until full PCG / navigation validation");
    FBTCompositeChild Hold;Hold.ChildTask=Wait;Selector->Children.Add(Hold);
    Layout.Add(Wait,FIntPoint(2150,480));
    auto* Graph=NewObject<UBehaviorTreeGraph>(Tree,MakeUniqueObjectName(Tree,UBehaviorTreeGraph::StaticClass(),TEXT("BehaviorTreeGraph_V13")),RF_Transactional);
    Graph->LockUpdates();Tree->BTGraph=Graph;
    Graph->GetSchema()->CreateDefaultNodesForGraph(*Graph);
    Graph->OnCreated();Graph->Initialize();
    // AutoArrange reads live SGraphNode widgets. They do not exist in a commandlet
    // or before this asset has been opened, so use widget-independent coordinates.
    for(UEdGraphNode* Node:Graph->Nodes)
    {
        if(auto* BTNode=Cast<UBehaviorTreeGraphNode>(Node))
        {
            if(const FIntPoint* Position=Layout.Find(BTNode->NodeInstance.Get()))
            {Node->NodePosX=Position->X;Node->NodePosY=Position->Y;}
            else if(Node->IsA<UBehaviorTreeGraphNode_Root>())
            {Node->NodePosX=1075;Node->NodePosY=0;}
        }
    }
    Graph->UnlockUpdates();
    if(NewTree)FAssetRegistryModule::AssetCreated(Tree);Tree->MarkPackageDirty();
    return TEXT("PASS: BB_ForgettingShadow_V13 keys=10 BT_ForgettingShadow_V13 selector=1 sequences=5 tasks=6 service=1");
#else
    return TEXT("FAIL: editor only");
#endif
}
