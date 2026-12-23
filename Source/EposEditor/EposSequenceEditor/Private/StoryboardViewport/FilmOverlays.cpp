// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "StoryboardViewport/FilmOverlays.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SHeader.h"
#include "Widgets/Layout/SGridPanel.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Colors/SColorBlock.h"
#include "Widgets/Input/SCheckBox.h"
#include "Styles/EposSequenceEditorStyle.h"
#include "Framework/MetaData/DriverMetaData.h"
#include "Templates/Function.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Colors/SColorPicker.h"
#include "FilmOverlayToolkit2.h"

#include "StoryboardViewport/StoryboardViewportCommands.h"

#define LOCTEXT_NAMESPACE "EposSequenceEditorFilmOverlays"

DECLARE_DELEGATE_OneParam(FOnColorPicked, const FLinearColor&);

namespace WidgetHelpers
{
    TSharedRef<SWidget> CreateColorWidget( TFunction<FLinearColor()> InGetColor, TFunction<void( const FLinearColor& )> InSetColor )
    {
        auto OnGetMenuContent = [InGetColor, InSetColor]() -> TSharedRef<SWidget>
            {
                // Open a color picker
                return SNew( SColorPicker )
                    .TargetColorAttribute_Lambda( TFunction<FLinearColor()>( InGetColor ) )
                    .UseAlpha( true )
                    .DisplayInlineVersion( true )
                    .OnColorCommitted_Lambda( InSetColor );
            };

        return SNew( SComboButton )
            .ContentPadding( 0 )
            .HasDownArrow( false )
            .ButtonStyle( FAppStyle::Get(), "Sequencer.AnimationOutliner.ColorStrip" )
            .OnGetMenuContent_Lambda( OnGetMenuContent )
            .CollapseMenuOnParentFocus( true )
            .ButtonContent()
            [
                SNew( SColorBlock )
                .Color_Lambda( TFunction<FLinearColor()>( InGetColor ) )
                .ShowBackgroundForAlpha( true )
                .Size( FVector2D( 10.0f, 10.0f ) )
            ];
    }

    TSharedRef<SWidget> CreateColorWidget( FLinearColor* Color, FOnColorPicked OnColorPicked = FOnColorPicked() )
    {
        return CreateColorWidget(
            [Color]
            {
                return *Color;
            },
            [Color, OnColorPicked]( const FLinearColor& NewColor )
            {
                *Color = NewColor;
                OnColorPicked.ExecuteIfBound( NewColor );
            } );
    }

    template<typename T>
    TSharedRef<SWidget> CreateSpinBox(T* Value, T Min, T Max, TSharedPtr<INumericTypeInterface<T>> TypeInterface = nullptr)
    {
        auto GetValue = [=]{ return *Value; };
        auto SetValue = [=](T NewValue){ *Value = NewValue; };
        auto SetValueCommitted = [=](T NewValue, ETextCommit::Type){ *Value = NewValue; };

        return SNew(SSpinBox<T>)
            .MinValue(Min)
            .MaxValue(Max)
            .Value_Lambda(GetValue)
            .OnValueChanged_Lambda(SetValue)
            .OnValueCommitted_Lambda(SetValueCommitted)
            .TypeInterface(TypeInterface);
    }
}

struct FFilmOverlay_None : IFilmOverlay
{
    FText GetDisplayName() const { return LOCTEXT("OverlayDisabled", "Disabled"); }

    FText GetToolTip() const
    {
        return FStoryboardViewportCommands::Get().Disabled.Get()->GetInputText();
    }

    const FSlateBrush* GetThumbnail() const { return FEposSequenceEditorStyle::Get().GetBrush("FilmOverlay.Disabled"); }

    void Paint(const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
    {
    }
};

struct FFilmOverlay_Grid : IFilmOverlay
{
    FFilmOverlay_Grid(int32 InNumDivsH, int32 InNumDivsV)
        : NumDivsH(InNumDivsH)
        , NumDivsV(InNumDivsV)
    {
        BrushName = *FString::Printf(TEXT("FilmOverlay.Grid%dx%d"), NumDivsH, NumDivsV);
    }

    FText GetDisplayName() const
    {
        return FText::Format(
            LOCTEXT("GridNameFormat", "Grid ({0}x{1})"),
            FText::AsNumber(NumDivsH),
            FText::AsNumber(NumDivsV)
        );
    }

    FText GetToolTip() const
    {
        if( NumDivsH == 2 && NumDivsV == 2 )
        {
            return FStoryboardViewportCommands::Get().Grid2x2.Get()->GetInputText();
        }
        else if( NumDivsH == 3 && NumDivsV == 3 )
        {
            return FStoryboardViewportCommands::Get().Grid3x3.Get()->GetInputText();
        }
        else
        {
            return GetDisplayName();
        }
    }

    const FSlateBrush* GetThumbnail() const
    {
        return FEposSequenceEditorStyle::Get().GetBrush(BrushName);
    }

    void Paint(const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
    {
        const int32 IntervalH = AllottedGeometry.GetLocalSize().X / NumDivsH;
        const int32 IntervalV = AllottedGeometry.GetLocalSize().Y / NumDivsV;

        TArray<FVector2D> LinePoints;
        LinePoints.SetNum(2);

        for (int32 OffsetH = 1; OffsetH < NumDivsH; ++OffsetH)
        {
            LinePoints[0] = FVector2D(IntervalH*OffsetH, 0.f);
            LinePoints[1] = FVector2D(IntervalH*OffsetH, AllottedGeometry.Size.Y);

            FSlateDrawElement::MakeLines(
                OutDrawElements,
                LayerId,
                AllottedGeometry.ToPaintGeometry(),
                LinePoints,
                ESlateDrawEffect::None,
                Tint,
                false
                );
        }

        for (int32 OffsetV = 1; OffsetV < NumDivsV; ++OffsetV)
        {
            LinePoints[0] = FVector2D(0.f, IntervalV*OffsetV);
            LinePoints[1] = FVector2D(AllottedGeometry.GetLocalSize().X, IntervalV*OffsetV);

            FSlateDrawElement::MakeLines(
                OutDrawElements,
                LayerId,
                AllottedGeometry.ToPaintGeometry(),
                LinePoints,
                ESlateDrawEffect::None,
                Tint,
                false
                );
        }

    }
private:
    FName BrushName;
    int32 NumDivsH;
    int32 NumDivsV;
};

struct FFilmOverlay_Rabatment : IFilmOverlay
{
    FText GetDisplayName() const { return LOCTEXT("RabatmentName", "Rabatment"); }

