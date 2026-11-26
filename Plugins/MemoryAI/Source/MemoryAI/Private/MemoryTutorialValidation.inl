// Included after FMemoryNarrativeSession so this isolated regression exercises
// the same focus, input, inspection, 3-second hold, and album transition as play.
void FMemoryNarrativeSession::ValidateTutorial(float Dt)
{
    TutorialTestClock+=Dt;
    auto Fail=[](const TCHAR* Why){UE_LOG(LogTemp,Error,TEXT("V13_TUTORIAL_TEST_FAIL %s"),Why);FPlatformMisc::RequestExitWithStatus(false,1);};
    if(FPlatformTime::Seconds()-TestStarted>90){Fail(TEXT("timeout"));return;}
    auto CameraZ=[this]
    {
        FMinimalViewInfo Eye;
        Inventory()->FirstPersonCamera->GetCameraView(0,Eye);
        return Eye.Location.Z;
    };
    auto WaitForStance=[&](double Target,bool& bValid)
    {
        const double Time=World.GetTimeSeconds()-TutorialStanceStarted;
        if(Time>=.25 && Time<=.42)
        {
            const double Z=CameraZ();
            bTutorialSawIntermediateStance |= Z>FMath::Min(Target,TutorialStanceStartZ)+5.
                && Z<FMath::Max(Target,TutorialStanceStartZ)-5.;
        }
        if(Time<.61)return true;
        bValid=bTutorialSawIntermediateStance && FMath::Abs(CameraZ()-Target)<4.;
        return false;
    };
    auto Aim=[this](FVector Point,FVector Ground)
    {
        float Radius,Height;Player->GetPawn()->GetSimpleCollisionCylinder(Radius,Height);
        const FVector Position=Ground+FVector(0,0,Height+2);
        MovePawn(Position,(Point-(Position+FVector(8,0,Player->GetPawn()->BaseEyeHeight))).Rotation());
        Player->PlayerCameraManager->UpdateCamera(0);
    };
    if(TutorialTestStep==0)
    {
        if(Phase!=EMemoryPhase::Menu || TutorialTestClock<.5f)return;
        EnterTutorial();TutorialTestStep=1;TutorialTestClock=0;return;
    }
    if(TutorialTestStep==2 && Progress->bTutorialComplete)
    {
        UE_LOG(LogTemp,Display,TEXT("V13_TUTORIAL_TEST_PASS ordered_items=3 close_without_rotation=1 real_inspection_rotation=1 real_hold=3 half_progress=1 q_call=1 physical_cover=1 ctrl_crouch=1 alt_walk=1 album_transition=1"));
        bTutorialValidate=bValidate=false;FPlatformMisc::RequestExit(false);return;
    }
    if(Phase!=EMemoryPhase::Tutorial)return;
    const int32 Lesson=Tutorial.GetLessonIndex();
    if(View.Mode==EMemoryNarrativeViewMode::Inspect)
    {
        if(InspectElapsed<.35f)return;
        if(Capture(TEXT("TutorialInspection")))return;
        if(Lesson==2)
        {
            HandleKey(EKeys::E,true);HandleKey(EKeys::E,false);
            if(View.Mode!=EMemoryNarrativeViewMode::Play || Tutorial.GetLessonIndex()!=3)
                Fail(TEXT("E did not close inspection and advance without rotating the item"));
            return;
        }
        if(!bTutorialRotationTest)
        {
            Inventory()->RotateInspection(FVector2D(64,18));bTutorialRotationTest=true;
        }
        RevealDetail();CloseInspect();return;
    }
    if(FadeDuration>0)return;
    if(Capture(FName(*FString::Printf(TEXT("TutorialStep%d"),Lesson))))return;
    if(Lesson==0)
    {
        // Move and look with the same tag path used by Shift at runtime.
        bShiftPressed=true;
        const bool Alternate=static_cast<int32>(TutorialTestClock*16)%2==0;
        MovePawn(FVector(Alternate?-292:-232,-180,80105),FRotator(0,Alternate?18:47,0));return;
    }
    bShiftPressed=false;
    AMemoryFragment* Item=nullptr;ATuanziCompanion* CatActor=nullptr;AForgettingShadow* Demo=nullptr;AActor* Box=nullptr;
    for(auto Weak:TutorialActors)if(auto* Actor=Weak.Get())
    {
        if(auto* F=Cast<AMemoryFragment>(Actor);F && !F->bCollected && Tutorial.CanFocus(F))Item=F;
        if(auto* C=Cast<ATuanziCompanion>(Actor))CatActor=C;
        if(auto* S=Cast<AForgettingShadow>(Actor))Demo=S;
        if(Actor->ActorHasTag(TEXT("MemoryTutorialCover")))Box=Actor;
    }
    if(Lesson==1)
    {
        if(!CatActor || !Item || Item->NarrativeItem.ItemID!=FName(TEXT("M_1_08")))
        {Fail(TEXT("missing cat or original hair tie"));return;}
        Aim(Item->ItemMesh->Bounds.Origin,FVector(-230,-35,80002));
        if(FVector::Dist2D(CatActor->GetActorLocation(),FVector(-135,-46,80047))>80)return;
        if(!Item->ItemMesh->bRenderCustomDepth || Item->ItemMesh->CustomDepthStencilValue!=1 ||
            !Item->MemoryGlow || !Item->MemoryGlow->IsVisible())
        {Fail(TEXT("available memory item does not have a visible highlight"));return;}
        if(Capture(TEXT("TutorialPickupHighlight")))return;
        HandleKey(EKeys::E,true);HandleKey(EKeys::E,false);return;
    }
    if(Lesson==3)
    {
        AMemoryFragment* Frame=nullptr;
        for(auto Weak:TutorialActors)if(auto* F=Cast<AMemoryFragment>(Weak.Get());F && !F->bCollected && F->NarrativeItem.ItemID==FName(TEXT("M_1_03")))Frame=F;
        if(!Frame){Fail(TEXT("missing recall frame"));return;}
        if(Tutorial.WasRecallInterrupted() && !bTutorialHalfTest && !RecallTarget.IsValid())
        {
            if(Frame->RecallProgress<=.25f || Frame->RecallProgress>=.65f){Fail(TEXT("interrupted hold did not retain one half"));return;}
            bTutorialHalfTest=true;UE_LOG(LogTemp,Display,TEXT("V13_TUTORIAL_HALF_PROGRESS progress=%.3f"),Frame->RecallProgress);
        }
        Aim(Frame->ItemMesh->Bounds.Origin,FVector(-275,-86,80002));
        if(!RecallTarget.IsValid() && Tutorial.CanFocus(Frame))HandleKey(EKeys::E,true);
        return;
    }
    if(Lesson==4)
    {
        HandleKey(EKeys::E,false);
        if(!bTutorialHalfTest){Fail(TEXT("hold interruption not exercised"));return;}
        HandleKey(EKeys::Q,true);
        HandleKey(EKeys::Q,false);
        if(Tutorial.GetLessonIndex()!=5 || !CatActor || CatActor->GetCallCooldownRemaining()<28){Fail(TEXT("Q did not start real cat call"));return;}
        return;
    }
    if(Lesson==5)
    {
        if(!Item || !CatActor || Item->NarrativeItem.ItemID!=FName(TEXT("M_1_07")))
        {Fail(TEXT("missing cat or original schoolbook"));return;}
        Aim(Item->ItemMesh->Bounds.Origin,FVector(20,-35,80002));
        if(FVector::Dist2D(CatActor->GetActorLocation(),FVector(103,12,80047))>60)return;
        HandleKey(EKeys::E,true);HandleKey(EKeys::E,false);TutorialTestClock=0;return;
    }
    if(Lesson==6)
    {
        auto* Character=CastChecked<ACharacter>(Player->GetPawn());
        auto* Movement=Character->GetCharacterMovement();
        auto* Capsule=Character->GetCapsuleComponent();
        if(!HeldStanceKeys.Contains(EKeys::LeftControl))
        {
            const float StandingHeight=Capsule->GetScaledCapsuleHalfHeight();
            const double StandingEye=Character->GetPawnViewLocation().Z;
            TutorialStanceStartZ=CameraZ();
            HandleKey(EKeys::LeftAlt,true);TickMovement();
            Movement->UpdateCharacterStateBeforeMovement(Dt);
            if(Character->IsCrouched() || Movement->MaxWalkSpeed!=BaseRunSpeed*WalkSpeedFraction*.5f || !Inventory()->bSilentWalking)
            {Fail(TEXT("Alt must slow the player while standing"));return;}
            HandleKey(EKeys::LeftAlt,false);
            HandleKey(EKeys::LeftControl,true);TickMovement();
            Movement->UpdateCharacterStateBeforeMovement(Dt);
            if(!Character->IsCrouched() || Capsule->GetScaledCapsuleHalfHeight()>=StandingHeight ||
                Character->GetPawnViewLocation().Z>=StandingEye || Movement->MaxWalkSpeed!=BaseRunSpeed*WalkSpeedFraction)
            {Fail(TEXT("Ctrl must lower the capsule and viewpoint"));return;}
            TutorialStanceStarted=World.GetTimeSeconds();bTutorialSawIntermediateStance=false;
            if(FMath::Abs(CameraZ()-TutorialStanceStartZ)>4.)
            {Fail(TEXT("camera snapped at the start of crouch"));return;}
        }
        bool bAnimated=false;
        if(WaitForStance(Character->GetPawnViewLocation().Z,bAnimated))return;
        if(!bAnimated){Fail(TEXT("crouch camera transition did not finish in 0.6 seconds"));return;}
        const FVector Current=Character->GetActorLocation();
        const double CrouchedZ=80002.+Capsule->GetScaledCapsuleHalfHeight();
        // Approach behind the actual obstacle around its south edge.
        const FVector Destination(-215,Current.X>-170?-55:75,CrouchedZ);
        const FVector Next=FMath::VInterpConstantTo(Current,Destination,Dt,90.f);
        MovePawn(Next,FRotator(0,0,0));
        if(!Demo || !Box || Demo->bPatrolReady || !Demo->bTutorialDemonstrator){Fail(TEXT("unsafe or missing teaching shadow"));return;}
        return;
    }
    if(Lesson==7)
    {
        auto* Character=CastChecked<ACharacter>(Player->GetPawn());
        if(HeldStanceKeys.Contains(EKeys::LeftControl))
        {
            TutorialStanceStartZ=CameraZ();
            HandleKey(EKeys::LeftControl,false);TickMovement();
            Character->GetCharacterMovement()->UpdateCharacterStateBeforeMovement(Dt);
            if(Character->IsCrouched()){Fail(TEXT("releasing Ctrl must stand the player up"));return;}
            TutorialStanceStarted=World.GetTimeSeconds();bTutorialSawIntermediateStance=false;
            if(FMath::Abs(CameraZ()-TutorialStanceStartZ)>4.)
            {Fail(TEXT("camera snapped at the start of standing up"));return;}
        }
        bool bAnimated=false;
        if(WaitForStance(Character->GetPawnViewLocation().Z,bAnimated))return;
        if(!bAnimated){Fail(TEXT("standing camera transition did not finish in 0.6 seconds"));return;}
        UE_LOG(LogTemp,Display,TEXT("V13_STANCE_ANIMATION_PASS crouch_seconds=0.6 stand_seconds=0.6"));
        if(!bTutorialRotationTest || !bTutorialHalfTest || TutorialCount!=3){Fail(TEXT("tutorial completion omitted a lesson"));return;}
        if(!Demo || !Box || !Box->FindComponentByClass<UPrimitiveComponent>()){Fail(TEXT("physical cover missing"));return;}
        Aim(Storage.GetStoryTarget(),FVector(95,99,80002));FindInteraction();
        if(StorageFocus!=1){Fail(TEXT("completed album cannot focus"));return;}
        TutorialTestStep=2;HandleKey(EKeys::E,true);return;
    }
}
