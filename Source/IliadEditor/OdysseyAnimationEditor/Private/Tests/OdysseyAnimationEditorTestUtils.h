// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Containers/ArrayView.h"
#include "Containers/StringView.h"
#include "Editor.h"
#include "Editor/TransBuffer.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/FileManager.h"
#include "Interfaces/ITargetPlatformManagerModule.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "UObject/LinkerLoad.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectHash.h"
#include "UObject/UnrealType.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationEditorData.h"
#include "OdysseyAnimationImage.h"
#include "OdysseyAnimationLayer.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyAnimationRenderContext.h"
#include "OdysseyAnimationRunTable.h"
#include "OdysseyRasterContentBlocks.h"
#include "Editing/OdysseyRasterEditSession.h"
#include "OdysseyRenderContext.h"
#include "OdysseyRenderingAbility.h"
#include "OdysseyRenderingFlags.h"
#include "OdysseyRenderingType.h"

/** Fixtures shared by the automation tests of the OdysseyAnimationEditor module. */
namespace Odyssey::AnimationEditorTests
{
/** The size of the animations of MakeAnimation(), and of the renders of Render(). */
inline constexpr int32 Width = 73;
inline constexpr int32 Height = 67;
inline constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** The seeds of the patterns MakeAnimation() fills its two cells with. */
inline constexpr uint8 FirstSeed = 47;
inline constexpr uint8 SecondSeed = 191;

/** A seed no cell of MakeAnimation() is filled with: filling a cell with it changes its pixels. */
inline constexpr uint8 EditSeed = 113;

/**
 * Returns the render texture an asset saved before the tiled image storage holds, read through its legacy property;
 * null, with a warning logged, when the owner has no Texture property.
 */
inline UObject* LegacyRenderTexture(TNotNull<UObject*> Owner)
{
    const UClass* OwnerClass = Owner->GetClass();
    const FObjectProperty* Property = FindFProperty<FObjectProperty>(OwnerClass, TEXT("Texture"));
    if (!Property)
    {
        UE_LOGF(LogTemp, Warning, "%ls has no Texture property.", *Owner->GetName());
        return nullptr;
    }
    return Property->GetObjectPropertyValue_InContainer(Owner);
}

/** Returns a raster cell of the first layer of an animation of MakeAnimation(). */
inline UOdysseyAnimationCellImageRaster* Cell(TNotNull<UOdysseyAnimation*> Animation, int32 Index)
{
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation);
    const TConstArrayView<UOdysseyLayer*> RootLayers = LayerStack->GetRootLayers();
    UOdysseyAnimationLayer* Layer = CastChecked<UOdysseyAnimationLayer>(RootLayers[0]);
    const TConstArrayView<UOdysseyAnimationCell*> Cells = Layer->GetCells();
    return CastChecked<UOdysseyAnimationCellImageRaster>(Cells[Index]);
}

/** The 8-bit encoded color Fill() writes at a pixel. */
inline FColor FillColor(uint8 Seed, int32 PixelX, int32 PixelY)
{
    return FColor(Seed, uint8((PixelX * 3 + PixelY * 5) % 251), uint8(255 - Seed), uint8(255));
}

/** Fills a raster cell with a pattern of the seed, whose channels differ, so that swapped channels are detected. */
inline void Fill(TNotNull<UOdysseyAnimationCellImageRaster*> Target, uint8 Seed)
{
    FOdysseyRasterContent& RasterContent = Target->GetRasterContent();
    Odyssey::RasterContentBlocks::EditBlock(RasterContent, [Seed](ULIS::FBlock& Block) -> void
    {
        // Both animation formats have four channels; write through ULIS for the float variant too.
        for (int32 PixelY = 0; PixelY < Height; ++PixelY)
        {
            for (int32 PixelX = 0; PixelX < Width; ++PixelX)
            {
                const FColor Color = FillColor(Seed, PixelX, PixelY);
                const ULIS::FColor BlockColor(ULIS::Format_RGBA8, {Color.R, Color.G, Color.B, Color.A});
                Block.SetPixel(PixelX, PixelY, BlockColor);
            }
        }
    });
}

/**
 * Returns the linear colors an 8-bit animation renders for a cell filled by Fill(): the encoded colors, decoded.
 * Only for EOdysseyAnimationFormat::BGRA8 animations.
 */
