#include "Input/HittestGrid.h"
#include "Layout/Children.h"
#include "Layout/WidgetPath.h"
#include "Widgets/SWindow.h"
#include "Widgets/Input/SButton.h"

#if !UE_BUILD_SHIPPING
namespace
{
TSharedPtr<SButton> FindJournalTestButton(const TSharedRef<SWidget>& Widget, FName ItemID)
{
    if (Widget->GetTag() == ItemID && Widget->GetType() == TEXT("SButton"))
        return StaticCastSharedRef<SButton>(Widget);
    FChildren* Children = Widget->GetChildren();
    for (int32 Index = 0; Index < Children->Num(); ++Index)
    {
        if (auto Match = FindJournalTestButton(Children->GetChildAt(Index), ItemID))
            return Match;
    }
    return nullptr;
}
}
#endif

#include "MemoryMainMenuValidation.inl"

// Save-isolated regression for both language choices and changing language in settings.
void FMemoryNarrativeSession::ValidateLocalization()
{
    auto Fail=[](const TCHAR* Reason){UE_LOG(LogTemp,Error,TEXT("MEMORY_LANGUAGE_TEST_FAIL %s"),Reason);FPlatformMisc::RequestExitWithStatus(false,1);};
    if(FPlatformTime::Seconds()-TestStarted>100){Fail(TEXT("timeout"));return;}
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("MemoryTextLayoutQA")))
    {
        const bool English=MemoryLocalization::IsEnglish();
        const TCHAR* Suffix=English?TEXT("English"):TEXT("Chinese");
        const FName Basket(TEXT("M_2_WeddingBasket"));
        if(LocalizationStep==0)
        {
            CurrentChapter=2;Progress->Day=7;Progress->UnlockedStage=3;
            const FName Examples[]={Basket,TEXT("M_2_SchoolBag"),TEXT("M_2_Walkman"),TEXT("M_2_Chalk")};
            for(const FName Id:Examples){Progress->Collection.Add(Id);Progress->Details.Add(Id);}
            RefreshJournal();
            for(const auto& Item:FMemoryItemLibrary::GetItems())
            {
                for(const FText* Field:{&Item.ItemName,&Item.PickupLine,&Item.DetailLine})
                {
                    const FText Translated=MemoryLocalization::Text(*Field);
                    if(Translated.IsEmpty() || (English && MemoryLocalization::ContainsChinese(Translated.ToString())))
                    {Fail(TEXT("item title, pickup or detail is untranslated"));return;}
                }
            }
            View.JournalStage=2;View.ResultItems.Reset();
            for(const FName Id:Examples)
            {
                const auto* Item=FMemoryItemLibrary::FindByID(Id);
                if(!Item){Fail(TEXT("missing youth example"));return;}
                auto Entry=ItemView(*Item);Entry.bNew=true;View.ResultItems.Add(Entry);
            }
            View.ResultText=Copy(TEXT("今天带回来的旧物，已经放进相册。"));
            View.bCanEnterNextChapter=true;View.bAbandoned=false;
            Phase=EMemoryPhase::Results;SetMode(EMemoryNarrativeViewMode::Results);
            LocalizationStep=1;return;
        }
        if(LocalizationStep==1)
        {
            if(Capture(FName(*FString::Printf(TEXT("Results%s"),Suffix)),.75))return;
            OpenJournal(false,2);LocalizationStep=2;return;
        }
        if(LocalizationStep==2)
        {
            if(Capture(FName(*FString::Printf(TEXT("Journal%s"),Suffix)),.75))return;
            Inspect(Basket);LocalizationStep=3;return;
        }
        if(LocalizationStep==3)
        {
            if(Capture(FName(*FString::Printf(TEXT("Inspect%s"),Suffix)),1.4))return;
            if(!MemoryLocalization::MissingTranslations().IsEmpty()){Fail(TEXT("untranslated text on a collection screen"));return;}
            UE_LOG(LogTemp,Display,TEXT("MEMORY_TEXT_LAYOUT_PASS lang=%s items=%d result=%d"),Suffix,FMemoryItemLibrary::GetItems().Num(),View.ResultItems.Num());
            LocalizationStep=4;FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("MemoryMainMenuVisualQA"))) {ValidateMainMenuScreen(*this);return;}
