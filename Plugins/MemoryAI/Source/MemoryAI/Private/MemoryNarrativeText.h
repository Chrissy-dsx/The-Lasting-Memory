#pragma once

#include "CoreMinimal.h"

namespace MemoryNarrativeText
{
inline int32 ChapterShadowCount(int32 Stage, int32 Difficulty)
{
    constexpr int32 Counts[][3]={{1,2,3},{2,3,5},{5,7,9}};
    return Stage>=1 && Stage<=3 ? Counts[FMath::Clamp(Difficulty,0,2)][Stage-1] : 0;
}
inline float ShadowRespawnSeconds(int32 Difficulty)
{
    return Difficulty==2?8.f:15.f;
}

struct FChapter
{
    const TCHAR* English;
    const TCHAR* Title;
    int32 Rooms;
    FName StartRoom;
    TArray<FName> Pool;
};

inline const FChapter& Chapter(int32 Number)
{
    static const FChapter Chapters[] = {
        {TEXT("CHAPTER 01  /  CHILDHOOD"), TEXT("童年 · 那些熟悉的日子"),
            4, TEXT("roomFJH1_C"), {TEXT("roomWJY1_C"), TEXT("roomWJY2_C"), TEXT("roomWJY4_C"), TEXT("roomFJH2_C"), TEXT("roomChristmas_C")}},
        {TEXT("CHAPTER 02  /  YOUTH"), TEXT("青年 · 熟悉的陌生人"),
            6, TEXT("roomWJY5_C"), {TEXT("roomWJY6_C"), TEXT("roomWJY7_C"), TEXT("roomWJY8_C"), TEXT("roomWJY3_C")}},
        {TEXT("CHAPTER 03  /  LATER LIFE"), TEXT("中老年 · 想不起的名字"),
            9, TEXT("roomWJY9_C"), {TEXT("roomWJY10_C"), TEXT("roomWJY11_C"), TEXT("roomWJY12_C"), TEXT("roomWJY3_C")}}
    };
    return Chapters[FMath::Clamp(Number, 1, 3) - 1];
}

inline constexpr const TCHAR* Opening[] = {
    TEXT("我刚才……是要找什么来着？"),
    TEXT("有一件很重要的东西。"),
    TEXT("我记得，我把它放在一个很熟悉的地方。"),
    TEXT("再找找吧。")
};
inline constexpr const TCHAR* Family[] = {
    TEXT("妈，是我，晓晓。"),
    TEXT("红烧肉我学会了，糖多放一勺。"),
    TEXT("小满说，风车的风不够的时候，我们就帮你吹。"),
    TEXT("忘记了也没关系。我们陪你，再一起看看照片。")
};
inline constexpr const TCHAR* Closing[] = {
    TEXT("原来，我一直在寻找的，不只是那些遗失的东西。"),
    TEXT("我是在寻找曾经的自己。"),
    TEXT("也许有一天，我会忘记这些故事。"),
    TEXT("但至少，我曾经拥有过它们。")
};
inline constexpr const TCHAR* Theme = TEXT("即使记忆逐渐模糊，那些曾经真实发生过的爱与陪伴，也不会因此失去意义。");
}
