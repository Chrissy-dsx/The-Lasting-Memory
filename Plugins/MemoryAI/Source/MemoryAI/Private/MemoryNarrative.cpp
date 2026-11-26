#include "MemoryNarrative.h"
#include "Algo/RandomShuffle.h"
#include "MemoryLocalization.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "MemoryNarrativeUI.h"
#include "Misc/MessageDialog.h"
#include "MemoryNarrativeText.h"
#include "MemoryChapterPCG.h"
#include "MemorySpiritMovement.h"
#include "MemoryChapterFallback.h"
#include "NavMesh/RecastNavMesh.h"
#include "MemoryCharacters.h"
#include "AudioDevice.h"
#include "MemoryEndingAudioSubsystem.h"
#include "TimerManager.h"
#include "MemoryItems.h"
#include "MemoryPCG.h"
#include "MemoryPlayground.h"
#include "PCGGraph.h"
#include "MemoryPlayer.h"
#include "MemoryProgress.h"
#include "MemoryRoomPlanner.h"
#include "MemoryStorage.h"
#include "MemoryTutorial.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Texture2D.h"
#if WITH_EDITOR
#include "TextureCompiler.h"
#endif
#include "Engine/World.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "EngineUtils.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Sound/SoundWave.h"
#include "UObject/StrongObjectPtr.h"
#include "UnrealClient.h"
#include "Widgets/SViewport.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "Editor.h"
#endif

namespace
{
constexpr int32 MemoriesToCompleteChapter=4;
constexpr float WalkSpeedFraction=.75f;
constexpr double CatRecallSeconds = 3.;
constexpr int32 MemoriesPerStage=8;
const FName RevisedNormalEndingSeen(TEXT("RevisedNormalEndingSeen"));
const FName RevisedTrueEndingSeen(TEXT("RevisedTrueEndingSeen"));
const FName ShadowSightSeen(TEXT("ShadowSightIntroduction"));
constexpr TCHAR ShadowSightFirst[]=TEXT("这些黑乎乎的人影是什么...?");
constexpr TCHAR ShadowSightSecond[]=TEXT("总之不要靠太近好了。");
constexpr float ShadowSightLineSeconds=3.2f;
constexpr float ArrivalLineSeconds=3.4f;
constexpr float ItemSearchReminderSeconds=120.f;
const FName ItemSearchReminderUnlocked(TEXT("ItemSearchReminderUnlocked"));
constexpr TCHAR ItemSearchReminder[]=TEXT("找不到物品的话，试试长按O，跟上团子吧！");
constexpr float ChildhoodCameraHoldSeconds=.85f;
constexpr float ChildhoodCameraLevelSeconds=5.f;
constexpr TCHAR ChildhoodCallHint[]=TEXT("可以按下q键呼唤猫咪，如果长按q键则强制召唤猫咪。");
const FName ChapterArrivalHints[]={TEXT("ChildhoodArrival"),TEXT("YouthArrival"),TEXT("LaterLifeArrival")};
constexpr const TCHAR* ChapterArrivalLines[][2]={
    {TEXT("诶？猫咪？"),TEXT("她似乎想要带我去哪里，跟上她看看吧！")},
    {TEXT("你就是照片上的猫咪吧？"),TEXT("你好，团子。")},
    {TEXT("天哪，这里真是越来越混乱了..."),TEXT("我们一起找到更多的物品吧，团子！")}};
constexpr TCHAR RecordNameLine[]=TEXT("...上面，是我的名字？");
constexpr const TCHAR* TutorialItemIds[]={TEXT("M_1_08"),TEXT("M_1_03"),TEXT("M_1_07")};
const FName PlaygroundRewardId(TEXT("M_1_01"));

const FMemoryItemDefinition* FindTutorialItem(FName ItemID)
{
    static TStrongObjectPtr<UMemoryItemLibrary> Library(LoadObject<UMemoryItemLibrary>(nullptr,
        TEXT("/Game/WJYcomponent/Narrative/V13/DA_TutorialItemLibrary.DA_TutorialItemLibrary")));
    return Library.IsValid() ? Library->Items.FindByPredicate([ItemID](const FMemoryItemDefinition& Item)
    {
        return Item.ItemID == ItemID;
    }) : nullptr;
}
constexpr TCHAR SaveSlot[]=TEXT("LastingMemoriesV13");
constexpr TCHAR SettingsSection[]=TEXT("MemoryNarrativeV13");
enum class EMemoryPhase:uint8 {Menu,Tutorial,Hub,StartingChapter,Exploring,Completing,Results,NormalEnding,EndingStory,Credits};
enum class EMemorySound:uint8 {Music,Ambience,Click,Pickup,Heartbeat,Family01,Family02,Family03,Family04,Count};
FText Copy(const TCHAR* Text){return FText::FromString(Text);}
constexpr float EndingFirstLineSeconds=2.6f;
constexpr float EndingSecondLineStart=EndingFirstLineSeconds+3.f;
constexpr float EndingOldPhotoFadeEnd=EndingSecondLineStart+1.4f;
constexpr float EndingFamilyPhotoFadeStart=EndingOldPhotoFadeEnd+2.f;
constexpr float EndingFamilyPhotoFadeEnd=EndingFamilyPhotoFadeStart+1.4f;
constexpr float EndingLineFade=.65f;
constexpr float EndingHomeStart=EndingSecondLineStart+EndingLineFade+2.f;
constexpr float EndingAlbumFadeOutStart=EndingHomeStart+EndingLineFade+5.f;
constexpr float EndingAlbumSeconds=EndingAlbumFadeOutStart+.85f;

constexpr float EndingVisualTimeScale=1.3f;
constexpr float TrueEndingLyricStart=37.174f;
constexpr float EndingFinalPhotoSeconds=TrueEndingLyricStart-(16.2f+EndingAlbumSeconds);
constexpr float TrueEndingVisualSeconds=TrueEndingLyricStart*EndingVisualTimeScale;
constexpr TCHAR EndingSongPath[]=TEXT("/Game/SYXcomponent/Narrative/Endings/S_TrueEndingSong.S_TrueEndingSong");
constexpr TCHAR EndingMeowPath[]=TEXT("/Game/SYXcomponent/Narrative/Endings/S_TrueEndingMeow.S_TrueEndingMeow");
constexpr float TrueEndingLyricsEnd=79.174f;
struct FEndingLyric { float Start; const TCHAR* English; const TCHAR* Chinese; };
constexpr FEndingLyric TrueEndingLyrics[] = {
    {8.174f,TEXT("I miss the days when life was so simple"),TEXT("我怀念过去生活简单纯粹的日子")},
    {12.174f,TEXT("felt like the glass was always half full"),TEXT("感觉就好像杯子里的水总是半满的状态")},
    {18.174f,TEXT("where did that go"),TEXT("那样的日子去哪儿了")},
    {20.174f,TEXT("and every second with you was so special"),TEXT("和你在一起的每一秒都那么特别")},
    {25.174f,TEXT("back when we didn't fear the unknowns"),TEXT("那时候我们还不怕未知的东西")},
    {30.174f,TEXT("but that was long ago"),TEXT("但那是很久以前的往事了")},
    {TrueEndingLyricStart,TEXT("who can say where the path will go"),TEXT("谁能说清楚道路将走向何方")},
    {41.174f,TEXT("philosophers guess but they just don't know"),TEXT("哲学家们纷纷猜测 但他们实则一无所知")},
    {45.174f,TEXT("maybe that's why we had our heads in the clouds"),TEXT("那时我们心都飘在云上")},
    {51.174f,TEXT("thought we had it all figured out"),TEXT("以为一切都被我们看透")},
    {57.174f,TEXT("planning to fly away to escape everything on the ground"),TEXT("盘算着远走高飞 逃离地面上的一切")},
    {64.174f,TEXT("but like a plane up in space"),TEXT("可就像太空里的一架飞机")},
    {68.174f,TEXT("we slowly drifted away"),TEXT("我们一点点飘散了")},
    {73.174f,TEXT("and every plan that we made and dream that we chased"),TEXT("我们做过的每一个打算  追过的每一个梦")},
    {77.174f,TEXT("are just memories now"),TEXT("如今都只剩回忆")}
};

struct FMemorySlide
{
    FText Heading,Title,Text;
    float Seconds=3.f;
    bool bAlbum=false,bVoiceSubtitle=false;
    EMemorySound Voice=EMemorySound::Count;
    bool bFamilyPhoto=false,bMedicalRecord=false,bFamilyAlbum=false;
    bool bLyricsOnly=false;
};
struct FEraAlbumLine {const TCHAR* Text;float Seconds;};

TArrayView<const FEraAlbumLine> EraAlbumLines(int32 Stage)
{
    static constexpr FEraAlbumLine Childhood[]={
        {TEXT("啊，这是我和团子的合照。"),3.f},
        {TEXT("那是我养的第一只猫咪。"),3.f},
        {TEXT("软软的爪子，热乎乎的身体，总是依偎着我。"),3.8f}};
    static constexpr FEraAlbumLine Youth[]={{TEXT("那会团子长大了，我也长大了。"),4.2f}};
    static constexpr FEraAlbumLine LaterLife[]={
        {TEXT("这只猫，长得很像团子。"),3.6f},{nullptr,3.f},{TEXT("团子...团子是谁"),4.f}};
    if(Stage==2)return MakeArrayView(Youth);
    if(Stage==3)return MakeArrayView(LaterLife);
    return MakeArrayView(Childhood);
}

FName PendingEraAlbum(int32 Stage)
{
    return FName(*FString::Printf(TEXT("PendingEraAlbum%d"),Stage));
}

struct FCollectedPlacement
{
    FMemoryItemDefinition Item;
    FTransform Transform;
    TWeakObjectPtr<AActor> Room;
};
struct FShadowChaseValidation
{
    enum class EStep { Patrol, LeaveDoor, Noise, FirstLook, InterruptedLook, Confirm, Lose, Reacquire, Deadline };
    EStep Step=EStep::Patrol;
    TWeakObjectPtr<AForgettingShadow> DoorProbe;
    TWeakObjectPtr<AForgettingShadow> Probe;
    double StartedAt=-1., LastSenseAt=-1., WindowStartedAt=-1., FirstChaseAt=-1., DoorScanAt=-1., NextPatrolLog=0.;
    FVector NoisePoint=FVector::ZeroVector, LastSeen=FVector::ZeroVector;
    bool bLookedOut=false;
};
struct FShadowPresentationTest
{
    enum EStep { Setup, PatrolView, Turn, Cover, Spot, Confirm, Contact, Reappear, PatrolAgain };
    EStep Step=Setup;
    double Mark=0., ContactTime=0., LastSense=0., SmokeAt=0.;
    TWeakObjectPtr<AForgettingShadow> Ghost;
    TWeakObjectPtr<AActor> Room, Screen;
    TWeakObjectPtr<ACameraActor> Camera;
    TArray<FVector> Route;
    FVector Start, Front, Home;
    int32 Count=0;
    bool bSawBlack=false, bSawSmoke=false, bSawHidden=false;
    TArray<FTransform> RestPose;
    double MeshHeight=0., EyeHeight=0.;
    int32 TurnSamples=0, MovingSamples=0;
};
struct FTuanziHeldRecallTest
{
    enum class EPhase { Setup, ShortHold, Released, LongHold, StillHeld, BlockedFront, Approach, ArrivedHeld };
    EPhase Phase=EPhase::Setup;
    double PhaseTime=0.;
    FVector PoolStart=FVector::ZeroVector, BankFloor=FVector::ZeroVector;
    FVector ApproachStart=FVector::ZeroVector;
    TWeakObjectPtr<AActor> Fixture;
};
class FMemoryKeys final:public IInputProcessor
{
public:
    TFunction<bool(const FKey&,bool)> Handle;
    virtual void Tick(float,FSlateApplication&,TSharedRef<ICursor>) override{}
    TFunction<bool()> ToggleEndingPreview;
    static bool IsEndingPreviewShortcut(const FKeyEvent& Event)
    {
        const FKey Key=Event.GetKey();
        return Event.IsControlDown() && (Key==EKeys::Multiply || Key==EKeys::Asterix ||
            (Key==EKeys::Eight && Event.IsShiftDown()));
    }
    virtual bool HandleKeyDownEvent(FSlateApplication&,const FKeyEvent& Event) override
    {
        if(Event.IsRepeat())return false;
        if(IsEndingPreviewShortcut(Event) && ToggleEndingPreview && ToggleEndingPreview())return true;
        return Handle && Handle(Event.GetKey(),true);
    }
    virtual bool HandleKeyUpEvent(FSlateApplication&,const FKeyEvent& Event) override
    {return Handle && Handle(Event.GetKey(),false);}
};
}

struct FMemoryNarrativeSession
{
    explicit FMemoryNarrativeSession(UWorld& InWorld):World(InWorld)
    {
        bAtticStartValidate=FParse::Param(FCommandLine::Get(),TEXT("MemoryAtticStartValidate"));
        bTutorialValidate=FParse::Param(FCommandLine::Get(),TEXT("MemoryTutorialValidate"));
        bLocalizationValidate=FParse::Param(FCommandLine::Get(),TEXT("MemoryLocalizationValidate"));
        bPlaygroundValidate=FParse::Param(FCommandLine::Get(),TEXT("MemoryPlaygroundValidate")) ||
            FParse::Param(FCommandLine::Get(),TEXT("MemoryPlaygroundRewardValidate"));
        bTuanziHoldValidate=FParse::Param(FCommandLine::Get(),TEXT("MemoryTuanziHoldValidate"));
        bCatDiscoveryValidate=FParse::Param(FCommandLine::Get(),TEXT("MemoryCatDiscoveryValidate"));
        bTuanziValidate=bTuanziHoldValidate || bCatDiscoveryValidate || FParse::Param(FCommandLine::Get(),TEXT("MemoryTuanziValidate"));
        bShadowPresentationValidate=FParse::Param(FCommandLine::Get(),TEXT("MemoryShadowPresentationValidate"));
        bShadowChaseValidate=bShadowPresentationValidate || FParse::Param(FCommandLine::Get(),TEXT("MemoryShadowChaseValidate"));
        bSingleShadowValidate=FParse::Param(FCommandLine::Get(),TEXT("MemorySingleShadowValidate"));
        bPickupRotationValidate=FParse::Param(FCommandLine::Get(),TEXT("MemoryPickupRotationValidate"));
        bCollectionHudValidate=bPickupRotationValidate || FParse::Param(FCommandLine::Get(),TEXT("MemoryCollectionHudValidate"));
        if(bSingleShadowValidate)FParse::Value(FCommandLine::Get(),TEXT("MemorySingleShadowStage="),SingleShadowStage);
#if !UE_BUILD_SHIPPING
        bChapterAccessValidate=FParse::Param(FCommandLine::Get(),TEXT("MemoryChapterAccessValidate"));
#endif
        bEndingValidate=FParse::Param(FCommandLine::Get(),TEXT("MemoryEndingValidate"));
        bValidate=bEndingValidate || bChapterAccessValidate || bAtticStartValidate || bTutorialValidate || bLocalizationValidate || bPlaygroundValidate || bTuanziValidate || bShadowChaseValidate || bSingleShadowValidate || bCollectionHudValidate || FParse::Param(FCommandLine::Get(),TEXT("MemoryNarrativeValidate"));
        MemoryLocalization::Initialize(!bValidate);
        FString RequestedLanguage;
        if(FParse::Value(FCommandLine::Get(),TEXT("MemoryLanguage="),RequestedLanguage))MemoryLocalization::SetEnglish(RequestedLanguage.StartsWith(TEXT("en"),ESearchCase::IgnoreCase),false);
        UMemoryProgress* Saved=bValidate?nullptr:Cast<UMemoryProgress>(UGameplayStatics::LoadGameFromSlot(SaveSlot,0));
        Progress.Reset(Saved?Saved:NewObject<UMemoryProgress>());
        // Preserve compatibility with saves made before the opening tutorial was retired.
        if(Saved)Progress->bTutorialComplete=true;
        Progress->StageRuns.SetNum(3);
        Progress->UnlockedStage=FMath::Clamp(Progress->UnlockedStage,1,3);
        Progress->Day=FMath::Max(1,Progress->Day);
        if(GConfig)
        {
            GConfig->GetFloat(SettingsSection,TEXT("Music"),View.Music,GGameUserSettingsIni);
            GConfig->GetFloat(SettingsSection,TEXT("Effects"),View.Effects,GGameUserSettingsIni);
            GConfig->GetFloat(SettingsSection,TEXT("Sensitivity"),View.Sensitivity,GGameUserSettingsIni);
            GConfig->GetFloat(SettingsSection,TEXT("SubtitleSize"),View.SubtitleSize,GGameUserSettingsIni);
            GConfig->GetFloat(SettingsSection,TEXT("Highlight"),View.Highlight,GGameUserSettingsIni);
            GConfig->GetFloat(SettingsSection,TEXT("BobStrength"),View.BobStrength,GGameUserSettingsIni);
            GConfig->GetBool(SettingsSection,TEXT("Subtitles"),View.bSubtitles,GGameUserSettingsIni);
            GConfig->GetInt(SettingsSection,TEXT("Difficulty"),View.Difficulty,GGameUserSettingsIni);
            View.Difficulty=FMath::Clamp(View.Difficulty,0,2);
            GConfig->GetBool(SettingsSection,TEXT("StoryMode"),View.bStoryMode,GGameUserSettingsIni);
            GConfig->GetBool(SettingsSection,TEXT("SoundVisualization"),View.bSoundVisualization,GGameUserSettingsIni);
        }
    }
    UWorld& World;
    FMemoryStorageScene Storage;
    FMemoryTutorialScene Tutorial;
    bool bAtticStartValidate=false;
    bool bEndingValidate=false;
    bool bTutorialValidate=false,bTutorialRotationTest=false,bTutorialHalfTest=false;
    bool bLocalizationValidate=false,bLanguageFromStartup=true;
    bool bPlaygroundValidate=false;
    bool bTuanziValidate=false,bTuanziTestMoved=false,bTuanziHoldValidate=false;
    bool bCatDiscoveryValidate=false;
    TWeakObjectPtr<AMemoryFragment> DiscoveryItem;
    TWeakObjectPtr<ATuanziCompanion> AudioSettingsCat;
    FVector DiscoveryNear=FVector::ZeroVector,DiscoveryFar=FVector::ZeroVector;
    double DiscoveryPhaseAt=0.,DiscoveryPeakSpeed=0.;
    FTuanziHeldRecallTest TuanziHeldTest;
    bool bShadowChaseValidate=false;
    FShadowChaseValidation ShadowChaseTest;
    bool bShadowPresentationValidate=false;
    FShadowPresentationTest ShadowPresentationTest;
    bool bSingleShadowValidate=false;
    bool bChapterAccessValidate=false;
    bool bUseChapterFallback=false;
    double PopulationStartedAt=0.;

    bool bCollectionHudValidate=false;
    bool bPickupRotationValidate=false;
    TWeakObjectPtr<AMemoryFragment> PickupRotationFragment;
    FName PickupRotationItemId;
    FVector PickupRotationCenter=FVector::ZeroVector;
    double PickupRotationSampleAt=-1.,PickupRotationStartYaw=0.;
    int32 SingleShadowStage=0,SingleShadowRuns=0;
    double SingleShadowSampleAt=-1.;
    TWeakObjectPtr<AForgettingShadow> BlockedQAActor;
    int32 BlockedQAPoint=INDEX_NONE;
    FVector OriginalQAPoint=FVector::ZeroVector;
    double BlockedQAStart=0.;
    bool bBlockedQAPassed=false;
    TMap<TWeakObjectPtr<AForgettingShadow>,FVector> RoomShadowPatrolStarts;
    double ValidationNPCWaitStart=-1.;
    int32 TuanziTestStep=0;
    TWeakObjectPtr<AActor> TuanziTestRoom;
    FVector TuanziRecallStart=FVector::ZeroVector;
    int32 PlaygroundTestStep=0;
    FVector PlaygroundTestStart=FVector::ZeroVector;
    double PlaygroundTestLiftStarted=0;
    int32 LocalizationStep=0;
    bool bWasPausedBeforeSettings=false,bSettingsLanguageFromStartup=false;
    EMemoryNarrativeViewMode SettingsLanguageParent=EMemoryNarrativeViewMode::Menu;
    EMemoryNarrativeViewMode LanguageParent=EMemoryNarrativeViewMode::Menu;
    int32 TutorialTestStep=0;
    float TutorialTestClock=0;
    double TutorialStanceStarted=0.,TutorialStanceStartZ=0.;
    bool bTutorialSawIntermediateStance=false;
    FMemoryNarrativeView View;
    TArray<FMemorySlide> DeveloperEndingSlides;
    TStrongObjectPtr<UMemoryProgress> Progress;
    TStrongObjectPtr<UMemoryRoomCatalog> Catalog;
    TStrongObjectPtr<UTexture2D> Album,CompleteFamily,MedicalRecord,EndingAlbum;
    TArray<TStrongObjectPtr<USoundWave>> Sounds;
    FSlateBrush AlbumBrush,InspectionBrush,CompleteFamilyBrush,MedicalRecordBrush,EndingAlbumBrush;
    TStrongObjectPtr<UMaterialInstanceDynamic> InspectionMaterial;
    TSharedPtr<SMemoryNarrativeUI> Widget;
    TSharedPtr<FMemoryKeys> Keys;
    TWeakObjectPtr<APlayerController> Player;
    TWeakObjectPtr<UGameViewportClient> Viewport;
    TWeakObjectPtr<AMemoryAISpawner> Spawner;
    TWeakObjectPtr<AActor> Generator;
    TWeakObjectPtr<ACameraActor> MenuCamera;
    TWeakObjectPtr<AMemoryChapterPCG> ChapterPCG;
    TWeakObjectPtr<AMemoryFragment> FocusedItem,RecallTarget;
    TArray<TWeakObjectPtr<AActor>> TutorialActors;
    TArray<FMemoryPlayground> Playgrounds;
    FMemoryPlayground* FocusedPlayground=nullptr;
    EMemoryPlaygroundAction PlaygroundAction=EMemoryPlaygroundAction::None;
    bool bPlaygroundRewardPending=false;
    bool bShownSeesawHint=false;
    TWeakObjectPtr<UAudioComponent> Music,Ambience,Heartbeat,Voice,TrueEndingSong,EndingMeow;
    float TrueEndingClock=-1.f, TrueEndingAudioClock=-1.f;
    bool bEndingTrackFinished=false;
    bool bShadowEffectsQAPassed=false;
    TWeakObjectPtr<ACameraActor> TestShadowCamera;
    TWeakObjectPtr<AExponentialHeightFog> DayFog;

    TArray<FCollectedPlacement> Held;
    TSet<FName> PendingDetails;
    TArray<FMemoryItemDefinition> RunItems;
    TMap<TWeakObjectPtr<AActor>,TArray<int32>> FixedRoomItems;
    TArray<FMemorySlide> Slides;
    TFunction<void()> AfterSlides,AfterFade;
    FDelegateHandle PickupHandle,TearDownHandle;
    EMemoryPhase Phase=EMemoryPhase::Menu;
    EMemoryNarrativeViewMode SettingsParent=EMemoryNarrativeViewMode::Menu,JournalParent=EMemoryNarrativeViewMode::Hub,InspectParent=EMemoryNarrativeViewMode::Play;
    FVector DungeonEntry=FVector::ZeroVector,LastSafe=FVector::ZeroVector;
    FRotator DungeonRotation=FRotator::ZeroRotator,LastSafeRotation=FRotator::ZeroRotator;
    int32 CurrentChapter=0,Today=0,SlideIndex=INDEX_NONE,TutorialCount=0,RunDrawIndex=0,GenerationAttempts=0,StorageFocus=0;
    bool bPendingAtticAlbumHint=false;
    float DialogueFadeIn=0.f;
    TWeakObjectPtr<AStaticMeshActor> RecallSky;
    TStrongObjectPtr<UMaterialInterface> RecallFilter;
    bool bPendingChapterArrival=false;
    float ChapterArrivalElapsed=-1.f;
    float ChildhoodOpeningPitch=0.f;
    float ChildhoodLeadStartedAt=-1.f;
    bool bPickedUpChapterItem=false;
    float SecondsWithoutPickup=0.f;
    bool bShownItemSearchReminder=false;
    double ItemSearchPressedAt=-1.;
    bool bIssuedItemSearch=false;
    float SlideElapsed=0,FadeElapsed=0,FadeDuration=0,FadeFrom=0,FadeTo=0,SceneWait=0;
    float KeyRemaining=0,AlertRemaining=0,CompleteDelay=0,InspectElapsed=0,SafeClock=0,StuckClock=0;
    FVector LastWalkPosition=FVector::ZeroVector;
    float BaseRunSpeed=600.f;
    bool bInitialized=false,bPaused=false,bInputLocked=false,bWasThreatened=false,bValidate=false;
    bool bPausedBeforeInspect = false;
    int32 ChapterDifficulty=1;
    double ShadowStunnedUntil=0.;
    bool bPausedBeforeEndingMenu=false;
    bool bExclusiveEndingAudio=false;
    TWeakObjectPtr<UMemoryEndingAudioSubsystem> EndingAudioFilter;
    EMemoryNarrativeViewMode EndingPreviewParent=EMemoryNarrativeViewMode::Menu;
    bool bEPressed=false,bShiftPressed=false;
    TWeakObjectPtr<ATuanziCompanion> HeldCallCat;
    double HeldCallDeadline=0.;
    TSet<FKey> HeldStanceKeys;
    bool bResultsCommitted=false;
    float EraAlbumElapsed=0.f;
    float ShadowSightElapsed=-1.f;
    float GenerationStarted=0;
    double TestStarted=FPlatformTime::Seconds();
    TSet<FName> Captured;
    TMap<FName,double> CaptureStarted;
    float ValidationTime=0;
    int32 ValidationStep=0,ValidationRuns=0;
    bool bValidationDrop=false,bValidationHold=false,bValidationInspect=false,bValidationRetry=false;
    int32 ValidationAIPhase=0;
    float ValidationAIStarted=0;
    FName ValidationDroppedID;
    FVector ValidationOriginalItemLocation=FVector::ZeroVector;
    int32 ValidationGroundBeforeContact=0;
    int32 ValidationDropStages=0;
    FVector ValidationContactPosition=FVector::ZeroVector;
    TWeakObjectPtr<AForgettingShadow> ValidationContactShadow;

