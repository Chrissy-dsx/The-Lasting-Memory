#pragma once
#include "CoreMinimal.h"
#include "AIController.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/Decorators/BTDecorator_Blackboard.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MemoryBehaviorTree.generated.h"

UCLASS()
class MEMORYAI_API AMemoryShadowController : public AAIController
{
    GENERATED_BODY()
public:
    AMemoryShadowController();
    virtual void OnPossess(APawn* InPawn) override;
    bool StartShadowTree();
};

UCLASS()
class MEMORYAI_API UMemoryShadowSenseService : public UBTService
{
    GENERATED_BODY()
public:
    UMemoryShadowSenseService();
protected:
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp,uint8* NodeMemory,float DeltaSeconds) override;
};

UCLASS()
class MEMORYAI_API UMemoryShadowStateDecorator : public UBTDecorator_Blackboard
{
    GENERATED_BODY()
public:
    UMemoryShadowStateDecorator();
    void Configure(int32 State);
};

UCLASS()
class MEMORYAI_API UMemoryShadowAction : public UBTTaskNode
{
    GENERATED_BODY()
public:
    UMemoryShadowAction();
    UPROPERTY(EditAnywhere,Category="Memory") int32 ShadowState=0;
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp,uint8* NodeMemory) override;
protected:
    virtual void TickTask(UBehaviorTreeComponent& OwnerComp,uint8* NodeMemory,float DeltaSeconds) override;
    virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp,uint8* NodeMemory) override;
};

UCLASS()
class MEMORYAI_API UMemoryBehaviorSetup : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable,Category="Memory AI|V1.3") static FString InstallV13BehaviorAssets();
};