    FText GetToolTip() const { return FStoryboardViewportCommands::Get().Rabatment.Get()->GetInputText(); }

    const FSlateBrush* GetThumbnail() const { return FEposSequenceEditorStyle::Get().GetBrush("FilmOverlay.Rabatment"); }

    void Paint(const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
    {
        FVector2D Position(AllottedGeometry.Size.X / 2, AllottedGeometry.Size.Y / 2);
        float Size = FMath::Min(AllottedGeometry.Size.X, AllottedGeometry.Size.Y) * .1f;

        TArray<FVector2D> LinePoints;
        LinePoints.SetNum(2);

        LinePoints[0] = FVector2D(AllottedGeometry.GetLocalSize().Y, 0.f);
        LinePoints[1] = FVector2D(AllottedGeometry.GetLocalSize().Y, AllottedGeometry.Size.Y);
        FSlateDrawElement::MakeLines(
            OutDrawElements,
            LayerId,
            AllottedGeometry.ToPaintGeometry(),
            LinePoints,
            ESlateDrawEffect::None,
            Tint,
            false
            );

        LinePoints[0] = FVector2D(AllottedGeometry.GetLocalSize().X - AllottedGeometry.GetLocalSize().Y, 0.f);
        LinePoints[1] = FVector2D(AllottedGeometry.GetLocalSize().X - AllottedGeometry.GetLocalSize().Y, AllottedGeometry.GetLocalSize().Y);
        FSlateDrawElement::MakeLines(
            OutDrawElements,
            LayerId,
            AllottedGeometry.ToPaintGeometry(),
            LinePoints,
            ESlateDrawEffect::None,
            Tint,
            false
            );

    }
};

struct FFilmOverlay_Crosshair : IFilmOverlay
{
    FText GetDisplayName() const { return LOCTEXT("CrosshairName", "Crosshair"); }
    FText GetToolTip() const { return FStoryboardViewportCommands::Get().Crosshair.Get()->GetInputText(); }
    const FSlateBrush* GetThumbnail() const { return FEposSequenceEditorStyle::Get().GetBrush("FilmOverlay.Crosshair"); }
    void Paint(const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
    {
        FVector2D Position(AllottedGeometry.Size.X / 2, AllottedGeometry.Size.Y / 2);
        float Size = FMath::Min(AllottedGeometry.Size.X, AllottedGeometry.Size.Y) * .1f;

        TArray<FVector2D> LinePoints;
        LinePoints.SetNum(2);

        LinePoints[0] = FVector2D(Position.X, Position.Y - Size);
        LinePoints[1] = FVector2D(Position.X, Position.Y - Size * .25f);
        FSlateDrawElement::MakeLines(
            OutDrawElements,
            LayerId,
            AllottedGeometry.ToPaintGeometry(),
            LinePoints,
            ESlateDrawEffect::None,
            Tint
            );
        LinePoints[0] = FVector2D(Position.X, Position.Y + Size);
        LinePoints[1] = FVector2D(Position.X, Position.Y + Size * .25f);
        FSlateDrawElement::MakeLines(
            OutDrawElements,
            LayerId,
            AllottedGeometry.ToPaintGeometry(),
            LinePoints,
            ESlateDrawEffect::None,
            Tint,
            false
            );

        LinePoints[0] = FVector2D(Position.X - Size, Position.Y);
        LinePoints[1] = FVector2D(Position.X - Size * .25f, Position.Y);
        FSlateDrawElement::MakeLines(
            OutDrawElements,
            LayerId,
            AllottedGeometry.ToPaintGeometry(),
            LinePoints,
            ESlateDrawEffect::None,
            Tint
            );
        LinePoints[0] = FVector2D(Position.X + Size, Position.Y);
        LinePoints[1] = FVector2D(Position.X + Size * .25f, Position.Y);
        FSlateDrawElement::MakeLines(
            OutDrawElements,
            LayerId,
            AllottedGeometry.ToPaintGeometry(),
            LinePoints,
            ESlateDrawEffect::None,
            Tint,
            false
            );
    }
};

struct FFilmOverlay_SafeFrame : IFilmOverlay
{
    FFilmOverlay_SafeFrame(FText InDisplayName, int32 InSizePercentage, const FLinearColor& InColor)
    {
        DisplayName = InDisplayName;
        SizePercentage = InSizePercentage;

        Tint = InColor;
    }

    FText GetDisplayName() const { return DisplayName; }

    FText GetToolTip() const
    {
        if( GetDisplayName().EqualTo( FStoryboardViewportCommands::Get().ActionSafe->GetLabel() ) )
        {
            return FStoryboardViewportCommands::Get().ActionSafe.Get()->GetInputText();
        }
        else if( GetDisplayName().EqualTo( FStoryboardViewportCommands::Get().TitleSafe->GetLabel() ) )
        {
            return FStoryboardViewportCommands::Get().TitleSafe.Get()->GetInputText();
        }
        else if( GetDisplayName().EqualTo( FStoryboardViewportCommands::Get().CustomSafe->GetLabel() ) )
        {
            return FStoryboardViewportCommands::Get().CustomSafe.Get()->GetInputText();
        }
        return GetDisplayName();
    }

    const FSlateBrush* GetThumbnail() const { return nullptr; }

