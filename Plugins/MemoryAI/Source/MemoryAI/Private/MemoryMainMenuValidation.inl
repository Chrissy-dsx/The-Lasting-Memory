#if !UE_BUILD_SHIPPING
static TSharedPtr<SButton> FindMainMenuButton(const TSharedRef<SWidget>& Widget,FName Tag)
{
    if (Widget->GetTag()==Tag && (Widget->GetType()==TEXT("STitleEntry") || Widget->GetType()==TEXT("SButton")))
        return StaticCastSharedRef<SButton>(Widget);
    FChildren* Children=Widget->GetChildren();
    for (int32 I=0; I<Children->Num(); ++I)
        if (auto Found=FindMainMenuButton(Children->GetChildAt(I),Tag))return Found;
    return nullptr;
}

static void ValidateMainMenuScreen(FMemoryNarrativeSession& Session)
{
    using Mode = EMemoryNarrativeViewMode;
    using Action = EMemoryNarrativeAction;
    auto& Step = Session.LocalizationStep;
    auto& Slate = FSlateApplication::Get();
    auto Fail = [](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("MEMORY_MAIN_MENU_FAIL %s"),Why);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    auto Button = [&](FName Tag)
    {
        return FindMainMenuButton(Session.Widget.ToSharedRef(),Tag);
    };
    auto Press = [&](FKey Key)
    {
        FKeyEvent Event(Key,FModifierKeysState(),0,false,0,0);
        Slate.ProcessKeyDownEvent(Event);
        Slate.ProcessKeyUpEvent(Event);
    };
    auto CheckMenu = [&](bool HasSave)
    {
        static const FName Names[] = {TEXT("TitleContinue"),TEXT("TitleNewGame"),TEXT("TitleGuide"),TEXT("TitleSettings"),TEXT("TitleCredits"),TEXT("TitleQuit")};
        double LastY = -1e9;
        for (int32 I = 0; I < UE_ARRAY_COUNT(Names); ++I)
        {
            const auto Row = Button(Names[I]);
            const bool Expected=I!=0 || HasSave;
            if (!Expected)
            {
                if(Row)return false;
                continue;
            }
            if(!Row || !Row->IsEnabled())return false;
            const auto Window = Slate.FindWidgetWindow(Row.ToSharedRef());
            if (!Window)
                return false;
            const FGeometry& G = Row->GetCachedGeometry();
            const auto Center = G.LocalToAbsolute(G.GetLocalSize()*.5f);
            if (G.GetLocalSize().X<=0 || G.GetLocalSize().Y<=0 || Center.Y<=LastY)
                return false;
            LastY = Center.Y;
            const FWidgetPath Hit(Window->GetHittestGrid().GetBubblePath(Center,0.f,true));
            if (!Hit.ContainsWidget(Row.Get()))
                return false;
        }
        return Slate.GetUserFocusedWidget(0)==Button(HasSave?Names[0]:Names[1]);
    };
    if (!Session.Widget)
        return;
    switch(Step)
    {
    case 0:
        if (Session.View.Mode!=Mode::LanguageSelection){Fail(TEXT("startup language picker"));return;}
        Session.DoAction(Action::SelectSimplifiedChinese);
        ++Step;
        return;
    case 1:
        if (Session.Capture(TEXT("MainMenu01ChineseFresh"),1.25))return;
        if (Session.View.Mode!=Mode::Menu || Session.View.bCanContinue || !CheckMenu(false)){Fail(TEXT("fresh menu: buttons, hit targets or focus"));return;}
        Press(EKeys::Down);
        Press(EKeys::Down);
        if (Slate.GetUserFocusedWidget(0)!=Button(TEXT("TitleSettings"))){Fail(TEXT("keyboard navigation"));return;}
        Press(EKeys::Enter);
        if (Session.View.Mode!=Mode::Settings){Fail(TEXT("keyboard settings action"));return;}
        ++Step;
        return;
    case 2:
        if (Session.Capture(TEXT("MainMenu02Settings"),.55))return;
        Press(EKeys::Escape);
        if (Session.View.Mode!=Mode::Menu){Fail(TEXT("settings back"));return;}
        ++Step;
        return;
    case 3:
        if (!Button(TEXT("TitleCredits"))){Fail(TEXT("credits action missing"));return;}
        Button(TEXT("TitleCredits"))->SimulateClick();
        if (Session.View.Mode!=Mode::MainCredits){Fail(TEXT("credits activation"));return;}
        ++Step;
        return;
    case 4:
        if (Session.Capture(TEXT("MainMenu03ChineseCredits"),.55))return;
        Press(EKeys::Escape);
        if (Session.View.Mode!=Mode::MainCredits){Fail(TEXT("ESC opened settings from credits"));return;}
        Session.DoAction(Action::Back);
        if (Session.View.Mode!=Mode::Menu){Fail(TEXT("credits back"));return;}
        ++Step;
        return;
    case 5:
        if (!Button(TEXT("TitleGuide"))){Fail(TEXT("fresh menu guide missing"));return;}
        Button(TEXT("TitleGuide"))->SimulateClick();
        if (Session.View.Mode!=Mode::GameplayGuide){Fail(TEXT("manual guide did not open"));return;}
        if(!Button(TEXT("GuideTopic0")) || !Button(TEXT("GuideTopic1")) || !Button(TEXT("GuideTopic2")) || Button(TEXT("GuideTopic3")))
        {Fail(TEXT("manual guide did not expose its three gameplay topics"));return;}
        Step=21;
        return;
    case 21: case 22: case 23:
    {
        if (Session.Capture(FName(*FString::Printf(TEXT("GuideTopic%d"),Step-20)),.75)) return;
        if (Session.Capture(FName(*FString::Printf(TEXT("GuideMotion%d"),Step-20)),.65)) return;
        if (Step<23)
        {
            const auto Next=Button(FName(*FString::Printf(TEXT("GuideTopic%d"),Step-20)));
            if (!Next){Fail(TEXT("guide topics unavailable"));return;}
            Next->SimulateClick();++Step;
        }
        else
        {
            const auto Back=Button(TEXT("GuideClose"));
            if (!Back){Fail(TEXT("guide back unavailable"));return;}
            Back->SimulateClick();
            if (Session.View.Mode!=Mode::Menu || !Button(TEXT("TitleNewGame"))){Fail(TEXT("guide did not return to title"));return;}
            Button(TEXT("TitleNewGame"))->SimulateClick();
            if (Session.View.Mode!=Mode::Story){Fail(TEXT("new game did not start directly"));return;}
            Step=6;
        }
        return;
    }
    case 6:
        if (Session.View.Mode==Mode::Story)return;
        if (Session.Phase!=EMemoryPhase::Hub || !Session.View.bExploringAttic){Fail(TEXT("new game start"));return;}
        if (Session.FadeDuration>0) return;
        if (Session.HandleKey(EKeys::H,true) || Session.View.Mode!=Mode::Play)
        {Fail(TEXT("attic should have no guide shortcut"));return;}
        Session.Progress->Day=3;
        Session.Progress->Collection.Add(TEXT("M_1_PlushBear"));
        Session.DoAction(Action::ReturnMain);
        ++Step;
        return;
    case 7:
        if (Session.Capture(TEXT("MainMenu04ChineseContinue"),1.0))return;
        if (!CheckMenu(true)){Fail(TEXT("saved menu: buttons, hit targets or focus"));return;}
        Button(TEXT("TitleNewGame"))->SimulateClick();
        if (Session.View.Mode!=Mode::ReturnConfirm){Fail(TEXT("restart confirmation"));return;}
        Session.DoAction(Action::Cancel);
        ++Step;
        return;
    case 8:
        if (!Button(TEXT("TitleSettings"))){Fail(TEXT("settings button missing"));return;}
        Button(TEXT("TitleSettings"))->SimulateClick();
        Session.DoAction(Action::OpenLanguageSelection);
        Session.DoAction(Action::SelectEnglish);
        if (!MemoryLocalization::IsEnglish() || Session.View.Mode!=Mode::Settings){Fail(TEXT("English selection"));return;}
        Session.DoAction(Action::Back);
        ++Step;
        return;
    case 9:
        if (Session.Capture(TEXT("MainMenu05English"),.85))return;
        if (Session.View.Mode!=Mode::Menu || !CheckMenu(true)){Fail(TEXT("English saved menu or focus"));return;}
        Button(TEXT("TitleCredits"))->SimulateClick();
        if (Session.View.Mode!=Mode::MainCredits){Fail(TEXT("English credits"));return;}
        Step=10;
        return;
    case 10:
        if (Session.Capture(TEXT("MainMenu06EnglishCredits"),.55))return;
        Session.DoAction(Action::Back);
        if (Session.View.Mode!=Mode::Menu){Fail(TEXT("credits return action"));return;}
        ++Step;
        return;
    case 11:
        Session.OpenLanguages(false);
        Session.ChooseLanguage(false);
        if (!Button(TEXT("TitleContinue")) || !Button(TEXT("TitleContinue"))->IsEnabled()){Fail(TEXT("continue unavailable"));return;}
        Button(TEXT("TitleContinue"))->SimulateClick();
        if (Session.Phase!=EMemoryPhase::Hub || Session.Progress->Day!=3 || !Session.Progress->Collection.Contains(TEXT("M_1_PlushBear")))
        {Fail(TEXT("continue lost progress"));return;}
        Session.HandleKey(EKeys::Escape,true);
        if (Session.View.Mode!=Mode::Settings || !Button(TEXT("SettingsPauseMenu")))
        {Fail(TEXT("ESC from attic did not open settings with the album entry"));return;}
        Button(TEXT("SettingsPauseMenu"))->SimulateClick();
        if (Session.View.Mode!=Mode::Hub){Fail(TEXT("settings did not open the album"));return;}
        ++Step;
        return;
    case 12:
    {
        if (Session.Capture(TEXT("MainMenu07PauseAlbum"),.55))return;
        const auto Enter=Button(TEXT("HubEnter"));
        const auto Settings=Button(TEXT("HubSettings"));
        const auto ReturnMain=Button(TEXT("HubReturnMain"));
        const auto SaveAndQuit=Button(TEXT("HubSaveAndQuit"));
        if (!Enter || !Settings || !ReturnMain || !SaveAndQuit){Fail(TEXT("album action missing"));return;}
        for(const FName Tag:{FName(TEXT("HubStage1")),FName(TEXT("HubStage2")),FName(TEXT("HubStage3"))})
        {
            const auto Card=Button(Tag);
            if(!Card || Card->IsEnabled()){Fail(TEXT("incomplete chapter appeared unlocked"));return;}
        }
        if(Enter->IsEnabled()){Fail(TEXT("locked childhood allowed journal entry"));return;}
        auto Center=[](const TSharedPtr<SButton>& ActionButton)
        {
            const auto& Geometry=ActionButton->GetCachedGeometry();
            return Geometry.LocalToAbsolute(Geometry.GetLocalSize()*.5f);
        };
        if (!FMath::IsNearlyEqual(Center(Enter).Y,Center(Settings).Y,1.) ||
            !FMath::IsNearlyEqual(Center(ReturnMain).Y,Center(SaveAndQuit).Y,1.) ||
            !FMath::IsNearlyEqual(Center(Enter).X,Center(ReturnMain).X,1.) ||
            !FMath::IsNearlyEqual(Center(Settings).X,Center(SaveAndQuit).X,1.) ||
            Center(Enter).X>=Center(Settings).X || Center(Enter).Y>=Center(ReturnMain).Y)
        {Fail(TEXT("album actions did not form two rows and two columns"));return;}
        Settings->SimulateClick();
        if (Session.View.Mode!=Mode::Settings){Fail(TEXT("album settings action"));return;}
        Press(EKeys::Escape);
        if (Session.View.Mode!=Mode::Hub){Fail(TEXT("settings did not return to the album"));return;}
        Button(TEXT("HubReturnMain"))->SimulateClick();
        if (Session.View.Mode!=Mode::Menu){Fail(TEXT("album return to main menu action"));return;}
        Session.DoAction(Action::Continue);
        Session.HandleKey(EKeys::Escape,true);
        Session.DoAction(Action::OpenPauseMenu);
        if (!Button(TEXT("HubSaveAndQuit"))){Fail(TEXT("save and exit action missing"));return;}
        Session.SelectStage(1,false);
        Step=25;
        return;
    }
    case 25:
        if (Session.Phase!=EMemoryPhase::Exploring || Session.View.Mode!=Mode::Play || Session.FadeDuration>0) return;
        if (Button(TEXT("HudGameplayGuide")) || Session.View.Target<=0 ||
            Session.HandleKey(EKeys::H,true) || Session.View.Mode!=Mode::Play)
        {Fail(TEXT("guide appeared in active chapter"));return;}
        Session.HandleKey(EKeys::Escape,true);
        if(Session.View.Mode!=Mode::Settings || !Session.bPaused)
        {Fail(TEXT("ESC did not pause the playable chapter in settings"));return;}
        Session.HandleKey(EKeys::Escape,true);
        if(Session.View.Mode!=Mode::Play || Session.bPaused)
        {Fail(TEXT("closing settings did not resume the playable chapter"));return;}
        Session.FinishRun(true);
        if(Session.View.Mode!=Mode::EraAlbum || Session.View.bEraAlbumChoices ||
            Session.View.EraAlbumStage!=1 || Session.OpenGameplayGuide())
        {Fail(TEXT("first completion did not go directly to the album"));return;}
        Session.ResetRun();
        Session.Progress->StageRuns={1,1,1};
        Session.Progress->UnlockedStage=3;
        Session.ShowMenu();
        if(!Button(TEXT("TitleGuide"))){Fail(TEXT("completed save lost the title guide"));return;}
        Button(TEXT("TitleGuide"))->SimulateClick();
        if(!Button(TEXT("GuideTopic0"))){Fail(TEXT("gameplay topics missing after completion"));return;}
        Session.OpenLanguages(false);
        Session.ChooseLanguage(false);
        Session.EnterHub(false);
        Session.HandleKey(EKeys::Escape,true);
        Session.DoAction(Action::OpenPauseMenu);
        Step=28;
        return;
    case 28:
        if(Session.Capture(TEXT("EscAlbumsUnlocked"),.5))return;
        if(!Button(TEXT("HubStage1")) || !Button(TEXT("HubStage1"))->IsEnabled() ||
            !Button(TEXT("HubEnter")) || !Button(TEXT("HubEnter"))->IsEnabled())
        {Fail(TEXT("cleared childhood stayed locked"));return;}
        Session.SetEraAlbum(1,true);
        Step=26;
        return;
    case 26:
        if(Session.Capture(TEXT("PolishAtticAlbum"),.5))return;
        if(!Button(TEXT("EraAlbumEnter")) || !Button(TEXT("EraAlbumCancel")))
        {Fail(TEXT("attic album choices not available"));return;}
        Session.SetEraAlbum(1,false);
        Session.HandleKey(EKeys::Escape,true);
        if(Session.View.Mode!=Mode::Settings || !Session.bPaused)
        {Fail(TEXT("ESC did not pause the album in settings"));return;}
        Session.HandleKey(EKeys::Escape,true);
        if(Session.View.Mode!=Mode::EraAlbum || Session.bPaused)
        {Fail(TEXT("closing settings did not resume the album"));return;}
        Session.TickEraAlbum(.125f);
        Session.SetPaused(true);
        Step=27;
        return;
    case 27:
        if(Session.Capture(TEXT("PolishChapterAlbum"),.5))return;
        if(Button(TEXT("EraAlbumEnter")) || Session.View.StoryText.IsEmpty())
        {Fail(TEXT("chapter album did not display only the caption"));return;}
        Session.ResetRun();
        Session.ShowMenu();
        Session.DoAction(Action::ResetSave);
        Session.DoAction(Action::ConfirmReturn);
        if(Session.View.Mode!=Mode::Story || !Session.Progress->Collection.IsEmpty())
        {Fail(TEXT("confirmed new game did not reset progress"));return;}
        Session.BeginSlide(Session.Slides.Num());
        Session.HandleKey(EKeys::Escape,true);
        Session.DoAction(Action::OpenPauseMenu);
        Session.DoAction(Action::ReturnMain);
        if(Session.View.Mode!=Mode::Menu || Button(TEXT("TitleContinue")) || !Button(TEXT("TitleGuide")))
        {Fail(TEXT("return from fresh attic settings exposed old title entries"));return;}
        UE_LOG(LogTemp,Display,TEXT("MEMORY_MAIN_MENU_PASS languages=2 reset_settings_return=1 manual_title_guide=1 first_clear_album=1 gameplay_topics=3 attic_buttons=1 chapter_caption=1"));
        ++Step;
        FPlatformMisc::RequestExitWithStatus(false,0);
        return;
    default:
        return;
    }
}
#endif
