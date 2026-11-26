#include "MemoryNarrativeUI.h"
#include "Algo/AnyOf.h"
#include "MemoryLocalization.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformMisc.h"
#include "InputCoreTypes.h"
#include "Misc/Paths.h"
#include "Misc/VarArgs.h"
#include "Rendering/DrawElements.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/SlateRenderer.h"
#include "HAL/PlatformTime.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#if WITH_EDITOR
#include "TextureCompiler.h"
#endif
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Styling/StyleDefaults.h"
#include "Styling/SlateStyle.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Text/SRichTextBlock.h"
#include "Internationalization/Regex.h"

namespace
{
FText Txt(const TCHAR* Value) { return MemoryLocalization::Text(Value); }

// Keep semantic phrases together on narrow collection cards.
FText CollectionCardName(const FText& Name)
{
    const FString Title = Name.ToString();
    if (Title == TEXT("日式硬壳小学生书包"))
        return FText::FromString(TEXT("日式硬壳\n小学生书包"));
    if (Title == TEXT("中式婚嫁双层提篮"))
        return FText::FromString(TEXT("中式婚嫁\n双层提篮"));
    int32 Start;
    if (!Title.FindChar(TEXT('（'), Start) || Start == 0 || !Title.EndsWith(TEXT("）")))
        return Name;
    return FText::FromString(Title.Left(Start) + TEXT("\n") + Title.Mid(Start));
}


// The catalog preserves and validates printf argument types. UE 5.6's FString::Printf
// requires a compile-time format, so translated runtime formats use the engine's
// bounded TCHAR formatter instead; no user input is interpreted as a format.
FString VARARGS LocalizedPrintf(const TCHAR* Source,...)
{
    const FString Format=MemoryLocalization::String(Source);
    TCHAR Buffer[4096];int32 Written=0;
    const TCHAR* FormatPointer=*Format;
    GET_TYPED_VARARGS_RESULT(TCHAR,Buffer,UE_ARRAY_COUNT(Buffer),UE_ARRAY_COUNT(Buffer)-1,Source,FormatPointer,Written);
    return Written>=0?FString(Buffer):Format;
}


FLinearColor Tone(uint32 RGB, float Alpha = 1.0f)
{
    FLinearColor C = FLinearColor::FromSRGBColor(FColor((RGB >> 16) & 255, (RGB >> 8) & 255, RGB & 255));
    C.A = Alpha;
    return C;
}

const FLinearColor Ink = Tone(0x30251d);
const FLinearColor Earth = Tone(0x645044);
const FLinearColor Brass = Tone(0x92704c);
const FLinearColor WhitePaper = Tone(0xfff5e4);
const FLinearColor HUDWhite = Tone(0xfff0d4, .92f);

const FSlateBrush* WhiteBrush()
{
    static const FSlateColorBrush Brush(FLinearColor::White);
    return &Brush;
}

const FSlateBrush* ThemeBrush(const TCHAR* Path, const FSlateBrush* Fallback = nullptr,
    FMargin Margin = FMargin(0), FVector2D Size = FVector2D::ZeroVector, const FBox2f& UV = FBox2f(EForceInit::ForceInit))
{
    struct FThemeTexture
    {
        TStrongObjectPtr<UTexture2D> Texture;
        FSlateBrush Brush;
    };
    static TMap<FName, TUniquePtr<FThemeTexture>> Textures;
    const FName Key(Path);
    TUniquePtr<FThemeTexture>& Entry = Textures.FindOrAdd(Key);
    if (!Entry)
    {
        Entry = MakeUnique<FThemeTexture>();
        const FString Package = Path[0] == TCHAR('/') ? FString(Path) : FString(TEXT("/Game/UI/LM_UI/")) + Path;
        const FString AssetPath = Package + TEXT(".") + FPaths::GetCleanFilename(Package);
        Entry->Texture.Reset(LoadObject<UTexture2D>(nullptr, *AssetPath));
        if (const UTexture2D* Texture = Entry->Texture.Get())
        {
            Entry->Brush.SetResourceObject(Entry->Texture.Get());
            Entry->Brush.ImageSize = Size.IsZero() ? FVector2D(Texture->GetSizeX(), Texture->GetSizeY()) : Size;
            Entry->Brush.DrawAs = Margin == FMargin(0) ? ESlateBrushDrawType::Image : ESlateBrushDrawType::Box;
            Entry->Brush.Margin = Margin;
            if(UV.bIsValid)
            {
#if WITH_EDITOR
                UTexture* Image=Entry->Texture.Get();
                FTextureCompilingManager::Get().FinishCompilation(MakeArrayView(&Image,1));
#endif
                Entry->Brush.SetUVRegion(UV);
            }
        }
    }
    return Entry->Texture.IsValid() ? &Entry->Brush : Fallback;
}

const FSlateBrush* EraPhotoBrush(int32 Index)
{
    static const TCHAR* Photos[]={
        TEXT("/Game/SYXcomponent/Narrative/Atmosphere/T_ChildhoodOpenAlbum"),
        TEXT("/Game/SYXcomponent/Narrative/Atmosphere/T_YouthAlbumPhoto"),
        TEXT("/Game/SYXcomponent/Narrative/Atmosphere/T_LaterLifeAlbumPhoto")};
    if(Index==2)return ThemeBrush(Photos[Index],nullptr,FMargin(0),FVector2D(1632,1376));
    static const FVector2D PhotoSizes[]={FVector2D(542,536),FVector2D(566,565)};
    static const FBox2f PhotoRegions[]={
        FBox2f(FVector2f(847.f/1536,253.f/1024),FVector2f(1389.f/1536,789.f/1024)),
        FBox2f(FVector2f(1017.f/1774,160.f/887),FVector2f(1583.f/1774,725.f/887))};
    return ThemeBrush(Photos[Index],nullptr,FMargin(0),PhotoSizes[Index],PhotoRegions[Index]);
}

const FSlateBrush* PaperBrush()
{
    static const FSlateRoundedBoxBrush Brush(Tone(0xf1e2c9), 9.f, Tone(0x614638), 1.f);
    return ThemeBrush(TEXT("Common/T_UI_Panel_Paper"), &Brush, FMargin(.188f), FVector2D(256, 256));
}

const FSlateBrush* MatBrush()
{
    static const FSlateRoundedBoxBrush Brush(Tone(0x221911, .82f), 7.f, Tone(0xaa8962, .55f), 1.f);
    return &Brush;
}

const FSlateBrush* KeyBrush()
{
    static const FSlateRoundedBoxBrush Brush(Tone(0x1a1511, .88f), 6.f, Tone(0xb28f62, .42f), 1.f);
    return ThemeBrush(TEXT("HUD/T_HUD_PromptPill"), &Brush, FMargin(.10f,.438f), FVector2D(160,32));
}

const FSlateBrush* HUDPlateBrush()
{
    static const FSlateRoundedBoxBrush Brush(Tone(0x19140f, .69f), 6.f, Tone(0xb28f62, .24f), 1.f);
    return &Brush;
}

const FSlateBrush* CoverBrush()
{
    static const FSlateRoundedBoxBrush Brush(Tone(0x342219), 14.f, Tone(0xa37a53), 1.5f);
    return &Brush;
}

FSlateFontInfo Font(float Size, bool bSerif = false, bool bEnglish = false)
{
    FSlateFontInfo Result;
    if (bEnglish)
    {
        Result = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Size);
        Result.LetterSpacing = 165;
        return Result;
    }
    if (MemoryLocalization::IsEnglish())
        return FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), FMath::Max(10.f,Size*.90f));
#if PLATFORM_WINDOWS
    static const FString WindowsFonts = FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR")) / TEXT("Fonts");
    static const FString Blackface = WindowsFonts / TEXT("simhei.ttf");
    static const FString Sans = WindowsFonts / TEXT("msyh.ttc");
    static const FString NotoSerif = WindowsFonts / TEXT("NotoSerifSC-VF.ttf");
    static const FString Song = WindowsFonts / TEXT("simsun.ttc");
    static const FString Serif = FPaths::FileExists(NotoSerif) ? NotoSerif : Song;
    if (bSerif && FPaths::FileExists(Serif))
        return FSlateFontInfo(Serif, Size);
    const FString& Selected = FPaths::FileExists(Blackface) ? Blackface : Sans;
    if (FPaths::FileExists(Selected))
    {
        return FSlateFontInfo(Selected, Size);
    }
#endif
    // The packaged engine core font provides a CJK fallback as well as Latin.
    return FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Size);
}

FSlateFontInfo CaptionFont(float Size, bool bChinese=false)
{
    auto Face=Font(Size,true);
#if PLATFORM_WINDOWS
    if (bChinese)
    {
        const FString Path=FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR")) / TEXT("Fonts/msyh.ttc");
        if (FPaths::FileExists(Path)) Face=FSlateFontInfo(Path,Size);
    }
#endif
    Face.OutlineSettings.OutlineSize=2;
    Face.OutlineSettings.OutlineColor=FLinearColor(.68f,.48f,.23f,.30f);
    return Face;
}

FSlateFontInfo EndingNarrationFont(float Size, const FText& Text)
{
    const FString Line=Text.ToString();
    const bool bChinese=Algo::AnyOf(Line,[](TCHAR Ch){return Ch>=0x3400 && Ch<=0x9FFF;});
    auto Face=CaptionFont(Size,bChinese);
#if PLATFORM_WINDOWS
    const FString Fonts=FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR")) / TEXT("Fonts");
    const FString Path=Fonts / (bChinese?TEXT("simkai.ttf"):TEXT("segoesc.ttf"));
    if (FPaths::FileExists(Path))
    {
        const auto Outline=Face.OutlineSettings;
        Face=FSlateFontInfo(Path,Size);
        Face.OutlineSettings=Outline;
    }
#endif
    return Face;
}

TSharedRef<STextBlock> Label(const FText& Text, float Size, FLinearColor Color = Ink, bool bSerif = false,
    bool bEnglish = false, ETextJustify::Type Justify = ETextJustify::Left)
{
    return SNew(STextBlock).Text(Text).Font(Font(Size, bSerif, bEnglish)).ColorAndOpacity(Color).Justification(Justify);
}

TSharedRef<SWidget> Rule(FLinearColor Color, float Thickness = 1.f)
{
    return SNew(SBox).HeightOverride(Thickness)
    [
        SNew(SImage).Image(WhiteBrush()).ColorAndOpacity(Color)
    ];
}

FButtonStyle MakeButtonStyle(FLinearColor Normal, FLinearColor Hover, FLinearColor Pressed, FLinearColor Border)
{
    return FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(Normal, 5.f, Border, 1.f))
        .SetHovered(FSlateRoundedBoxBrush(Hover, 5.f, Tone(0xb78b59), 1.f))
        .SetPressed(FSlateRoundedBoxBrush(Pressed, 5.f, Tone(0xb78b59), 1.f))
        .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
}

const FButtonStyle* AlbumButtonStyle(bool bPrimary, bool bWarning)
{
    auto MakeThemeButton = [](bool bMain, bool bCaution)
    {
        FButtonStyle Style = MakeButtonStyle(Tone(0xf7ebd5), Tone(0xe6cfaa), Tone(0xd8bc91), Tone(0xc9ad85));
        const FMargin Margin(.138f,.278f);
        const FVector2D Size(192,46);
        Style.SetNormal(*ThemeBrush(TEXT("Common/T_UI_Btn_Normal"), &Style.Normal, Margin, Size));
        Style.SetHovered(*ThemeBrush(TEXT("Common/T_UI_Btn_Hover"), &Style.Hovered, Margin, Size));
        Style.SetPressed(*ThemeBrush(TEXT("Common/T_UI_Btn_Pressed"), &Style.Pressed, Margin, Size));
        if (const FSlateBrush* Disabled = ThemeBrush(TEXT("Common/T_UI_Btn_Disabled"), nullptr, Margin, Size))
            Style.SetDisabled(*Disabled);
        if (bMain) Style.Normal.TintColor = Tone(0xffdf9e);
        if (bCaution)
        {
            Style.Normal.TintColor = Tone(0xeeb2a1);
            Style.Hovered.TintColor = Tone(0xffcfc0);
            Style.Pressed.TintColor = Tone(0xeeb2a1);
        }
        return Style;
    };
    static const FButtonStyle Primary = MakeThemeButton(true, false);
    static const FButtonStyle Secondary = MakeThemeButton(false, false);
    static const FButtonStyle Warning = MakeThemeButton(false, true);
    return bWarning ? &Warning : bPrimary ? &Primary : &Secondary;
}

const FButtonStyle* FlatButtonStyle()
{
    static const FButtonStyle Style = FButtonStyle()
        .SetNormal(*FStyleDefaults::GetNoBrush()).SetHovered(*FStyleDefaults::GetNoBrush())
        .SetPressed(*FStyleDefaults::GetNoBrush()).SetDisabled(*FStyleDefaults::GetNoBrush())
        .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    return &Style;
}

const FSliderStyle* ThemeSliderStyle()
{
    static const FSliderStyle Style = []
    {
        FSliderStyle Skin = FCoreStyle::Get().GetWidgetStyle<FSliderStyle>(TEXT("Slider"));
        const FSlateBrush& Track = *ThemeBrush(TEXT("Common/T_UI_Slider_Track"), &Skin.NormalBarImage,
            FMargin(.031f,0), FVector2D(128,10));
        const FSlateBrush& Thumb = *ThemeBrush(TEXT("Common/T_UI_Slider_Thumb"), &Skin.NormalThumbImage,
            FMargin(0), FVector2D(20,20));
        return Skin.SetNormalBarImage(Track).SetHoveredBarImage(Track).SetNormalThumbImage(Thumb)
            .SetHoveredThumbImage(Thumb).SetBarThickness(9.f);
    }();
    return &Style;
}

TSharedRef<SWidget> CenterPanel(const TSharedRef<SWidget>& Panel, float Width)
{
    return SNew(SBox).Padding(FMargin(24, 20))
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
            [ SNew(SBox).WidthOverride(Width)[Panel] ]
        ];
}

TSharedRef<SWidget> PaperPanel(const TSharedRef<SWidget>& Content, const FSlateBrush* Brush = nullptr)
{
    return SNew(SBorder).BorderImage(Brush ? Brush : PaperBrush()).Padding(FMargin(45, 33))[Content];
}

TSharedRef<SWidget> ScreenTint(FLinearColor Color)
{
    return SNew(SImage).Image(WhiteBrush()).ColorAndOpacity(Color);
}

TSharedRef<SWidget> ScreenArt(const TCHAR* Asset, FLinearColor Tint = FLinearColor::White)
{
    return SNew(SOverlay)
        + SOverlay::Slot()[ScreenTint(Tone(0x342219))]
        + SOverlay::Slot()[SNew(SImage).Image(ThemeBrush(Asset, CoverBrush())).ColorAndOpacity(Tint)];
}

class SAtticMenuArt final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SAtticMenuArt) : _FillViewport(false) {}
        SLATE_ARGUMENT(bool, FillViewport)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        bFillViewport=Args._FillViewport;
        Photo=ThemeBrush(TEXT("/Game/WJYcomponent/Narrative/V13/Art/T_TitleAtticCat"),nullptr,FMargin(0),FVector2D(2048,1152));
        SetVisibility(EVisibility::HitTestInvisible);
        SetClipping(EWidgetClipping::ClipToBounds);
    }
    FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
    int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,
                  int32 Layer,const FWidgetStyle& Style,bool) const override
    {
        if(!Photo)return Layer;
        const FVector2f ViewportSize=UE::Slate::CastToVector2f(G.GetLocalSize());
        const FVector2f ImageSize(2048,1152);
        const float Scale=FMath::Min(ViewportSize.X/ImageSize.X,ViewportSize.Y/ImageSize.Y);
        const FVector2f DrawSize=bFillViewport?ViewportSize:ImageSize*Scale;
        const FVector2f Corner=(ViewportSize-DrawSize)*.5f;
        const auto Paint=G.ToPaintGeometry(DrawSize,FSlateLayoutTransform(Corner));
        FSlateDrawElement::MakeBox(Out,Layer,Paint,Photo,ESlateDrawEffect::None,Style.GetColorAndOpacityTint());
        return Layer;
    }
private:
    const FSlateBrush* Photo=nullptr;
    bool bFillViewport=false;
};

TSharedRef<SWidget> TitleBackdrop(bool bFillViewport=false)
{
    return SNew(SOverlay)
        +SOverlay::Slot()[ScreenTint(FLinearColor::Black)]
        +SOverlay::Slot()[SNew(SAtticMenuArt).FillViewport(bFillViewport)];
}

FSlateFontInfo TitleFont(float Size, bool Latin, bool Italic, int32 Tracking)
{
    FSlateFontInfo Face=FCoreStyle::GetDefaultFontStyle(Italic?TEXT("Italic"):TEXT("Regular"),Size);
#if PLATFORM_WINDOWS
    static const FString Folder=FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR"))/TEXT("Fonts");
    const FString Preferred=Folder/(Latin?(Italic?TEXT("georgiai.ttf"):TEXT("georgia.ttf")):TEXT("simsun.ttc"));
    if(FPaths::FileExists(Preferred))Face=FSlateFontInfo(Preferred,Size);
#endif
    Face.LetterSpacing=Tracking;
    return Face;
}

