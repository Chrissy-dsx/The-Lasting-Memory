#include "ProceduralMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "UObject/UObjectIterator.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

void FMemoryNarrativeSession::ValidateShadowPresentation()
{
    using T=FShadowPresentationTest;
    auto& S=ShadowPresentationTest;
    const double Now=World.GetTimeSeconds();
    ACharacter* Pawn=Cast<ACharacter>(Player->GetPawn());
    AForgettingShadow* G=S.Ghost.Get();
    auto Fail=[&](const TCHAR* Message)
    {
        UE_LOG(LogTemp,Error,TEXT("SHADOW_PRESENTATION_FAIL step=%d %s"),int32(S.Step),Message);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    auto Next=[&](T::EStep Step){S.Step=Step;S.Mark=Now;};
    if(!Pawn || !ChapterPCG.IsValid() || !Spawner.IsValid()){Fail(TEXT("chapter missing"));return;}
    if(S.Step==T::Setup)
    {
        G=nullptr;
        for(auto Shadow:Spawner->SpawnedRoomShadows)
            if(IsValid(Shadow) && Shadow->bPatrolReady && Shadow->PatrolRoute.Num()==2)
            {G=Shadow.Get();break;}
        if(!G)return;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(ShadowTestPlacement),false,Pawn);
        for(auto Spirit:Spawner->SpawnedRoomShadows)if(IsValid(Spirit))Q.AddIgnoredActor(Spirit.Get());
        if(IsValid(Spawner->SpawnedCompanion))Q.AddIgnoredActor(Spawner->SpawnedCompanion.Get());
        const FVector Height(0,0,G->GetSimpleCollisionHalfHeight()+2.);
        const FCollisionShape GhostBody=FCollisionShape::MakeCapsule(G->GetSimpleCollisionRadius(),G->GetSimpleCollisionHalfHeight());
        const FCollisionShape PlayerBody=FCollisionShape::MakeCapsule(Pawn->GetSimpleCollisionRadius(),Pawn->GetSimpleCollisionHalfHeight());
        const FVector Lift(0,0,Pawn->GetSimpleCollisionHalfHeight()+2.);
        FVector CameraAt,Target;
        bool Found=false;
        auto Rooms=ChapterPCG->Rooms;
        // Prefer the authored tiled pool, whose floor surface matches collision.
        Rooms.StableSort([](const TObjectPtr<AActor>& A,const TObjectPtr<AActor>& B)
        {return A->GetName().Contains(TEXT("room_Sun03")) && !B->GetName().Contains(TEXT("room_Sun03"));});
        for(auto Room:Rooms)
        {
            if(Found)break;
            if(!IsValid(Room))continue;
            if(FParse::Param(FCommandLine::Get(),TEXT("MemoryShadowQAUsePartyRoom")) &&
                !Room->GetName().Contains(TEXT("roomFJH1")))continue;
            const auto& Floors=ChapterPCG->GetPlayerWalkFloors(Room);
            for(int32 I=0;I<Floors.Num() && !Found;I+=3)
            {
                const FVector A=Floors[I];
                if(World.OverlapBlockingTestByChannel(A+Height,FQuat::Identity,ECC_Pawn,GhostBody,Q))continue;
                const auto* AcrossDoor=Spawner->SpawnedRoomShadows.FindByPredicate([&](const AForgettingShadow* W)
                {
                    if(!IsValid(W) || !W->bPatrolReady || W->AssignedRoom==Room || W->PatrolRoute.Num()!=2 ||
                        FVector::Dist2D(A,W->BirthLocation)<W->BirthSafeRadius+550.)return false;
                    const double RouteRange=FMath::Min(FVector::Dist2D(A,W->PatrolRoute[0]),FVector::Dist2D(A,W->PatrolRoute[1]));
                    return RouteRange>180. && RouteRange<W->MaxRouteChaseDistance-60.;
                });
                if(!AcrossDoor)continue;
                G=AcrossDoor->Get();
                for(int32 J=0;J<Floors.Num() && !Found;J+=3)
                {
                    const FVector B=Floors[J];
                    const double Span=FVector::Dist2D(A,B);
                    if(Span<250. || Span>FMath::Min(420.f,G->DetectionDistance-45.f) || FMath::Abs(A.Z-B.Z)>18.)continue;
                    const FVector Axis=(B-A).GetSafeNormal2D(),Side=FVector::CrossProduct(FVector::UpVector,Axis);
                    if(World.OverlapBlockingTestByChannel(B+Lift,FQuat::Identity,ECC_Pawn,PlayerBody,Q) ||
                        World.LineTraceTestByChannel(A+Height,B+Height,ECC_Visibility,Q))continue;
                    const FVector Focus=A+Axis*180.+FVector(0,0,65.);
                    for(double Sign:{1.,-1.})
                    {
                        const FVector Camera=A+Axis*300.+Side*(Sign*530.)+FVector(0,0,233.);
                        if(World.LineTraceTestByChannel(Camera,A+Height,ECC_Visibility,Q) ||
                            World.LineTraceTestByChannel(Camera,A+FVector(0,0,170.),ECC_Visibility,Q) ||
                            World.LineTraceTestByChannel(Camera,A+Axis*120.+FVector(0,0,8.),ECC_Visibility,Q) ||
                            World.LineTraceTestByChannel(Camera,Focus,ECC_Visibility,Q) ||
                            World.LineTraceTestByChannel(Camera,B+FVector(0,0,15),ECC_Visibility,Q))continue;
                        S.Start=A;S.Front=B;CameraAt=Camera;Target=Focus;Found=true;break;
                    }
                }
            }
        }
        if(!Found){Fail(TEXT("no unobscured player-accessible test span in another real room"));return;}
        S.Ghost=G;S.Room=G->AssignedRoom;S.Route=G->PatrolRoute;
        // This is an existing PCG actor, reset only its temporary awareness before staging.
        G->ConfigurePCGPatrol(S.Route,G->BirthLocation,false);
        for(auto Ghost:Spawner->SpawnedRoomShadows)
        {
            auto* AI=Cast<AAIController>(Ghost->GetController());
            if(!AI)continue;
            if(auto* Brain=Cast<UBehaviorTreeComponent>(AI->BrainComponent))Brain->PauseLogic(TEXT("Present chapter shadow"));
            AI->StopMovement();AI->ClearFocus(EAIFocusPriority::Gameplay);
            Ghost->GetCharacterMovement()->StopMovementImmediately();
        }
        S.Count=Spawner->SpawnedRoomShadows.Num();
        if(S.Count!=ChapterPCG->Rooms.Num()){Fail(TEXT("missing room at entry"));return;}
        const FRotator Facing=(S.Front-S.Start).Rotation();
        G->SetActorLocationAndRotation(S.Start+Height,Facing,false,nullptr,ETeleportType::TeleportPhysics);
        G->GetController()->SetControlRotation(Facing);G->bStoryMode=false;G->EnterV13State(EMemoryShadowState::Patrol);
        MovePawn(S.Front+Lift,(S.Start-S.Front).Rotation());
        S.Camera=World.SpawnActor<ACameraActor>(CameraAt,(Target-CameraAt).Rotation());
        if(!S.Camera.IsValid()){Fail(TEXT("camera spawn"));return;}
        S.Camera->GetCameraComponent()->FieldOfView=84.f;
        Pawn->SetActorHiddenInGame(true);
        if(FParse::Param(FCommandLine::Get(),TEXT("MemoryNarrativeCapture")))G->SightCone->SetHiddenInGame(true);
        Player->SetViewTarget(S.Camera.Get());Player->PlayerCameraManager->UpdateCamera(0);
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("MemoryNarrativeCapture")))
        {
            FAssetCompilingManager::Get().FinishAllCompilation();
            if(GShaderCompilingManager)GShaderCompilingManager->FinishAllCompilation();
        }
