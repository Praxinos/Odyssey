// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Editor/EditorEngine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageCoreUtils.h"
#include "Logging/StructuredLog.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "TextureCompiler.h"
#include "TextureResource.h"
#include "UObject/Linker.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "UObject/WeakObjectPtr.h"

#include "Editing/OdysseyRasterEditSession.h"
#include "OdysseyRenderContext.h"
#include "OdysseyRenderingType.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTextureLayerStackUserData.h"
#include "OdysseyTextureRenderingAbility.h"
#include "OdysseyTiledImage.h"

/** Fixtures shared by the automation tests of the OdysseyTexture module. */
namespace Odyssey::TextureTests
{
/** The size of the raster pattern texture: not a multiple of the tile size, so that the last tiles are partly outside the canvas. */
constexpr int32 PatternWidth = 73;
constexpr int32 PatternHeight = 67;

/** Returns the color of the raster test pattern at a pixel: varying colors, opaque or half transparent alpha. */
inline FLinearColor RasterPatternColor(int32 PixelX, int32 PixelY)
{
    float Alpha = 1.0f;
    if ((PixelX + PixelY) % 3 == 0)
    {
        Alpha = 0.5f;
    }
    return FLinearColor(float(PixelX % 17) / 16.0f, float(PixelY % 13) / 12.0f, 0.25f, Alpha);
}

/** Adds a layer stack to a texture, updated manually so that the tests decide when the texture source is written. */
inline UOdysseyTextureLayerStackUserData* AddLayerStack(TNotNull<UTexture2D*> Texture)
{
    UOdysseyTextureLayerStackUserData* UserData = NewObject<UOdysseyTextureLayerStackUserData>(Texture);
    Texture->AddAssetUserData(UserData);
    UserData->InitWithDefaultLayerStack();
    UserData->LayerStack->SetTextureUpdateMode(EOdysseyTextureLayerStackTextureUpdateMode::Manually);
    return UserData;
}

/** Returns the layer stack of a texture created with AddLayerStack(), or loaded with one. */
inline UOdysseyTextureLayerStack* GetLayerStack(TNotNull<UTexture2D*> Texture)
{
    UClass* const UserDataClass = UOdysseyTextureLayerStackUserData::StaticClass();
    UAssetUserData* const AssetUserData = Texture->GetAssetUserDataOfClass(UserDataClass);
    return CastChecked<UOdysseyTextureLayerStackUserData>(AssetUserData)->LayerStack;
}

/** Creates a linear texture of PatternWidth x PatternHeight holding the raster test pattern, stored in the given source format. */
inline UTexture2D* MakePatternTexture(UObject* Outer, ETextureSourceFormat Format)
{
    UTexture2D* Texture = NewObject<UTexture2D>(Outer, NAME_None, RF_Public | RF_Transactional);
    FImage Image(PatternWidth, PatternHeight, ERawImageFormat::RGBA32F, EGammaSpace::Linear);
    const TArrayView64<FLinearColor> ImagePixels = Image.AsRGBA32F();
    for (int32 Row = 0; Row < PatternHeight; ++Row)
    {
        for (int32 Column = 0; Column < PatternWidth; ++Column)
        {
            ImagePixels[Row * PatternWidth + Column] = RasterPatternColor(Column, Row);
        }
    }

    FImage Converted;
    const ERawImageFormat::Type RawFormat = FImageCoreUtils::ConvertToRawImageFormat(Format);
    Image.CopyTo(Converted, RawFormat, EGammaSpace::Linear);
    Texture->Source.Init(Converted);
    Texture->SRGB = false;
    Texture->MipGenSettings = TMGS_NoMipmaps;
    Texture->CompressionSettings = TC_VectorDisplacementmap;
    Texture->UpdateResource();
    FTextureCompilingManager& CompilingManager = FTextureCompilingManager::Get();
    CompilingManager.FinishCompilation({ Texture });
    return Texture;
}

/** Adds a layer stack to a texture made by MakePatternTexture() and returns its raster layer, which holds the pattern. */
inline UOdysseyTextureLayerImageRaster* MakePatternLayer(TNotNull<UTexture2D*> Texture)
{
    UOdysseyTextureLayerStackUserData* const UserData = AddLayerStack(Texture);
    UOdysseyLayer* const CurrentLayer = UserData->LayerStack->GetCurrentLayer();
    return CastChecked<UOdysseyTextureLayerImageRaster>(CurrentLayer);
}

/** Creates a float render target, which keeps every value when read back as linear colors. */
inline TStrongObjectPtr<UTextureRenderTarget2D> MakeFloatRenderTarget(FIntPoint Size)
{
    TStrongObjectPtr<UTextureRenderTarget2D> Target(NewObject<UTextureRenderTarget2D>());
    Target->InitCustomFormat(Size.X, Size.Y, PF_A32B32G32R32F, true);
    Target->UpdateResourceImmediate(true);
    return Target;
}

/**
 * Waits for the queued rendering and reads a render target back as linear colors, without conversion.
 * Logs an error and returns an empty array when the render target cannot be read.
 */
inline TArray<FLinearColor> ReadRenderTarget(TNotNull<UTextureRenderTarget2D*> Target)
{
    FlushRenderingCommands();
    TArray<FLinearColor> Pixels;
    FReadSurfaceDataFlags Flags(RCM_MinMax);
    Flags.SetLinearToGamma(false);
    FTextureRenderTargetResource* const Resource = Target->GameThread_GetRenderTargetResource();
    if (!Resource)
    {
        UE_LOGF(LogTemp, Error, "Cannot read %ls: it has no resource.", *Target->GetName());
        return {};
    }

    if (!Resource->ReadLinearColorPixels(Pixels, Flags))
    {
        UE_LOGF(LogTemp, Error, "Cannot read the pixels of %ls.", *Target->GetName());
        return {};
    }
    return Pixels;
}

/** Whether a render shows the active edit sessions, as a view does. */
enum class EEditSessionDisplay : uint8
{
    /** The render shows the committed pixels only. */
    Hidden,
    /** The render shows the active edit sessions, as a view does. */
    Shown
};

/**
 * Renders the pipeline of a node into a new float render target cleared to transparent, and reads it back.
 * @param SessionDisplay Shown to render as a view does, showing the active edit sessions.
 * @param RenderType The EOdysseyRenderingType of the render context.
 * @return The pixels, or an empty array, after logging a warning, when the node builds no render function.
 */
inline TArray<FLinearColor> ReadRenderPipeline(const IOdysseyTextureRenderingAbility* Renderer, FIntPoint Size, EEditSessionDisplay SessionDisplay,
    FIntRect SourceRect, FIntRect DestinationRect, const FMatrix& Transform, EOdysseyRenderingType RenderType = EOdysseyRenderingType::Render)
{
    FOdysseyRenderContext Context;
    Context.Type = RenderType;
    if (SessionDisplay == EEditSessionDisplay::Shown)
    {
        FOdysseyRasterEditSession::AddOverrides(Context);
    }

    IOdysseyTextureRenderingAbility::FRenderFunction Draw;
    if (!Renderer->BuildRenderFunction(Context, Draw))
    {
        UE_LOGFMT(LogTemp, Warning, "Cannot read the render function: the node builds none.");
        return {};
    }

    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeFloatRenderTarget(Size);
    ENQUEUE_RENDER_COMMAND(OdysseyTextureTestRender)(
        [Target, Draw = MoveTemp(Draw), SourceRect, DestinationRect, Transform](FRHICommandListImmediate& RHICmdList) -> void
        {
            FRDGBuilder Graph(RHICmdList);
            FTextureRenderTargetResource* const Resource = Target->GetRenderTargetResource();
            FRDGTextureRef Destination = Resource->GetRenderTargetTexture(Graph);
            AddClearRenderTargetPass(Graph, Destination, FLinearColor::Transparent);
            Draw(Graph, GMaxRHIShaderPlatform, Destination, SourceRect, DestinationRect, Transform);
            Graph.Execute();
        });
    return ReadRenderTarget(Target.Get());
}

/** Renders the whole canvas of a node, of the given size, without transform. */
inline TArray<FLinearColor> ReadRenderPipeline(const IOdysseyTextureRenderingAbility* Renderer, FIntPoint Size,
    EEditSessionDisplay SessionDisplay = EEditSessionDisplay::Shown, EOdysseyRenderingType RenderType = EOdysseyRenderingType::Render)
{
    const FIntRect Rect(FIntPoint::ZeroValue, Size);
    return ReadRenderPipeline(Renderer, Size, SessionDisplay, Rect, Rect, FMatrix::Identity, RenderType);
}

/** Reads the tiles of an image directly, without the render path of its owner. */
inline TArray<FLinearColor> ReadTiledImage(TNotNull<const UOdysseyTiledImage*> Image, FIntPoint Size = FIntPoint(PatternWidth, PatternHeight))
{
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeFloatRenderTarget(Size);
    const FIntRect Rect(FIntPoint::ZeroValue, Size);
    Image->Render(Target.Get(), Rect, FIntPoint::ZeroValue);
    return ReadRenderTarget(Target.Get());
}

/** Compares two whole images, reporting the first differing pixel. */
inline bool ComparePixels(FAutomationTestBase& Test, FStringView What, TConstArrayView<FLinearColor> Expected, TConstArrayView<FLinearColor> Actual,
    float Tolerance, int32 RowWidth = PatternWidth)
{
    const FString Label(What);
    if (!Test.TestEqual(Label + TEXT(": pixel count"), Actual.Num(), Expected.Num()) || Actual.IsEmpty())
    {
        return false;
    }

    for (int32 Index = 0; Index < Expected.Num(); ++Index)
    {
        if (!Actual[Index].Equals(Expected[Index], Tolerance))
        {
            const FString ExpectedText = Expected[Index].ToString();
            const FString ActualText = Actual[Index].ToString();
            Test.AddError(FString::Printf(TEXT("%s: pixel (%d, %d) expected %s, got %s"), *Label, Index % RowWidth, Index / RowWidth, *ExpectedText,
                *ActualText));
            return false;
        }
    }
    return true;
}

/** Checks that every pixel of a whole image has the given color. */
inline bool CheckUniform(FAutomationTestBase& Test, FStringView What, TConstArrayView<FLinearColor> Pixels, FLinearColor Expected, float Tolerance,
    FIntPoint Size = FIntPoint(PatternWidth, PatternHeight))
{
    const FString Label(What);
    if (!Test.TestEqual(Label + TEXT(": pixel count"), Pixels.Num(), Size.X * Size.Y))
    {
        return false;
    }

    for (int32 Index = 0; Index < Pixels.Num(); ++Index)
    {
        if (!Pixels[Index].Equals(Expected, Tolerance))
        {
            const FString ExpectedText = Expected.ToString();
            const FString ActualText = Pixels[Index].ToString();
            Test.AddError(FString::Printf(TEXT("%s: pixel (%d, %d) expected %s, got %s"), *Label, Index % Size.X, Index / Size.X, *ExpectedText,
                *ActualText));
            return false;
        }
    }
    return true;
}

/** Returns the tile ids of an image, read from its private "Tiles" map; reports a test error and returns an empty map when the map is missing. */
inline TMap<FIntPoint, FOdysseyTileId> ReadTileIds(FAutomationTestBase& Test, TNotNull<const UOdysseyTiledImage*> Image)
{
    // TODO: use a public accessor of the tile ids once UOdysseyTiledImage has one.
    UClass* const ImageClass = Image->GetClass();
    const FMapProperty* Property = FindFProperty<FMapProperty>(ImageClass, TEXT("Tiles"));
    if (!Test.TestNotNull(TEXT("UOdysseyTiledImage stores its tile ids in its \"Tiles\" map"), Property))
    {
        return {};
    }
    return *Property->ContainerPtrToValuePtr<TMap<FIntPoint, FOdysseyTileId>>(Image);
}

/** Renders the layer stack into the texture source and returns its bytes; logs an error and returns an empty array when the source cannot be read. */
inline TArray<FColor> ReadTextureBytes(TNotNull<UTexture2D*> Texture, TNotNull<UOdysseyTextureLayerStack*> Stack)
{
    Stack->UpdateTexture(true);
    FImage Image;
    if (!Texture->Source.GetMipImage(Image, 0))
    {
        UE_LOGF(LogTemp, Error, "Cannot read the source of %ls.", *Texture->GetName());
        return {};
    }
    const TArrayView64<FColor> Bytes = Image.AsBGRA8();
    return TArray<FColor>(Bytes.GetData(), Bytes.Num());
}

/** A package saved to a temporary file under the Intermediate folder of the plugin, mounted while this object lives. */
class FTemporaryPackageFile
{
public:
    /** Mounts the temporary folder at the given mount point and names a new package file in it. */
    explicit FTemporaryPackageFile(FStringView InMountPoint)
        : MountPoint(InMountPoint)
    {
        const FString PluginsDir = FPaths::ProjectPluginsDir();
        const FString FullDirectory = FPaths::ConvertRelativePathToFull(PluginsDir / TEXT("Odyssey-Plugin/Intermediate/OdysseyTextureTests"));
        Directory = FullDirectory + TEXT("/");
        const FGuid Guid = FGuid::NewGuid();
        const FString Id = Guid.ToString(EGuidFormats::Digits);
        PackageName = MountPoint + Id;
        Filename = Directory / (Id + TEXT(".uasset"));
        FPackageName::RegisterMountPoint(MountPoint, Directory);
        const FString FileDirectory = FPaths::GetPath(Filename);
        IFileManager& FileManager = IFileManager::Get();
        FileManager.MakeDirectory(*FileDirectory, true);
    }