    void Paint(const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
    {
        FVector2D TopLeft = AllottedGeometry.GetLocalSize() * ((100.f - SizePercentage) * .5f) / 100.f;
        FVector2D BottomRight = AllottedGeometry.GetLocalSize() - TopLeft;

        TArray<FVector2D> LinePoints;
        LinePoints.Add(FVector2D(TopLeft.X,         TopLeft.Y));
        LinePoints.Add(FVector2D(BottomRight.X,     TopLeft.Y));
        LinePoints.Add(FVector2D(BottomRight.X,     BottomRight.Y));
        LinePoints.Add(FVector2D(TopLeft.X,         BottomRight.Y));
        LinePoints.Add(FVector2D(TopLeft.X-1,       TopLeft.Y-1));

        FSlateDrawElement::MakeLines(
            OutDrawElements,
            LayerId,
            AllottedGeometry.ToPaintGeometry(),
            LinePoints,
            ESlateDrawEffect::None,
            Tint,
            false
            );
    }

    virtual TSharedPtr<SWidget> ConstructSettingsWidget() override
    {
        struct FPercentageInterface : TDefaultNumericTypeInterface<int32>
        {
            virtual FString ToString(const int32& Value) const override
            {
                return TDefaultNumericTypeInterface::ToString(Value) + TEXT("%");
            }
            virtual TOptional<int32> FromString(const FString& InString, const int32& InExistingValue) override
            {
                return TDefaultNumericTypeInterface::FromString(InString.Replace(TEXT("%"), TEXT("")), InExistingValue);
            }
            virtual bool IsCharacterValid(TCHAR InChar) const override
            {
                return InChar == '%' || TDefaultNumericTypeInterface::IsCharacterValid(InChar);
            }
        };

        return SNew(SVerticalBox)

            + SVerticalBox::Slot()
            .AutoHeight()
            [
                WidgetHelpers::CreateSpinBox<int32>(&SizePercentage, 1, 99, MakeShareable(new FPercentageInterface))
            ]

            + SVerticalBox::Slot()
            .Padding(FMargin(0.f, 1.f, 0.f, 0.f))
            .AutoHeight()
            [
                WidgetHelpers::CreateColorWidget(&Tint)
            ];
    }

    int32 GetSizePercentage() const
    {
        return SizePercentage;
    }

    void SetSizePercentage( const int32 InSizePercentage )
    {
        SizePercentage = InSizePercentage;
    }

private:
    int32 SizePercentage;
    FText DisplayName;
};


struct FFilmOverlay_LetterBox : IFilmOverlay
{
    FFilmOverlay_LetterBox()
    {
        RatioWidth = 2.35f;
        RatioHeight = 1.f;
        Tint = FLinearColor( 0.f, 0.f, 0.f, .5f );
    }

    FText GetDisplayName() const { return LOCTEXT("LetterboxMask", "Letterbox Mask"); }
    FText GetToolTip() const { return FStoryboardViewportCommands::Get().Letterbox.Get()->GetInputText(); }

    const FSlateBrush* GetThumbnail() const { return nullptr; }

    void Paint(const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId) const
    {
        const FSlateBrush* Brush = FAppStyle::Get().GetBrush("WhiteBrush");

        const float DesiredRatio = RatioWidth / RatioHeight;
        const float CurrentRatio = AllottedGeometry.GetLocalSize().X / AllottedGeometry.GetLocalSize().Y;

        if (CurrentRatio > DesiredRatio)
        {
            // vertical letterbox mask
            FVector2D LetterBoxSize((AllottedGeometry.GetLocalSize().X - AllottedGeometry.GetLocalSize().Y * DesiredRatio) * .5f, AllottedGeometry.GetLocalSize().Y);
            FSlateDrawElement::MakeBox(
                OutDrawElements,
                LayerId,
                AllottedGeometry.ToPaintGeometry(LetterBoxSize, FSlateLayoutTransform(FVector2D(0.f, 0.f))),
                Brush,
                ESlateDrawEffect::None,
                Tint
                );

            FSlateDrawElement::MakeBox(
                OutDrawElements,
                LayerId,
                AllottedGeometry.ToPaintGeometry(LetterBoxSize, FSlateLayoutTransform(FVector2D(AllottedGeometry.GetLocalSize().X - LetterBoxSize.X, 0.f))),
                Brush,
                ESlateDrawEffect::None,
                Tint
                );

        }
        else if (CurrentRatio < DesiredRatio)
        {
            // horizontal letterbox mask
            FVector2D LetterBoxSize(AllottedGeometry.GetLocalSize().X, (AllottedGeometry.GetLocalSize().Y - AllottedGeometry.GetLocalSize().X / DesiredRatio) * .5f);

            FSlateDrawElement::MakeBox(
                OutDrawElements,
                LayerId,
                AllottedGeometry.ToPaintGeometry(LetterBoxSize, FSlateLayoutTransform(FVector2D(0.f, 0.f))),
                Brush,
                ESlateDrawEffect::None,
                Tint
                );

            FSlateDrawElement::MakeBox(
                OutDrawElements,
                LayerId,
                AllottedGeometry.ToPaintGeometry(LetterBoxSize, FSlateLayoutTransform(FVector2D(0.f, AllottedGeometry.GetLocalSize().Y - LetterBoxSize.Y))),
                Brush,
                ESlateDrawEffect::None,
                Tint
                );
        }
    }

    virtual TSharedPtr<SWidget> ConstructSettingsWidget() override
    {
        return SNew(SVerticalBox)

            + SVerticalBox::Slot()
            .AutoHeight()
            [
                SNew(SHorizontalBox)

                + SHorizontalBox::Slot()
                [
                    WidgetHelpers::CreateSpinBox<float>( &RatioWidth, UE::EposSequenceEditor::FilmOverlays::MinLetterboxRatioTerm, UE::EposSequenceEditor::FilmOverlays::MaxLetterboxRatioTerm )
                ]

                + SHorizontalBox::Slot()
                .AutoWidth()
                .Padding(FMargin(2.f, 0.f))
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(TEXT(":")))
                ]

