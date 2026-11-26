#include "MemoryLocalization.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Internationalization/Regex.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
constexpr const TCHAR* Section=TEXT("MemoryNarrativeV13");
bool bLocalizationEnglish=false;
bool bTranslationCatalogLoaded=false;
TMap<FString,FString> EnglishEntries;
TMap<FString,FString> EnglishCache;
TSet<FString> MissingTranslationsSet;
struct FTranslationTemplate
{
    FString Pattern,English;
    TArray<FString> Arguments;
};
TArray<FTranslationTemplate> Templates;

FString EscapeRegex(const FString& Value)
{
    FString Result;
    for(TCHAR C:Value)
    {
        if(FString(TEXT("\\.^$|()[]*+?{}")).Contains(FString::Chr(C)))Result+=TEXT("\\");
        Result+=C;
    }
    return Result;
}

void AddTemplate(const FString& Source,const FString& English)
{
    FTranslationTemplate Rule;Rule.English=English;
    FString Literal;
    for(int32 I=0;I<Source.Len();++I)
    {
        if(Source[I]==TEXT('{'))
        {
            int32 End=I+1;
            while(End<Source.Len() && Source[End]!=TEXT('}'))++End;
            if(End<Source.Len())
            {
                Rule.Pattern+=EscapeRegex(Literal)+TEXT("([\\s\\S]*?)");Literal.Reset();
                Rule.Arguments.Add(Source.Mid(I,End-I+1));I=End;continue;
            }
        }
        Literal+=Source[I];
    }
    if(Rule.Arguments.IsEmpty())return;
    Rule.Pattern=TEXT("^")+Rule.Pattern+EscapeRegex(Literal)+TEXT("$");
    Templates.Add(MoveTemp(Rule));
}

void LoadCatalog()
{
    if(bTranslationCatalogLoaded)return;bTranslationCatalogLoaded=true;
    FString Contents;
    if(!FFileHelper::LoadFileToString(Contents,*MemoryLocalization::CatalogPath()))
    {UE_LOG(LogTemp,Error,TEXT("MEMORY_LANGUAGE_CATALOG_MISSING %s"),*MemoryLocalization::CatalogPath());return;}
    TSharedPtr<FJsonObject> Object;
    const auto Reader=TJsonReaderFactory<>::Create(Contents);
    if(!FJsonSerializer::Deserialize(Reader,Object) || !Object.IsValid())
    {UE_LOG(LogTemp,Error,TEXT("MEMORY_LANGUAGE_CATALOG_INVALID"));return;}
    const TArray<TSharedPtr<FJsonValue>>* Entries=nullptr;
    if(!Object->TryGetArrayField(TEXT("entries"),Entries))return;
    for(const auto& Value:*Entries)
    {
        const auto Entry=Value->AsObject();FString Source,English;
        if(!Entry.IsValid() || !Entry->TryGetStringField(TEXT("source"),Source) || !Entry->TryGetStringField(TEXT("en"),English) || Source.IsEmpty() || English.IsEmpty())continue;
        EnglishEntries.Add(Source,English);AddTemplate(Source,English);
    }
    UE_LOG(LogTemp,Display,TEXT("MEMORY_LANGUAGE_CATALOG_LOADED entries=%d templates=%d"),EnglishEntries.Num(),Templates.Num());
}

FString Translate(const FString& Source,int32 Depth=0)
{
    if(!bLocalizationEnglish || Source.IsEmpty())return Source;
    LoadCatalog();
    if(const FString* Exact=EnglishEntries.Find(Source))return *Exact;
    if(const FString* Cached=EnglishCache.Find(Source))return *Cached;
    if(!MemoryLocalization::ContainsChinese(Source))return Source;
    if(Depth<3)for(const FTranslationTemplate& Rule:Templates)
    {
        FRegexMatcher Matcher(FRegexPattern(Rule.Pattern),Source);
        if(!Matcher.FindNext())continue;
        FString Result=Rule.English;
        for(int32 I=0;I<Rule.Arguments.Num();++I)
        {
            const FString Replacement=Translate(Matcher.GetCaptureGroup(I+1),Depth+1);
            Result=Result.Replace(*Rule.Arguments[I],*Replacement,ESearchCase::CaseSensitive);
        }
        EnglishCache.Add(Source,Result);return Result;
    }
    if(!MissingTranslationsSet.Contains(Source))
    {MissingTranslationsSet.Add(Source);UE_LOG(LogTemp,Warning,TEXT("MEMORY_LANGUAGE_TRANSLATION_MISSING source=%s"),*Source);}
    return Source;
}
}

namespace MemoryLocalization
{
FString CatalogPath(){return FPaths::ProjectContentDir()/TEXT("WJYcomponent/Narrative/Localization/MemoryTranslations.json");}
void Initialize(bool bReadPreference)
{
    LoadCatalog();MissingTranslationsSet.Reset();EnglishCache.Reset();bLocalizationEnglish=false;
    if(bReadPreference && GConfig)
    {FString Saved;bLocalizationEnglish=!GConfig->GetString(Section,TEXT("Language"),Saved,GGameUserSettingsIni) || Saved==TEXT("en");}
}
bool IsEnglish(){return bLocalizationEnglish;}
FString LanguageCode(){return bLocalizationEnglish?TEXT("en"):TEXT("zh-Hans");}
void SetEnglish(bool English,bool bPersist)
{
    LoadCatalog();bLocalizationEnglish=English;
    if(bPersist && GConfig)
    {GConfig->SetString(Section,TEXT("Language"),*LanguageCode(),GGameUserSettingsIni);GConfig->Flush(false,GGameUserSettingsIni);}
    UE_LOG(LogTemp,Display,TEXT("MEMORY_LANGUAGE_SELECTED language=%s persisted=%d"),*LanguageCode(),bPersist);
}
FText Text(const TCHAR* Source){return FText::FromString(Translate(Source?FString(Source):FString()));}
FText Text(const FText& Source){return FText::FromString(Translate(Source.ToString()));}
FString String(const TCHAR* Source){return Translate(Source?FString(Source):FString());}
bool ContainsChinese(const FString& Value)
{for(TCHAR C:Value)if((C>=0x3400 && C<=0x9fff) || (C>=0xf900 && C<=0xfaff))return true;return false;}
int32 TranslationCount(){LoadCatalog();return EnglishEntries.Num();}
TArray<FString> MissingTranslations(){TArray<FString> Result=MissingTranslationsSet.Array();Result.Sort();return Result;}
}