    UMemoryPlayerInventory* Inventory()const{return Player.IsValid()?UMemoryPlayerInventory::FindOrCreate(Player.Get()):nullptr;}
    bool Persist()const
    {
        return bValidate || UGameplayStatics::SaveGameToSlot(Progress.Get(),SaveSlot,0);
    }
    void SaveSettings()const
    {
        if(!GConfig || bValidate)return;
        for(const auto& Pair:TArray<TPair<FString,float>>{{TEXT("Music"),View.Music},{TEXT("Effects"),View.Effects},
            {TEXT("Sensitivity"),View.Sensitivity},{TEXT("SubtitleSize"),View.SubtitleSize},{TEXT("Highlight"),View.Highlight},{TEXT("BobStrength"),View.BobStrength}})
            GConfig->SetFloat(SettingsSection,*Pair.Key,Pair.Value,GGameUserSettingsIni);
        GConfig->SetBool(SettingsSection,TEXT("Subtitles"),View.bSubtitles,GGameUserSettingsIni);
        GConfig->SetInt(SettingsSection,TEXT("Difficulty"),View.Difficulty,GGameUserSettingsIni);
        GConfig->SetBool(SettingsSection,TEXT("StoryMode"),View.bStoryMode,GGameUserSettingsIni);
        GConfig->SetBool(SettingsSection,TEXT("SoundVisualization"),View.bSoundVisualization,GGameUserSettingsIni);
        GConfig->Flush(false,GGameUserSettingsIni);
    }
    USoundWave* Sound(EMemorySound Cue)const
    {return Sounds.IsValidIndex(static_cast<int32>(Cue))?Sounds[static_cast<int32>(Cue)].Get():nullptr;}
    UAudioComponent* Play(EMemorySound Cue,float Volume)const
    {
        if (bExclusiveEndingAudio) return nullptr;
        USoundWave* Wave=Sound(Cue);
        return Wave?UGameplayStatics::SpawnSound2D(&World,Wave,Volume):nullptr;
    }
    static void Stop(TWeakObjectPtr<UAudioComponent>& Audio,float Time=0)
    {if(Audio.IsValid()){if(Time>0)Audio->FadeOut(Time,0);else Audio->Stop();}Audio.Reset();}
    void ApplySettings()
    {
        if(!Player.IsValid())return;
        PRAGMA_DISABLE_DEPRECATION_WARNINGS
        Player->SetDeprecatedInputYawScale(2.5f*FMath::Lerp(.35f,1.65f,View.Sensitivity));
        Player->SetDeprecatedInputPitchScale(-2.5f*FMath::Lerp(.35f,1.65f,View.Sensitivity));
        PRAGMA_ENABLE_DEPRECATION_WARNINGS
        if(auto* Inv=Inventory()){Inv->BobStrength=View.BobStrength;Inv->bAllowCameraBob=View.BobStrength>.01f;Inv->FootstepVolume=View.Effects;Inv->RunSpeed=BaseRunSpeed;Inv->WalkSpeed=BaseRunSpeed*WalkSpeedFraction;}
        if(Music.IsValid())Music->SetVolumeMultiplier(View.Music);
        if(Ambience.IsValid())Ambience->SetVolumeMultiplier(.90f*View.Effects);
        if(Voice.IsValid())Voice->SetVolumeMultiplier(View.Effects);
        if(Heartbeat.IsValid())Heartbeat->SetVolumeMultiplier(.65f*View.Effects);
        if(ATuanziCompanion* Cat=ActiveCallCat())
        {Cat->SetItemMeowEffectsVolume(View.Effects);AudioSettingsCat=Cat;}
    }
    void ReloadFamilyVoices()
    {
        constexpr const TCHAR* Names[]={TEXT("S_FamilyVoice01"),TEXT("S_FamilyVoice02"),TEXT("S_FamilyVoice03"),TEXT("S_FamilyVoice04")};
        while(Sounds.Num()<static_cast<int32>(EMemorySound::Count))Sounds.Emplace(nullptr);
        for(int32 I=0;I<4;++I)
        {
            const FString Name=FString(Names[I])+(MemoryLocalization::IsEnglish()?TEXT("_EN"):TEXT(""));
            const FString Folder=MemoryLocalization::IsEnglish()?TEXT("/Game/WJYcomponent/Narrative/Localization/Audio/en/"):TEXT("/Game/WJYcomponent/Narrative/V13/Audio/");
            auto* Wave=LoadObject<USoundWave>(nullptr,*(Folder+Name+TEXT(".")+Name),nullptr,LOAD_NoWarn);
            if(!Wave && MemoryLocalization::IsEnglish())UE_LOG(LogTemp,Error,TEXT("MEMORY_LANGUAGE_EN_VOICE_MISSING %s"),*Name);
            Sounds[I+static_cast<int32>(EMemorySound::Family01)].Reset(Wave);
        }
    }
    void RefreshMedicalRecordLanguage()
    {
        const TCHAR* Path = MemoryLocalization::IsEnglish()
            ? TEXT("/Game/WJYcomponent/Narrative/V13/Art/T_OpenMedicalRecord_EN.T_OpenMedicalRecord_EN")
            : TEXT("/Game/SYXcomponent/Narrative/Endings/T_OpenMedicalRecord.T_OpenMedicalRecord");
        MedicalRecord.Reset(LoadObject<UTexture2D>(nullptr, Path));
        MedicalRecordBrush.SetResourceObject(MedicalRecord.Get());
        MedicalRecordBrush.ImageSize = FVector2D(1536, 1024);
        MedicalRecordBrush.DrawAs = ESlateBrushDrawType::Image;
    }
    void ChooseLanguage(bool English)
    {
        MemoryLocalization::SetEnglish(English,!bValidate);
        if(!View.bSettingsOverlay)Stop(Voice);
        ReloadFamilyVoices();
        RefreshMedicalRecordLanguage();
        Storage.RefreshLanguage();
        if (ChapterPCG.IsValid())
            ChapterPCG->RefreshPrintedLanguage();
        SetMode(LanguageParent);bLanguageFromStartup=false;
    }
    void OpenLanguages(bool Startup)
    {
        bLanguageFromStartup=Startup;LanguageParent=Startup?EMemoryNarrativeViewMode::Menu:View.Mode;
        SetMode(EMemoryNarrativeViewMode::LanguageSelection);
    }
    void LoadPresentation()
    {
        constexpr const TCHAR* Names[]={TEXT("S_NarrativeMusic"),TEXT("S_StorageAmbience"),TEXT("S_UIClick"),TEXT("S_MemoryPickup"),TEXT("S_ThreatHeartbeat"),
            TEXT("S_FamilyVoice01"),TEXT("S_FamilyVoice02"),TEXT("S_FamilyVoice03"),TEXT("S_FamilyVoice04")};
        for(int32 I=0;I<UE_ARRAY_COUNT(Names);++I)
        {
            const FString Folder=I>=5?TEXT("/Game/WJYcomponent/Narrative/V13/Audio/"):TEXT("/Game/WJYcomponent/Narrative/Audio/");
            Sounds.Emplace(LoadObject<USoundWave>(nullptr,*(Folder+Names[I]+TEXT(".")+Names[I]),nullptr,LOAD_NoWarn));
        }
        ReloadFamilyVoices();
        CompleteFamily.Reset(LoadObject<UTexture2D>(nullptr,TEXT("/Game/WJYcomponent/Narrative/V13/Art/T_CompleteFamily.T_CompleteFamily"),nullptr,LOAD_NoWarn));
        if(CompleteFamily.IsValid())
        {
#if WITH_EDITOR
            UTexture* Image=CompleteFamily.Get();
            FTextureCompilingManager::Get().FinishCompilation(MakeArrayView(&Image,1));
#endif
            CompleteFamilyBrush.SetResourceObject(CompleteFamily.Get());
            CompleteFamilyBrush.ImageSize=FVector2D(1448,1086);
            CompleteFamilyBrush.DrawAs=ESlateBrushDrawType::Image;
            View.CompletionImage=&CompleteFamilyBrush;
        }
        EndingAlbum.Reset(LoadObject<UTexture2D>(nullptr,
            TEXT("/Game/SYXcomponent/Narrative/Endings/T_TrueEndingAlbumCutout.T_TrueEndingAlbumCutout"),nullptr,LOAD_NoWarn));
        if(EndingAlbum.IsValid())
        {
            EndingAlbumBrush.SetResourceObject(EndingAlbum.Get());
            EndingAlbumBrush.ImageSize=FVector2D(1536,1024);
            EndingAlbumBrush.DrawAs=ESlateBrushDrawType::Image;
        }
        RefreshMedicalRecordLanguage();
        Album.Reset(LoadObject<UTexture2D>(nullptr,TEXT("/Game/WJYcomponent/Narrative/T_FamilyAlbum.T_FamilyAlbum")));
        if(Album.IsValid()){AlbumBrush.SetResourceObject(Album.Get());AlbumBrush.ImageSize=FVector2D(Album->GetSizeX(),Album->GetSizeY());AlbumBrush.DrawAs=ESlateBrushDrawType::Image;}
        if(Inventory() && Inventory()->FirstPersonCamera){auto& PP=Inventory()->FirstPersonCamera->PostProcessSettings;PP.bOverride_MotionBlurAmount=true;PP.MotionBlurAmount=0.f;}

    }
    bool IsMenuMode()const
    {return View.Mode!=EMemoryNarrativeViewMode::Play && View.Mode!=EMemoryNarrativeViewMode::Story &&
        View.Mode!=EMemoryNarrativeViewMode::ChapterLoading && View.Mode!=EMemoryNarrativeViewMode::AlbumOpening && !(View.Mode==EMemoryNarrativeViewMode::Ending && !View.bShowEndingActions);}
    bool IsShadowStunned() const{return World.GetTimeSeconds()<ShadowStunnedUntil;}
    void RefreshInputLock()
    {
        const bool Lock=View.Mode!=EMemoryNarrativeViewMode::Play || Phase==EMemoryPhase::Completing ||
            RecallTarget.IsValid() || IsShadowStunned();
        if(!Player.IsValid() || Lock==bInputLocked)return;
        Player->SetIgnoreMoveInput(Lock);Player->SetIgnoreLookInput(Lock);bInputLocked=Lock;
    }
    void OnShadowContact()
    {
        ShadowStunnedUntil=World.GetTimeSeconds()+2.;
        bEPressed=false;
        HeldStanceKeys.Reset();
        CancelHeldCall();
        CancelRecall(true);
        if(auto* Character=Cast<ACharacter>(Player->GetPawn()))Character->GetCharacterMovement()->StopMovementImmediately();
        ShowDialogue(TEXT("被遗忘之影抓住了……"),2.f);
    }
    void SetMode(EMemoryNarrativeViewMode Mode)
    {
        if(Mode!=EMemoryNarrativeViewMode::Play)CancelHeldCall();
        View.bCatWaitingAtItem=false;
        View.bExploringAttic=Phase==EMemoryPhase::Hub;
        View.bUseCatName=CurrentChapter==1 && Progress->StageRuns[0]==0 &&
            (Phase==EMemoryPhase::Exploring || Phase==EMemoryPhase::Completing);
        if(Mode!=EMemoryNarrativeViewMode::Play)ItemSearchPressedAt=-1.;
        View.bTutorial=Phase==EMemoryPhase::Tutorial;
        View.bStoryGuideUnlocked=CompletedEveryEra();
        View.Mode=Mode;View.bCanContinue=Progress->bTutorialComplete &&
            (Progress->Day>1 || !Progress->Collection.IsEmpty() || Progress->bNormalEnding ||
                Progress->bTrueEnding || Progress->StageRuns.ContainsByPredicate([](int32 Runs){return Runs>0;}));View.Day=Progress->bTrueEnding?0:Mode==EMemoryNarrativeViewMode::Results?FMath::Max(1,Progress->Day-1):Progress->Day;
        if(Widget)Widget->SetView(View);
        if(!Player.IsValid())return;
        RefreshInputLock();
        if(auto* Inv=Inventory())Inv->bAllowCameraBob=View.BobStrength>.01f && Mode==EMemoryNarrativeViewMode::Play && !RecallTarget.IsValid();
        Player->bShowMouseCursor=IsMenuMode();
        if(IsMenuMode() && Widget)
        {
            FInputModeGameAndUI Input;
            Input.SetWidgetToFocus(Widget).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            Player->SetInputMode(Input);Widget->FocusControls();
        }
        else Player->SetInputMode(FInputModeGameOnly());
    }
    bool OwnsViewport(bool bRequireFocus=true)const
    {
        if(!Viewport.IsValid() || !FSlateApplication::IsInitialized())return false;
        const auto V=Viewport->GetGameViewportWidget();if(!V)return false;
        auto& Slate=FSlateApplication::Get();
        if(Slate.FindWidgetWindow(V.ToSharedRef())!=Slate.GetActiveTopLevelWindow())return false;
        if(!bRequireFocus)return true;
        return IsMenuMode()?Widget && (Widget->HasFocusedDescendants() || Widget->HasKeyboardFocus()):Slate.GetKeyboardFocusedWidget()==V;
    }
    bool HasItemSearchReminderUnlocked()const
    {
        return Progress->StageRuns[0]>0 && Progress->SeenHints.Contains(ItemSearchReminderUnlocked);
    }
    bool HandleKey(FKey Key,bool Pressed)
    {
        if(Key==EKeys::O)
        {
            if(!Pressed){ItemSearchPressedAt=-1.;bIssuedItemSearch=false;return true;}
            if(View.Mode==EMemoryNarrativeViewMode::Play && Phase==EMemoryPhase::Exploring &&
                (bPickedUpChapterItem || HasItemSearchReminderUnlocked()) && !IsShadowStunned() && ItemSearchPressedAt<0.)
                ItemSearchPressedAt=World.GetTimeSeconds();
            return true;
        }
        if(IsShadowStunned() && (Key==EKeys::E || Key==EKeys::Q))return true;
        if(Key==EKeys::LeftShift || Key==EKeys::RightShift){bShiftPressed=Pressed;return false;}
        if(Key==EKeys::LeftControl || Key==EKeys::RightControl || Key==EKeys::LeftAlt || Key==EKeys::RightAlt)
        {
            if(Pressed && View.Mode==EMemoryNarrativeViewMode::Play)HeldStanceKeys.Add(Key);
            else HeldStanceKeys.Remove(Key);
            return View.Mode==EMemoryNarrativeViewMode::Play;
        }
        if(Key==EKeys::E)
        {
            if(Pressed && View.Mode==EMemoryNarrativeViewMode::Inspect){CloseInspect();return true;}
            if(Pressed && HeldCallCat.IsValid())return true;
            bEPressed=Pressed;
            if(Pressed && View.Mode==EMemoryNarrativeViewMode::Play)Interact();
            if(!Pressed)CancelRecall();
            return View.Mode==EMemoryNarrativeViewMode::Play;
        }
        if(Key==EKeys::Q)
        {
            if(!Pressed)
            {
                // Process an up event on the deadline even when it arrives between ticks.
                if(HeldCallCat.IsValid())TickHeldCall();
                CancelHeldCall();
                return View.Mode==EMemoryNarrativeViewMode::Play;
            }
            if(bPaused || FadeDuration>0 || View.Mode!=EMemoryNarrativeViewMode::Play)return false;
            if(RecallTarget.IsValid() || HeldCallCat.IsValid())return true;
            ATuanziCompanion* Cat=ActiveCallCat();
            APawn* Pawn=Player.IsValid()?Player->GetPawn():nullptr;
            if(!IsValid(Cat) || !IsValid(Pawn))return false;

            HeldCallCat=Cat;
            HeldCallDeadline=World.GetTimeSeconds()+CatRecallSeconds;
            View.CatRecallProgress=0.f;
            const bool TutorialRang=Phase==EMemoryPhase::Tutorial && Tutorial.CallCat();
            if(TutorialRang){View.KeyText=Tutorial.GetHint();KeyRemaining=3.f;}
            Cat->BeginPlayerSummon(Pawn,!TutorialRang);
            if(Cat->IsBesidePlayer(Pawn))CancelHeldCall();
            return true;
        }
        if(!Pressed)return false;
        if(Key==EKeys::H && View.Mode==EMemoryNarrativeViewMode::GameplayGuide)
        { CloseGameplayGuide(); return true; }
        if(Key==EKeys::Tab && View.Mode==EMemoryNarrativeViewMode::Play &&
            (Phase==EMemoryPhase::Exploring || Phase==EMemoryPhase::Hub))
        {OpenJournal(Phase==EMemoryPhase::Exploring);return true;}
        if(Key!=EKeys::Escape)return false;
        using Mode=EMemoryNarrativeViewMode;
        if(View.Mode==Mode::Inspect)CloseInspect();
        else if(View.Mode==Mode::EndingPreview)ToggleEndingPreview();
        else if(View.Mode==Mode::Settings)CloseSettings();
        else if(View.bSettingsOverlay && View.Mode==Mode::LanguageSelection)
            SetMode(Mode::Settings);
        else if((View.Mode==Mode::Play &&
                    (Phase==EMemoryPhase::Hub || Phase==EMemoryPhase::Exploring ||
                     Phase==EMemoryPhase::Completing || Phase==EMemoryPhase::Tutorial)) ||
                View.Mode==Mode::Story || View.Mode==Mode::Ending || View.Mode==Mode::ChapterLoading ||
                View.Mode==Mode::AlbumOpening || (View.Mode==Mode::EraAlbum && !View.bEraAlbumChoices))
            OpenSettings();
        return true;
    }
    void OpenSettings()
    {
        if(View.bSettingsOverlay)return;
        SettingsParent=View.Mode;
        SettingsLanguageParent=LanguageParent;
        bSettingsLanguageFromStartup=bLanguageFromStartup;
        bWasPausedBeforeSettings=bPaused;
        View.bSettingsOverlay=true;
        View.bSettingsCanOpenPauseMenu=SettingsParent==EMemoryNarrativeViewMode::Play &&
            (Phase==EMemoryPhase::Hub || (FadeDuration<=0 && (Phase==EMemoryPhase::Exploring || Phase==EMemoryPhase::Tutorial)));
        bEPressed=bShiftPressed=false;
        HeldStanceKeys.Reset();
        CancelRecall();
        SetPaused(true);
        SetMode(EMemoryNarrativeViewMode::Settings);
    }
    void CloseSettings()
    {
        if(!View.bSettingsOverlay)return;
        LanguageParent=SettingsLanguageParent;
        bLanguageFromStartup=bSettingsLanguageFromStartup;
        View.bSettingsOverlay=false;
        View.bSettingsCanOpenPauseMenu=false;
        SetPaused(bWasPausedBeforeSettings);
        SetMode(SettingsParent);
    }
    void OpenPauseMenuFromSettings()
    {
        if(!View.bSettingsCanOpenPauseMenu)return;
        CloseSettings();
        if(Phase==EMemoryPhase::Hub)SetMode(EMemoryNarrativeViewMode::Hub);
        else Pause();
    }
    bool TryInitialize()
    {
        auto* PC=World.GetFirstPlayerController();
        if(!PC || !PC->GetPawn() || !World.GetGameViewport() || !PC->IsLocalController())return false;
        Player=PC;Viewport=World.GetGameViewport();
        for(TActorIterator<AActor> It(&World);It;++It)
        {
            if(It->GetClass()->GetName().StartsWith(TEXT("GENERATER_C")))Generator=*It;
            if(auto* S=Cast<AMemoryAISpawner>(*It))Spawner=S;
        }
        if(!Generator.IsValid() || !Spawner.IsValid() || !Storage.Build(&World))return false;
        Spawner->SetActorTickEnabled(false);Spawner->bNarrativePopulation=true;Spawner->InitialDelay=.5f;
        Spawner->bSpawnCompanion=true;Spawner->bSpawnShadow=true;Spawner->bSpawnMemoryFragments=true;
        Spawner->RoomPopulationGraph=LoadObject<UPCGGraph>(nullptr,TEXT("/Game/WJYcomponent/Narrative/PCG/PCG_RoomMemoryPopulation.PCG_RoomMemoryPopulation"));
        Catalog.Reset(LoadObject<UMemoryRoomCatalog>(nullptr,TEXT("/Game/SYXcomponent/Narrative/PCG/DA_StageRoomCatalog.DA_StageRoomCatalog")));
        if(auto* C=Cast<ACharacter>(PC->GetPawn()))BaseRunSpeed=FMath::Max(420.f,C->GetCharacterMovement()->MaxWalkSpeed);
        auto* Inv=Inventory();if(!Inv->FirstPersonCamera)Inv->ConfigureFirstPerson(PC->GetPawn());
        if(Inv->FirstPersonCamera)
        {
            if(auto* Outline=LoadObject<UMaterialInterface>(nullptr,
                TEXT("/Game/WJYcomponent/Narrative/V13/Materials/M_MemoryOutline.M_MemoryOutline")))
                Inv->FirstPersonCamera->PostProcessSettings.AddBlendable(Outline,1.f);
        }
        FMemoryNarrativeCallbacks C;
        C.OnAction=[this](EMemoryNarrativeAction A){DoAction(A);};
        C.OnSetting=[this](EMemoryNarrativeSetting S,float V){ChangeSetting(S,V);};
        C.OnItemSelected=[this](FName ID){Inspect(ID);};
        C.OnJournalStageSelected=[this](int32 Stage){View.JournalStage=Stage;RefreshJournal();};
        C.OnInspectionRotate=[this](FVector2D D){if(Inventory())Inventory()->RotateInspection(D);};
        C.OnInspectionZoom=[this](float D){if(Inventory())Inventory()->ZoomInspection(D);};
        Widget=SNew(SMemoryNarrativeUI).Callbacks(C);
        Viewport->AddViewportWidgetContent(Widget.ToSharedRef(),20);
        Keys=MakeShared<FMemoryKeys>();Keys->Handle=[this](FKey K,bool Down){return OwnsViewport(K!=EKeys::Escape) && HandleKey(K,Down);};
        Keys->ToggleEndingPreview=[this]{return OwnsViewport(false) && ToggleEndingPreview();};
        if(FSlateApplication::IsInitialized())FSlateApplication::Get().RegisterInputPreProcessor(Keys,0);
        PickupHandle=AMemoryFragment::OnNarrativeCollected().AddLambda([this](APlayerController* P,const FMemoryItemDefinition& I){OnPickup(P,I);});
        TearDownHandle=FWorldDelegates::OnWorldBeginTearDown.AddLambda([this](UWorld* W){if(W==&World)Unbind();});
        if (!bValidate)
            if (auto Device=World.GetAudioDevice(); Device.IsValid()) Device->SetTransientPrimaryVolume(4.5f);
        LoadPresentation();ApplySettings();ShowMenu();if(bValidate)OpenLanguages(true);bInitialized=true;
        UE_LOG(LogTemp,Display,TEXT("V13_INITIALIZED items=%d catalog=%s"),FMemoryItemLibrary::GetItems().Num(),*GetNameSafe(Catalog.Get()));
        return true;
    }
    void Unbind()
    {
        StopTrueEndingSong();
        if (bInitialized && !bValidate)
            if (auto Device=World.GetAudioDevice(); Device.IsValid()) Device->SetTransientPrimaryVolume(1.f);
        for(auto& Playground:Playgrounds)Playground.StandUp();
        FWorldDelegates::OnWorldBeginTearDown.Remove(TearDownHandle);TearDownHandle.Reset();
        AMemoryFragment::OnNarrativeCollected().Remove(PickupHandle);PickupHandle.Reset();
        if(Keys && FSlateApplication::IsInitialized())FSlateApplication::Get().UnregisterInputPreProcessor(Keys);
        if(Viewport.IsValid() && Widget)Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
        Keys.Reset();Widget.Reset();
    }
    void SetPaused(bool Pause)
    {
        bPaused=Pause;UGameplayStatics::SetGamePaused(&World,Pause);
        if(Ambience.IsValid())Ambience->SetPaused(Pause);
        if(Heartbeat.IsValid())Heartbeat->SetPaused(Pause);
        if(Voice.IsValid())Voice->SetPaused(Pause);
        if(TrueEndingSong.IsValid())TrueEndingSong->SetPaused(Pause);
        if(EndingMeow.IsValid())EndingMeow->SetPaused(Pause);
    }
    void MovePawn(FVector Position,FRotator Rotation)
    {
        if(!Player.IsValid() || !Player->GetPawn())return;
        APawn* Pawn=Player->GetPawn();Pawn->SetActorHiddenInGame(false);
        if(auto* C=Cast<ACharacter>(Pawn))C->GetCharacterMovement()->StopMovementImmediately();
        Pawn->SetActorLocationAndRotation(Position,FRotator(0,Rotation.Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
        Player->SetControlRotation(Rotation);Player->SetViewTarget(Pawn);
        Storage.SetViewLocation(Position);
        LastWalkPosition=Position;
    }
    void ShowMenu(bool bFromBlack=false)
    {
        SetPaused(false);Phase=EMemoryPhase::Menu;CurrentChapter=0;
        Storage.Build(&World);
        RefreshJournal(); // The attic behind the menu shows the albums from this save.
        View.Fade=bFromBlack?1.f:0.f;View.bShowEndingActions=false;View.StoryImage=nullptr;
        Storage.SetNormalEnding(false);Storage.SetTrueEndingScene(false);Storage.SetFamilyReunion(false);Storage.SetChestOpen(false);
        MovePawn(Storage.GetSpawnLocation(),Storage.GetSpawnRotation());
        if(!MenuCamera.IsValid())MenuCamera=World.SpawnActor<ACameraActor>();
        if(MenuCamera.IsValid())
        {
            MenuCamera->SetActorLocationAndRotation(Storage.GetMenuLocation(),Storage.GetMenuRotation());
            UCameraComponent* Camera = MenuCamera->GetCameraComponent();
            Camera->SetConstraintAspectRatio(false);
            Camera->SetFieldOfView(68);
            Player->GetPawn()->SetActorHiddenInGame(true);
            Player->SetViewTarget(MenuCamera.Get());
        }
        SetMode(EMemoryNarrativeViewMode::Menu);
        if(bFromBlack)Fade(0,.9f);
    }
    void ChangeSetting(EMemoryNarrativeSetting S,float V)
    {
        V=FMath::Clamp(V,0.f,1.f);
        switch(S)
        {
            case EMemoryNarrativeSetting::Music:View.Music=V;break;
            case EMemoryNarrativeSetting::Effects:View.Effects=V;break;
            case EMemoryNarrativeSetting::Sensitivity:View.Sensitivity=V;break;
            case EMemoryNarrativeSetting::SubtitleSize:View.SubtitleSize=V;break;
            case EMemoryNarrativeSetting::Highlight:View.Highlight=V;break;
            case EMemoryNarrativeSetting::BobStrength:View.BobStrength=V;break;
        }
        ApplySettings();SaveSettings();
    }
    void DoAction(EMemoryNarrativeAction A)
    {
        Play(EMemorySound::Click,.6f*View.Effects);
        switch(A)
        {
            case EMemoryNarrativeAction::SelectSimplifiedChinese:ChooseLanguage(false);break;
            case EMemoryNarrativeAction::SelectEnglish:ChooseLanguage(true);break;
            case EMemoryNarrativeAction::OpenLanguageSelection:OpenLanguages(false);break;
            case EMemoryNarrativeAction::Start:StartOpening();break;
            case EMemoryNarrativeAction::Replay:EnterHub();break;
            case EMemoryNarrativeAction::ReplayTrueEnding:
                if(Phase==EMemoryPhase::Hub && View.Mode==EMemoryNarrativeViewMode::Hub && TrueEndingReady())EnterTrueEnding();
                break;
            case EMemoryNarrativeAction::Continue:ResumeProgress();break;
            case EMemoryNarrativeAction::ResetSave:
                View.ConfirmAction=A;View.ConfirmText=Copy(TEXT("重新开始会清空图鉴、天数和章节解锁。"));SetMode(EMemoryNarrativeViewMode::ReturnConfirm);break;
            case EMemoryNarrativeAction::Resume:Resume();break;
            case EMemoryNarrativeAction::EnterNextChapter:
                if(Phase==EMemoryPhase::Results && View.bCanEnterNextChapter)SelectStage(CurrentChapter+1,false);
                break;
            case EMemoryNarrativeAction::Restart:RequestAbandon();break;
            case EMemoryNarrativeAction::Abandon:RequestAbandon();break;
            case EMemoryNarrativeAction::Unstuck:Unstuck();break;
            case EMemoryNarrativeAction::Settings:OpenSettings();break;
            case EMemoryNarrativeAction::OpenPauseMenu:OpenPauseMenuFromSettings();break;
            case EMemoryNarrativeAction::OpenMainCredits:SetMode(EMemoryNarrativeViewMode::MainCredits);break;
            case EMemoryNarrativeAction::OpenGameplayGuide:OpenGameplayGuide();break;
            case EMemoryNarrativeAction::CloseGameplayGuide:CloseGameplayGuide();break;
            case EMemoryNarrativeAction::ConfirmEraAlbum:
                if(Phase==EMemoryPhase::Hub && View.Mode==EMemoryNarrativeViewMode::EraAlbum && View.bEraAlbumChoices)
                    EnterEraFromAttic(View.EraAlbumStage);
                break;
            case EMemoryNarrativeAction::CloseEraAlbum:
                if(Phase==EMemoryPhase::Hub && View.Mode==EMemoryNarrativeViewMode::EraAlbum && View.bEraAlbumChoices)Resume();
                break;
            case EMemoryNarrativeAction::PreviewNormalEnding:
            case EMemoryNarrativeAction::PreviewTrueEnding:
                if(View.Mode==EMemoryNarrativeViewMode::EndingPreview)
                    CompleteErasForEnding(A==EMemoryNarrativeAction::PreviewTrueEnding);
                break;
            case EMemoryNarrativeAction::CloseEndingPreview:ToggleEndingPreview();break;
            case EMemoryNarrativeAction::Back:
                if(View.Mode==EMemoryNarrativeViewMode::MainCredits)SetMode(EMemoryNarrativeViewMode::Menu);
                else if(View.Mode==EMemoryNarrativeViewMode::Journal)CloseJournal();
                else if(View.Mode==EMemoryNarrativeViewMode::Settings)CloseSettings();
                break;
            case EMemoryNarrativeAction::ToggleSubtitles:View.bSubtitles=!View.bSubtitles;SaveSettings();break;
            case EMemoryNarrativeAction::SetEasy:
            case EMemoryNarrativeAction::SetNormal:
            case EMemoryNarrativeAction::SetHard:
                View.Difficulty=static_cast<int32>(A)-static_cast<int32>(EMemoryNarrativeAction::SetEasy);
                SaveSettings();break;
            case EMemoryNarrativeAction::ToggleStoryMode:View.bStoryMode=!View.bStoryMode;SaveSettings();ApplyDay();break;
            case EMemoryNarrativeAction::ToggleSoundVisualization:View.bSoundVisualization=!View.bSoundVisualization;SaveSettings();break;
            case EMemoryNarrativeAction::CycleBob:View.BobStrength=View.BobStrength<.01f?.35f:View.BobStrength<.7f?1.f:0.f;ApplySettings();SaveSettings();break;
            case EMemoryNarrativeAction::OpenJournal:OpenJournal(false);break;
            case EMemoryNarrativeAction::OpenPocket:OpenJournal(true);break;
            case EMemoryNarrativeAction::OpenChildhoodJournal:OpenJournal(false,1);break;
            case EMemoryNarrativeAction::OpenYouthJournal:OpenJournal(false,2);break;
            case EMemoryNarrativeAction::OpenLaterLifeJournal:OpenJournal(false,3);break;
            case EMemoryNarrativeAction::ContinueCalendar:StartChapter(CurrentChapter);break;
            case EMemoryNarrativeAction::RevealDetail:RevealDetail();break;
            case EMemoryNarrativeAction::CloseInspect:CloseInspect();break;
            case EMemoryNarrativeAction::ReturnHub:
                if(Phase==EMemoryPhase::Results)AfterResults();
                else if(Phase==EMemoryPhase::Hub){CurrentChapter=0;Resume();}
                else EnterHub();
                break;
            case EMemoryNarrativeAction::ReturnMain:
                if(Phase==EMemoryPhase::Exploring || Phase==EMemoryPhase::Tutorial){View.ConfirmAction=A;View.ConfirmText=Copy(TEXT("返回主菜单会放弃本局口袋中的物品。"));SetMode(EMemoryNarrativeViewMode::ReturnConfirm);}
                else {ResetRun();ShowMenu();}
                break;
            case EMemoryNarrativeAction::ConfirmReturn:
                if(View.ConfirmAction==EMemoryNarrativeAction::ResetSave)StartOpening();
                else if(View.ConfirmAction==EMemoryNarrativeAction::Abandon)FinishRun(false);
                else {ResetRun();ShowMenu();}
                break;
            case EMemoryNarrativeAction::Cancel:SetMode(bPaused?EMemoryNarrativeViewMode::Pause:EMemoryNarrativeViewMode::Menu);break;
            case EMemoryNarrativeAction::SaveAndQuit:
                if(!Persist())
                {
                    FMessageDialog::Open(EAppMsgType::Ok,MemoryLocalization::Text(TEXT("保存失败，请检查存档目录后重试。")));
                    break;
                }
                SaveSettings();
                [[fallthrough]];
            case EMemoryNarrativeAction::Quit:
#if WITH_EDITOR
                if(World.WorldType==EWorldType::PIE && GEditor){GEditor->RequestEndPlayMap();break;}
#endif
                UKismetSystemLibrary::QuitGame(&World,Player.Get(),EQuitPreference::Quit,false);break;
        }
    }
    void Fade(float To,float Duration,TFunction<void()> Done={})
    {FadeFrom=View.Fade;FadeTo=To;FadeElapsed=0;FadeDuration=bValidate?.05f:Duration;AfterFade=MoveTemp(Done);}
    void TickFade(float Dt)
    {
        if(FadeDuration<=0)return;
        FadeElapsed+=Dt;View.Fade=FMath::InterpEaseInOut(FadeFrom,FadeTo,FMath::Clamp(FadeElapsed/FadeDuration,0.f,1.f),2.f);
        if(FadeElapsed>=FadeDuration){FadeDuration=0;auto Done=MoveTemp(AfterFade);if(Done)Done();}
    }
    void RunSlides(TArray<FMemorySlide> Content,TFunction<void()> Done,bool Ending=false)
    {Slides=MoveTemp(Content);AfterSlides=MoveTemp(Done);View.Fade=0;View.bShowEndingActions=false;SetMode(Ending?EMemoryNarrativeViewMode::Ending:EMemoryNarrativeViewMode::Story);BeginSlide(0);}
    void BeginSlide(int32 Index)
    {
        const FSlateBrush* PreviousImage=View.StoryImage;
        const float PreviousImageOpacity=View.StoryImageOpacity;
        const bool bPreviousAlbum=View.StoryAlbumBackdrop!=nullptr;
        SlideIndex=Index;SlideElapsed=0;Stop(Voice);
        View.bEndingLyricsOnly=Slides.IsValidIndex(Index) && Slides[Index].bLyricsOnly;
        if(!Slides.IsValidIndex(Index)){SlideIndex=INDEX_NONE;Slides.Reset();auto Done=MoveTemp(AfterSlides);if(Done)Done();return;}
        auto& S=Slides[Index];View.Chapter=S.Heading;View.ChapterSubtitle=S.Title;
        View.StoryText=!S.bVoiceSubtitle || View.bSubtitles || !Sound(S.Voice)?S.Text:FText::GetEmpty();
        View.bStoryFamilyPhoto=S.bFamilyPhoto && CompleteFamily.IsValid();
        View.bStoryMedicalRecord=S.bMedicalRecord && MedicalRecord.IsValid();
        View.StoryImage=View.bStoryFamilyPhoto?&CompleteFamilyBrush:
            View.bStoryMedicalRecord?&MedicalRecordBrush:S.bAlbum && Album.IsValid()?&AlbumBrush:nullptr;
        View.StoryAlbumBackdrop=S.bFamilyAlbum && EndingAlbum.IsValid()?&EndingAlbumBrush:nullptr;
        View.StoryOpacity=0;
        const bool bSameEndingImage=!bPreviousAlbum && View.StoryImage && View.StoryImage==PreviousImage && (S.bFamilyPhoto || S.bMedicalRecord);
        View.StoryImageOpacity=bSameEndingImage?PreviousImageOpacity:0.f;
        View.StoryAlbumOpacity=0.f;
        for(float& Opacity:View.StoryAlbumPhotoOpacity)Opacity=0.f;
        if(auto* Wave=Sound(S.Voice)){S.Seconds=Wave->GetDuration()+.6f;if(!bValidate)Voice=Play(S.Voice,View.Effects);}
    }
    void UpdateEndingLyrics(float Clock)
    {
        constexpr float Crossfade=.42f;
        for(auto& Layer:View.EndingLyrics)Layer.Opacity=0.f;
        for(int32 Index=0;Index<UE_ARRAY_COUNT(TrueEndingLyrics);++Index)
        {
            const auto& Lyric=TrueEndingLyrics[Index];
            const bool bLast=Index+1==UE_ARRAY_COUNT(TrueEndingLyrics);
            const float End=bLast?TrueEndingLyricsEnd:TrueEndingLyrics[Index+1].Start+Crossfade;
            if(Clock<Lyric.Start || Clock>=End)continue;
            auto& Layer=View.EndingLyrics[Index%2];
            if(Layer.Cue!=Index)
            {
                Layer.Cue=Index;
                Layer.English=FText::FromString(Lyric.English);
                Layer.Chinese=FText::FromString(Lyric.Chinese);
            }
            const float In=FMath::SmoothStep(0.f,1.f,FMath::Clamp((Clock-Lyric.Start)/Crossfade,0.f,1.f));
            const float Out=FMath::SmoothStep(0.f,1.f,FMath::Clamp((End-Clock)/Crossfade,0.f,1.f));
            Layer.Opacity=In*Out;
        }
    }
    void TickSlides(float Dt)
    {
        if(TrueEndingClock>=0.f)
        {
            TrueEndingClock+=Dt;
            if(View.bEndingLyricsOnly && bEndingTrackFinished)
            {
                BeginSlide(Slides.Num());
                return;
            }
            const float LyricClock=TrueEndingAudioClock>=0.f?TrueEndingAudioClock:TrueEndingClock;
            UpdateEndingLyrics(LyricClock);
        }
        if(!Slides.IsValidIndex(SlideIndex))return;
        const bool bCaptureEnding=bEndingValidate && FParse::Param(FCommandLine::Get(),TEXT("MemoryNarrativeCapture"));
        const float Duration=bValidate && !bCaptureEnding?.12f:Slides[SlideIndex].Seconds;
        SlideElapsed+=Dt;
        const bool bTrueEnding=TrueEndingClock>=0.f;
        const float Ramp=FMath::Min(bTrueEnding?.65f*EndingVisualTimeScale:.45f,Duration*.2f);
        const float FadeIn=FMath::SmoothStep(0.f,1.f,FMath::Clamp(SlideElapsed/Ramp,0.f,1.f));
        const float FadeOut=FMath::SmoothStep(0.f,1.f,FMath::Clamp((Duration-SlideElapsed)/Ramp,0.f,1.f));
        View.StoryOpacity=FMath::Min(FadeIn,FadeOut);
        const FMemorySlide& Slide=Slides[SlideIndex];
        if(Slide.bLyricsOnly)
            View.CenterLyricOpacity=FMath::SmoothStep(0.f,1.f,FMath::Clamp(SlideElapsed/.85f,0.f,1.f));
        const FMemorySlide* Next=Slides.IsValidIndex(SlideIndex+1)?&Slides[SlideIndex+1]:nullptr;
        if(Slide.bFamilyPhoto)View.StoryImageOpacity=FMath::Max(View.StoryImageOpacity,FadeIn);
        else if(Slide.bMedicalRecord)
        {
            View.StoryImageOpacity=FMath::Max(View.StoryImageOpacity,FadeIn);
            if(!Next || !Next->bMedicalRecord)View.StoryImageOpacity=FMath::Min(View.StoryImageOpacity,FadeOut);
        }
        else View.StoryImageOpacity=View.StoryOpacity;
        if(Slide.bFamilyAlbum)
        {
            const float Clock=FMath::Min(EndingAlbumSeconds,SlideElapsed*EndingAlbumSeconds/Duration);
            const auto Ease=[Clock](float Start,float End)
            {
                return FMath::SmoothStep(0.f,1.f,FMath::Clamp((Clock-Start)/(End-Start),0.f,1.f));
            };
            const float FirstPair=1.f-Ease(4.15f,5.35f);
            View.StoryAlbumOpacity=Ease(0.f,.85f)*(1.f-Ease(EndingAlbumFadeOutStart,EndingAlbumSeconds));
            View.StoryAlbumPhotoOpacity[0]=Ease(0.f,1.4f)*FirstPair;
            View.StoryAlbumPhotoOpacity[1]=Ease(2.f,3.4f)*FirstPair;
            View.StoryAlbumPhotoOpacity[2]=Ease(EndingSecondLineStart,EndingOldPhotoFadeEnd);
            View.StoryAlbumPhotoOpacity[3]=Ease(EndingFamilyPhotoFadeStart,EndingFamilyPhotoFadeEnd);
            if(Clock<EndingFirstLineSeconds)
            {
                View.StoryText=Slide.Text;
                View.StoryOpacity=Ease(0.f,.65f)*(1.f-Ease(EndingFirstLineSeconds-.5f,EndingFirstLineSeconds));
            }
            else if(Clock<EndingSecondLineStart)
            {
                View.StoryText=FText::GetEmpty();
                View.StoryOpacity=0.f;
            }
            else if(Clock<EndingHomeStart)
            {
                View.StoryText=FText::FromString(MemoryLocalization::IsEnglish()?TEXT("But when I see you, I feel like..."):TEXT("可一看见你们，我就觉得"));
                View.StoryOpacity=Ease(EndingSecondLineStart,EndingSecondLineStart+EndingLineFade);
            }
            else
            {
                View.StoryText=FText::FromString(MemoryLocalization::IsEnglish()?TEXT("I am home."):TEXT("我到家了。"));
                View.StoryOpacity=Ease(EndingHomeStart,EndingHomeStart+EndingLineFade);
            }
        }
        else if(Slide.bFamilyPhoto && !Slide.Title.IsEmpty())
        {
            View.StoryImageOpacity=FMath::Min(View.StoryImageOpacity,FadeOut);
        }
        if(SlideElapsed>=Duration)
        {
            // The audio device has its own clock. Keep the final black slide until
            // the actual track finishes, including when the game clock runs ahead.
            if(Slide.bLyricsOnly && TrueEndingSong.IsValid() && TrueEndingSong->IsPlaying())return;
            const float Remainder=SlideElapsed-Duration;
            BeginSlide(SlideIndex+1);
            if (bTrueEnding && Slides.IsValidIndex(SlideIndex)) SlideElapsed=Remainder;
        }
    }
    void ShowPlay(bool bFadeIn=true)
    {
        View.Target=Phase==EMemoryPhase::Exploring?MemoriesToCompleteChapter:0;
        View.Memories=Inventory()?Inventory()->GetTotalCount():0;View.ContextText=FText::GetEmpty();View.KeyText=FText::GetEmpty();View.AlertText=FText::GetEmpty();View.Threat=0;
        View.bReticle=true;View.StoryImage=nullptr;View.Fade=bFadeIn?1.f:0.f;
        SetMode(EMemoryNarrativeViewMode::Play);
        if(bFadeIn)Fade(0,.85f);
    }
    AMemoryFragment* SpawnItem(const FMemoryItemDefinition& Item,FVector Position,AActor* Room=nullptr)
    {
        UClass* Class=Spawner.IsValid() && Spawner->FragmentClass?Spawner->FragmentClass.Get():AMemoryFragment::StaticClass();
        FTransform Transform(FRotator::ZeroRotator,Position);
        auto* Fragment=World.SpawnActorDeferred<AMemoryFragment>(Class,Transform,Room,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if(!Fragment)return nullptr;
        if(!Fragment->ConfigureNarrativeItem(Item)){Fragment->Destroy();return nullptr;}
        Fragment->SourceRoom=Room;
        UGameplayStatics::FinishSpawningActor(Fragment,Transform);
        if(CurrentChapter>0)Fragment->EnableRoomPickupRotation();
        Fragment->SetNarrativeDay(CurrentChapter>0?Today:-1);
        return Fragment;
    }
    void EnterTutorial()
    {
        if(!Storage.Build(&World,true)){ShowMenu();return;}
        Phase=EMemoryPhase::Tutorial;CurrentChapter=0;TutorialCount=0;
        Storage.SetNormalEnding(false);Storage.SetTrueEndingScene(false);Storage.SetFamilyReunion(false);Storage.SetChestOpen(false);
        MovePawn(Storage.GetSpawnLocation(),Storage.GetSpawnRotation());
        View.Chapter=Copy(TEXT("序章"));View.ChapterSubtitle=Copy(TEXT("箱子里的旧物"));
        const FVector Locations[]={FVector(-135,-46,80002),FVector(-375,-86,80112),FVector(103,45,80002)};
        TArray<AMemoryFragment*> Lessons;
        for(int32 I=0;I<3;++I)
        {
            AMemoryFragment* Fragment=nullptr;
            if(const auto* Definition=FindTutorialItem(TutorialItemIds[I]))
            {
                FMemoryItemDefinition Item=*Definition;Item.bIsKeyMemory=I==1;Item.bHidden=false;
                Fragment=SpawnItem(Item,Locations[I]);if(Fragment)TutorialActors.Add(Fragment);
            }
            Lessons.Add(Fragment);
        }
        Tutorial.Build(&World,Spawner.IsValid()?Spawner->CompanionClass:TSubclassOf<ATuanziCompanion>(),
            Spawner.IsValid()?Spawner->ShadowClass:TSubclassOf<AForgettingShadow>(),Lessons);
        for(auto Actor:Tutorial.GetActors())TutorialActors.Add(Actor);
        ShowPlay();View.KeyText=Tutorial.GetHint();KeyRemaining=3;
        LastSafe=Storage.GetSpawnLocation();LastSafeRotation=Storage.GetSpawnRotation();
    }
    int32 MainCollectionCount()const
    {
        int32 Count=0;
        for(const auto& Item:FMemoryItemLibrary::GetItems())Count+=Progress->Collection.Contains(Item.ItemID);
        return Count;
    }
    bool CompletedEveryEra()const
    {
        return Progress->StageRuns.Num()==3 &&
            Progress->StageRuns[0]>0 && Progress->StageRuns[1]>0 && Progress->StageRuns[2]>0;
    }
    bool TrueEndingReady()const
    {
        if((!Progress->bNormalEnding && !Progress->bTrueEnding) || MainCollectionCount()<3*MemoriesPerStage)return false;
        int32 OwnedByEra[3]={};
        for(const auto& Item:FMemoryItemLibrary::GetItems())
            if(Item.Stage>=1 && Item.Stage<=3 && OwnsItem(Item.ItemID))++OwnedByEra[Item.Stage-1];
        return OwnedByEra[0]>=MemoriesPerStage && OwnedByEra[1]>=MemoriesPerStage && OwnedByEra[2]>=MemoriesPerStage;
    }
    bool IsHeld(FName ID)const{return Held.ContainsByPredicate([ID](const FCollectedPlacement& Entry){return Entry.Item.ItemID==ID;});}
    FMemoryNarrativeItemView ItemView(const FMemoryItemDefinition& Item)const
    {
        FMemoryNarrativeItemView Out;Out.Id=Item.ItemID;Out.Name=Item.ItemName;Out.Stage=Item.Stage;
        Out.bOwned=OwnsItem(Item.ItemID);Out.bHeld=IsHeld(Item.ItemID);
        Out.bKey=Item.bIsKeyMemory;Out.bHidden=Item.bHidden;Out.bUnlocked=true;
        if(Out.bOwned || Out.bHeld || Out.bUnlocked)
            if(auto* Inv=Inventory())Out.Image=Inv->GetNarrativeItemImage(Item.ItemID,Item.Mesh.Get(),Item.DisplayRotation,!Out.bOwned&&!Out.bHeld,&Out.BookIcon);
        Out.bDetailFound=Progress->Details.Contains(Item.ItemID)||PendingDetails.Contains(Item.ItemID);
        Out.bNew=!Out.bOwned && Out.bHeld;Out.PickupLine=Item.PickupLine;Out.DetailLine=Item.DetailLine;
        Out.Hint=Item.bIsKeyMemory?Copy(TEXT("重要的记忆，需要慢慢回想。")):Copy(TEXT("一件家中熟悉的旧物。"));
        if(Progress->bTrueEnding && Item.Stage==3)Out.Hint=Copy(TEXT("女儿的批注    妈，认不出名字的时候，我会陪你再看一遍。"));
        return Out;
    }
    void RefreshHeldImages()
    {
        View.HeldImages.Reset(Held.Num());
        auto* Inv = Inventory();
        for (const FCollectedPlacement& Entry : Held)
        {
            const auto& Item = Entry.Item;
            View.HeldImages.Add(Inv ? Inv->GetNarrativeItemImage(Item.ItemID, Item.Mesh.Get(), Item.DisplayRotation) : nullptr);
        }
    }
    void RefreshJournal()
    {
        View.Items.Reset();
        if(Phase==EMemoryPhase::Tutorial)
        {
            for(const auto& Entry:Held)View.Items.Add(ItemView(Entry.Item));
            return;
        }
        View.StageOwned={0,0,0};View.StageKeys={0,0,0};View.StageUnlocked={Progress->StageRuns[0]>0,Progress->UnlockedStage>=2,Progress->UnlockedStage>=3};
        View.StageTotals={0,0,0};View.TotalAvailable=0;View.TotalOwned=0;
        for(const auto& Item:FMemoryItemLibrary::GetItems())
        {
            const int32 StageIndex=Item.Stage-1;
            if(!View.StageTotals.IsValidIndex(StageIndex))continue;
            ++View.StageTotals[StageIndex];++View.TotalAvailable;
            if(OwnsItem(Item.ItemID))
            {
                ++View.StageOwned[StageIndex];++View.TotalOwned;
                if(Item.bIsKeyMemory)++View.StageKeys[StageIndex];
            }
            View.Items.Add(ItemView(Item));
        }
        View.bCollectionComplete=Progress->bTrueEnding && View.TotalOwned==View.TotalAvailable;
        View.bCanReplayTrueEnding=TrueEndingReady();
        View.Day=Progress->bTrueEnding?0:Progress->Day;
        Storage.UpdateHubPresentation(Progress->UnlockedStage,View.StageKeys);
    }
    void ShowDialogue(const TCHAR* Line,float Seconds)
    {
        View.KeyText=Copy(Line);View.KeyOpacity=0.f;KeyRemaining=Seconds;DialogueFadeIn=.50f;
    }
    bool OpenGameplayGuide()
    {
        if(View.Mode!=EMemoryNarrativeViewMode::Menu)return false;
        SetMode(EMemoryNarrativeViewMode::GameplayGuide);
        return true;
    }
    void CloseGameplayGuide()
    {
        if(View.Mode==EMemoryNarrativeViewMode::GameplayGuide)SetMode(EMemoryNarrativeViewMode::Menu);
    }
    void StartOpening()
    {
        TStrongObjectPtr<UMemoryProgress> Previous(Progress.Get());
        Progress.Reset(NewObject<UMemoryProgress>());
        if(!Persist())
        {
            Progress.Reset(Previous.Get());
            FMessageDialog::Open(EAppMsgType::Ok,MemoryLocalization::Text(TEXT("保存失败，请检查存档目录后重试。")));
            return;
        }
        bShownSeesawHint=false;
        BeginOpeningStory();
    }
    void BeginOpeningStory()
    {
        SetPaused(false);
        RunSlides({{{},{},Copy(TEXT("我记得，我在找一样东西")),3.f},
            {{},{},Copy(TEXT("很重要的东西")),2.7f},
            {{},{},Copy(TEXT("会在这里吗？")),2.9f}},[this]{EnterHub();});
    }
    void EnterHub(bool bFadeIn=true)
    {
        SetPaused(false);ResetRun();CurrentChapter=0;Phase=EMemoryPhase::Hub;
        if(!Storage.Build(&World)){ShowMenu();return;}
        Progress->bTutorialComplete=true;
        Storage.SetNormalEnding(false);Storage.SetTrueEndingScene(false);Storage.SetFamilyReunion(false);Storage.SetChestOpen(false);
        MovePawn(Storage.GetSpawnLocation(),Storage.GetSpawnRotation());
        if(!Ambience.IsValid())Ambience=Play(EMemorySound::Ambience,.90f*View.Effects);
        View.bAbandoned=false;View.bPocketView=false;View.Fade=0;RefreshJournal();Persist();ShowPlay(bFadeIn);
        bPendingAtticAlbumHint=!Progress->SeenHints.Contains(TEXT("AtticIntroduction"));
        UE_LOG(LogTemp,Display,TEXT("V13_HUB day=%d unlocked=%d collection=%d"),Progress->Day,Progress->UnlockedStage,View.TotalOwned);
    }
    void OpenJournal(bool Pocket,int32 Stage=0)
    {
        CancelRecall();JournalParent=View.Mode;View.bPocketView=Pocket;
        if(Stage>0)View.JournalStage=Stage;
        if(Phase==EMemoryPhase::Exploring || Phase==EMemoryPhase::Tutorial)SetPaused(true);
        RefreshJournal();SetMode(EMemoryNarrativeViewMode::Journal);
    }
    void CloseJournal()
    {
        if(JournalParent==EMemoryNarrativeViewMode::Play){SetPaused(false);SetMode(EMemoryNarrativeViewMode::Play);}
        else SetMode(JournalParent);
    }
    void Inspect(FName ID)
    {
        const auto* Item=Phase==EMemoryPhase::Tutorial?FindTutorialItem(ID):FMemoryItemLibrary::FindByID(ID);
        if(!Item || (!OwnsItem(ID) && !IsHeld(ID)))return;
        const bool bFromJournal = View.Mode == EMemoryNarrativeViewMode::Journal;
        if (!bFromJournal && !Item->IsUsable()) return;
        InspectParent=View.Mode;
        bPausedBeforeInspect=bPaused;
        View.bInspectFromJournal=bFromJournal;
        View.SelectedItem=ID;
        View.bShowDetail=Progress->Details.Contains(ID)||PendingDetails.Contains(ID);
        SetPaused(true);
        if (bFromJournal && !View.bShowDetail) RevealDetail();
        else RefreshJournal();
        InspectElapsed=0;
        if(auto* Inv=Inventory())
        {
            auto* PhotoMaterial=LoadObject<UMaterialInterface>(nullptr,
                TEXT("/Game/UI/LM_UI/Inspect/M_Inspect_PhotoPreview.M_Inspect_PhotoPreview"),nullptr,LOAD_NoWarn);
            if(PhotoMaterial)InspectionMaterial.Reset(UMaterialInstanceDynamic::Create(PhotoMaterial,Inv));
            auto* Texture=Inv->SetInspectionModel(Item->Mesh.Get(),{},Item->DisplayRotation,InspectionMaterial.IsValid());
            if(Texture)
            {
                if(InspectionMaterial.IsValid())InspectionMaterial->SetTextureParameterValue(TEXT("IconTexture"),Texture);
                InspectionBrush.SetResourceObject(InspectionMaterial.IsValid()?static_cast<UObject*>(InspectionMaterial.Get()):Texture);
                InspectionBrush.ImageSize=FVector2D(768,768);
                InspectionBrush.DrawAs=ESlateBrushDrawType::Image;
                View.InspectionImage=&InspectionBrush;
            }
        }
        SetMode(EMemoryNarrativeViewMode::Inspect);
    }
    void RevealDetail()
    {
        if(View.SelectedItem.IsNone())return;
        View.bShowDetail=true;PendingDetails.Add(View.SelectedItem);
        if(OwnsItem(View.SelectedItem)){Progress->Details.Add(View.SelectedItem);Persist();}
        RefreshJournal();
    }
    bool OwnsItem(FName ID)const
    {
        return Progress->Collection.Contains(ID);
    }
    void CloseInspect()
    {
        if(Phase==EMemoryPhase::Tutorial)Tutorial.NotifyInspectionClosed();
        if(Inventory())Inventory()->EndInspection();
        View.InspectionImage=nullptr;
        InspectionBrush.SetResourceObject(nullptr);
        InspectionMaterial.Reset();
        View.bInspectFromJournal=false;
        SetPaused(bPausedBeforeInspect);
        SetMode(InspectParent);
        if(InspectParent!=EMemoryNarrativeViewMode::Play)return;
        BeginCompletion();
    }
    void SetEraAlbum(int32 Stage,bool bChoices)
    {
        View.EraAlbumStage=Stage;
        View.bEraAlbumChoices=bChoices;
        View.StoryAlbumBackdrop=EndingAlbum.IsValid()?&EndingAlbumBrush:&AlbumBrush;
        View.StoryAlbumOpacity=View.StoryImageOpacity=bChoices?1.f:0.f;
        View.StoryOpacity=0.f;
        View.StoryText=FText::GetEmpty();
        View.Fade=0.f;
        EraAlbumElapsed=0.f;
        SetMode(EMemoryNarrativeViewMode::EraAlbum);
    }
    void EnterEraFromAttic(int32 Stage)
    {
        SetMode(EMemoryNarrativeViewMode::AlbumOpening);
        Fade(1.f,1.25f,[this,Stage]{SelectStage(Stage,false);});
    }
    void TickEraAlbum(float Dt)
    {
        const auto Lines=EraAlbumLines(View.EraAlbumStage);
        constexpr float CaptionStart=1.45f,FadeOut=1.f;
        float End=CaptionStart;
        for(const auto& Line:Lines)End+=Line.Seconds;
        EraAlbumElapsed+=bValidate?Dt*20.f:Dt;
        const float Time=EraAlbumElapsed;
        const auto Ease=[Time](float Start,float Finish){return FMath::SmoothStep(Start,Finish,Time);};
        const float Exit=1.f-Ease(End,End+FadeOut);
        View.StoryAlbumOpacity=Ease(0.f,.9f)*Exit;
        View.StoryImageOpacity=Ease(.85f,2.2f)*Exit;
        View.StoryOpacity=0.f;
        View.StoryText=FText::GetEmpty();
        float Start=CaptionStart;
        for(const auto& Line:Lines)
        {
            if(Time>=Start && Time<Start+Line.Seconds && Line.Text)
            {
                View.StoryText=Copy(Line.Text);
                View.StoryOpacity=Ease(Start,Start+.5f)*(1.f-Ease(Start+Line.Seconds-.5f,Start+Line.Seconds));
                break;
            }
            Start+=Line.Seconds;
        }
        if(Time<End+FadeOut)return;
        const int32 Stage=View.EraAlbumStage;
        Progress->SeenHints.Remove(PendingEraAlbum(Stage));
        Persist();
        if(Stage<3)SelectStage(Stage+1,false);
        else ResumeProgress();
    }
    void SelectStage(int32 Stage,bool bShowCalendar=true)
    {
        if(Stage<1 || Stage>Progress->UnlockedStage)return;
        CurrentChapter=Stage;Today=FMath::RandRange(0,5);
        if(!bShowCalendar){StartChapter(Stage);return;}
        constexpr const TCHAR* Text[]={TEXT("清醒的一天\n今天天气很好。"),TEXT("起雾的一天\n外面什么都看不清。"),TEXT("下雨的一天\n雨声很吵。"),
            TEXT("黄昏\n天又黑了。"),TEXT("团子犯懒\n团子一直在睡觉。"),TEXT("团子很黏人\n团子一直跟着我。")};
        View.TodayText=Copy(Text[Today]);View.Day=Progress->bTrueEnding?0:Progress->Day;SetMode(EMemoryNarrativeViewMode::Calendar);
    }
    void DrawRunItems()
    {
        RunItems.Reset();RunDrawIndex=0;
        for(const auto& Item:FMemoryItemLibrary::GetItems())
            if(Item.Stage==CurrentChapter && Item.IsUsable())RunItems.Add(Item);
        FRandomStream Random(FMath::Rand());
        for(int32 I=RunItems.Num()-1;I>0;--I)RunItems.Swap(I,Random.RandRange(0,I));
    }
    void StartChapter(int32 Stage)
    {
        SetPaused(false);ResetRun();CurrentChapter=Stage;Phase=EMemoryPhase::StartingChapter;GenerationAttempts=0;
        ChapterDifficulty=View.Difficulty;
        bUseChapterFallback=false;
#if !UE_BUILD_SHIPPING
        bUseChapterFallback=bChapterAccessValidate && FParse::Param(FCommandLine::Get(),TEXT("MemoryAccessUseFallback"));
#endif
        bResultsCommitted=false;DrawRunItems();
        bPendingChapterArrival=Progress->StageRuns[Stage-1]==0 && !Progress->SeenHints.Contains(ChapterArrivalHints[Stage-1]);
        View.Fade=0;
        SetMode(EMemoryNarrativeViewMode::ChapterLoading);
        GenerateChapter();
    }
    void GenerateChapter()
    {
        SceneWait=0;GenerationStarted=World.GetTimeSeconds();PopulationStartedAt=0.;
        if(RunItems.Num()<MemoriesPerStage){GenerationError(TEXT("可达物品未生成完整"));return;}
        if(!Catalog.IsValid() || !Generator.IsValid() || !Spawner.IsValid()){GenerationError(TEXT("房间目录或生成资产缺失"));return;}
        int32 Seed=FMath::Rand();FParse::Value(FCommandLine::Get(),TEXT("MemoryNarrativeSeed="),Seed);
        const int32 Targets[]={11,9,9};
        ChapterPCG=UMemoryChapterPCGSetup::StartChapterPCG(Generator.Get(),Catalog.Get(),CurrentChapter,Targets[CurrentChapter-1],Seed+GenerationAttempts,bUseChapterFallback);
        if(!ChapterPCG.IsValid())GenerationError(TEXT("PCG 房间生成未能启动"));
    }
    void BuildRecallSky()
    {
        if(RecallSky.IsValid())return;
        auto* Material=LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/SYXcomponent/Narrative/Atmosphere/M_RecallDuskSky.M_RecallDuskSky"),nullptr,LOAD_NoWarn);
        auto* Sphere=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
        if(!Material || !Sphere)return;
        auto* Sky=World.SpawnActor<AStaticMeshActor>(DungeonEntry,FRotator::ZeroRotator);
        if(!Sky)return;
        auto* Mesh=Sky->GetStaticMeshComponent();
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetStaticMesh(Sphere);
        Mesh->SetMaterial(0,Material);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCastShadow(false);
        Mesh->SetReceivesDecals(false);
        Sky->SetActorScale3D(FVector(1200.));
        RecallSky=Sky;
        UE_LOG(LogTemp,Display,TEXT("SYX_RECALL_SKY stage=%d"),CurrentChapter);
    }
    void ApplyDay()
    {
        const bool InChapter=CurrentChapter>=1 && CurrentChapter<=3 && Phase==EMemoryPhase::Exploring;
        if(auto* Inv=Inventory())Inv->bUseWoodFootsteps=!InChapter;
        if(DayFog.IsValid()){DayFog->Destroy();DayFog.Reset();}
        if(auto* Inv=Inventory();Inv && Inv->FirstPersonCamera)
        {
            auto& PP=Inv->FirstPersonCamera->PostProcessSettings;
            PP.bOverride_SceneColorTint=InChapter;
            PP.SceneColorTint=CurrentChapter==3?FLinearColor(1.f,.84f,.68f):FLinearColor(1.f,.88f,.76f);
            PP.bOverride_AutoExposureBias=InChapter;
            PP.AutoExposureBias=Today==3?-.30f:-.08f;
            PP.bOverride_BloomIntensity=InChapter;
            PP.BloomIntensity=.52f;
            if(RecallFilter.IsValid())PP.RemoveBlendable(RecallFilter.Get());
            if(InChapter)
            {
                const TCHAR* Paths[]={
                    TEXT("/Game/SYXcomponent/Narrative/Atmosphere/M_RecallSoftFocus.M_RecallSoftFocus"),
                    TEXT("/Game/SYXcomponent/Narrative/Atmosphere/M_RecallYouth.M_RecallYouth"),
                    TEXT("/Game/SYXcomponent/Narrative/Atmosphere/M_RecallLaterLife.M_RecallLaterLife")};
                RecallFilter.Reset(LoadObject<UMaterialInterface>(nullptr,Paths[CurrentChapter-1],nullptr,LOAD_NoWarn));
                if(RecallFilter.IsValid())PP.AddBlendable(RecallFilter.Get(),1.f);
            }
            PP.bOverride_LocalExposureHighlightContrastScale=InChapter;
            PP.LocalExposureHighlightContrastScale=.72f;
            PP.bOverride_LocalExposureShadowContrastScale=InChapter;
            PP.LocalExposureShadowContrastScale=.72f;
            PP.bOverride_VignetteIntensity=InChapter;
            PP.VignetteIntensity=CurrentChapter==3?.25f:.08f;
        }
        if(!InChapter || !Spawner.IsValid())return;
        Spawner->bStoryMode=View.bStoryMode;
        BuildRecallSky();
        DayFog=World.SpawnActor<AExponentialHeightFog>(FVector(DungeonEntry.X,DungeonEntry.Y,DungeonEntry.Z+230.),FRotator::ZeroRotator);
        if(DayFog.IsValid())
        {
            auto* Fog=DayFog->GetComponent();
            Fog->SetFogDensity(Today==1?.032f:.016f);
            Fog->SetFogHeightFalloff(.042f);
            Fog->SetStartDistance(210.f);
            Fog->SetFogMaxOpacity(Today==1?.57f:.38f);
            Fog->SetFogInscatteringColor(FLinearColor(.42f,.27f,.20f));
        }
        UE_LOG(LogTemp,Display,TEXT("SYX_RECALL_LOOK stage=%d soft_focus=%d fog=%d"),CurrentChapter,RecallFilter.IsValid(),DayFog.IsValid());
        if(auto* Cat=Spawner->SpawnedCompanion.Get();IsValid(Cat))
        {
            Cat->MemoryDetectionRadius=20000.f;
            Cat->CallCooldownSeconds=Today==4?60.f:Today==5?15.f:30.f;
            Cat->LeadDistanceScale=Today==5?.65f:1.f;
        }
        for(auto F:Spawner->SpawnedFragments)if(IsValid(F))F->SetNarrativeDay(Today);
        for(AForgettingShadow* S:Spawner->SpawnedRoomShadows)if(IsValid(S))
        {
            S->ConfigureV13Phase(CurrentChapter,BaseRunSpeed,View.bStoryMode);
            if(Today==1)S->DetectionDistance*=.8f;
            if(Today==3)S->DetectionDistance*=1.1f;
        }
        UE_LOG(LogTemp,Display,TEXT("V13_DAY stage=%d modifier=%d cat_cooldown=%.0f"),CurrentChapter,Today,
            IsValid(Spawner->SpawnedCompanion)?Spawner->SpawnedCompanion->CallCooldownSeconds:0.f);
    }
    void TickGeneration()
    {
        if(!ChapterPCG.IsValid())return;
        const int32 PreviousSecond=FMath::FloorToInt(SceneWait);
        SceneWait=World.GetTimeSeconds()-GenerationStarted;
        if(FMath::FloorToInt(SceneWait)/10 != PreviousSecond/10)
            UE_LOG(LogTemp,Display,TEXT("V13_GENERATION_STATUS seconds=%.1f populations=%d generated=%d draw=%d shadows=%d cat=%s player=%s"),
                SceneWait,Spawner->RoomPCGActors.Num(),Spawner->MemoryFragmentsGenerated,RunDrawIndex,Spawner->SpawnedRoomShadows.Num(),
                *GetNameSafe(Spawner->SpawnedCompanion),*Player->GetPawn()->GetActorLocation().ToString());
        if(ChapterPCG->bFailed){GenerationError(*ChapterPCG->FailureReason);return;}
        if(!ChapterPCG->bReady)
            return;
        if(!Spawner->IsActorTickEnabled())
        {
            const auto Transform=ChapterPCG->EntryTransform;
            DungeonEntry=Transform.GetLocation();DungeonRotation=Transform.Rotator();MovePawn(DungeonEntry,DungeonRotation);
            if(CurrentChapter==1)
            {
                for(AActor* Room:ChapterPCG->Rooms)
                {
                    if(!IsValid(Room))continue;
                    FMemoryPlayground Playground;
                    if(Playground.Initialize(*Room))Playgrounds.Add(MoveTemp(Playground));
                }
                if(!Playgrounds.IsEmpty())
                    bPlaygroundRewardPending=RunItems.RemoveAll([](const auto& Item){return Item.ItemID==PlaygroundRewardId;})>0;
            }
            Spawner->NarrativeChapter=CurrentChapter;
            Spawner->NarrativeEntry=DungeonEntry;
            Spawner->NarrativeDay=Today;
            Spawner->NarrativeBaseRunSpeed=BaseRunSpeed;
            Spawner->bStoryMode=View.bStoryMode;
            Spawner->NarrativeLayout=ChapterPCG;
            Spawner->NarrativeRoomTargets.Reset();
            Spawner->NarrativeShadowTargets.Reset();
            TArray<AActor*> ShadowRooms;
            TArray<AActor*> AvailableRooms;
            for(AActor* Room:ChapterPCG->Rooms)
            {
                Spawner->NarrativeRoomTargets.Add(Room,0);
                if(CurrentChapter!=1 || Room!=ChapterPCG->PlayerEntryRoom.Get())ShadowRooms.Add(Room);
                const TArray<FVector>* FixedFloors=ChapterPCG->GetFallbackItemFloors(Room);
                if(!bUseChapterFallback || (FixedFloors && !FixedFloors->IsEmpty()))
                    AvailableRooms.Add(Room);
            }
            ShadowRooms.StableSort([this](const AActor& A,const AActor& B)
            {
                const int32 ACount=ChapterPCG->GetPlayerWalkFloors(&A).Num();
                const int32 BCount=ChapterPCG->GetPlayerWalkFloors(&B).Num();
                if(ACount!=BCount)return ACount>BCount;
                return FVector::DistSquared2D(A.GetActorLocation(),DungeonEntry)>FVector::DistSquared2D(B.GetActorLocation(),DungeonEntry);
            });
            const int32 Shadows=MemoryNarrativeText::ChapterShadowCount(CurrentChapter,ChapterDifficulty);
            if(ShadowRooms.IsEmpty()){GenerationError(TEXT("房间生成未能完成"));return;}
            for(int32 Index=0;Index<Shadows;++Index)
                ++Spawner->NarrativeShadowTargets.FindOrAdd(ShadowRooms[Index%ShadowRooms.Num()]);
            if(bUseChapterFallback)
            {
                // PCG can register actors in a different order on replay. Bind the saved
                // floors to stable item IDs before any room population graph begins.
                AvailableRooms.Sort([](const AActor& A,const AActor& B)
                {
                    const FVector L=A.GetActorLocation(),R=B.GetActorLocation();
                    if(L.X!=R.X)return L.X<R.X;
                    if(L.Y!=R.Y)return L.Y<R.Y;
                    return L.Z<R.Z;
                });
                RunItems.Sort([](const FMemoryItemDefinition& A,const FMemoryItemDefinition& B)
                    {return A.ItemID.LexicalLess(B.ItemID);});
            }
            else
            {
                FRandomStream Distribution(FMath::Rand());
                for(int32 I=AvailableRooms.Num()-1;I>0;--I)AvailableRooms.Swap(I,Distribution.RandRange(0,I));
            }
            int32 Remaining=RunItems.Num();
            while(Remaining>0)
            {
                const int32 Before=Remaining;
                for(AActor* Room:AvailableRooms)
                {
                    int32& Count=Spawner->NarrativeRoomTargets.FindChecked(Room);
                    if(bUseChapterFallback && Count>=ChapterPCG->GetFallbackItemFloors(Room)->Num())continue;
                    if(bUseChapterFallback)FixedRoomItems.FindOrAdd(Room).Add(RunItems.Num()-Remaining);
                    ++Count;
                    if(--Remaining==0)break;
                }
                if(Remaining==Before){GenerationError(TEXT("可拾取物品的物理落点不足"));return;}
            }
            PopulationStartedAt=FPlatformTime::Seconds();
            Spawner->SetActorTickEnabled(true);
            LastSafe=DungeonEntry;LastSafeRotation=DungeonRotation;
        }
        for(auto Population:Spawner->RoomPCGActors)
            if(IsValid(Population) && Population->bSamplingFailed)
            {GenerationError(TEXT("可拾取物品缺少玩家可达的落点"));return;}
        if(Spawner->MemoryFragmentsGenerated==RunItems.Num() && RunDrawIndex==RunItems.Num() &&
            Spawner->SpawnedFragments.Num()==RunItems.Num() && Spawner->HasAllChapterShadows())
        {
            Phase=EMemoryPhase::Exploring;View.Chapter=View.ChapterSubtitle=FText::GetEmpty();
            if(CurrentChapter>1 && Progress->StageRuns[0]>0 && !HasItemSearchReminderUnlocked())
            {
                Progress->SeenHints.Add(ItemSearchReminderUnlocked);
                Persist();
            }
            ApplyDay();Spawner->SetV13GenerationReady(true);
            ShowPlay(false);ApplySettings();
            if(CurrentChapter==1 && bPendingChapterArrival)
            {
                if(auto* Cat=Spawner->SpawnedCompanion.Get())
                {
                    FVector Eye;FRotator ViewRotation;
                    Player->GetPawn()->GetActorEyesViewPoint(Eye,ViewRotation);
                    const FRotator Look=(Cat->GetActorLocation()-Eye).Rotation();
                    Player->SetControlRotation(Look);
                    if(Player->PlayerCameraManager)Player->PlayerCameraManager->UpdateCamera(0.f);
                    ChildhoodOpeningPitch=Look.Pitch;
                    Cat->SetActorTickEnabled(false);
                    BeginChapterArrival();
                }
            }
            UE_LOG(LogTemp,Display,TEXT("V13_RUN_READY stage=%d rooms=%d items=%d shadows=%d coverage=%s"),CurrentChapter,ChapterPCG->Rooms.Num(),
                Spawner->MemoryFragmentsGenerated+int32(bPlaygroundRewardPending),Spawner->SpawnedRoomShadows.Num(),*ChapterPCG->CoverageReport);
            return;
        }
        if(PopulationStartedAt>0. && FPlatformTime::Seconds()-PopulationStartedAt>90.)
            GenerationError(TEXT("房间中的物品或遗忘之影生成超时"));
    }
    void GenerationError(const TCHAR* Reason)
    {
        // FailureReason may belong to the chapter actor that cleanup destroys.
        const FString Detail(Reason);
        UE_LOG(LogTemp,Warning,TEXT("V13_GENERATION_RETRY stage=%d fallback=%d reason=%s"),CurrentChapter,bUseChapterFallback,*Detail);
        ClearPopulation();
        if(!bUseChapterFallback)
        {
            bUseChapterFallback=true;
            ++GenerationAttempts;
            DrawRunItems();
            GenerateChapter();
            return;
        }
        if(bValidate){UE_LOG(LogTemp,Error,TEXT("V13_TEST_FAIL verified layout: %s"),*Detail);FPlatformMisc::RequestExitWithStatus(false,1);return;}
        EnterHub(false);
        if(Phase==EMemoryPhase::Hub)ShowDialogue(MemoryLocalization::IsEnglish()
            ?TEXT("This chapter could not load its room or item data. Your collection is saved.")
            :TEXT("章节房间或物品数据加载失败。已保留你的收藏。"),6.f);
    }
    void ClearPopulation()
    {
        FixedRoomItems.Reset();
        for(auto& Playground:Playgrounds)Playground.StandUp();
        Playgrounds.Reset();FocusedPlayground=nullptr;PlaygroundAction=EMemoryPlaygroundAction::None;
        bPlaygroundRewardPending=false;
        if(Spawner.IsValid()){Spawner->SetActorTickEnabled(false);Spawner->ClearNarrativePopulation();}
        if(ChapterPCG.IsValid()){ChapterPCG->Cleanup();ChapterPCG->Destroy();ChapterPCG.Reset();}
    }
    void BindTrueEndingCompletion()
    {
        bEndingTrackFinished=false;
        TrueEndingSong->OnAudioFinishedNative.AddLambda([this](UAudioComponent* Component)
        {
            if(TrueEndingSong.Get()==Component)bEndingTrackFinished=true;
        });
    }
    void BeginTrueEndingAudio(USoundWave* Song,USoundWave* Meow)
    {
        bExclusiveEndingAudio=true;
        Stop(Music); Stop(Ambience); Stop(Heartbeat); Stop(Voice);
        const FAudioDeviceHandle Device=World.GetAudioDevice();
        if (!Device.IsValid()) return;
        EndingAudioFilter=Device->GetSubsystem<UMemoryEndingAudioSubsystem>();
        if (!EndingAudioFilter.IsValid()) return;
        if (Song && View.Music>0.f)
            TrueEndingSong=UGameplayStatics::CreateSound2D(&World,Song);
        if (Meow && View.Effects>0.f)
            EndingMeow=UGameplayStatics::CreateSound2D(&World,Meow);
        const uint64 SongID=TrueEndingSong.IsValid()?TrueEndingSong->GetAudioComponentID():0;
        const uint64 MeowID=EndingMeow.IsValid()?EndingMeow->GetAudioComponentID():0;
        EndingAudioFilter->BeginEnding(World.GetUniqueID(),SongID,FMath::Clamp(View.Music,0.f,1.f),
            MeowID,.32f*FMath::Clamp(View.Effects,0.f,1.f));
        if (TrueEndingSong.IsValid())
        {
            TrueEndingSong->OnAudioPlaybackPercentNative.AddLambda(
                [this](const UAudioComponent* Component,const USoundWave* Wave,float Percent)
                {
                    if (TrueEndingSong.Get()==Component && Wave)
                        TrueEndingAudioClock=Percent*Wave->GetDuration();
                });
            BindTrueEndingCompletion();
            TrueEndingSong->Play();
        }
        if(EndingMeow.IsValid())EndingMeow->Play();
    }
    void StopTrueEndingSong()
    {
        if(TrueEndingSong.IsValid())TrueEndingSong->OnAudioFinishedNative.Clear();
        bEndingTrackFinished=false;
        if (TrueEndingSong.IsValid()) TrueEndingSong->OnAudioPlaybackPercentNative.Clear();
        Stop(TrueEndingSong);
        Stop(EndingMeow);
        if (EndingAudioFilter.IsValid()) EndingAudioFilter->EndEnding(World.GetUniqueID());
        EndingAudioFilter.Reset();
        bExclusiveEndingAudio=false;
        TrueEndingClock=TrueEndingAudioClock=-1.f;
        View.bEndingLyricsOnly=View.bTrueEndingPresentation=false;
        View.CenterLyricOpacity=0.f;
        for (auto& Layer:View.EndingLyrics) Layer={};
    }
    void ResetRun()
    {
        StopTrueEndingSong();
        ShadowStunnedUntil=0.;
        ShadowSightElapsed=-1.f;View.ShadowSightText=FText::GetEmpty();View.ShadowSightOpacity=0.f;
        CancelRecall();SetPaused(false);
        if(DayFog.IsValid()){DayFog->Destroy();DayFog.Reset();}
        if(auto* Inv=Inventory())
        {
            Inv->bUseWoodFootsteps=true;
            if(Inv->FirstPersonCamera)
            {
                auto& PP=Inv->FirstPersonCamera->PostProcessSettings;
                PP.bOverride_SceneColorTint=PP.bOverride_AutoExposureBias=false;
                PP.bOverride_LocalExposureHighlightContrastScale=PP.bOverride_LocalExposureShadowContrastScale=false;
                PP.bOverride_VignetteIntensity=PP.bOverride_BloomIntensity=false;
                if(RecallFilter.IsValid())PP.RemoveBlendable(RecallFilter.Get());
            }
        }
        if(RecallSky.IsValid()){RecallSky->Destroy();RecallSky.Reset();}
        RecallFilter.Reset();
        bPendingAtticAlbumHint=bPendingChapterArrival=false;
        ChapterArrivalElapsed=-1.f;ChildhoodLeadStartedAt=-1.f;View.CatArrivalText=FText::GetEmpty();View.CatArrivalOpacity=0.f;
        bPickedUpChapterItem=bIssuedItemSearch=false;ItemSearchPressedAt=-1.;
        SecondsWithoutPickup=0.f;bShownItemSearchReminder=false;
        if(Inventory()){Inventory()->EndInspection();Inventory()->ClearInventory();}
        View.InspectionImage=nullptr;
        InspectionBrush.SetResourceObject(nullptr);
        InspectionMaterial.Reset();
        View.bInspectFromJournal=false;
        ClearPopulation();for(auto A:TutorialActors)if(A.IsValid())A->Destroy();TutorialActors.Reset();
        Held.Reset();View.HeldImages.Reset();PendingDetails.Reset();FocusedItem.Reset();Stop(Heartbeat);Stop(Voice);
        Slides.Reset();SlideIndex=INDEX_NONE;AfterSlides={};AfterFade={};FadeDuration=0;
        bEPressed=bShiftPressed=false;HeldStanceKeys.Reset();CancelHeldCall();
        if(Player.IsValid())if(auto* Character=Cast<ACharacter>(Player->GetPawn()))Character->UnCrouch();
        View.Threat=0;bWasThreatened=false;
    }
    bool Visible(FVector Point,float Dot,float Range,bool Trace)const
    {
        if(!Player.IsValid() || !Player->GetPawn())return false;
        FVector Eye;FRotator Rotation;Player->GetPlayerViewPoint(Eye,Rotation);const FVector Delta=Point-Eye;
        if(Delta.SizeSquared()>FMath::Square(Range) || FVector::DotProduct(Delta.GetSafeNormal(),Rotation.Vector())<Dot)return false;
        if(!Trace)return true;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(MemoryInteraction),true,Player->GetPawn());
        if(Spawner.IsValid() && IsValid(Spawner->SpawnedCompanion))Query.AddIgnoredActor(Spawner->SpawnedCompanion.Get());
        FHitResult Hit;
        if(!World.LineTraceSingleByChannel(Hit,Eye,Point,ECC_Visibility,Query))return true;
        return Cast<AMemoryFragment>(Hit.GetActor())!=nullptr;
    }
    void FindInteraction()
    {
        FocusedItem.Reset();StorageFocus=0;View.ContextText=FText::GetEmpty();
        FocusedPlayground=nullptr;PlaygroundAction=EMemoryPlaygroundAction::None;
        FVector Eye;FRotator Rotation;Player->GetPlayerViewPoint(Eye,Rotation);
        if(Phase==EMemoryPhase::Exploring)
        {
            for(auto& Playground:Playgrounds)
            {
                if(RecallTarget.IsValid() && !Playground.IsSeated())continue;
                const auto Action=Playground.Focus(*Player,Eye,Rotation.Vector());
                if(Action!=EMemoryPlaygroundAction::None && (!FocusedPlayground || Playground.IsSeated()))
                {
                    FocusedPlayground=&Playground;PlaygroundAction=Action;
                    if(Playground.IsSeated())break;
                }
            }
            if(PlaygroundAction==EMemoryPlaygroundAction::Stand)
            {
                if(auto* Reward=FocusedPlayground->FindRaisedPinwheel(*Player,Eye,Rotation.Vector()))
                {
                    FocusedItem=Reward;
                    FocusedPlayground=nullptr;
                    PlaygroundAction=EMemoryPlaygroundAction::None;
                    View.ContextText=FText::Format(Copy(TEXT("按住 E 回想 · {0}")),Reward->NarrativeItem.ItemName);
                }
                else
                {
                    const bool bLookAtHorse=FocusedPlayground->IsOnSeesaw() && FocusedPlayground->HasMountedPinwheel();
                    View.ContextText=Copy(bLookAtHorse?TEXT("向后看木马嘴里 · E 起身"):TEXT("E  起身"));
                }
                return;
            }
        }
        TArray<AMemoryFragment*> Items;
        if(Phase==EMemoryPhase::Exploring && Spawner.IsValid())for(auto F:Spawner->SpawnedFragments)Items.Add(F);
        if(Phase==EMemoryPhase::Tutorial)for(auto A:TutorialActors)if(auto* F=Cast<AMemoryFragment>(A.Get()))Items.Add(F);
        double Best=TNumericLimits<double>::Max();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(MemoryFocusRay),true,Player->GetPawn());
        if(Spawner.IsValid() && IsValid(Spawner->SpawnedCompanion))Query.AddIgnoredActor(Spawner->SpawnedCompanion.Get());
        FHitResult FocusHit;World.LineTraceSingleByChannel(FocusHit,Eye,Eye+Rotation.Vector()*250.f,ECC_Visibility,Query);
        if(Phase==EMemoryPhase::Hub)
        {
            const FVector JournalRayEnd = Eye + Rotation.Vector() * 200.;
            if (Storage.IsLookingAtJournalBox(Eye, JournalRayEnd) &&
                (!FocusHit.bBlockingHit || Storage.IsLookingAtJournalBox(Eye, FocusHit.ImpactPoint)))
            {
                View.ContextText=!MemoryLocalization::IsEnglish() ?
                    FText::FromString(TEXT("Tab  打开图鉴")) :
                    FText::FromString(TEXT("Tab  Open Journal"));
                return;
            }
            double Alignment=.955;
            constexpr const TCHAR* Eras[]={TEXT("童年"),TEXT("青年"),TEXT("老年")};
            for(int32 Era=1;Era<=3;++Era)
            {
                const FVector Towards=Storage.GetEraAlbumTarget(Era)-Eye;
                const double Dot=FVector::DotProduct(Towards.GetSafeNormal(),Rotation.Vector());
                if(Towards.SizeSquared()>FMath::Square(265.) || Dot<=Alignment)continue;
                Alignment=Dot;
                StorageFocus=10+Era;
                View.ContextText=FText::Format(Copy(Era<=Progress->UnlockedStage?TEXT("E 进入{0}回忆"):
                    TEXT("{0}相册 · 完成前一段回忆后开启")),Copy(Eras[Era-1]));
            }
            return;
        }
        auto* Direct=Cast<AMemoryFragment>(FocusHit.GetActor());
        for(auto* Item:Items)if(IsValid(Item) && !Item->bCollected)
        {
            if(Phase==EMemoryPhase::Tutorial && !Tutorial.CanFocus(Item)){Item->SetNarrativeVisualState(false,false,0.f);continue;}
            if(!Item->CanBeCollectedBy(Player.Get()))continue;
            const FVector Point=Item->ItemMesh->Bounds.Origin;
            const bool InView=Visible(Point,.88f,250,true);
            const double Score=Item==Direct?-1:FVector::DistSquared(Point,Eye);
            if(InView && Score<Best){Best=Score;FocusedItem=Item;}
        }
        if(FocusedPlayground && FocusedItem.IsValid() && FocusedItem->NarrativeItem.ItemID!=PlaygroundRewardId)
            FocusedItem.Reset();
        for(auto* Item:Items)if(IsValid(Item) && !Item->bCollected && (Phase!=EMemoryPhase::Tutorial || Tutorial.CanFocus(Item)))
            Item->SetNarrativeVisualState(Progress->Collection.Contains(Item->NarrativeItem.ItemID),Item==FocusedItem.Get(),View.Highlight);
        if(FocusedItem.IsValid())
        {
            FocusedPlayground=nullptr;PlaygroundAction=EMemoryPlaygroundAction::None;
            const auto& Item=FocusedItem->NarrativeItem;
            View.ContextText=FText::Format(Copy(Item.bIsKeyMemory||Item.bHidden?TEXT("按住 E 回想 · {0}"):TEXT("E 拾起 · {0}")),Item.ItemName);
            return;
        }
        if(PlaygroundAction==EMemoryPlaygroundAction::Swing){View.ContextText=Copy(TEXT("E  坐上秋千"));return;}
        if(PlaygroundAction==EMemoryPlaygroundAction::Seesaw){View.ContextText=Copy(TEXT("E  坐上跷跷板低的一端"));return;}
        if(Phase==EMemoryPhase::Tutorial)
        {
            if(Tutorial.IsComplete() && Visible(Storage.GetStoryTarget(),.4f,260,false)){StorageFocus=1;View.ContextText=Copy(TEXT("E  进入阁楼"));}
            else View.ContextText=FText::GetEmpty();
        }
    }
    void CancelRecall(bool bCaught=false)
    {
        if(RecallTarget.IsValid() && RecallTarget->RecallProgress>0)
        {
            RecallTarget->RecallProgress=bCaught?0.f:RecallTarget->RecallProgress*.5f;
            if(Phase==EMemoryPhase::Exploring && !bCaught){View.KeyText=Copy(TEXT("刚想起来一点……等一等，再想吧。"));KeyRemaining=2.5f;}
        }
        RecallTarget.Reset();View.HoldProgress=0;
        RefreshInputLock();
    }
    void CollectFocused()
    {
        if(!FocusedItem.IsValid())return;
        auto* Item=FocusedItem.Get();
        Held.Add({Item->NarrativeItem,Item->GetActorTransform(),Item->SourceRoom});
        if(!Item->TryCollect(Player.Get()))Held.Pop();
        RecallTarget.Reset();View.HoldProgress=0;
        RefreshInputLock();
    }
    void Interact()
    {
        if(bPaused || FadeDuration>0 || Phase==EMemoryPhase::Completing || IsShadowStunned())return;
        FindInteraction();
        if(FocusedPlayground)
        {
            const bool bLeavingSwing=PlaygroundAction==EMemoryPlaygroundAction::Stand && !FocusedPlayground->IsOnSeesaw();
            FocusedPlayground->Interact(*Player,PlaygroundAction);
            if(bLeavingSwing)
            {
                View.KeyText=Copy(TEXT("去坐跷跷板低的一端。"));KeyRemaining=3.f;
            }
            return;
        }
        if(FocusedItem.IsValid())
        {
            if(FocusedItem->NarrativeItem.bIsKeyMemory || FocusedItem->NarrativeItem.bHidden)
            {
                RecallTarget=FocusedItem;
                RefreshInputLock();
                if(Inventory())Inventory()->bAllowCameraBob=false;
            }
            else CollectFocused();
            return;
        }
        switch(StorageFocus)
        {
            case 1:
                Progress->bTutorialComplete=true;EnterHub();break;
            case 11:case 12:case 13:
            {
                const int32 Stage=StorageFocus-10;
                if(Stage>Progress->UnlockedStage)
                    ShowDialogue(TEXT("现在还没到翻开它的时候，看看别的相册吧。"),4.5f);
                else if(Progress->StageRuns[Stage-1]>0)SetEraAlbum(Stage,true);
                else EnterEraFromAttic(Stage);
                break;
            }
        }
    }
    void OnPickup(APlayerController* Collector,const FMemoryItemDefinition& Item)
    {
        if(Collector!=Player.Get() || (Phase!=EMemoryPhase::Exploring && Phase!=EMemoryPhase::Tutorial))return;
        if(Phase==EMemoryPhase::Exploring)
        {
            SecondsWithoutPickup=0.f;
            bShownItemSearchReminder=false;
        }
        if(Phase==EMemoryPhase::Exploring && !bPickedUpChapterItem)
        {
            bPickedUpChapterItem=true;
            if(CurrentChapter==1)
                ShowDialogue(TEXT("按住 O，让猫咪寻找最近的记忆物品。"),4.f);
        }
        Play(EMemorySound::Pickup,View.Effects);
        if(Phase==EMemoryPhase::Tutorial){++TutorialCount;Tutorial.NotifyPickup(Item.ItemID);}
        RefreshHeldImages();
        View.Memories=Held.Num();
        View.KeyText=Item.PickupLine;KeyRemaining=Today==4?5.f:3.f;
        if(Phase==EMemoryPhase::Exploring && Today==3 && Spawner.IsValid() && IsValid(Spawner->SpawnedCompanion))Spawner->SpawnedCompanion->ForceGuideNext();
        View.KeyTextStage=Item.Stage;
        const bool New=Phase==EMemoryPhase::Tutorial || !OwnsItem(Item.ItemID);
        if(New)Inspect(Item.ItemID);
        else BeginCompletion();
    }
    bool HasPickupStance(const AMemoryFragment& Fragment,const TArray<FVector>& Floors,const APawn& Pawn) const
    {
        const FVector Target=Fragment.ItemMesh->Bounds.Origin;
        const float Half=Pawn.GetSimpleCollisionHalfHeight();
        const float Radius=Pawn.GetSimpleCollisionRadius();
        const auto Capsule=FCollisionShape::MakeCapsule(Radius,Half);
        FCollisionQueryParams BodyQuery(SCENE_QUERY_STAT(MemoryDropStance),false,&Pawn);
        FCollisionQueryParams SightQuery(SCENE_QUERY_STAT(MemoryDropSight),true,&Pawn);
        SightQuery.AddIgnoredActor(&Fragment);
        for(const FVector& Floor:Floors)
        {
            const FVector Stand=Floor+FVector::UpVector*(Half+3.f);
            if(FVector::DistSquared2D(Stand,Target)<FMath::Square(Radius+30.f) ||
                FVector::DistSquared(Stand,Target)>FMath::Square(Fragment.NarrativePickupDistance))continue;
            const FVector Eye=Stand+FVector::UpVector*Pawn.BaseEyeHeight;
            if(FVector::DistSquared(Eye,Target)>FMath::Square(245.f))continue;
            if(!World.OverlapBlockingTestByChannel(Stand,FQuat::Identity,ECC_Pawn,Capsule,BodyQuery) &&
                !World.LineTraceTestByChannel(Eye,Target,ECC_Visibility,SightQuery))return true;
        }
        return false;
    }

    AMemoryFragment* RelocateLostItem(const FCollectedPlacement& Entry,APawn& Pawn)
    {
        // Use the chapter's connected player-walk grid, including in hand-authored fallback layouts.
        const FVector Feet=Pawn.GetActorLocation()-FVector::UpVector*Pawn.GetSimpleCollisionHalfHeight();
        AActor* ContactRoom=nullptr;
        double NearestFloorSq=TNumericLimits<double>::Max();
        TArray<AActor*> Rooms;
        for(AActor* Room:ChapterPCG->Rooms)
        {
            if(!IsValid(Room) || Room->IsActorBeingDestroyed())continue;
            const auto& Floors=ChapterPCG->GetPlayerWalkFloors(Room);
            if(Floors.IsEmpty())continue;
            Rooms.Add(Room);
            for(const FVector& Floor:Floors)
            {
                const double DistanceSq=FVector::DistSquared(Feet,Floor);
                if(DistanceSq<NearestFloorSq){NearestFloorSq=DistanceSq;ContactRoom=Room;}
            }
        }
        Rooms.RemoveSingleSwap(ContactRoom);
        Algo::RandomShuffle(Rooms);
        if(ContactRoom)Rooms.Add(ContactRoom); // Only try this room after exhausting the others.

        constexpr float MinDropDistance=800.f;
        constexpr float ItemSpacing=180.f;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(MemoryDropSpace),false,&Pawn);
        const float Half=Pawn.GetSimpleCollisionHalfHeight();
        const auto Clearance=FCollisionShape::MakeCapsule(Pawn.GetSimpleCollisionRadius(),Half);
        for(AActor* Room:Rooms)
        {
            const auto& Floors=ChapterPCG->GetPlayerWalkFloors(Room);
            const int32 Start=FMath::RandHelper(Floors.Num());
            for(int32 I=0;I<Floors.Num();++I)
            {
                const FVector Floor=Floors[(Start+I)%Floors.Num()];
                if(FVector::DistSquared2D(Feet,Floor)<FMath::Square(MinDropDistance) ||
                    FVector::DistSquared2D(Entry.Transform.GetLocation(),Floor)<FMath::Square(ItemSpacing))continue;
                const bool Occupied=Spawner->SpawnedFragments.ContainsByPredicate([&](const AMemoryFragment* Other)
                {
                    return IsValid(Other) && !Other->bCollected && !Other->IsActorBeingDestroyed() &&
                        FVector::DistSquared2D(Other->GetActorLocation(),Floor)<FMath::Square(ItemSpacing);
                });
                if(Occupied || World.OverlapBlockingTestByChannel(Floor+FVector::UpVector*(Half+3.f),
                    FQuat::Identity,ECC_Pawn,Clearance,Query))continue;

                AMemoryFragment* Drop=SpawnItem(Entry.Item,Floor+FVector::UpVector*2.f,Room);
                if(!Drop)return nullptr;
                if(HasPickupStance(*Drop,Floors,Pawn))return Drop;
                Drop->Destroy();
            }
        }
        if(AActor* OriginalRoom=Entry.Room.Get())
        {
            // The original pickup point was reachable when collected. Reuse it if every alternate is blocked.
            const FVector Original=Entry.Transform.GetLocation();
            const bool Occupied=Spawner->SpawnedFragments.ContainsByPredicate([&](const AMemoryFragment* Other)
            {
                return IsValid(Other) && !Other->bCollected && !Other->IsActorBeingDestroyed() &&
                    FVector::DistSquared(Other->GetActorLocation(),Original)<FMath::Square(40.f);
            });
            if(!Occupied)
            {
                if(AMemoryFragment* Drop=SpawnItem(Entry.Item,Original,OriginalRoom))
                {
                    if(HasPickupStance(*Drop,ChapterPCG->GetPlayerWalkFloors(OriginalRoom),Pawn))return Drop;
                    Drop->Destroy();
                }
            }
        }
        return nullptr;
    }

