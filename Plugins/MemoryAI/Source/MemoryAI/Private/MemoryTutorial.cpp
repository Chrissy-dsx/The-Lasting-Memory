#include "MemoryTutorial.h"
#include "MemoryCharacters.h"
#include "MemoryItems.h"
#include "AIController.h"
#include "Animation/AnimationAsset.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BrainComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

namespace
{
constexpr double Ground=80000.;
FVector At(double X,double Y,double Z=0){return FVector(X,Y,Ground+Z);}
const FVector HidePoint=At(-215,75,105);
}

void FMemoryTutorialScene::Reset()
{
    for(auto Weak:Actors)if(auto* Actor=Weak.Get())Actor->Destroy();
    Actors.Reset();Fragments.Reset();Cat.Reset();Demonstrator.Reset();Cover.Reset();CatPose.Reset();World.Reset();
    Lesson=ELesson::Movement;Walked=Looked=Ran=LessonTime=InterruptCooldown=HideWalked=HideTime=0;
    bPlayerInitialized=bInterrupted=bPendingInterruption=bBellCue=false;CatWaypoint=0;
}

void FMemoryTutorialScene::Build(UWorld* InWorld,TSubclassOf<ATuanziCompanion> CatClass,TSubclassOf<AForgettingShadow> ShadowClass,const TArray<AMemoryFragment*>& Items)
{
    Reset();World=InWorld;if(!InWorld)return;
    for(auto* Item:Items)Fragments.Add(Item);
    FActorSpawnParameters Spawn;Spawn.ObjectFlags|=RF_Transient;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Set=InWorld->SpawnActor<AActor>(AActor::StaticClass(),At(-80,75),FRotator::ZeroRotator,Spawn);
    if(Set)
    {
        Cover=Set;Actors.Add(Set);Set->Tags.Add(TEXT("MemoryTutorialCover"));
        auto* Root=NewObject<USceneComponent>(Set);Set->AddInstanceComponent(Root);Set->SetRootComponent(Root);Root->SetWorldLocation(At(-80,75));Root->RegisterComponent();
        auto* Block=NewObject<UBoxComponent>(Set);Set->AddInstanceComponent(Block);Block->SetupAttachment(Root);
        Block->SetRelativeLocation(FVector(0,0,90));Block->SetBoxExtent(FVector(55,35,90));
        Block->SetCollisionProfileName(TEXT("BlockAll"));Block->SetGenerateOverlapEvents(false);Block->SetCanEverAffectNavigation(false);Block->RegisterComponent();
        auto* Model=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/WJYcomponent/OldWestV614097b70135V2/data/Content/OldWest/VOL5/Meshes/SM_Crate_02a.SM_Crate_02a"));
        if(!Model)Model=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
        if(Model)for(int32 I=0;I<2;++I)
        {
            const FVector Size=Model->GetBounds().BoxExtent*2.;
            const FVector Scale(110/FMath::Max(1.,Size.X),70/FMath::Max(1.,Size.Y),90/FMath::Max(1.,Size.Z));
            auto* Part=NewObject<UStaticMeshComponent>(Set);Set->AddInstanceComponent(Part);Part->SetupAttachment(Root);Part->SetStaticMesh(Model);
            Part->SetRelativeScale3D(Scale);Part->SetRelativeLocation(FVector(0,0,I*90+45)-Model->GetBounds().Origin*Scale);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);Part->SetCanEverAffectNavigation(false);Part->RegisterComponent();
        }
    }
    Cat=InWorld->SpawnActor<ATuanziCompanion>(CatClass?CatClass.Get():ATuanziCompanion::StaticClass(),At(-272,161,47),FRotator(0,-90,0),Spawn);
    if(Cat.IsValid())
    {
        Actors.Add(Cat.Get());Cat->Tags.Add(TEXT("MemoryTutorialCat"));Cat->SetActorTickEnabled(false);
        Cat->SetActorEnableCollision(false);Cat->GetCharacterMovement()->DisableMovement();
        if(auto* AI=Cast<AAIController>(Cat->GetController())){AI->StopMovement();if(AI->BrainComponent)AI->BrainComponent->StopLogic(TEXT("Authored tutorial guide"));}
        Cat->CallCooldownSeconds=30.f;
    }
    Demonstrator=InWorld->SpawnActor<AForgettingShadow>(ShadowClass?ShadowClass.Get():AForgettingShadow::StaticClass(),At(154,-90,73),FRotator(0,180,0),Spawn);
    if(Demonstrator.IsValid())
    {
        Actors.Add(Demonstrator.Get());Demonstrator->Tags.Add(TEXT("MemoryTutorialShadow"));
        Demonstrator->bPatrolReady=false;Demonstrator->bTutorialDemonstrator=true;Demonstrator->bStoryMode=true;
        Demonstrator->SetActorEnableCollision(false);Demonstrator->GetCharacterMovement()->DisableMovement();
        if(auto* AI=Cast<AAIController>(Demonstrator->GetController())){AI->StopMovement();if(AI->BrainComponent)AI->BrainComponent->StopLogic(TEXT("Harmless scripted teaching shadow"));}
        Demonstrator->SetActorHiddenInGame(true);Demonstrator->SetActorTickEnabled(false);
    }
    UE_LOG(LogTemp,Display,TEXT("V13_TUTORIAL fixed_set items=%d cat=%s shadow=%s cover=%s"),Fragments.Num(),*GetNameSafe(Cat.Get()),*GetNameSafe(Demonstrator.Get()),*GetNameSafe(Cover.Get()));
}