class STitleStar final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(STitleStar) {} SLATE_END_ARGS()
    void Construct(const FArguments&) { SetVisibility(EVisibility::HitTestInvisible); }
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(16,16); }
    int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,
                  int32 Layer,const FWidgetStyle& Style,bool) const override
    {
        const FVector2f Size=UE::Slate::CastToVector2f(G.GetLocalSize());
        const FVector2f Half=Size*.5f;
        const FColor Color=(Tone(0xf4ca79)*Style.GetColorAndOpacityTint()).ToFColor(true);
        const auto& Transform=G.GetAccumulatedRenderTransform();
        TArray<FSlateVertex> Verts;
        const FVector2f Shape[]={{0,0},{0,-1},{.26f,-.26f},{1,0},{.26f,.26f},{0,1},{-.26f,.26f},{-1,0},{-.26f,-.26f}};
        for(const FVector2f Point:Shape)
            Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform,Half+Half*Point,FVector2f(.5f,.5f),Color));
        const TArray<SlateIndex> Indices={0,1,2,0,2,3,0,3,4,0,4,5,0,5,6,0,6,7,0,7,8,0,8,1};
        const auto Resource=FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("WhiteBrush"));
        FSlateDrawElement::MakeCustomVerts(Out,Layer,Resource,Verts,Indices,nullptr,0,0);
        return Layer;
    }
};

TSharedRef<SWidget> TitleStar(float Diameter)
{
    return SNew(SBox).WidthOverride(Diameter).HeightOverride(Diameter)[SNew(STitleStar)];
}

class STitleEntry final : public SButton
{
    // The gold star is also the focus indicator when navigating with the keyboard.
    TOptional<bool> OnQueryShowFocus(const EFocusCause) const override { return false; }
};

TSharedRef<SWidget> PageHeading(const TCHAR* Kicker, const TCHAR* Title)
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()[Label(Txt(Kicker), 10, Brass, false, true)]
        + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 7, 0, 13))[Label(Txt(Title), 29, Ink, true)]
        + SVerticalBox::Slot().AutoHeight()[Rule(Tone(0xc9ae87))];
}

float Unit(float Value) { return FMath::Clamp(Value, 0.f, 1.f); }

EVisibility VisibleText(const FText& Text, float Opacity = 1.f)
{
    return !Text.IsEmpty() && Opacity > .003f ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

/** A clockwise hold timer with a dark rim for bright scenery. */
class SHoldProgressRing final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SHoldProgressRing) : _Amount(0.f) {}
        SLATE_ATTRIBUTE(float, Amount)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        Amount = Args._Amount;
        ForceVolatile(true);
    }

    virtual FVector2D ComputeDesiredSize(float) const override
    {
        return FVector2D(72, 72);
    }

    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
        FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& WidgetStyle, bool) const override
    {
        const float Progress = Unit(Amount.Get());
        if (Progress <= 0.f) return Layer;

        constexpr int32 Segments = 72;
        const FVector2f Size = UE::Slate::CastToVector2f(Geometry.GetLocalSize());
        const float Diameter = FMath::Min(Size.X, Size.Y);
        const float StrokeWidth = FMath::Max(2.f, Diameter * (7.f / 72.f));
        const float RimWidth = FMath::Max(3.f, Diameter * (11.f / 72.f));
        const FVector2f Center = Size * .5f;
        const float Radius = (FMath::Min(Size.X, Size.Y) - RimWidth) * .5f - 1.f;
        const auto PointAt = [Center, Radius](float Fraction)
        {
            const float Angle = (Fraction * 2.f - .5f) * PI;
            return Center + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius;
        };

        TArray<FVector2f> Points;
        Points.Reserve(Segments + 1);
        for (int32 Index = 0; Index <= Segments; ++Index)
            Points.Add(PointAt(float(Index) / Segments));

        const FPaintGeometry Paint = Geometry.ToPaintGeometry();
        const FLinearColor Tint = WidgetStyle.GetColorAndOpacityTint();
        FSlateDrawElement::MakeLines(Out, Layer, Paint, Points, ESlateDrawEffect::None,
            FLinearColor(0.f, 0.f, 0.f, .78f) * Tint, true, RimWidth);
        FSlateDrawElement::MakeLines(Out, Layer + 1, Paint, Points, ESlateDrawEffect::None,
            FLinearColor(1.f, 1.f, 1.f, .27f) * Tint, true, StrokeWidth);

        Points.SetNum(FMath::CeilToInt(Progress * Segments) + 1, EAllowShrinking::No);
        Points.Last() = PointAt(Progress);
        FSlateDrawElement::MakeLines(Out, Layer + 2, Paint, MoveTemp(Points), ESlateDrawEffect::None,
            FLinearColor::White * Tint, true, StrokeWidth);
        return Layer + 2;
    }

private:
    TAttribute<float> Amount = 0.f;
};
}

namespace
{
/** Draws authored gaps and words whose clarity varies by chapter. */
class SMemoryMarkedText final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SMemoryMarkedText):_Stage(1),_PointSize(20.f),_WrapWidth(430.f),_Color(HUDWhite),_Alpha(1.f),_Centered(false){}
        SLATE_ATTRIBUTE(FText,Text)
        SLATE_ATTRIBUTE(int32,Stage)
        SLATE_ATTRIBUTE(float,PointSize)
        SLATE_ARGUMENT(float,WrapWidth)
        SLATE_ARGUMENT(FLinearColor,Color)
        SLATE_ATTRIBUTE(float,Alpha)
        SLATE_ARGUMENT(bool,Centered)
    SLATE_END_ARGS()
    void Construct(const FArguments& A)
    {
        Text=A._Text; Stage=A._Stage; PointSize=A._PointSize; WrapWidth=A._WrapWidth; Color=A._Color; Alpha=A._Alpha; bCentered=A._Centered;
        static const FSlateRoundedBoxBrush FallbackSmudge(Tone(0x413123, .72f), 6.f);
        LightSmudge=ThemeBrush(TEXT("Inspect/T_Inspect_BlurSmudge_L1"),&FallbackSmudge);
        DarkSmudge=ThemeBrush(TEXT("Inspect/T_Inspect_BlurSmudge_L2"),&FallbackSmudge);
        ForceVolatile(true);
    }
    enum class ERunType { Text, MarkedWord, Blank };
    struct FRun { FString Text; FVector2D At,Size; ERunType Type; int32 Index; };
    TArray<FRun> Layout(float Width,FVector2D& Desired) const
    {
        TArray<FRun> Runs;
        if(!FSlateApplication::IsInitialized()){Desired=FVector2D(Width,30);return Runs;}
        const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        const FSlateFontInfo Face=Font(PointSize.Get(),true);
        const float Line=FMath::Max(18.f,PointSize.Get()*1.52f);
        const FString Raw=Text.Get().ToString();
        const bool English=MemoryLocalization::IsEnglish();
        const float SpaceWidth=English ? Measure->Measure(FString(TEXT(" ")),Face).X : 0.f;
        float PendingSpace=0.f;
        float X=0,Y=0,MaxX=0; int32 Index=0;
        auto Add=[&](FString Chunk,ERunType Type=ERunType::Text)
        {
            if(Chunk.IsEmpty())return;
            const FVector2D Size=FVector2D(Measure->Measure(Chunk,Face));
            if(X>0 && X+PendingSpace+Size.X>Width){MaxX=FMath::Max(MaxX,X);X=0;Y+=Line;}
            else if(X>0)X+=PendingSpace;
            PendingSpace=0.f;
            Runs.Add({MoveTemp(Chunk),FVector2D(X,Y),FVector2D(Size.X,Line),Type,Index++}); X+=Size.X;
        };
        for(int32 I=0;I<Raw.Len();)
        {
            if(Raw[I]=='\n'){MaxX=FMath::Max(MaxX,X);X=0;Y+=Line;PendingSpace=0.f;++I;continue;}
            if(English && FChar::IsWhitespace(Raw[I])){PendingSpace=SpaceWidth;++I;continue;}
            constexpr TCHAR Blank = TCHAR(0x25A1); // The item catalog uses □ for an unknown word.
            if(Raw[I]==Blank)
            {
                int32 End=I+1;
                while(End<Raw.Len()&&Raw[End]==Blank)++End;
                Add(Raw.Mid(I,End-I),ERunType::Blank);I=End;continue;
            }
            if(Raw[I]==TCHAR(0x3014) || Raw[I]==TCHAR('['))
            {
                const TCHAR Close=Raw[I]==TCHAR('[')?TCHAR(']'):TCHAR(0x3015);
                int32 End=I+1; while(End<Raw.Len()&&Raw[End]!=Close)++End;
                if(End<Raw.Len()){Add(Raw.Mid(I+1,End-I-1),ERunType::MarkedWord);I=End+1;continue;}
            }
            if(English)
            {
                int32 End=I+1;
                while(End<Raw.Len() && !FChar::IsWhitespace(Raw[End]) && Raw[End]!=Blank &&
                      Raw[End]!=TCHAR('[') && Raw[End]!=TCHAR(0x3014))++End;
                Add(Raw.Mid(I,End-I));I=End;continue;
            }
            // Keep closing punctuation with the preceding CJK character at a soft wrap.
            int32 End=I+1;
            while(End<Raw.Len() && FCString::Strchr(TEXT("，。！？；：、…）】」』”’"),Raw[End]))++End;
            Add(Raw.Mid(I,End-I));I=End;
        }
        Desired=FVector2D(FMath::Min(Width,FMath::Max(MaxX,X)),Raw.IsEmpty()?0:Y+Line);
        if(bCentered && !Runs.IsEmpty())
        {
            Desired.X=Width;
            for(int32 Start=0;Start<Runs.Num();)
            {
                int32 End=Start+1;
                while(End<Runs.Num() && Runs[End].At.Y==Runs[Start].At.Y) ++End;
                const FRun& Last=Runs[End-1];
                const float Offset=FMath::Max(0.f,(Width-float(Last.At.X+Last.Size.X))*.5f);
                for(int32 Run=Start;Run<End;++Run) Runs[Run].At.X+=Offset;
                Start=End;
            }
        }
        return Runs;
    }
    virtual FVector2D ComputeDesiredSize(float) const override
    {FVector2D Desired;Layout(WrapWidth,Desired);return Desired;}
    virtual FReply OnMouseMove(const FGeometry& G,const FPointerEvent& E) override
    {
        FVector2D Desired;const auto Runs=Layout(FMath::Min(WrapWidth,float(G.GetLocalSize().X)),Desired);
        const FVector2D Mouse=G.AbsoluteToLocal(E.GetScreenSpacePosition());int32 Hover=INDEX_NONE;
        for(const FRun& R:Runs)if(R.Type==ERunType::MarkedWord&&Mouse.X>=R.At.X&&Mouse.X<=R.At.X+R.Size.X&&Mouse.Y>=R.At.Y&&Mouse.Y<=R.At.Y+R.Size.Y){Hover=R.Index;break;}
        if(Hover!=Hovered){Hovered=Hover;HoverStarted=FPlatformTime::Seconds();}
        return FReply::Unhandled();
    }
    virtual void OnMouseLeave(const FPointerEvent& E) override {Hovered=INDEX_NONE;SLeafWidget::OnMouseLeave(E);}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool) const override
    {
        FVector2D Desired;const auto Runs=Layout(FMath::Min(WrapWidth,float(G.GetLocalSize().X)),Desired);
        const FSlateFontInfo Face=Font(PointSize.Get(),true);
        const FLinearColor Tint=Style.GetColorAndOpacityTint()*FLinearColor(1.f,1.f,1.f,Unit(Alpha.Get()));
        for(const FRun& R:Runs)
        {
            const bool Hover=Hovered==R.Index;
            const bool Clear=R.Type==ERunType::Text || (R.Type==ERunType::MarkedWord &&
                (Stage.Get()<=1 || (Stage.Get()==2&&Hover&&FPlatformTime::Seconds()-HoverStarted>=1.0)));
            if(Clear)
                FSlateDrawElement::MakeText(Out,Layer,G.ToPaintGeometry(UE::Slate::CastToVector2f(R.Size),FSlateLayoutTransform(UE::Slate::CastToVector2f(R.At))),R.Text,Face,ESlateDrawEffect::None,Color*Tint);
            else
            {
                const FSlateBrush* Smudge = Stage.Get()==2 ? LightSmudge : DarkSmudge;
                const FVector2D At = R.At + FVector2D(0,PointSize.Get()*.24f);
                FSlateDrawElement::MakeBox(Out,Layer,G.ToPaintGeometry(
                    FVector2f(FMath::Max(3.f,float(R.Size.X)),PointSize.Get()*.83f),
                    FSlateLayoutTransform(UE::Slate::CastToVector2f(At))),Smudge,ESlateDrawEffect::None,Tint);
            }
        }
        return Layer;
    }
private:
    TAttribute<FText> Text;TAttribute<int32> Stage;TAttribute<float> PointSize;TAttribute<float> Alpha;
    const FSlateBrush* LightSmudge = nullptr;
    const FSlateBrush* DarkSmudge = nullptr;
    bool bCentered=false;float WrapWidth=430;FLinearColor Color=HUDWhite;int32 Hovered=INDEX_NONE;double HoverStarted=0;
};

}

void SMemoryNarrativeUI::Construct(const FArguments& InArgs)
{
    Callbacks = InArgs._Callbacks;
    Rebuild();
}

void SMemoryNarrativeUI::SetView(const FMemoryNarrativeView& InView)
{
    const bool English=MemoryLocalization::IsEnglish();
    if (InView.Mode==EMemoryNarrativeViewMode::GameplayGuide &&
        ((View.Mode!=InView.Mode && !View.bSettingsOverlay) || View.bStoryGuideUnlocked!=InView.bStoryGuideUnlocked))
        GuideTopic=0;
    const bool bRebuild = bDisplayEnglish!=English || View.Mode != InView.Mode
        || View.JournalStage != InView.JournalStage || View.bPocketView != InView.bPocketView
        || View.bTutorial != InView.bTutorial || View.bUseCatName != InView.bUseCatName || View.StageUnlocked != InView.StageUnlocked
        || View.Items.Num()!=InView.Items.Num() || View.ResultItems.Num()!=InView.ResultItems.Num()
        || (View.Mode==EMemoryNarrativeViewMode::Settings && View.Difficulty!=InView.Difficulty)
        || View.bCollectionComplete!=InView.bCollectionComplete || View.bCanReplayTrueEnding!=InView.bCanReplayTrueEnding
        || View.bStoryGuideUnlocked!=InView.bStoryGuideUnlocked
        || (InView.Mode==EMemoryNarrativeViewMode::EraAlbum && (View.bEraAlbumChoices!=InView.bEraAlbumChoices || View.EraAlbumStage!=InView.EraAlbumStage))
        || View.ConfirmAction!=InView.ConfirmAction || View.bAbandoned!=InView.bAbandoned
        || (InView.Mode == EMemoryNarrativeViewMode::Menu && View.bCanContinue != InView.bCanContinue)
        || (InView.Mode == EMemoryNarrativeViewMode::Ending && View.bShowEndingActions != InView.bShowEndingActions);
    // Keep only a translated presentation copy. The session's source text and
    // stable item IDs remain unchanged when languages are switched repeatedly.
    View = InView;bDisplayEnglish=English;
    if(!View.CatArrivalText.IsEmpty())
    {
        View.ShadowSightText=View.CatArrivalText;
        View.ShadowSightOpacity=View.CatArrivalOpacity;
    }
    const auto Present=[this,English](const FText& Text)
    {
        const FText Localized=MemoryLocalization::Text(Text);
        if(English || !View.bUseCatName)return Localized;
        FString Name=Localized.ToString();
        Name.ReplaceInline(TEXT("团子"),TEXT("猫咪"));
        return FText::FromString(Name);
    };
    for(FText* Value:{&View.Chapter,&View.ChapterSubtitle,&View.StoryText,&View.ContextText,&View.KeyText,&View.AlertText,&View.ShadowSightText,
        &View.TodayText,&View.ResultText,&View.ConfirmText})*Value=Present(*Value);
    for(auto* List:{&View.Items,&View.ResultItems})for(auto& Item:*List)
    {
        Item.bDaughterNote=Item.bDaughterNote || Item.Hint.ToString().StartsWith(TEXT("女儿的批注"));
        for(FText* Value:{&Item.Name,&Item.Hint,&Item.PickupLine,&Item.DetailLine})*Value=Present(*Value);
    }
    if (bRebuild) Rebuild();
}

bool SMemoryNarrativeUI::HasControls() const { return !Controls.IsEmpty(); }
bool SMemoryNarrativeUI::SupportsKeyboardFocus() const { return HasControls(); }

void SMemoryNarrativeUI::FocusControls()
{
    if (HasControls() && FSlateApplication::IsInitialized())
        FSlateApplication::Get().SetKeyboardFocus(Controls[View.Mode==EMemoryNarrativeViewMode::LanguageSelection && MemoryLocalization::IsEnglish() && Controls.Num()>1?1:0].Widget.Pin(), EFocusCause::SetDirectly);
}

FReply SMemoryNarrativeUI::OnFocusReceived(const FGeometry&, const FFocusEvent&)
{
    if (HasControls())
        if (const TSharedPtr<SWidget> First = Controls[View.Mode==EMemoryNarrativeViewMode::LanguageSelection && MemoryLocalization::IsEnglish() && Controls.Num()>1?1:0].Widget.Pin())
            return FReply::Handled().SetUserFocus(First.ToSharedRef(), EFocusCause::SetDirectly);
    return FReply::Unhandled();
}

