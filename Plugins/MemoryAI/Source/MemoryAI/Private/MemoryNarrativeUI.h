#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

enum class EMemoryNarrativeViewMode : uint8 { Menu, Pause, Settings, Play, Story, Ending, ReturnConfirm, Hub, Journal, Inspect, Results, Calendar, LanguageSelection, ChapterLoading, MainCredits, EndingPreview, GameplayGuide, EraAlbum, AlbumOpening };
enum class EMemoryNarrativeAction : uint8 { Start, Continue, Resume, Restart, Settings, ReturnMain, ConfirmReturn, Cancel, Back, Quit, Replay, ToggleSubtitles, OpenJournal, OpenPocket, OpenChildhoodJournal, OpenYouthJournal, OpenLaterLifeJournal, ReturnHub, ContinueCalendar, RevealDetail, CloseInspect, Abandon, Unstuck, ToggleStoryMode, ToggleSoundVisualization, CycleBob, ResetSave, SelectSimplifiedChinese, SelectEnglish, OpenLanguageSelection, OpenMainCredits, EnterNextChapter, SaveAndQuit, PreviewNormalEnding, PreviewTrueEnding, CloseEndingPreview, ReplayTrueEnding, SetEasy, SetNormal, SetHard, OpenGameplayGuide, CloseGameplayGuide, ConfirmEraAlbum, CloseEraAlbum, OpenPauseMenu };
enum class EMemoryNarrativeSetting : uint8 { Music, Effects, Sensitivity, SubtitleSize, Highlight, BobStrength };

struct FMemoryNarrativeItemView
{
    FName Id;
    FText Name, Hint, PickupLine, DetailLine;
    int32 Stage = 1;
    bool bOwned = false;
    bool bKey = false;
    bool bHidden = false;
    bool bUnlocked = true;
    bool bDetailFound = false;
    bool bNew = false;
    bool bHeld = false;
    bool bDaughterNote = false;
    const FSlateBrush* Image = nullptr;
    const FSlateBrush* BookIcon = nullptr;
};

struct FMemoryNarrativeView
{
    EMemoryNarrativeViewMode Mode = EMemoryNarrativeViewMode::Menu;
    FText Chapter, ChapterSubtitle, StoryText, ContextText, KeyText, AlertText;
    struct FLyricLayer
    {
        FText English, Chinese;
        float Opacity=0.f;
        int32 Cue=INDEX_NONE;
    };
    FLyricLayer EndingLyrics[2];
    bool bEndingLyricsOnly=false,bTrueEndingPresentation=false;
    float CenterLyricOpacity=0.f;
    int32 Memories = 0;
    int32 KeyTextStage = 1;
    int32 Target = 4; // Nonpositive hides the counter, e.g. the storeroom.
    float Fade = 0.0f; // Full-screen black overlay, independent of the slide text.
    float StoryOpacity = 1.0f;
    float StoryImageOpacity = 1.0f;
    float StoryAlbumOpacity = 0.f;
    float StoryAlbumPhotoOpacity[4] = {};
    bool bStoryMedicalRecord = false;
    bool bStoryFamilyPhoto = false;
    FText CatArrivalText, ShadowSightText;
    float CatArrivalOpacity=0.f;
    float ShadowSightOpacity = 0.f;
    float KeyOpacity = 1.0f;
    float AlertOpacity = 1.0f;
    float Threat = 0.0f;
    float Music = 1.0f;
    float Effects = 1.0f;
    float Sensitivity = 0.5f;
    bool bSubtitles = true;
    bool bCanContinue = false;
    bool bStoryGuideUnlocked = false;
    bool bSettingsOverlay = false;
    bool bSettingsCanOpenPauseMenu = false;
    bool bEraAlbumChoices = false;
    int32 EraAlbumStage = 1;
    bool bReticle = true;
    bool bCatWaitingAtItem = false;
    bool bExploringAttic = false;
    bool bUseCatName = false;
    bool bTutorial = false;
    bool bShowEndingActions = false;
    bool bCanEnterNextChapter = false;
    // Optional brushes, owned by the caller and kept alive while this view references them.
    const FSlateBrush* StoryImage = nullptr;
    const FSlateBrush* StoryAlbumBackdrop = nullptr;
    const FSlateBrush* InspectionImage = nullptr;
    const FSlateBrush* CompletionImage = nullptr;
    bool bCollectionComplete = false;
    bool bCanReplayTrueEnding = false;
    int32 Day = 1;
    int32 JournalStage = 1;
    int32 TotalOwned = 0;
    int32 TotalAvailable = 0;
    TArray<bool> StageUnlocked { false, false, false };
    TArray<int32> StageOwned { 0, 0, 0 };
    TArray<int32> StageTotals { 0, 0, 0 };
    TArray<int32> StageKeys { 0, 0, 0 };
    TArray<const FSlateBrush*> HeldImages;
    TArray<FMemoryNarrativeItemView> Items;
    TArray<FMemoryNarrativeItemView> ResultItems;
    FName SelectedItem;
    FText TodayText, ResultText, ConfirmText;
    float SubtitleSize = .5f;
    float Highlight = .65f;
    float BobStrength = .35f;
    float HoldProgress = 0.f;
    float CatRecallProgress = -1.f; // Negative when Q is not being held.
    bool bShowDetail = false;
    bool bInspectFromJournal = false;
    bool bAbandoned = false;
    bool bStoryMode = false;
    int32 Difficulty = 1;
    bool bSoundVisualization = false;
    bool bPocketView = false;
    EMemoryNarrativeAction ConfirmAction = EMemoryNarrativeAction::ConfirmReturn;
};

