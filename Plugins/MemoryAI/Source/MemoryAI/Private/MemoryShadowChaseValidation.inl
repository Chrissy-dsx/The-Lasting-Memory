void FMemoryNarrativeSession::ValidateShadowChase()
{
    using EStep=FShadowChaseValidation::EStep;
    using EState=EMemoryShadowState;
    auto& Test=ShadowChaseTest;
    const double Now=World.GetTimeSeconds();
    auto Fail=[&](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("SHADOW_CHASE_TEST_FAIL step=%d %s"),static_cast<int32>(Test.Step),Reason);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    auto* Pawn=Cast<ACharacter>(Player->GetPawn());
    if(!IsValid(Pawn)){Fail(TEXT("missing player character"));return;}
    if(Test.StartedAt<0.)Test.StartedAt=Now;
    if(Now-Test.StartedAt>42.){Fail(TEXT("timed out"));return;}

    const FVector Arena(24000.,24000.,50000.);
    auto PlacePlayer=[&](FVector Ground)
    {
        MovePawn(Ground+FVector(0,0,Pawn->GetSimpleCollisionHalfHeight()+2.),FRotator::ZeroRotator);
        Pawn->GetCharacterMovement()->DisableMovement();
    };
    auto SpawnProbe=[&]() -> AForgettingShadow*
    {
        if(Test.Probe.IsValid())
        {
            Spawner->SpawnedRoomShadows.Remove(Test.Probe.Get());
            if(AController* OldController=Test.Probe->GetController())OldController->Destroy();
            Test.Probe->Destroy();
        }
        FActorSpawnParameters Spawn;
        Spawn.ObjectFlags|=RF_Transient;
        Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Ghost=World.SpawnActor<AForgettingShadow>(Arena+FVector(0,0,75.),FRotator::ZeroRotator,Spawn);
        if(!IsValid(Ghost))return nullptr;
        Test.Probe=Ghost;
        Ghost->ConfigureV13Phase(1);
        Ghost->ConfigurePCGPatrol({Arena,Arena+FVector(0,400.,0)},Arena+FVector(0,-2500.,0),false);
        auto* AI=Cast<AAIController>(Ghost->GetController());
        auto* Brain=AI?Cast<UBehaviorTreeComponent>(AI->GetBrainComponent()):nullptr;
        if(!Brain || !Brain->IsRunning())return nullptr;
        // The generated-room case runs the real tree. For time-bound transitions,
        // sample the same native perception method with controlled sight and movement.
        Brain->StopTree(EBTStopMode::Forced);
        Ghost->SetActorTickEnabled(false);
        Ghost->GetCharacterMovement()->DisableMovement();
        Spawner->SpawnedRoomShadows.Add(Ghost);
        Test.LastSenseAt=Now;
        return Ghost;
    };

    if(Test.Step==EStep::Patrol || Test.Step==EStep::LeaveDoor)
    {
        if(!Test.DoorProbe.IsValid())
        {
            const auto* Found=Spawner->SpawnedRoomShadows.FindByPredicate([](const auto& Ghost)
                {return IsValid(Ghost) && Ghost->bPatrolReady && Ghost->PatrolRoute.Num()==2 &&
                    !Ghost->GetPatrolDoorOutward().IsNearlyZero();});
            if(Found)Test.DoorProbe=Found->Get();
        }
        auto* Ghost=Test.DoorProbe.Get();
        auto* AI=Ghost?Cast<AAIController>(Ghost->GetController()):nullptr;
        auto* Brain=AI?Cast<UBehaviorTreeComponent>(AI->GetBrainComponent()):nullptr;
        if(!Brain || !Brain->IsRunning())
        {
            if(Now-Test.StartedAt>25.)Fail(TEXT("no generated doorway patrol with a running behavior tree"));
            return;
        }
        if(Now>=Test.NextPatrolLog)
        {
            Test.NextPatrolLog=Now+3.;
            const auto* Path=AI->GetPathFollowingComponent();
            const FVector Target=Path->GetCurrentTargetLocation();
            const auto* Move=Ghost->GetCharacterMovement();
            const auto* Capsule=Ghost->GetCapsuleComponent();
            const FVector Position=Ghost->GetActorLocation();
            const FVector Direction=(Target-Position).GetSafeNormal2D();
            FCollisionQueryParams Query(SCENE_QUERY_STAT(ShadowPatrolCheck),false,Ghost);
            FHitResult Hit;
            World.SweepSingleByChannel(Hit,Position,Position+Direction*80.,FQuat::Identity,ECC_Pawn,
                FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight()),Query);
            UE_LOG(LogTemp,Display,TEXT("SHADOW_CHASE_TEST_PATROL state=%d index=%d status=%d mode=%d pos=%s velocity=%s path_target=%s obstruction=%s"),
                int32(Ghost->State),Ghost->GetPatrolIndex(),int32(AI->GetMoveStatus()),int32(Move->MovementMode),
                *Position.ToCompactString(),*Ghost->GetVelocity().ToCompactString(),*Target.ToCompactString(),*GetNameSafe(Hit.GetComponent()));
        }
        if(Test.Step==EStep::Patrol)
        {
            if(Ghost->IsPatrolScanningDoor())
            {
                if(Test.DoorScanAt<0.)Test.DoorScanAt=Now;
                const FVector Outward=Ghost->GetPatrolDoorOutward().GetSafeNormal2D();
                Test.bLookedOut|=FVector::DotProduct(Outward,Ghost->GetActorForwardVector().GetSafeNormal2D())>.75;
                if(Now-Test.DoorScanAt>.12 && Ghost->GetVelocity().Size2D()>25.)
                {Fail(TEXT("shadow did not stop at the doorway"));return;}
            }
            else if(Test.DoorScanAt>=0.)
            {
                const double Pause=Now-Test.DoorScanAt;
                if(!Test.bLookedOut || Pause<.40 || Pause>.68)
                {Fail(TEXT("doorway did not pause and look outward for about half a second"));return;}
                Test.Step=EStep::LeaveDoor;
                UE_LOG(LogTemp,Display,TEXT("SHADOW_CHASE_TEST_DOOR_PASS pause=%.2f"),Pause);
            }
            return;
        }
        if(Ghost->GetPatrolIndex()!=0 || FVector::Dist2D(Ghost->GetActorLocation(),Ghost->PatrolRoute[1])<=100.)return;

        auto* Probe=SpawnProbe();
        if(!Probe){Fail(TEXT("cannot create a controlled shadow"));return;}
        Test.LastSeen=Probe->LastSeenLocation;
        PlacePlayer(Arena-FVector(250.,0,0));
        Test.NoisePoint=Pawn->GetActorLocation();
        auto* Movement=Pawn->GetCharacterMovement();
        Movement->SetMovementMode(MOVE_Walking);
        Movement->Velocity=FVector(-430.,0,0);
        Pawn->Tags.Remove(TEXT("MemorySilentWalk"));
        Pawn->Tags.AddUnique(TEXT("MemoryPlayerRunning"));
        auto* Inv=Inventory();
        if(!Inv){Fail(TEXT("missing player inventory noise source"));return;}
        Inv->bSilentWalking=false;
        Inv->TickComponent(0.f,LEVELTICK_All,&Inv->PrimaryComponentTick);
        Pawn->Tags.Remove(TEXT("MemoryPlayerRunning"));

        double StepTime=-1.;FVector Footstep;
        Inv->GetLastRunningFootstep(StepTime,Footstep);
        if(StepTime<0. || FMath::Abs(StepTime-Now)>.02 || !Footstep.Equals(Test.NoisePoint,8.))
        {Fail(TEXT("running failed to record a footstep"));return;}
        Test.NoisePoint=Footstep;
        PlacePlayer(Arena-FVector(390.,150.,0));
        Test.Step=EStep::Noise;
        Test.WindowStartedAt=Now;
        return;
    }

    auto* Ghost=Test.Probe.Get();
    if(!IsValid(Ghost)){Fail(TEXT("controlled shadow disappeared"));return;}
    if(Now-Test.LastSenseAt<.045)return;
    const float Delta=static_cast<float>(Now-Test.LastSenseAt);
    Test.LastSenseAt=Now;
    Ghost->SenseV13(Delta);
    const EState State=Ghost->SelectV13State();
    Ghost->EnterV13State(State);
    const double Elapsed=Now-Test.WindowStartedAt;
    auto Next=[&](EStep Step){Test.Step=Step;Test.WindowStartedAt=Now;};
    const FVector InFront=Arena+FVector(300.,0,0);
    const FVector Behind=Arena-FVector(390.,150.,0);

    switch(Test.Step)
    {
        case EStep::Noise:
            if(State!=EState::Suspicion || !Ghost->GetInvestigationLocation().Equals(Test.NoisePoint,8.) ||
                !Ghost->LastSeenLocation.Equals(Test.LastSeen,8.) || View.Threat>.01f)
            {Fail(TEXT("one running step did not store a fixed investigation goal separate from sight"));return;}
            if(Elapsed<.20)return;
            if(!SpawnProbe()){Fail(TEXT("cannot create a new sight fixture"));return;}
            PlacePlayer(InFront);Next(EStep::FirstLook);
            UE_LOG(LogTemp,Display,TEXT("SHADOW_CHASE_TEST_NOISE_PASS fixed_goal=%s"),*Test.NoisePoint.ToCompactString());
            return;
        case EStep::FirstLook:
            if(State!=EState::Suspicion){Fail(TEXT("first brief sight should only trigger suspicion"));return;}
            if(Elapsed>=.23){PlacePlayer(Behind);Next(EStep::InterruptedLook);}
            return;
        case EStep::InterruptedLook:
            if(State==EState::Chase){Fail(TEXT("broken line of sight confirmed a chase"));return;}
            if(Elapsed>=.16){PlacePlayer(InFront);Next(EStep::Confirm);}
            return;
        case EStep::Confirm:
            if(State!=EState::Chase)
            {
                if(Elapsed>.68)Fail(TEXT("continuous sight did not confirm a chase in about half a second"));
                return;
            }
            if(Elapsed<.42){Fail(TEXT("shadow chased before half a second of continuous sight"));return;}
            Test.FirstChaseAt=Now;
            Test.LastSeen=Pawn->GetActorLocation();
            PlacePlayer(Behind);Next(EStep::Lose);
            UE_LOG(LogTemp,Display,TEXT("SHADOW_CHASE_TEST_SIGHT_PASS confirmation=%.2f"),Elapsed);
            return;
        case EStep::Lose:
            if(State==EState::Chase)
            {
                if(Elapsed>.10 && View.Threat<=.01f){Fail(TEXT("confirmed pursuit did not turn on the screen warning"));return;}
                if(Elapsed>.99)Fail(TEXT("shadow did not stop chasing after losing sight"));
                return;
            }
            if(State!=EState::Search || Elapsed<.70 || !Ghost->LastSeenLocation.Equals(Test.LastSeen,8.))
            {Fail(TEXT("search did not start after the visibility grace at the last visible position"));return;}
            Ghost->SetActorLocation(FVector(Test.LastSeen.X,Test.LastSeen.Y,Ghost->GetActorLocation().Z));
            Ghost->ExecuteV13State(Delta);
            PlacePlayer(Arena+FVector(620.,0,0));Next(EStep::Reacquire);
            UE_LOG(LogTemp,Display,TEXT("SHADOW_CHASE_TEST_LOSS_PASS grace=%.2f last_seen=%s"),Elapsed,*Test.LastSeen.ToCompactString());
            return;
        case EStep::Reacquire:
            if(View.Threat>.01f){Fail(TEXT("search did not turn off the chase warning"));return;}
            if(State==EState::Chase){Next(EStep::Deadline);return;}
            if(Elapsed>.7)Fail(TEXT("shadow did not resume its chase after reacquiring the player"));
            return;
        case EStep::Deadline:
        {
            const double SinceFirstChase=Now-Test.FirstChaseAt;
            if(State==EState::Chase)
            {
                if(SinceFirstChase>5.20)Fail(TEXT("reacquisition extended the five-second chase budget"));
                return;
            }
            if(State!=EState::Return || SinceFirstChase<4.84)
            {Fail(TEXT("shadow gave up early instead of reaching the original chase deadline"));return;}
            UE_LOG(LogTemp,Display,TEXT("SHADOW_CHASE_TEST_PASS door_pause=1 fixed_noise=1 confirm=1 search=1 reacquire=1 chase_budget=%.2f"),SinceFirstChase);
            FPlatformMisc::RequestExit(false);
            return;
        }
        default: return;
    }
}