                + SHorizontalBox::Slot()
                [
                    WidgetHelpers::CreateSpinBox<float>( &RatioHeight, UE::EposSequenceEditor::FilmOverlays::MinLetterboxRatioTerm, UE::EposSequenceEditor::FilmOverlays::MaxLetterboxRatioTerm )
                ]
            ]

            + SVerticalBox::Slot()
            .Padding(FMargin(0.f, 1.f, 0.f, 0.f))
            .AutoHeight()
            [
                WidgetHelpers::CreateColorWidget(&Tint)
            ];
    }

    FVector2D GetAspectRatio() const
    {
        return FVector2D( RatioWidth, RatioHeight );
    }

    void SetAspectRatio( const float InWidth, const float InHeight )
    {
        RatioWidth = InWidth;
        RatioHeight = InHeight;
    }

private:
    float RatioWidth;
    float RatioHeight;
};

namespace UE::EposSequenceEditor::FilmOverlays
{

    /** The default safe frames by the name RegisterDefaultOverlays registered them under, dead once the toolkit drops them */
    static TMap<FName, TWeakPtr<FFilmOverlay_SafeFrame>> DefaultSafeFrames;

    /** The default letterbox, dead once the toolkit drops it */
    static TWeakPtr<FFilmOverlay_LetterBox> DefaultLetterBox;

    /** The default safe frame registered under InName, or null when another overlay or none is registered there */
    static TSharedPtr<FFilmOverlay_SafeFrame> FindRegisteredSafeFrame( const FName InName )
    {
        const TSharedPtr<FFilmOverlay_SafeFrame> SafeFrame = DefaultSafeFrames.FindRef( InName ).Pin();
        return SafeFrame.IsValid() && UFilmOverlayToolkit2::GetToggleableFilmOverlays().FindRef( InName ) == SafeFrame ? SafeFrame : nullptr;
    }

    /** The default letterbox registered under its name, or null when another overlay or none is registered there */
    static TSharedPtr<FFilmOverlay_LetterBox> FindRegisteredLetterBox()
    {
        const TSharedPtr<FFilmOverlay_LetterBox> LetterBox = DefaultLetterBox.Pin();
        return LetterBox.IsValid() && UFilmOverlayToolkit2::GetToggleableFilmOverlays().FindRef( LetterBoxName ) == LetterBox ? LetterBox : nullptr;
    }

    TOptional<int32> GetSafeFrameSize( const FName InName )
    {
        if( const TSharedPtr<FFilmOverlay_SafeFrame> SafeFrame = FindRegisteredSafeFrame( InName ) )
        {
            return SafeFrame->GetSizePercentage();
        }
        return {};
    }

    bool SetSafeFrameSize( const FName InName, const int32 InSizePercentage )
    {
        if( const TSharedPtr<FFilmOverlay_SafeFrame> SafeFrame = FindRegisteredSafeFrame( InName ) )
        {
            SafeFrame->SetSizePercentage( InSizePercentage );
            return true;
        }
        return false;
    }

    TOptional<FVector2D> GetLetterboxAspectRatio()
    {
        if( const TSharedPtr<FFilmOverlay_LetterBox> LetterBox = FindRegisteredLetterBox() )
        {
            return LetterBox->GetAspectRatio();
        }
        return {};
    }

    bool SetLetterboxAspectRatio( const float InWidth, const float InHeight )
    {
        if( const TSharedPtr<FFilmOverlay_LetterBox> LetterBox = FindRegisteredLetterBox() )
        {
            LetterBox->SetAspectRatio( InWidth, InHeight );
            return true;
        }
        return false;
    }

} // namespace UE::EposSequenceEditor::FilmOverlays

void SFilmOverlay::Construct(const FArguments& InArgs)
{
    FilmOverlays = InArgs._FilmOverlays;
}

void SFilmOverlay::SetPrimaryFilmOverlay( const FName InFilmOverlay )
{
    PrimaryFilmOverlay = InFilmOverlay;
    if( const TSharedPtr<IFilmOverlay> Overlay = UFilmOverlayToolkit2::GetPrimaryFilmOverlays().FindRef( InFilmOverlay ) )
    {
        Overlay->SetTint( PrimaryTint );
    }
}

void SFilmOverlay::SetPrimaryTint( const FLinearColor& InTint )
{
    PrimaryTint = InTint;
    SetPrimaryFilmOverlay( PrimaryFilmOverlay );
}

const FLinearColor& SFilmOverlay::GetPrimaryTint() const
{
    return PrimaryTint;
}

int32 SFilmOverlay::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
    if( !PrimaryFilmOverlay.IsNone() )
    {
        if( const TSharedPtr<IFilmOverlay>* Found = UFilmOverlayToolkit2::GetPrimaryFilmOverlays().Find( PrimaryFilmOverlay ) )
        {
            if( Found->IsValid() )
            {
                ( *Found )->Paint( AllottedGeometry, MyCullingRect, OutDrawElements, LayerId );
                ++LayerId;
            }
        }
    }

    for( const TPair<FName, TSharedPtr<IFilmOverlay>>& Pair : UFilmOverlayToolkit2::GetToggleableFilmOverlays() )
    {
        if( Pair.Value.IsValid() && Pair.Value->IsEnabled() )
        {
            Pair.Value->Paint( AllottedGeometry, MyCullingRect, OutDrawElements, LayerId );
            ++LayerId;
        }
    }

    return LayerId;
}

// static
void SFilmOverlayOptions::RegisterDefaultOverlays()
{
    using namespace UE::EposSequenceEditor::FilmOverlays;

    auto& ExistingPrimaryOverlays = UFilmOverlayToolkit2::GetPrimaryFilmOverlays();

#define PREPARE_PRIMARY_OVERLAY(Name, Construct) { TSharedPtr<IFilmOverlay> Overlay = ExistingPrimaryOverlays.FindRef(Name); \
    if (!Overlay.IsValid()) { UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay(Name, Construct); }}

