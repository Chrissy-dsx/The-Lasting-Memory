#include "MemorySpiritMovement.h"

// Optional standalone regression using the generated swimming-pool room and the normal Q handling.
void FMemoryNarrativeSession::ValidateTuanziHeldRecall()
{
    auto& Test=TuanziHeldTest;
    auto* Cat=Spawner->SpawnedCompanion.Get();
    APawn* Pawn=Player->GetPawn();
    auto Fail=[](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("TUANZI_HELD_TEST_FAIL %s"),Reason);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    if(!IsValid(Cat) || !IsValid(Pawn)){Fail(TEXT("missing cat or player"));return;}
    const double Now=World.GetTimeSeconds();
    const double Age=Now-Test.PhaseTime;
    const float CatHalf=Cat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float CatRadius=Cat->GetCapsuleComponent()->GetScaledCapsuleRadius();
    const FCollisionShape Shape=FCollisionShape::MakeCapsule(CatRadius,CatHalf);
    FCollisionQueryParams Q(SCENE_QUERY_STAT(MemoryTuanziHeldTest),false,Cat);
    Q.AddIgnoredActor(Pawn);
    auto Ground=[&](FVector From,float Drop,FHitResult& Hit)
    {
        return World.LineTraceSingleByProfile(Hit,From,From-FVector(0,0,Drop),TEXT("Pawn"),Q)
            && !Hit.bStartPenetrating && Hit.ImpactNormal.Z>.71;
    };
    auto Blocked=[&](const FVector& Center)
    {
        return World.OverlapBlockingTestByProfile(Center,FQuat::Identity,TEXT("Pawn"),Shape,Q);
    };
    auto SendToPool=[&]()
    {
        if(auto* AI=Cast<AAIController>(Cat->GetController()))AI->StopMovement();
        Cat->GetCharacterMovement()->StopMovementImmediately();
        Cat->SetActorLocation(Test.PoolStart,false,nullptr,ETeleportType::TeleportPhysics);
    };
    auto InPool=[&]()
    {
        return FVector::DistSquared2D(Cat->GetActorLocation(),Test.PoolStart)<FMath::Square(70.f)
            && Cat->GetActorLocation().Z<Test.BankFloor.Z-100.;
    };
    auto AddBlock=[&](const FVector& Center,const FVector& Extent,const FQuat& Rotation)
    {
        auto* Box=NewObject<UBoxComponent>(Test.Fixture.Get());
        Test.Fixture->AddInstanceComponent(Box);
        Box->SetupAttachment(Test.Fixture->GetRootComponent());Box->SetBoxExtent(Extent);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->SetCollisionResponseToChannel(MemorySpiritMovement::Channel,ECR_Block);
        Box->SetCanEverAffectNavigation(false);
        Box->SetGenerateOverlapEvents(false);Box->RegisterComponent();
        Box->SetWorldLocationAndRotation(Center,Rotation);
        return Box;
    };
    auto CheckLanding=[&]()
    {
        const FVector Position=Cat->GetActorLocation();
        const FVector Offset=Position-Pawn->GetActorLocation();
        FHitResult Floor;
        if(!Ground(Position,CatHalf+15.,Floor) || Blocked(Position+FVector(0,0,1.)))return false;
        const double FootGap=Position.Z-CatHalf-Floor.ImpactPoint.Z;
        if(FootGap < -2. || FootGap > 14. || FMath::Abs(Test.BankFloor.Z-Floor.ImpactPoint.Z)>50.)return false;
        const FVector Ahead=FRotator(0,Player->GetControlRotation().Yaw,0).Vector();
        if(FVector::DotProduct(Offset.GetSafeNormal2D(),Ahead)<.05 || Offset.Size2D()<60. || Offset.Size2D()>330.)return false;
        UE_LOG(LogTemp,Display,TEXT("TUANZI_HELD_TEST_LANDING hold=%.3f distance=%.0f rise=%.0f floor_gap=%.1f facing_dot=%.2f"),
            Age,Offset.Size2D(),Position.Z-Test.PoolStart.Z,FootGap,FVector::DotProduct(Offset.GetSafeNormal2D(),Ahead));
        return true;
    };
    using EPhase=FTuanziHeldRecallTest::EPhase;
    auto Next=[&](EPhase Phase){Test.Phase=Phase;Test.PhaseTime=Now;};
    if(FParse::Param(FCommandLine::Get(),TEXT("MemoryTuanziRunningFollowValidate")))
    {
        const FVector Heading=FVector::ForwardVector;
        if(Test.Phase==EPhase::Setup)
        {
            // Keep player input, capsule movement, cat AI and physics active on a level,
            // straight stretch long enough to test catching a player who never stops.
            const FVector Floor=Pawn->GetActorLocation()+FVector(0,0,1500.);
            FActorSpawnParameters Params;Params.ObjectFlags|=RF_Transient;
            Test.Fixture=World.SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Params);
            if(!Test.Fixture.IsValid()){Fail(TEXT("unable to create sprint test floor"));return;}
            auto* Root=NewObject<USceneComponent>(Test.Fixture.Get());
            Test.Fixture->AddInstanceComponent(Root);Test.Fixture->SetRootComponent(Root);Root->RegisterComponent();
            AddBlock(Floor+Heading*1450.-FVector(0,0,30),FVector(3400.,350.,30.),FQuat::Identity);
            Test.BankFloor=Floor+FVector(0,0,Pawn->GetSimpleCollisionHalfHeight()+3.);
            MovePawn(Test.BankFloor,Heading.Rotation());
            LastSafe=Test.BankFloor;LastSafeRotation=Player->GetControlRotation();
            Test.PoolStart=Floor-Heading*1050.+FVector(0,0,CatHalf+3.);
            SendToPool();
            for(auto Shadow:Spawner->SpawnedRoomShadows)if(IsValid(Shadow))Shadow->bStoryMode=true;
            HandleKey(EKeys::LeftShift,true);
            Next(EPhase::Approach);
            UE_LOG(LogTemp,Display,TEXT("TUANZI_MOVING_FOLLOW_TEST_BEGIN separation=1050 sprint_speed=%.0f"),BaseRunSpeed);
        }
        Pawn->AddMovementInput(Heading,1.f,true);
        const double PlayerTravel=FVector::DotProduct(Pawn->GetActorLocation()-Test.BankFloor,Heading);
        const double CatTravel=FVector::DotProduct(Cat->GetActorLocation()-Test.PoolStart,Heading);
        const double Separation=FVector::Dist2D(Pawn->GetActorLocation(),Cat->GetActorLocation());
        if(Test.Phase==EPhase::Approach && Cat->IsCatchingUpToPlayer())Test.Phase=EPhase::LongHold;
        if(Test.Phase==EPhase::LongHold && !Cat->IsCatchingUpToPlayer() && Separation<=330.)
        {
            const double PlayerSpeed=Pawn->GetVelocity().Size2D();
            if(PlayerTravel<650. || PlayerSpeed<BaseRunSpeed*.9 || CatTravel<PlayerTravel+700.)
            {Fail(TEXT("sprint test ended without sustained player running and real catch-up"));return;}
            UE_LOG(LogTemp,Display,TEXT("TUANZI_MOVING_FOLLOW_TEST_PASS elapsed=%.2f separation=%.1f player_speed=%.1f player_travel=%.0f cat_travel=%.0f"),
                Now-Test.PhaseTime,Separation,PlayerSpeed,PlayerTravel,CatTravel);
            HandleKey(EKeys::LeftShift,false);Test.Fixture->Destroy();FPlatformMisc::RequestExit(false);return;
        }
        if(Now-Test.PhaseTime>8.)
        {
            UE_LOG(LogTemp,Error,TEXT("TUANZI_MOVING_FOLLOW_TEST_TIMEOUT separation=%.0f player_speed=%.0f cat_speed=%.0f player_travel=%.0f cat_travel=%.0f"),
                Separation,Pawn->GetVelocity().Size2D(),Cat->GetVelocity().Size2D(),PlayerTravel,CatTravel);
            Fail(TEXT("cat failed to catch a continuously sprinting player"));
        }
        return;
    }

    if(Test.Phase==EPhase::Setup)
    {
        if(Test.PhaseTime==0.)Test.PhaseTime=Now;
        if (!Progress->SeenHints.Contains(TEXT("CatRecallControls")))
        {
            if (Now-Test.PhaseTime>30.) Fail(TEXT("first-use cat controls hint missing"));
            return;
        }
        if (View.CatRecallProgress != -1.f){Fail(TEXT("recall progress visible before key press"));return;}
        // Leave the new hint on screen long enough to reach its normal opacity.
        if (Capture(TEXT("CatRecallControls"),.75))return;
        AActor* Pool=nullptr;
        for(AActor* Room:ChapterPCG->Rooms)if(IsValid(Room) && Room->GetClass()->GetName()==TEXT("room_Sun03_C")){Pool=Room;break;}
        if(!Pool){Fail(TEXT("generated swimming-pool room is missing"));return;}
        const FTransform T=Pool->GetActorTransform();
        const auto BankProbe=T.TransformPosition(FVector(100,250,105));
        FHitResult Floor;
        if(!Ground(BankProbe,220,Floor)){Fail(TEXT("no walkable poolside floor"));return;}
        Test.BankFloor=Floor.ImpactPoint;
        // Probe beneath the water mesh to find a standing cat in the actual pool basin.
        for(double X:{700.,850.,1050.,1200.})for(double Y:{480.,-480.,330.,-330.})
        {
            FHitResult Bottom;
            if(!Ground(T.TransformPosition(FVector(X,Y,-82)),235,Bottom) || Test.BankFloor.Z-Bottom.ImpactPoint.Z<140.)continue;
            const FVector Point=Bottom.ImpactPoint+FVector(0,0,CatHalf+3.);
            if(!Blocked(Point)){Test.PoolStart=Point;break;}
        }
        if(Test.PoolStart.IsZero()){Fail(TEXT("no physical pool bottom for cat"));return;}
        const FVector AlongBank=T.TransformVectorNoScale(FVector::YAxisVector).GetSafeNormal2D();
        MovePawn(Test.BankFloor+FVector(0,0,Pawn->GetSimpleCollisionHalfHeight()+3.),AlongBank.Rotation());
        LastSafe=Pawn->GetActorLocation();LastSafeRotation=Player->GetControlRotation();
        for(auto Shadow:Spawner->SpawnedRoomShadows)if(IsValid(Shadow))Shadow->bStoryMode=true;
        FActorSpawnParameters Params;Params.ObjectFlags|=RF_Transient;
        Test.Fixture=World.SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Params);
        if(!Test.Fixture.IsValid()){Fail(TEXT("unable to spawn temporary pool collision"));return;}
        auto* Root=NewObject<USceneComponent>(Test.Fixture.Get());
        Test.Fixture->AddInstanceComponent(Root);Test.Fixture->SetRootComponent(Root);Root->RegisterComponent();
        for(double Sign:{-1.,1.})
        {
            AddBlock(Test.PoolStart+FVector(Sign*(CatRadius+23.),0,0),FVector(7.,CatRadius+35.,80.),FQuat::Identity);
            AddBlock(Test.PoolStart+FVector(0,Sign*(CatRadius+23.),0),FVector(CatRadius+35.,7.,80.),FQuat::Identity);
        }
        SendToPool();
        HandleKey(EKeys::Q,true);
        Next(EPhase::ShortHold);
        UE_LOG(LogTemp,Display,TEXT("TUANZI_HELD_TEST_BEGIN room=%s bank=%s bottom_center=%s"),*Pool->GetName(),*Test.BankFloor.ToCompactString(),*Test.PoolStart.ToCompactString());
        return;
    }
    // The gameplay update runs before this assertion. Compare the visible progress to
    // world time rather than real time so slower test frames track the actual key hold.
    if (Test.Phase==EPhase::ShortHold || Test.Phase==EPhase::LongHold || Test.Phase==EPhase::BlockedFront)
    {
        if (Age>.10 && Age<2.95 &&
            (View.CatRecallProgress<0.f || View.CatRecallProgress>1.f ||
             !FMath::IsNearlyEqual(View.CatRecallProgress,static_cast<float>(Age/3.),.08f)))
        {Fail(TEXT("visible recall progress does not track the held Q duration"));return;}
    }
    if(Test.Phase==EPhase::ShortHold)
    {
        if (Age>=1.35 && Age<2.5)Capture(TEXT("CatRecallProgress"),0.);
        if(!InPool()){Fail(TEXT("teleported before three seconds"));return;}
        if(Age<2.65)return;
        HandleKey(EKeys::Q,false);Next(EPhase::Released);return;
    }
    if(Test.Phase==EPhase::Released)
    {
        if (View.CatRecallProgress != -1.f){Fail(TEXT("recall progress visible after release"));return;}
        if(!InPool()){Fail(TEXT("released short hold fired later"));return;}
        if(Age<.75)return;
        HandleKey(EKeys::Q,true);Next(EPhase::LongHold);return;
    }
    if(Test.Phase==EPhase::LongHold || Test.Phase==EPhase::BlockedFront)
    {
        if(InPool())
        {
            if(Age>3.6){Fail(TEXT("held Q did not rescue a trapped cat"));return;}
            return;
        }
        if (View.CatRecallProgress != -1.f){Fail(TEXT("recall progress visible after teleport"));return;}
        if(Age<2.99 || !CheckLanding()){Fail(TEXT("early, obstructed or unsupported arrival"));return;}
        if(Test.Phase==EPhase::LongHold)
        {
            // Simulate becoming trapped again while the original Q press is still held.
            SendToPool();Next(EPhase::StillHeld);
            return;
        }
        HandleKey(EKeys::Q,false);
        // Pick a straight, physically clear stretch of the generated chapter to
        // exercise real AI movement. No teleport fixture supplies the arrival.
        auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
        auto StartApproach=[&]()
        {
            if(!Nav)return false;
            const FVector CatHeight(0,0,CatHalf+3.);
            const FVector NavExtent(32.,32.,60.);
            for(AActor* Room:ChapterPCG->Rooms)
            {
                const auto& Floors=ChapterPCG->GetPlayerWalkFloors(Room);
                const int32 Stride=FMath::Max(1,Floors.Num()/96);
                for(int32 I=0;I<Floors.Num();I+=Stride)
                {
                    const FVector Feet=Floors[I];
                    FNavLocation PlayerFloor;
                    if(!Nav->ProjectPointToNavigation(Feet,PlayerFloor,NavExtent) ||
                        FVector::Dist(PlayerFloor.Location,Feet)>30.)continue;
                    for(const FVector& Facing:{FVector::ForwardVector,FVector::RightVector,-FVector::ForwardVector,-FVector::RightVector})
                    {
                        FNavLocation CatFloor;
                        if(!Nav->ProjectPointToNavigation(Feet+Facing*405.,CatFloor,NavExtent) ||
                            FMath::Abs(CatFloor.Location.Z-Feet.Z)>12.)continue;
                        FVector Hit;
                        if(UNavigationSystemV1::NavigationRaycast(&World,PlayerFloor.Location,CatFloor.Location,Hit,nullptr,Cat->GetController()))continue;
                        FHitResult Support;
                        if(!Ground(CatFloor.Location+FVector::UpVector*30.,65.f,Support) ||
                            FMath::Abs(Support.ImpactPoint.Z-Feet.Z)>12.)continue;
                        const FVector Start=Support.ImpactPoint+CatHeight;
                        if(Blocked(Start) || World.SweepTestByProfile(Feet+CatHeight,Start,FQuat::Identity,TEXT("Pawn"),Shape,Q))continue;
                        if(auto* AI=Cast<AAIController>(Cat->GetController()))AI->StopMovement();
                        Cat->GetCharacterMovement()->StopMovementImmediately();
                        MovePawn(Feet+FVector::UpVector*(Pawn->GetSimpleCollisionHalfHeight()+3.),Facing.Rotation());
                        LastSafe=Pawn->GetActorLocation();LastSafeRotation=Player->GetControlRotation();
                        Cat->SetActorLocation(Start,false,nullptr,ETeleportType::TeleportPhysics);
                        Test.ApproachStart=Cat->GetActorLocation();
                        UE_LOG(LogTemp,Display,TEXT("TUANZI_WALK_TEST_BEGIN room=%s distance=%.1f"),
                            *Room->GetName(),FVector::Dist2D(Pawn->GetActorLocation(),Start));
                        return true;
                    }
                }
            }
            return false;
        };
        if(!StartApproach()){Fail(TEXT("no clear and navigable four-metre approach found"));return;}
        HandleKey(EKeys::Q,true);Next(EPhase::Approach);return;
    }
    if(Test.Phase==EPhase::Approach)
    {
        const FVector At=Cat->GetActorLocation();
        const double StepDistance=FVector::Dist2D(Test.ApproachStart,At);
        const double MaxNaturalStep=Cat->GetCharacterMovement()->GetMaxSpeed()*World.GetDeltaSeconds()+15.;
        Test.ApproachStart=At;
        if(StepDistance>MaxNaturalStep)
        {Fail(TEXT("cat jumped position while a natural approach was possible"));return;}
        if(Age>=2.99){Fail(TEXT("cat failed to reach player on an open path before timeout"));return;}
        if(View.CatRecallProgress>=0.)return;
        if(Age<=.05 || !Cat->IsBesidePlayer(Pawn)){Fail(TEXT("recall ended before natural arrival"));return;}
        UE_LOG(LogTemp,Display,TEXT("TUANZI_WALK_TEST_ARRIVED seconds=%.3f distance=%.1f"),
            Age,FVector::Dist2D(Pawn->GetActorLocation(),At));
        SendToPool();Next(EPhase::ArrivedHeld);return;
    }
    if(Test.Phase==EPhase::ArrivedHeld)
    {
        if(View.CatRecallProgress>=0. || !InPool())
        {Fail(TEXT("completed walk triggered a delayed teleport or restarted the ring"));return;}
        if(Age<3.4)return;
        HandleKey(EKeys::Q,false);
        Test.Fixture->Destroy();
        UE_LOG(LogTemp,Display,TEXT("TUANZI_HELD_RECALL_TEST_PASS pool=room_Sun03 short_released=1 hold3=1 one_per_press=1 rearmed=1 blocked_front=1 grounded=1 first_hint=1 hold_progress=1 release_reset=1 completion_reset=1 walked_to_player=1 no_early_or_delayed_teleport=1"));
        FPlatformMisc::RequestExit(false);return;
    }
    if (View.CatRecallProgress != -1.f){Fail(TEXT("recall progress restarted without rearming"));return;}
    if(!InPool()){Fail(TEXT("repeated teleport without a new key press"));return;}
    if(Age<3.4)return;
    HandleKey(EKeys::Q,false);
    const FRotator Heading(0,Player->GetControlRotation().Yaw,0);
    AddBlock(Test.BankFloor+Heading.Vector()*145.+FVector(0,0,55.),FVector(38.,22.,55.),Heading.Quaternion());
    HandleKey(EKeys::Q,true);Next(EPhase::BlockedFront);
}