inline TArray<FLinearColor> ExpectedFillPixels(uint8 Seed)
{
    TArray<FLinearColor> Pixels;
    Pixels.Reserve(Width * Height);
    for (int32 Index = 0; Index < Width * Height; ++Index)
    {
        const FColor Color = FillColor(Seed, Index % Width, Index / Width);
        const FLinearColor Pixel = FLinearColor::FromSRGBColor(Color);
        Pixels.Add(Pixel);
    }
    return Pixels;
}

/**
 * Creates an animation of one raster layer, current, holding two cells: the first exposed on two frames and filled with FirstSeed,
 * the second exposed on three frames and filled with SecondSeed.
 */
inline UOdysseyAnimation* MakeAnimation(UObject* Outer, EOdysseyAnimationFormat Format)
{
    UOdysseyAnimation* Animation = NewObject<UOdysseyAnimation>(Outer, NAME_None, RF_Public | RF_Transactional);
    Animation->Init(Width, Height, Format, 24.0f);
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetOrCreateLayerStack(Animation);
    UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
    UOdysseyLayer* const AddedLayer = LayerStack->AddLayer(RasterLayerClass);
    UOdysseyAnimationLayer* Layer = CastChecked<UOdysseyAnimationLayer>(AddedLayer);
    LayerStack->SetCurrentLayer(Layer);
    UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
    UOdysseyAnimationCell* const FirstCell = Layer->AddCell(RasterCellClass);
    UOdysseyAnimationCellImageRaster* First = CastChecked<UOdysseyAnimationCellImageRaster>(FirstCell);
    UOdysseyAnimationCell* const SecondCell = Layer->AddCell(RasterCellClass);
    UOdysseyAnimationCellImageRaster* Second = CastChecked<UOdysseyAnimationCellImageRaster>(SecondCell);
    First->SetExposure(2);
    Second->SetExposure(3);
    Fill(First, FirstSeed);
    Fill(Second, SecondSeed);
    return Animation;
}

/** Creates a linear float render target of the size of the animations of MakeAnimation(). */
inline TStrongObjectPtr<UTextureRenderTarget2D> MakeRenderTarget()
{
    UTextureRenderTarget2D* const NewTarget = NewObject<UTextureRenderTarget2D>();
    TStrongObjectPtr<UTextureRenderTarget2D> Target(NewTarget);
    Target->InitCustomFormat(Width, Height, PF_A32B32G32R32F, true);
    Target->UpdateResourceImmediate(true);
    return Target;
}

/** Waits for the rendering commands and returns the linear pixels of a render target; empty, with the reason logged, when they cannot be read. */
inline TArray<FLinearColor> ReadPixels(TNotNull<UTextureRenderTarget2D*> Target)
{
    FlushRenderingCommands();
    TArray<FLinearColor> Pixels;
    FTextureRenderTargetResource* const Resource = Target->GameThread_GetRenderTargetResource();
    if (!Resource)
    {
        UE_LOGF(LogTemp, Error, "Cannot read %ls: it has no resource.", *Target->GetName());
        return {};
    }

    FReadSurfaceDataFlags ReadFlags(RCM_MinMax);
    ReadFlags.SetLinearToGamma(false);
    if (!Resource->ReadLinearColorPixels(Pixels, ReadFlags))
    {
        UE_LOGF(LogTemp, Error, "Cannot read the pixels of %ls.", *Target->GetName());
        return {};
    }
    return Pixels;
}

/** Renders an animation with a copy of a render context, or a default one when null, given the rendering type, and returns its linear pixels. */
inline TArray<FLinearColor> RenderWithContext(TNotNull<UOdysseyAnimation*> Animation, EOdysseyRenderingType Type, const FOdysseyRenderContext* RenderContext)
{
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeRenderTarget();
    FOdysseyRenderContext TypedContext;
    if (RenderContext)
    {
        TypedContext = *RenderContext;
    }
    TypedContext.Type = Type;
    Animation->Render_GameThread(Target.Get(), TypedContext);
    return ReadPixels(Target.Get());
}

/** Renders a frame of an animation as a view does, showing the active edit sessions, with rendering options, and returns its linear pixels. */
inline TArray<FLinearColor> Render(TNotNull<UOdysseyAnimation*> Animation, int32 Frame, EOdysseyRenderingType Type, EOdysseyRenderingFlags RenderingFlags)
{
    FOdysseyRenderContext RenderContext;
    RenderContext.Flags = RenderingFlags;
    FOdysseyRasterEditSession::AddOverrides(RenderContext);
    RenderContext.FindOrAddExtension<FOdysseyAnimationRenderContext>().Frame = FFrameNumber(Frame);
    return RenderWithContext(Animation, Type, &RenderContext);
}