void FMemoryTutorialScene::SetLesson(ELesson Next)
{
    Lesson=Next;LessonTime=0;CatWaypoint=0;bBellCue=true;
    if(Next==ELesson::Cover){HideWalked=HideTime=0;LastCoverLocation=FVector::ZeroVector;}
    UE_LOG(LogTemp,Display,TEXT("V13_TUTORIAL lesson=%d"),static_cast<int32>(Lesson));
}

void FMemoryTutorialScene::GuideCat(APawn* Player,float DeltaSeconds,const FVector& Goal,bool bSit)
{
    if(!Cat.IsValid() || !Player || Cat->IsSettlingAfterRecall())return;
    const bool Summoning=Cat->IsPlayerSummonHeld();
    const FVector Before=Cat->GetActorLocation();
    FVector Target=Summoning?Player->GetActorLocation():Goal;
    Target.Z=Ground+47;
    const double Remaining=FVector::Dist2D(Before,Target);
    const bool bWait=!Summoning && FVector::Dist2D(Before,Player->GetActorLocation())>340 && Remaining>35;
    FVector After=Before;
    if(!bWait && Remaining>18)
    {
        After=FMath::VInterpConstantTo(Before,Target,DeltaSeconds,Summoning?Cat->CatchUpSpeed:135.f);
        if(Summoning)
        {
            auto* Capsule=Cat->GetCapsuleComponent();
            FCollisionQueryParams Query(SCENE_QUERY_STAT(TutorialCatSummon),false,Cat.Get());
            Query.AddIgnoredActor(Player);
            if(World->SweepTestByChannel(Before,After,FQuat::Identity,ECC_Pawn,
                FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight()),Query))
                After=Before;
        }
        Cat->SetActorLocation(After,false);Cat->SetActorRotation(FRotator(0,(Target-Before).Rotation().Yaw,0));
    }
    else if(bWait || Remaining<35)Cat->SetActorRotation(FRotator(0,(Player->GetActorLocation()-Before).Rotation().Yaw,0));
    const bool bMoving=FVector::DistSquared2D(Before,After)>.1;
    Cat->GetCharacterMovement()->Velocity=DeltaSeconds>0?(After-Before)/DeltaSeconds:FVector::ZeroVector;
    Cat->bWaitingForPlayer=bWait || Remaining<35;Cat->bOrbitingMemory=!bMoving && bSit && Remaining<45;
    UAnimationAsset* Pose=bMoving?Cat->MoveAnimation.Get():Cat->IdleAnimation.Get();
    if(Cat->bOrbitingMemory)if(auto* Sit=LoadObject<UAnimationAsset>(nullptr,TEXT("/Game/WJYcomponent/MemoryAI/DANGO/Content/AnimX/_Common/CatMannequin/Anim/Rest/A_Cat_Rest_Sit_Idle.A_Cat_Rest_Sit_Idle")))Pose=Sit;
    if(Pose && CatPose.Get()!=Pose){Cat->SpiritVisual->PlayAnimation(Pose,true);CatPose=Pose;}
    Cat->TickTutorialGuide(DeltaSeconds,bMoving,bBellCue);bBellCue=false;
}