    PREPARE_PRIMARY_OVERLAY( NAME_None, MakeShared<FFilmOverlay_None>() );
    PREPARE_PRIMARY_OVERLAY( "Grid3x3", MakeShared<FFilmOverlay_Grid>( 3, 3 ) );
    PREPARE_PRIMARY_OVERLAY( "Grid2x2", MakeShared<FFilmOverlay_Grid>( 2, 2 ) );
    PREPARE_PRIMARY_OVERLAY( "Crosshair", MakeShared<FFilmOverlay_Crosshair>() );
    PREPARE_PRIMARY_OVERLAY( "Rabatment", MakeShared<FFilmOverlay_Rabatment>() );

#undef PREPARE_PRIMARY_OVERLAY

    // The default frames are also kept by type so scripts can reach the settings their widgets edit
    const TMap<FName, TSharedPtr<IFilmOverlay>>& ExistingToggleableOverlays = UFilmOverlayToolkit2::GetToggleableFilmOverlays();

    auto RegisterSafeFrame = [&ExistingToggleableOverlays]( const FName InName, const FText& InDisplayName, const int32 InSizePercentage, const FLinearColor& InColor )
        {
            if( !ExistingToggleableOverlays.FindRef( InName ).IsValid() )
            {
                const TSharedRef<FFilmOverlay_SafeFrame> SafeFrame = MakeShared<FFilmOverlay_SafeFrame>( InDisplayName, InSizePercentage, InColor );
                DefaultSafeFrames.Add( InName, SafeFrame );
                UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( InName, SafeFrame );
            }
        };
    RegisterSafeFrame( "ActionSafe", LOCTEXT( "ActionSafe", "Action Safe" ), 95, FLinearColor::Red );
    RegisterSafeFrame( "TitleSafe", LOCTEXT( "TitleSafe", "Title Safe" ), 90, FLinearColor::Yellow );
    RegisterSafeFrame( "CustomSafe", LOCTEXT( "CustomSafe", "Custom Safe" ), 85, FLinearColor::Green );

    if( !ExistingToggleableOverlays.FindRef( LetterBoxName ).IsValid() )
    {
        const TSharedRef<FFilmOverlay_LetterBox> LetterBox = MakeShared<FFilmOverlay_LetterBox>();
        DefaultLetterBox = LetterBox;
        UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( LetterBoxName, LetterBox );
    }
}

void SFilmOverlayOptions::Construct( const FArguments& InArgs, TSharedPtr<SFilmOverlay> InFilmOverlay )
{
    RegisterDefaultOverlays();

    // used to choose between creating the whole button + menu widget, or just the menu widget
    // e.g. Old toolbar uses the combo button, while the new one does not
    const bool bIsComboButton = InArgs._IsComboButton.Get();

    TSharedPtr<SWidget> MainWidget;
    if( bIsComboButton )
    {
        // Styling replicates the same from the other old toolbar menu buttons
        MainWidget =
            SNew( SComboButton )
            .AddMetaData( FDriverMetaData::Id( FSlateDriverId::ComboButton ) )
            .ButtonStyle( &FAppStyle::Get().GetWidgetStyle<FButtonStyle>( "EditorViewportToolBar.Button" ) )
            .ForegroundColor( FSlateColor::UseStyle() )
            .HasDownArrow( false )
            .ContentPadding( FMargin( 0.0f, 0.0f ) )
            .OnGetMenuContent( this, &SFilmOverlayOptions::GetMenuContent )
            .ButtonContent()
            [
                SNew( SBox )
                    .VAlign( VAlign_Center )
                    .HAlign( HAlign_Center )
                    .WidthOverride( 24 )
                    .HeightOverride( 16 )
                    .ToolTipText( LOCTEXT( "FilmOverlaysToolTip", "Displays a list of available film overlays to apply to this viewport." ) )
                    [
                        SNew( SImage )
                            .Image( this, &SFilmOverlayOptions::GetCurrentThumbnail )
                            .ColorAndOpacity( FSlateColor::UseForeground() )
                    ]
            ];
    }
    else
    {
        MainWidget = GetMenuContent();
    }

    WeakOverlayWidget = InFilmOverlay;
    if( TSharedPtr<SFilmOverlay> OverlayWidget = WeakOverlayWidget.Pin() )
    {
        // CurrentPrimaryOverlay (and therefore Thumbnail) resets for non button version of this widget every time we create it, so let's keep it up to date
        if( !bIsComboButton )
        {
            FName WidgetPrimaryOverlay = OverlayWidget->GetPrimaryFilmOverlay();

            if( !WidgetPrimaryOverlay.IsNone() )
            {
                SetPrimaryFilmOverlay( WidgetPrimaryOverlay );
            }
        }
    }

    ChildSlot
    [
        MainWidget.ToSharedRef()
    ];
}

FLinearColor SFilmOverlayOptions::GetPrimaryColorTint() const
{
    const TSharedPtr<SFilmOverlay> OverlayWidget = WeakOverlayWidget.Pin();
    return OverlayWidget.IsValid() ? OverlayWidget->GetPrimaryTint() : IFilmOverlay::DefaultTint;
}

void SFilmOverlayOptions::SetPrimaryColorTint( const FLinearColor& InTint )
{
    if( const TSharedPtr<SFilmOverlay> OverlayWidget = WeakOverlayWidget.Pin() )
    {
        OverlayWidget->SetPrimaryTint( InTint );
    }
}

TSharedRef<SWidget> SFilmOverlayOptions::GetMenuContent()
{
    return SNew(SGridPanel)

        + SGridPanel::Slot(0, 0)
        [
            SNew(SVerticalBox)

            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0.f, 5.f)
            [
                SNew(SHeader)
                [
                    SNew(STextBlock)
                    .Text(LOCTEXT("OverlaysHeader", "Composition Overlays"))
                ]
            ]

            + SVerticalBox::Slot()
            .AutoHeight()
            [
                ConstructPrimaryOverlaysMenu()
            ]
        ]

