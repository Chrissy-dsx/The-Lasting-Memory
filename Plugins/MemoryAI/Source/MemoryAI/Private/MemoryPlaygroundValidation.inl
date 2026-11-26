void FMemoryNarrativeSession::ValidatePlayground()
{
    auto Fail=[](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("FJH_PLAYGROUND_FAIL %s"),Reason);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    if(Playgrounds.IsEmpty()){Fail(TEXT("roomFJH2 playground missing"));return;}
    auto& Playground=Playgrounds[0];
    UStaticMeshComponent* Child=Playground.GetChild();
    auto* ChildMaterial=Child?Cast<UMaterialInstanceDynamic>(Child->GetMaterial(0)):nullptr;
    if(!Child || !Child->IsRegistered() || !ChildMaterial || ChildMaterial->GetBlendMode()!=BLEND_Translucent)
    {
        Fail(TEXT("child mesh or translucent material missing"));
        return;
    }
    auto ChildPresence=[&]{return ChildMaterial->K2_GetScalarParameterValue(FName(TEXT("ChildPresence")));};
    auto ChildIsFading=[&]{return ChildPresence()>0.f && ChildPresence()<1.f;};
    using Action=EMemoryPlaygroundAction;
    AActor* Room=Child->GetOwner();
    const UStaticMeshComponent* SwingQuestion=nullptr;
    const UStaticMeshComponent* SeesawQuestion=nullptr;
    const UStaticMeshComponent* Tree=nullptr;
    const UStaticMeshComponent* Trunk=nullptr;
    const UStaticMeshComponent* Floor=nullptr;
    const UStaticMeshComponent* Horse=nullptr;
    const UStaticMeshComponent* Beam=nullptr;
    for(const auto* Part:TInlineComponentArray<UStaticMeshComponent*>(Room))
    {
        if(Part->GetFName()==FName(TEXT("QuestionOnSwing")))SwingQuestion=Part;
        if(Part->GetFName()==FName(TEXT("QuestionOnSeesaw")))SeesawQuestion=Part;
        if(Part->GetFName()==FName(TEXT("TreePart0")))Tree=Part;
        if(Part->GetFName()==FName(TEXT("TreeTrunkCollision")))Trunk=Part;
        if(Part->GetFName()==FName(TEXT("Floor_0")))Floor=Part;
        if(Part->GetFName()==FName(TEXT("RockingHorsePart0")))Horse=Part;
        if(Part->GetFName()==FName(TEXT("SeesawPart0")))Beam=Part;
    }
    if(!SwingQuestion || !SeesawQuestion){Fail(TEXT("missing original playground question marks"));return;}
    auto AimAtChild=[&]
    {
        FVector Eye;FRotator Rotation;Player->GetPlayerViewPoint(Eye,Rotation);
        Player->SetControlRotation((Child->GetComponentLocation()+FVector(0,0,36)-Eye).Rotation());
        Player->PlayerCameraManager->UpdateCamera(0);
    };

    auto AimFromFloor=[&](const FVector& Point,const auto& HasFocus)
    {
        if(!ChapterPCG.IsValid())return false;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(MemoryPlaygroundValidationFloor),false,Player->GetPawn());
        float Radius,Height;Player->GetPawn()->GetSimpleCollisionCylinder(Radius,Height);
        for(float Distance:{90.f,125.f,155.f})
        {
            for(int32 Index=0;Index<12;++Index)
            {
                const FVector Offset=FVector(Distance,0,0).RotateAngleAxis(Index*30.f,FVector::UpVector);
                const FVector Probe=Point+Offset;
                FHitResult Ground;
                if(!World.LineTraceSingleByChannel(Ground,Probe+FVector(0,0,50),Probe-FVector(0,0,400),ECC_Pawn,Query) ||
                    !ChapterPCG->IsPlayerFloorReachable(Room,Ground.ImpactPoint))continue;
                const FVector Position=Ground.ImpactPoint+FVector(0,0,Height+2);
                const FVector Eye=Position+FVector(0,0,Player->GetPawn()->BaseEyeHeight);
                MovePawn(Position,(Point-Eye).Rotation());
                Player->PlayerCameraManager->UpdateCamera(0);
                FindInteraction();
                if(HasFocus())return true;
            }
        }
        return false;
    };
    auto AimAtRide=[&](Action Target)
    {
        return AimFromFloor(Playground.GetInteractionPoint(Target),[&]{return FocusedPlayground==&Playground && PlaygroundAction==Target;});
    };
    auto FindReward=[&]() -> AMemoryFragment*
    {
        for(auto Fragment:Spawner->SpawnedFragments)
            if(IsValid(Fragment) && Fragment->NarrativeItem.ItemID==PlaygroundRewardId)return Fragment;
        return nullptr;
    };
    auto PressE=[&]
    {
        HandleKey(EKeys::E,true);
        HandleKey(EKeys::E,false);
    };
    if(PlaygroundTestStep==0)
    {
        int32 RandomFrogs=0;
        for(const AMemoryFragment* Item:Spawner->SpawnedFragments)
            if(IsValid(Item) && Item->NarrativeItem.ItemID==FName(TEXT("M_1_TinFrog")))++RandomFrogs;
        if(RandomFrogs!=1){Fail(TEXT("childhood PCG must supply one ordinary tin frog"));return;}
        if(!bPlaygroundRewardPending || FindReward())
        {Fail(TEXT("playground reward spawned before the puzzle"));return;}
        if(!FParse::Param(FCommandLine::Get(),TEXT("MemoryPlaygroundRewardValidate")))
        {
            AActor* PartyRoom=nullptr;
            for(AActor* Candidate:ChapterPCG->Rooms)
                if(Candidate->GetClass()->GetFName()==FName(TEXT("roomFJH1_C"))){PartyRoom=Candidate;break;}
            if(!PartyRoom){Fail(TEXT("FJH1 party room missing"));return;}
#if WITH_EDITOR
            const FName PartyPhoto(TEXT("FJH1_InstancedBalloons"));
            if(FParse::Param(FCommandLine::Get(),TEXT("MemoryNarrativeCapture")) && !Captured.Contains(PartyPhoto))
            {
                if(!CaptureStarted.Contains(PartyPhoto))FAssetCompilingManager::Get().FinishAllCompilation();
                const FTransform PartyTransform=PartyRoom->GetActorTransform();
                const FVector Position=PartyTransform.TransformPosition(FVector(415,40,151));
                const FVector Aim=PartyTransform.TransformPosition(FVector(1065,40,250));
                MovePawn(Position,(Aim-Position-FVector(0,0,Player->GetPawn()->BaseEyeHeight)).Rotation());
                if(Capture(PartyPhoto))return;
            }
#endif
            FActorSpawnParameters ReferenceSpawn;
            ReferenceSpawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            AActor* Reference=World.SpawnActor<AActor>(PartyRoom->GetClass(),FVector(0,0,30000),FRotator::ZeroRotator,ReferenceSpawn);
            if(!Reference){Fail(TEXT("could not load original party room for comparison"));return;}
            auto IsBalloon=[](const UStaticMeshComponent* Component)
            {return Component->GetStaticMesh() && Component->GetStaticMesh()->GetFName()==FName(TEXT("party_balloon"));};
            TInlineComponentArray<UStaticMeshComponent*> OriginalBalloons(Reference);
            OriginalBalloons.RemoveAll([&](const UStaticMeshComponent* Component){return !IsBalloon(Component);});
            const FTransform ReferenceRoot=Reference->GetRootComponent()->GetComponentTransform();
            const FTransform PartyRoot=PartyRoom->GetRootComponent()->GetComponentTransform();
            // A doorway balloon may use a different collision policy from another of the same color.
            TArray<const UStaticMeshComponent*> GroupExamples;
            for(const UStaticMeshComponent* Original:OriginalBalloons)
            {
                const bool bExisting=GroupExamples.ContainsByPredicate([Original](const UStaticMeshComponent* Other)
                {
                    return Original->GetMaterials()==Other->GetMaterials() && Original->Mobility==Other->Mobility &&
                        Original->CastShadow==Other->CastShadow && Original->IsVisible()==Other->IsVisible() &&
                        Original->bHiddenInGame==Other->bHiddenInGame && Original->GetCollisionProfileName()==Other->GetCollisionProfileName() &&
                        Original->GetCollisionObjectType()==Other->GetCollisionObjectType() && Original->GetCollisionEnabled()==Other->GetCollisionEnabled() &&
                        Original->GetCollisionResponseToChannels()==Other->GetCollisionResponseToChannels() &&
                        Original->GetGenerateOverlapEvents()==Other->GetGenerateOverlapEvents() &&
                        Original->CanEverAffectNavigation()==Other->CanEverAffectNavigation();
                });
                if(!bExisting)GroupExamples.Add(Original);
            }
            const int32 ExpectedBatches=GroupExamples.Num();
            bool bBalloonsMatch=OriginalBalloons.Num()==36;
            int32 Instances=0,Batches=0;
            for(const auto* Component:TInlineComponentArray<UStaticMeshComponent*>(PartyRoom))
            {
                if(!IsBalloon(Component))continue;
                const auto* Batch=Cast<UInstancedStaticMeshComponent>(Component);
                if(!Batch){bBalloonsMatch=false;continue;}
                const auto Materials=Batch->GetMaterials();
                bBalloonsMatch &= Materials.Num()==2 && Materials[1] && Materials[1]->IsTwoSided();
                for(const UMaterialInterface* Material:Materials)
                    bBalloonsMatch &= Material && Material->GetMaterial()->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes);
                ++Batches;
                for(int32 Index=0;Index<Batch->GetInstanceCount();++Index)
                {
                    FTransform Instance;
                    if(!Batch->GetInstanceTransform(Index,Instance,true)){bBalloonsMatch=false;continue;}
                    Instance=Instance.GetRelativeTransform(PartyRoot);
                    const int32 Match=OriginalBalloons.IndexOfByPredicate([&](const UStaticMeshComponent* Original)
                    {
                        auto ExpectedResponses=Original->GetCollisionResponseToChannels();
                        // ConfigureChapter lets spirits pass through decorations after instancing.
                        if(Original->IsQueryCollisionEnabled())ExpectedResponses.SetResponse(MemorySpiritMovement::Channel,ECR_Ignore);
                        if(Original->GetStaticMesh()!=Batch->GetStaticMesh() || Original->GetNumMaterials()!=Materials.Num() ||
                            Original->GetCollisionEnabled()!=Batch->GetCollisionEnabled() || Original->GetCollisionObjectType()!=Batch->GetCollisionObjectType() ||
                            Original->GetGenerateOverlapEvents()!=Batch->GetGenerateOverlapEvents() || ExpectedResponses!=Batch->GetCollisionResponseToChannels() ||
                            Original->CanEverAffectNavigation()!=Batch->CanEverAffectNavigation() ||
                            !Original->GetComponentTransform().GetRelativeTransform(ReferenceRoot).Equals(Instance,.01))
                            return false;
                        for(int32 Slot=0;Slot<Materials.Num();++Slot)
                        {
                            const auto* OriginalMaterial=Original->GetMaterial(Slot);
                            if(!OriginalMaterial || !Materials[Slot] || OriginalMaterial->GetFName()!=Materials[Slot]->GetFName())
                                return false;
                        }
                        return true;
                    });
                    if(Match==INDEX_NONE)bBalloonsMatch=false;
                    else OriginalBalloons.RemoveAtSwap(Match);
                    ++Instances;
                }
            }
            Reference->Destroy();
            if(!bBalloonsMatch || !OriginalBalloons.IsEmpty() || Instances!=36 || Batches!=ExpectedBatches)
            {Fail(TEXT("instanced balloons did not preserve original groups, meshes, materials, transforms, or collision"));return;}
            UE_LOG(LogTemp,Display,TEXT("FJH1_BALLOON_INSTANCING_PASS instances=%d batches=%d original_transforms_and_colors=matched collision=matched instance_shaders=ready strings=two_sided"),Instances,Batches);

            if(!Tree || !Trunk || !Floor || Tree->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)
            {Fail(TEXT("playground tree still has its old collision hull"));return;}
            const auto* Capsule=CastChecked<ACharacter>(Player->GetPawn())->GetCapsuleComponent();
            const FCollisionShape Shape=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight());
            FCollisionQueryParams Query(SCENE_QUERY_STAT(PlaygroundTrunk),false,Player->GetPawn());
            for(auto Fragment:Spawner->SpawnedFragments)if(IsValid(Fragment))Query.AddIgnoredActor(Fragment.Get());
            const FVector Forward=Room->GetActorForwardVector(),Side=Room->GetActorRightVector();
            const double PawnHeight=Floor->Bounds.GetBox().Max.Z+Capsule->GetScaledCapsuleHalfHeight()+3;
            for(double Offset:{240.,360.})
            {
                FVector Center=Tree->GetComponentLocation()+Side*Offset;Center.Z=PawnHeight;
                FHitResult Hit;
                if(World.SweepSingleByProfile(Hit,Center-Forward*420,Center+Forward*420,FQuat::Identity,Capsule->GetCollisionProfileName(),Shape,Query))
                {Fail(TEXT("open ground beside the tree is blocked"));return;}
            }
            FVector TrunkCenter=Trunk->GetComponentLocation();TrunkCenter.Z=PawnHeight;
            FHitResult HitTrunk;
            if(!World.SweepSingleByProfile(HitTrunk,TrunkCenter+Side*210,TrunkCenter,FQuat::Identity,Capsule->GetCollisionProfileName(),Shape,Query)
                || HitTrunk.GetComponent()!=Trunk)
            {Fail(TEXT("player can walk through the trunk"));return;}
            UE_LOG(LogTemp,Display,TEXT("FJH_TREE_COLLISION_PASS clear_paths=2 trunk=blocked"));

            const AActor* ToyRoomActor=nullptr;
            for(AActor* Candidate:ChapterPCG->Rooms)
                if(IsValid(Candidate) && Candidate->GetClass()->GetFName()==FName(TEXT("roomFJH3_C"))){ToyRoomActor=Candidate;break;}
            if(!ToyRoomActor){Fail(TEXT("toy room missing"));return;}
            const FTransform ToyRoom=ToyRoomActor->GetActorTransform();
            const auto* Movement=CastChecked<ACharacter>(Player->GetPawn())->GetCharacterMovement();
            const float CrouchedHalf=Movement->GetCrouchedHalfHeight();
            const float Radius=Capsule->GetScaledCapsuleRadius();
            // The teddy stands immediately beyond the last cover. End in the clear space beside it.
            auto SweepTunnel=[&](float HalfHeight,FHitResult& Hit)
            {
                return World.SweepSingleByProfile(Hit,ToyRoom.TransformPosition(FVector(600,78,56+HalfHeight)),
                    ToyRoom.TransformPosition(FVector(887,406,56+HalfHeight)),FQuat::Identity,
                    Capsule->GetCollisionProfileName(),FCollisionShape::MakeCapsule(Radius,HalfHeight),Query);
            };
            FHitResult CrouchedHit,StandingHit;
            const bool bCrouchedBlocked=SweepTunnel(CrouchedHalf,CrouchedHit);
            const bool bStandingBlocked=SweepTunnel(Capsule->GetScaledCapsuleHalfHeight(),StandingHit);
            const auto* Lid=Cast<UStaticMeshComponent>(StandingHit.GetComponent());
            const bool bHitCover=bStandingBlocked && Lid && Lid->GetOwner()==ToyRoomActor && Lid->GetStaticMesh() &&
                Lid->GetStaticMesh()->GetFName()==FName(TEXT("back_cushion")) && FMath::Abs(Lid->GetUpVector().Z)>.8;
            if(bCrouchedBlocked || !bHitCover)
            {
                UE_LOG(LogTemp,Display,TEXT("FJH3_TUNNEL_PROBE crouched=%s standing=%s"),
                    *GetNameSafe(CrouchedHit.GetComponent()),*GetNameSafe(StandingHit.GetComponent()));
                Fail(TEXT("cushion tunnel must be clear when crouched and low when standing"));return;
            }
            UE_LOG(LogTemp,Display,TEXT("FJH3_TUNNEL_PASS crouched=clear standing=blocked"));
        }