void FMemoryTutorialScene::ShowDemonstration(bool bVisible,const FVector& Location,const FRotator& Rotation,bool bSuspicious)
{
    if(!Demonstrator.IsValid())return;
    Demonstrator->SetActorHiddenInGame(!bVisible);Demonstrator->SetActorTickEnabled(bVisible);
    if(!bVisible)return;
    Demonstrator->SetActorLocationAndRotation(Location,Rotation,false);
    Demonstrator->State=bSuspicious?EMemoryShadowState::Suspicion:EMemoryShadowState::Patrol;
    Demonstrator->Awareness=bSuspicious?.55f:0.f;
}

void FMemoryTutorialScene::Tick(APawn* Player,float DeltaSeconds,float RecallProgress)
{
    if(!World.IsValid() || !Player)return;
    const float Step=FMath::Clamp(DeltaSeconds,0.f,.15f);LessonTime+=Step;InterruptCooldown=FMath::Max(0.f,InterruptCooldown-Step);
    const FVector Location=Player->GetActorLocation();const float Yaw=Player->GetControlRotation().Yaw;
    if(!bPlayerInitialized){LastPlayerLocation=Location;LastYaw=Yaw;bPlayerInitialized=true;}
    const float Distance=FMath::Min(100.f,static_cast<float>(FVector::Dist2D(Location,LastPlayerLocation)));
    if(Lesson==ELesson::Movement)
    {
        Walked+=Distance;Looked+=FMath::Abs(FMath::FindDeltaAngleDegrees(LastYaw,Yaw));
        if(Player->ActorHasTag(TEXT("MemoryPlayerRunning")) && Distance>.5f)Ran+=Step;
        if(Walked>=110 && Looked>=12 && Ran>=.2f)SetLesson(ELesson::Hairpin);
    }
    LastPlayerLocation=Location;LastYaw=Yaw;
    FVector CatGoal=At(-272,161,47);bool bSit=false;
    if(Lesson==ELesson::Hairpin || Lesson==ELesson::Inspect)
    {
        if(CatWaypoint==0 && Cat.IsValid() && FVector::Dist2D(Cat->GetActorLocation(),At(-240,90))<25)CatWaypoint=1;
        CatGoal=CatWaypoint==0?At(-240,90,47):At(-135,-46,47);bSit=CatWaypoint>0;
    }
    else if(Lesson==ELesson::Frame || Lesson==ELesson::Call){CatGoal=At(-290,-85,47);bSit=true;}
    else if(Lesson==ELesson::LastItem){CatGoal=At(103,12,47);bSit=true;}
    else if(Lesson==ELesson::Cover || Lesson==ELesson::Complete)
    {
        const FVector Route[]={At(80,-45,47),At(-205,-45,47),At(-215,75,47)};
        if(Cat.IsValid() && FVector::Dist2D(Cat->GetActorLocation(),Route[CatWaypoint])<25 && CatWaypoint<2)++CatWaypoint;
        CatGoal=Route[CatWaypoint];bSit=CatWaypoint==2;
    }
    GuideCat(Player,Step,CatGoal,bSit);
    if(Lesson==ELesson::Frame && !bInterrupted && RecallProgress>=.85f)
    {
        bInterrupted=bPendingInterruption=true;InterruptCooldown=2.5f;
        UE_LOG(LogTemp,Display,TEXT("V13_TUTORIAL recall_interrupted preserve_half=1"));
    }
    if(InterruptCooldown>0)
    {
        const FVector ShadowAt=At(-230,80,73);const FVector Aim=At(-375,-86,120);
        ShowDemonstration(true,ShadowAt,FRotator(0,(Aim-ShadowAt).Rotation().Yaw,0),true);
    }
    else if(Lesson==ELesson::Cover)
    {
        const float Slide=FMath::Sin(LessonTime*.32f);
        const FVector ShadowAt=At(154,75+Slide*110,73);
        ShowDemonstration(true,ShadowAt,FRotator(0,180,0));
        const auto* Character=Cast<ACharacter>(Player);
        const bool bCrouched=Character && Character->IsCrouched();
        const bool bNear=FVector::Dist2D(Location,HidePoint)<100 && Location.X<-170;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(TutorialCoverSight),false,Demonstrator.Get());Query.AddIgnoredActor(Player);
        FHitResult Hit;const bool bBlocked=World->LineTraceSingleByChannel(Hit,ShadowAt+FVector(0,0,45),Player->GetPawnViewLocation(),ECC_Visibility,Query) && Hit.GetActor()==Cover.Get();
        if(bCrouched && !LastCoverLocation.IsNearlyZero())HideWalked+=FMath::Min(100.f,static_cast<float>(FVector::Dist2D(Location,LastCoverLocation)));
        LastCoverLocation=Location;
        if(bCrouched && bNear && bBlocked)HideTime+=Step;else HideTime=FMath::Max(0.f,HideTime-Step*.5f);
        if(HideWalked>=35 && HideTime>=1.8f)SetLesson(ELesson::Complete);
    }
    else ShowDemonstration(false,FVector::ZeroVector,FRotator::ZeroRotator);
}