        + SGridPanel::Slot(0, 1)
        .Padding(10)
        [
            SNew(SHorizontalBox)

            + SHorizontalBox::Slot()
            .Padding(2.f, 0.f, 5.f, 0.f)
            .AutoWidth()
            .VAlign(VAlign_Center)
            [
                SNew(STextBlock)
                .Text(LOCTEXT("OverlayTint", "Tint: "))
            ]

            + SHorizontalBox::Slot()
            .VAlign(VAlign_Center)
            [
                WidgetHelpers::CreateColorWidget(
                    [this]
                    {
                        return GetPrimaryColorTint();
                    },
                    [this]( const FLinearColor& InTint )
                    {
                        SetPrimaryColorTint( InTint );
                    } )
            ]
        ]

        + SGridPanel::Slot(1, 0)
        [
            SNew(SVerticalBox)

            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0.f, 5.f)
            [
                SNew(SHeader)
                [
                    SNew(STextBlock)
                    .Text(LOCTEXT("SafeFrameHeader", "Frames"))
                ]
            ]

            + SVerticalBox::Slot()
            [
                ConstructToggleableOverlaysMenu()
            ]
        ];
}

TSharedRef<SWidget> SFilmOverlayOptions::ConstructPrimaryOverlaysMenu()
{
    TSharedRef<SUniformGridPanel> OverlaysPanel = SNew(SUniformGridPanel).SlotPadding(10.f);

    TArray<FName> OverlayNames;
    UFilmOverlayToolkit2::GetPrimaryFilmOverlays().GenerateKeyArray(OverlayNames);

    const int32 NumColumns = FMath::Log2( static_cast<float>( OverlayNames.Num() - 1 ) );

    int32 ColumnIndex = 0, RowIndex = 0;
    for (int32 OverlayIndex = 0; OverlayIndex < OverlayNames.Num(); ++OverlayIndex)
    {
        IFilmOverlay& Overlay = *UFilmOverlayToolkit2::GetPrimaryFilmOverlays()[OverlayNames[OverlayIndex]].Get();
        OverlaysPanel->AddSlot(ColumnIndex, RowIndex)
        [
            SNew(SButton)
            .AddMetaData( FDriverMetaData::Id( FSlateDriverId::PrimaryOverlayButton( TEXT( "Overlay" ), OverlayNames[OverlayIndex] ) ) )
            .ButtonStyle(FAppStyle::Get(), "HoverHintOnly")
            .OnClicked(this, &SFilmOverlayOptions::SetPrimaryFilmOverlay, OverlayNames[OverlayIndex])
            .ToolTipText( Overlay.GetToolTip() )
            [
                SNew(SVerticalBox)

                + SVerticalBox::Slot()
                .Padding(0.f, 4.f)
                .AutoHeight()
                .HAlign(HAlign_Center)
                [
                    SNew(SBox)
                    .WidthOverride(36)
                    .HeightOverride(24)
                    [
                        SNew(SImage)
                        .Image(Overlay.GetThumbnail())
                    ]
                ]

                + SVerticalBox::Slot()
                .AutoHeight()
                .HAlign(HAlign_Center)
                .Padding(0.f, 0.f, 0.f, 4.f)
                [
                    SNew(STextBlock)
                    .Text(Overlay.GetDisplayName())
                ]
            ]
        ];

        if (++ColumnIndex >= NumColumns)
        {
            ColumnIndex = 0;
            ++RowIndex;
        }
    }

    return OverlaysPanel;
}

TSharedRef<SWidget> SFilmOverlayOptions::ConstructToggleableOverlaysMenu()
{
    TSharedRef<SGridPanel> GridPanel = SNew(SGridPanel);

    int32 Row = 0;
    for (const TPair<FName, TSharedPtr<IFilmOverlay> >& Pair : UFilmOverlayToolkit2::GetToggleableFilmOverlays())
    {
        TSharedPtr<IFilmOverlay> FilmOverlay = Pair.Value;
        if (!FilmOverlay.IsValid())
        {
            continue;
        }

        TSharedPtr<SWidget> Settings = FilmOverlay->ConstructSettingsWidget();
        if (!Settings.IsValid())
        {
            continue;
        }

        auto OnCheckStateChanged = [=](ECheckBoxState InNewState){ FilmOverlay->SetEnabled(InNewState == ECheckBoxState::Checked); };
        auto IsChecked = [=]{ return FilmOverlay->IsEnabled() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; };
        auto IsEnabled = [=]{ return FilmOverlay->IsEnabled(); };

        Settings->SetEnabled(TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateLambda(IsEnabled)));

        GridPanel->AddSlot(0, Row)
        .VAlign(VAlign_Center)
        .Padding(10.f, 5.f)
        [
            SNew(SCheckBox)
            .AddMetaData( FDriverMetaData::Id( FSlateDriverId::ToggleableOverlayCheckBox( TEXT( "Overlay" ), Pair.Key ) ) )
            .OnCheckStateChanged_Lambda(OnCheckStateChanged)
            .IsChecked_Lambda(IsChecked)
            .ToolTipText( FilmOverlay->GetToolTip() )
            [
                SNew(STextBlock)
                .Text(Pair.Value->GetDisplayName())
            ]
        ];

        GridPanel->AddSlot(1, Row)
        .VAlign(VAlign_Center)
        .HAlign(HAlign_Right)
        .Padding(10.f, 5.f)
        [
            SNew(SBox)
            .AddMetaData( FDriverMetaData::Id( FSlateDriverId::ToggleableOverlaySettings( TEXT( "Overlay" ), Pair.Key ) ) )
            .WidthOverride(100)
            [
                Settings.ToSharedRef()
            ]
        ];

        ++Row;
    }

    return GridPanel;
}

FReply SFilmOverlayOptions::SetPrimaryFilmOverlay(FName InName)
{
    if( TSharedPtr<SFilmOverlay> OverlayWidget = WeakOverlayWidget.Pin() )
    {
        OverlayWidget->SetPrimaryFilmOverlay( InName );
    }
    return FReply::Unhandled();
}