#endif
        Next(T::PatrolView);return;
    }
    if(!IsValid(G) || G->AssignedRoom!=S.Room.Get() || Spawner->SpawnedRoomShadows.Num()!=S.Count ||
        !Spawner->SpawnedRoomShadows.Contains(G)){Fail(TEXT("identity/room/count changed"));return;}
    if(Now-S.Mark>16.){Fail(TEXT("timed out"));return;}
    const FVector Axis=(S.Front-S.Start).GetSafeNormal2D();
    auto SetFacing=[&](FVector Direction)
    {
        G->SetActorRotation(Direction.Rotation());G->GetController()->SetControlRotation(Direction.Rotation());
    };
    auto ConeOK=[&](int State)
    {
        auto* Body=Cast<UMaterialInstanceDynamic>(G->SightCone->GetMaterial(0));
        auto* Edge=Cast<UMaterialInstanceDynamic>(G->SightCone->GetMaterial(1));
        auto* Fan=G->SightCone->GetProcMeshSection(0);
        auto* Rim=G->SightCone->GetProcMeshSection(1);
        if(!Body || !Edge || !Fan || !Rim || Fan->ProcVertexBuffer.Num()<32 || Rim->ProcIndexBuffer.Num()<32*6)return false;
        const auto Color=Body->K2_GetVectorParameterValue(TEXT("Tint"));
        const auto RimColor=Edge->K2_GetVectorParameterValue(TEXT("Tint"));
        const auto Opacity=Body->K2_GetScalarParameterValue(TEXT("Opacity")), RimOpacity=Edge->K2_GetScalarParameterValue(TEXT("Opacity"));
        const FColor Wanted=State==0?FColor(180,154,255):State==1?FColor(255,186,64):FColor(255,61,69);
        const FColor Outline=State==0?FColor(241,233,255):State==1?FColor(255,228,151):FColor(255,155,150);
        const bool Palette=Color.Equals(FLinearColor::FromSRGBColor(Wanted),.01f) &&
            RimColor.Equals(FLinearColor::FromSRGBColor(Outline),.01f);
        const auto& Vertices=Fan->ProcVertexBuffer;
        const FVector Mid=G->SightCone->GetComponentTransform().TransformVectorNoScale(Vertices[16].Position-Vertices[0].Position).GetSafeNormal2D();
        const bool Facing=G->SpiritVisual->IsVisible() && G->SpiritVisual->GetSkeletalMeshAsset() &&
            FVector::DotProduct(G->SpiritVisual->GetRightVector().GetSafeNormal2D(),G->GetActorForwardVector())>.998;
        return Facing && Palette && Opacity>=.18 && Opacity<=.45 && RimOpacity>=.70 && FVector::DotProduct(Mid,G->GetActorForwardVector())>.998;
    };
    auto CheckLevelPose=[&]()
    {
        const USkeletalMeshComponent* Mesh=G->SpiritVisual;
        const auto& Pose=Mesh->GetComponentSpaceTransforms();
        if(Pose.Num()<3 || !G->GhostEyes->IsVisible())return false;
        const double MeshZ=Mesh->GetRelativeLocation().Z;
        const double EyeZ=G->GetActorTransform().InverseTransformPosition(G->GhostEyes->GetComponentLocation()).Z;
        if(S.RestPose.IsEmpty())
        {
            S.RestPose=Pose;
            S.MeshHeight=MeshZ;
            S.EyeHeight=EyeZ;
        }
        if(Pose.Num()!=S.RestPose.Num() || FMath::Abs(MeshZ-S.MeshHeight)>.1 ||
            FMath::Abs(EyeZ-S.EyeHeight)>.1 || Mesh->GetUpVector().Z<.99999 ||
            FVector::DotProduct(Mesh->GetRightVector(),G->GetActorForwardVector())<.9999 ||
            FVector::DotProduct(G->SightCone->GetForwardVector(),G->GetActorForwardVector())<.9999)return false;
        for(int32 I=0;I<Pose.Num();++I)
            if(!Pose[I].GetLocation().Equals(S.RestPose[I].GetLocation(),.1) ||
                Pose[I].GetRotation().AngularDistance(S.RestPose[I].GetRotation())>FMath::DegreesToRadians(.15))return false;
        return true;
    };
    if(S.Step==T::PatrolView)
    {
        if(Now-S.Mark<.32)return;
        if(!G->CanSeePlayer(Pawn) || !ConeOK(0)){Fail(TEXT("patrol colour, rim, front or direction"));return;}
        if(Capture(TEXT("Shadow00GroundOnly"),.2))return;
        if(G->SightCone->bHiddenInGame){G->SightCone->SetHiddenInGame(false);S.Mark=Now;return;}
        if(!Captured.Contains(TEXT("Shadow01Patrol")))
        {
            const auto& Points=G->SightCone->GetProcMeshSection(0)->ProcVertexBuffer;
            const auto& Edges=G->SightCone->GetProcMeshSection(1)->ProcVertexBuffer;
            const auto Tfm=G->SightCone->GetComponentTransform();
            FVector2D Fill,Rim;
            const FVector FillPos=Tfm.TransformPosition(FMath::Lerp(Points[0].Position,Points[16].Position,.53));
            const FVector RimPos=Tfm.TransformPosition((Edges[64].Position+Edges[65].Position+Edges[66].Position+Edges[67].Position)*.25);
            if(Player->ProjectWorldLocationToScreen(FillPos,Fill) && Player->ProjectWorldLocationToScreen(RimPos,Rim))
            {
                FHitResult Ground;
                FCollisionQueryParams Q(SCENE_QUERY_STAT(ShadowConeTestSurface),true,G);
                World.LineTraceSingleByChannel(Ground,FillPos+FVector(0,0,100.),FillPos-FVector(0,0,150.),ECC_Visibility,Q);
                UE_LOG(LogTemp,Display,TEXT("SHADOW_SCREEN_SAMPLE fill=%.0f,%.0f edge=%.0f,%.0f origin=%s sample=%s surface=%s Z=%.1f rendered=%d hidden=%d"),
                    Fill.X,Fill.Y,Rim.X,Rim.Y,*S.Start.ToCompactString(),*FillPos.ToCompactString(),
                    *GetNameSafe(Ground.GetComponent()),Ground.ImpactPoint.Z,G->SightCone->IsVisible(),G->SightCone->bHiddenInGame);
            }
        }
        if(Capture(TEXT("Shadow01Patrol"),.2))return;
        if(!CheckLevelPose()){Fail(TEXT("could not observe level shadow pose"));return;}
        // The same AI focus mechanism is used by door scans and searches. Let movement rotate the actor.
        CastChecked<AAIController>(G->GetController())->SetFocalPoint(G->GetActorLocation()-Axis*500.);
        Next(T::Turn);return;
    }
    if(S.Step==T::Turn)
    {
        if(!CheckLevelPose()){Fail(TEXT("body tilted, bobbed, or articulated during an in-place turn"));return;}
        const double ForwardDot=FVector::DotProduct(Axis,G->GetActorForwardVector());
        if(ForwardDot>-.99 && ForwardDot<.99)++S.TurnSamples;
        if(ForwardDot<=-.999)Capture(TEXT("ShadowTurn180"),0.);
        else if(ForwardDot<=-.70)Capture(TEXT("ShadowTurn135"),0.);
        else if(ForwardDot<=0.)Capture(TEXT("ShadowTurn090"),0.);
        else if(ForwardDot<=.70)Capture(TEXT("ShadowTurn045"),0.);
        if(ForwardDot>-.999 || Now-S.Mark<1.0)return;
        if(S.TurnSamples<2){Fail(TEXT("no intermediate horizontal turn frames"));return;}
        if(G->CanSeePlayer(Pawn) || !ConeOK(0)){Fail(TEXT("rear still detects player or rotated cone disagrees"));return;}
        CastChecked<AAIController>(G->GetController())->ClearFocus(EAIFocusPriority::Gameplay);
        SetFacing(Axis);
        const FVector At=S.Start+Axis*135.+FVector(0,0,120.);
        S.Screen=World.SpawnActor<AActor>();
        auto* Wall=NewObject<UBoxComponent>(S.Screen.Get());
        S.Screen->AddInstanceComponent(Wall);S.Screen->SetRootComponent(Wall);
        Wall->SetBoxExtent(FVector(3.,140.,130.));Wall->SetCollisionProfileName(TEXT("BlockAll"));
        Wall->SetCanEverAffectNavigation(false);Wall->RegisterComponent();S.Screen->SetActorLocationAndRotation(At,Axis.Rotation());
        Next(T::Cover);return;
    }
    if(S.Step==T::Cover)
    {
        if(Now-S.Mark<.34)return;
        const auto* Fan=G->SightCone->GetProcMeshSection(0);
        if(!Fan || Fan->ProcVertexBuffer.Num()<32 || G->CanSeePlayer(Pawn) ||
            FVector::Dist2D(Fan->ProcVertexBuffer[16].Position,Fan->ProcVertexBuffer[0].Position)>145.)
        {Fail(TEXT("real visibility occluder failed to clip sight and cone"));return;}
        S.Screen->Destroy();G->EnterV13State(EMemoryShadowState::Suspicion);Next(T::Spot);return;
    }
    if(S.Step==T::Spot)
    {
        if(Now-S.Mark<.30)return;
        if(!ConeOK(1)){Fail(TEXT("suspicion/search is not amber with a bright rim"));return;}
        if(G->State==EMemoryShadowState::Suspicion){G->EnterV13State(EMemoryShadowState::Search);S.Mark=Now;return;}
        if(Capture(TEXT("Shadow02Amber"),.1))return;
        S.LastSense=Now;Next(T::Confirm);return;
    }
    if(S.Step==T::Confirm)
    {
        if(Now-S.LastSense>=.055)
        {
            G->SenseV13(Now-S.LastSense);G->EnterV13State(G->SelectV13State());S.LastSense=Now;
        }
        if(!G->IsActivelyChasing() || !ConeOK(2))return;
        if(Capture(TEXT("Shadow03Chase"),.1))return;
        MovePawn(S.Start+Axis*(Pawn->GetSimpleCollisionRadius()+G->GetSimpleCollisionRadius()-6.)+
            FVector(0,0,Pawn->GetSimpleCollisionHalfHeight()+2.),(-Axis).Rotation());
        Player->SetViewTarget(S.Camera.Get());Player->PlayerCameraManager->UpdateCamera(0.);
        if(!G->TryTouchPlayer(Pawn)){Fail(TEXT("normal chase capsule/visibility contact rejected"));return;}
        S.ContactTime=Now;Next(T::Contact);return;
    }
    if(S.Step==T::Contact)
    {
        const auto Stage=G->ContactPhase;
        const float Fade=Player->PlayerCameraManager->FadeAmount;
        if(Stage==EMemoryShadowContactPhase::Blackout)
        {
            if(Fade>.9f)
            {
                if(!Player->PlayerCameraManager->FadeColor.Equals(FLinearColor::Black,.01f)){Fail(TEXT("camera fade is not black"));return;}
                S.bSawBlack=true;Capture(TEXT("Shadow04Blackout"),0.);
            }
            return;
        }
        if(Stage==EMemoryShadowContactPhase::Smoke)
        {
            if(!S.bSawBlack || Fade>.04f || !G->DisappearSmoke || G->IsHidden())
            {Fail(TEXT("smoke before vision returned or missing effect"));return;}
            if(!S.bSawSmoke){S.bSawSmoke=true;S.SmokeAt=Now;}
            if(Now-S.SmokeAt>.36 && FParse::Param(FCommandLine::Get(),TEXT("MemoryNarrativeCapture")))
            {
                int32 Components=0, Active=0;
                for(TObjectIterator<UNiagaraComponent> It;It;++It)
                    if(It->GetWorld()==&World && It->GetAsset()==G->DisappearSmoke)
                    {
                        ++Components;
                        const double Distance=FVector::Dist2D(It->GetComponentLocation(),G->GetActorLocation());
                        if(It->IsActive() && Distance<50.)++Active;
                        if(!Captured.Contains(TEXT("Shadow05Smoke")))UE_LOG(LogTemp,Display,TEXT("SHADOW_EFFECT component=%s active=%d distance=%.1f"),
                            *GetNameSafe(*It),It->IsActive(),Distance);
                    }
                if(!Captured.Contains(TEXT("Shadow05Smoke")))UE_LOG(LogTemp,Display,TEXT("SHADOW_EFFECT_OBSERVED systems=%d active=%d"),Components,Active);
                Capture(TEXT("Shadow05Smoke"),0.);
                auto* Vapor=G->GetContactVapor();
                const auto* Clouds=Vapor?Vapor->GetProcMeshSection(0):nullptr;
                if(!Vapor || !Vapor->IsVisible() || !Clouds || Clouds->ProcVertexBuffer.Num()<150 ||
                    FVector::DistSquared2D(Vapor->GetComponentLocation(),G->GetActorLocation())>FMath::Square(65.))
                {Fail(TEXT("visible world-space smoke unavailable at the contact position"));return;}
            }
            return;
        }
        if(Stage!=EMemoryShadowContactPhase::Hidden || !S.bSawSmoke || !G->IsHidden())
        {Fail(TEXT("missing smoke or hidden stage"));return;}
        S.bSawHidden=true;
        if(G->IsActivelyChasing() || G->TryTouchPlayer(Pawn)){Fail(TEXT("hidden ghost still dangerous"));return;}
        UE_LOG(LogTemp,Display,TEXT("SHADOW_PRESENTATION_CAPTURED blackout=1 recoveredBeforeSmoke=1 smokeAfter=%.2f hiddenAfter=%.2f count=%d"),S.SmokeAt-S.ContactTime,Now-S.ContactTime,S.Count);
        MovePawn(DungeonEntry,DungeonRotation);
        auto* AI=Cast<AAIController>(G->GetController());
        if(auto* Brain=AI?Cast<UBehaviorTreeComponent>(AI->BrainComponent):nullptr)Brain->ResumeLogic(TEXT("Verify restored patrol"));
        Next(T::Reappear);return;
    }
    if(S.Step==T::Reappear)
    {
        if(G->ContactPhase!=EMemoryShadowContactPhase::Active)return;
        const FVector Where=G->GetActorLocation();
        if(Now-S.Mark<1. || G->IsHidden() || !G->bPatrolReady || G->PatrolRoute!=S.Route ||
            !S.Route.ContainsByPredicate([&](FVector P){return FVector::Dist2D(Where,P)<175.;}))
        {Fail(TEXT("shadow failed to return visibly to its assigned route"));return;}
        S.Home=Where;Next(T::PatrolAgain);return;
    }
    if(G->State!=EMemoryShadowState::Patrol)return;
    if(FMath::Abs(G->SpiritVisual->GetRelativeLocation().Z-S.MeshHeight)>.1 || G->SpiritVisual->GetUpVector().Z<.99999)
    {Fail(TEXT("visual mount shifted or tilted during restored patrol"));return;}
    if(G->GetVelocity().SizeSquared2D()>25.)++S.MovingSamples;
    if(FVector::Dist2D(G->GetActorLocation(),S.Home)<35. || S.MovingSamples<3)return;
    UE_LOG(LogTemp,Display,TEXT("SHADOW_LEVEL_TURN_PASS angle=180 intermediateFrames=%d movingFrames=%d bones=%d levelBody=1 stableEyes=1 alignedCone=1"),
        S.TurnSamples,S.MovingSamples,S.RestPose.Num());
    UE_LOG(LogTemp,Display,TEXT("SHADOW_PRESENTATION_PASS count=%d owner=%s sameActor=%s black=1 smoke=1 patrolMoved=1 front=1 rear=1 cover=1 palette=3 brightRims=1"),
        S.Count,*GetNameSafe(S.Room.Get()),*GetNameSafe(G));
    FPlatformMisc::RequestExit(false);
}