struct FMemoryNarrativeCallbacks
{
    TFunction<void(EMemoryNarrativeAction)> OnAction;
    TFunction<void(EMemoryNarrativeSetting, float)> OnSetting;
    TFunction<void(FName)> OnItemSelected;
    TFunction<void(int32)> OnJournalStageSelected;
    TFunction<void(FVector2D)> OnInspectionRotate;
    TFunction<void(float)> OnInspectionZoom;
};

class SMemoryNarrativeUI final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SMemoryNarrativeUI) {}
        SLATE_ARGUMENT(FMemoryNarrativeCallbacks, Callbacks)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    void SetView(const FMemoryNarrativeView& InView);
    void FocusControls();
    virtual bool SupportsKeyboardFocus() const override;
    virtual FReply OnFocusReceived(const FGeometry& MyGeometry, const FFocusEvent& Event) override;
    virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& Event) override;
    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& Event) override;

private:
    struct FControl
    {
        TWeakPtr<SWidget> Widget;
        TOptional<EMemoryNarrativeSetting> Setting;
    };

    void Rebuild();
    TSharedRef<SWidget> MakeMenu();
    TSharedRef<SWidget> MakeGameplayGuide();
    TSharedRef<SWidget> MakeLanguageSelection();
    TSharedRef<SWidget> MakeMainCredits();
    TSharedRef<SWidget> MakeEndingPreview();
    TSharedRef<SWidget> MakeEraAlbum();
    TSharedRef<SWidget> MakePause();
    TSharedRef<SWidget> MakeSettings();
    TSharedRef<SWidget> MakePlay();
    TSharedRef<SWidget> MakePlayHeader();
    TSharedRef<SWidget> MakeStory(bool bEnding);
    TSharedRef<SWidget> MakeConfirm();
    TSharedRef<SWidget> MakeHub();
    TSharedRef<SWidget> MakeJournal();
    TSharedRef<SWidget> MakeInspect();
    TSharedRef<SWidget> MakeResults();
    TSharedRef<SWidget> MakeCalendar();
    TSharedRef<SWidget> MakeToggle(const FText& Label, EMemoryNarrativeAction Action);
    TSharedRef<SWidget> MakeItemCard(FName Id, bool bResult = false);
    const FMemoryNarrativeItemView* FindItem(FName Id, bool bResult = false) const;
    TSharedRef<SWidget> MakeButton(const FText& Label, EMemoryNarrativeAction Action, bool bPrimary = false, bool bWarning = false, FName ButtonTag = NAME_None);
    TSharedRef<SWidget> MakeSubtitleToggle();
    TSharedRef<SWidget> MakeSlider(const FText& Label, const FText& Hint, EMemoryNarrativeSetting Setting);
    FReply Dispatch(EMemoryNarrativeAction Action);
    float ReadSetting(EMemoryNarrativeSetting Setting) const;
    void ChangeSetting(EMemoryNarrativeSetting Setting, float Value);
    bool HasControls() const;

    FMemoryNarrativeCallbacks Callbacks;
    FMemoryNarrativeView View;
    TArray<FControl> Controls;
    int32 SelectedHubStage=1;
    bool bDisplayEnglish = false;
    int32 GuideTopic = 0;
};