bool FMemoryTutorialScene::CanFocus(const AMemoryFragment* Item) const
{
    if(!Item)return false;
    if(Lesson==ELesson::Hairpin)return Fragments.IsValidIndex(0) && Fragments[0].Get()==Item;
    if(Lesson==ELesson::Frame)return InterruptCooldown<=0 && Fragments.IsValidIndex(1) && Fragments[1].Get()==Item;
    if(Lesson==ELesson::LastItem)return Fragments.IsValidIndex(2) && Fragments[2].Get()==Item;
    return false;
}
void FMemoryTutorialScene::NotifyPickup(FName ItemID)
{
    if(Lesson==ELesson::Hairpin && Fragments.IsValidIndex(0) && Fragments[0].IsValid() && Fragments[0]->NarrativeItem.ItemID==ItemID)SetLesson(ELesson::Inspect);
    else if(Lesson==ELesson::Frame && Fragments.IsValidIndex(1) && Fragments[1].IsValid() && Fragments[1]->NarrativeItem.ItemID==ItemID)SetLesson(ELesson::Call);
    else if(Lesson==ELesson::LastItem && Fragments.IsValidIndex(2) && Fragments[2].IsValid() && Fragments[2]->NarrativeItem.ItemID==ItemID)SetLesson(ELesson::Cover);
}
void FMemoryTutorialScene::NotifyInspectionClosed(){if(Lesson==ELesson::Inspect)SetLesson(ELesson::Frame);}
ATuanziCompanion* FMemoryTutorialScene::GetCat() const {return Cat.Get();}
bool FMemoryTutorialScene::CallCat()
{
    if(!Cat.IsValid() || (Lesson!=ELesson::Call && Lesson!=ELesson::LastItem))return false;
    if(!Cat->PlayRecallCue())return false;
    if(Lesson==ELesson::Call)SetLesson(ELesson::LastItem);
    bBellCue=false;
    return true;
}
bool FMemoryTutorialScene::ConsumeRecallInterruption(){const bool Result=bPendingInterruption;bPendingInterruption=false;return Result;}
bool FMemoryTutorialScene::IsComplete() const{return Lesson==ELesson::Complete;}
FText FMemoryTutorialScene::GetHint() const
{
    const TCHAR* Text=TEXT("");
    switch(Lesson)
    {
    case ELesson::Movement:Text=TEXT("WASD 走一走，鼠标看看四周；按住 Shift 跑几步。这里很安全。");break;
    case ELesson::Hairpin:Text=TEXT("团子从箱子后面出来了。跟着铃声，走近旧的红头绳，短按 E 拾起。");break;
    case ELesson::Inspect:Text=TEXT("按住鼠标左键，拖动旧物转一转；看过之后按 Esc 或返回。");break;
    case ELesson::Frame:Text=InterruptCooldown>0?TEXT("影子来了，回想中断了；刚才的进度保留一半。等它走远，再按住 E。"):
        bInterrupted?TEXT("影子走远了。重新对准柜面上的旧相框，按住 E，接着刚才的回想。"):
        TEXT("团子停在柜子旁。对准柜面上光更亮的旧相框，按住 E 回想。");break;
    case ELesson::Call:Text=TEXT("短按 Q 呼唤团子，跟着铃声和爪印去找下一件物品。团子被挡住时，长按 Q 3 秒让它瞬移到面前。");break;
    case ELesson::LastItem:Text=TEXT("团子在前面等你。靠近最后一件旧物，短按 E 拾起。");break;
    case ELesson::Cover:Text=TEXT("地上的扇形是影子的视线，它不会伤害你。按住 Ctrl 下蹲，保持蹲姿绕到团子身边的高箱子后，等箱子挡住影子的视线。松开 Ctrl 站起。");break;
    case ELesson::Complete:Text=TEXT("箱子挡住了影子的视线。现在走近右侧旧木箱，对准相册按 E，翻开童年。");break;
    }
    return FText::FromString(Text);
}
