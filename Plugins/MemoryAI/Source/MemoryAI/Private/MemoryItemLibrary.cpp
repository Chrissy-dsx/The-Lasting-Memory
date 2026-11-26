#include "MemoryItemLibrary.h"

#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/StrongObjectPtr.h"

bool FMemoryItemDefinition::IsUsable() const
{
    return !ItemID.IsNone() && IsValid(Mesh.Get()) && Mesh->GetBounds().BoxExtent.GetMax() > KINDA_SMALL_NUMBER &&
        SpawnWeight > 0.f && FMath::IsFinite(SpawnWeight) && DisplaySize > 0.f && FMath::IsFinite(DisplaySize);
}

UMemoryItemLibrary::UMemoryItemLibrary()
{
    auto Add = [this](FName ID, FText Name, const TCHAR* Path, float Size,
        FRotator Rotation = FRotator(0., 0., 0.), FText Line = FText::GetEmpty(), float Weight = 1.f)
    {
        ConstructorHelpers::FObjectFinder<UStaticMesh> SourceMesh(Path);
        FMemoryItemDefinition Item;
        Item.ItemID = ID;
        Item.ItemName = MoveTemp(Name);
        Item.Mesh = SourceMesh.Object;
        Item.bIsKeyMemory = !Line.IsEmpty();
        Item.KeyMemoryLine = MoveTemp(Line);
        Item.SpawnWeight = Weight;
        Item.DisplaySize = Size;
        Item.DisplayRotation = Rotation;
        Items.Add(MoveTemp(Item));
    };

    Add(TEXT("M_001_TeddyBear"), NSLOCTEXT("MemoryItems", "TeddyBear", "旧玩具熊"),
        TEXT("/Game/FJHcomponent/Props/toys/teddy_bear/teddy-bear/StaticMeshes/teddy-bear.teddy-bear"), 45.f,
        FRotator::ZeroRotator, NSLOCTEXT("MemoryItems", "TeddyBearLine", "我以前总抱着它睡觉。"), .45f);
    Add(TEXT("M_002_SpinningTop"), NSLOCTEXT("MemoryItems", "SpinningTop", "木陀螺"),
        TEXT("/Game/WJYcomponent/roomWJY1components/Meshes/SM_WJY_SpinningTop.SM_WJY_SpinningTop"), 36.f);
    Add(TEXT("M_003_SchoolBook"), NSLOCTEXT("MemoryItems", "SchoolBook", "旧课本"),
        TEXT("/Game/WJYcomponent/roomWJY1components/Meshes/SM_WJY_SchoolBook.SM_WJY_SchoolBook"), 38.f, FRotator(24.f, 0.f, 0.f));
    Add(TEXT("M_004_Letter"), NSLOCTEXT("MemoryItems", "Letter", "一封旧信"),
        TEXT("/Game/WJYcomponent/roomWJY1components/Meshes/SM_WJY_PaperSheet.SM_WJY_PaperSheet"), 36.f, FRotator(38.f, 0.f, 0.f),
        NSLOCTEXT("MemoryItems", "PostcardLine", "这字迹……好像有些熟悉。"), .5f);
    Add(TEXT("M_005_CassettePlayer"), NSLOCTEXT("MemoryItems", "CassettePlayer", "手提录音机"),
        TEXT("/Game/WJYcomponent/GrandmaLifeRooms/Online/portable_cassette_player/portable_cassette_player_1k.portable_cassette_player_1k"), 36.f);
    Add(TEXT("M_006_Camera"), NSLOCTEXT("MemoryItems", "Camera", "旧相机"),
        TEXT("/Game/WJYcomponent/GrandmaLifeRooms/Refined/Camera_01/Camera_01_2k.Camera_01_2k"), 42.f);
    Add(TEXT("M_007_FamilyPhoto"), NSLOCTEXT("MemoryItems", "FamilyPhoto", "家庭旧照片"),
        TEXT("/Game/FJHcomponent/Props/old_photo/old_photo/StaticMeshes/old_photo.old_photo"), 40.f, FRotator(35.f, 0.f, 0.f),
        NSLOCTEXT("MemoryItems", "FamilyPhotoLine", "照片里的人对我很重要……我却想不起名字。"), .4f);
    Add(TEXT("M_008_Radio"), NSLOCTEXT("MemoryItems", "Radio", "老式收音机"),
        TEXT("/Game/FJHcomponent/Props/vintage_radio_transceiver/vintage_radio_transceiver_1k/StaticMeshes/vintage_radio_transceiver.vintage_radio_transceiver"), 49.f,
        FRotator::ZeroRotator, NSLOCTEXT("MemoryItems", "RadioLine", "我记得那首歌……下一句是什么？"), .5f);
    Add(TEXT("M_009_ToyDrum"), NSLOCTEXT("MemoryItems", "ToyDrum", "小鼓"),
        TEXT("/Game/FJHcomponent/Props/toys/toy_drum/toy-drum/StaticMeshes/toy-drum.toy-drum"), 43.f);
    Add(TEXT("M_010_RiceBowl"), NSLOCTEXT("MemoryItems", "RiceBowl", "旧饭碗"),
        TEXT("/Game/FJHcomponent/Props/rice_bowl/rice_bowl/StaticMeshes/rice_bowl.rice_bowl"), 36.f);
    Add(TEXT("M_011_Glasses"), NSLOCTEXT("MemoryItems", "Glasses", "圆框眼镜"),
        TEXT("/Game/WJYcomponent/GrandmaLifeRooms/Refined/round_spectacles/round_spectacles_2k.round_spectacles_2k"), 38.f, FRotator(20.f, 0.f, 0.f));
    Add(TEXT("M_012_OilLamp"), NSLOCTEXT("MemoryItems", "OilLamp", "旧煤油灯"),
        TEXT("/Game/WJYcomponent/roomWJY1components/PolyHaven/Lantern_01/Meshes/SM_PH_Lantern_01.SM_PH_Lantern_01"), 45.f);
}