    bool RestoreLost(UStaticMesh* Model)
    {
        if(Phase!=EMemoryPhase::Exploring || !Player.IsValid() || !Player->GetPawn() ||
            !ChapterPCG.IsValid() || !Spawner.IsValid())return false;
        const int32 Index=Held.FindLastByPredicate([Model](const FCollectedPlacement& Entry){return Entry.Item.Mesh==Model;});
        if(Index==INDEX_NONE)return false;
        APawn& Pawn=*Player->GetPawn();
        AMemoryFragment* Drop=RelocateLostItem(Held[Index],Pawn);
        if(!Drop)return false;
        Drop->SetNarrativeVisualState(OwnsItem(Drop->NarrativeItem.ItemID),false,View.Highlight);
        Spawner->SpawnedFragments.Add(Drop);
        Held.RemoveAt(Index);
        RefreshHeldImages();
        View.Memories=Held.Num();
        View.KeyText=Copy(TEXT("我刚才……手里拿着什么来着？\n得去别处找找。"));KeyRemaining=5;
        UE_LOG(LogTemp,Display,TEXT("V13_DROP id=%s at=%s room=%s distance_cm=%.0f"),
            *Drop->NarrativeItem.ItemID.ToString(),*Drop->GetActorLocation().ToString(),*GetNameSafe(Drop->SourceRoom.Get()),
            FVector::Dist2D(Pawn.GetActorLocation(),Drop->GetActorLocation()));
        return true;
    }
    void BeginCompletion()
    {
        if(Phase!=EMemoryPhase::Exploring || Held.Num()<MemoriesToCompleteChapter)return;
        Phase=EMemoryPhase::Completing;CompleteDelay=bValidate?.12f:1.1f;
        View.Memories=Held.Num();View.ContextText=Copy(TEXT("这段记忆清楚了一些。"));View.Threat=0;Stop(Heartbeat,.2f);SetMode(EMemoryNarrativeViewMode::Play);
    }
    void FinishRun(bool Success)
    {
        SetPaused(false);View.ResultItems.Reset();View.bAbandoned=!Success;
        for(const auto& Entry:Held)
        {
            auto Item=ItemView(Entry.Item);Item.bNew=!OwnsItem(Item.Id);View.ResultItems.Add(Item);
            if(Success)
            {
                Progress->Collection.Add(Item.Id);
                if(PendingDetails.Contains(Item.Id))Progress->Details.Add(Item.Id);
            }
        }
        if(Success)
        {
            if(++Progress->StageRuns[CurrentChapter-1]==1)
                Progress->SeenHints.Add(PendingEraAlbum(CurrentChapter));
            Progress->UnlockedStage=FMath::Max(Progress->UnlockedStage,FMath::Min(3,CurrentChapter+1));
        }
        if(!Progress->bTrueEnding)++Progress->Day;Persist();bResultsCommitted=true;
        Phase=EMemoryPhase::Results;RefreshJournal();View.ResultText=Copy(Success?TEXT("今天带回来的旧物，已经放进相册。"):TEXT("这一天就这样过去了。"));
        if(!Success)View.ResultItems.Reset();
        View.bCanEnterNextChapter=Success && CurrentChapter<3 && Progress->StageRuns[CurrentChapter]==0;
        View.Fade=0;View.JournalStage=CurrentChapter;
        if(Success && Progress->SeenHints.Contains(PendingEraAlbum(CurrentChapter)))SetEraAlbum(CurrentChapter,false);
        else SetMode(EMemoryNarrativeViewMode::Results);
        UE_LOG(LogTemp,Display,TEXT("V13_RUN_FINISHED stage=%d success=%d banked=%d"),CurrentChapter,Success,View.TotalOwned);
    }
    void AfterResults()
    {
        if(View.bAbandoned){EnterHub();return;}
        ResumeProgress();
    }
    void CompleteErasForEnding(bool bTrueEnding)
    {
        TStrongObjectPtr<UMemoryProgress> Previous(Progress.Get());
        Progress.Reset(DuplicateObject(Previous.Get(),GetTransientPackage(),
            MakeUniqueObjectName(GetTransientPackage(),UMemoryProgress::StaticClass())));
        const int32 Target=bTrueEnding?MemoriesPerStage:MemoriesToCompleteChapter;
        for(int32 Stage=1;Stage<=3;++Stage)
        {
            TArray<FName> Unowned;
            int32 Count=0;
            for(const auto& Item:FMemoryItemLibrary::GetItems())
            {
                if(Item.Stage!=Stage || !Item.IsUsable())continue;
                if(OwnsItem(Item.ItemID))++Count;
                else Unowned.Add(Item.ItemID);
            }
            if(!bTrueEnding)Algo::RandomShuffle(Unowned);
            const int32 Missing=FMath::Clamp(Target-Count,0,Unowned.Num());
            for(int32 Index=0;Index<Missing;++Index)Progress->Collection.Add(Unowned[Index]);
            Progress->StageRuns[Stage-1]=FMath::Max(1,Progress->StageRuns[Stage-1]);
            Progress->SeenHints.Remove(PendingEraAlbum(Stage));
        }
        Progress->UnlockedStage=3;
        Progress->Day=FMath::Max(Progress->Day,4);
        Progress->bTutorialComplete=true;
        if(!Persist())
        {
            Progress.Reset(Previous.Get());
            FMessageDialog::Open(EAppMsgType::Ok,MemoryLocalization::Text(TEXT("保存失败，请检查存档目录后重试。")));
            return;
        }
        View.bSettingsOverlay=false;
        View.bSettingsCanOpenPauseMenu=false;
        RefreshJournal();
        if(bTrueEnding)EnterTrueEnding();
        else EnterNormalEnding(true);
    }
    bool ToggleEndingPreview()
    {
        if(View.Mode==EMemoryNarrativeViewMode::EndingPreview)
        {
            SetPaused(bPausedBeforeEndingMenu);
            SetMode(EndingPreviewParent);
            return true;
        }
        EndingPreviewParent=View.Mode;
        bPausedBeforeEndingMenu=bPaused;
        bEPressed=bShiftPressed=false;
        HeldStanceKeys.Reset();
        CancelRecall();
        SetPaused(true);
        SetMode(EMemoryNarrativeViewMode::EndingPreview);
        return true;
    }
    void ResumeProgress()
    {
        for(int32 Stage=1;Stage<=3;++Stage)
        {
            if(!Progress->SeenHints.Contains(PendingEraAlbum(Stage)))continue;
            ResetRun();
            Phase=EMemoryPhase::Results;
            CurrentChapter=Stage;
            SetEraAlbum(Stage,false);
            return;
        }
        if(CompletedEveryEra() && !Progress->bTrueEnding && !Progress->SeenHints.Contains(RevisedNormalEndingSeen)){EnterNormalEnding();return;}
        if(TrueEndingReady() && !Progress->SeenHints.Contains(RevisedTrueEndingSeen)){EnterTrueEnding();return;}
        EnterHub();
    }
    void EnterNormalEnding(bool bFromDeveloperMenu=false)
    {
        ResetRun();
        Phase=EMemoryPhase::NormalEnding;
        const FText CannotRemember=Copy(TEXT("想不起来..."));
        RunSlides({{{},{},CannotRemember,2.f},
            {{},{},{},3.f},
            {{},{},CannotRemember,2.f},
            {{},{},{},3.f},
            {{},{},Copy(TEXT("想不起来哎...")),2.4f},
            {{},{},{},1.2f},
            {{},Copy(TEXT("普通结局「忘却」")),Copy(TEXT("显然，你还有很多事情没有想起...")),5.5f}},[this,bFromDeveloperMenu]
        {
            Progress->bNormalEnding=true;
            Progress->SeenHints.Add(RevisedNormalEndingSeen);
            Persist();
            if(bFromDeveloperMenu)EnterHub();
            else ResumeProgress();
        },true);
    }
    void EnterTrueEnding()
    {
        ResetRun();
        Phase=EMemoryPhase::EndingStory;
        CurrentChapter=4;
        const FText Diagnosis=Copy(TEXT("...阿尔兹海默症?"));
        const FText Recollection=Copy(TEXT("啊,谁和我说，得了这个病就容易忘记事情..."));
        const FText First=Copy(TEXT("有许多名字，我一时叫不出来了。"));
        const FText Last=FText::Format(FText::FromString(TEXT("{0}\n{1}")),FText::FromString(MemoryLocalization::IsEnglish()?TEXT("But when I see you, I feel like..."):TEXT("可一看见你们，我就觉得")),FText::FromString(MemoryLocalization::IsEnglish()?TEXT("I am home."):TEXT("我到家了。")));
        const FText Title=Copy(TEXT("真结局「一直在」"));
        auto PhotoSlide=[](FText Heading,FText Text,float Seconds,bool bOnAlbum)
        {
            FMemorySlide Slide;
            Slide.Title=MoveTemp(Heading);
            Slide.Text=MoveTemp(Text);
            Slide.Seconds=Seconds;
            Slide.bFamilyPhoto=true;
            Slide.bFamilyAlbum=bOnAlbum;
            return Slide;
        };
        auto RecordSlide=[](const FText& Line,float Seconds)
        {
            FMemorySlide Slide;
            Slide.Text=Line;
            Slide.Seconds=Seconds;
            Slide.bMedicalRecord=true;
            return Slide;
        };
        USoundWave* Song=LoadObject<USoundWave>(nullptr,EndingSongPath);
        USoundWave* Meow=LoadObject<USoundWave>(nullptr,EndingMeowPath);
        TArray<FMemorySlide> EndingSlides={{{},{},{},1.1f},{{},{},Copy(TEXT("团子……你还在呀。")),3.4f},{{},{},{},.8f},
            RecordSlide(Diagnosis,2.7f),RecordSlide(Recollection,4.8f),RecordSlide(Copy(RecordNameLine),3.4f),
            PhotoSlide({},First,EndingAlbumSeconds,true),PhotoSlide(Title,Last,EndingFinalPhotoSeconds,false)};
        for(auto& Slide:EndingSlides)Slide.Seconds*=EndingVisualTimeScale;
        if (Song)
        {
            FMemorySlide LyricsOnly;
            LyricsOnly.Seconds=FMath::Max(.1f,Song->GetDuration()-TrueEndingVisualSeconds);
            LyricsOnly.bLyricsOnly=true;
            EndingSlides.Add(MoveTemp(LyricsOnly));
        }
        TrueEndingClock=0.f;
        View.bTrueEndingPresentation=true;
        RunSlides(MoveTemp(EndingSlides),[this]
        {
            StopTrueEndingSong();
            Progress->bTrueEnding=true;
            Progress->SeenHints.Add(RevisedTrueEndingSeen);
            Persist();
            ShowMenu(true);
        },true);
        if(!bValidate)BeginTrueEndingAudio(Song,Meow);
    }