/** Render() without rendering option. */
inline TArray<FLinearColor> Render(TNotNull<UOdysseyAnimation*> Animation, int32 Frame, EOdysseyRenderingType Type)
{
    return Render(Animation, Frame, Type, EOdysseyRenderingFlags::None);
}

/** Checks that two renders of the size of the animations of MakeAnimation() match, pixel by pixel. */
inline bool ComparePixels(FAutomationTestBase& Test, FStringView What, TConstArrayView<FLinearColor> Expected, TConstArrayView<FLinearColor> Actual, float Tolerance)
{
    const FString Label(What);
    if (!Test.TestEqual(Label + TEXT(": rendered pixel count"), Actual.Num(), Width * Height)
        || !Test.TestEqual(Label + TEXT(": reference pixel count"), Expected.Num(), Actual.Num()))
    {
        return false;
    }

    float MaxDifference = 0.0f;
    for (int32 Index = 0; Index < Actual.Num(); ++Index)
    {
        const FLinearColor Difference = Actual[Index] - Expected[Index];
        const float RedDifference = FMath::Abs(Difference.R);
        const float GreenDifference = FMath::Abs(Difference.G);
        const float BlueDifference = FMath::Abs(Difference.B);
        const float AlphaDifference = FMath::Abs(Difference.A);
        const float RedGreenDifference = FMath::Max(RedDifference, GreenDifference);
        const float BlueAlphaDifference = FMath::Max(BlueDifference, AlphaDifference);
        const float PixelDifference = FMath::Max(RedGreenDifference, BlueAlphaDifference);
        MaxDifference = FMath::Max(MaxDifference, PixelDifference);
        if (!Actual[Index].Equals(Expected[Index], Tolerance))
        {
            Test.AddError(FString::Printf(TEXT("%s: pixel %d differs: %s vs %s"), *Label, Index,
                *Expected[Index].ToString(), *Actual[Index].ToString()));
            return false;
        }
    }
    Test.AddInfo(FString::Printf(TEXT("%s: maximum component difference %.7f"), *Label, MaxDifference));
    return true;
}

/** Checks that every pixel of a render of the size of the animations of MakeAnimation() has the given color. */
inline bool CheckUniform(FAutomationTestBase& Test, FStringView What, TConstArrayView<FLinearColor> Pixels, FLinearColor Expected, float Tolerance)
{
    const FString Label(What);
    if (!Test.TestEqual(Label + TEXT(": pixel count"), Pixels.Num(), Width * Height))
    {
        return false;
    }

    for (int32 Index = 0; Index < Pixels.Num(); ++Index)
    {
        if (!Pixels[Index].Equals(Expected, Tolerance))
        {
            Test.AddError(FString::Printf(TEXT("%s: pixel (%d, %d) expected %s, got %s"), *Label, Index % Width, Index / Width,
                *Expected.ToString(), *Pixels[Index].ToString()));
            return false;
        }
    }
    return true;
}

/** Returns the raster cells of the root layers of an animation. */
inline TArray<UOdysseyAnimationCellImageRaster*> RasterCells(TNotNull<UOdysseyAnimation*> Animation)
{
    TArray<UOdysseyAnimationCellImageRaster*> Cells;
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation);
    const TConstArrayView<UOdysseyLayer*> Layers = LayerStack->GetRootLayers();
    for (UOdysseyLayer* Layer : Layers)
    {
        UOdysseyAnimationLayer* AnimationLayer = CastChecked<UOdysseyAnimationLayer>(Layer);
        const TConstArrayView<UOdysseyAnimationCell*> LayerCells = AnimationLayer->GetCells();
        for (UOdysseyAnimationCell* AnimationCell : LayerCells)
        {
            if (UOdysseyAnimationCellImageRaster* RasterCell = Cast<UOdysseyAnimationCellImageRaster>(AnimationCell))
            {
                Cells.Add(RasterCell);
            }
        }
    }
    return Cells;
}

/**
 * Replaces the editor transaction buffer with a private one for its lifetime,
 * so that a test neither records into the user's undo history nor depends on it.
 */