FReply SMemoryNarrativeUI::OnPreviewKeyDown(const FGeometry&, const FKeyEvent& Event)
{
    if (!HasControls() || !FSlateApplication::IsInitialized()) return FReply::Unhandled();
    const FKey Key = Event.GetKey();
    const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetUserFocusedWidget(Event.GetUserIndex());
    int32 At = Controls.IndexOfByPredicate([&](const FControl& C) { return C.Widget.Pin() == Focused; });
    if (Key == EKeys::Tab || Key == EKeys::Up || Key == EKeys::Down)
    {
        const int32 Delta = (Key == EKeys::Up || (Key == EKeys::Tab && Event.IsShiftDown())) ? -1 : 1;
        if (At == INDEX_NONE) At = Delta > 0 ? -1 : 0;
        const int32 Next = (At + Delta + Controls.Num()) % Controls.Num();
        if (const TSharedPtr<SWidget> Widget = Controls[Next].Widget.Pin())
            return FReply::Handled().SetUserFocus(Widget.ToSharedRef(), EFocusCause::Navigation);
    }
    if (At != INDEX_NONE && Controls[At].Setting.IsSet() && (Key == EKeys::Left || Key == EKeys::Right))
    {
        const EMemoryNarrativeSetting Setting = Controls[At].Setting.GetValue();
        ChangeSetting(Setting, ReadSetting(Setting) + (Key == EKeys::Left ? -.05f : .05f));
        return FReply::Handled();
    }
    // SButton handles Return and Space. The gameplay controller owns Escape and E.
    return FReply::Unhandled();
}

FReply SMemoryNarrativeUI::OnMouseButtonDown(const FGeometry&,const FPointerEvent& Event)
{
    if (View.Mode==EMemoryNarrativeViewMode::Inspect && Event.GetEffectingButton()==EKeys::RightMouseButton)
        return Dispatch(EMemoryNarrativeAction::CloseInspect);
    return FReply::Unhandled();
}

void SMemoryNarrativeUI::Rebuild()
{
    Controls.Reset();
    TSharedRef<SWidget> Body = SNullWidget::NullWidget;
    TSharedRef<SWidget> Backdrop = SNullWidget::NullWidget;
    TSharedRef<SWidget> PlayHeader = SNullWidget::NullWidget;
    const auto DeskBackdrop = [] { return ScreenArt(TEXT("Background/T_BG_Desk"), FLinearColor(.92f,.92f,.92f)); };
    switch (View.Mode)
    {
        case EMemoryNarrativeViewMode::Menu:
            Body = MakeMenu();
            Backdrop = TitleBackdrop(true);
            break;
        case EMemoryNarrativeViewMode::MainCredits:
            Body = MakeMainCredits();
            Backdrop = TitleBackdrop();
            break;
        case EMemoryNarrativeViewMode::GameplayGuide:
            Body = MakeGameplayGuide();
            Backdrop = ScreenArt(TEXT("/Game/WJYcomponent/Narrative/V13/Art/T_TitleAtticCat"), FLinearColor(.42f,.42f,.42f,1.f));
            break;
        case EMemoryNarrativeViewMode::LanguageSelection:
            Body = MakeLanguageSelection();
            Backdrop = ScreenTint(Tone(0x110c09, .70f));
            break;
        case EMemoryNarrativeViewMode::EndingPreview:
            Body = MakeEndingPreview();
            Backdrop = ScreenTint(Tone(0x110c09,.76f));
            break;
        case EMemoryNarrativeViewMode::Pause:
            Body = MakePause();
            Backdrop = ScreenTint(Tone(0x110c09, .68f));
            break;
        case EMemoryNarrativeViewMode::Settings:
            Body = MakeSettings();
            Backdrop = ScreenTint(Tone(0x110c09, .72f));
            break;
        case EMemoryNarrativeViewMode::Play:
            Body = MakePlay();
            PlayHeader = MakePlayHeader();
            break;
        case EMemoryNarrativeViewMode::Story:
        case EMemoryNarrativeViewMode::Ending:
        {
            const bool bEnding = View.Mode == EMemoryNarrativeViewMode::Ending;
            Body = MakeStory(bEnding);
            Backdrop = ScreenTint(FLinearColor::Black);
            break;
        }
        case EMemoryNarrativeViewMode::AlbumOpening:
            break;
        case EMemoryNarrativeViewMode::EraAlbum:
            Body = MakeEraAlbum();
            if(View.bEraAlbumChoices)
                Backdrop = SNew(SOverlay)
                    +SOverlay::Slot()[SNew(SBackgroundBlur).BlurStrength(6.f)]
                    +SOverlay::Slot()[ScreenTint(Tone(0x000000,.40f))];
            else Backdrop = ScreenTint(FLinearColor::Black);
            break;
        case EMemoryNarrativeViewMode::ChapterLoading:
            Body = SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
                [Label(Txt(TEXT("正在陷入回忆...")),32,WhitePaper,true,false,ETextJustify::Center)];
            Backdrop = ScreenTint(FLinearColor::Black);
            break;
        case EMemoryNarrativeViewMode::ReturnConfirm:
            Body = MakeConfirm();
            Backdrop = ScreenTint(Tone(0x110c09, .76f));
            break;
        case EMemoryNarrativeViewMode::Hub:
            Body = MakeHub();
            Backdrop = DeskBackdrop();
            break;
        case EMemoryNarrativeViewMode::Journal:
            Body = MakeJournal();
            Backdrop = View.bPocketView ? ScreenTint(Tone(0x110c09, .75f)) : DeskBackdrop();
            break;
        case EMemoryNarrativeViewMode::Inspect:
            Body = MakeInspect();
            Backdrop = DeskBackdrop();
            break;
        case EMemoryNarrativeViewMode::Results:
            Body = MakeResults();
            Backdrop = DeskBackdrop();
            break;
        case EMemoryNarrativeViewMode::Calendar:
            Body = MakeCalendar();
            Backdrop = ScreenTint(Tone(0x110c09, .80f));
            break;
    }
    SetVisibility(HasControls() || View.Mode==EMemoryNarrativeViewMode::Play ? EVisibility::SelfHitTestInvisible : EVisibility::HitTestInvisible);
    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
        [Backdrop]
        + SOverlay::Slot()[PlayHeader]
        + SOverlay::Slot()
        [
            SNew(SImage).Image(ThemeBrush(TEXT("HUD/T_HUD_Vignette_White")))
            .Visibility_Lambda([this]
            {
                return View.Mode==EMemoryNarrativeViewMode::Play && (View.Threat>.003f || View.HoldProgress>.003f)
                    ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
            })
            .ColorAndOpacity_Lambda([this]
            {
                return FSlateColor(View.Threat>.003f ? Tone(0xd94732, Unit(View.Threat)*.85f)
                    : Tone(0xf7e2b8, Unit(View.HoldProgress)*.4f));
            })
        ]
        + SOverlay::Slot()
        [
            SNew(SScaleBox).Stretch(View.Mode==EMemoryNarrativeViewMode::Menu?EStretch::Fill:EStretch::ScaleToFit)
            .Visibility(View.Mode==EMemoryNarrativeViewMode::Play?EVisibility::HitTestInvisible:EVisibility::SelfHitTestInvisible)
            [SNew(SBox).WidthOverride(1920).HeightOverride(1080)[Body]]
        ]
        + SOverlay::Slot()
        [
            SNew(SImage).Image(WhiteBrush())
            .Visibility_Lambda([this] { return View.Mode!=EMemoryNarrativeViewMode::EndingPreview && !View.bSettingsOverlay && View.Fade > .003f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
            .ColorAndOpacity_Lambda([this] { return FSlateColor(FLinearColor(0, 0, 0, Unit(View.Fade))); })
        ]
    ];
    if (HasControls()) FocusControls();
}

FReply SMemoryNarrativeUI::Dispatch(EMemoryNarrativeAction Action)
{
    if (Callbacks.OnAction) Callbacks.OnAction(Action);
    return FReply::Handled();
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeButton(const FText& Text, EMemoryNarrativeAction Action, bool bPrimary, bool bWarning, FName ButtonTag)
{
    TSharedRef<SButton> Button = SNew(SButton).Tag(ButtonTag)
        .ButtonStyle(AlbumButtonStyle(bPrimary, bWarning))
        .ContentPadding(FMargin(MemoryLocalization::IsEnglish()?28.f:16.f,7.f)).HAlign(HAlign_Fill).VAlign(VAlign_Center)
        .OnClicked_Lambda([this, Action] { return Dispatch(Action); })
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Center)
            [
            SNew(STextBlock).Text(Text).Font(Font(19.f))
            .ColorAndOpacity(bWarning ? Tone(0x6a2921) : Ink)
            .Justification(ETextJustify::Center).AutoWrapText(false)
            ]
        ];
    Controls.Add({Button, {}});
    return SNew(SBox).MinDesiredHeight(46.f)[Button];
}

float SMemoryNarrativeUI::ReadSetting(EMemoryNarrativeSetting Setting) const
{
    switch (Setting)
    {
        case EMemoryNarrativeSetting::Music: return View.Music;
        case EMemoryNarrativeSetting::Effects: return View.Effects;
        case EMemoryNarrativeSetting::Sensitivity: return View.Sensitivity;
        case EMemoryNarrativeSetting::SubtitleSize: return View.SubtitleSize;
        case EMemoryNarrativeSetting::Highlight: return View.Highlight;
        case EMemoryNarrativeSetting::BobStrength: return View.BobStrength;
    }
    return 0.f;
}

void SMemoryNarrativeUI::ChangeSetting(EMemoryNarrativeSetting Setting, float Value)
{
    Value = Unit(Value);
    switch (Setting)
    {
        case EMemoryNarrativeSetting::Music: View.Music = Value; break;
        case EMemoryNarrativeSetting::Effects: View.Effects = Value; break;
        case EMemoryNarrativeSetting::Sensitivity: View.Sensitivity = Value; break;
        case EMemoryNarrativeSetting::SubtitleSize: View.SubtitleSize = Value; break;
        case EMemoryNarrativeSetting::Highlight: View.Highlight = Value; break;
        case EMemoryNarrativeSetting::BobStrength: View.BobStrength = Value; break;
    }
    if (Callbacks.OnSetting) Callbacks.OnSetting(Setting, Value);
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeSlider(const FText& Text, const FText& Hint, EMemoryNarrativeSetting Setting)
{
    TSharedRef<SSlider> Slider = SNew(SSlider)
        .Value_Lambda([this, Setting] { return Unit(ReadSetting(Setting)); })
        .StepSize(.05f).Style(ThemeSliderStyle())
        .OnValueChanged_Lambda([this, Setting](float Value) { ChangeSetting(Setting, Value); });
    Controls.Add({Slider, Setting});
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1)[Label(Text, 16)]
            + SHorizontalBox::Slot().AutoWidth()
            [
                SNew(STextBlock).Font(Font(14)).ColorAndOpacity(Earth)
                .Text_Lambda([this, Setting]
                {
                    return FText::FromString(LocalizedPrintf(TEXT("%d%%"), FMath::RoundToInt(Unit(ReadSetting(Setting)) * 100.f)));
                })
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 3, 0, 1))[Label(Hint, 12, Earth)]
        + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 5, 0, 0))[SNew(SBox).HeightOverride(22.f)[Slider]];
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeSubtitleToggle()
{
    TSharedRef<SButton> Button = SNew(SButton)
        .ButtonStyle(AlbumButtonStyle(false, false)).HAlign(HAlign_Center).ContentPadding(FMargin(17, 6))
        .OnClicked_Lambda([this] { return Dispatch(EMemoryNarrativeAction::ToggleSubtitles); })
        [
            SNew(STextBlock).Font(Font(14)).ColorAndOpacity(Ink)
            .Text_Lambda([this] { return Txt(View.bSubtitles ? TEXT("开启") : TEXT("关闭")); })
        ];
    Controls.Add({Button, {}});
    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(Txt(TEXT("字幕")), 16)]
        + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).MinDesiredWidth(92.f)[Button]];
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeLanguageSelection()
{
    TSharedRef<SVerticalBox> Content=SNew(SVerticalBox);
    Content->AddSlot().AutoHeight().HAlign(HAlign_Center)
      [SNew(STextBlock).Text(FText::FromString(TEXT("选择语言"))).Font(Font(34.f,true)).ColorAndOpacity(Ink)];
    Content->AddSlot().AutoHeight().Padding(0,5,0,0).HAlign(HAlign_Center)
      [SNew(STextBlock).Text(FText::FromString(TEXT("Choose Language"))).Font(Font(18.f,false,true)).ColorAndOpacity(Earth)];
    Content->AddSlot().AutoHeight().Padding(0,18,0,18)[Rule(Tone(0xc9ae87))];
    Content->AddSlot().AutoHeight().Padding(0,6)
      [MakeButton(FText::FromString(TEXT("简体中文")),EMemoryNarrativeAction::SelectSimplifiedChinese,!MemoryLocalization::IsEnglish())];
    Content->AddSlot().AutoHeight().Padding(0,6)
      [MakeButton(FText::FromString(TEXT("English")),EMemoryNarrativeAction::SelectEnglish,MemoryLocalization::IsEnglish())];
    Content->AddSlot().AutoHeight().Padding(0,18,0,0).HAlign(HAlign_Center)
      [SNew(STextBlock).Font(Font(15.f)).ColorAndOpacity(Earth)
        .Text(FText::FromString(TEXT("选择后继续，可在设置中更改。")))];
    Content->AddSlot().AutoHeight().Padding(0,4,0,0).HAlign(HAlign_Center)
      [SNew(STextBlock).Font(Font(14.f)).ColorAndOpacity(Earth).Justification(ETextJustify::Center)
        .Text(FText::FromString(TEXT("Choose a language to continue.\nYou can change it in Settings.")))];
    Content->AddSlot().AutoHeight().Padding(0,14,0,0).HAlign(HAlign_Center)
      [SNew(STextBlock).Text(FText::FromString(TEXT("↑ ↓  选择 / Select     Enter  确认 / Confirm"))).Font(Font(12)).ColorAndOpacity(Earth).AutoWrapText(false).Justification(ETextJustify::Center)];
    return CenterPanel(PaperPanel(Content),650);
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeMenu()
{
    const bool English=MemoryLocalization::IsEnglish();
    const FLinearColor Ivory=Tone(0xfff3d9), Gold=Tone(0xf4ca79);
    const TSharedRef<SConstraintCanvas> Canvas=SNew(SConstraintCanvas);
    auto Place=[&Canvas](float X,float Y,float W,float H,const TSharedRef<SWidget>& Item)
    {
        Canvas->AddSlot().Anchors(FAnchors(X/1920.f,Y/1080.f,(X+W)/1920.f,(Y+H)/1080.f))
            .Offset(FMargin(0))
            [
                SNew(SScaleBox).Stretch(EStretch::ScaleToFit).HAlign(HAlign_Left).VAlign(VAlign_Center)
                [SNew(SBox).WidthOverride(W).HeightOverride(H)[Item]]
            ];
    };
    const auto TitleLine=[Ivory](const TCHAR* Text,const FSlateFontInfo& Face)
    {
        return SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
            .HAlign(HAlign_Left).VAlign(VAlign_Center)
            [SNew(STextBlock).Text(FText::FromString(Text)).Font(Face).ColorAndOpacity(Ivory)
                .ShadowColorAndOpacity(Tone(0x241309,.7f)).ShadowOffset(FVector2D(1,2))];
    };
    constexpr const TCHAR* ChineseTitle=TEXT("留存的记忆");
    constexpr const TCHAR* EnglishTitle=TEXT("The Lasting Memory");
    Place(204,170,704,138,TitleLine(English?EnglishTitle:ChineseTitle,
        TitleFont(English?60.f:94.f,English,false,English?0:35)));
    Place(211,329,493,21,SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Rule(Gold,2)]
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(9,0)[TitleStar(16)]
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Rule(Gold,2)]);
    int32 Row=0;
    auto Add=[this,&Place,&Row,English,Ivory,Gold](const TCHAR* EntryTag,const FText& Caption,EMemoryNarrativeAction Action,bool Enabled=true)
    {
        TSharedRef<SButton> Entry=SNew(STitleEntry).ButtonStyle(FlatButtonStyle()).ContentPadding(0)
            .HAlign(HAlign_Left).VAlign(VAlign_Center).IsEnabled(Enabled)
            .OnClicked_Lambda([this,Action]{return Dispatch(Action);});
        Entry->SetTag(FName(EntryTag));
        const TWeakPtr<SButton> Weak=Entry;
        Entry->SetOnHovered(FSimpleDelegate::CreateLambda([Weak]
        {
            if(const auto Button=Weak.Pin();Button && Button->IsEnabled())
                FSlateApplication::Get().SetKeyboardFocus(Button,EFocusCause::Mouse);
        }));
        Entry->SetContent(SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SBox).WidthOverride(66)
                [SNew(SHorizontalBox).Visibility_Lambda([Weak]
                    {const auto B=Weak.Pin();return B && B->HasAnyUserFocus()?EVisibility::HitTestInvisible:EVisibility::Hidden;})
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[TitleStar(25)]
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2,0,0,0)
                    [SNew(SBox).WidthOverride(22)[Rule(Gold,2)]]]]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(STextBlock).Text(Caption).Font(TitleFont(English?36.f:37.f,English,false,English?10:130))
                .ColorAndOpacity(Enabled?Ivory:Tone(0xe0ccac,.67f))
                .ShadowColorAndOpacity(Tone(0x241309,.65f)).ShadowOffset(FVector2D(0,1))]);
        if(Enabled)Controls.Add({Entry,{}});
        Place(211,490+74*Row++,510,64,Entry);
    };
    if(View.bCanContinue)
        Add(TEXT("TitleContinue"),English?FText::FromString(TEXT("Continue")):Txt(TEXT("继续游戏")),EMemoryNarrativeAction::Continue);
    Add(TEXT("TitleNewGame"),Txt(TEXT("新游戏")),View.bCanContinue?EMemoryNarrativeAction::ResetSave:EMemoryNarrativeAction::Start);
    Add(TEXT("TitleGuide"),FText::FromString(English?TEXT("Gameplay Guide"):TEXT("玩法介绍")),EMemoryNarrativeAction::OpenGameplayGuide);
    Add(TEXT("TitleSettings"),Txt(TEXT("设置")),EMemoryNarrativeAction::Settings);
    Add(TEXT("TitleCredits"),Txt(TEXT("制作人员")),EMemoryNarrativeAction::OpenMainCredits);
    Add(TEXT("TitleQuit"),Txt(TEXT("退出")),EMemoryNarrativeAction::Quit);
    return Canvas;
}