    void Pause(){CancelRecall();SetPaused(true);SetMode(EMemoryNarrativeViewMode::Pause);}
    void Resume()
    {
        SetPaused(false);SetMode(EMemoryNarrativeViewMode::Play);
    }
    void RequestAbandon()
    {
        View.ConfirmAction=Phase==EMemoryPhase::Exploring?EMemoryNarrativeAction::Abandon:EMemoryNarrativeAction::ReturnMain;
        View.ConfirmText=Copy(Phase==EMemoryPhase::Exploring?TEXT("放弃今天后，本局口袋中的物品不会写入图鉴。"):TEXT("返回主菜单，下次从储藏室或尚未完成的教学重新开始。"));
        SetMode(EMemoryNarrativeViewMode::ReturnConfirm);
    }
    void Unstuck()
    {
        for(auto& Playground:Playgrounds)Playground.StandUp();
        FVector Recovery=LastSafe;
        if(Phase==EMemoryPhase::Exploring && Player.IsValid() && Player->GetPawn())
        {
            auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
            float Radius,Height;Player->GetPawn()->GetSimpleCollisionCylinder(Radius,Height);
            FCollisionQueryParams Query(SCENE_QUERY_STAT(MemorySafeRecovery),false,Player->GetPawn());
            bool Found=false;
            if(Nav)for(const FVector Origin:{LastSafe,DungeonEntry})
            {
                for(float Ring:{0.f,120.f,250.f,450.f})
                {
                    for(int32 I=0;I<(Ring==0?1:8);++I)
                    {
                        const FVector Offset=FVector(Ring,0,0).RotateAngleAxis(I*45.f,FVector::UpVector);
                        FNavLocation Point;if(!Nav->ProjectPointToNavigation(Origin+Offset,Point,FVector(120,120,500)))continue;
                        FHitResult Ground;
                        if(!World.LineTraceSingleByChannel(Ground,Point.Location+FVector(0,0,35),Point.Location-FVector(0,0,150),ECC_Visibility,Query) || Ground.ImpactNormal.Z<.7f)continue;
                        const FVector Center=Ground.ImpactPoint+FVector(0,0,Height+4);
                        if(World.OverlapBlockingTestByChannel(Center,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(Radius,Height),Query))continue;
                        bool Danger=false;
                        if(Spawner.IsValid())for(auto Shadow:Spawner->SpawnedRoomShadows)if(IsValid(Shadow) && !Shadow->bDissipating && FVector::DistSquared2D(Center,Shadow->GetActorLocation())<FMath::Square(220.f)){Danger=true;break;}
                        if(Danger)continue;
                        Recovery=Center;Found=true;break;
                    }
                    if(Found)break;
                }
                if(Found)break;
            }
        }
        MovePawn(Recovery,LastSafeRotation);LastSafe=Recovery;if(auto* Inv=Inventory())Inv->InvulnerableUntil=World.GetTimeSeconds()+1;
        StuckClock=0;Resume();View.KeyText=Copy(TEXT("已经回到刚才安全的位置。"));KeyRemaining=3;
        UE_LOG(LogTemp,Display,TEXT("V13_UNSTUCK safe=%s"),*LastSafe.ToString());
    }
    void TickSafety(float Dt)
    {
        if(!Player.IsValid() || !Player->GetPawn())return;
        APawn* Pawn=Player->GetPawn();const FVector Location=Pawn->GetActorLocation();
        if(Location.Z<LastSafe.Z-700 || Location.ContainsNaN()){Unstuck();return;}
        SafeClock+=Dt;
        const bool Trying=bShiftPressed || Player->IsInputKeyDown(EKeys::W)||Player->IsInputKeyDown(EKeys::A)||Player->IsInputKeyDown(EKeys::S)||Player->IsInputKeyDown(EKeys::D);
        if(Trying && !RecallTarget.IsValid() && FVector::DistSquared(Location,LastWalkPosition)<1)StuckClock+=Dt;else StuckClock=0;
        LastWalkPosition=Location;if(StuckClock>6){Unstuck();return;}
        if(SafeClock<1)return;SafeClock=0;
        if(auto* C=Cast<ACharacter>(Pawn);C && C->GetCharacterMovement()->IsMovingOnGround())
        {
            bool Safe=true;
            if(Spawner.IsValid())for(auto S:Spawner->SpawnedRoomShadows)if(IsValid(S) && !S->bDissipating && FVector::DistSquared(S->GetActorLocation(),Location)<250.f*250.f)Safe=false;
            if(Safe){LastSafe=Location;LastSafeRotation=Player->GetControlRotation();}
        }
    }
    void TickMovement()
    {
        auto* Character=Player.IsValid()?Cast<ACharacter>(Player->GetPawn()):nullptr;
        if(!Character)return;
        const bool WantsCrouch=HeldStanceKeys.Contains(EKeys::LeftControl) || HeldStanceKeys.Contains(EKeys::RightControl);
        const bool SilentWalk=HeldStanceKeys.Contains(EKeys::LeftAlt) || HeldStanceKeys.Contains(EKeys::RightAlt);
        if(WantsCrouch)Character->Crouch();
        else Character->UnCrouch();
        const bool Quiet=SilentWalk || Character->IsCrouched() || WantsCrouch;
        const bool Running=(bShiftPressed || Player->IsInputKeyDown(EKeys::LeftShift) || Player->IsInputKeyDown(EKeys::RightShift)) && !Quiet;
        auto* Movement=Character->GetCharacterMovement();
        const float WalkSpeed=BaseRunSpeed*WalkSpeedFraction;
        Movement->MaxWalkSpeed=SilentWalk?WalkSpeed*.5f:Running?BaseRunSpeed:WalkSpeed;
        Movement->MaxWalkSpeedCrouched=WalkSpeed*.5f;
        Character->Tags.Remove(TEXT("MemorySilentWalk"));Character->Tags.Remove(TEXT("MemoryPlayerRunning"));
        if(Quiet || Today==2)Character->Tags.AddUnique(TEXT("MemorySilentWalk"));
        if(Running)Character->Tags.AddUnique(TEXT("MemoryPlayerRunning"));
        if(auto* Inv=Inventory()){Inv->bSilentWalking=Quiet;Inv->bAllowCameraBob=View.BobStrength>.01f && !RecallTarget.IsValid();}
    }
    ATuanziCompanion* ActiveCallCat() const
    {
        if(Phase==EMemoryPhase::Tutorial)return Tutorial.GetCat();
        return Phase==EMemoryPhase::Exploring && Spawner.IsValid()?Spawner->SpawnedCompanion.Get():nullptr;
    }
    void CancelHeldCall()
    {
        if(ATuanziCompanion* Cat=HeldCallCat.Get())
            Cat->EndPlayerSummon(Player.IsValid()?Player->GetPawn():nullptr);
        HeldCallCat.Reset();
        View.CatRecallProgress = -1.f;
    }
    void TickHeldCall()
    {
        ATuanziCompanion* Cat=HeldCallCat.Get();
        if(!Cat){View.CatRecallProgress=-1.f;return;}
        APawn* Pawn=Player.IsValid()?Player->GetPawn():nullptr;
        if(Cat!=ActiveCallCat() || !IsValid(Pawn) || bPaused || FadeDuration>0 ||
           View.Mode!=EMemoryNarrativeViewMode::Play ||
           (!bValidate && (!OwnsViewport() || !FSlateApplication::Get().IsActive())))
        {
            CancelHeldCall();
            return;
        }
        if(Cat->IsBesidePlayer(Pawn)){CancelHeldCall();return;}
        const double Remaining = HeldCallDeadline - World.GetTimeSeconds();
        if(Remaining > 0.)
        {
            View.CatRecallProgress = FMath::Clamp(float(1. - Remaining / CatRecallSeconds), 0.f, 1.f);
            return;
        }
        const bool Arrived=Cat->TeleportInFrontOf(Pawn);
        CancelHeldCall();
        if(!Arrived)
        {
            ShowDialogue(TEXT("附近没有安全落脚点。请移到开阔处再长按 Q。"),3.f);
        }
    }
    void BeginChapterArrival()
    {
        bPendingChapterArrival=false;
        ChapterArrivalElapsed=0.f;
        Progress->SeenHints.Add(ChapterArrivalHints[CurrentChapter-1]);
        Persist();
        UE_LOG(LogTemp,Display,TEXT("MEMORY_CHAPTER_ARRIVAL stage=%d"),CurrentChapter);
    }
    void TickChapterArrival(float Dt,ATuanziCompanion* Cat)
    {
        if(IsShadowStunned())return;
        if(bPendingChapterArrival)
        {
            if(CurrentChapter<3 && (!IsValid(Cat) || Cat->IsHidden() ||
                !Visible(Cat->GetActorLocation(),.60f,1250.f,true)))return;
            if(CurrentChapter==1)
                ChildhoodOpeningPitch=FRotator::NormalizeAxis(Player->GetControlRotation().Pitch);
            BeginChapterArrival();
        }
        if(ChapterArrivalElapsed<0.f)return;
        const float Previous=ChapterArrivalElapsed;
        ChapterArrivalElapsed+=Dt;
        const bool bChildhood=CurrentChapter==1;
        if(bChildhood && Previous<ChildhoodCameraLevelSeconds)
        {
            const float Alpha=FMath::SmoothStep(ChildhoodCameraHoldSeconds,ChildhoodCameraLevelSeconds,ChapterArrivalElapsed);
            FRotator Rotation=Player->GetControlRotation();
            Rotation.Pitch=FMath::Lerp(ChildhoodOpeningPitch,0.f,Alpha);
            Player->SetControlRotation(Rotation);
        }
        float DialogueClock=ChapterArrivalElapsed;
        if(bChildhood && ChapterArrivalElapsed>=ArrivalLineSeconds)
        {
            if(Previous<ArrivalLineSeconds && IsValid(Cat))
            {
                Cat->SetActorTickEnabled(true);
                Cat->SearchForNearestChapterItem();
            }
            if(ChildhoodLeadStartedAt<0.f)
            {
                if(IsValid(Cat) && IsValid(Cat->GuidedFragment) &&
                    (Cat->GetVelocity().SizeSquared2D()>100. || Cat->GetWaitingMemoryItem()))
                {
                    ChildhoodLeadStartedAt=ChapterArrivalElapsed;
                    UE_LOG(LogTemp,Display,TEXT("MEMORY_CHILDHOOD_CAT_LEADS"));
                }
                else
                {
                    View.CatArrivalText=FText::GetEmpty();View.CatArrivalOpacity=0.f;
                    return;
                }
            }
            DialogueClock=ArrivalLineSeconds+ChapterArrivalElapsed-ChildhoodLeadStartedAt;
        }
        const int32 Line=FMath::FloorToInt(DialogueClock/ArrivalLineSeconds);
        if(Line>=(bChildhood?3:2))
        {
            ChapterArrivalElapsed=-1.f;View.CatArrivalText=FText::GetEmpty();View.CatArrivalOpacity=0.f;
            return;
        }
        const float Time=DialogueClock-Line*ArrivalLineSeconds;
        View.CatArrivalText=Copy(Line==2?ChildhoodCallHint:ChapterArrivalLines[CurrentChapter-1][Line]);
        View.CatArrivalOpacity=FMath::Clamp(FMath::Min(Time,ArrivalLineSeconds-Time)/.45f,0.f,1.f);
        if(Line==2 && !Progress->SeenHints.Contains(TEXT("CatRecallControls")))
        {Progress->SeenHints.Add(TEXT("CatRecallControls"));Persist();}
    }
    void TickShadowSightDialogue(float Dt)
    {
        if(IsShadowStunned())return;
        if(ShadowSightElapsed<0.f)
        {
            if(Progress->SeenHints.Contains(ShadowSightSeen) || !Spawner.IsValid() ||
                !Spawner->SpawnedRoomShadows.ContainsByPredicate([](const AForgettingShadow* Shadow)
                {return IsValid(Shadow) && Shadow->HasPlayerInSight();}))return;
            Progress->SeenHints.Add(ShadowSightSeen);
            Persist();
            ShadowSightElapsed=0.f;
            UE_LOG(LogTemp,Display,TEXT("MEMORY_SHADOW_SIGHT_INTRO stage=%d"),CurrentChapter);
        }
        if(!View.CatArrivalText.IsEmpty())return;
        ShadowSightElapsed+=Dt;
        if(ShadowSightElapsed>=2.f*ShadowSightLineSeconds)
        {
            ShadowSightElapsed=-1.f;View.ShadowSightText=FText::GetEmpty();View.ShadowSightOpacity=0.f;
            return;
        }
        const bool bSecond=ShadowSightElapsed>=ShadowSightLineSeconds;
        const float LineTime=bSecond?ShadowSightElapsed-ShadowSightLineSeconds:ShadowSightElapsed;
        View.ShadowSightText=Copy(bSecond?ShadowSightSecond:ShadowSightFirst);
        View.ShadowSightOpacity=FMath::Clamp(FMath::Min(LineTime,ShadowSightLineSeconds-LineTime)/.4f,0.f,1.f);
    }
    void TickItemSearchReminder(float Dt,bool bThreat)
    {
        if(!HasItemSearchReminderUnlocked() || bShownItemSearchReminder)return;
        SecondsWithoutPickup=FMath::Min(ItemSearchReminderSeconds,SecondsWithoutPickup+Dt);
        if(SecondsWithoutPickup<ItemSearchReminderSeconds || bThreat || IsShadowStunned() ||
            RecallTarget.IsValid() || KeyRemaining>0.f || !View.CatArrivalText.IsEmpty() ||
            !View.ShadowSightText.IsEmpty())return;
        ShowDialogue(ItemSearchReminder,5.5f);
        bShownItemSearchReminder=true;
    }
    void TickPlay(float Dt)
    {
        TickHeldCall();
        ATuanziCompanion* Cat=ActiveCallCat();
        if(ItemSearchPressedAt>=0. && !bIssuedItemSearch && IsValid(Cat) &&
            World.GetTimeSeconds()-ItemSearchPressedAt>=.35 && !IsShadowStunned())
        {
            Cat->SearchForNearestChapterItem();
            bIssuedItemSearch=true;
            UE_LOG(LogTemp,Display,TEXT("MEMORY_CAT_NEAREST_REQUEST stage=%d"),CurrentChapter);
        }
        if(Cat && AudioSettingsCat.Get()!=Cat)
        {Cat->SetItemMeowEffectsVolume(View.Effects);AudioSettingsCat=Cat;}
        View.bCatWaitingAtItem=Phase==EMemoryPhase::Exploring && Cat && Cat->GetWaitingMemoryItem()!=nullptr;
        bool bSeated=false;
        for(auto& Playground:Playgrounds)
        {
            Playground.Tick(Dt);
            if(Phase==EMemoryPhase::Exploring && !bShownSeesawHint && Player->GetPawn() &&
                Playground.IsNearSeesaw(*Player->GetPawn()))
            {
                bShownSeesawHint=true;
                ShowDialogue(TEXT("要不要坐上跷跷板试试？"),4.f);
            }
            if(Phase==EMemoryPhase::Exploring && bPlaygroundRewardPending && Playground.IsRewardUnlocked())
            {
                const auto* Child=Playground.GetChild();
                const auto* Item=FMemoryItemLibrary::FindByID(PlaygroundRewardId);
                if(Item && IsValid(Child) && Spawner.IsValid() && ChapterPCG.IsValid())
                {
                    if(auto* Reward=SpawnItem(*Item,Playground.GetHorseMouthLocation(),Child->GetOwner()))
                    {
                        Playground.MountPinwheel(*Reward);
                        Spawner->SpawnedFragments.Add(Reward);
                        Reward->SetNarrativeVisualState(OwnsItem(Item->ItemID),false,View.Highlight);
                        bPlaygroundRewardPending=false;
                        ShowDialogue(TEXT("向后看，木马嘴里有个纸风车。坐着按住 E 拿起来。"),5.f);
                        UE_LOG(LogTemp,Display,TEXT("FJH_PLAYGROUND_REWARD_READY id=%s room=%s"),*Reward->NarrativeItem.ItemID.ToString(),*GetNameSafe(Reward->SourceRoom));
                    }
                }
            }
            bSeated|=Playground.IsSeated();
        }
        if(Phase==EMemoryPhase::Completing)
        {
            if(CompleteDelay>0){CompleteDelay-=Dt;if(CompleteDelay<=0)Fade(1,1.6f,[this]{FinishRun(true);});}
            return;
        }
        if(!bSeated){TickMovement();TickSafety(Dt);}
        bool TutorialInterrupt=false;
        if(Phase==EMemoryPhase::Tutorial)
        {
            Tutorial.Tick(Player->GetPawn(),Dt,RecallTarget.IsValid()?RecallTarget->RecallProgress:0.f);
            TutorialInterrupt=Tutorial.ConsumeRecallInterruption();View.KeyText=Tutorial.GetHint();KeyRemaining=3.f;
        }
        FindInteraction();
        DialogueFadeIn=FMath::Max(0.f,DialogueFadeIn-Dt);
        KeyRemaining=FMath::Max(0.f,KeyRemaining-Dt);
        View.KeyOpacity=FMath::Min(1.f-DialogueFadeIn/.50f,FMath::Min(1.f,KeyRemaining/.5f));
        if(KeyRemaining<=0)
        {
            View.KeyText=FText::GetEmpty();
            if(Phase==EMemoryPhase::Hub && bPendingAtticAlbumHint && StorageFocus>=11 && StorageFocus<=13)
            {
                bPendingAtticAlbumHint=false;
                ShowDialogue(TEXT("是相册啊，翻翻看，也许能记起来我要找的东西。"),5.5f);
                Progress->SeenHints.Add(TEXT("AtticIntroduction"));Persist();
            }
        }
        if(RecallTarget.IsValid())
        {
            if(!bEPressed || FocusedItem!=RecallTarget || TutorialInterrupt){CancelRecall();}
            else
            {
                RecallTarget->RecallProgress=FMath::Min(3.f,RecallTarget->RecallProgress+Dt);
                View.HoldProgress=RecallTarget->RecallProgress/3;
                if(RecallTarget->RecallProgress>=3)CollectFocused();
            }
        }
        if(Phase!=EMemoryPhase::Exploring)return;
        TickChapterArrival(Dt,Cat);
        TickShadowSightDialogue(Dt);
        View.Memories=Held.Num();bool Threat=false;
        if(Spawner.IsValid())for(const auto& S:Spawner->SpawnedRoomShadows)if(IsValid(S))
            Threat|=S->IsActivelyChasing();
        if(Threat && !bWasThreatened){Heartbeat=Play(EMemorySound::Heartbeat,.65f*View.Effects);View.AlertText=Copy(TEXT("快走！拐个弯，别让它看见。"));AlertRemaining=3;}
        if(!Threat && bWasThreatened){Stop(Heartbeat,.4f);View.AlertText=Copy(TEXT("它好像找不到我了……"));AlertRemaining=2;}
        TickItemSearchReminder(Dt,Threat);
        bWasThreatened=Threat;View.Threat=Threat?FMath::FInterpTo(View.Threat,1.f,Dt,12.f):0.f;
        AlertRemaining=FMath::Max(0.f,AlertRemaining-Dt);View.AlertOpacity=FMath::Min(1.f,AlertRemaining/.5f);if(AlertRemaining<=0)View.AlertText=FText::GetEmpty();
        const bool RunningSound=View.bSoundVisualization && Inventory() && Inventory()->IsAudibleRunning();
        if(RunningSound && !FocusedItem.IsValid() && !FocusedPlayground)View.ContextText=Copy(TEXT("◌  脚步声 · 4 米"));
        if(Spawner->SpawnedCompanion && !FocusedItem.IsValid() && !FocusedPlayground)
        {
            const FVector Delta=Spawner->SpawnedCompanion->GetActorLocation()-Player->GetPawn()->GetActorLocation();
            if(FVector::DotProduct(Delta.GetSafeNormal2D(),Player->GetControlRotation().Vector())<.25f)
            {
                const bool Right=FVector::DotProduct(Delta,Player->GetControlRotation().RotateVector(FVector::RightVector))>0;
                const bool bKnowsTuanzi=Progress->StageRuns[0]>0;
                if(bKnowsTuanzi)
                    View.ContextText=Copy(RunningSound
                        ?(Right?TEXT("◌  脚步声 · 4 米    团子 →"):TEXT("← 团子    ◌  脚步声 · 4 米"))
                        :(Right?TEXT("团子  →"):TEXT("←  团子")));
                else
                    View.ContextText=Copy(RunningSound
                        ?(Right?TEXT("◌  脚步声 · 4 米    猫咪 →"):TEXT("← 猫咪    ◌  脚步声 · 4 米"))
                        :(Right?TEXT("猫咪  →"):TEXT("←  猫咪")));
            }
            else if(Spawner->SpawnedCompanion->GuidedFragment && !View.bCatWaitingAtItem && View.ContextText.IsEmpty() && !Threat)
                View.ContextText=Copy(TEXT("跟上团子"));
        }
    }
    void Tick(float Dt)
    {
        if(!bInitialized && !TryInitialize())return;
        RefreshInputLock();
        if(!bValidate && !HeldStanceKeys.IsEmpty() && !OwnsViewport())HeldStanceKeys.Reset();
        const float Step=FMath::Clamp(Dt,0.f,.15f);
        if (!bValidate && !bExclusiveEndingAudio && Phase!=EMemoryPhase::EndingStory && Phase!=EMemoryPhase::Credits)
        {
            if (!Music.IsValid() && View.Music>0.f)
            {
                Music=Play(EMemorySound::Music,View.Music);
                if (Music.IsValid()) Music->SetUISound(true);
            }
            if (!bPaused && !Ambience.IsValid() && View.Effects>0.f &&
                (Phase==EMemoryPhase::Hub || Phase==EMemoryPhase::Exploring))
                Ambience=Play(EMemorySound::Ambience,.90f*View.Effects);
        }
        if(View.Mode==EMemoryNarrativeViewMode::Inspect)
        {InspectElapsed+=FMath::Clamp(static_cast<float>(FApp::GetDeltaTime()),.001f,.25f);if(InspectElapsed>=2 && !View.bShowDetail)RevealDetail();}
        if(!bPaused)
        {
            TickFade(Step);
            TickSlides(TrueEndingClock>=0.f?FMath::Max(0.f,Dt):Step);
            if(View.Mode==EMemoryNarrativeViewMode::EraAlbum && !View.bEraAlbumChoices)TickEraAlbum(Step);
            if(Phase==EMemoryPhase::StartingChapter)TickGeneration();
            if(View.Mode==EMemoryNarrativeViewMode::Play)TickPlay(Step);
        }
        if(bValidate && !bLocalizationValidate && View.Mode==EMemoryNarrativeViewMode::LanguageSelection)
            DoAction(MemoryLocalization::IsEnglish()?EMemoryNarrativeAction::SelectEnglish:EMemoryNarrativeAction::SelectSimplifiedChinese);
        if(bLocalizationValidate)ValidateLocalization();
        else if(bTutorialValidate)ValidateTutorial(FMath::Max(Step,.008f));
        else if(bValidate)Validate(FMath::Max(Step,.008f));
        if(Widget)
        {
            Widget->SetView(View);
            float HudOpacity=1.f;
            if(View.Mode==EMemoryNarrativeViewMode::Play && Player.IsValid() && Player->PlayerCameraManager)
                if(auto* Inv=Inventory();Inv && Inv->IsContactBlackoutActive())
                    HudOpacity=1.f-FMath::Clamp(Player->PlayerCameraManager->FadeAmount,0.f,1.f);
            if(Widget->GetRenderOpacity()!=HudOpacity)Widget->SetRenderOpacity(HudOpacity);
        }
    }
    bool Capture(FName Name,double SettleSeconds=2.)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("MemoryNarrativeCapture")) || Captured.Contains(Name))return false;
        const double Now=FPlatformTime::Seconds();
        if(!CaptureStarted.Contains(Name))CaptureStarted.Add(Name,Now);
        if(Now-CaptureStarted.FindChecked(Name)<SettleSeconds)return true;
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("V13QA")/(Name.ToString()+TEXT(".png")),true,false);
        Captured.Add(Name);return true;
    }
    bool ValidateRules()
    {
        TStrongObjectPtr<UMemoryProgress> Original(Progress.Get());
        Progress.Reset(NewObject<UMemoryProgress>());
        TSet<FName> IDs;int32 Counts[3]={0},KeysPerStage[3]={0};
        bool Valid=true;
        for(const auto& I:FMemoryItemLibrary::GetItems())
        {
            Valid &= I.Stage>=1 && I.Stage<=3 && !IDs.Contains(I.ItemID) && I.IsUsable() && !I.bHidden;IDs.Add(I.ItemID);
            if(I.Stage>=1 && I.Stage<=3){++Counts[I.Stage-1];KeysPerStage[I.Stage-1]+=I.bIsKeyMemory;}
        }
        for(int32 I=0;I<3;++I)Valid &= Counts[I]==MemoriesPerStage && KeysPerStage[I]==3;
        int32 Cases=0;
        for(int32 Stage=1;Stage<=3;++Stage)for(int32 Iteration=0;Iteration<32;++Iteration)
        {
            CurrentChapter=Stage;
            DrawRunItems();TSet<FName> DrawIDs;
            for(const auto& I:RunItems){Valid &= I.Stage==Stage;DrawIDs.Add(I.ItemID);}
            Valid &= RunItems.Num()==MemoriesPerStage && DrawIDs.Num()==MemoriesPerStage;++Cases;
        }
        Progress->Collection.Add(TEXT("M_1_03"));
        Progress->Collection.Add(TEXT("CushionTunnelTeddy"));
        Valid &= MainCollectionCount()==0;
        const auto& Library=FMemoryItemLibrary::GetItems();
        for(const auto& Item:Library)Progress->Collection.Add(Item.ItemID);
        Progress->Collection.Remove(Library.Last().ItemID);
        Progress->bNormalEnding=true;Valid &= !TrueEndingReady();
        Progress->Collection.Add(Library.Last().ItemID);
        Progress->bNormalEnding=false;Valid &= !TrueEndingReady();
        Progress->bNormalEnding=true;Valid &= TrueEndingReady();
        Progress->Day=7;Progress->UnlockedStage=3;Progress->bTutorialComplete=true;Progress->Details.Add(TEXT("M_1_01"));
        TArray<uint8> Bytes;Valid &= UGameplayStatics::SaveGameToMemory(Progress.Get(),Bytes);
        auto* Reloaded=Cast<UMemoryProgress>(UGameplayStatics::LoadGameFromMemory(Bytes));
        Valid &= Reloaded && Reloaded->FormatVersion==13 && Reloaded->Day==7 && Reloaded->UnlockedStage==3 && Reloaded->Collection.Num()==Progress->Collection.Num() && Reloaded->Details.Contains(TEXT("M_1_01")) && Reloaded->bTutorialComplete;
        Progress.Reset(Original.Get());CurrentChapter=0;RunItems.Reset();RunDrawIndex=0;
        UE_LOG(LogTemp,Display,TEXT("V13_RULES_%s draw_cases=%d per_stage=%d save_roundtrip=1"),Valid?TEXT("PASS"):TEXT("FAIL"),Cases,MemoriesPerStage);
        return Valid;
    }
    void ValidateLocalization();
    void Validate(float Dt);
    void ValidateEndings();
    void ValidateTutorial(float Dt);
    void ValidatePlayground();
    void ValidateShadowChase();
    void ValidateShadowPresentation();
    void ValidateTuanziHeldRecall();
    void ValidateCatDiscovery();
    void ValidateSingleShadow();
    void ValidateChapterAccess();
    void ValidateCollectionHud();
};

