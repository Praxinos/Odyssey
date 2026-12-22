// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Shapes/OdysseyPainterEditorImageGuide.h"

#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"

#define LOCTEXT_NAMESPACE "OdysseyGuides"

FOdysseyPainterEditorImageGuideState FOdysseyPainterEditorImageGuideState::Interpolate(const FOdysseyPainterEditorImageGuideState& InA, const FOdysseyPainterEditorImageGuideState& InB, double InAlpha)
{
    const float Alpha = static_cast<float>(InAlpha);
    FOdysseyPainterEditorImageGuideState Result;
    Result.Center = FMath::Lerp(InA.Center, InB.Center, InAlpha);
    Result.Scale = FMath::Lerp(InA.Scale, InB.Scale, Alpha);
    Result.Angle = FMath::Lerp(InA.Angle, InB.Angle, Alpha);
    return Result;
}

void FOdysseyPainterEditorImageGuideState::GetAxes(FVector2D& OutAxisX, FVector2D& OutAxisY) const
{
    const double AngleRadians = FMath::DegreesToRadians(Angle);
    OutAxisX = FVector2D(FMath::Cos(AngleRadians), FMath::Sin(AngleRadians));
    OutAxisY = FVector2D(-OutAxisX.Y, OutAxisX.X);
}

UOdysseyPainterEditorImageGuide::UOdysseyPainterEditorImageGuide()
{
    Name = LOCTEXT("image-guide-name", "Image");
    Snapping = EOdysseyPainterEditorGuideSnapping::Off;
}

EOdysseyPainterEditorGuideType UOdysseyPainterEditorImageGuide::GetGuideType() const
{
    return EOdysseyPainterEditorGuideType::Image;
}

void UOdysseyPainterEditorImageGuide::PostLoad()
{
    Super::PostLoad();
    LoadImageFile();
}

#if WITH_EDITOR
void UOdysseyPainterEditorImageGuide::PostEditChangeProperty(FPropertyChangedEvent& InPropertyChangedEvent)
{
    Super::PostEditChangeProperty(InPropertyChangedEvent);
    const FName PropertyName = InPropertyChangedEvent.GetMemberPropertyName();
    if (PropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyPainterEditorImageGuide, Source) || PropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyPainterEditorImageGuide, ImageFile))
        LoadImageFile();
}

void UOdysseyPainterEditorImageGuide::PostEditUndo()
{
    Super::PostEditUndo();
    LoadImageFile();
}
#endif

FOdysseyPainterEditorImageGuideState UOdysseyPainterEditorImageGuide::Evaluate(int32 InFrame) const
{
    return EvaluateKeys(Keys, State, InFrame);
}

FOdysseyPainterEditorImageGuideState& UOdysseyPainterEditorImageGuide::FindOrAddStateAt(int32 InFrame)
{
    return FindOrAddKeyState(Keys, State, InFrame);
}

void UOdysseyPainterEditorImageGuide::GetKeyTimes(TArray<FOdysseyPainterEditorGuideKeyTime>& OutKeyTimes) const
{
    CollectKeyTimes(Keys, OutKeyTimes);
}

void UOdysseyPainterEditorImageGuide::AddKey(int32 InFrame)
{
    InsertKey(Keys, State, InFrame);
}

void UOdysseyPainterEditorImageGuide::RemoveKey(int32 InFrame)
{
    EraseKey(Keys, State, InFrame);
}

bool UOdysseyPainterEditorImageGuide::MoveKey(int32 InFromFrame, int32 InToFrame)
{
    return MoveKeyFrame(Keys, InFromFrame, InToFrame);
}

void UOdysseyPainterEditorImageGuide::SetKeyInterpolation(int32 InFrame, EOdysseyPainterEditorGuideKeyInterpolation InInterpolation)
{
    SetKeyInterpolationAt(Keys, InFrame, InInterpolation);
}

const UScriptStruct* UOdysseyPainterEditorImageGuide::GetStateStruct() const
{
    return FOdysseyPainterEditorImageGuideState::StaticStruct();
}

void UOdysseyPainterEditorImageGuide::CopyStateAt(int32 InFrame, FStructOnScope& OutState) const
{
    WriteState(Evaluate(InFrame), OutState);
}

void UOdysseyPainterEditorImageGuide::SetStateAt(int32 InFrame, const FStructOnScope& InState)
{
    FindOrAddStateAt(InFrame) = ReadState<FOdysseyPainterEditorImageGuideState>(InState);
}

bool UOdysseyPainterEditorImageGuide::SupportsSnapping(EOdysseyPainterEditorGuideSnapping InSnapping) const
{
    return InSnapping == EOdysseyPainterEditorGuideSnapping::Off;
}

void UOdysseyPainterEditorImageGuide::InitializeForTexture(const FVector2D& InTextureSize)
{
    State.Center = InTextureSize * 0.5;
}

UTexture2D* UOdysseyPainterEditorImageGuide::GetImage() const
{
    if (Source == EOdysseyPainterEditorImageGuideSource::File)
        return FileTexture;
    return Texture;
}

FVector2D UOdysseyPainterEditorImageGuide::GetImageSize() const
{
    const UTexture2D* Image = GetImage();
    if (!Image)
        return FVector2D(PlaceholderImageSize, PlaceholderImageSize);
    const float ImageWidth = Image->GetSurfaceWidth();
    const float ImageHeight = Image->GetSurfaceHeight();
    if (ImageWidth <= 0.f || ImageHeight <= 0.f)
        return FVector2D(PlaceholderImageSize, PlaceholderImageSize);
    return FVector2D(ImageWidth, ImageHeight);
}

TStaticArray<FVector2D, 4> UOdysseyPainterEditorImageGuide::GetCorners(int32 InFrame) const
{
    const FOdysseyPainterEditorImageGuideState ImageState = Evaluate(InFrame);
    FVector2D AxisX;
    FVector2D AxisY;
    ImageState.GetAxes(AxisX, AxisY);
    const FVector2D& Center = ImageState.Center;
    const FVector2D HalfSize = GetImageSize() * (0.5 * ImageState.Scale);
    const FVector2D HalfX = AxisX * HalfSize.X;
    const FVector2D HalfY = AxisY * HalfSize.Y;
    TStaticArray<FVector2D, 4> Corners;
    Corners[0] = Center - HalfX - HalfY;
    Corners[1] = Center + HalfX - HalfY;
    Corners[2] = Center + HalfX + HalfY;
    Corners[3] = Center - HalfX + HalfY;
    return Corners;
}

void UOdysseyPainterEditorImageGuide::LoadImageFile()
{
    FileTexture = nullptr;
    if (Source != EOdysseyPainterEditorImageGuideSource::File || ImageFile.FilePath.IsEmpty() || !FPaths::FileExists(ImageFile.FilePath))
        return;

    FileTexture = FImageUtils::ImportFileAsTexture2D(ImageFile.FilePath);
}

#undef LOCTEXT_NAMESPACE