namespace
{
struct FGuideChapter
{
    const TCHAR* Cn;
    const TCHAR* En;
    const TCHAR* CnText;
    const TCHAR* EnText;
    const TCHAR* Atlas;
    int32 Columns, Rows, Frames;
    float FramesPerSecond;
};
const FGuideChapter GuideChapters[] = {
    {TEXT("可以捡拾的物品"), TEXT("Collectible Items"),
     TEXT("靠近旧物并对准它。看到「E 拾起」时轻按 E；看到「按住 E 回想」时，按住直到白圈走满。左上角会显示口袋里的物品和本次目标。"),
     TEXT("Walk up to a keepsake and look at it. Tap E to pick it up, or hold E until the white ring fills when prompted to recall a memory. The slots show what you are carrying and your goal for the visit."),
     TEXT("/Game/WJYcomponent/Narrative/GameplayGuide/T_GuidePickup"),4,4,16,5.f},
    {TEXT("团子"), TEXT("Dango"),
     TEXT("团子会跟着你。听见它喵喵叫，就找找它蹲坐的地方，旁边可能有旧物。轻按 Q 呼唤；按住 Q 满 3 秒，如果它还没赶到，就会瞬移到你身边。"),
     TEXT("Dango follows you and sits beside keepsakes. When you hear her meow, follow the sound. Tap Q to call her. Hold Q for three seconds and she’ll appear beside you if she hasn’t already arrived."),
     TEXT("/Game/WJYcomponent/Narrative/GameplayGuide/T_GuideDango"),4,4,16,5.f},
    {TEXT("遗忘之影"), TEXT("The Shadow of Forgetting"),
     TEXT("绕开遗忘之影正前方的扇形。淡紫色代表巡逻，琥珀色代表警觉，红色代表追逐。"),
     TEXT("Stay outside the shadow’s cone. Pale violet means patrol, amber means alert, and red means chase."),
     TEXT("/Game/WJYcomponent/Narrative/GameplayGuide/T_GuideShadow"),4,4,16,5.f}
};

class SMemoryGuideFilm final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SMemoryGuideFilm) {} SLATE_ARGUMENT(int32, Topic) SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        const auto& Clip=GuideChapters[Args._Topic];
        FrameRate=Clip.FramesPerSecond;
        const FSlateBrush* Sheet=ThemeBrush(Clip.Atlas);
        if (!Sheet) return;
        const UTexture2D* Texture=Cast<UTexture2D>(Sheet->GetResourceObject());
        if(!Texture)return;
#if WITH_EDITOR
        // Use the source dimensions while the texture is compiling.
        const FIntPoint AtlasSize=Texture->GetImportedSize();
#else
        const FIntPoint AtlasSize(Texture->GetSizeX(),Texture->GetSizeY());
#endif
        if (AtlasSize.X<=0 || AtlasSize.Y<=0) return;
        const FVector2f Inset(.5f/AtlasSize.X,.5f/AtlasSize.Y);
        for (int32 I=0; I<Clip.Frames; ++I)
        {
            const FVector2f XY(I%Clip.Columns,I/Clip.Columns);
            const FVector2f Size(1.f/Clip.Columns,1.f/Clip.Rows);
            auto& Brush=Frames.Emplace_GetRef(*Sheet);
            Brush.SetUVRegion(FBox2f(XY*Size+Inset,(XY+FVector2f(1,1))*Size-Inset));
        }
        Started=FSlateApplication::Get().GetCurrentTime();
        RegisterActiveTimer(1.f/FrameRate,FWidgetActiveTimerDelegate::CreateSP(this,&SMemoryGuideFilm::Advance));
    }
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(800,450); }
    int32 OnPaint(const FPaintArgs&,const FGeometry& Geometry,const FSlateRect&,FSlateWindowElementList& Out,
                  int32 Layer,const FWidgetStyle& Style,bool) const override
    {
        if (Frames.IsValidIndex(Frame))
            FSlateDrawElement::MakeBox(Out,Layer,Geometry.ToPaintGeometry(),&Frames[Frame],ESlateDrawEffect::None,Style.GetColorAndOpacityTint());
        return Layer;
    }
private:
    EActiveTimerReturnType Advance(double Now,float)
    {
        Frame=FMath::FloorToInt((Now-Started)*FrameRate)%Frames.Num();
        Invalidate(EInvalidateWidgetReason::Paint);
        return EActiveTimerReturnType::Continue;
    }
    TArray<FSlateBrush> Frames;
    double Started=0.;
    float FrameRate=4.f;
    int32 Frame=0;
};
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeGameplayGuide()
{
    const bool English=MemoryLocalization::IsEnglish();
    const FLinearColor Ivory=Tone(0xfff3d9), Gold=Tone(0xf4ca79);
    auto Text=[=](const TCHAR* Value,float Size,FLinearColor Color,bool Italic=false)
    {
        return SNew(STextBlock).Text(FText::FromString(Value)).Font(TitleFont(Size,English,Italic,English?10:45))
            .ColorAndOpacity(Color).ShadowOffset(FVector2D(0,1)).ShadowColorAndOpacity(Tone(0x23130a,.7f));
    };
    const auto CatText=[bUseCatName=View.bUseCatName](const TCHAR* Line)
    {
        FString Copy(Line);
        if(bUseCatName)Copy.ReplaceInline(TEXT("团子"),TEXT("猫咪"));
        return Copy;
    };
    const auto Details=SNew(SBox);
    auto Show=[=](int32 Index)
    {
        const FGuideChapter& Topic=GuideChapters[Index];
        Details->SetContent(SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[Text(*CatText(English?Topic.En:Topic.Cn),34,Gold)]
            + SVerticalBox::Slot().AutoHeight().Padding(0,19,0,18)
            [SNew(SBox).WidthOverride(832).HeightOverride(468)
                [SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Tone(0xc2a079)).Padding(2)
                    [SNew(SMemoryGuideFilm).Tag(TEXT("GuideFilm")).Topic(Index)]]]
            + SVerticalBox::Slot().AutoHeight()
            [SNew(STextBlock).Tag(TEXT("GuideDescription")).Text(FText::FromString(CatText(English?Topic.EnText:Topic.CnText)))
                .Font(TitleFont(English?21:23,English,false,0)).ColorAndOpacity(Ivory)
                .WrapTextAt(832).LineHeightPercentage(1.25f)]);
    };
    Show(GuideTopic);
    const auto List=SNew(SVerticalBox);
    for (int32 I=0; I<UE_ARRAY_COUNT(GuideChapters); ++I)
    {
        const auto& Topic=GuideChapters[I];
        auto Button=SNew(STitleEntry).ButtonStyle(FlatButtonStyle()).ContentPadding(0).HAlign(HAlign_Left)
            .OnClicked_Lambda([this,I,Show]{GuideTopic=I;Show(I);return FReply::Handled();});
        Button->SetTag(FName(*FString::Printf(TEXT("GuideTopic%d"),I)));
        const TWeakPtr<SButton> Weak=Button;
        Button->SetContent(SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SBox).WidthOverride(51).HAlign(HAlign_Left)
                [SNew(SOverlay)
                 + SOverlay::Slot().VAlign(VAlign_Center)[SNew(SBox).Visibility_Lambda([this,I]{
                    return I==GuideTopic?EVisibility::HitTestInvisible:EVisibility::Hidden;})[TitleStar(19)]]
                 + SOverlay::Slot().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(16).Visibility_Lambda([this,I,Weak]{
                    const auto B=Weak.Pin();return I!=GuideTopic && B && (B->HasAnyUserFocus() || B->IsHovered())?
                        EVisibility::HitTestInvisible:EVisibility::Hidden;})[Rule(Gold,2)]]]]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [SNew(STextBlock).Text(FText::FromString(CatText(English?Topic.En:Topic.Cn)))
                .Font(TitleFont(English?26:30,English,false,English?0:85))
                .ColorAndOpacity_Lambda([this,I,Weak,Ivory,Gold]{
                    const auto B=Weak.Pin();return FSlateColor(I==GuideTopic || (B && (B->HasAnyUserFocus() || B->IsHovered()))?Gold:Ivory);})]);
        Controls.Add({Button,{}});
        List->AddSlot().AutoHeight().Padding(0,5)[SNew(SBox).MinDesiredHeight(67)[Button]];
    }
    const TCHAR* Close=English?TEXT("Back"):TEXT("返回");
    auto Exit=SNew(SButton).Tag(TEXT("GuideClose")).ButtonStyle(FlatButtonStyle()).HAlign(HAlign_Left).ContentPadding(FMargin(9,6))
        .OnClicked_Lambda([this]{return Dispatch(EMemoryNarrativeAction::CloseGameplayGuide);});
    const TWeakPtr<SButton> ExitWeak=Exit;
    Exit->SetContent(SNew(STextBlock).Text(FText::FromString(Close)).Font(TitleFont(English?22:25,English,false,30))
        .ColorAndOpacity_Lambda([=]{const auto B=ExitWeak.Pin();return FSlateColor(B && (B->HasAnyUserFocus() || B->IsHovered())?Gold:Ivory);}));
    Controls.Add({Exit,{}});
    return SNew(SBox).Padding(FMargin(145,112,125,96))
        [SNew(SHorizontalBox)
          + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Top).Padding(0,48,48,0)
          [SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[Text(English?TEXT("Gameplay Guide"):TEXT("玩法介绍"),English?53:66,Ivory)]
            + SVerticalBox::Slot().AutoHeight().Padding(0,16,0,12)
            [SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Rule(Gold,2)]
             +SHorizontalBox::Slot().AutoWidth().Padding(9,0)[TitleStar(15)]
             +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Rule(Gold,2)]]
            + SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(TEXT("The Lasting Memories")))
              .Font(TitleFont(23,!English,!English,110)).ColorAndOpacity(Ivory)]
            + SVerticalBox::Slot().AutoHeight().Padding(0,42,0,0)[List]
            + SVerticalBox::Slot().AutoHeight().Padding(42,22,0,0)[Exit]]
          + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Fill)
          [SNew(SBox).WidthOverride(930)
             [SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Tone(0x22150f,.94f)).Padding(36,28)
                [SNew(SScrollBox).ScrollBarVisibility(EVisibility::Visible)
                  + SScrollBox::Slot().VAlign(VAlign_Center)[Details]]]]];
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeMainCredits()
{
    const TSharedRef<SVerticalBox> Content=SNew(SVerticalBox);
    Content->AddSlot().AutoHeight()[PageHeading(TEXT("CREDITS"),TEXT("制作人员"))];
    const TCHAR* Names[] = {
        TEXT("方姝涵(Shuhan FANG)"),
        TEXT("孙雨璇(Yuxuan SUN)"),
        TEXT("丁书萱(Shuxuan DING)"),
        TEXT("付嘉豪(Jiahao FU)"),
        TEXT("王竞一(Jingyi WANG)")};
    for (const TCHAR* Name : Names)
        Content->AddSlot().AutoHeight().Padding(0,10,0,0)
            [Label(Txt(Name),23,Ink,true)];
    Content->AddSlot().AutoHeight().Padding(0,26,0,0)
        [MakeButton(Txt(TEXT("返回")),EMemoryNarrativeAction::Back,true)];
    return CenterPanel(PaperPanel(Content),560.f);
}

