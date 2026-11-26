void FMemoryNarrativeSession::ValidateChapterAccess()
{
#if !UE_BUILD_SHIPPING
    auto Fail=[](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("MEMORY_ACCESS_FAIL %s"),Why);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    int32 Stage=1;
    FParse::Value(FCommandLine::Get(),TEXT("MemoryAccessStage="),Stage);
    if(Stage<1 || Stage>3){Fail(TEXT("stage outside 1..3"));return;}
    const bool CutNav=FParse::Param(FCommandLine::Get(),TEXT("MemoryAccessCutNav"));
    if(Phase==EMemoryPhase::Menu && ValidationStep==0)
    {
        if(ValidationTime<1.f)return;
        FParse::Value(FCommandLine::Get(),TEXT("MemoryAccessDifficulty="),View.Difficulty);
        View.Difficulty=FMath::Clamp(View.Difficulty,0,2);
        if(Stage==2 && FParse::Param(FCommandLine::Get(),TEXT("MemoryAccessSearchReminder")))Progress->StageRuns[0]=1;
        Progress->UnlockedStage=3;
        Progress->Day=3;
        Progress->Collection.Add(TEXT("M_1_03"));
        EnterHub();
        ValidationStep=1;
        return;
    }
    if(Phase==EMemoryPhase::Hub && ValidationStep==1)
    {
        if(CutNav)
        {
            UNavigationSystemV1* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
            if(!Nav){Fail(TEXT("test could not find navigation system"));return;}
            Nav->AddNavigationBuildLock(ENavigationBuildLock::Custom);
            TArray<ARecastNavMesh*> Meshes;
            for(TActorIterator<ARecastNavMesh> It(&World);It;++It)Meshes.Add(*It);
            for(ARecastNavMesh* Mesh:Meshes){Nav->UnregisterNavData(Mesh);Mesh->Destroy();}
            UE_LOG(LogTemp,Display,TEXT("MEMORY_ACCESS_NAV_DISABLED recastActors=%d"),Meshes.Num());
        }
        ValidationStep=2;
        SelectStage(Stage);
        Today=0;
        DoAction(EMemoryNarrativeAction::ContinueCalendar);
        return;
    }
    if(ValidationStep==8)
    {
        AActor* Room=TuanziTestRoom.Get();
        if(!IsValid(Room)){Fail(TEXT("Christmas capture room missing"));return;}
        const FRotator ViewAngle(6.,Room->GetActorRotation().Yaw+45.+ValidationAIPhase*90.,0.);
        MovePawn(ValidationContactPosition,ViewAngle);
        Player->PlayerCameraManager->UpdateCamera(0.f);
        const FName Name(*FString::Printf(TEXT("ChristmasInterior%d"),ValidationAIPhase+1));
        if(Capture(Name,1.15))return;
        if(++ValidationAIPhase>=4){FPlatformMisc::RequestExit(false);ValidationStep=5;}
        return;
    }
    if(ValidationStep==7)
    {
        const auto* Cat=Spawner->SpawnedCompanion.Get();
        if(bIssuedItemSearch && IsValid(Cat) && IsValid(Cat->GuidedFragment) &&
            !Cat->GuidedFragment->bCollected && (!Cat->LeadGoal.IsNearlyZero() || Cat->GetWaitingMemoryItem()))
        {
            HandleKey(EKeys::O,false);
            UE_LOG(LogTemp,Display,TEXT("MEMORY_CAT_FIND_ITEM_PASS held=1 target=%s"),
                *Cat->GuidedFragment->NarrativeItem.ItemID.ToString());
            FPlatformMisc::RequestExit(false);ValidationStep=5;
        }
        else if(World.GetTimeSeconds()-ValidationAIStarted>10.)Fail(TEXT("held O did not start a reachable item route"));
        return;
    }
    if(ValidationStep==6)
    {
        if(Phase!=EMemoryPhase::Exploring || !IsValid(Spawner->SpawnedCompanion))
        {Fail(TEXT("chapter arrival lost the active scene or cat"));return;}
        if(Stage==2)
        {
            FVector Eye;FRotator ViewRotation;
            Player->GetPlayerViewPoint(Eye,ViewRotation);
            Player->SetControlRotation((Spawner->SpawnedCompanion->GetActorLocation()-Eye).Rotation());
            Player->PlayerCameraManager->UpdateCamera(0);
        }
        if(Stage==1 && View.CatArrivalOpacity>.5f && View.CatArrivalText.EqualTo(Copy(ChildhoodCallHint)))
        {
            if(FMath::Abs(FRotator::NormalizeAxis(Player->GetControlRotation().Pitch))>.75f)
            {Fail(TEXT("childhood camera was not level by the recall hint"));return;}
            bValidationDrop=true;
        }
        if(View.CatArrivalOpacity>.5f)
        {
            if(View.CatArrivalText.EqualTo(Copy(ChapterArrivalLines[Stage-1][0])))bValidationHold=true;
            if(View.CatArrivalText.EqualTo(Copy(ChapterArrivalLines[Stage-1][1])))bValidationInspect=true;
        }
        if(bValidationHold && bValidationInspect && (Stage!=1 || bValidationDrop) && View.CatArrivalText.IsEmpty() &&
            Progress->SeenHints.Contains(ChapterArrivalHints[Stage-1]))
        {
            UE_LOG(LogTemp,Display,TEXT("MEMORY_CHAPTER_ARRIVAL_PASS stage=%d lines=2 persisted=1"),Stage);
            if(Stage==1 && FParse::Param(FCommandLine::Get(),TEXT("MemoryAccessFindItem")))
            {
                HandleKey(EKeys::O,true);
                if(ItemSearchPressedAt>=0.){Fail(TEXT("item search was available before the first pickup"));return;}
                HandleKey(EKeys::O,false);
                auto* Found=Spawner->SpawnedCompanion->GetWaitingMemoryItem();
                if(!IsValid(Found))
                    for(AMemoryFragment* Fragment:Spawner->SpawnedFragments)
                        if(IsValid(Fragment) && !Fragment->bCollected){Found=Fragment;break;}
                APawn* Pawn=Player->GetPawn();
                if(!IsValid(Found) || !IsValid(Pawn)){Fail(TEXT("could not arrange first pickup"));return;}
                Pawn->SetActorLocation(Found->GetActorLocation()+FVector(0,0,95),false,nullptr,ETeleportType::TeleportPhysics);
                FocusedItem=Found;
                CollectFocused();
                if(View.Mode==EMemoryNarrativeViewMode::Inspect)CloseInspect();
                if(!bPickedUpChapterItem){Fail(TEXT("first pickup did not enable the item search"));return;}
                HandleKey(EKeys::O,true);
                ValidationAIStarted=World.GetTimeSeconds();
                ValidationStep=7;
                return;
            }
            FPlatformMisc::RequestExit(false);ValidationStep=5;return;
        }
        if(World.GetTimeSeconds()-ValidationAIStarted>24.)Fail(TEXT("chapter arrival subtitles did not finish"));
        return;
    }
    if(ValidationStep==4)
    {
        const auto* Shadow=ValidationContactShadow.Get();
        if(!Shadow){Fail(TEXT("contact shadow lost instead of resuming its patrol"));return;}
        const double Elapsed=World.GetTimeSeconds()-ValidationAIStarted;
        const double Delay=MemoryNarrativeText::ShadowRespawnSeconds(ChapterDifficulty);
        if(Elapsed<1.98 && (!IsShadowStunned() || !bInputLocked))
        {Fail(TEXT("player stun ended before two seconds"));return;}
        if(Elapsed>2.1 && (IsShadowStunned() || bInputLocked))
        {Fail(TEXT("player controls did not recover at two seconds"));return;}
        if(Elapsed>.9 && Elapsed<Delay-.05 && !Shadow->IsHidden())
        {Fail(TEXT("shadow returned before its difficulty deadline"));return;}
        if(Shadow->ContactPhase==EMemoryShadowContactPhase::Active && Elapsed>1.0)
        {
            if(Elapsed<Delay-.05 || Elapsed>Delay+1.5 || Shadow->IsHidden() ||
                Shadow->State!=EMemoryShadowState::Patrol || !IsValid(Shadow->AssignedRoom))
            {Fail(TEXT("shadow respawn timing or original patrol state"));return;}
            UE_LOG(LogTemp,Display,TEXT("MEMORY_CONTACT_ACCESS_PASS difficulty=%d stun=2 elapsed=%.2f held_dropped=1 pocket_retained=1 recall_ground_retained=1 original_patrol=1"),ChapterDifficulty,Elapsed);
            FPlatformMisc::RequestExit(false);ValidationStep=5;
        }
        else if(Elapsed>Delay+1.5){Fail(TEXT("shadow never resumed original patrol"));return;}
        return;
    }
    if(Phase!=EMemoryPhase::Exploring || ValidationStep!=2)return;
    if(!ChapterPCG.IsValid() || !Spawner.IsValid()){Fail(TEXT("chapter missing"));return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("MemorySpiritWallsValidate")))
    {
        if(!IsValid(Spawner->SpawnedCompanion) || Spawner->SpawnedRoomShadows.IsEmpty())return;
        auto* Shadow=Spawner->SpawnedRoomShadows[0].Get();
        FString Error;
        if(!IsValid(Shadow) || !MemorySpiritMovement::Validate(*ChapterPCG.Get(),*Spawner->SpawnedCompanion,*Shadow,Error))
        {Fail(*Error);return;}
    }
    const int32 ExpectedRooms=Stage==1?11:9;
    const bool ExpectFallback=FParse::Param(FCommandLine::Get(),TEXT("MemoryAccessUseFallback"))
        || FParse::Param(FCommandLine::Get(),TEXT("MemoryBlockChapterDoor"));
    if(ExpectFallback && !ChapterPCG->bUsingFallbackLayout){Fail(TEXT("fixed layout was not used"));return;}
    if((CutNav || FParse::Param(FCommandLine::Get(),TEXT("MemoryBakeFallback"))) &&
        ChapterPCG->bUsingFallbackLayout && !ExpectFallback){Fail(TEXT("walkable random chapter unexpectedly used backup"));return;}
    if(ChapterPCG->Rooms.Num()!=ExpectedRooms || Progress->Day!=3 || Progress->UnlockedStage!=3 ||
        Progress->Collection.Num()!=1 || !Progress->Collection.Contains(TEXT("M_1_03")))
    {Fail(TEXT("room count or existing progress changed"));return;}
    int32 RoomCount=0, NavProjections=0,ReachableItems=0;
    TSet<FName> Types;
    UNavigationSystemV1* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
    for(AActor* Room:ChapterPCG->Rooms)
    {
        if(!IsValid(Room)){Fail(TEXT("room missing"));return;}
        Types.Add(Room->GetClass()->GetFName());
        const auto& Floors=ChapterPCG->GetPlayerWalkFloors(Room);
        if(Floors.IsEmpty()){Fail(TEXT("no physically reachable floor in room"));return;}
        ++RoomCount;
        if(CutNav && Nav)
        {
            FNavLocation Projection;
            if(Nav->ProjectPointToNavigation(Floors[0],Projection,FVector(75,75,130)))++NavProjections;
        }
    }
    if(CutNav && NavProjections){Fail(TEXT("navigation was still available in test dungeon"));return;}
    for(AMemoryFragment* Item:Spawner->SpawnedFragments)
    {
        if(!IsValid(Item) || !IsValid(Item->SourceRoom) ||
            !ChapterPCG->IsPlayerFloorReachable(Item->SourceRoom,Item->GetActorLocation()-FVector(0,0,2)))
        {Fail(TEXT("registered pickup has no physical access witness"));return;}
        ++ReachableItems;
    }
    if(ReachableItems+int32(bPlaygroundRewardPending)!=MemoriesPerStage)
    {Fail(TEXT("wrong number of memory items"));return;}
    if(Stage==1)
    {
        AActor* Entry=ChapterPCG->PlayerEntryRoom.Get();
        if(!IsValid(Entry) || Spawner->NarrativeShadowTargets.FindRef(Entry)!=0 || Spawner->CountChapterRoomShadows(Entry)!=0)
        {Fail(TEXT("childhood entry room had a shadow"));return;}
        UE_LOG(LogTemp,Display,TEXT("MEMORY_CHILDHOOD_ENTRY_CLEAR room=%s"),*Entry->GetName());
    }
    const int32 ExpectedShadows=MemoryNarrativeText::ChapterShadowCount(Stage,ChapterDifficulty);
    if(Spawner->SpawnedRoomShadows.Num()!=ExpectedShadows || !Spawner->HasAllChapterShadows())
    {Fail(TEXT("wrong chapter shadow count"));return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("MemoryBakeFallback")))
    {
        FString Dir=FPaths::ProjectSavedDir()/TEXT("MemoryFallbackCandidates");
        FParse::Value(FCommandLine::Get(),TEXT("MemoryFallbackCandidateDir="),Dir);
        FString Error;
        if(!FMemoryChapterFallback::SaveCandidate(*ChapterPCG.Get(),Dir/FString::Printf(TEXT("Stage_%d.json"),Stage),Error))
        {Fail(*Error);return;}
    }
    int32 RunningTrees=0;
    for(const auto& Shadow:Spawner->SpawnedRoomShadows)
        if(const auto* AI=Cast<AAIController>(Shadow->GetController()))
            if(const auto* Tree=Cast<UBehaviorTreeComponent>(AI->GetBrainComponent());Tree && Tree->IsRunning())++RunningTrees;
    const auto* CatAI=IsValid(Spawner->SpawnedCompanion)?Cast<AAIController>(Spawner->SpawnedCompanion->GetController()):nullptr;
    UE_LOG(LogTemp,Display,TEXT("MEMORY_NPC_AUDIT shadow_trees=%d cat_controller=%s cat_behavior_tree=%d graph=%s"),
        RunningTrees,*GetNameSafe(CatAI?CatAI->GetClass():nullptr),CatAI && CatAI->GetBrainComponent() &&
        CatAI->GetBrainComponent()->IsA<UBehaviorTreeComponent>(),*GetPathNameSafe(Spawner->RoomPopulationGraph));
    ValidationStep=3;
    UE_LOG(LogTemp,Display,TEXT("MEMORY_ACCESS_PASS difficulty=%d stage=%d rooms=%d types=%d reachableItems=%d shadows=%d optionalReward=%d fixed=%d cutNav=%d navProjected=%d preservedProgress=1"),
        ChapterDifficulty,Stage,RoomCount,Types.Num(),ReachableItems,ExpectedShadows,bPlaygroundRewardPending,ChapterPCG->bUsingFallbackLayout,CutNav,NavProjections);
    if(FParse::Param(FCommandLine::Get(),TEXT("MemoryAccessSearchReminder")))
    {
        View.CatArrivalText=View.ShadowSightText=View.KeyText=FText::GetEmpty();
        KeyRemaining=0;
        TickItemSearchReminder(119.5f,false);
        if(bShownItemSearchReminder || HasItemSearchReminderUnlocked()!=(Stage==2))
        {Fail(TEXT("wrong item search reminder unlock or early hint"));return;}
        TickItemSearchReminder(.5f,false);
        if(bShownItemSearchReminder!=(Stage==2) ||
            (Stage==2 && !View.KeyText.EqualTo(Copy(ItemSearchReminder))))
        {Fail(TEXT("wrong item search reminder at two minutes"));return;}
        HandleKey(EKeys::O,true);
        if((ItemSearchPressedAt>=0.)!=(Stage==2))
        {Fail(TEXT("item search reminder points to an unavailable command"));return;}
        HandleKey(EKeys::O,false);
        if(Stage==2)
        {
            for(AMemoryFragment* Fragment:Spawner->SpawnedFragments)
                if(IsValid(Fragment) && !Fragment->bCollected)
                {
                    APawn* Pawn=Player->GetPawn();
                    Pawn->SetActorLocation(Fragment->GetActorLocation()+FVector(0,0,95),false,nullptr,ETeleportType::TeleportPhysics);
                    FocusedItem=Fragment;CollectFocused();
                    break;
                }
            if(!bPickedUpChapterItem || bShownItemSearchReminder || SecondsWithoutPickup!=0.f)
            {Fail(TEXT("pickup did not reset the reminder"));return;}
        }
        UE_LOG(LogTemp,Display,TEXT("MEMORY_ITEM_SEARCH_REMINDER_PASS stage=%d unlocked=%d"),Stage,HasItemSearchReminderUnlocked());
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("MemoryAccessCaptureChristmas")))
    {
        AActor* Room=nullptr;
        for(AActor* Candidate:ChapterPCG->Rooms)
            if(IsValid(Candidate) && Candidate->GetClass()->GetFName()==TEXT("roomChristmas_C")){Room=Candidate;break;}
        if(!Room){Fail(TEXT("Christmas room not generated"));return;}
        for(const auto& Shadow:Spawner->SpawnedRoomShadows)if(IsValid(Shadow))Shadow->bStoryMode=true;
        if(auto* Cat=Spawner->SpawnedCompanion.Get())Cat->SetActorTickEnabled(true);
        bPendingChapterArrival=false;ChapterArrivalElapsed=-1.f;
        View.CatArrivalText=FText::GetEmpty();
        const auto& Floors=ChapterPCG->GetPlayerWalkFloors(Room);
        const FVector Centre=Room->GetComponentsBoundingBox().GetCenter();
        const FVector* Best=nullptr;
        for(const FVector& Floor:Floors)
            if(!Best || FVector::DistSquared2D(Floor,Centre)<FVector::DistSquared2D(*Best,Centre))Best=&Floor;
        if(!Best){Fail(TEXT("Christmas capture has no floor"));return;}
        ValidationContactPosition=*Best+FVector::UpVector*(Player->GetPawn()->GetSimpleCollisionHalfHeight()+3.);
        TuanziTestRoom=Room;
        ValidationAIPhase=0;ValidationStep=8;
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("MemoryAccessArrival")))
    {
        for(const auto& Shadow:Spawner->SpawnedRoomShadows)if(IsValid(Shadow))Shadow->bStoryMode=true;
        if(Stage==1)
        {
            FVector Eye;FRotator Eyes;
            Player->GetPawn()->GetActorEyesViewPoint(Eye,Eyes);
            const auto* Cat=Spawner->SpawnedCompanion.Get();
            if(!IsValid(Cat) || FVector::DotProduct(Player->GetControlRotation().Vector(),
                    (Cat->GetActorLocation()-Eye).GetSafeNormal())<.98 ||
                !Visible(Cat->GetActorLocation(),.90f,1250.f,true))
            {Fail(TEXT("childhood spawn camera did not face an unobstructed cat"));return;}
            UE_LOG(LogTemp,Display,TEXT("MEMORY_CHILDHOOD_INITIAL_CAMERA_PASS"));
        }
        ValidationStep=6;
        ValidationAIStarted=World.GetTimeSeconds();
        return;
    }
    if(!FParse::Param(FCommandLine::Get(),TEXT("MemoryAccessContact")))
    {FPlatformMisc::RequestExit(false);return;}

    APawn* Pawn=Player->GetPawn();
    if(!IsValid(Pawn) || !Inventory()){Fail(TEXT("contact test player missing"));return;}
    for(const auto& Shadow:Spawner->SpawnedRoomShadows)if(IsValid(Shadow))Shadow->bStoryMode=true;
    AMemoryFragment* HeldRecall=nullptr;
    for(AMemoryFragment* Fragment:Spawner->SpawnedFragments)
    {
        if(!IsValid(Fragment) || Fragment->bCollected)continue;
        if(!HeldRecall && (Fragment->NarrativeItem.bIsKeyMemory || Fragment->NarrativeItem.bHidden))
        {HeldRecall=Fragment;continue;}
        if(Held.Num()>=2)continue;
        Pawn->SetActorLocation(Fragment->GetActorLocation()+FVector::UpVector*Pawn->GetSimpleCollisionHalfHeight(),false,nullptr,ETeleportType::TeleportPhysics);
        FocusedItem=Fragment;CollectFocused();
        if(View.Mode==EMemoryNarrativeViewMode::Inspect)CloseInspect();
    }
    if(!IsValid(HeldRecall) || Held.Num()!=2 || Inventory()->GetTotalCount()!=2)
    {Fail(TEXT("contact test could not prepare two pocket items and a recall"));return;}
    RecallTarget=HeldRecall;HeldRecall->RecallProgress=1.25f;bEPressed=true;RefreshInputLock();
    for(const auto& Shadow:Spawner->SpawnedRoomShadows)
    {
        if(!IsValid(Shadow) || !Shadow->bPatrolReady)continue;
        Shadow->bStoryMode=false;
        Shadow->State=EMemoryShadowState::Chase;
        for(AActor* Room:ChapterPCG->Rooms)
        {
            if(!IsValid(Room))continue;
            for(const FVector& Floor:ChapterPCG->GetPlayerWalkFloors(Room))
            {
                if(FVector::DistSquared2D(Floor,Shadow->BirthLocation)<FMath::Square(Shadow->BirthSafeRadius+90.f))continue;
                Shadow->SetActorLocation(Floor+FVector::UpVector*(Shadow->GetSimpleCollisionHalfHeight()+3.),false,nullptr,ETeleportType::TeleportPhysics);
                Pawn->SetActorLocation(Floor+FVector(35,0,Pawn->GetSimpleCollisionHalfHeight()+3.),false,nullptr,ETeleportType::TeleportPhysics);
                if(!Shadow->TryTouchPlayer(Pawn))continue;
                Shadow->bStoryMode=true;
                if(RecallTarget.IsValid() || HeldRecall->bCollected || HeldRecall->RecallProgress!=0.f ||
                    !IsShadowStunned() || !bInputLocked || !Shadow->bDissipating || Held.Num()!=1 || Inventory()->GetTotalCount()!=1)
                {Fail(TEXT("contact did not interrupt recall and drop exactly one pocket item"));return;}
                int32 GroundCount=0;
                for(const auto& Fragment:Spawner->SpawnedFragments)
                    if(IsValid(Fragment) && !Fragment->bCollected && !Fragment->IsActorBeingDestroyed())++GroundCount;
                if(GroundCount!=ReachableItems-1){Fail(TEXT("contact removed a ground item or changed total item count"));return;}
                ValidationContactShadow=Shadow;
                ValidationAIStarted=World.GetTimeSeconds();
                ValidationStep=4;
                return;
            }
        }
        Shadow->bStoryMode=true;
    }
    Fail(TEXT("could not touch the player at a reachable floor"));
#endif
}