UMemoryNarrativeSubsystem::UMemoryNarrativeSubsystem()=default;
UMemoryNarrativeSubsystem::~UMemoryNarrativeSubsystem()=default;
bool UMemoryNarrativeSubsystem::DoesSupportWorldType(EWorldType::Type Type)const{return Type==EWorldType::Game || Type==EWorldType::PIE;}
bool UMemoryNarrativeSubsystem::UsesNarrative(const UWorld* World)
{
    if(!World || !World->IsGameWorld() || World->GetNetMode()==NM_DedicatedServer || !World->GetMapName().EndsWith(TEXT("Lvl_ThirdPerson")))return false;
    for(const TCHAR* Flag:{TEXT("LegacyMemorySandbox"),TEXT("RoomGenerationValidate"),TEXT("MemoryItemsValidate"),TEXT("NPCGroundContactValidate"),TEXT("MemoryAIValidate")})
        if(FParse::Param(FCommandLine::Get(),Flag))return false;
#if WITH_EDITOR
    if(World->WorldType==EWorldType::PIE && GEditor && GEditor->IsSimulatingInEditor())return false;
#endif
    return true;
}
void UMemoryNarrativeSubsystem::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);if(!UsesNarrative(&World))return;
    for(TActorIterator<AMemoryAISpawner> It(&World);It;++It)It->SetActorTickEnabled(false);
    Session=MakeShared<FMemoryNarrativeSession>(World);
}
void UMemoryNarrativeSubsystem::Tick(float Dt){if(Session)Session->Tick(Dt);}
void UMemoryNarrativeSubsystem::Deinitialize(){if(Session)Session->Unbind();Session.Reset();Super::Deinitialize();}
bool UMemoryNarrativeSubsystem::IsPlacingChapterItems() const
{return Session && Session->Phase==EMemoryPhase::StartingChapter;}
bool UMemoryNarrativeSubsystem::AllowsShadowContact()const
{return !Session || (Session->Phase==EMemoryPhase::Exploring && !Session->bPaused);}
void UMemoryNarrativeSubsystem::NotifyShadowContact(APlayerController* PC)
{
    if(Session && Session->Player.Get()==PC && Session->Phase==EMemoryPhase::Exploring)Session->OnShadowContact();
}
float UMemoryNarrativeSubsystem::ShadowRespawnDelay()const
{
    return Session?MemoryNarrativeText::ShadowRespawnSeconds(Session->ChapterDifficulty):3.f;
}
bool UMemoryNarrativeSubsystem::ShowsInventory()const{return Session && Session->View.Mode==EMemoryNarrativeViewMode::Play && Session->Phase==EMemoryPhase::Exploring;}
bool UMemoryNarrativeSubsystem::RestoreLostItem(APlayerController* PC,UStaticMesh* Model){return Session && Session->Player.Get()==PC && Session->RestoreLost(Model);}
bool UMemoryNarrativeSubsystem::ConfigureGeneratedFragment(AMemoryFragment* Fragment)
{
    if(!Session || !Fragment || !Session->RunItems.IsValidIndex(Session->RunDrawIndex))return false;
    int32 ItemIndex=Session->RunDrawIndex;
    TArray<int32>* FixedItems=nullptr;
    if(Session->bUseChapterFallback)
    {
        FixedItems=Session->FixedRoomItems.Find(Fragment->SourceRoom.Get());
        if(!FixedItems || FixedItems->IsEmpty())return false;
        ItemIndex=(*FixedItems)[0];
    }
    const auto& Item=Session->RunItems[ItemIndex];
    if(!Fragment->ConfigureNarrativeItem(Item))return false;
    if(FixedItems)FixedItems->RemoveAt(0);
    Fragment->EnableRoomPickupRotation();
    Fragment->SetNarrativeVisualState(Session->Progress->Collection.Contains(Item.ItemID),false,Session->View.Highlight);
    Fragment->SetNarrativeDay(Session->Today);
    ++Session->RunDrawIndex;return true;
}
bool UMemoryNarrativeSubsystem::IsKnownItem(FName ID)const{return Session && Session->Progress->Collection.Contains(ID);}
bool UMemoryNarrativeSubsystem::IsStoryMode()const{return Session && Session->View.bStoryMode;}