namespace
{
constexpr const TCHAR* EraCaptionInkTag=TEXT("<img src=\"ForgottenSelf\"/>");

FText MaskEraCaptionSelf(const FText& Caption,bool bEnglish)
{
    const FString Original=Caption.ToString();
    if(!bEnglish)return FText::FromString(Original.Replace(TEXT("我"),EraCaptionInkTag));

    static const FRegexPattern SelfWord(TEXT("\\b(?:I|me|my)\\b"));
    FRegexMatcher Word(SelfWord,Original);
    FString Masked;
    int32 PreviousEnd=0;
    while(Word.FindNext())
    {
        Masked+=Original.Mid(PreviousEnd,Word.GetMatchBeginning()-PreviousEnd);
        Masked+=EraCaptionInkTag;
        PreviousEnd=Word.GetMatchEnding();
    }
    return FText::FromString(Masked+Original.Mid(PreviousEnd));
}

const FSlateStyleSet& EraCaptionInkStyle(bool bEnglish)
{
    const auto MakeStyle=[](bool bForEnglish)
    {
        auto Style=MakeUnique<FSlateStyleSet>(bForEnglish?TEXT("EraCaptionInkEnglish"):TEXT("EraCaptionInkChinese"));
        if(const FSlateBrush* Brush=ThemeBrush(TEXT("/Game/SYXcomponent/Narrative/Atmosphere/T_ForgottenSelfInk")))
        {
            FSlateBrush InlineBrush=*Brush;
            InlineBrush.ImageSize=bForEnglish?FVector2D(31,26):FVector2D(49,39);
            Style->Set(TEXT("ForgottenSelf"),FInlineTextImageStyle().SetImage(InlineBrush).SetBaseline(-4));
        }
        return Style;
    };
    static const auto English=MakeStyle(true);
    static const auto Chinese=MakeStyle(false);
    return bEnglish?*English:*Chinese;
}
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeEraAlbum()
{
    const auto Canvas=SNew(SConstraintCanvas);
    const auto Place=[&](float X,float Y,float Width,float Height,const TSharedRef<SWidget>& Child)
    {
        Canvas->AddSlot().Anchors(FAnchors(0,0)).Alignment(FVector2D::ZeroVector)
            .Offset(FMargin(X,Y,Width,Height))[Child];
    };
    Place(0,0,1440,960,SNew(SImage)
        .Image_Lambda([this]{return View.StoryAlbumBackdrop;})
        .ColorAndOpacity_Lambda([this]{return FSlateColor(Tone(0xffffff,Unit(View.StoryAlbumOpacity)));}));
    const auto* Photo=EraPhotoBrush(FMath::Clamp(View.EraAlbumStage-1,0,2));
    if(Photo)
        Place(781,212,552,540,SNew(SBorder)
            .BorderImage(WhiteBrush()).Padding(7)
            .BorderBackgroundColor_Lambda([this]{return Tone(0xdac29e,Unit(View.StoryImageOpacity));})
            [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                [SNew(SImage).Image(Photo).ColorAndOpacity_Lambda([this]{
                    return FSlateColor(Tone(0xffffff,Unit(View.StoryImageOpacity)));})]]);
    if(View.bEraAlbumChoices)
    {
        Place(146,374,452,216,SNew(SBox).VAlign(VAlign_Center)
            [SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().Padding(54,8)
                    [MakeButton(Txt(TEXT("进入回忆")),EMemoryNarrativeAction::ConfirmEraAlbum,true,false,TEXT("EraAlbumEnter"))]
                +SVerticalBox::Slot().AutoHeight().Padding(54,8)
                    [MakeButton(Txt(TEXT("取消查看")),EMemoryNarrativeAction::CloseEraAlbum,false,false,TEXT("EraAlbumCancel"))]]);
    }
    else
    {
        const bool bEnglish=MemoryLocalization::IsEnglish();
        static const FTextBlockStyle EnglishCaption=FTextBlockStyle()
            .SetFont(CaptionFont(35)).SetColorAndOpacity(Tone(0x322019));
        static const FTextBlockStyle ChineseCaption=FTextBlockStyle()
            .SetFont(CaptionFont(42)).SetColorAndOpacity(Tone(0x322019));
        const FSlateStyleSet& InkStyle=EraCaptionInkStyle(bEnglish);
        Place(146,237,452,480,SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [SNew(SBorder).BorderImage(FStyleDefaults::GetNoBrush()).Padding(0)
                .ColorAndOpacity_Lambda([this]{return Tone(0xffffff,Unit(View.StoryOpacity));})
                [SNew(SRichTextBlock)
                    .Text_Lambda([this,bEnglish]{return MaskEraCaptionSelf(View.StoryText,bEnglish);})
                    .TextStyle(bEnglish?&EnglishCaption:&ChineseCaption)
                    .DecoratorStyleSet(&InkStyle)
                    .Decorators({SRichTextBlock::ImageDecorator()})
                    .WrapTextAt(452).Justification(ETextJustify::Center).LineHeightPercentage(1.3f)]]);
    }
    return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(SBox).WidthOverride(1440).HeightOverride(960)[Canvas]];
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeEndingPreview()
{
    return CenterPanel(PaperPanel(
        SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[PageHeading(TEXT("DEVELOPER"),TEXT("管理者模式"))]
        +SVerticalBox::Slot().AutoHeight().Padding(0,9,0,0)[Label(Txt(TEXT("选择结局会更新当前存档。")),15,Earth)]
        +SVerticalBox::Slot().AutoHeight().Padding(0,20,0,0)
        [MakeButton(Txt(TEXT("普通结局「忘却」")),EMemoryNarrativeAction::PreviewNormalEnding,true)]
        +SVerticalBox::Slot().AutoHeight().Padding(0,10,0,0)
        [MakeButton(Txt(TEXT("真结局「一直在」")),EMemoryNarrativeAction::PreviewTrueEnding)]
        +SVerticalBox::Slot().AutoHeight().Padding(0,20,0,0)
        [MakeButton(Txt(TEXT("返回")),EMemoryNarrativeAction::CloseEndingPreview)]),520.f);
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakePause()
{
    TSharedRef<SVerticalBox> Content = SNew(SVerticalBox);
    Content->AddSlot().AutoHeight()[PageHeading(TEXT("ALBUM  /  PAUSED"), TEXT("稍作停留"))];
    Content->AddSlot().AutoHeight().Padding(FMargin(0, 14, 0, 0))[MakeButton(Txt(TEXT("继续游戏")), EMemoryNarrativeAction::Resume, true)];
    Content->AddSlot().AutoHeight().Padding(FMargin(0, 8, 0, 0))[MakeButton(Txt(TEXT("放弃今天")), EMemoryNarrativeAction::Abandon)];
    Content->AddSlot().AutoHeight().Padding(FMargin(0, 8, 0, 0))[MakeButton(Txt(TEXT("脱离卡点")), EMemoryNarrativeAction::Unstuck)];
    Content->AddSlot().AutoHeight().Padding(FMargin(0, 8, 0, 0))[MakeButton(Txt(TEXT("设置")), EMemoryNarrativeAction::Settings)];
    Content->AddSlot().AutoHeight().Padding(FMargin(0, 8, 0, 0))[MakeButton(Txt(TEXT("返回主菜单")), EMemoryNarrativeAction::ReturnMain)];
    Content->AddSlot().AutoHeight().Padding(FMargin(0, 15, 0, 0))[Label(Txt(TEXT("ESC  设置")), 11, Earth)];
    return CenterPanel(PaperPanel(Content), 415.f);
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeSettings()
{
    TSharedRef<SVerticalBox> Rows=SNew(SVerticalBox);
    Rows->AddSlot().AutoHeight().Padding(0,7)
      [SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(Txt(TEXT("语言")),16)]
        +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).MinDesiredWidth(165)
          [MakeButton(FText::FromString(MemoryLocalization::IsEnglish()?TEXT("English"):TEXT("简体中文")),EMemoryNarrativeAction::OpenLanguageSelection)]]];
    const auto DifficultyButtons=SNew(SHorizontalBox);
    static const TCHAR* Labels[]={TEXT("简单"),TEXT("普通"),TEXT("困难")};
    static const FName Tags[]={TEXT("DifficultyEasy"),TEXT("DifficultyNormal"),TEXT("DifficultyHard")};
    for(int32 Index=0;Index<UE_ARRAY_COUNT(Labels);++Index)
    {
        const auto Action=static_cast<EMemoryNarrativeAction>(static_cast<int32>(EMemoryNarrativeAction::SetEasy)+Index);
        DifficultyButtons->AddSlot().FillWidth(1.f).Padding(3,0)
            [MakeButton(Txt(Labels[Index]),Action,View.Difficulty==Index,false,Tags[Index])];
    }
    Rows->AddSlot().AutoHeight().Padding(0,7)
        [SNew(SVerticalBox)
         +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,5)[Label(Txt(TEXT("难度")),16,Ink,true)]
         +SVerticalBox::Slot().AutoHeight()[DifficultyButtons]
         +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,0)[Label(Txt(TEXT("下次进入回忆时生效。")),13,Earth)]];
    Rows->AddSlot().AutoHeight().Padding(0,7)[MakeSlider(Txt(TEXT("背景音乐")),Txt(TEXT("探索、储藏室与过场音乐")),EMemoryNarrativeSetting::Music)];
    Rows->AddSlot().AutoHeight().Padding(0,7)[MakeSlider(Txt(TEXT("音效")),Txt(TEXT("环境、拾取、脚步与追逐声音")),EMemoryNarrativeSetting::Effects)];
    Rows->AddSlot().AutoHeight().Padding(0,7)[MakeSlider(Txt(TEXT("鼠标灵敏度")),Txt(TEXT("转动视角的速度")),EMemoryNarrativeSetting::Sensitivity)];
    Rows->AddSlot().AutoHeight().Padding(0,7)[MakeSubtitleToggle()];
    Rows->AddSlot().AutoHeight().Padding(0,7)[MakeSlider(Txt(TEXT("字幕大小")),Txt(TEXT("调整独白与检视台词的文字大小")),EMemoryNarrativeSetting::SubtitleSize)];
    Rows->AddSlot().AutoHeight().Padding(0,7)[MakeToggle(Txt(TEXT("镜头晃动")),EMemoryNarrativeAction::CycleBob)];
    Rows->AddSlot().AutoHeight().Padding(0,7)[MakeToggle(Txt(TEXT("故事模式")),EMemoryNarrativeAction::ToggleStoryMode)];
    Rows->AddSlot().AutoHeight().Padding(0,7)[MakeToggle(Txt(TEXT("声音可视化")),EMemoryNarrativeAction::ToggleSoundVisualization)];
    Rows->AddSlot().AutoHeight().Padding(0,12)[Rule(Tone(0xc9ae87))];
    Rows->AddSlot().AutoHeight()[Label(Txt(TEXT("操作说明")),18,Ink,true)];
    Rows->AddSlot().AutoHeight().Padding(0,8)
      [SNew(STextBlock).Text(Txt(View.bUseCatName?TEXT("WASD 移动 · Shift 跑步\n按住 Ctrl 下蹲 · 按住 Alt 慢走\nE 拾起 · 按住 E 回想\n短按 Q 呼唤猫咪 · 长按 Q 强制召唤\n按住 O 寻找最近的记忆物品\nTab 随身口袋 · ESC 设置"):TEXT("WASD 移动 · Shift 跑步\n按住 Ctrl 下蹲 · 按住 Alt 慢走\nE 拾起 · 按住 E 回想\n短按 Q 呼唤团子 · 长按 Q 召唤，3 秒内未到身边时团子会瞬移\nTab 随身口袋 · ESC 设置\n检视：左键拖动旋转 · 滚轮缩放 · 右键或 Esc 收起"))).Font(Font(15)).ColorAndOpacity(Earth).WrapTextAt(510.f).AutoWrapText(true).LineHeightPercentage(1.25f)];
    const auto Actions=SNew(SHorizontalBox);
    if(View.bSettingsCanOpenPauseMenu)
        Actions->AddSlot().FillWidth(1.f).Padding(0,0,8,0)
            [MakeButton(Txt(TEXT("打开暂停菜单")),EMemoryNarrativeAction::OpenPauseMenu,false,false,TEXT("SettingsPauseMenu"))];
    Actions->AddSlot().FillWidth(1.f)
        [MakeButton(Txt(TEXT("返回")),EMemoryNarrativeAction::Back,true)];
    return CenterPanel(PaperPanel(SNew(SVerticalBox)
      +SVerticalBox::Slot().AutoHeight()[PageHeading(TEXT("PREFERENCES"),TEXT("设置"))]
      +SVerticalBox::Slot().AutoHeight().Padding(0,12)[SNew(SBox).HeightOverride(365.f)[SNew(SScrollBox)+SScrollBox::Slot()[Rows]]]
      +SVerticalBox::Slot().AutoHeight()[Actions]),630.f);
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeConfirm()
{
    TSharedRef<SVerticalBox> Content = SNew(SVerticalBox);
    Content->AddSlot().AutoHeight()
      [SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(29,true)).ColorAndOpacity(Ink)
          .Text_Lambda([this]
          {
              return Txt(View.ConfirmAction==EMemoryNarrativeAction::ResetSave?TEXT("重新开始？"):
                  View.ConfirmAction==EMemoryNarrativeAction::Abandon?TEXT("放弃今天？"):TEXT("返回主菜单？"));
          })]
        +SVerticalBox::Slot().AutoHeight().Padding(0,13)[Rule(Tone(0xc9ae87))]
      ];
    Content->AddSlot().AutoHeight().Padding(FMargin(0, 15, 0, 20))
         [SNew(STextBlock).Font(Font(16)).ColorAndOpacity(Earth).WrapTextAt(395.f)
          .Text_Lambda([this]{return View.ConfirmText.IsEmpty()?Txt(TEXT("本次探索的进度将不会保留。")):View.ConfirmText;})];
    const TSharedRef<SWidget> Cancel = MakeButton(Txt(TEXT("取消")), EMemoryNarrativeAction::Cancel, true);
    const TSharedRef<SWidget> Confirm = MakeButton(Txt(TEXT("确认")), EMemoryNarrativeAction::ConfirmReturn, false, true);
    Content->AddSlot().AutoHeight()
    [
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1).Padding(FMargin(0, 0, 7, 0))[Cancel]
        + SHorizontalBox::Slot().FillWidth(1).Padding(FMargin(7, 0, 0, 0))[Confirm]
    ];
    return CenterPanel(PaperPanel(Content, ThemeBrush(TEXT("Common/T_UI_Panel_Dialog"), PaperBrush(),
        FMargin(.188f,.25f), FVector2D(256,192))), 485.f);
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakePlayHeader()
{
    constexpr int32 MaxSlots = 12;
    const FSlateBrush* PhotoFrame = ThemeBrush(TEXT("Inspect/T_Inspect_PhotoFrame"), PaperBrush());
    const FSlateBrush* Empty = ThemeBrush(TEXT("HUD/T_HUD_Slot_Empty"), MatBrush());
    const TSharedRef<SHorizontalBox> Progress = SNew(SHorizontalBox)
        .Visibility_Lambda([this] { return View.Target > 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; });
    for (int32 Index = 0; Index < MaxSlots; ++Index)
    {
        Progress->AddSlot().AutoWidth().Padding(FMargin(0, 0, 2, 0))
        [
            SNew(SBox).WidthOverride(68.f).HeightOverride(72.f)
            .Visibility_Lambda([this, Index]
            {
                return Index < View.Target && View.Target <= MaxSlots ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
            })
            [
                SNew(SOverlay)
                + SOverlay::Slot()
                [
                    SNew(SImage).Image_Lambda([this, Index, PhotoFrame, Empty]
                    {
                        return View.HeldImages.IsValidIndex(Index) ? PhotoFrame : Empty;
                    })
                ]
                + SOverlay::Slot().Padding(4.f, 4.f, 4.f, 8.f)
                [
                    SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                    [
                        SNew(SImage).Image_Lambda([this, Index]
                        {
                            return View.HeldImages.IsValidIndex(Index) ? View.HeldImages[Index] : nullptr;
                        })
                    ]
                ]
            ]
        ];
    }
    Progress->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(16, 0, 0, 0)
    [
        SNew(STextBlock).Font(Font(26, true)).ColorAndOpacity(HUDWhite)
        .ShadowOffset(FVector2D(1, 1)).ShadowColorAndOpacity(Tone(0x1b1109, .84f))
        .Text_Lambda([this]
        {
            const int32 Target = FMath::Max(0, View.Target);
            return FText::FromString(FString::Printf(TEXT("%d / %d"), FMath::Clamp(View.Memories, 0, Target), Target));
        })
    ];

    return SNew(SScaleBox).Stretch(EStretch::ScaleToFit).HAlign(HAlign_Left).VAlign(VAlign_Top)
        .Visibility(EVisibility::SelfHitTestInvisible)
        [
            SNew(SBox).WidthOverride(1920).HeightOverride(1080)
            [
                SNew(SOverlay)
                + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(44, 36, 0, 0)
                [Progress]
                + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
                [
                    SNew(SBox).Padding(31, 24, 0, 0)
                    .Visibility_Lambda([this]
                    {
                        return View.Target > 0 || (View.Chapter.IsEmpty() && View.ChapterSubtitle.IsEmpty())
                            ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
                    })
                    [
                        SNew(SBorder).BorderImage(HUDPlateBrush()).Padding(FMargin(14, 8, 15, 9))
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot().AutoHeight()
                            [SNew(STextBlock).Font(Font(15, false, true)).ColorAndOpacity(HUDWhite).Text_Lambda([this]{return View.Chapter;})]
                            + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
                            [SNew(STextBlock).Font(Font(23, true)).ColorAndOpacity(HUDWhite)
                               .Visibility_Lambda([this] { return VisibleText(View.ChapterSubtitle); })
                                .Text_Lambda([this]{return View.ChapterSubtitle;})]
                        ]
                    ]
                ]
            ]
        ];
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakePlay()
{
    auto HUDText = [](const TAttribute<FText>& Value, float Size, bool bSerif, bool bEnglish = false, float WrapWidth = 0.f)
    {
        return SNew(STextBlock).Text(Value).Font(Font(Size, bSerif, bEnglish)).ColorAndOpacity(HUDWhite)
            .WrapTextAt(WrapWidth).Justification(ETextJustify::Center)
            .ShadowOffset(FVector2D(1, 1)).ShadowColorAndOpacity(Tone(0x1b1109, .84f));
    };
    auto BoundText = [](auto Getter)
    {
        return TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateLambda(Getter));
    };

    const auto IsSummoning=[this]{return View.CatRecallProgress>=0.f;};
    const auto SummonVisibility=[IsSummoning]
    {
        return IsSummoning() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
    };

    return SNew(SOverlay)
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(SOverlay)
          +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
          [SNew(SBox).WidthOverride(18).HeightOverride(18)
            .Visibility_Lambda([this]{return View.bReticle && View.CatRecallProgress<0.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed;})
            [SNew(SImage).Image_Lambda([this]{return View.ContextText.IsEmpty()
                ? ThemeBrush(TEXT("HUD/T_HUD_Crosshair"), WhiteBrush())
                : ThemeBrush(TEXT("HUD/T_HUD_Crosshair_Interact"), WhiteBrush());})]]
          +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
          [SNew(SHoldProgressRing).Amount_Lambda([this,IsSummoning]
              {return IsSummoning() ? FMath::Max(.001f,View.CatRecallProgress) : View.HoldProgress;})]
          +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
          [SNew(SBox).Visibility_Lambda(SummonVisibility)
              [HUDText(FText::FromString(TEXT("Q")),22,false,true)]]
          +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
          [SNew(SBox).HeightOverride(144.f).HAlign(HAlign_Center).VAlign(VAlign_Top).Visibility_Lambda(SummonVisibility)
              [HUDText(Txt(View.bUseCatName?TEXT("召唤猫咪中"):TEXT("召唤团子中")),18,false)]]]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(FMargin(15, 95, 15, 0))
        [
            SNew(SBorder).BorderImage(ThemeBrush(TEXT("Common/T_UI_Ribbon_Red"), HUDPlateBrush(),
                FMargin(.10f,.312f), FVector2D(200,32))).Padding(FMargin(30,8))
            .Visibility_Lambda([this] { return VisibleText(View.AlertText, View.AlertOpacity); })
            .BorderBackgroundColor_Lambda([this] { return FSlateColor(FLinearColor(1, 1, 1, Unit(View.AlertOpacity))); })
            [
                SNew(STextBlock).Font(Font(20)).Justification(ETextJustify::Center).WrapTextAt(570.f)
                .Text_Lambda([this] { return View.AlertText; })
                .ColorAndOpacity_Lambda([this] { return FSlateColor(Tone(0xffcfb8, Unit(View.AlertOpacity))); })
            ]
        ]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(38, 0, 38, 58))
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
            [
                SNew(SBorder).BorderImage_Lambda([this]
                {
                    return View.bTutorial ? ThemeBrush(TEXT("Common/T_UI_Panel_Note"),PaperBrush(),
                        FMargin(.125f,.188f), FVector2D(192,256))
                        : ThemeBrush(TEXT("Common/T_UI_Toast_Bg"),KeyBrush(),FMargin(.113f,.321f),FVector2D(160,28));
                }).Padding(FMargin(25,12))
                .Visibility_Lambda([this] {
                    return View.ShadowSightText.IsEmpty()?VisibleText(View.KeyText,View.KeyOpacity):
                        VisibleText(View.ShadowSightText,View.ShadowSightOpacity);})
                .BorderBackgroundColor_Lambda([this] {
                    const float Opacity=View.ShadowSightText.IsEmpty()?View.KeyOpacity:View.ShadowSightOpacity;
                    return FSlateColor(FLinearColor(1,1,1,Unit(Opacity)));})
                [
                    SNew(SMemoryMarkedText).Text_Lambda([this] { return View.ShadowSightText.IsEmpty()?View.KeyText:View.ShadowSightText; })
                    .Stage_Lambda([this]{return View.KeyTextStage;}).PointSize_Lambda([this]{return 18.f+10.f*Unit(View.SubtitleSize);})
                    .WrapWidth(620.f).Color(View.bTutorial ? Ink : WhitePaper)
                    .Alpha_Lambda([this]{return Unit(View.ShadowSightText.IsEmpty()?View.KeyOpacity:View.ShadowSightOpacity);})
                ]
            ]
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
            [
                SNew(SBorder).BorderImage(KeyBrush()).Padding(FMargin(12, 6))
                .Visibility_Lambda([this]{return View.bCatWaitingAtItem ? EVisibility::HitTestInvisible : EVisibility::Collapsed;})
                [HUDText(Txt(View.bUseCatName?TEXT("猫咪找到了一件记忆物品，跟着猫叫声去找她吧。"):TEXT("团子找到了一件记忆物品，跟着猫叫声去找她吧。")),22,false,false,680.f)]
            ]
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0, 9, 0, 0))
            [
                SNew(SBorder).BorderImage(KeyBrush()).Padding(FMargin(12, 6))
                .Visibility_Lambda([this] { return VisibleText(View.ContextText); })
                [HUDText(BoundText([this] { return View.ContextText; }), 20, false, false, 680.f)]
            ]
        ]
        + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(FMargin(30, 19))
        [
            SNew(SBorder).BorderImage(HUDPlateBrush()).Padding(FMargin(9, 4))
            .Visibility_Lambda([this]{return View.bExploringAttic || View.Target>0 ? EVisibility::Visible : EVisibility::Collapsed;})
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(SHorizontalBox)
                    .Visibility_Lambda([this]{return View.bExploringAttic ? EVisibility::Collapsed : EVisibility::HitTestInvisible;})
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                    [HUDText(FText::FromString(TEXT("[Q]")),14,false)]
                    + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5,0,16,0)
                    [HUDText(Txt(View.bUseCatName?TEXT("猫咪"):TEXT("团子")),14,false)]
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [HUDText(BoundText([this]{return Txt(View.bExploringAttic ?
                    TEXT("Tab  图鉴    ESC  设置") : TEXT("[Tab] 口袋    [Esc] 设置"));}),14,false)]
            ]
        ];
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeStory(bool bEnding)
{
    auto StoryColor = [this](uint32 Color) { return FSlateColor(Tone(Color, Unit(View.StoryOpacity))); };
    TSharedRef<SVerticalBox> Content = SNew(SVerticalBox);
    if (bEnding)
    {
        const auto Montage=SNew(SConstraintCanvas)
            .Visibility_Lambda([this]{return View.StoryAlbumBackdrop?EVisibility::HitTestInvisible:EVisibility::Collapsed;});
        const FLinearColor AgedTints[]={Tone(0xf0dcbd),Tone(0xf4e2c8),Tone(0xe7d5b5)};
        for(int32 Index=0;Index<4;++Index)
        {
            const auto* Portrait=Index<3?EraPhotoBrush(Index):nullptr;
            const FVector2D Original=Portrait?FVector2D(Portrait->ImageSize):FVector2D(4,3);
            const FVector2D Printed=Original*FMath::Min(413./Original.X,413./Original.Y);
            const float PageCenter=Index%2==0?.26f:.74f;
            const float Margin=Index<3?8.f:0.f;
            Montage->AddSlot().Anchors(FAnchors(PageCenter,.50f)).Alignment(FVector2D(.5f,.5f))
                .Offset(FMargin(0,0,Printed.X+2*Margin,Printed.Y+2*Margin))
                [
                    SNew(SBorder).Padding(Margin).BorderImage(WhiteBrush())
                    .BorderBackgroundColor_Lambda([this,Index]{
                        return FSlateColor(Tone(0xd8bd90,Index<3?Unit(View.StoryAlbumPhotoOpacity[Index]*View.StoryAlbumOpacity):0.f));
                    })
                    [
                        SNew(SImage).Image_Lambda([this,Index,Portrait]{return Index<3?Portrait:View.StoryImage;})
                        .ColorAndOpacity_Lambda([this,Index,Tint=Index<3?AgedTints[Index]:FLinearColor::White]
                        {
                            return FSlateColor(FLinearColor(Tint.R,Tint.G,Tint.B,
                                Unit(View.StoryAlbumPhotoOpacity[Index]*View.StoryAlbumOpacity)));
                        })
                    ]
                ];
        }
        Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0, 0, 0, 15))
        [
            SNew(SBox).HeightOverride(790.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
            .Visibility_Lambda([this]{return View.StoryImage?EVisibility::HitTestInvisible:EVisibility::Collapsed;})
            [
            SNew(SBox)
            .WidthOverride_Lambda([this]()->FOptionalSize { return View.bStoryMedicalRecord?1100.f:View.StoryAlbumBackdrop?1140.f:738.f; })
            .HeightOverride_Lambda([this]()->FOptionalSize { return View.bStoryMedicalRecord?690.f:View.StoryAlbumBackdrop?754.f:558.f; })
            .Visibility_Lambda([this] { return View.StoryImage ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
            [
                SNew(SBorder).BorderImage_Lambda([this]{return View.StoryAlbumBackdrop?FStyleDefaults::GetNoBrush():MatBrush();}).Padding(FMargin(9))
                .BorderBackgroundColor_Lambda([this] { return FSlateColor(FLinearColor(1, 1, 1, Unit(View.StoryImageOpacity))); })
                [
                    SNew(SOverlay)
                    +SOverlay::Slot()
                    [
                        SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                       .Visibility_Lambda([this] { return View.StoryAlbumBackdrop?EVisibility::HitTestInvisible:EVisibility::Collapsed; })
                        [
                            SNew(SImage).Image_Lambda([this] { return View.StoryAlbumBackdrop; })
                            .ColorAndOpacity_Lambda([this] { return FSlateColor(FLinearColor(1,1,1,Unit(View.StoryAlbumOpacity))); })
                        ]
                    ]
                    +SOverlay::Slot()[Montage]
                    +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                    [
                        SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                        .Visibility_Lambda([this]{return View.StoryAlbumBackdrop?EVisibility::Collapsed:EVisibility::HitTestInvisible;})
                        [
                            SNew(SImage).Image_Lambda([this] { return View.StoryImage; })
                            .ColorAndOpacity_Lambda([this] { return FSlateColor(FLinearColor(1,1,1,Unit(View.StoryImageOpacity))); })
                        ]
                    ]
                ]
            ]
            ]
        ];
    }
    Content->AddSlot().AutoHeight().HAlign(HAlign_Center)
    [
        SNew(STextBlock).Font(Font(12, false, true)).Justification(ETextJustify::Center)
        .Text_Lambda([this] { return View.Chapter; })
        .Visibility_Lambda([this] { return VisibleText(View.Chapter); })
        .ColorAndOpacity_Lambda([StoryColor] { return StoryColor(0xcfa678); })
    ];
    Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0, 8, 0, 0))
    [
        SNew(SBox).MinDesiredHeight_Lambda([this,bEnding]()->FOptionalSize {
            return bEnding && View.StoryImage?FOptionalSize(108.f):FOptionalSize();
        }).VAlign(VAlign_Center)
        .Visibility_Lambda([this,bEnding] {
            return bEnding && View.StoryImage?EVisibility::HitTestInvisible:VisibleText(View.ChapterSubtitle);
        })
        [
            SNew(STextBlock).Font_Lambda([this,bEnding]{return bEnding?EndingNarrationFont(52.f,View.ChapterSubtitle):CaptionFont(34.f);}).Justification(ETextJustify::Center).WrapTextAt(bEnding?1080.f:750.f)
            .Text_Lambda([this] { return View.ChapterSubtitle; })
            .Visibility_Lambda([this] { return VisibleText(View.ChapterSubtitle); })
            .ColorAndOpacity_Lambda([StoryColor] { return StoryColor(0xf3e3cb); })
        ]
    ];
    Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0, 15, 0, 0))
    [
        SNew(SBox).HeightOverride_Lambda([this,bEnding]()->FOptionalSize {
            return bEnding && View.StoryImage?FOptionalSize(144.f):FOptionalSize();
        }).VAlign(VAlign_Center)
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
            .HAlign(HAlign_Center).VAlign(VAlign_Center)
            [
            SNew(SBox).WidthOverride(bEnding?1060.f:590.f).HAlign(HAlign_Center)
            [
            SNew(STextBlock).Font_Lambda([this,bEnding]{return bEnding?EndingNarrationFont(31.f+12.f*Unit(View.SubtitleSize),View.StoryText):CaptionFont(21.f+12.f*Unit(View.SubtitleSize));}).ShadowOffset(FVector2D(0,1)).ShadowColorAndOpacity(FLinearColor(.82f,.62f,.35f,.25f)).Justification(ETextJustify::Center)
            .WrapTextAt(bEnding ? 1060.f : 590.f).LineHeightPercentage(1.3f)
            .Text_Lambda([this] { return View.StoryText; })
            .Visibility_Lambda([this] { return View.StoryAlbumBackdrop?EVisibility::HitTestInvisible:VisibleText(View.StoryText); })
            .ColorAndOpacity_Lambda([StoryColor] {
                return StoryColor(0xffedcf);
            })
            ]
            ]
        ]
    ];
    if (bEnding && View.bShowEndingActions)
    {
        const TSharedRef<SWidget> Replay = MakeButton(Txt(TEXT("返回阁楼")), EMemoryNarrativeAction::ReturnHub, true);
        const TSharedRef<SWidget> Main = MakeButton(Txt(TEXT("返回主菜单")), EMemoryNarrativeAction::ReturnMain);
        const TSharedRef<SWidget> Quit = MakeButton(Txt(TEXT("退出游戏")), EMemoryNarrativeAction::Quit);
        Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0, 24, 0, 0))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0, 0, 12, 0))[SNew(SBox).MinDesiredWidth(138.f)[Replay]]
            + SHorizontalBox::Slot().AutoWidth().Padding(FMargin(0, 0, 12, 0))[SNew(SBox).MinDesiredWidth(138.f)[Main]]
            + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).MinDesiredWidth(138.f)[Quit]]
        ];
    }
    const auto Story = SNew(SBox).Padding_Lambda([this,bEnding] {
        return bEnding && View.StoryImage?FMargin(26,48,26,40):FMargin(26,18);
    })
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [SNew(SBox).WidthOverride(bEnding?1360.f:640.f)[Content]]
        ];
    if (!bEnding) return Story;
    const auto Lyric = [this](bool bCenter,int32 Index)
    {
        const auto Caption = [this,bCenter,Index](bool bChinese)
        {
            const auto Face=CaptionFont(bCenter?(bChinese?32.f:36.f):(bChinese?23.f:27.f),bChinese);
            const auto Layer = [this,bChinese,bCenter,Face,Index](int32 Width,float Opacity)
            {
                auto Glow=Face;
                Glow.OutlineSettings.OutlineSize=Width;
                Glow.OutlineSettings.OutlineColor=FLinearColor(1,1,1,Opacity);
                return SNew(STextBlock).Font(Glow).Justification(ETextJustify::Center).AutoWrapText(false)
                    .Text_Lambda([this,bChinese,Index]{return bChinese?View.EndingLyrics[Index].Chinese:View.EndingLyrics[Index].English;})
                    .ColorAndOpacity_Lambda([this,bCenter,Width,Opacity,Index]{return FSlateColor(FLinearColor(1,1,1,
                        View.EndingLyrics[Index].Opacity*(bCenter?View.CenterLyricOpacity:1.f)*(Width>0?Opacity*.49f:1.f)));});
            };
            // Scale the assembled line so the glow and the glyphs share the same layout.
            return SNew(SBox).WidthOverride(1580.f)
                [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                    .HAlign(HAlign_Center).VAlign(VAlign_Center)
                    [SNew(SOverlay)
                        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Layer(11,.11f)]
                        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Layer(7,.20f)]
                        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Layer(3,.32f)]
                        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Layer(0,1.f)]]];
        };
        return SNew(SVerticalBox)
            .Visibility_Lambda([this,bCenter,Index] {
                const auto& Layer=View.EndingLyrics[Index];
                return View.bTrueEndingPresentation && View.bEndingLyricsOnly==bCenter && Layer.Opacity>0.f?EVisibility::HitTestInvisible:EVisibility::Hidden;
            })
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Caption(false)]
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
            [SNew(SBox).Padding(FMargin(0,4,0,0)).Visibility_Lambda([]{
                return MemoryLocalization::IsEnglish()?EVisibility::Collapsed:EVisibility::HitTestInvisible;})
                [Caption(true)]];
    };
    return SNew(SOverlay)
        +SOverlay::Slot()[SNew(SBox)
            .Padding_Lambda([this]{return FMargin(0,View.bTrueEndingPresentation && !View.bEndingLyricsOnly?104.f:0.f,0,0);})
            [Story]]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0,18,0,0)[Lyric(false,0)]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0,18,0,0)[Lyric(false,1)]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Lyric(true,0)]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Lyric(true,1)];
}


