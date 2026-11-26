#include "Components/SkeletalMeshComponent.h"
#include "ProceduralMeshComponent.h"

void FMemoryNarrativeSession::ValidateSingleShadow()
{
    auto Fail=[&](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("ROOM_SHADOW_TEST_FAIL stage=%d runs=%d %s"),CurrentChapter,SingleShadowRuns,Reason);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    if(!Spawner.IsValid()){Fail(TEXT("missing spawner"));return;}
    const bool bTestBlockedPoint=FParse::Param(FCommandLine::Get(),TEXT("MemoryShadowBlockedPatrolQA"));
    if(SingleShadowStage<0 || SingleShadowStage>3){Fail(TEXT("stage must be 1, 2 or 3"));return;}

    if(Phase==EMemoryPhase::Menu && ValidationStep==0)
    {
        if(ValidationTime<1.f)return;
        Progress->bTutorialComplete=true;
        Progress->UnlockedStage=3;
        View.bStoryMode=false;
        ValidationStep=1;
        EnterHub();
        return;
    }
    if(Phase==EMemoryPhase::Results)
    {
        DoAction(EMemoryNarrativeAction::ReturnHub);
        return;
    }
    if(Phase!=EMemoryPhase::Hub && Phase!=EMemoryPhase::Exploring)return;

    int32 WorldCount=0;
    for(TActorIterator<AForgettingShadow> It(&World);It;++It)
    {
        if(It->bTutorialDemonstrator || It->IsActorBeingDestroyed())continue;
        ++WorldCount;
    }

    const auto& Registered=Spawner->SpawnedRoomShadows;
    constexpr int32 AllStages[]={1,2,3,2};
    const int32 RunCount=SingleShadowStage>0?2:UE_ARRAY_COUNT(AllStages);
    if(Phase==EMemoryPhase::Hub)
    {
        if(WorldCount!=0 || !Registered.IsEmpty() || IsValid(Spawner->SpawnedShadow))
        {Fail(TEXT("shadow survived return to storage"));return;}
        if(SingleShadowRuns==RunCount)
        {
            UE_LOG(LogTemp,Display,TEXT("ROOM_SHADOW_TEST_PASS runs=%d replay=1 cleanup=1"),SingleShadowRuns);
            FPlatformMisc::RequestExit(false);
            return;
        }
        const int32 Stage=SingleShadowStage>0?SingleShadowStage:AllStages[SingleShadowRuns];
        SelectStage(Stage);
        Today=0;
        DoAction(EMemoryNarrativeAction::ContinueCalendar);
        return;
    }

    if(!ChapterPCG.IsValid()){Fail(TEXT("missing chapter"));return;}
    const int32 Expected=MemoryNarrativeText::ChapterShadowCount(CurrentChapter,ChapterDifficulty);
    TSet<const AActor*> Emitters;
    for(AMemoryRoomPCG* Population:Spawner->RoomPCGActors)
        if(IsValid(Population) && Population->bGenerateShadow && IsValid(Population->SourceRoom))
            Emitters.Add(Population->SourceRoom);
    const double Now=World.GetTimeSeconds();
    if(SingleShadowSampleAt<0.)SingleShadowSampleAt=Now;
    const bool Expired=Now-SingleShadowSampleAt>=45.;
    if(WorldCount>Expected || Registered.Num()>Expected || Emitters.Num()>Expected)
    {Fail(TEXT("too many shadows for the current layout"));return;}
    TSet<const AActor*> Owners;
    int32 Ready=0,Moving=0;
    FString Pending;
    for(AForgettingShadow* Shadow:Registered)
    {
        if(!IsValid(Shadow) || !IsValid(Shadow->AssignedRoom) || !Emitters.Contains(Shadow->AssignedRoom) ||
            !ChapterPCG->Rooms.Contains(Shadow->AssignedRoom) || Owners.Contains(Shadow->AssignedRoom))
        {Fail(TEXT("duplicate or invalid shadow room owner"));return;}
        Owners.Add(Shadow->AssignedRoom);
        const auto* AI=Cast<AAIController>(Shadow->GetController());
        const auto* Brain=AI?Cast<UBehaviorTreeComponent>(AI->GetBrainComponent()):nullptr;
        if(!Shadow->bPatrolReady || Shadow->bStoryMode || !Brain || !Brain->IsRunning() || Shadow->PatrolRoute.Num()<2)
        {
            Pending+=TEXT(" pending:")+GetNameSafe(Shadow->AssignedRoom);
            continue;
        }
        ++Ready;
        const FVector Start=RoomShadowPatrolStarts.FindOrAdd(Shadow,Shadow->GetActorLocation());
        if(FVector::Dist2D(Start,Shadow->GetActorLocation())>=35.)++Moving;
        else Pending+=TEXT(" stationary:")+GetNameSafe(Shadow->AssignedRoom);
    }
    if(Expected<=0 || WorldCount!=Expected || Owners.Num()!=Expected || Emitters.Num()!=Expected ||
        Ready!=Expected || Moving!=Expected)
    {
        if(Expired)
        {
            UE_LOG(LogTemp,Error,TEXT("ROOM_SHADOW_TEST_COUNT stage=%d rooms=%d world=%d owners=%d emitters=%d ready=%d moving=%d %s"),
                CurrentChapter,Expected,WorldCount,Owners.Num(),Emitters.Num(),Ready,Moving,*Pending);
            Fail(TEXT("configured shadows did not all reach patrol")); 
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("MemoryShadowEffectsQA")) && !bShadowEffectsQAPassed)
    {
        AForgettingShadow* Shadow=Registered[0];
        if(!TestShadowCamera.IsValid())TestShadowCamera=World.SpawnActor<ACameraActor>();
        if(!TestShadowCamera.IsValid()){Fail(TEXT("shadow camera spawn"));return;}
        const FVector Focus=Shadow->GetActorLocation()+FVector(0,0,36);
        FCollisionQueryParams ViewQuery(SCENE_QUERY_STAT(MemoryShadowEffectView),true,Shadow);
        ViewQuery.AddIgnoredActor(Player->GetPawn());
        for(AForgettingShadow* Other:Registered)ViewQuery.AddIgnoredActor(Other);
        FVector CameraPosition;
        bool bClearView=false;
        for(const double Angle:{65.,-65.,110.,-110.,0.,180.,30.,-30.})
        {
            const FVector Offset=Shadow->GetActorForwardVector().RotateAngleAxis(Angle,FVector::UpVector);
            const FVector At=Focus+Offset*245.+FVector(0,0,35);
            if(World.LineTraceTestByChannel(At,Focus,ECC_Visibility,ViewQuery) ||
                World.LineTraceTestByChannel(At,Focus+FVector(0,0,65),ECC_Visibility,ViewQuery))continue;
            CameraPosition=At;
            bClearView=true;
            break;
        }
        if(!bClearView)
        {
            if(Expired)Fail(TEXT("could not frame the moving shadow"));
            return;
        }
        TestShadowCamera->SetActorLocationAndRotation(CameraPosition,(Focus-CameraPosition).Rotation());
        Player->SetViewTarget(TestShadowCamera.Get());
        Player->PlayerCameraManager->UpdateCamera(0);

        int32 VisibleEchoes=0;
        bool bTrailVisible=false;
        for(const UPrimitiveComponent* Component:TInlineComponentArray<UPrimitiveComponent*>(Shadow))
        {
            const bool bEcho=Component->GetName().StartsWith(TEXT("ShadowMotionEcho"));
            const bool bTrail=Component->GetFName()==TEXT("ShadowTrail");
            if(!bEcho && !bTrail)continue;
            if(Component->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
                Component->CanEverAffectNavigation() || Component->GetGenerateOverlapEvents())
            {Fail(TEXT("shadow effect could interfere with movement"));return;}
            if(bTrail && Component->IsVisible() && CastChecked<UProceduralMeshComponent>(Component)->GetNumSections()>0)
                bTrailVisible=true;
            if(bEcho && Component->IsVisible())++VisibleEchoes;
        }
        if(!bTrailVisible || VisibleEchoes==0)
        {
            if(Expired)Fail(TEXT("patrolling shadow did not render motes and cloth echoes"));
            return;
        }
        if(Capture(TEXT("ShadowTrailWhilePatrolling"),0.))return;
        bShadowEffectsQAPassed=true;
        UE_LOG(LogTemp,Display,TEXT("MEMORY_SHADOW_EFFECTS_PASS trail=1 visible_echoes=%d collision=0 navigation=0"),VisibleEchoes);
        Player->SetViewTarget(Player->GetPawn());
        TestShadowCamera->Destroy();
        TestShadowCamera.Reset();
    }
    if(bTestBlockedPoint && !bBlockedQAPassed)
    {
        if(BlockedQAPoint==INDEX_NONE)
        {
            AForgettingShadow* Shadow=nullptr;
            for(AForgettingShadow* Candidate:Registered)
            {
                const FVector Goal=Candidate->PatrolRoute[Candidate->GetPatrolIndex()];
                if(Candidate->State==EMemoryShadowState::Patrol && FVector::Dist2D(Candidate->GetActorLocation(),Goal)>100.)
                {
                    Shadow=Candidate;
                    break;
                }
            }
            if(!Shadow)
            {
                if(Expired)Fail(TEXT("no shadow was between patrol points"));
                return;
            }
            BlockedQAActor=Shadow;
            BlockedQAPoint=Shadow->GetPatrolIndex();
            OriginalQAPoint=Shadow->PatrolRoute[BlockedQAPoint];
            Shadow->PatrolRoute[BlockedQAPoint]=OriginalQAPoint+FVector(90000.,90000.,30000.);
            if(auto* AI=Cast<AAIController>(Shadow->GetController()))AI->StopMovement();
            BlockedQAStart=Now;
            return;
        }
        AForgettingShadow* Shadow=BlockedQAActor.Get();
        if(!Shadow || Now-BlockedQAStart>8.){Fail(TEXT("shadow did not skip the blocked patrol point"));return;}
        if(Shadow->GetPatrolIndex()==BlockedQAPoint)return;
        Shadow->PatrolRoute[BlockedQAPoint]=OriginalQAPoint;
        bBlockedQAPassed=true;
        UE_LOG(LogTemp,Display,TEXT("MEMORY_SHADOW_BLOCKED_TEST_PASS stage=%d"),CurrentChapter);
    }
    UE_LOG(LogTemp,Display,TEXT("ROOM_SHADOW_TEST_STAGE_PASS stage=%d rooms=%d world=%d assigned=%d emitters=%d patrolling=%d"),
        CurrentChapter,Expected,WorldCount,Owners.Num(),Emitters.Num(),Moving);
    ++SingleShadowRuns;
    BlockedQAActor.Reset();
    BlockedQAPoint=INDEX_NONE;
    bBlockedQAPassed=false;
    SingleShadowSampleAt=-1.;
    RoomShadowPatrolStarts.Reset();
    DoAction(EMemoryNarrativeAction::Abandon);
    DoAction(EMemoryNarrativeAction::ConfirmReturn);
}