void FMemoryNarrativeSession::ValidateEndings()
{
    auto Fail=[](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("MEMORY_ENDINGS_FAIL %s"),Reason);
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    auto Settle=[this](int32 Stage,int32 Quantity)
    {
        CurrentChapter=Stage;
        Phase=EMemoryPhase::Exploring;
        Held.Reset();
        SetMode(EMemoryNarrativeViewMode::Play);
        for(const auto& Item:FMemoryItemLibrary::GetItems())
        {
            if(Item.Stage!=Stage || OwnsItem(Item.ItemID))continue;
            Held.Add({Item,FTransform::Identity,{}});
            OnPickup(Player.Get(),Item);
            if(View.Mode==EMemoryNarrativeViewMode::Inspect)CloseInspect();
            if(Phase==EMemoryPhase::Completing)break;
        }
        if(Phase!=EMemoryPhase::Completing || Held.Num()!=Quantity)return false;
        FinishRun(true);
        if(View.ResultItems.Num()!=Quantity ||
            View.bCanEnterNextChapter!=(Stage<3 && Progress->StageRuns[Stage]==0))return false;
        if(View.Mode==EMemoryNarrativeViewMode::EraAlbum)
        {
            if(View.bEraAlbumChoices || View.EraAlbumStage!=Stage || !View.StoryAlbumBackdrop ||
                !Progress->SeenHints.Contains(PendingEraAlbum(Stage)))return false;
            TickEraAlbum(.125f);
            if(View.StoryText.IsEmpty() || View.StoryAlbumOpacity<.99f || View.StoryImageOpacity<.99f)return false;
            TickEraAlbum(1.f);
            if(Progress->SeenHints.Contains(PendingEraAlbum(Stage)))return false;
            if(Stage<3 && (CurrentChapter!=Stage+1 || Phase!=EMemoryPhase::StartingChapter ||
                View.Mode!=EMemoryNarrativeViewMode::ChapterLoading))return false;
        }
        else AfterResults();
        return true;
    };
    if(ValidationStep==0 && Phase==EMemoryPhase::Menu)
    {
        if(!ValidateRules() || !CompleteFamily.IsValid()){Fail(TEXT("item rules or family photo"));return;}
        if(!LoadObject<USoundWave>(nullptr,EndingMeowPath) || !LoadObject<USoundWave>(nullptr,EndingSongPath))
        {Fail(TEXT("ending song or cat sound unavailable"));return;}
        const FModifierKeysState Ctrl(false,false,true,false,false,false,false,false,false);
        const FModifierKeysState CtrlShift(true,false,true,false,false,false,false,false,false);
        const auto Shortcut=[](FKey Key,const FModifierKeysState& Modifiers)
        {
            return FMemoryKeys::IsEndingPreviewShortcut(FKeyEvent(Key,Modifiers,0,false,0,0));
        };
        if(!Shortcut(EKeys::Multiply,Ctrl) || !Shortcut(EKeys::Eight,CtrlShift) ||
            !Shortcut(EKeys::Asterix,Ctrl) || Shortcut(EKeys::Eight,Ctrl) ||
            Shortcut(EKeys::Multiply,FModifierKeysState()))
        {Fail(TEXT("developer shortcut modifier handling"));return;}
        using Mode=EMemoryNarrativeViewMode;
        using Action=EMemoryNarrativeAction;
        HandleKey(EKeys::Escape,true);
        if(View.Mode!=Mode::Menu || bPaused){Fail(TEXT("ESC unexpectedly opened settings from title"));return;}
        for(const Mode Source:{Mode::Menu,Mode::Story,Mode::ChapterLoading,Mode::EraAlbum,Mode::Journal,Mode::Inspect,Mode::Play,Mode::Ending})
        {
            SetMode(Source);
            SetPaused(Source==Mode::Inspect);
            const bool WasPaused=bPaused;
            if(!ToggleEndingPreview() || View.Mode!=Mode::EndingPreview || !bPaused ||
                !ToggleEndingPreview() || View.Mode!=Source || bPaused!=WasPaused)
            {Fail(TEXT("developer menu did not return to its source screen"));return;}
        }
        ResetRun();ShowMenu();
        EnterHub(false);
        const auto* InspectItem=FMemoryItemLibrary::FindByID(PlaygroundRewardId);
        if(!InspectItem){Fail(TEXT("no item to inspect"));return;}
        Held.Add({*InspectItem,FTransform::Identity,nullptr});
        Inspect(InspectItem->ItemID);
        if(View.Mode!=Mode::Inspect){Fail(TEXT("failed to open item inspection"));return;}
        HandleKey(EKeys::Escape,true);
        if(View.Mode!=Mode::Play || bPaused || View.InspectionImage)
        {Fail(TEXT("ESC did not close the item inspection and resume play"));return;}
        HandleKey(EKeys::Escape,true);
        if(View.Mode!=Mode::Settings || !bPaused || !ToggleEndingPreview() || View.Mode!=Mode::EndingPreview ||
            !ToggleEndingPreview() || View.Mode!=Mode::Settings || !bPaused)
        {Fail(TEXT("developer menu did not preserve settings"));return;}
        HandleKey(EKeys::Escape,true);
        if(View.Mode!=Mode::Play || bPaused){Fail(TEXT("settings did not resume play"));return;}
        TStrongObjectPtr<UMemoryProgress> Original(Progress.Get());
        Progress.Reset(NewObject<UMemoryProgress>());
        if(!ToggleEndingPreview()){Fail(TEXT("opening developer completion"));return;}
        DoAction(Action::PreviewNormalEnding);
        if(Phase!=EMemoryPhase::NormalEnding || !CompletedEveryEra() ||
            !View.bStoryGuideUnlocked || !View.bCanContinue || Progress->UnlockedStage!=3 ||
            View.StageOwned!=TArray<int32>{4,4,4} || TrueEndingReady())
        {Fail(TEXT("developer completion did not grant four unique memories per era"));return;}
        for(int32 Slot=0;Slot<7;++Slot)TickSlides(Slides[SlideIndex].Seconds+.01f);
        if(Phase!=EMemoryPhase::Hub || !Progress->bNormalEnding || !Progress->SeenHints.Contains(RevisedNormalEndingSeen))
        {Fail(TEXT("developer completion did not finish ordinary ending"));return;}
        Progress.Reset(NewObject<UMemoryProgress>());
        if(!ToggleEndingPreview()){Fail(TEXT("opening developer true ending"));return;}
        DoAction(Action::PreviewTrueEnding);
        if(Phase!=EMemoryPhase::EndingStory || !CompletedEveryEra() || View.StageOwned!=TArray<int32>{8,8,8} ||
            bPaused || Progress->SeenHints.Contains(RevisedNormalEndingSeen))
        {Fail(TEXT("developer true ending did not start directly with a full journal"));return;}
        UpdateEndingLyrics(7.f);
        if(View.EndingLyrics[0].Opacity!=0.f || View.EndingLyrics[1].Opacity!=0.f)
        {Fail(TEXT("lyrics appeared during the instrumental intro"));return;}
        UpdateEndingLyrics(8.3f);
        if(View.bEndingLyricsOnly || View.EndingLyrics[0].Cue!=0 ||
            View.EndingLyrics[0].Opacity<=0.f || View.EndingLyrics[0].Opacity>=1.f)
        {Fail(TEXT("first lyric did not fade in over the narrative"));return;}
        UpdateEndingLyrics(TrueEndingVisualSeconds);
        const int32 Cue=View.EndingLyrics[0].Opacity>0.f?View.EndingLyrics[0].Cue:View.EndingLyrics[1].Cue;
        View.bEndingLyricsOnly=true;
        UpdateEndingLyrics(TrueEndingVisualSeconds);
        const int32 CenterCue=View.EndingLyrics[0].Opacity>0.f?View.EndingLyrics[0].Cue:View.EndingLyrics[1].Cue;
        if(Cue<0 || Cue!=CenterCue){Fail(TEXT("lyric position change lost the current line"));return;}
        View.bEndingLyricsOnly=false;
        for(auto& Layer:View.EndingLyrics)Layer={};
        const int32 DeveloperSlideIndex=SlideIndex;
        const float DeveloperElapsed=SlideElapsed;
        HandleKey(EKeys::Escape,true);
        if(View.Mode!=Mode::Settings || !bPaused){Fail(TEXT("ESC did not pause the ending"));return;}
        HandleKey(EKeys::Escape,true);
        if(View.Mode!=Mode::Ending || bPaused || SlideIndex!=DeveloperSlideIndex || SlideElapsed!=DeveloperElapsed)
        {Fail(TEXT("closing settings did not restore the ending"));return;}
        DeveloperEndingSlides=Slides;
        for(int32 Slot=0;Slot<DeveloperEndingSlides.Num();++Slot)TickSlides(Slides[SlideIndex].Seconds+.01f);
        if(Phase!=EMemoryPhase::Menu || !Progress->bTrueEnding || !Progress->SeenHints.Contains(RevisedTrueEndingSeen) ||
            !View.bCollectionComplete || !View.bCanContinue)
        {Fail(TEXT("developer true ending did not commit progress and return to title"));return;}
        if(!ToggleEndingPreview()){Fail(TEXT("reopening developer true ending"));return;}
        DoAction(Action::PreviewTrueEnding);
        if(Phase!=EMemoryPhase::EndingStory || !TrueEndingReady())
        {Fail(TEXT("developer true ending could not replay the completed save"));return;}
        Progress->bTrueEnding=false;
        Progress->SeenHints.Remove(RevisedTrueEndingSeen);
        if(!ToggleEndingPreview()){Fail(TEXT("cannot switch from true to ordinary ending"));return;}
        DoAction(Action::PreviewNormalEnding);
        if(Phase!=EMemoryPhase::NormalEnding){Fail(TEXT("ordinary ending did not start directly"));return;}
        for(int32 Slot=0;Slot<7;++Slot)TickSlides(Slides[SlideIndex].Seconds+.01f);
        if(Phase!=EMemoryPhase::Hub){Fail(TEXT("developer ordinary ending chained to the true ending"));return;}
        Progress.Reset(Original.Get());
        ResetRun();ShowMenu();
        UE_LOG(LogTemp,Display,TEXT("MEMORY_ADMIN_ENDING_PASS global_menu=1 inspection_escape=1 ordinary_grants=4,4,4 true_grants=8,8,8 true_persist=1 true_replay=1"));
        ValidationStep=1;
        const int32 Quantity=MemoriesToCompleteChapter;
        if(!Settle(1,Quantity) || Phase!=EMemoryPhase::StartingChapter ||
            !Settle(2,Quantity) || Phase!=EMemoryPhase::StartingChapter ||
            !Settle(3,Quantity) || Phase!=EMemoryPhase::NormalEnding)
        {Fail(TEXT("three-era ordinary ending order"));return;}
        if(Slides.Num()!=7 || !Slides[0].Text.EqualTo(Copy(TEXT("想不起来..."))) ||
            !Slides[2].Text.EqualTo(Slides[0].Text) || !Slides[4].Text.EqualTo(Copy(TEXT("想不起来哎..."))) ||
            !Slides[1].Text.IsEmpty() || Slides[1].Seconds!=3.f || !Slides[3].Text.IsEmpty() || Slides[3].Seconds!=3.f ||
            !Slides[5].Text.IsEmpty() || Slides[5].Seconds<=0.f ||
            !Slides.Last().Title.EqualTo(Copy(TEXT("普通结局「忘却」"))) ||
            !Slides.Last().Text.EqualTo(Copy(TEXT("显然，你还有很多事情没有想起..."))) || TrueEndingReady())
        {Fail(TEXT("ordinary ending copy, pauses or premature true ending"));return;}
        UE_LOG(LogTemp,Display,TEXT("MEMORY_FORGETTING_SEQUENCE_PASS lines=3 pauses=3s,3s,1.2s"));
    }
    if(Phase==EMemoryPhase::NormalEnding && SlideIndex==Slides.Num()-1)Capture(TEXT("OrdinaryEnding"),.6);
    if(ValidationStep==1 && Phase==EMemoryPhase::Hub)
    {
        if(MainCollectionCount()!=3*MemoriesToCompleteChapter || TrueEndingReady() ||
            !Progress->SeenHints.Contains(RevisedNormalEndingSeen))
        {Fail(TEXT("ordinary ending must return to the attic below the threshold"));return;}
        ValidationStep=2;
        const int32 Remainder=MemoriesPerStage-MemoriesToCompleteChapter;
        if(!Settle(1,Remainder) || Phase!=EMemoryPhase::Hub ||
            !Settle(2,Remainder) || Phase!=EMemoryPhase::Hub ||
            !Settle(3,Remainder) || Phase!=EMemoryPhase::EndingStory)
        {Fail(TEXT("unique memories did not count across runs"));return;}
        if(DeveloperEndingSlides.Num()!=Slides.Num()){Fail(TEXT("developer ending slide count differs"));return;}
        for(int32 Index=0;Index<Slides.Num();++Index)
        {
            const auto& A=DeveloperEndingSlides[Index];
            const auto& B=Slides[Index];
            if(!A.Heading.EqualTo(B.Heading) || !A.Title.EqualTo(B.Title) || !A.Text.EqualTo(B.Text) ||
                A.Seconds!=B.Seconds || A.Voice!=B.Voice || A.bAlbum!=B.bAlbum || A.bVoiceSubtitle!=B.bVoiceSubtitle ||
                A.bFamilyPhoto!=B.bFamilyPhoto || A.bMedicalRecord!=B.bMedicalRecord ||
                A.bFamilyAlbum!=B.bFamilyAlbum || A.bLyricsOnly!=B.bLyricsOnly)
            {Fail(TEXT("developer ending differs from normal completion"));return;}
        }
        DeveloperEndingSlides.Reset();
        UE_LOG(LogTemp,Display,TEXT("MEMORY_ADMIN_ENDING_MATCH"));
    }
    if(Phase==EMemoryPhase::EndingStory && SlideIndex==3)
    {
        const FText Last=FText::Format(FText::FromString(TEXT("{0}\n{1}")),FText::FromString(MemoryLocalization::IsEnglish()?TEXT("But when I see you, I feel like..."):TEXT("可一看见你们，我就觉得")),FText::FromString(MemoryLocalization::IsEnglish()?TEXT("I am home."):TEXT("我到家了。")));
        if(View.StoryImage!=&MedicalRecordBrush || Slides.Num()!=9 || !Slides.Last().bLyricsOnly ||
            !Slides[3].Text.EqualTo(Copy(TEXT("...阿尔兹海默症?"))) || !Slides[4].bMedicalRecord ||
            !Slides[4].Text.EqualTo(Copy(TEXT("啊,谁和我说，得了这个病就容易忘记事情..."))) ||
            !Slides[5].bMedicalRecord || !Slides[5].Text.EqualTo(Copy(RecordNameLine)) ||
            !Slides[6].bFamilyAlbum || !Slides[6].Text.EqualTo(Copy(TEXT("有许多名字，我一时叫不出来了。"))) ||
            !FMath::IsNearlyEqual(Slides[6].Seconds,EndingAlbumSeconds*EndingVisualTimeScale,.001f) || !FMath::IsNearlyEqual(EndingSecondLineStart-EndingFirstLineSeconds,3.f) ||
            !FMath::IsNearlyEqual(EndingFamilyPhotoFadeStart-EndingOldPhotoFadeEnd,2.f) ||
            !FMath::IsNearlyEqual(EndingHomeStart-EndingSecondLineStart-EndingLineFade,2.f) ||
            !FMath::IsNearlyEqual(EndingAlbumFadeOutStart-EndingHomeStart-EndingLineFade,5.f) ||
            EndingFamilyPhotoFadeEnd>=EndingAlbumFadeOutStart ||
            Slides[7].bFamilyAlbum || !Slides[7].Text.EqualTo(Last) || !FMath::IsNearlyEqual(Slides[7].Seconds,EndingFinalPhotoSeconds*EndingVisualTimeScale,.001f))
        {Fail(TEXT("true ending record, album, photo or timing"));return;}
        Capture(TEXT("TrueEndingMedicalRecord"),.85);
    }
    if(Phase==EMemoryPhase::EndingStory && SlideIndex==4)Capture(TEXT("TrueEndingMedicalRecordRecollection"),.85);
    if(Phase==EMemoryPhase::EndingStory && SlideIndex==5)Capture(TEXT("TrueEndingMedicalRecordName"),.85);
    if(Phase==EMemoryPhase::EndingStory && (SlideIndex==6 || SlideIndex==7))
    {
        const bool bOnAlbum=SlideIndex==6;
        const float VisualTime=SlideElapsed/EndingVisualTimeScale;
        if(View.StoryImage!=&CompleteFamilyBrush ||
            View.StoryAlbumBackdrop!=(bOnAlbum?&EndingAlbumBrush:nullptr) ||
            !Progress->SeenHints.Contains(RevisedNormalEndingSeen))
        {Fail(TEXT("true ending photo or album background state"));return;}
        if(bOnAlbum && VisualTime>=1.45f && VisualTime<2.f)Capture(TEXT("TrueEndingMontageChildhood"),0.);
        if(bOnAlbum && VisualTime>=3.5f && VisualTime<4.15f)Capture(TEXT("TrueEndingMontageFirstPair"),0.);
        if(bOnAlbum && VisualTime>=EndingOldPhotoFadeEnd && VisualTime<EndingFamilyPhotoFadeStart)
        {
            if(View.StoryAlbumPhotoOpacity[2]!=1.f || View.StoryAlbumPhotoOpacity[3]!=0.f)
            {Fail(TEXT("old photo must hold alone before the family photo"));return;}
            Capture(TEXT("TrueEndingMontageOldOnly"),0.);
        }
        if(bOnAlbum && VisualTime>=EndingFamilyPhotoFadeEnd && VisualTime<EndingAlbumFadeOutStart)
        {
            if(View.StoryAlbumPhotoOpacity[3]!=1.f || View.StoryAlbumOpacity!=1.f)
            {Fail(TEXT("family photo must hold before the album fades"));return;}
            Capture(TEXT("TrueEndingMontageFinalPair"),0.);
        }
        if(SlideIndex==7)Capture(TEXT("TrueEndingStandalonePhoto"),.85);
    }
    if(Phase==EMemoryPhase::EndingStory && View.bEndingLyricsOnly)
    {
        if(View.StoryImage || !View.ChapterSubtitle.IsEmpty() || !View.StoryText.IsEmpty())
        {Fail(TEXT("centered lyrics overlapped the ending visuals"));return;}
        if(View.CenterLyricOpacity>.95f && (View.EndingLyrics[0].Opacity>.95f || View.EndingLyrics[1].Opacity>.95f))
            Capture(TEXT("TrueEndingCenteredLyrics"),0.);
    }
    if(ValidationStep==2 && Phase==EMemoryPhase::Menu)
    {
        if(!Progress->bTrueEnding || !Progress->SeenHints.Contains(RevisedTrueEndingSeen) ||
            MainCollectionCount()!=3*MemoriesPerStage || View.bShowEndingActions)
        {Fail(TEXT("true ending progress on return to title"));return;}
        ValidationStep=3;
    }
    if(ValidationStep==3 && Phase==EMemoryPhase::Menu && FadeDuration<=0.f)
    {
        if(!Progress->bTrueEnding || !View.bCanContinue || !View.bCollectionComplete ||
            View.Mode!=EMemoryNarrativeViewMode::Menu || View.Fade!=0.f)
        {Fail(TEXT("true ending automatic return to main menu"));return;}
        UE_LOG(LogTemp,Display,TEXT("MEMORY_ENDINGS_PASS bank_across_runs=1 distinct=24 ordinary_before_true=1 album_montage=1 old_hold_s=2 line_pause_s=2 home_hold_s=5 final_photo_s=5 fade_to_black=1 return_menu=1"));
        FPlatformMisc::RequestExit(false);
    }
}