FReply SFilmOverlayOptions::ToggleFilmOverlay( FName InName )
{
    const TSharedPtr<IFilmOverlay>* FilmOverlay = UFilmOverlayToolkit2::GetToggleableFilmOverlays().Find( InName );

    if( FilmOverlay && FilmOverlay->IsValid() )
    {
        FilmOverlay->Get()->SetEnabled( !FilmOverlay->Get()->IsEnabled() );
    }
    return FReply::Unhandled();
}

TSharedPtr<SFilmOverlay> SFilmOverlayOptions::GetFilmOverlayWidget() const
{
    return WeakOverlayWidget.Pin();
}

TArray<IFilmOverlay*> SFilmOverlayOptions::GetActiveFilmOverlays() const
{
    TArray<IFilmOverlay*> Overlays;

    if (IFilmOverlay* Overlay = GetPrimaryFilmOverlay())
    {
        Overlays.Add(Overlay);
    }

    for (const TPair<FName, TSharedPtr<IFilmOverlay> >& Pair : UFilmOverlayToolkit2::GetToggleableFilmOverlays())
    {
        TSharedPtr<IFilmOverlay> FilmOverlay = Pair.Value;
        if (!FilmOverlay.IsValid())
        {
            continue;
        }

        if (FilmOverlay->IsEnabled())
        {
            Overlays.Add(FilmOverlay.Get());
        }
    }

    return Overlays;
}

const FSlateBrush* SFilmOverlayOptions::GetCurrentThumbnail() const
{
    TSharedPtr<SFilmOverlay> Widget = GetFilmOverlayWidget();
    if( !Widget.IsValid() )
    {
        return FEposSequenceEditorStyle::Get().GetBrush( "FilmOverlay.DefaultThumbnail" );
    }

    FName PrimaryOverlay = Widget->GetPrimaryFilmOverlay();
    if( !PrimaryOverlay.IsNone() )
    {
        if( const TSharedPtr<IFilmOverlay>* Found = UFilmOverlayToolkit2::GetPrimaryFilmOverlays().Find( PrimaryOverlay ) )
        {
            if( Found->IsValid() )
            {
                return Found->Get()->GetThumbnail();
            }
        }
    }
    return FEposSequenceEditorStyle::Get().GetBrush("FilmOverlay.DefaultThumbnail");
}

IFilmOverlay* SFilmOverlayOptions::GetPrimaryFilmOverlay() const
{
    if (TSharedPtr<SFilmOverlay> FilmOverlayWidget = GetFilmOverlayWidget())
    {
        FName CurrentPrimaryOverlay = FilmOverlayWidget->GetPrimaryFilmOverlay();
        if (!CurrentPrimaryOverlay.IsNone())
        {
            return UFilmOverlayToolkit2::GetPrimaryFilmOverlays()[CurrentPrimaryOverlay].Get();
        }
    }
    return nullptr;
}

void SFilmOverlayOptions::BindCommands( TSharedRef<FUICommandList> Bindings )
{
    const FStoryboardViewportCommands& Commands = FStoryboardViewportCommands::Get();

    TArray<FName> PrimaryOverlayNames;
    UFilmOverlayToolkit2::GetPrimaryFilmOverlays().GenerateKeyArray( PrimaryOverlayNames );

    TArray<FName> ToggleableOverlayNames;
    UFilmOverlayToolkit2::GetToggleableFilmOverlays().GenerateKeyArray( ToggleableOverlayNames );

    // Use a weak pointer so that if this widget is destroyed (e.g. when the submenu closes
    // but SCinematicLevelViewport's CommandList still holds these bindings), invoking the
    // shortcut does not crash via a dangling raw 'this' pointer.
    TWeakPtr<SFilmOverlayOptions> WeakThis = StaticCastSharedRef<SFilmOverlayOptions>( AsShared() );

    Bindings->MapAction(
        Commands.Disabled,
        FExecuteAction::CreateLambda( [WeakThis]
                                      {
                                          if( TSharedPtr<SFilmOverlayOptions> Pinned = WeakThis.Pin() )
                                          {
                                              Pinned->SetPrimaryFilmOverlay( NAME_None );
                                          }
                                      } ) );

    for( int32 OverlayIndex = 0; OverlayIndex < PrimaryOverlayNames.Num(); ++OverlayIndex )
    {
        if( Commands.Grid2x2.Get()->GetCommandName() == PrimaryOverlayNames[OverlayIndex] )
        {
            Bindings->MapAction(
                Commands.Grid2x2,
                FExecuteAction::CreateLambda( [WeakThis, OverlayName = PrimaryOverlayNames[OverlayIndex]]
                                              {
                                                  if( TSharedPtr<SFilmOverlayOptions> Pinned = WeakThis.Pin() )
                                                  {
                                                      Pinned->SetPrimaryFilmOverlay( OverlayName );
                                                  }
                                              } ) );
        }
        else if( Commands.Grid3x3.Get()->GetCommandName() == PrimaryOverlayNames[OverlayIndex] )
        {
            Bindings->MapAction(
                Commands.Grid3x3,
                FExecuteAction::CreateLambda( [WeakThis, OverlayName = PrimaryOverlayNames[OverlayIndex]]
                                              {
                                                  if( TSharedPtr<SFilmOverlayOptions> Pinned = WeakThis.Pin() )
                                                  {
                                                      Pinned->SetPrimaryFilmOverlay( OverlayName );
                                                  }
                                              } ) );
        }
        else if( Commands.Crosshair.Get()->GetCommandName() == PrimaryOverlayNames[OverlayIndex] )
        {
            Bindings->MapAction(
                Commands.Crosshair,
                FExecuteAction::CreateLambda( [WeakThis, OverlayName = PrimaryOverlayNames[OverlayIndex]]
                                              {
                                                  if( TSharedPtr<SFilmOverlayOptions> Pinned = WeakThis.Pin() )
                                                  {
                                                      Pinned->SetPrimaryFilmOverlay( OverlayName );
                                                  }
                                              } ) );
        }
        else if( Commands.Rabatment.Get()->GetCommandName() == PrimaryOverlayNames[OverlayIndex] )
        {
            Bindings->MapAction(
                Commands.Rabatment,
                FExecuteAction::CreateLambda( [WeakThis, OverlayName = PrimaryOverlayNames[OverlayIndex]]
                                              {
                                                  if( TSharedPtr<SFilmOverlayOptions> Pinned = WeakThis.Pin() )
                                                  {
                                                      Pinned->SetPrimaryFilmOverlay( OverlayName );
                                                  }
                                              } ) );
        }
    }

    for( int32 OverlayIndex = 0; OverlayIndex < ToggleableOverlayNames.Num(); ++OverlayIndex )
    {
        if( Commands.ActionSafe.Get()->GetCommandName() == ToggleableOverlayNames[OverlayIndex] )
        {
            Bindings->MapAction(
                Commands.ActionSafe,
                FExecuteAction::CreateLambda( [WeakThis, OverlayName = ToggleableOverlayNames[OverlayIndex]]
                                              {
                                                  if( TSharedPtr<SFilmOverlayOptions> Pinned = WeakThis.Pin() )
                                                  {
                                                      Pinned->ToggleFilmOverlay( OverlayName );
                                                  }
                                              } ) );
        }
        else if( Commands.TitleSafe.Get()->GetCommandName() == ToggleableOverlayNames[OverlayIndex] )
        {
            Bindings->MapAction(
                Commands.TitleSafe,
                FExecuteAction::CreateLambda( [WeakThis, OverlayName = ToggleableOverlayNames[OverlayIndex]]
                                              {
                                                  if( TSharedPtr<SFilmOverlayOptions> Pinned = WeakThis.Pin() )
                                                  {
                                                      Pinned->ToggleFilmOverlay( OverlayName );
                                                  }
                                              } ) );
        }
        else if( Commands.CustomSafe.Get()->GetCommandName() == ToggleableOverlayNames[OverlayIndex] )
        {
            Bindings->MapAction(
                Commands.CustomSafe,
                FExecuteAction::CreateLambda( [WeakThis, OverlayName = ToggleableOverlayNames[OverlayIndex]]
                                              {
                                                  if( TSharedPtr<SFilmOverlayOptions> Pinned = WeakThis.Pin() )
                                                  {
                                                      Pinned->ToggleFilmOverlay( OverlayName );
                                                  }
                                              } ) );
        }
        else if( Commands.Letterbox.Get()->GetCommandName() == ToggleableOverlayNames[OverlayIndex] )
        {
            Bindings->MapAction(
                Commands.Letterbox,
                FExecuteAction::CreateLambda( [WeakThis, OverlayName = ToggleableOverlayNames[OverlayIndex]]
                                              {
                                                  if( TSharedPtr<SFilmOverlayOptions> Pinned = WeakThis.Pin() )
                                                  {
                                                      Pinned->ToggleFilmOverlay( OverlayName );
                                                  }
                                              } ) );
        }
    }
}