#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("MemoryNarrativeCapture")))
            FAssetCompilingManager::Get().FinishAllCompilation();
#endif
        if(Child->IsVisible()){Fail(TEXT("child visible before swing"));return;}
        if(!SwingQuestion->IsVisible() || !SeesawQuestion->IsVisible())
        {Fail(TEXT("both question marks must be visible before the child appears"));return;}
        if(!Horse || !Beam || !Horse->GetRelativeScale3D().Equals(FVector(4.32),.01) ||
            Horse->Bounds.GetBox().Intersect(Beam->Bounds.GetBox()))
        {Fail(TEXT("horse scale or clearance from seesaw"));return;}
        if(!AimAtRide(Action::Seesaw)){Fail(TEXT("could not approach seesaw directly"));return;}
        TickPlay(.016f);
        if(!bShownSeesawHint || !View.KeyText.EqualTo(Copy(TEXT("要不要坐上跷跷板试试？"))))
        {Fail(TEXT("first approach did not show the seesaw hint"));return;}
        View.KeyText=FText::GetEmpty();
        TickPlay(.016f);
        if(View.KeyText.EqualTo(Copy(TEXT("要不要坐上跷跷板试试？"))))
        {Fail(TEXT("seesaw hint repeated"));return;}
        if(!AimAtRide(Action::Swing)){Fail(TEXT("could not reach and focus swing"));return;}
        PressE();
        if(!Playground.IsSeated() || !Player->IsMoveInputIgnored() || !Child->IsVisible() || ChildPresence()!=0.f)
        {Fail(TEXT("swing did not seat the player and child"));return;}
        Playground.Tick(.32f);
        if(!ChildIsFading()){Fail(TEXT("child did not gradually appear on the swing"));return;}
        Playground.Tick(.6f);
        if(ChildPresence()!=1.f){Fail(TEXT("child did not finish fading in"));return;}
        if(SwingQuestion->IsVisible() || !SeesawQuestion->IsVisible())
        {Fail(TEXT("only the swing question mark should be replaced"));return;}
        PlaygroundTestStep=1;
        return;
    }
    if(PlaygroundTestStep==1)
    {
        AimAtChild();
        if(FindReward()){Fail(TEXT("swing alone revealed the seesaw reward"));return;}
        if(Capture(TEXT("FJH_Playground_Swing")))return;
        const FVector ChildSwingPosition=Child->GetComponentLocation();
        PressE();
        if(Playground.IsSeated() || Player->IsMoveInputIgnored()){Fail(TEXT("standing from swing did not restore movement"));return;}
        if(!AimAtRide(Action::Seesaw)){Fail(TEXT("could not reach and focus unlocked seesaw"));return;}
        PressE();
        if(!Playground.IsSeated() || !Child->IsVisible() ||
            !ChildSwingPosition.Equals(Child->GetComponentLocation(),1.))
        {Fail(TEXT("child moved before fading out of the swing"));return;}
        Playground.Tick(.28f);
        if(!ChildIsFading() || !ChildSwingPosition.Equals(Child->GetComponentLocation(),1.))
        {Fail(TEXT("child did not fade out at the old seat"));return;}
        Playground.Tick(.45f);
        if(ChildPresence()!=0.f || FVector::DistSquared(ChildSwingPosition,Child->GetComponentLocation())<FMath::Square(200.f))
        {Fail(TEXT("child did not change seats while transparent"));return;}
        Playground.Tick(.35f);
        if(!ChildIsFading()){Fail(TEXT("child did not fade in on the seesaw"));return;}
        Playground.Tick(.6f);
        UE_LOG(LogTemp,Display,TEXT("FJH_CHILD_SEAT_FADE_PASS swing=in transfer=out_move_in"));
        if(SwingQuestion->IsVisible() || SeesawQuestion->IsVisible())
        {Fail(TEXT("question marks must stay hidden after the child visits both seats"));return;}
        PlaygroundTestStart=Player->GetPawn()->GetActorLocation();
        PlaygroundTestLiftStarted=FPlatformTime::Seconds();
        PlaygroundTestStep=2;
        UE_LOG(LogTemp,Display,TEXT("FJH_PLAYGROUND_SWING_AND_SEESAW_SEATED"));
        return;
    }

    AimAtChild();
    if(Capture(TEXT("FJH_Playground_Seesaw")))return;
    const double HeightGained=Player->GetPawn()->GetActorLocation().Z-PlaygroundTestStart.Z;
    if(HeightGained<50 || !Playground.IsRewardUnlocked())
    {
        if(FPlatformTime::Seconds()-PlaygroundTestLiftStarted>10)Fail(TEXT("seesaw did not lift the player"));
        return;
    }
    auto* Reward=FindReward();
    if(!IsValid(Reward) || bPlaygroundRewardPending || Reward->SourceRoom!=Room)
    {Fail(TEXT("completed seesaw did not reveal its room reward"));return;}
    const FVector Mouth=Playground.GetHorseMouthLocation();
    const FVector Grip=Reward->ItemMesh->GetComponentTransform().TransformPosition(FVector(0.,-1.54,3.));
    if(Reward->GetAttachParentActor()!=Room || !Grip.Equals(Mouth,.1) || Reward->IsActorTickEnabled())
    {Fail(TEXT("pinwheel grip is not fixed at the horse's lips"));return;}
    auto AimAtReward=[&]
    {
        FVector Eye;FRotator Rotation;Player->GetPlayerViewPoint(Eye,Rotation);
        Player->SetControlRotation((Reward->ItemMesh->Bounds.Origin-Eye).Rotation());
        Player->PlayerCameraManager->UpdateCamera(0);
        FindInteraction();
    };
    AimAtReward();
    if(FocusedItem.Get()!=Reward)
    {
        FVector Eye;FRotator Rotation;Player->GetPlayerViewPoint(Eye,Rotation);
        UE_LOG(LogTemp,Error,TEXT("FJH_PINWHEEL_TRACE eye=%s target=%s distance=%.1f"),
            *Eye.ToCompactString(),*Reward->ItemMesh->Bounds.Origin.ToCompactString(),
            FVector::Dist(Eye,Reward->ItemMesh->Bounds.Origin));
        Fail(TEXT("raised rider could not see and focus the mouth pinwheel"));return;
    }
    if(Capture(TEXT("FJH_Playground_MouthPinwheel")))return;

    const auto* Capsule=CastChecked<ACharacter>(Player->GetPawn())->GetCapsuleComponent();
    const FVector Raised=Player->GetPawn()->GetActorLocation();
    FCollisionQueryParams Clearance(SCENE_QUERY_STAT(PlaygroundLiftClearance),false,Player->GetPawn());
    TArray<FHitResult> Contacts;
    World.SweepMultiByProfile(Contacts,PlaygroundTestStart,Raised,FQuat::Identity,Capsule->GetCollisionProfileName(),
        FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight()),Clearance);
    if(Contacts.ContainsByPredicate([Horse](const FHitResult& Hit){return Hit.GetComponent()==Horse;}))
    {Fail(TEXT("horse obstructed the rider's lift"));return;}

    AimAtChild();
    FindInteraction();
    if(PlaygroundAction!=Action::Stand){Fail(TEXT("could not leave the raised seat"));return;}
    PressE();
    if(Playground.IsSeated() || !Held.IsEmpty() || Reward->CanBeCollectedBy(Player.Get()) ||
        SwingQuestion->IsVisible() || SeesawQuestion->IsVisible())
    {Fail(TEXT("leaving the seesaw did not lock the reward"));return;}
    Playground.Tick(.25f);
    if(!Child->IsVisible() || !ChildIsFading())
    {Fail(TEXT("child did not fade away after leaving the seesaw"));return;}
    Playground.Tick(.45f);
    if(Child->IsVisible() || ChildPresence()!=0.f)
    {Fail(TEXT("child should be hidden after fading away"));return;}

    if(!AimFromFloor(Reward->ItemMesh->Bounds.Origin,[&]
    {
        return PlaygroundAction==Action::None &&
            FVector::DistSquared(Player->GetPawn()->GetActorLocation(),Reward->ItemMesh->Bounds.Origin) <
                FMath::Square(Reward->NarrativePickupDistance);
    }))
    {Fail(TEXT("could not find a reachable floor position near the horse"));return;}
    AimAtReward();
    PressE();
    if(FocusedItem.Get()==Reward || RecallTarget.IsValid() || Reward->TryCollect(Player.Get()))
    {Fail(TEXT("standing player could collect the mounted pinwheel"));return;}

    auto* Movement=CastChecked<ACharacter>(Player->GetPawn())->GetCharacterMovement();
    MovePawn(Raised,FRotator::ZeroRotator);
    Movement->SetMovementMode(MOVE_Falling);
    AimAtReward();
    PressE();
    if(FocusedItem.Get()==Reward || RecallTarget.IsValid() || Reward->TryCollect(Player.Get()))
    {Fail(TEXT("airborne player could collect the mounted pinwheel"));return;}

    if(!AimAtRide(Action::Seesaw)){Fail(TEXT("could not get back to the seesaw"));return;}
    PressE();
    if(!Playground.IsOnSeesaw() || Reward->CanBeCollectedBy(Player.Get()))
    {Fail(TEXT("the pinwheel unlocked before the seesaw rose"));return;}
    for(int32 I=0;I<41;++I)Playground.Tick(.1f);
    Player->PlayerCameraManager->UpdateCamera(0);
    AimAtReward();
    HandleKey(EKeys::E,true);
    if(RecallTarget.Get()!=Reward || !Playground.IsOnSeesaw())
    {Fail(TEXT("pinwheel did not begin the normal hold interaction while seated"));return;}
    for(int32 I=0;I<32 && RecallTarget.IsValid();++I)TickPlay(.1f);
    HandleKey(EKeys::E,false);
    if(!IsHeld(PlaygroundRewardId) || Inventory()->GetTotalCount()!=1 || View.Mode!=EMemoryNarrativeViewMode::Inspect)
    {Fail(TEXT("E did not collect the playground reward through the normal pickup flow"));return;}
    CloseInspect();
    Playground.StandUp();
    for(auto Fragment:Spawner->SpawnedFragments)
    {
        if(!IsValid(Fragment) || Fragment->bCollected)continue;
        MovePawn(Fragment->GetActorLocation()+FVector(0,0,100),FRotator::ZeroRotator);
        FocusedItem=Fragment;
        CollectFocused();
        if(View.Mode==EMemoryNarrativeViewMode::Inspect)CloseInspect();
        if(Phase==EMemoryPhase::Completing)break;
    }
    if(Phase!=EMemoryPhase::Completing || Held.Num()!=MemoriesToCompleteChapter)
    {
        Fail(TEXT("chapter memories did not complete the day"));
        return;
    }
    FinishRun(true);
    if(View.ResultItems.Num()!=MemoriesToCompleteChapter || MainCollectionCount()!=MemoriesToCompleteChapter ||
        View.StageOwned[0]!=MemoriesToCompleteChapter || View.StageTotals[0]!=MemoriesPerStage ||
        View.TotalOwned!=MemoriesToCompleteChapter || View.TotalAvailable!=3*MemoriesPerStage)
    {
        Fail(TEXT("results did not count the chapter memories"));
        return;
    }
    TArray<uint8> Bytes;
    if(!UGameplayStatics::SaveGameToMemory(Progress.Get(),Bytes))
    {
        Fail(TEXT("collection save could not be serialized"));
        return;
    }
    auto* Reloaded=Cast<UMemoryProgress>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if(!Reloaded){Fail(TEXT("collection save could not be loaded"));return;}
    Progress.Reset(Reloaded);Held.Reset();RefreshJournal();
    if(View.StageOwned[0]!=MemoriesToCompleteChapter || View.TotalOwned!=MemoriesToCompleteChapter || !OwnsItem(PlaygroundRewardId))
    {Fail(TEXT("journal did not count the saved collection after reload"));return;}
    UE_LOG(LogTemp,Display,TEXT("FJH_PLAYGROUND_PASS reward=mouth_pinwheel frog=pcg grip=attached pickup=hold_E_seated standing=blocked airborne=blocked hint=once seat_lift_cm=%.1f results=%d childhood=%d/%d total=%d/%d save=roundtrip"),
        HeightGained,View.ResultItems.Num(),View.StageOwned[0],View.StageTotals[0],View.TotalOwned,View.TotalAvailable);
    if(View.Mode!=EMemoryNarrativeViewMode::EraAlbum)
    {Fail(TEXT("first clear did not open the childhood album"));return;}
    TickEraAlbum(1.f);
    if(Phase!=EMemoryPhase::StartingChapter || CurrentChapter!=2 || View.Mode!=EMemoryNarrativeViewMode::ChapterLoading)
    {Fail(TEXT("next memory button did not load youth after four pickups"));return;}
    UE_LOG(LogTemp,Display,TEXT("MEMORY_NEXT_CHAPTER_PASS from=1 to=2 threshold=%d"),MemoriesToCompleteChapter);
    FPlatformMisc::RequestExit(false);
}