void FMemoryNarrativeSession::Validate(float Dt)
{
    ValidationTime=static_cast<float>(FPlatformTime::Seconds()-TestStarted);
    auto Fail=[](const TCHAR* Why){UE_LOG(LogTemp,Error,TEXT("V13_TEST_FAIL %s"),Why);FPlatformMisc::RequestExitWithStatus(false,1);};
    auto WaitForTestNPC=[&](bool Ready,const TCHAR* Failure)
    {
        if(Ready){ValidationNPCWaitStart=-1.;return false;}
        const double Now=World.GetTimeSeconds();
        if(ValidationNPCWaitStart<0.)ValidationNPCWaitStart=Now;
        if(Now-ValidationNPCWaitStart>=35.)Fail(Failure);
        return true;
    };
    if(bChapterAccessValidate)
    {
        if(ValidationTime>480){Fail(TEXT("chapter access test timeout"));return;}
        ValidateChapterAccess();
        return;
    }
    if(ValidationTime>240){Fail(TEXT("timeout"));return;}
    if(bEndingValidate){ValidateEndings();return;}
    if(bSingleShadowValidate){ValidateSingleShadow();return;}
    if(bCollectionHudValidate){ValidateCollectionHud();return;}
    if(Phase==EMemoryPhase::StartingChapter)
    {
        if(View.Mode!=EMemoryNarrativeViewMode::ChapterLoading || View.Fade!=0.f || !Slides.IsEmpty())
        {Fail(TEXT("chapter generation was covered by a story slide or black fade"));return;}
        Capture(FName(*FString::Printf(TEXT("Chapter%dLoading"),CurrentChapter)),0.);
    }
    auto Aim=[this](FVector Point,FVector Ground)
    {
        float R,H;Player->GetPawn()->GetSimpleCollisionCylinder(R,H);
        const FVector Position=Ground+FVector(0,0,H+2);
        const FVector Eye=Position+FVector(8,0,Player->GetPawn()->BaseEyeHeight);
        MovePawn(Position,(Point-Eye).Rotation());Player->PlayerCameraManager->UpdateCamera(0);
    };
    if(ValidationStep==0 && Phase==EMemoryPhase::Menu)
    {
        if(ValidationTime<1.f)return;
        if(Capture(TEXT("Menu")))return;
        if(FMemoryItemLibrary::GetItems().Num()!=3*MemoriesPerStage || !Catalog.IsValid()){Fail(TEXT("content setup"));return;}
        for(const auto& I:FMemoryItemLibrary::GetItems())if(!I.IsUsable()){Fail(TEXT("invalid collectible asset"));return;}
        if(!ValidateRules()){Fail(TEXT("collection rules or save serialization"));return;}
        DoAction(EMemoryNarrativeAction::Start);
        if(View.Mode!=EMemoryNarrativeViewMode::Story || Slides.Num()!=3 ||
            !View.StoryText.EqualTo(Copy(TEXT("我记得，我在找一样东西"))) ||
            !Slides[1].Text.EqualTo(Copy(TEXT("很重要的东西"))) ||
            !Slides[2].Text.EqualTo(Copy(TEXT("会在这里吗？"))))
        {Fail(TEXT("new game opening lines"));return;}
        BeginSlide(Slides.Num());
        if(Phase!=EMemoryPhase::Hub || !View.bExploringAttic || View.Mode!=EMemoryNarrativeViewMode::Play ||
            !Slides.IsEmpty() || !TutorialActors.IsEmpty() || Player->GetViewTarget()!=Player->GetPawn() || View.bCanContinue)
        {Fail(TEXT("new game did not start directly in the playable attic"));return;}
        if(bAtticStartValidate)
        {
            Progress->Day=3;Progress->Collection.Add(TEXT("M_1_01"));
            DoAction(EMemoryNarrativeAction::ReturnMain);DoAction(EMemoryNarrativeAction::Continue);
            if(Phase!=EMemoryPhase::Hub || Progress->Day!=3 || !Progress->Collection.Contains(TEXT("M_1_01")))
            {Fail(TEXT("continue did not preserve attic progress"));return;}
            DoAction(EMemoryNarrativeAction::ReturnMain);DoAction(EMemoryNarrativeAction::ResetSave);
            DoAction(EMemoryNarrativeAction::ConfirmReturn);
            if(View.Mode!=EMemoryNarrativeViewMode::Story || Slides.Num()!=3)
            {Fail(TEXT("restart opening missing"));return;}
            BeginSlide(Slides.Num());
            if(Phase!=EMemoryPhase::Hub || !View.bExploringAttic || View.Mode!=EMemoryNarrativeViewMode::Play ||
                Progress->Day!=1 || Progress->UnlockedStage!=1 || !Progress->Collection.IsEmpty() || View.bCanContinue)
            {Fail(TEXT("confirmed restart did not return to a fresh attic"));return;}
        }
        ValidationStep=1;
        if(bPlaygroundValidate || bTuanziValidate || bShadowChaseValidate)
        {
            SelectStage(1);
            Today=0;
            DoAction(EMemoryNarrativeAction::ContinueCalendar);
        }
        return;
    }
    if(ValidationStep==1 && Phase==EMemoryPhase::Hub && !bPlaygroundValidate && !bShadowChaseValidate && !bTuanziValidate)
    {
        if(bAtticStartValidate && View.Mode==EMemoryNarrativeViewMode::Hub)
        {
            if(Capture(TEXT("AtticEscAlbums")))return;
            DoAction(EMemoryNarrativeAction::ReturnHub);
            return;
        }
        if(FadeDuration>0 || View.Mode!=EMemoryNarrativeViewMode::Play)return;
        if(bAtticStartValidate && Capture(TEXT("FreshAttic"),3.))return;
        if(bAtticStartValidate && Captured.Contains(TEXT("FreshAttic")) && !Captured.Contains(TEXT("AtticEscAlbums")))
        {
            HandleKey(EKeys::Escape,true);
            DoAction(EMemoryNarrativeAction::OpenPauseMenu);
            if(View.Mode!=EMemoryNarrativeViewMode::Hub){Fail(TEXT("settings album screen"));return;}
            return;
        }
        if(View.Mode==EMemoryNarrativeViewMode::AlbumOpening)return;
        const int32 Stage=ValidationRuns+1;
        const FVector AlbumTarget=Storage.GetEraAlbumTarget(Stage);
        Aim(AlbumTarget,FVector(AlbumTarget.X,AlbumTarget.Y-115,Storage.GetSpawnLocation().Z-105));
        FindInteraction();
        if(StorageFocus!=10+Stage){Fail(TEXT("attic album focus"));return;}
        HandleKey(EKeys::E,true);HandleKey(EKeys::E,false);
        if(View.Mode!=EMemoryNarrativeViewMode::AlbumOpening || FadeDuration<=0 || !Slides.IsEmpty())
        {Fail(TEXT("attic album did not start the fade to chapter loading"));return;}
        UE_LOG(LogTemp,Display,TEXT("MEMORY_DIRECT_CHAPTER_ENTRY_PASS stage=%d"),Stage);
        return;
    }
    if(View.Mode==EMemoryNarrativeViewMode::Inspect)
    {
        if(InspectElapsed<.6f)return;
        if(Capture(TEXT("Inspection")))return;
        if(bEPressed){HandleKey(EKeys::E,false);bValidationHold=true;}
        bValidationInspect=true;RevealDetail();CloseInspect();return;
    }
    if(FadeDuration>0 || Slides.IsValidIndex(SlideIndex))return;
    if(Phase==EMemoryPhase::Exploring)
    {
        if(bAtticStartValidate)
        {
            UE_LOG(LogTemp,Display,TEXT("MEMORY_ATTIC_START_PASS fresh_hub=1 continue=1 restart=1 first_album=1 chapter=%d"),CurrentChapter);
            FPlatformMisc::RequestExit(false);return;
        }
        if(bPlaygroundValidate){ValidatePlayground();return;}
        if(bShadowPresentationValidate){ValidateShadowPresentation();return;}
        if(bShadowChaseValidate){ValidateShadowChase();return;}
        if(bTuanziHoldValidate)
        {
            if(WaitForTestNPC(IsValid(Spawner->SpawnedCompanion),TEXT("missing Tuanzi after chapter entry")))return;
            ValidateTuanziHeldRecall();return;
        }
        if(bCatDiscoveryValidate)
        {
            if(WaitForTestNPC(IsValid(Spawner->SpawnedCompanion),TEXT("missing Tuanzi after chapter entry")))return;
            ValidateCatDiscovery();return;
        }
        if(bTuanziValidate)
        {
            auto* Cat=Spawner->SpawnedCompanion.Get();
            auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
            if(WaitForTestNPC(IsValid(Cat) && Nav && Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate),TEXT("missing Tuanzi or navigation")))return;
            if(TuanziTestStep==0)
            {
                for(const auto& Shadow:Spawner->SpawnedRoomShadows)if(IsValid(Shadow))Shadow->bStoryMode=true;
                for(const auto& Item:Spawner->SpawnedFragments)
                {
                    FNavLocation Ground,CatStart;
                    if(!IsValid(Item) || !IsValid(Item->SourceRoom) ||
                        !Nav->ProjectPointToNavigation(Item->GetActorLocation(),Ground,FVector(80,80,150)))continue;
                    for(int32 Attempt=0;Attempt<24;++Attempt)
                    {
                        if(!Nav->GetRandomReachablePointInRadius(Ground.Location,360.f,CatStart) ||
                            FVector::Dist2D(Ground.Location,CatStart.Location)<185.)continue;
                        TuanziTestRoom=Item->SourceRoom;
                        if(auto* AI=Cast<AAIController>(Cat->GetController()))AI->StopMovement();
                        Cat->ForceGuideNext();
                        Cat->SetActorLocation(CatStart.Location+FVector(0,0,Cat->GetSimpleCollisionHalfHeight()+2.f));
                        Aim(Item->ItemMesh->Bounds.Origin,Ground.Location);
                        TuanziTestStep=1;return;
                    }
                }
                Fail(TEXT("could not place Tuanzi near a generated memory"));return;
            }
            if(TuanziTestStep==1)
            {
                if(!IsValid(Cat->GuidedFragment))return;
                if(Cat->GuidedFragment->SourceRoom!=TuanziTestRoom.Get()){Fail(TEXT("Tuanzi selected a memory in another room"));return;}
                if(!Cat->GetWaitingMemoryItem())return;
                UE_LOG(LogTemp,Display,TEXT("TUANZI_TEST_ROOM_GUIDE_PASS room=%s"),*GetNameSafe(TuanziTestRoom.Get()));
                TuanziRecallStart=Cat->GetActorLocation();
                for(int32 Attempt=0;Attempt<40;++Attempt)
                {
                    FNavLocation Ground;
                    if(!Nav->GetRandomReachablePointInRadius(TuanziRecallStart,650.f,Ground) ||
                        FVector::Dist2D(TuanziRecallStart,Ground.Location)<400.)continue;
                    Aim(TuanziRecallStart,Ground.Location);
                    HandleKey(EKeys::Q,true);
                    HandleKey(EKeys::Q,false);
                    if(!Cat->IsReturningToPlayer())continue;
                    if(!Cat->GetActorLocation().Equals(TuanziRecallStart,1.)){Fail(TEXT("Tuanzi teleported on recall"));return;}
                    TuanziTestStep=2;return;
                }
                Fail(TEXT("could not start Tuanzi recall on a reachable route"));return;
            }
            bTuanziTestMoved|=Cat->GetVelocity().SizeSquared2D()>FMath::Square(50.);
            if(Cat->IsReturningToPlayer())return;
            if(!bTuanziTestMoved || FVector::Dist2D(Cat->GetActorLocation(),Player->GetPawn()->GetActorLocation())>240.)
            {Fail(TEXT("Tuanzi did not run back to the player"));return;}
            UE_LOG(LogTemp,Display,TEXT("TUANZI_TEST_PASS local_guide=1 recall_moved=1 no_teleport=1"));
            FPlatformMisc::RequestExit(false);return;
        }
        if(Capture(FName(*FString::Printf(TEXT("Chapter%d"),CurrentChapter))))return;
        if(!ChapterPCG.IsValid() || !ChapterPCG->bReady || RunDrawIndex!=RunItems.Num() ||
            RunItems.Num()+int32(CurrentChapter==1 && !Playgrounds.IsEmpty())!=MemoriesPerStage)
        {Fail(TEXT("PCG generation"));return;}
        if(!bValidationRetry)
        {
            Pause();const int32 Count=Held.Num();DoAction(EMemoryNarrativeAction::Unstuck);
            if(Held.Num()!=Count || bPaused){Fail(TEXT("unstuck altered inventory"));return;}
            bValidationRetry=true;
        }
        // Isolate the deliberate contact from the rest of this end-to-end fixture.
        // Story-mode shadows can still enter Suspicion, which correctly interrupts E.
        auto CountGroundItems=[&]()
        {
            int32 Count=0;
            for(const auto& Item:Spawner->SpawnedFragments)
                if(IsValid(Item) && !Item->bCollected)++Count;
            return Count;
        };
        if(ValidationAIPhase==3 && !Held.IsEmpty())
        {
            if(Held.Num()!=1 || Held.Last().Item.ItemID!=ValidationDroppedID || Inventory()->GetTotalCount()!=1 ||
                CountGroundItems()!=ValidationGroundBeforeContact)
            {Fail(TEXT("relocated item not restored by the normal pickup input"));return;}
            UE_LOG(LogTemp,Display,TEXT("V13_AI_TEST_PASS actual_tree=1 sight_chase=1 latest_contact_drop=1 relocated_recollected=1 conserved=1 immunity=3 return=1 stage=%d item=%s"),
                CurrentChapter,*ValidationDroppedID.ToString());
            ValidationDropStages|=1<<CurrentChapter;
            ValidationContactShadow.Reset();
            bValidationDrop=true;ValidationAIPhase=0;return;
        }
        const bool TestThisStage=CurrentChapter==1 || FParse::Param(FCommandLine::Get(),TEXT("MemoryRelocationEveryChapter"));
        const bool TestingContact=TestThisStage && !(ValidationDropStages&(1<<CurrentChapter)) && ValidationAIPhase!=3 && (Held.Num()==1 || ValidationAIPhase>0);
        APawn* PawnForContact=Player->GetPawn();
        auto PlaceInSight=[&](AForgettingShadow* Shadow,double MaximumDistance)
        {
            const FVector ShadowAt=Shadow->GetActorLocation();
            const double Half=PawnForContact->GetSimpleCollisionHalfHeight();
            const FCollisionShape Body=FCollisionShape::MakeCapsule(PawnForContact->GetSimpleCollisionRadius(),Half);
            FCollisionQueryParams Query(SCENE_QUERY_STAT(MemoryValidationContactStance),false,PawnForContact);
            Query.AddIgnoredActor(Shadow);
            for(const FVector& Floor:ChapterPCG->GetPlayerWalkFloors(Shadow->AssignedRoom))
            {
                const double Distance=FVector::DistSquared2D(Floor,ShadowAt);
                const FVector At=Floor+FVector::UpVector*(Half+2.);
                if(Distance<FMath::Square(34.) || Distance>FMath::Square(MaximumDistance) ||
                    FMath::Abs(At.Z-ShadowAt.Z)>65. ||
                    FVector::DotProduct((At-ShadowAt).GetSafeNormal2D(),Shadow->GetActorForwardVector().GetSafeNormal2D())<FMath::Cos(FMath::DegreesToRadians(Shadow->FieldOfViewDegrees*.45f)) ||
                    FVector::DistSquared2D(At,Shadow->BirthLocation)<=FMath::Square(Shadow->BirthSafeRadius+30.))continue;
                if(World.OverlapBlockingTestByProfile(At,FQuat::Identity,TEXT("Pawn"),Body,Query) ||
                    World.LineTraceTestByChannel(At,ShadowAt,ECC_Visibility,Query))continue;
                MovePawn(At,(ShadowAt-At).Rotation());
                if(!Shadow->CanSeePlayer(PawnForContact,true))continue;
                ValidationContactPosition=At;
                return true;
            }
            return false;
        };
        if(TestingContact && !ValidationContactShadow.IsValid())
        {
            for(double Range:{80.,140.,220.})
            {
                for(auto Spirit:Spawner->SpawnedRoomShadows)
                {
                    if(!IsValid(Spirit) || !Spirit->bPatrolReady || !IsValid(Spirit->AssignedRoom))continue;
                    if(PlaceInSight(Spirit.Get(),Range)){ValidationContactShadow=Spirit;break;}
                }
                if(ValidationContactShadow.IsValid())break;
            }
            if(!ValidationContactShadow.IsValid()){Fail(TEXT("no visible player stance beside a real shadow patrol"));return;}
        }
        auto* ContactShadow=TestingContact?ValidationContactShadow.Get():nullptr;
        for(auto Spirit:Spawner->SpawnedRoomShadows)
        {
            if(!IsValid(Spirit))continue;
            auto* Controller=Cast<AAIController>(Spirit->GetController());
            auto* Brain=Controller?Cast<UBehaviorTreeComponent>(Controller->BrainComponent):nullptr;
            if(!Brain)continue;
            if(Spirit==ContactShadow)
            {
                if(Brain->IsPaused())Brain->ResumeLogic(TEXT("Contact regression"));
                Spirit->bStoryMode=false;
                Spirit->SetActorTickEnabled(true);
                Controller->SetActorTickEnabled(true);
                if(!Brain->IsComponentTickEnabled())Brain->SetComponentTickEnabled(true);
                continue;
            }
            Spirit->bStoryMode=true;
            if(!Brain->IsPaused())
            {
                Brain->PauseLogic(TEXT("Item interaction regression"));
                Controller->StopMovement();
                Spirit->EnterV13State(EMemoryShadowState::Patrol);
            }
        }
        if(TestingContact)
        {
            auto* Shadow=ContactShadow;
            auto* AI=Shadow?Cast<AAIController>(Shadow->GetController()):nullptr;
            auto* Brain=AI?Cast<UBehaviorTreeComponent>(AI->BrainComponent):nullptr;
            if(WaitForTestNPC(Shadow && Brain && Brain->IsRunning() && Brain->IsComponentTickEnabled() &&
                Shadow->IsActorTickEnabled() && AI->IsActorTickEnabled() && Shadow->bPatrolReady,TEXT("actual behavior tree not ticking")))return;
            if(ValidationAIPhase==0)
            {
                ValidationDroppedID=Held.Last().Item.ItemID;
                ValidationOriginalItemLocation=Held.Last().Transform.GetLocation();
                ValidationGroundBeforeContact=CountGroundItems();
                ValidationAIStarted=World.GetTimeSeconds();ValidationAIPhase=1;
                UE_LOG(LogTemp,Display,TEXT("V13_AI_TEST_BEGIN tree=%s item=%s shadow=%s visible=%d distance=%.1f birth_distance=%.1f brain_ticking=%d"),
                    *GetNameSafe(Shadow->BehaviorAsset.Get()),*ValidationDroppedID.ToString(),*Shadow->GetName(),Shadow->CanSeePlayer(PawnForContact),
                    FVector::Dist2D(Shadow->GetActorLocation(),ValidationContactPosition),FVector::Dist2D(ValidationContactPosition,Shadow->BirthLocation),Brain->IsComponentTickEnabled());return;
            }
            if(ValidationAIPhase==1)
            {
                if(Held.IsEmpty())
                {
                    if(Inventory()->InvulnerableUntil-World.GetTimeSeconds()<2.5f){Fail(TEXT("contact immunity"));return;}
                    int32 Matches=0;
                    AMemoryFragment* Dropped=nullptr;
                    for(const auto& Item:Spawner->SpawnedFragments)
                        if(IsValid(Item) && !Item->bCollected && Item->NarrativeItem.ItemID==ValidationDroppedID)
                        {Dropped=Item.Get();++Matches;}
                    if(Matches!=1 || Inventory()->GetTotalCount()!=0 || CountGroundItems()!=ValidationGroundBeforeContact+1)
                    {Fail(TEXT("contact changed item identity or total count"));return;}
                    const FVector DropPoint=Dropped->GetActorLocation();
                    const double Separation=FVector::Dist2D(PawnForContact->GetActorLocation(),DropPoint);
                    // The player can take a final movement step between the contact and this inspection.
                    if(Separation<790. || FVector::Dist2D(DropPoint,ValidationOriginalItemLocation)<179. ||
                       !IsValid(Dropped->SourceRoom) || ChapterPCG->GetPlayerWalkFloors(Dropped->SourceRoom).IsEmpty())
                    {Fail(TEXT("item was not relocated away from the player to a connected room"));return;}
                    UE_LOG(LogTemp,Display,TEXT("V13_DROP_RELOCATION_TEST stage=%d item=%s distance_cm=%.0f room=%s active_items=%d from=%s to=%s"),
                        CurrentChapter,*ValidationDroppedID.ToString(),Separation,*GetNameSafe(Dropped->SourceRoom),CountGroundItems(),
                        *PawnForContact->GetActorLocation().ToCompactString(),*DropPoint.ToCompactString());
                    MovePawn(DungeonEntry,DungeonRotation);ValidationAIPhase=2;ValidationAIStarted=World.GetTimeSeconds();return;
                }
                if(!Shadow->IsActivelyChasing() && !Shadow->CanSeePlayer(PawnForContact))
                    PlaceInSight(Shadow,180.);
                else if(Shadow->IsActivelyChasing())PawnForContact->AddMovementInput((Shadow->GetActorLocation()-PawnForContact->GetActorLocation()).GetSafeNormal2D(),1.f,true);
                if(World.GetTimeSeconds()-ValidationAIStarted>9)
                {
                    UE_LOG(LogTemp,Error,TEXT("V13_CONTACT_TEST_DIAGNOSTIC shadow=%s state=%d awareness=%.2f visible=%d distance=%.1f birth_distance=%.1f brain=%d tick=%d"),
                        *Shadow->GetName(),int32(Shadow->State),Shadow->Awareness,Shadow->CanSeePlayer(PawnForContact),
                        FVector::Dist2D(Shadow->GetActorLocation(),PawnForContact->GetActorLocation()),
                        FVector::Dist2D(Shadow->BirthLocation,PawnForContact->GetActorLocation()),Brain->IsRunning(),Brain->IsComponentTickEnabled());
                    Fail(TEXT("behavior tree sight chase contact"));return;
                }
                return;
            }
            if(Shadow->ContactPhase==EMemoryShadowContactPhase::Active && !Shadow->bContactTriggered && Shadow->State==EMemoryShadowState::Patrol)
            {
                Shadow->bStoryMode=true;ValidationAIPhase=3;return;
            }
            if(World.GetTimeSeconds()-ValidationAIStarted>MemoryNarrativeText::ShadowRespawnSeconds(ChapterDifficulty)+3.){Fail(TEXT("shadow contact return"));return;}
            return;
        }
        // Let TickInteraction advance a held E across normal game frames.
        if(RecallTarget.IsValid())return;
        if(bEPressed)HandleKey(EKeys::E,false);
        APawn* Pawn=Player->GetPawn();
        const float Radius=Pawn->GetSimpleCollisionRadius();
        const float Half=Pawn->GetSimpleCollisionHalfHeight();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(MemoryValidationPickupPosition),false,Pawn);
        const auto Body=FCollisionShape::MakeCapsule(Radius,Half);
        int32 Stances=0;
        for(int32 Pass=0;Pass<2;++Pass)
        {
            for(auto Fragment:Spawner->SpawnedFragments)
            {
                if(!IsValid(Fragment) || Fragment->bCollected || !IsValid(Fragment->SourceRoom))continue;
                if(ValidationAIPhase==3 && Fragment->NarrativeItem.ItemID!=ValidationDroppedID)continue;
                const bool NeedsHold=Fragment->NarrativeItem.bIsKeyMemory || Fragment->NarrativeItem.bHidden;
                if((Pass==0)!=(NeedsHold && !bValidationHold))continue;
                const FVector Point=Fragment->ItemMesh->Bounds.Origin;
                for(const FVector& Floor:ChapterPCG->GetPlayerWalkFloors(Fragment->SourceRoom))
                {
                    const double Distance=FVector::DistSquared2D(Floor,Point);
                    if(Distance<FMath::Square(40.) || Distance>FMath::Square(215.))continue;
                    const FVector Standing=Floor+FVector::UpVector*(Half+2.);
                    if(FVector::DistSquared(Standing,Point)>FMath::Square(Fragment->NarrativePickupDistance))continue;
                    if(World.OverlapBlockingTestByProfile(Standing,FQuat::Identity,TEXT("Pawn"),Body,Query))continue;
                    ++Stances;
                    Aim(Point,Floor);
                    FVector Eye;FRotator ViewRotation;Player->GetPlayerViewPoint(Eye,ViewRotation);
                    Player->SetControlRotation((Point-Eye).Rotation());
                    Player->PlayerCameraManager->UpdateCamera(0);
                    FindInteraction();
                    if(FocusedItem.Get()!=Fragment.Get())continue;
                    HandleKey(EKeys::E,true);
                    if(!NeedsHold)HandleKey(EKeys::E,false);
                    else if(RecallTarget.Get()!=Fragment.Get()){Fail(TEXT("E did not start a focused memory recall"));return;}
                    UE_LOG(LogTemp,Display,TEXT("V13_TEST_ITEM_INPUT stage=%d item=%s room=%s floor=%s hold=%d"),
                        CurrentChapter,*Fragment->NarrativeItem.ItemID.ToString(),*GetNameSafe(Fragment->SourceRoom.Get()),*Floor.ToCompactString(),NeedsHold);
                    return;
                }
            }
        }
        UE_LOG(LogTemp,Error,TEXT("V13_TEST_NO_ITEM_VIEW stage=%d held=%d tested_floor_positions=%d"),CurrentChapter,Held.Num(),Stances);
        Fail(TEXT("no collectible visible from a reachable standing position"));
        return;
    }
    if(Phase==EMemoryPhase::Results)
    {
        if(View.Mode==EMemoryNarrativeViewMode::EraAlbum)
        {
            if(!bResultsCommitted)return;
            bResultsCommitted=false;
            ++ValidationRuns;
            if(ValidationRuns==3)ValidationStep=2;
            return;
        }
        if(Capture(TEXT("Results")))return;
        if(View.bAbandoned){Fail(TEXT("unexpected abandoned result"));return;}
        ++ValidationRuns;
        AfterResults();
        if(ValidationRuns==3)ValidationStep=2;
        return;
    }
    if(ValidationStep==2 && Phase==EMemoryPhase::Hub)
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("MemoryRelocationEveryChapter")) && ValidationDropStages!=0xE)
        {Fail(TEXT("did not relocate and recover an item in each of the three chapters"));return;}
        if(!Progress->bNormalEnding || Progress->UnlockedStage!=3 || !bValidationInspect || !bValidationHold || !bValidationDrop){Fail(TEXT("progress or normal ending"));return;}
        for(const auto& I:FMemoryItemLibrary::GetItems())Progress->Collection.Add(I.ItemID);
        if(!TrueEndingReady()){Fail(TEXT("true ending gate"));return;}
        RefreshJournal();
        SetMode(EMemoryNarrativeViewMode::Hub);
        if(!View.bCanReplayTrueEnding){Fail(TEXT("album replay availability"));return;}
        DoAction(EMemoryNarrativeAction::ReplayTrueEnding);
        if(Phase!=EMemoryPhase::EndingStory){Fail(TEXT("album replay does not open the revised ending"));return;}
        ValidationStep=3;return;
    }
    if(ValidationStep==3 && Phase==EMemoryPhase::Menu && FadeDuration<=0.f)
    {
        if(!Progress->bTrueEnding || !View.bCanContinue){Fail(TEXT("true ending must return to main menu"));return;}
        ResumeProgress();View.JournalStage=3;OpenJournal(false);ValidationStep=4;return;
    }
    if(ValidationStep==4 && View.Mode==EMemoryNarrativeViewMode::Journal)
    {
        if(!View.bCollectionComplete || !CompleteFamily.IsValid() || View.Day!=0){Fail(TEXT("full collection photo or free-memory calendar"));return;}
        if(Capture(TEXT("FullCollectionJournal")))return;
        UE_LOG(LogTemp,Display,TEXT("V13_TEST_PASS runs=3 collection=%d pcg=1 inspection=1 latest_drop=1 endings=2 full_collection_reward=1"),Progress->Collection.Num());
#if WITH_EDITOR
        if(World.WorldType==EWorldType::PIE && GEditor){bValidate=false;DoAction(EMemoryNarrativeAction::Quit);return;}
#endif
        FPlatformMisc::RequestExit(false);
    }
}

#include "MemoryPlaygroundValidation.inl"
#include "MemoryTutorialValidation.inl"

#include "MemoryLocalizationValidation.inl"
#include "MemoryShadowChaseValidation.inl"
#include "MemoryShadowPresentationValidation.inl"
#include "MemoryTuanziRecallValidation.inl"
#include "MemoryCatDiscoveryValidation.inl"
#include "MemorySingleShadowValidation.inl"
#include "MemoryChapterAccessValidation.inl"
#include "MemoryCollectionHudValidation.inl"