#undef LOCTEXT_NAMESPACE

#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"

namespace Odyssey::Epos::SequenceEditorTests
{

TSharedRef<IFilmOverlay>
MakeFilmOverlayNone()
{
    return MakeShared<FFilmOverlay_None>();
}

TSharedRef<IFilmOverlay>
MakeFilmOverlayGrid( int32 NumDivsH, int32 NumDivsV )
{
    return MakeShared<FFilmOverlay_Grid>( NumDivsH, NumDivsV );
}

TSharedRef<IFilmOverlay>
MakeFilmOverlayRabatment()
{
    return MakeShared<FFilmOverlay_Rabatment>();
}

TSharedRef<IFilmOverlay>
MakeFilmOverlayCrosshair()
{
    return MakeShared<FFilmOverlay_Crosshair>();
}

TSharedRef<FFilmOverlay_SafeFrame>
MakeFilmOverlaySafeFrame( FText DisplayName, int32 SizePercentage, const FLinearColor& Color )
{
    return MakeShared<FFilmOverlay_SafeFrame>( DisplayName, SizePercentage, Color );
}

TSharedRef<FFilmOverlay_LetterBox>
MakeFilmOverlayLetterBox()
{
    return MakeShared<FFilmOverlay_LetterBox>();
}

TSharedRef<IFilmOverlay>
AsFilmOverlay( const TSharedRef<FFilmOverlay_SafeFrame>& SafeFrame )
{
    return SafeFrame;
}

TSharedRef<IFilmOverlay>
AsFilmOverlay( const TSharedRef<FFilmOverlay_LetterBox>& LetterBox )
{
    return LetterBox;
}

int32
CallSafeFrameGetSizePercentage( const FFilmOverlay_SafeFrame& SafeFrame )
{
    return SafeFrame.GetSizePercentage();
}

void
CallSafeFrameSetSizePercentage( FFilmOverlay_SafeFrame& SafeFrame, int32 SizePercentage )
{
    SafeFrame.SetSizePercentage( SizePercentage );
}

FVector2D
CallLetterBoxGetAspectRatio( const FFilmOverlay_LetterBox& LetterBox )
{
    return LetterBox.GetAspectRatio();
}

void
CallLetterBoxSetAspectRatio( FFilmOverlay_LetterBox& LetterBox, float Width, float Height )
{
    LetterBox.SetAspectRatio( Width, Height );
}

TMap<FName, TWeakPtr<FFilmOverlay_SafeFrame>>&
GetDefaultSafeFrames()
{
    return UE::EposSequenceEditor::FilmOverlays::DefaultSafeFrames;
}

TWeakPtr<FFilmOverlay_LetterBox>&
GetDefaultLetterBox()
{
    return UE::EposSequenceEditor::FilmOverlays::DefaultLetterBox;
}

} // namespace Odyssey::Epos::SequenceEditorTests

#endif // WITH_DEV_AUTOMATION_TESTS