namespace
{
FSlateFontInfo BookLatin(float Size,bool bItalic)
{
#if PLATFORM_WINDOWS
    const FString Face=FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR")) / TEXT("Fonts") /
        (bItalic?TEXT("georgiai.ttf"):TEXT("georgia.ttf"));
    if(FPaths::FileExists(Face))return FSlateFontInfo(Face,Size);
#endif
    return FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),Size);
}
FString StageName(int32 Stage)
{
    return MemoryLocalization::String(Stage==1 ? TEXT("童年") : Stage==2 ? TEXT("青年") : TEXT("中老年"));
}
FLinearColor StageColor(int32 Stage)
{
    return Stage==1 ? Tone(0x987044) : Stage==2 ? Tone(0x617860) : Tone(0x6e7077);
}
int32 StageCount(const TArray<int32>& Values,int32 Stage) { return Values.IsValidIndex(Stage-1)?Values[Stage-1]:0; }

class SMemoryInspectionSurface final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SMemoryInspectionSurface) {}
        SLATE_ATTRIBUTE(const FSlateBrush*,Image)
        SLATE_ARGUMENT(TFunction<void(FVector2D)>,Rotate)
        SLATE_ARGUMENT(TFunction<void(float)>,Zoom)
        SLATE_ARGUMENT(TFunction<void()>,Click)
        SLATE_ARGUMENT(TFunction<void()>,Close)
    SLATE_END_ARGS()
    void Construct(const FArguments& A)
    {
        Rotate=A._Rotate; Zoom=A._Zoom; Click=A._Click; Close=A._Close;
        ChildSlot[SNew(SImage).Image(A._Image)];
    }
    virtual FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent& E) override
    {
        if (E.GetEffectingButton()==EKeys::RightMouseButton) { if(Close)Close(); return FReply::Handled(); }
        if (E.GetEffectingButton()==EKeys::LeftMouseButton)
        { Drag=0.f; return FReply::Handled().CaptureMouse(SharedThis(this)); }
        return FReply::Unhandled();
    }
    virtual FReply OnMouseMove(const FGeometry&,const FPointerEvent& E) override
    {
        if (!HasMouseCapture()) return FReply::Unhandled();
        const FVector2D Delta=E.GetCursorDelta(); Drag+=Delta.Size();
        if (Rotate)Rotate(Delta);
        return FReply::Handled();
    }
    virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent& E) override
    {
        if (E.GetEffectingButton()==EKeys::LeftMouseButton && HasMouseCapture())
        { if(Drag<4.f && Click)Click(); return FReply::Handled().ReleaseMouseCapture(); }
        return FReply::Unhandled();
    }
    virtual FReply OnMouseWheel(const FGeometry&,const FPointerEvent& E) override
    { if(Zoom)Zoom(E.GetWheelDelta()); return FReply::Handled(); }
private:
    TFunction<void(FVector2D)> Rotate;
    TFunction<void(float)> Zoom;
    TFunction<void()> Click,Close;
    float Drag=0.f;
};
}

