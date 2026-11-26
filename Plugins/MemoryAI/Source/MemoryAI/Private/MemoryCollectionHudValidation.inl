void FMemoryNarrativeSession::ValidateCollectionHud()
{
    auto Fail=[this](const TCHAR* Reason)
    {
        if(bPickupRotationValidate)
        {
            UE_LOG(LogTemp,Error,TEXT("PICKUP_ROTATION_TEST_FAIL %s"),Reason);
        }
        else
        {
            UE_LOG(LogTemp,Error,TEXT("COLLECTION_HUD_TEST_FAIL %s"),Reason);
        }
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    if(Phase==EMemoryPhase::Menu && ValidationStep==0)
    {
        if(ValidationTime<1.f)return;
        Progress->bTutorialComplete=true;
        ValidationStep=1;
        EnterHub();
        return;
    }
    if(Phase==EMemoryPhase::Hub && ValidationStep==1)
    {
        if(FadeDuration>0 || View.Mode!=EMemoryNarrativeViewMode::Play)return;
        if(View.Target>0 || View.Memories!=0){Fail(TEXT("collection target visible in hub"));return;}
        if(Capture(TEXT("CollectionHUD_Hub"),.75))return;
        ValidationStep=2;
        View.bStoryMode=true;
        if(bPickupRotationValidate)View.Highlight=1.f;
        SelectStage(1);
        Today=0;
        DoAction(EMemoryNarrativeAction::ContinueCalendar);
        return;
    }
    if(Phase!=EMemoryPhase::Exploring || FadeDuration>0)return;
    const bool bThumbnailReview = FParse::Param(FCommandLine::Get(), TEXT("MemoryThumbnailReview"));
    // Follow the same three real pickups through the HUD, the journal and the inspection view.
    if (bThumbnailReview && ValidationStep >= 10 && ValidationStep <= 12)
    {
        const int32 Index = ValidationStep - 10;
        const auto& Expected = Held[Index].Item;
        if (View.Mode == EMemoryNarrativeViewMode::Journal)
        {
            if (Index == 0 && Capture(TEXT("ThumbnailJournal"))) return;
            const auto* Entry = View.Items.FindByPredicate([&](const FMemoryNarrativeItemView& I){ return I.Id == Expected.ItemID; });
            if (!Entry || !Entry->bHeld || Entry->Image != View.HeldImages[Index]) { Fail(TEXT("journal and HUD thumbnail disagree")); return; }
            Inspect(Expected.ItemID);
            return;
        }
        if (View.Mode != EMemoryNarrativeViewMode::Inspect || View.SelectedItem != Expected.ItemID || !View.InspectionImage)
        { Fail(TEXT("detail model missing for HUD item")); return; }
        if (Capture(FName(*FString::Printf(TEXT("ThumbnailDetail_%d"), Index+1)), .8)) return;
        UE_LOG(LogTemp,Display,TEXT("THUMBNAIL_REVIEW_ITEM slot=%d id=%s mesh=%s"),Index+1,*Expected.ItemID.ToString(),*GetPathNameSafe(Expected.Mesh.Get()));
        CloseInspect();
        if (++ValidationStep == 13)
        {
            CloseJournal();
            if (!Inventory()->DropLatestCollectedModel(true)) { Fail(TEXT("could not remove the tested item")); }
        }
        return;
    }
    if (bThumbnailReview && ValidationStep == 13)
    {
        if (Held.Num()!=2 || Inventory()->GetTotalCount()!=2 || View.HeldImages.Num()!=2)
        { Fail(TEXT("removed item still in HUD")); return; }
        if (Capture(TEXT("ThumbnailAfterLoss"), .75)) return;
        UE_LOG(LogTemp,Display,TEXT("THUMBNAIL_REVIEW_PASS three_pickups=1 journal_matches=3 details=3 after_loss=2"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(View.Mode==EMemoryNarrativeViewMode::Inspect){CloseInspect();return;}
    if(View.Mode!=EMemoryNarrativeViewMode::Play)return;

    const int32 Count=Held.Num();
    if(View.Target!=MemoriesToCompleteChapter || View.Memories!=Count || Inventory()->GetTotalCount()!=Count)
    {Fail(TEXT("HUD count differs from the live inventory"));return;}
    if(!bPickupRotationValidate && Capture(FName(*FString::Printf(TEXT("CollectionHUD_%dof%d"),Count,View.Target)),.75))return;
    if (bThumbnailReview && Count==3)
    {
        if (View.HeldImages.Num()!=3) { Fail(TEXT("three picked up items missing from HUD")); return; }
        TSet<const FSlateBrush*> Brushes;
        for (int32 I=0; I<Held.Num(); ++I)
        {
            const FSlateBrush* Brush = View.HeldImages[I];
            if (!Brush || !Brush->GetResourceObject() || Brush!=ItemView(Held[I].Item).Image)
            { Fail(TEXT("HUD slot has the wrong pickup image")); return; }
            Brushes.Add(Brush);
        }
        if (Brushes.Num()!=3) { Fail(TEXT("different items share one thumbnail")); return; }
        OpenJournal(false,CurrentChapter);
        ValidationStep=10;
        return;
    }
    if(Count==2 && !bThumbnailReview)
    {
        UE_LOG(LogTemp,Display,TEXT("COLLECTION_HUD_TEST_PASS target=%d held=%d e_pickups=2 hub_hidden=1"),View.Target,Count);
        FPlatformMisc::RequestExit(false);
        return;
    }

    const double SpinElapsed=World.GetTimeSeconds()-PickupRotationSampleAt;
    if(bPickupRotationValidate && PickupRotationSampleAt>=0.)
    {
        if(!PickupRotationFragment.IsValid()){Fail(TEXT("rotation sample disappeared"));return;}
        if(SpinElapsed<.45)return;
        const auto* Fragment=PickupRotationFragment.Get();
        const double SpinRate=FMath::FindDeltaAngleDegrees(PickupRotationStartYaw,Fragment->GetActorRotation().Yaw)/SpinElapsed;
        const FVector Drift=Fragment->ItemMesh->Bounds.Origin-PickupRotationCenter;
        if(!FMath::IsNearlyEqual(SpinRate,45.,7.) || Drift.Size2D()>1. || FMath::Abs(Drift.Z)>6.5)
        {Fail(TEXT("pickup did not rotate steadily around its own center"));return;}
        if(!Fragment->ItemMesh->bRenderCustomDepth)
        {Fail(TEXT("spinning pickup lost its highlight"));return;}
    }

    auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
    if(!Nav || !Spawner.IsValid() || !Player->GetPawn()){Fail(TEXT("missing pickup test world"));return;}
    float Radius,HalfHeight;
    Player->GetPawn()->GetSimpleCollisionCylinder(Radius,HalfHeight);
    for(const auto& Fragment:Spawner->SpawnedFragments)
    {
        if(!IsValid(Fragment) || Fragment->bCollected || Fragment->NarrativeItem.bIsKeyMemory || Fragment->NarrativeItem.bHidden)continue;
        if(bPickupRotationValidate && ((ValidationStep==3 && Fragment->NarrativeItem.ItemID!=PickupRotationItemId) ||
            (PickupRotationFragment.IsValid() && PickupRotationFragment.Get()!=Fragment.Get())))continue;
        const FVector Point=Fragment->ItemMesh->Bounds.Origin;
        for(float Distance:{100.f,135.f,165.f})
            for(int32 Direction=0;Direction<12;++Direction)
            {
                const FVector Offset=FVector(Distance,0,0).RotateAngleAxis(Direction*30.f,FVector::UpVector);
                FNavLocation Floor;
                if(!Nav->ProjectPointToNavigation(Point+Offset,Floor,FVector(45,45,200)))continue;
                const FVector Position=Floor.Location+FVector(0,0,HalfHeight+2);
                const FVector Eye=Position+FVector(0,0,Player->GetPawn()->BaseEyeHeight);
                MovePawn(Position,(Point-Eye).Rotation());
                Player->PlayerCameraManager->UpdateCamera(0);
                FindInteraction();
                if(FocusedItem.Get()!=Fragment.Get())continue;
                if(bPickupRotationValidate && PickupRotationSampleAt<0.)
                {
                    // Exercise the appearance of a previously banked item encountered again.
                    PickupRotationItemId=Fragment->NarrativeItem.ItemID;
                    Progress->Collection.Add(PickupRotationItemId);
                    FindInteraction();
                    PickupRotationFragment=Fragment.Get();
                    PickupRotationCenter=Fragment->ItemMesh->Bounds.Origin;
                    PickupRotationStartYaw=Fragment->GetActorRotation().Yaw;
                    PickupRotationSampleAt=World.GetTimeSeconds();
                    return;
                }
                HandleKey(EKeys::E,true);
                HandleKey(EKeys::E,false);
                if(Held.Num()!=Count+1){Fail(TEXT("E did not collect the focused item"));return;}
                if(bPickupRotationValidate)
                {
                    if(ValidationStep==3)
                    {
                        UE_LOG(LogTemp,Display,TEXT("PICKUP_ROTATION_TEST_PASS known=1 restored=1 centered=1 highlighted=1 e_pickups=2"));
                        FPlatformMisc::RequestExit(false);
                        return;
                    }
                    if(!Inventory()->DropLatestCollectedModel(true) || !Held.IsEmpty() || Inventory()->GetTotalCount()!=0)
                    {Fail(TEXT("inventory could not restore its last pickup to the room"));return;}
                    ValidationStep=3;
                    PickupRotationFragment.Reset();
                    PickupRotationSampleAt=-1.;
                }
                return;
            }
    }
    Fail(TEXT("no reachable ordinary item for pickup"));
}