#endif
    if(LocalizationStep==0)
    {
        if(View.Mode!=EMemoryNarrativeViewMode::LanguageSelection){Fail(TEXT("startup language choice missing"));return;}
        if(Capture(TEXT("LanguageChoice")))return;
        if(MemoryLocalization::TranslationCount()<250){Fail(TEXT("incomplete catalog"));return;}
        const FString OriginalSettings=GGameUserSettingsIni;
        const FString TestSettings=FConfigCacheIni::NormalizeConfigIniPath(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("BilingualQA/LanguagePersistenceUserSettings.ini")));
        IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir()/TEXT("BilingualQA")),true);
        FFileHelper::SaveStringToFile(TEXT("[MemoryNarrativeV13]\nLanguage=zh-Hans\n"),*TestSettings);
        GConfig->LoadFile(TestSettings);GGameUserSettingsIni=TestSettings;
        MemoryLocalization::SetEnglish(true,true);GConfig->UnloadFile(TestSettings);GConfig->LoadFile(TestSettings);MemoryLocalization::Initialize(true);const bool EnglishRestored=MemoryLocalization::IsEnglish();
        MemoryLocalization::SetEnglish(false,true);GConfig->UnloadFile(TestSettings);GConfig->LoadFile(TestSettings);MemoryLocalization::Initialize(true);const bool ChineseRestored=!MemoryLocalization::IsEnglish();
        GGameUserSettingsIni=OriginalSettings;GConfig->UnloadFile(TestSettings);
        if(!EnglishRestored || !ChineseRestored){Fail(TEXT("language preference persistence"));return;}
        DoAction(EMemoryNarrativeAction::SelectEnglish);
        if(View.Mode!=EMemoryNarrativeViewMode::Menu || !MemoryLocalization::IsEnglish()){Fail(TEXT("English selection"));return;}
        for(const auto& I:FMemoryItemLibrary::GetItems())for(const FText* T:{&I.ItemName,&I.PickupLine,&I.DetailLine})
            if(MemoryLocalization::ContainsChinese(MemoryLocalization::Text(*T).ToString())){Fail(TEXT("untranslated item"));return;}
        const FText Focus=FText::Format(Copy(TEXT("E 拾起 · {0}")),FMemoryItemLibrary::GetItems()[0].ItemName);
        if(MemoryLocalization::ContainsChinese(MemoryLocalization::Text(Focus).ToString())){Fail(TEXT("dynamic focus template"));return;}
        LocalizationStep=1;return;
    }
    if(LocalizationStep==1)
    {
        if(Capture(TEXT("MenuEnglish")))return;
        if(!OpenGameplayGuide()){Fail(TEXT("English gameplay guide did not open"));return;}
        LocalizationStep=50;return;
    }
    if(LocalizationStep==50)
    {
        if(Capture(TEXT("GuideEnglish")))return;
        if(View.Mode!=EMemoryNarrativeViewMode::GameplayGuide || !MemoryLocalization::IsEnglish())
        {Fail(TEXT("English gameplay guide mode"));return;}
        CloseGameplayGuide();
        DoAction(EMemoryNarrativeAction::Settings);LocalizationStep=2;return;
    }
    if(LocalizationStep==2)
    {
        if(Capture(TEXT("SettingsEnglish")))return;
        Progress->Day=7;Progress->Collection.Add(TEXT("M_1_01"));
        const int32 Count=Progress->Collection.Num(),Day=Progress->Day;
        DoAction(EMemoryNarrativeAction::OpenLanguageSelection);DoAction(EMemoryNarrativeAction::SelectSimplifiedChinese);
        if(MemoryLocalization::IsEnglish() || View.Mode!=EMemoryNarrativeViewMode::Settings || Progress->Day!=Day || Progress->Collection.Num()!=Count){Fail(TEXT("return to Chinese changed progress"));return;}
        if(MemoryLocalization::Text(FMemoryItemLibrary::GetItems()[0].ItemName).ToString()!=FMemoryItemLibrary::GetItems()[0].ItemName.ToString()){Fail(TEXT("Chinese roundtrip"));return;}
        LocalizationStep=3;return;
    }
    if(LocalizationStep==3)
    {
        if(Capture(TEXT("SettingsChinese")))return;
        DoAction(EMemoryNarrativeAction::Back);
        Progress->bTutorialComplete=true;Progress->UnlockedStage=3;EnterHub(false);
        HandleKey(EKeys::Escape,true);DoAction(EMemoryNarrativeAction::OpenPauseMenu);
        if(View.Mode!=EMemoryNarrativeViewMode::Hub){Fail(TEXT("storage menu did not open"));return;}
        LocalizationStep=4;return;
    }
    if(LocalizationStep==4)
    {
        if(Capture(TEXT("HubChinese")))return;
        Progress->Collection.Add(TEXT("M_1_PlushBear"));Progress->Collection.Add(TEXT("M_1_Globe"));
        constexpr EMemoryNarrativeAction JournalActions[]={EMemoryNarrativeAction::OpenLaterLifeJournal,
            EMemoryNarrativeAction::OpenYouthJournal,EMemoryNarrativeAction::OpenChildhoodJournal};
        for(int32 Index=0;Index<UE_ARRAY_COUNT(JournalActions);++Index)
        {
            DoAction(JournalActions[Index]);
            if(Phase!=EMemoryPhase::Hub || View.Mode!=EMemoryNarrativeViewMode::Journal || View.JournalStage!=3-Index || View.bPocketView)
            {Fail(TEXT("attic stage did not open its collection page"));return;}
            if(Index==UE_ARRAY_COUNT(JournalActions)-1)break;
            DoAction(EMemoryNarrativeAction::Back);
            if(View.Mode!=EMemoryNarrativeViewMode::Hub){Fail(TEXT("collection did not return to stage selection"));return;}
        }
        UE_LOG(LogTemp,Display,TEXT("MEMORY_HUB_JOURNAL_PASS stages=3 return=1"));
        LocalizationStep=40;return;
    }
    if(LocalizationStep==40)
    {
        if(Capture(TEXT("JournalChinese")))return;
        CloseJournal();
#if !UE_BUILD_SHIPPING
        const auto* Owned = FMemoryItemLibrary::GetItems().FindByPredicate([](const FMemoryItemDefinition& I)
        { return I.Stage==2 && !I.bHidden && I.IsUsable(); });
        if(!Owned){Fail(TEXT("no usable youth test item"));return;}
        Progress->Collection.Add(Owned->ItemID);
        DoAction(EMemoryNarrativeAction::OpenYouthJournal);
        LocalizationStep=42;return;
    }
    if(LocalizationStep==42)
    {
        if(Capture(TEXT("JournalYouth")))return;
        const auto* Owned=View.Items.FindByPredicate([](const FMemoryNarrativeItemView& I)
        { return I.Stage==2 && I.bOwned; });
        const auto* Unowned=View.Items.FindByPredicate([](const FMemoryNarrativeItemView& I)
        { return I.Stage==2 && !I.bOwned && !I.bHeld; });
        if(!Widget || !Owned || !Unowned){Fail(TEXT("youth journal test setup"));return;}
        const auto KnownCard=FindJournalTestButton(Widget.ToSharedRef(),Owned->Id);
        const auto UnknownCard=FindJournalTestButton(Widget.ToSharedRef(),Unowned->Id);
        if(!KnownCard || !KnownCard->IsEnabled() || !UnknownCard){Fail(TEXT("missing youth card buttons"));return;}
        const FName ExpectedID=Owned->Id;
        if(FParse::Param(FCommandLine::Get(),TEXT("MemoryNarrativeCapture")))
        {
            const auto Window=FSlateApplication::Get().FindWidgetWindow(KnownCard.ToSharedRef());
            if(!Window){Fail(TEXT("missing youth card window"));return;}
            const FGeometry& Geometry=KnownCard->GetCachedGeometry();
            const auto Centre=Geometry.LocalToAbsolute(Geometry.GetLocalSize()*.5f);
            const FWidgetPath Hit(Window->GetHittestGrid().GetBubblePath(Centre,0.f,false));
            if(!Hit.ContainsWidget(KnownCard.Get())){Fail(TEXT("collected card centre intercepted"));return;}
        }
        if(UnknownCard->IsEnabled())UnknownCard->SimulateClick();
        if(View.Mode!=EMemoryNarrativeViewMode::Journal){Fail(TEXT("uncollected journal item opened"));return;}
        KnownCard->SimulateClick();
        if(View.Mode!=EMemoryNarrativeViewMode::Inspect || View.SelectedItem!=ExpectedID || !View.bInspectFromJournal || !View.bShowDetail ||
           !View.InspectionImage){Fail(TEXT("collected journal item did not open full inspection"));return;}
        LocalizationStep=41;return;
    }
    if(LocalizationStep==41)
    {
        if(InspectElapsed<2.2f)return;
        if(Capture(TEXT("JournalYouthDetail")))return;
        const int32 BeforeCount=Progress->Collection.Num();
        const int32 BeforeDetails=Progress->Details.Num();
        DoAction(EMemoryNarrativeAction::CloseInspect);
        if(View.Mode!=EMemoryNarrativeViewMode::Journal || View.JournalStage!=2 || View.bPocketView ||
           Progress->Collection.Num()!=BeforeCount || Progress->Details.Num()!=BeforeDetails)
        {Fail(TEXT("journal inspection did not return to the original youth page"));return;}
        UE_LOG(LogTemp,Display,TEXT("MEMORY_JOURNAL_INSPECTION_PASS stage=2 owned=1 unknown=1 return=1"));
        CloseJournal();
#endif
        DoAction(EMemoryNarrativeAction::Settings);
        DoAction(EMemoryNarrativeAction::OpenLanguageSelection);DoAction(EMemoryNarrativeAction::SelectEnglish);
        EnterHub();OpenJournal(false);
        if(View.StageTotals!=TArray<int32>{MemoriesPerStage,MemoriesPerStage,MemoriesPerStage} ||
            View.TotalAvailable!=3*MemoriesPerStage){Fail(TEXT("chapter collection totals"));return;}
        LocalizationStep=5;return;
    }
    if(LocalizationStep==5)
    {
        if(Capture(TEXT("JournalEnglish")))return;
        CloseJournal();Progress->Collection.Add(TEXT("M_1_PlushBear"));Inspect(TEXT("M_1_PlushBear"));LocalizationStep=6;return;
    }
    if(LocalizationStep==6)
    {
        if(InspectElapsed<2.2f)return;
        if(Capture(TEXT("InspectionEnglish")))return;
        CloseInspect();SelectStage(1);LocalizationStep=7;return;
    }
    if(LocalizationStep==7)
    {
        if(Capture(TEXT("CalendarEnglish")))return;
        EnterHub();EnterTutorial();LocalizationStep=8;return;
    }
    if(LocalizationStep==8)
    {
        if(Capture(TEXT("TutorialEnglish")))return;
        for(int32 I=5;I<9;++I)if(!Sounds.IsValidIndex(I) || !Sounds[I].IsValid() || !Sounds[I]->GetPathName().Contains(TEXT("/Localization/Audio/en/"))){Fail(TEXT("English family audio"));return;}
        const auto MissingStrings=MemoryLocalization::MissingTranslations();
        if(!MissingStrings.IsEmpty()){for(const auto& Source:MissingStrings)UE_LOG(LogTemp,Error,TEXT("MEMORY_LANGUAGE_TEST_MISSING %s"),*Source);Fail(TEXT("missing player-facing translation"));return;}
        UE_LOG(LogTemp,Display,TEXT("MEMORY_LANGUAGE_TEST_PASS entries=%d items=%d startup_choices=2 settings_roundtrip=1 progress_preserved=1 preference_roundtrip=1 dynamic_templates=1 english_audio=4"),MemoryLocalization::TranslationCount(),View.TotalAvailable);
        FPlatformMisc::RequestExit(false);LocalizationStep=9;
    }
}
