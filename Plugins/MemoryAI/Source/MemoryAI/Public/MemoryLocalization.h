#pragma once

#include "CoreMinimal.h"

/** Game-only localization. It never changes the Unreal Editor's language. */
namespace MemoryLocalization
{
    MEMORYAI_API void Initialize(bool bReadPreference=true);
    MEMORYAI_API bool IsEnglish();
    MEMORYAI_API void SetEnglish(bool bEnglish,bool bPersist=true);
    MEMORYAI_API FString LanguageCode();
    MEMORYAI_API FText Text(const TCHAR* Source);
    MEMORYAI_API FText Text(const FText& Source);
    MEMORYAI_API FString String(const TCHAR* Source);
    MEMORYAI_API bool ContainsChinese(const FString& Value);
    MEMORYAI_API int32 TranslationCount();
    MEMORYAI_API TArray<FString> MissingTranslations();
    MEMORYAI_API FString CatalogPath();
}