class FScopedTestTransactionBuffer
{
public:
    /** Installs a new private buffer as the editor transaction buffer. */
    FScopedTestTransactionBuffer()
        : TestBuffer(MakeBuffer())
        , OriginalBuffer(GEditor->Trans.Get())
        , Guard(GEditor->Trans, TestBuffer.Get())
    {
    }

    /** Returns the private buffer, e.g. to inspect its transactions. */
    UTransBuffer* Get() const
    {
        return TestBuffer.Get();
    }

private:
    /** Creates an initialized transaction buffer in the transient package. */
    static UTransBuffer* MakeBuffer()
    {
        UPackage* const TransientPackage = GetTransientPackage();
        UTransBuffer* Buffer = NewObject<UTransBuffer>(TransientPackage);
        Buffer->Initialize(1024 * 1024);
        return Buffer;
    }

    /** The buffer the editor records into during the test. */
    TStrongObjectPtr<UTransBuffer> TestBuffer;
    /** Keeps the user's buffer alive while it is not referenced by the editor. */
    TStrongObjectPtr<UTransactor> OriginalBuffer;
    /** Swaps GEditor->Trans for TestBuffer and restores the user's buffer on destruction. */
    TGuardValue<TObjectPtr<UTransactor>> Guard;
};

/** Mounts a content root on the intermediate directory of the animation tests for its lifetime, to save and reload test packages. */
struct FScopedTestMountPoint
{
    /** Mounts the content root InMount, e.g. "/OdysseyAnimationTest/", on the intermediate directory of the animation tests. */
    explicit FScopedTestMountPoint(const TCHAR* InMount)
        : Mount(InMount)
        , Directory(MakeDirectory())
    {
        FPackageName::RegisterMountPoint(Mount, Directory + TEXT("/"));
    }

    /** Unmounts the content root. */
    ~FScopedTestMountPoint()
    {
        FPackageName::UnRegisterMountPoint(Mount, Directory + TEXT("/"));
    }

    FScopedTestMountPoint(const FScopedTestMountPoint&) = delete;
    FScopedTestMountPoint& operator=(const FScopedTestMountPoint&) = delete;

    /** The content root, e.g. "/OdysseyAnimationTest/". */
    const FString Mount;
    /** The absolute directory the content root is mounted on. */
    const FString Directory;

private:
    /** Returns the absolute intermediate directory of the animation tests. */
    static FString MakeDirectory()
    {
        const FString PluginsDirectory = FPaths::ProjectPluginsDir();
        const FString RelativeDirectory = PluginsDirectory / TEXT("Odyssey-Plugin/Intermediate/OdysseyAnimationTests/");
        return FPaths::ConvertRelativePathToFull(RelativeDirectory);
    }
};

/** Returns the image the frames of a run of an animation show, or nullptr when the run has none. */
inline const FOdysseyAnimationImage* RunImage(TNotNull<const UOdysseyAnimation*> Animation, const int32 RunIndex)
{
    const FOdysseyAnimationRunTable& RunTable = Animation->GetRunTable();
    const TConstArrayView<FOdysseyAnimationRun> Runs = RunTable.GetRuns();
    const TConstArrayView<FOdysseyAnimationImage> Images = Animation->GetImages();
    const int32 ImageIndex = Runs[RunIndex].ImageIndex;
    if (!Images.IsValidIndex(ImageIndex))
    {
        return nullptr;
    }
    return &Images[ImageIndex];
}

/** Returns the linear colors of the BGRA8 sRGB encoded pixels of an image of an animation. */
inline TArray<FLinearColor> DecodedPixels(const FOdysseyAnimationImage& Image)
{
    const FSharedBuffer Pixels = Image.GetPixels();
    const FColor* ColorData = static_cast<const FColor*>(Pixels.GetData());
    const int32 NumColors = static_cast<int32>(Pixels.GetSize() / sizeof(FColor));
    const TConstArrayView<FColor> Colors(ColorData, NumColors);
    TArray<FLinearColor> LinearColors;
    LinearColors.Reserve(Colors.Num());
    for (const FColor Color : Colors)
    {
        const FLinearColor LinearColor = FLinearColor::FromSRGBColor(Color);
        LinearColors.Add(LinearColor);
    }
    return LinearColors;
}