const TArray<FMemoryItemDefinition>& FMemoryItemLibrary::GetItems()
{
    static TStrongObjectPtr<UMemoryItemLibrary> Library(LoadObject<UMemoryItemLibrary>(nullptr,
        TEXT("/Game/WJYcomponent/Narrative/V13/DA_MemoryItemLibrary.DA_MemoryItemLibrary")));
    return Library.IsValid() ? Library->Items : GetDefault<UMemoryItemLibrary>()->Items;
}

const FMemoryItemDefinition* FMemoryItemLibrary::FindByID(FName ItemID)
{
    return GetItems().FindByPredicate([ItemID](const FMemoryItemDefinition& Item) { return Item.ItemID == ItemID; });
}

bool FMemoryItemLibrary::DrawWeighted(FRandomStream& Random, const TSet<FName>& ExcludedIDs, FMemoryItemDefinition& OutItem)
{
    OutItem = FMemoryItemDefinition{};
    const TArray<FMemoryItemDefinition>& Items = GetItems();
    float TotalWeight = 0.f;
    for (const FMemoryItemDefinition& Item : Items)
    {
        if (Item.IsUsable() && !ExcludedIDs.Contains(Item.ItemID))
        {
            TotalWeight += Item.SpawnWeight;
        }
    }
    if (TotalWeight <= 0.f)
    {
        return false;
    }

    float Remaining = Random.FRand() * TotalWeight;
    for (const FMemoryItemDefinition& Item : Items)
    {
        if (Item.IsUsable() && !ExcludedIDs.Contains(Item.ItemID))
        {
            OutItem = Item;
            Remaining -= Item.SpawnWeight;
            if (Remaining < 0.f)
            {
                break;
            }
        }
    }
    return !OutItem.ItemID.IsNone();
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMemoryItemLibraryTest, "MemoryAI.Narrative.SharedItemLibrary",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMemoryItemLibraryTest::RunTest(const FString&)
{
    const TArray<FMemoryItemDefinition>& Library = FMemoryItemLibrary::GetItems();
    TSet<FName> ItemIDs;
    TSet<UStaticMesh*> Meshes;
    int32 KeyCount = 0;
    int32 ItemsPerStage[3] = {};
    int32 KeysPerStage[3] = {};
    TestEqual(TEXT("There are 24 collectible memories"), Library.Num(), 24);
    for (const FMemoryItemDefinition& Item : Library)
    {
        TestTrue(*Item.ItemID.ToString(), Item.IsUsable());
        if (TestTrue(TEXT("A memory belongs to one of the three stages"), Item.Stage >= 1 && Item.Stage <= 3))
        {
            ++ItemsPerStage[Item.Stage - 1];
            KeysPerStage[Item.Stage - 1] += Item.bIsKeyMemory ? 1 : 0;
        }
        TestFalse(TEXT("All catalog memories can appear without a hidden-item unlock"), Item.bHidden);
        TestEqual(TEXT("Only key memories carry a line"), Item.bIsKeyMemory, !Item.KeyMemoryLine.IsEmpty());
        TestFalse(TEXT("Each entry has a unique ID"), ItemIDs.Contains(Item.ItemID));
        TestFalse(TEXT("Each entry has a unique mesh"), Meshes.Contains(Item.Mesh.Get()));
        ItemIDs.Add(Item.ItemID);
        Meshes.Add(Item.Mesh.Get());
        if (Item.bIsKeyMemory)
        {
            ++KeyCount;
            TestTrue(TEXT("Key memories are less common"), Item.SpawnWeight < 1.f);
        }
    }
    for (int32 Stage = 0; Stage < 3; ++Stage)
    {
        TestEqual(TEXT("Each stage has eight memories"), ItemsPerStage[Stage], 8);
        TestEqual(TEXT("Each stage has three key memories"), KeysPerStage[Stage], 3);
    }
    TestTrue(TEXT("At least six ordinary entries can populate a chapter without a key memory"), Library.Num() - KeyCount >= 6);
    TestTrue(TEXT("A minority of entries are key memories"), KeyCount > 0 && KeyCount < Library.Num() / 2);

    FRandomStream Random(1308);
    FRandomStream ReplayRandom(1308);
    TSet<FName> Excluded;
    for (int32 Draw = 0; Draw < Library.Num(); ++Draw)
    {
        FMemoryItemDefinition Item, ReplayItem;
        if (!TestTrue(TEXT("Draw succeeds while entries remain"), FMemoryItemLibrary::DrawWeighted(Random, Excluded, Item)))
        {
            return false;
        }
        TestTrue(TEXT("Replay draw succeeds"), FMemoryItemLibrary::DrawWeighted(ReplayRandom, Excluded, ReplayItem));
        TestEqual(TEXT("Seeded draws reproduce order"), Item.ItemID, ReplayItem.ItemID);
        TestFalse(TEXT("Draw never repeats an excluded ID"), Excluded.Contains(Item.ItemID));
        Excluded.Add(Item.ItemID);
    }
    FMemoryItemDefinition Item;
    TestFalse(TEXT("Library exhaustion does not reuse an item"), FMemoryItemLibrary::DrawWeighted(Random, Excluded, Item));
    return true;
}
#endif
