#include "MemoryChapterPCG.h"
#include "MemoryLocalization.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/SoftObjectPath.h"

namespace
{
struct FPrintedMaterials
{
    TMap<FSoftObjectPath, FSoftObjectPath> ToEnglish;
    TMap<FSoftObjectPath, FSoftObjectPath> ToChinese;

    FPrintedMaterials()
    {
        const FString Path = FPaths::ProjectContentDir() / TEXT("WJYcomponent/Narrative/Localization/PrintedMaterials.json");
        FString Source;
        TSharedPtr<FJsonObject> Object;
        if (!FFileHelper::LoadFileToString(Source, *Path) ||
            !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Source), Object) || !Object.IsValid())
        {
            UE_LOG(LogTemp, Error, TEXT("Could not read printed material translations at %s"), *Path);
            return;
        }
        for (const auto& Pair : Object->Values)
        {
            const FSoftObjectPath Chinese(Pair.Key);
            const FSoftObjectPath English(Pair.Value->AsString());
            ToEnglish.Add(Chinese, English);
            ToChinese.Add(English, Chinese);
        }
    }
};
}

void AMemoryChapterPCG::RefreshPrintedLanguage()
{
    static const FPrintedMaterials Prints;
    const auto& Lookup = MemoryLocalization::IsEnglish() ? Prints.ToEnglish : Prints.ToChinese;
    // Many meshes share one print. Only resolve each distinct material once per language change.
    TMap<UMaterialInterface*, UMaterialInterface*> Replacements;
    int32 Changed = 0;
    for (AActor* Room : Rooms)
    {
        if (!IsValid(Room)) continue;
        TInlineComponentArray<UStaticMeshComponent*> Meshes;
        Room->GetComponents(Meshes, true);
        for (UStaticMeshComponent* Mesh : Meshes)
        {
            for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
            {
                UMaterialInterface* Current = Mesh->GetMaterial(Slot);
                if (!Current) continue;
                UMaterialInterface** Entry = Replacements.Find(Current);
                if (!Entry)
                {
                    const auto* Target = Lookup.Find(FSoftObjectPath(Current));
                    UMaterialInterface* Translated = Target ? Cast<UMaterialInterface>(Target->TryLoad()) : nullptr;
                    if (Target && !Translated)
                        UE_LOG(LogTemp, Error, TEXT("Missing translated printed material %s"), *Target->ToString());
                    Entry = &Replacements.Add(Current, Translated);
                }
                if (*Entry)
                {
                    Mesh->SetMaterial(Slot, *Entry);
                    ++Changed;
                }
            }
        }
    }
    UE_LOG(LogTemp, Display, TEXT("MEMORY_PRINT_LANGUAGE language=%s changed_slots=%d pairs=%d"), *MemoryLocalization::LanguageCode(), Changed, Lookup.Num());
}