/** Returns the Windows target platform, which every editor that runs these tests can cook for; null, with a test error, without it. */
inline const ITargetPlatform* FindWindowsPlatform(FAutomationTestBase& Test)
{
    ITargetPlatformManagerModule& PlatformManager = GetTargetPlatformManagerRef();
    const ITargetPlatform* const Platform = PlatformManager.FindTargetPlatform(TEXTVIEW("Windows"));
    Test.TestNotNull(TEXT("Windows target platform"), Platform);
    return Platform;
}

/** Returns a target platform an editor may not have, or null, with a warning that the test is skipped, when it does not. */
inline const ITargetPlatform* FindOptionalPlatform(FAutomationTestBase& Test, const FStringView PlatformName)
{
    ITargetPlatformManagerModule& PlatformManager = GetTargetPlatformManagerRef();
    const ITargetPlatform* const Platform = PlatformManager.FindTargetPlatform(PlatformName);
    if (Platform == nullptr)
    {
        TStringBuilder<128> Message;
        Message << TEXT("SKIPPED: the target platform ") << PlatformName << TEXT(" is not installed.");
        const FString MessageString = Message.ToString();
        Test.AddWarning(MessageString);
    }
    return Platform;
}

/** Returns the number of textures in a package. */
inline int32 CountTextures(TNotNull<UPackage*> Package)
{
    int32 NumTextures = 0;
    ForEachObjectWithPackage(Package, [&NumTextures](UObject* Object) -> bool
    {
        if (Object->IsA<UTexture2D>())
        {
            NumTextures++;
        }
        return true;
    });
    return NumTextures;
}

/** Counts the rendering changes a node announces while this counter exists. */
class FRenderingChangeCounter
{
public:
    /** Starts counting the changes announced with the rendering id InId. */
    explicit FRenderingChangeCounter(FGuid InId)
        : Id(InId)
    {
        IOdysseyRenderingAbility::FOnChanged& Delegate = IOdysseyRenderingAbility::OnRenderingChangedDelegate();
        Handle = Delegate.AddLambda([this](const FOdysseyRenderingChangedEvent& Event) -> void
        {
            if (Event.GetId() != Id)
            {
                return;
            }

            const EOdysseyRenderingChangeFlags ChangeFlags = Event.GetFlags();
            if (EnumHasAnyFlags(ChangeFlags, EOdysseyRenderingChangeFlags::EditorOnly))
            {
                ++NumEditorOnlyChanges;
            }

            if (Event.GetType() == EOdysseyRenderingChangeType::Composition)
            {
                ++NumCompositionChanges;
            }
            else
            {
                ++NumValueChanges;
            }
        });
    }

    /** Stops counting. */
    ~FRenderingChangeCounter()
    {
        IOdysseyRenderingAbility::FOnChanged& Delegate = IOdysseyRenderingAbility::OnRenderingChangedDelegate();
        Delegate.Remove(Handle);
    }

    FRenderingChangeCounter(const FRenderingChangeCounter&) = delete;
    FRenderingChangeCounter& operator=(const FRenderingChangeCounter&) = delete;

    /** Returns the number of changes of the image of the node announced so far. */
    int32 GetNumValueChanges() const
    {
        return NumValueChanges;
    }

    /** Returns the number of changes of the nodes the node is rendered from announced so far. */
    int32 GetNumCompositionChanges() const
    {
        return NumCompositionChanges;
    }

    /** Returns the number of changes of either kind announced so far as editor-only. */
    int32 GetNumEditorOnlyChanges() const
    {
        return NumEditorOnlyChanges;
    }

private:
    /** The rendering id of the node whose changes are counted. */
    const FGuid Id;

    /** The binding to IOdysseyRenderingAbility::OnRenderingChangedDelegate(). */
    FDelegateHandle Handle;

    /** The value changes counted so far. */
    int32 NumValueChanges = 0;

    /** The composition changes counted so far. */
    int32 NumCompositionChanges = 0;

    /** The changes of either kind counted so far that were announced as editor-only. */
    int32 NumEditorOnlyChanges = 0;
};

/** Returns the arguments the tests save their packages with. */
inline FSavePackageArgs MakeTestSaveArgs()
{
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public;
    Args.SaveFlags = SAVE_NoError;
    return Args;
}
/** Returns the arguments the tests save a package with as an autosave does. */
inline FSavePackageArgs MakeTestAutosaveArgs()
{
    FSavePackageArgs Args = MakeTestSaveArgs();
    Args.SaveFlags |= SAVE_FromAutosave;
    return Args;
}