const FMemoryNarrativeItemView* SMemoryNarrativeUI::FindItem(FName Id,bool bResult) const
{
    const TArray<FMemoryNarrativeItemView>& Items=bResult?View.ResultItems:View.Items;
    return Items.FindByPredicate([Id](const FMemoryNarrativeItemView& Item){return Item.Id==Id;});
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeToggle(const FText& Name,EMemoryNarrativeAction Action)
{
    TSharedRef<SButton> Button=SNew(SButton).ButtonStyle(AlbumButtonStyle(false,false))
      .HAlign(HAlign_Center).ContentPadding(FMargin(15,7))
      .OnClicked_Lambda([this,Action]{return Dispatch(Action);})
      [SNew(STextBlock).Font(Font(15)).ColorAndOpacity(Ink).Text_Lambda([this,Action]
      {
          if(Action==EMemoryNarrativeAction::CycleBob)
              return Txt(View.BobStrength<.05f?TEXT("关闭"):View.BobStrength<.7f?TEXT("轻微"):TEXT("标准"));
          const bool On=Action==EMemoryNarrativeAction::ToggleStoryMode?View.bStoryMode:View.bSoundVisualization;
          return Txt(On?TEXT("开启"):TEXT("关闭"));
      })];
    Controls.Add({Button,{}});
    return SNew(SHorizontalBox)
      +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(Name,16)]
      +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).MinDesiredWidth(104)[Button]];
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeHub()
{
    const auto Canvas=SNew(SConstraintCanvas);
    auto Place=[Canvas](float X,float Y,float W,float H,const TSharedRef<SWidget>& Widget)
    {
        Canvas->AddSlot().Anchors(FAnchors(0,0)).Alignment(FVector2D::ZeroVector).Offset(FMargin(X,Y,W,H))[Widget];
    };
    auto IsOpen=[this](int32 Stage){return View.StageUnlocked.IsValidIndex(Stage-1) && View.StageUnlocked[Stage-1];};
    if(!IsOpen(SelectedHubStage))
    {
        const int32 FirstOpen=View.StageUnlocked.IndexOfByKey(true);
        SelectedHubStage=FirstOpen==INDEX_NONE?1:FirstOpen+1;
    }
    static const TCHAR* Stamps[]={TEXT("Stage/T_Stage_Stamp_Childhood"),TEXT("Stage/T_Stage_Stamp_Youth"),TEXT("Stage/T_Stage_Stamp_LaterLife")};
    static const TCHAR* English[]={TEXT("Childhood"),TEXT("Youth"),TEXT("Later Life")};
    const float HubHeadingWidth=MemoryLocalization::IsEnglish()?540.f:390.f;
    Place((1920.f-HubHeadingWidth)*.5f,62,HubHeadingWidth,70,SNew(SOverlay)
        +SOverlay::Slot()[SNew(SImage).Image(ThemeBrush(TEXT("Common/T_UI_Ribbon_Brown"),PaperBrush()))]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Label(Txt(TEXT("想起哪一段？")),MemoryLocalization::IsEnglish()?25:36,WhitePaper,true)]);

    for(int32 Stage=1;Stage<=3;++Stage)
    {
        const bool Open=IsOpen(Stage);
        const int32 Total=StageCount(View.StageTotals,Stage),Owned=StageCount(View.StageOwned,Stage);
        const auto* Portrait=EraPhotoBrush(Stage-1);
        const FVector2D Size=Portrait?FVector2D(Portrait->ImageSize):FVector2D(1,1);
        FVector2D Shown=Size*FMath::Min(360./Size.X,333./Size.Y);
        FVector2D Origin(47+(360-Shown.X)*.5,35+(333-Shown.Y)*.5);
        TSharedRef<SWidget> Photo=SNew(SImage).Image(Portrait);
        if(Stage==1 || Stage==2)
        {
            // The frame in the 400 x 540 stamp artwork surrounds these 318 x 298 texels.
            const FVector2D StampScale(456./400.,579./540.);
            Origin=FVector2D(41,41)*StampScale;
            Shown=FVector2D(318,298)*StampScale;
            Photo=SNew(SScaleBox).Stretch(EStretch::ScaleToFill)
                .HAlign(HAlign_Center).VAlign(VAlign_Center)
                .Clipping(EWidgetClipping::ClipToBounds)[Photo];
        }
        if(!Open)
        {
            Photo=SNew(SOverlay).Clipping(EWidgetClipping::ClipToBounds)
                +SOverlay::Slot()[Photo]
                +SOverlay::Slot()
                [SNew(SBackgroundBlur).BlurStrength(23.f).BlurRadius(45)
                    .Visibility(EVisibility::HitTestInvisible)];
        }
        const auto Card=SNew(SButton).Tag(FName(*FString::Printf(TEXT("HubStage%d"),Stage)))
            .ButtonStyle(FlatButtonStyle()).ContentPadding(0).IsEnabled(Open)
            .OnClicked_Lambda([this,Stage]{SelectedHubStage=Stage;return FReply::Handled();})
            [
                SNew(SOverlay)
                +SOverlay::Slot()[SNew(SImage).Image(ThemeBrush(Stamps[Stage-1],PaperBrush()))]
                +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
                .Padding(Origin.X,Origin.Y,0,0)
                [
                    SNew(SBox).WidthOverride(Shown.X).HeightOverride(Shown.Y)
                    [Photo]
                ]
                +SOverlay::Slot()[SNew(SImage).Image(ThemeBrush(TEXT("Stage/T_Stage_Stamp_Hover")))
                    .Visibility_Lambda([this,Stage,Open]{return Open && SelectedHubStage==Stage?EVisibility::HitTestInvisible:EVisibility::Collapsed;})]
                +SOverlay::Slot().VAlign(VAlign_Bottom).Padding(61,0,44,59)
                [
                    SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(SHorizontalBox)
                        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(FText::FromString(StageName(Stage)),36,Ink,true)]
                        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16,0,0,0)
                        [
                            SNew(STextBlock).Text(FText::FromString(English[Stage-1])).Font(BookLatin(26,true)).ColorAndOpacity(Earth)
                            .Visibility(MemoryLocalization::IsEnglish()?EVisibility::Collapsed:EVisibility::HitTestInvisible)
                        ]
                    ]
                    +SVerticalBox::Slot().AutoHeight().Padding(3,18,0,0)
                    [
                        SNew(SBox).Visibility(Open?EVisibility::HitTestInvisible:EVisibility::Collapsed)
                        [SNew(SHorizontalBox)
                        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                        [
                            SNew(SBox).WidthOverride(205).HeightOverride(12)
                            [SNew(SOverlay)
                            +SOverlay::Slot()[ScreenTint(Tone(0xba9c6c,.46f))]
                            +SOverlay::Slot().HAlign(HAlign_Left)
                            [SNew(SBox).WidthOverride(Total>0?205.f*FMath::Clamp(static_cast<float>(Owned)/Total,0.f,1.f):0.f)
                              [ScreenTint(Tone(0xc19431))]]]
                        ]
                        +SHorizontalBox::Slot().AutoWidth().Padding(14,0,0,0)
                        [Label(FText::FromString(FString::Printf(TEXT("%d / %d"),Owned,Total)),20,Ink,true)]]
                    ]
                    +SVerticalBox::Slot().AutoHeight().Padding(3,18,0,0)
                    [SNew(STextBlock).Text(Txt(TEXT("暂未通过"))).Font(Font(19)).ColorAndOpacity(Earth)
                        .Visibility(Stage==1 && !Open?EVisibility::HitTestInvisible:EVisibility::Collapsed)]
                ]
            ];
        if(Open)Controls.Add({Card,{}});
        const float Tilt=Stage==1?-3.f:Stage==3?3.f:0.f;
        Place(253+473*(Stage-1),213,456,579,
            SNew(SBox).RenderTransformPivot(FVector2D(.5,.5))
            .RenderTransform(FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(Tilt))))[Card]);
    }
    const auto Enter=SNew(SButton).Tag(TEXT("HubEnter")).ButtonStyle(AlbumButtonStyle(true,false)).ContentPadding(FMargin(18,10))
        .HAlign(HAlign_Center).VAlign(VAlign_Center)
        .IsEnabled_Lambda([this,IsOpen]{return IsOpen(SelectedHubStage);})
        .OnClicked_Lambda([this,IsOpen]
        {
            if(!IsOpen(SelectedHubStage))return FReply::Handled();
            constexpr EMemoryNarrativeAction JournalActions[]={EMemoryNarrativeAction::OpenChildhoodJournal,
                EMemoryNarrativeAction::OpenYouthJournal,EMemoryNarrativeAction::OpenLaterLifeJournal};
            return Dispatch(JournalActions[SelectedHubStage-1]);
        })
        [Label(Txt(TEXT("进入")),26,Ink,true)];
    if(View.StageUnlocked.Contains(true))Controls.Add({Enter,{}});
    Place(620,829,328,66,Enter);
    Place(972,829,328,66,MakeButton(Txt(TEXT("设置")),EMemoryNarrativeAction::Settings,false,false,TEXT("HubSettings")));
    Place(620,911,328,66,MakeButton(Txt(TEXT("返回主菜单")),EMemoryNarrativeAction::ReturnMain,false,false,TEXT("HubReturnMain")));
    Place(972,911,328,66,MakeButton(Txt(TEXT("保存并退出")),EMemoryNarrativeAction::SaveAndQuit,false,false,TEXT("HubSaveAndQuit")));

    if(View.bCanReplayTrueEnding)
        Place(796,994,328,55,MakeButton(Txt(TEXT("重看「一直在」")),EMemoryNarrativeAction::ReplayTrueEnding,
            false,false,TEXT("HubReplayTrueEnding")));
    const auto Return=SNew(SButton).ButtonStyle(FlatButtonStyle()).ContentPadding(0)
        .OnClicked_Lambda([this]{return Dispatch(EMemoryNarrativeAction::Resume);})
        [SNew(SOverlay)
        +SOverlay::Slot()[SNew(SImage).Image(ThemeBrush(TEXT("Common/T_UI_Btn_BackVertical"),CoverBrush()))]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [Label(MemoryLocalization::IsEnglish()?Txt(TEXT("返回")):FText::FromString(TEXT("返\n回")),24,WhitePaper,true,false,ETextJustify::Center)]];
    Controls.Add({Return,{}});
    Place(1781,444,95,203,Return);
    return Canvas;
}
TSharedRef<SWidget> SMemoryNarrativeUI::MakeItemCard(FName Id,bool bResult)
{
    const float CardWidth=bResult ? 332.f : 256.f;
    const float SideInset=bResult ? 46.f : 36.f;
    const float TextWidth=CardWidth-2.f*SideInset;
    const bool Exists=FindItem(Id,bResult)!=nullptr;
    TSharedRef<SButton> Card=SNew(SButton).ButtonStyle(FlatButtonStyle()).ContentPadding(0)
      .IsEnabled(Exists)
      .OnClicked_Lambda([this,Id]
      {
          if(Callbacks.OnItemSelected)Callbacks.OnItemSelected(Id);
          return FReply::Handled();
      });
    const TWeakPtr<SButton> WeakCard = Card;
    Card->SetContent(SNew(SBorder)
      .BorderImage_Lambda([this,Id,bResult]
      {
          const auto* Item=FindItem(Id,bResult);
          const TCHAR* Path = TEXT("Codex/T_Codex_Slot_Normal");
          if(bResult) Path = TEXT("Result/T_Result_ItemCard");
          else if(!Item) Path = TEXT("Codex/T_Codex_Slot_Empty");
          else if(Item->bHidden && !Item->bUnlocked) Path = TEXT("Codex/T_Codex_Slot_Locked");
          else if(!Item->bOwned && !Item->bHeld) Path = TEXT("Codex/T_Codex_Slot_Empty");
          else if(Item->bKey) Path = TEXT("Codex/T_Codex_Slot_Key");
          else if(Item->bHidden) Path = TEXT("Codex/T_Codex_Slot_Hidden");
          return ThemeBrush(Path,PaperBrush(),FMargin(0),FVector2D(128,150));
      })
      .BorderBackgroundColor_Lambda([WeakCard]
      {
          const TSharedPtr<SButton> Button = WeakCard.Pin();
          return FSlateColor(Button && (Button->IsHovered() || Button->HasAnyUserFocus()) ? Tone(0xffdf9e) : FLinearColor::White);
      })
      .Padding(SideInset,22,SideInset,26)
      [SNew(SVerticalBox)
        +SVerticalBox::Slot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(SBox).HeightOverride(bResult?122.f:96.f).WidthOverride(bResult?190.f:152.f)
          [SNew(SOverlay)
            +SOverlay::Slot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
              [SNew(SImage).Image_Lambda([this,Id,bResult]{const auto* I=FindItem(Id,bResult);return I&&(I->bOwned||I->bHeld||I->bUnlocked)?I->Image:nullptr;})
                .Visibility_Lambda([this,Id,bResult]{const auto* I=FindItem(Id,bResult);return I&&(I->bOwned||I->bHeld||I->bUnlocked)&&I->Image?EVisibility::HitTestInvisible:EVisibility::Collapsed;})]]
            +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
              [SNew(STextBlock).Font(Font(27,true)).ColorAndOpacity(Brass)
                .Visibility_Lambda([this,Id,bResult]{const auto* I=FindItem(Id,bResult);return I&&(I->bOwned||I->bHeld||I->bUnlocked)&&I->Image?EVisibility::Collapsed:EVisibility::HitTestInvisible;})
                .Text_Lambda([this,Id,bResult]
                {const auto* I=FindItem(Id,bResult);return Txt(!I?TEXT("·"):I->bHidden&&!I->bUnlocked?TEXT("？"):(I->bOwned||I->bHeld)?TEXT("忆"):TEXT("未获得"));})]
          ]]
        +SVerticalBox::Slot().AutoHeight().Padding(0,5,0,3)
          [SNew(SBox).HeightOverride(bResult?78.f:68.f).VAlign(VAlign_Center)
           [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Center)
           [SNew(STextBlock).Font(Font(21,true)).ColorAndOpacity(Ink).WrapTextAt(TextWidth)
            .Justification(ETextJustify::Center)
            .Text_Lambda([this,Id,bResult]
            {const auto* I=FindItem(Id,bResult);return !I?FText::GetEmpty():(I->bOwned||I->bHeld)?CollectionCardName(I->Name):I->bHidden&&!I->bUnlocked?Txt(TEXT("尚未解锁")):I->Hint;})]]]
        +SVerticalBox::Slot().AutoHeight()
          [SNew(SBox).HeightOverride(52).VAlign(VAlign_Center)
           [SNew(STextBlock).Font(Font(15)).ColorAndOpacity(Earth).Justification(ETextJustify::Center).WrapTextAt(TextWidth)
            .Text_Lambda([this,Id,bResult]
            {
                const auto* I=FindItem(Id,bResult);if(!I)return FText::GetEmpty();
                TArray<FString> Tags;
                if(I->bNew)Tags.Add(MemoryLocalization::String(TEXT("新")));
                if(I->bKey)Tags.Add(MemoryLocalization::String(TEXT("关键记忆")));
                else if(I->bHidden)Tags.Add(MemoryLocalization::String(TEXT("隐藏记忆")));
                FString Status=FString::Join(Tags,TEXT(" · "));
                if(I->bDetailFound)
                {
                    if(!Status.IsEmpty())Status+=TEXT("\n");
                    Status+=MemoryLocalization::String(TEXT("细节已发现"));
                }
                return FText::FromString(Status);
            })]]
      ]);
    if(Exists)Controls.Add({Card,{}});
    return SNew(SBox).WidthOverride(CardWidth).HeightOverride(bResult?318.f:265.f)[Card];
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeJournal()
{
    TArray<FName> Ids;
    for(const auto& Item:View.Items)
        if(View.bPocketView?Item.bHeld:Item.Stage==View.JournalStage)Ids.Add(Item.Id);

    if(View.bPocketView)
    {
        const auto Grid=SNew(SUniformGridPanel).SlotPadding(6);
        for(int32 I=0;I<FMath::Max(4,Ids.Num());++I)
            Grid->AddSlot(I%4,I/4)[MakeItemCard(Ids.IsValidIndex(I)?Ids[I]:NAME_None)];
        return CenterPanel(PaperPanel(SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[Label(Txt(TEXT("随身口袋")),30,Ink,true)]
            +SVerticalBox::Slot().AutoHeight().Padding(0,14)
            [SNew(SBox).HeightOverride(320)[SNew(SScrollBox)+SScrollBox::Slot().HAlign(HAlign_Center)[Grid]]]
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
            [SNew(SBox).MinDesiredWidth(260)[MakeButton(Txt(TEXT("返回")),EMemoryNarrativeAction::Back,true)]]),1220);
    }

    const auto Canvas=SNew(SConstraintCanvas);
    auto Place=[Canvas](float X,float Y,float W,float H,const TSharedRef<SWidget>& Widget)
    {
        Canvas->AddSlot().Anchors(FAnchors(0,0)).Alignment(FVector2D::ZeroVector).Offset(FMargin(X,Y,W,H))[Widget];
    };
    auto ChangeStage=[this](int32 Stage)
    {
        if(Stage!=View.JournalStage && Stage>=1 && Stage<=3)
        {
            View.JournalStage=Stage;
            if(Callbacks.OnJournalStageSelected)Callbacks.OnJournalStageSelected(Stage);
            Rebuild();
        }
        return FReply::Handled();
    };
    constexpr float BookX = 170.f, BookY = 55.f, BookWidth = 1600.f, BookHeight = 914.f;
    // The printed sheets are inset from the cover and separated by a gutter.
    constexpr float PageCentersX[] = {BookX + BookWidth * .265f, BookX + BookWidth * .735f};
    constexpr float PageCenterY = BookY + BookHeight * .5f;
    constexpr float CardWidth = 246.f, CardHeight = 252.f;
    constexpr float ColumnStep = 278.f, RowStep = 285.f;
    constexpr int32 Columns = 2;
    Place(BookX,BookY,BookWidth,BookHeight,SNew(SImage).Image(ThemeBrush(TEXT("Codex/T_Codex_Book_Bg"),PaperBrush())));
    const int32 PerPage=FMath::DivideAndRoundUp(Ids.Num(),2);
    for(int32 Index=0;Index<Ids.Num();++Index)
    {
        const FName Id=Ids[Index];
        const auto* Item=FindItem(Id);
        if(!Item)continue;
        const bool Known=Item->bHeld || Item->bOwned;
        const bool Locked=!Item->bUnlocked;
        const bool Key=Item->bKey;
        const auto Card=SNew(SButton).Tag(Id).ButtonStyle(FlatButtonStyle()).ContentPadding(0)
            .Cursor(Known ? EMouseCursor::Hand : EMouseCursor::Default)
            .IsFocusable(Known)
            .OnClicked_Lambda([this,Id,Known]{if(Known && Callbacks.OnItemSelected)Callbacks.OnItemSelected(Id);return FReply::Handled();})
            [
                SNew(SOverlay)
                +SOverlay::Slot()[SNew(SImage).Image(ThemeBrush(
                    Key?TEXT("Codex/T_Codex_Slot_Key"):Locked?TEXT("Codex/T_Codex_Slot_Locked"):
                    Item->bHidden?TEXT("Codex/T_Codex_Slot_Hidden"):TEXT("Codex/T_Codex_Slot_Normal"),PaperBrush()))]
                +SOverlay::Slot().Padding(22,16,22,98)
                [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SImage)
                    .Image(Known ? Item->Image : (Item->BookIcon ? Item->BookIcon : Item->Image))
                    .ColorAndOpacity(Known ? FLinearColor::White : Tone(0x947957))]]
                +SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Bottom).Padding(34,0,34,33)
                [
                    SNew(SBox).HeightOverride(70).VAlign(VAlign_Center)
                    [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Center)
                    [SNew(STextBlock).Text(Known?CollectionCardName(Item->Name):Locked?Txt(TEXT("隐藏记忆")):FText::FromString(TEXT("? ? ?")))
                    .Font(Font(19,true)).ColorAndOpacity(Known?Ink:Earth).WrapTextAt(CardWidth-68).Justification(ETextJustify::Center)]]
                ]
                +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0,1,0,0)
                [
                    SNew(SBox).WidthOverride(41).HeightOverride(41)
                    .Visibility(Key||Item->bHidden?EVisibility::HitTestInvisible:EVisibility::Collapsed)
                    [SNew(SImage).Image(ThemeBrush(Key?TEXT("Codex/T_Codex_Badge_Key"):TEXT("Codex/T_Codex_Badge_Hidden")))]
                ]
                +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(0,8,0,0)
                [
                    SNew(SBox).WidthOverride(75).HeightOverride(29).Visibility(Item->bNew?EVisibility::HitTestInvisible:EVisibility::Collapsed)
                    [SNew(SOverlay)
                      +SOverlay::Slot()[SNew(SImage).Image(ThemeBrush(TEXT("Codex/T_Codex_Tag_New")))]
                      +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Label(Txt(TEXT("新")),14,WhitePaper,true)]]
                ]
            ];
        if(Known)Controls.Add({Card,{}});
        const int32 Page = Index / PerPage;
        const int32 Position = Index % PerPage;
        const int32 CountOnPage = FMath::Min(PerPage, Ids.Num() - Page * PerPage);
        const int32 Row = Position / Columns;
        const int32 ColumnsInRow = FMath::Min(Columns, CountOnPage - Row * Columns);
        const int32 Rows = FMath::DivideAndRoundUp(CountOnPage, Columns);
        const float RowWidth = CardWidth + (ColumnsInRow - 1) * ColumnStep;
        const float GridHeight = CardHeight + (Rows - 1) * RowStep;
        const float X = PageCentersX[Page] - RowWidth * .5f + (Position % Columns) * ColumnStep;
        const float Y = PageCenterY - GridHeight * .5f + Row * RowStep;
        Place(X,Y,CardWidth,CardHeight,Card);
    }

    static const TCHAR* TabArt[][2]={
        {TEXT("Codex/T_Codex_Tab_Childhood_Normal"),TEXT("Codex/T_Codex_Tab_Childhood_Selected")},
        {TEXT("Codex/T_Codex_Tab_Youth_Normal"),TEXT("Codex/T_Codex_Tab_Youth_Selected")},
        {TEXT("Codex/T_Codex_Tab_LaterLife_Normal"),TEXT("Codex/T_Codex_Tab_LaterLife_Selected")}};
    for(int32 Stage=1;Stage<=3;++Stage)
    {
        const auto Tab=SNew(SButton).ButtonStyle(FlatButtonStyle()).ContentPadding(0).OnClicked_Lambda([ChangeStage,Stage]{return ChangeStage(Stage);})
            [
                SNew(SOverlay)
                +SOverlay::Slot()[SNew(SImage).Image(ThemeBrush(TabArt[Stage-1][Stage==View.JournalStage?1:0],PaperBrush()))]
                +SOverlay::Slot().VAlign(VAlign_Center).Padding(9,0,64,0)
                [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Center)
                    [Label(FText::FromString(StageName(Stage)),18,WhitePaper,true)]]
            ];
        Controls.Add({Tab,{}});
        Place(1735,184+93*(Stage-1),181,70,Tab);
    }
    const int32 Stage=View.JournalStage;
    Place(266,811,470,38,Label(FText::FromString(FString::Printf(TEXT("%s · %d / %d"),*StageName(Stage),
        StageCount(View.StageOwned,Stage),StageCount(View.StageTotals,Stage))),21,Earth,true));
    if(View.bCollectionComplete && Stage==3 && View.CompletionImage)
        Place(PageCentersX[1]-98.f,792,196,116,SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SImage).Image(View.CompletionImage)]);
    Place(826,1006,268,40,SNew(SOverlay)
        +SOverlay::Slot()[SNew(SImage).Image(ThemeBrush(TEXT("Codex/T_Codex_PageNumber_Bg"),MatBrush()))]
        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [Label(FText::Format(Txt(TEXT("全部记忆 {0} / {1}")),View.TotalOwned,View.TotalAvailable),22,WhitePaper,true)]);
    for(int32 Direction:{-1,1})
    {
        const auto Arrow=SNew(SButton).ButtonStyle(FlatButtonStyle()).ContentPadding(0)
            .IsEnabled(Stage+Direction>=1 && Stage+Direction<=3)
            .OnClicked_Lambda([ChangeStage,Stage,Direction]{return ChangeStage(Stage+Direction);})
            [SNew(SImage).Image(ThemeBrush(Direction<0?TEXT("Common/T_UI_Icon_Prev"):TEXT("Common/T_UI_Icon_Next"),WhiteBrush()))];
        if(Arrow->IsEnabled())Controls.Add({Arrow,{}});
        Place(Direction<0?745:1126,990,64,56,Arrow);
    }
    Place(1736,1000,142,44,MakeButton(Txt(TEXT("返回")),EMemoryNarrativeAction::Back));
    return Canvas;
}
TSharedRef<SWidget> SMemoryNarrativeUI::MakeInspect()
{
    constexpr float TextWidth = 800.f;
    const auto Selected = [this] { return FindItem(View.SelectedItem); };
    const auto Stage = [Selected] { const auto* I = Selected(); return I ? I->Stage : 1; };
    const auto ControlHint = [](const TCHAR* Icon, const TCHAR* Caption, const TCHAR* Fallback)
    {
        const FSlateBrush* Brush = ThemeBrush(Icon);
        return SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)
            [Brush ? StaticCastSharedRef<SWidget>(SNew(SBox).WidthOverride(26).HeightOverride(28)
                    [SNew(SImage).Image(Brush)])
                   : StaticCastSharedRef<SWidget>(Label(Txt(Fallback), 19, HUDWhite))]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [Label(Txt(Caption), 20, HUDWhite, true)];
    };
    const TSharedRef<SButton> Store = SNew(SButton).ButtonStyle(FlatButtonStyle())
        .ContentPadding(FMargin(10, 7))
        .OnClicked_Lambda([this] { return Dispatch(EMemoryNarrativeAction::CloseInspect); })
        [ControlHint(TEXT("Keys/T_UI_Key_E"), View.bInspectFromJournal ? TEXT("返回") : TEXT("收下"), TEXT("E"))];
    Controls.Add({Store, {}});

    const TSharedRef<SWidget> Photo = SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SBox).HeightOverride(56).VAlign(VAlign_Top).HAlign(HAlign_Left)
            [
                SNew(SBorder).BorderImage(ThemeBrush(TEXT("Common/T_UI_Ribbon_Red"), PaperBrush(),
                    FMargin(.20f, 0), FVector2D(136, 40))).Padding(25, 8)
                .Visibility_Lambda([Selected] { const auto* I = Selected(); return I && I->bNew ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
                [Label(Txt(TEXT("新记忆")), 18, WhitePaper, true)]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SBox).WidthOverride(432).HeightOverride(486)
            [
                SNew(SOverlay)
                + SOverlay::Slot()[SNew(SImage).Image(ThemeBrush(TEXT("Inspect/T_Inspect_PhotoFrame"), PaperBrush()))]
                + SOverlay::Slot().Padding(29, 34, 29, 78)
                [
                    SNew(SOverlay)
                    + SOverlay::Slot()[ScreenTint(Tone(0xcbbb97))]
                    + SOverlay::Slot()
                    [
                        SNew(SMemoryInspectionSurface).Image_Lambda([this] { return View.InspectionImage; })
                        .Rotate([this](FVector2D D) { if (Callbacks.OnInspectionRotate) Callbacks.OnInspectionRotate(D); })
                        .Zoom([this](float D) { if (Callbacks.OnInspectionZoom) Callbacks.OnInspectionZoom(D); })
                        .Click([this] { Dispatch(EMemoryNarrativeAction::RevealDetail); })
                        .Close([this] { Dispatch(EMemoryNarrativeAction::CloseInspect); })
                    ]
                ]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 24, 0, 0)
        [SNew(SBox).WidthOverride(122).HeightOverride(24)
            [SNew(SImage).Image(ThemeBrush(TEXT("Inspect/T_Inspect_TurntableHint")))]];

    const TSharedRef<SWidget> Panel = SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SOverlay)
            + SOverlay::Slot().Padding(24, 60, 0, 0)
            [
                SNew(SBox).MinDesiredHeight(300)
                [
                  SNew(SBorder).BorderImage(ThemeBrush(TEXT("Inspect/T_Inspect_InfoPanel"), PaperBrush(),
                      FMargin(.083f, .222f), FVector2D(480, 180))).Padding(54, 32)
                  [SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
                    [
                        SNew(SBox).HeightOverride(28)
                        [
                            SNew(STextBlock).Text(Txt(TEXT("关键记忆"))).Font(Font(16, true)).ColorAndOpacity(Brass)
                            .Visibility_Lambda([Selected] { const auto* I = Selected(); return I && I->bKey ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
                        ]
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 20, 0, 0)
                    [
                        SNew(SMemoryMarkedText).WrapWidth(TextWidth).Centered(MemoryLocalization::IsEnglish()).Color(Ink).Stage_Lambda(Stage)
                        .PointSize_Lambda([this] { return 22.f + Unit(View.SubtitleSize)*6.f; })
                        .Text_Lambda([Selected] { const auto* I = Selected(); return I ? I->PickupLine : FText::GetEmpty(); })
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 34, 0, 0)
                    [
                        SNew(SMemoryMarkedText).WrapWidth(TextWidth).Centered(MemoryLocalization::IsEnglish()).Color(Earth).Stage_Lambda(Stage)
                        .PointSize_Lambda([this] { return 17.f + Unit(View.SubtitleSize)*6.f; })
                       .Visibility_Lambda([this] { return View.bShowDetail ? EVisibility::Visible : EVisibility::Hidden; })
                        .Text_Lambda([Selected] { const auto* I = Selected(); return I ? I->DetailLine : FText::GetEmpty(); })
                    ]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 18, 0, 0)
                    [
                        SNew(STextBlock).Font(Font(17, true)).ColorAndOpacity(Earth).WrapTextAt(TextWidth).Justification(MemoryLocalization::IsEnglish()?ETextJustify::Center:ETextJustify::Left)
                        .Visibility_Lambda([Selected] { const auto* I = Selected(); return I && I->bDaughterNote ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
                        .Text_Lambda([Selected] { const auto* I = Selected(); return I ? I->Hint : FText::GetEmpty(); })
                    ]]
                ]
            ]
            + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
            [
                SNew(SBox).MinDesiredWidth(395).MinDesiredHeight(58)
                [
                    SNew(SBorder).BorderImage(ThemeBrush(TEXT("Common/T_UI_Ribbon_Green"), CoverBrush(),
                        FMargin(.14f, 0), FVector2D(430, 58))).Padding(44, 13)
                    [
                        SNew(STextBlock).Font(Font(26, true)).ColorAndOpacity(WhitePaper).WrapTextAt(620).Justification(ETextJustify::Center)
                        .Text_Lambda([Selected] { const auto* I = Selected(); return I ? I->Name : FText::GetEmpty(); })
                    ]
                ]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(26, 28, 0, 0)
        [
            SNew(SBox).WidthOverride(776)
            .Visibility_Lambda([this] { return View.bTutorial ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
            [
                SNew(SBorder).BorderImage(ThemeBrush(TEXT("Common/T_UI_StatStrip"), PaperBrush(),
                    FMargin(.10f, .429f), FVector2D(320, 28))).Padding(50, 10)
                [
                    SNew(STextBlock).Font(Font(17, true)).ColorAndOpacity(Earth).Justification(ETextJustify::Center)
                    .Text_Lambda([this, Stage]
                    {
                        const int32 CurrentStage = Stage();
                        int32 Held = 0;
                        for (const FMemoryNarrativeItemView& I : View.Items)
                            if (I.Stage == CurrentStage && I.bHeld && !I.bOwned) ++Held;
                        return FText::FromString(FString::Printf(TEXT("%s · %d / %d"), *StageName(CurrentStage),
                            StageCount(View.StageOwned, CurrentStage) + Held, StageCount(View.StageTotals, CurrentStage)));
                    })
                ]
            ]
        ];

    return SNew(SOverlay)
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0, 0, 66, 68)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0, 0, 118, 0)[Photo]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0, 64, 0, 0)
            [SNew(SBox).WidthOverride(932)[Panel]]
        ]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 57)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 56, 0)
            [ControlHint(TEXT("Keys/T_UI_Mouse_Left"), TEXT("拖动旋转"), TEXT("左键"))]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 48, 0)
            [ControlHint(TEXT("Keys/T_UI_Mouse_Wheel"), TEXT("缩放"), TEXT("滚轮"))]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Store]
        ];
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeResults()
{
    TSharedRef<SVerticalBox> Content=SNew(SVerticalBox);
    Content->AddSlot().AutoHeight().HAlign(HAlign_Center)[SNew(STextBlock).Font(Font(37,true)).ColorAndOpacity(WhitePaper)
      .Text_Lambda([this]{return View.Day<=0?Txt(TEXT("自由回忆")):FText::FromString(LocalizedPrintf(TEXT("第 %d 天"),View.Day));})];
    Content->AddSlot().AutoHeight().Padding(0,12)[SNew(STextBlock).Font(Font(23,true)).ColorAndOpacity(WhitePaper).WrapTextAt(1190.f)
      .Justification(ETextJustify::Center)
      .Text_Lambda([this]{return View.ResultText.IsEmpty()?Txt(View.bAbandoned?TEXT("这一天就这样过去了。"):TEXT("这段记忆清楚了一些。")):View.ResultText;})];
    if(!View.bAbandoned)
    {
        const auto CardRows=SNew(SVerticalBox);
        for(int32 Start=0;Start<View.ResultItems.Num();Start+=4)
        {
            const auto Row=SNew(SHorizontalBox);
            for(int32 I=Start;I<FMath::Min(Start+4,View.ResultItems.Num());++I)
                Row->AddSlot().AutoWidth().Padding(10.f)[MakeItemCard(View.ResultItems[I].Id,true)];
            CardRows->AddSlot().AutoHeight().HAlign(HAlign_Center)[Row];
        }
        Content->AddSlot().AutoHeight().Padding(0,12)[SNew(SBox).MaxDesiredHeight(390)
          [SNew(SScrollBox)+SScrollBox::Slot().HAlign(HAlign_Center)[CardRows]]];
        Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,6)
          [SNew(SBorder).BorderImage(ThemeBrush(TEXT("Common/T_UI_StatStrip"),PaperBrush())).Padding(60,9)
          [SNew(STextBlock).Font(Font(16)).ColorAndOpacity(Ink)
          .Text_Lambda([this]{return FText::FromString(LocalizedPrintf(TEXT("%s图鉴 %02d / %02d    全部记忆 %02d / %02d"),
              *StageName(View.JournalStage),StageCount(View.StageOwned,View.JournalStage),
              StageCount(View.StageTotals,View.JournalStage),View.TotalOwned,View.TotalAvailable));})]];
    }
    const auto Actions=SNew(SHorizontalBox);
    if(View.bCanEnterNextChapter)
        Actions->AddSlot().AutoWidth().Padding(0,0,16,0)
            [SNew(SBox).WidthOverride(400).MinDesiredHeight(62)[MakeButton(Txt(TEXT("进入下一段回忆")),EMemoryNarrativeAction::EnterNextChapter,true)]];
    Actions->AddSlot().AutoWidth()
        [SNew(SBox).WidthOverride(400).MinDesiredHeight(62)[MakeButton(Txt(TEXT("回到储藏室")),EMemoryNarrativeAction::ReturnHub,!View.bCanEnterNextChapter)]];
    Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,18)[Actions];
    return CenterPanel(Content,1440);
}