    /** Releases the files of the loaded packages, deletes the file and unmounts the temporary folder. */
    ~FTemporaryPackageFile()
    {
        for (const TWeakObjectPtr<UPackage>& Loaded : LoadedPackages)
        {
            if (UPackage* Package = Loaded.Get())
            {
                ResetLoaders(Package);
            }
        }

        IFileManager& FileManager = IFileManager::Get();
        FileManager.Delete(*Filename);
        FPackageName::UnRegisterMountPoint(MountPoint, Directory);
    }

    UE_NONCOPYABLE(FTemporaryPackageFile);

    /** Creates the package saved to the file. */
    UPackage* CreatePackage() const
    {
        return ::CreatePackage(*PackageName);
    }

    /**
     * Saves a package holding an asset into the file through the editor, which broadcasts the pre-save event; needs GEditor.
     * @return False when the save fails.
     */
    bool Save(TNotNull<UPackage*> Package, TNotNull<UObject*> Asset) const
    {
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public;
        Args.SaveFlags = SAVE_NoError;
        return GEditor->SavePackage(Package, Asset, *Filename, Args);
    }

    /**
     * Loads the package from the file. The package held in memory is renamed with a suffix and kept alive,
     * so that the load reads the file instead of finding it in memory.
     * @return The loaded package, or null, after logging a warning, when the file cannot be loaded.
     */
    UPackage* LoadFromDisk(TNotNull<UPackage*> InMemory, FStringView Suffix)
    {
        FString RenamedName = PackageName;
        RenamedName.Append(Suffix);
        InMemory->Rename(*RenamedName, nullptr, REN_DontCreateRedirectors | REN_NonTransactional);
        UPackage* Loaded = LoadPackage(nullptr, *PackageName, LOAD_None);
        if (!Loaded)
        {
            UE_LOGF(LogTemp, Warning, "Cannot load the package %ls from %ls.", *PackageName, *Filename);
            return nullptr;
        }

        LoadedPackages.Add(Loaded);
        return Loaded;
    }

private:
    /** The mount point of the temporary folder, which starts the package name. */
    FString MountPoint;
    /** The full path of the temporary folder, ending with a slash. */
    FString Directory;
    /** The long name of the package saved to the file. */
    FString PackageName;
    /** The full path of the package file. */
    FString Filename;
    /** The packages loaded from the file, whose loaders the destructor resets. */
    TArray<TWeakObjectPtr<UPackage>> LoadedPackages;
};
}

#endif