/** An animation in a package of its own, which the test saves to a file deleted afterwards. */
class FSavedAnimation
{
public:
    /** Creates an animation of MakeAnimation() in a new package of a test content root. */
    explicit FSavedAnimation(const FScopedTestMountPoint& MountPoint)
        : FSavedAnimation(MountPoint, [](UPackage* InPackage) -> UOdysseyAnimation*
        {
            return MakeAnimation(InPackage, EOdysseyAnimationFormat::BGRA8);
        })
    {
    }

    /** Creates, in a new package of a test content root, the animation a function makes in the package it is given. */
    explicit FSavedAnimation(const FScopedTestMountPoint& MountPoint, TFunctionRef<UOdysseyAnimation*(UPackage*)> MakeAnimationIn)
        : Id(FGuid::NewGuid().ToString(EGuidFormats::Digits))
        , Filename(MountPoint.Directory / (Id + TEXT(".uasset")))
        , Package(CreatePackage(*(MountPoint.Mount + Id)))
        , Animation(MakeAnimationIn(Package))
    {
        IFileManager::Get().MakeDirectory(*MountPoint.Directory, true);
    }

    /** Deletes the saved file. */
    ~FSavedAnimation()
    {
        IFileManager::Get().Delete(*Filename);
    }

    /** Not copyable: the destructor deletes the saved file. */
    FSavedAnimation(const FSavedAnimation&) = delete;

    /** Not assignable: the destructor deletes the saved file. */
    FSavedAnimation& operator=(const FSavedAnimation&) = delete;

    /** Returns the animation. */
    UOdysseyAnimation* Get() const
    {
        return Animation.Get();
    }

    /** Returns the file the package is saved to. */
    const FString& GetFilename() const
    {
        return Filename;
    }

    /** Saves the package, which renders the changed images of the animation; false when the save fails. */
    bool Save() const
    {
        const FSavePackageArgs Args = MakeTestSaveArgs();
        return Save(Args);
    }

    /** Saves the package with the given arguments; false when the save fails. */
    bool Save(const FSavePackageArgs& Args) const
    {
        return UPackage::SavePackage(Package, Animation.Get(), *Filename, Args);
    }

private:
    /** The name of the package. */
    const FString Id;

    /** Value of GetFilename(). */
    const FString Filename;

    /** The package of the animation, kept alive by the animation. */
    UPackage* const Package;

    /** The animation under test, kept alive for the lifetime of this object. */
    const TStrongObjectPtr<UOdysseyAnimation> Animation;
};

/** A saved animation loaded again from its file, beside the original. */
class FReloadedAnimation
{
public:
    /** Loads the saved package of an animation again, after moving the original package out of its name. */
    explicit FReloadedAnimation(const TNotNull<UOdysseyAnimation*> Original)
    {
        UPackage* const Package = Original->GetPackage();
        const FString PackageName = Package->GetName();
        const FString AssetName = Original->GetName();
        const FString MovedName = PackageName + TEXT("_Original");
        Package->Rename(*MovedName, nullptr, REN_DontCreateRedirectors | REN_NonTransactional);
        LoadedPackage = LoadPackage(nullptr, *PackageName, LOAD_None);
        if (LoadedPackage)
        {
            Loaded = FindObject<UOdysseyAnimation>(LoadedPackage, *AssetName);
        }
    }

    /** Releases the file of the loaded package, which the test deletes. */
    ~FReloadedAnimation()
    {
        if (LoadedPackage)
        {
            ResetLoaders(LoadedPackage);
        }
    }

    /** Not copyable: the destructor releases the file. */
    FReloadedAnimation(const FReloadedAnimation&) = delete;

    /** Not assignable: the destructor releases the file. */
    FReloadedAnimation& operator=(const FReloadedAnimation&) = delete;

    /** Returns the loaded animation, or nullptr when it could not be loaded. */
    UOdysseyAnimation* Get() const
    {
        return Loaded;
    }

    /** Saves the loaded package to a file; false when the save fails. Requires a loaded animation. */
    bool Save(const FString& Filename) const
    {
        const FSavePackageArgs Args = MakeTestSaveArgs();
        return UPackage::SavePackage(LoadedPackage, Loaded, *Filename, Args);
    }

private:
    /** The package loaded from the saved file; nullptr when the load failed. */
    UPackage* LoadedPackage = nullptr;

    /** Value of Get(). */
    UOdysseyAnimation* Loaded = nullptr;
};
}

#endif