TSharedRef<SWidget> SMemoryNarrativeUI::MakeCalendar()
{
    TSharedRef<SVerticalBox> Content=SNew(SVerticalBox);
    Content->AddSlot().AutoHeight().HAlign(HAlign_Center)[SNew(STextBlock).Font(Font(19,true)).ColorAndOpacity(Earth).Text_Lambda([this]{return Txt(View.Day<=0?TEXT("自由回忆"):TEXT("今天"));})];
    Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,8)[SNew(STextBlock).Font_Lambda([this]{return Font(View.Day<=0?36:66,true);}).ColorAndOpacity(Ink)
      .Text_Lambda([this]{return View.Day<=0?Txt(TEXT("一直在")):FText::AsNumber(View.Day);})];
    Content->AddSlot().AutoHeight().Padding(0,10)[Rule(Tone(0xc9ae87))];
    Content->AddSlot().AutoHeight().Padding(0,14)[SNew(STextBlock).Font(Font(22,true)).ColorAndOpacity(Ink).WrapTextAt(470.f).LineHeightPercentage(1.3f)
      .Text_Lambda([this]{return View.TodayText;})];
    Content->AddSlot().AutoHeight().Padding(0,20)[MakeButton(Txt(TEXT("开始今天的回忆")),EMemoryNarrativeAction::ContinueCalendar,true)];
    Content->AddSlot().AutoHeight()[MakeButton(Txt(TEXT("继续探索阁楼")),EMemoryNarrativeAction::ReturnHub)];
    return CenterPanel(PaperPanel(Content),560);
}
