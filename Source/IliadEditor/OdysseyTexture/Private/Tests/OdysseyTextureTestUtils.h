// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Editor/EditorEngine.h"
#include "Editor/TransBuffer.h"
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
#include "UObject/UObjectGlobals.h"
#include "UObject/UObjectHash.h"
#include "UObject/UnrealType.h"
#include "UObject/WeakObjectPtr.h"

#include "Editing/OdysseyRasterBlockEdit.h"
#include "Editing/OdysseyRasterEditSession.h"
#include "OdysseyColorConversion.h"
#include "OdysseyRasterContent.h"
#include "OdysseyRasterContentBlocks.h"
#include "OdysseyRenderContext.h"
#include "OdysseyRenderingType.h"
#include "OdysseySurfaceTexture2DEditable.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "OdysseyTextureLayerImageVector.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTextureLayerStackUserData.h"
#include "OdysseyTextureRenderingAbility.h"
#include "OdysseyTiledImage.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorLayer.h"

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
    UserData->LayerStack->SetTextureUpdateMode(EOdysseyTexture2DUpdateMode::Manually);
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

/** Returns a render function filling the destination area it is given with a color. */
[[nodiscard]] inline IOdysseyTextureRenderingAbility::FRenderFunction MakeSolidRenderFunction(FLinearColor Color)
{
    return [Color](FRDGBuilder& Graph, EShaderPlatform, FRDGTextureRef Target, const FIntRect&, const FIntRect& Destination, const FMatrix&) -> void
    {
        AddClearRenderTargetPass(Graph, Target, Color, Destination);
    };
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

/** Compares two whole images within Tolerance per channel, reporting the first differing pixel; identical pixels match at any tolerance, 0 included. */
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
        // FLinearColor::Equals() compares with a strict '<': at tolerance 0 it rejects identical pixels, which must match.
        const FLinearColor& ExpectedPixel = Expected[Index];
        const FLinearColor& ActualPixel = Actual[Index];
        const bool bIdentical = ActualPixel == ExpectedPixel;
        const bool bWithinTolerance = ActualPixel.Equals(ExpectedPixel, Tolerance);
        if (!bIdentical && !bWithinTolerance)
        {
            const FString ExpectedText = ExpectedPixel.ToString();
            const FString ActualText = ActualPixel.ToString();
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

/**
 * Returns the bytes the BGRA8 source of a texture holds, without rendering its layer stack into it first;
 * logs an error and returns an empty array when the source cannot be read.
 */
inline TArray<FColor> ReadSourceBytes(TNotNull<UTexture2D*> Texture)
{
    FImage Image;
    if (!Texture->Source.GetMipImage(Image, 0))
    {
        UE_LOGF(LogTemp, Error, "Cannot read the source of %ls.", *Texture->GetName());
        return {};
    }
    const TArrayView64<FColor> Bytes = Image.AsBGRA8();
    return TArray<FColor>(Bytes.GetData(), Bytes.Num());
}

/** Renders the layer stack into the texture source and returns its bytes; logs an error and returns an empty array when the source cannot be read. */
inline TArray<FColor> ReadTextureBytes(TNotNull<UTexture2D*> Texture, TNotNull<UOdysseyTextureLayerStack*> Stack)
{
    Stack->UpdateTexture(true);
    return ReadSourceBytes(Texture);
}

/** The source formats of the textures the raster tests run with: one per precision of the tiles. */
inline const ETextureSourceFormat Formats[] = { TSF_BGRA8, TSF_RGBA16, TSF_RGBA16F, TSF_RGBA32F };

/** Returns the render texture an asset saved before the tiled image storage holds, read through its legacy property. */
inline UObject* LegacyRenderTexture(UObject* Owner)
{
    const FObjectProperty* Property = FindFProperty<FObjectProperty>(Owner->GetClass(), TEXT("Texture"));
    return Property ? Property->GetObjectPropertyValue_InContainer(Owner) : nullptr;
}

/** Renders the pipeline of a node of PatternWidth x PatternHeight as a view does, showing the active edit sessions, into a new float render target and reads it back. */
inline TArray<FLinearColor> ReadPipeline(const IOdysseyTextureRenderingAbility* Renderer,
    FIntRect SourceRect = FIntRect(0, 0, PatternWidth, PatternHeight), FIntRect DestinationRect = FIntRect(0, 0, PatternWidth, PatternHeight),
    FMatrix Transform = FMatrix::Identity)
{
    return ReadRenderPipeline(Renderer, FIntPoint(PatternWidth, PatternHeight), EEditSessionDisplay::Shown, SourceRect, DestinationRect, Transform);
}

/** Returns the test pattern as stored with the precision of the given format. */
inline TArray<FLinearColor> ExpectedPattern(ETextureSourceFormat Format, float& OutTolerance)
{
    OutTolerance = Format == TSF_BGRA8 ? 0.5f / 255.0f + 0.0001f : Format == TSF_RGBA16F ? 0.001f : 0.0001f;
    TArray<FLinearColor> Pixels;
    Pixels.Reserve(PatternWidth * PatternHeight);
    for (int32 PixelY = 0; PixelY < PatternHeight; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < PatternWidth; ++PixelX)
        {
            const FLinearColor Pixel = RasterPatternColor(PixelX, PixelY);
            Pixels.Add(Pixel);
        }
    }
    return Pixels;
}

/** Clears a layer of PatternWidth x PatternHeight by writing a transparent render target, as users other than tools do. */
inline void ClearLayer(UOdysseyTextureLayerImageRaster* Layer)
{
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    TStrongObjectPtr<UTextureRenderTarget2D> Transparent(Content.CreateRenderTarget());
    if (Transparent)
    {
        Content.Write(*Transparent, { FIntRect(0, 0, PatternWidth, PatternHeight) });
    }
}

/** Begins an edit changing no pixel on the layer, so that it renders its uncommitted edits until the edit is committed. */
inline TSharedPtr<FOdysseyRasterBlockEdit> BeginUnchangedEdit(FAutomationTestBase& Test, UOdysseyTextureLayerImageRaster* Layer)
{
    TSharedPtr<FOdysseyRasterBlockEdit> Edit = Odyssey::RasterContentBlocks::BeginBlockEdit(Layer->GetRasterContent());
    if (Test.TestTrue(TEXT("Begin an edit"), Edit.IsValid()))
    {
        Edit->Update({ FIntRect(0, 0, PatternWidth, PatternHeight) });
    }
    return Edit;
}

/**
 * Renders the node while the given layers display their uncommitted edits, then once these edits are committed into the tiles.
 * Both renders must match: the tiles keep the precision and the color encoding of the raster block.
 */
inline bool ComparePreviewAndTiles(FAutomationTestBase& Test, const IOdysseyTextureRenderingAbility* Renderer,
    const TArray<UOdysseyTextureLayerImageRaster*>& Layers, float Tolerance,
    FIntRect SourceRect = FIntRect(0, 0, PatternWidth, PatternHeight), FIntRect DestinationRect = FIntRect(0, 0, PatternWidth, PatternHeight),
    FMatrix Transform = FMatrix::Identity)
{
    TArray<TSharedPtr<FOdysseyRasterBlockEdit>> Edits;
    for (UOdysseyTextureLayerImageRaster* Layer : Layers)
    {
        Edits.Add(BeginUnchangedEdit(Test, Layer));
    }
    const TArray<FLinearColor> Preview = ReadPipeline(Renderer, SourceRect, DestinationRect, Transform);
    for (const TSharedPtr<FOdysseyRasterBlockEdit>& Edit : Edits)
    {
        if (Edit)
        {
            Edit->Commit();
        }
    }
    const TArray<FLinearColor> Tiles = ReadPipeline(Renderer, SourceRect, DestinationRect, Transform);
    return ComparePixels(Test, TEXT("Tiles render the previewed edits"), Preview, Tiles, Tolerance);
}

/** Returns the number of textures a layer owns: a raster layer storing its pixels in a tiled image owns none. */
inline int32 CountRenderTextures(UObject* Layer)
{
    TArray<UObject*> Subobjects;
    GetObjectsWithOuter(Layer, Subobjects);
    return Subobjects.FilterByPredicate([](const UObject* Object) { return Object->IsA<UTexture2D>(); }).Num();
}

/**
 * The folder where the tests of the module save assets, mounted as the content root "/OdysseyTextureTests/" while this
 * object lives. Declare one sandbox per test: a second one would empty the folder of the first.
 */
class FTestAssetSandbox
{
public:
    /** Empties the sandbox folder, so that leftovers of a crashed run do no harm, and mounts it. */
    FTestAssetSandbox()
        : MountPoint(TEXT("/OdysseyTextureTests/"))
    {
        const FString TransientDir = FPaths::AutomationTransientDir();
        const FString FullDirectory = FPaths::ConvertRelativePathToFull(TransientDir / TEXT("OdysseyTextureTests"));
        Directory = FullDirectory + TEXT("/");
        EmptyDirectory();
        IFileManager& FileManager = IFileManager::Get();
        if (!FileManager.MakeDirectory(*Directory, true))
        {
            UE_LOGF(LogTemp, Warning, "Cannot create the sandbox folder %ls.", *Directory);
        }

        FPackageName::RegisterMountPoint(MountPoint, Directory);
    }

    /** Releases the files of the packages created or loaded, unmounts the sandbox folder and empties it. */
    ~FTestAssetSandbox()
    {
        for (const TWeakObjectPtr<UPackage>& Tracked : Packages)
        {
            if (UPackage* Package = Tracked.Get())
            {
                ResetLoaders(Package);
            }
        }

        FPackageName::UnRegisterMountPoint(MountPoint, Directory);
        EmptyDirectory();
    }

    UE_NONCOPYABLE(FTestAssetSandbox);

    /** Creates a package with a new unique name in the sandbox; Save() writes its file. */
    [[nodiscard]] UPackage* CreatePackage()
    {
        const FGuid Guid = FGuid::NewGuid();
        const FString Id = Guid.ToString(EGuidFormats::Digits);
        const FString PackageName = MountPoint + Id;
        UPackage* Package = ::CreatePackage(*PackageName);
        Packages.Add(Package);
        return Package;
    }

    /**
     * Saves a package of the sandbox holding an asset into its file through the editor, which broadcasts the pre-save
     * and post-save events; needs GEditor.
     * @return False, after logging a warning, when the save fails.
     */
    bool Save(TNotNull<UPackage*> Package, TNotNull<UObject*> Asset) const
    {
        const FString PackageName = Package->GetName();
        const FString& Extension = FPackageName::GetAssetPackageExtension();
        const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, Extension);
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public;
        Args.SaveFlags = SAVE_NoError;
        const bool bSaved = GEditor->SavePackage(Package, Asset, *Filename, Args);
        if (!bSaved)
        {
            UE_LOGF(LogTemp, Warning, "Cannot save the package %ls to %ls.", *PackageName, *Filename);
        }

        return bSaved;
    }

    /**
     * Loads a package of the sandbox from its file. The package held in memory is renamed with a suffix and kept alive,
     * so that the load reads the file instead of finding it in memory.
     * @return The loaded package, or null, after logging a warning, when the file cannot be loaded.
     */
    UPackage* LoadFromDisk(TNotNull<UPackage*> InMemory, FStringView Suffix)
    {
        const FString PackageName = InMemory->GetName();
        FString RenamedName = PackageName;
        RenamedName.Append(Suffix);
        InMemory->Rename(*RenamedName, nullptr, REN_DontCreateRedirectors | REN_NonTransactional);
        UPackage* Loaded = LoadPackage(nullptr, *PackageName, LOAD_None);
        if (!Loaded)
        {
            const FString& Extension = FPackageName::GetAssetPackageExtension();
            const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, Extension);
            UE_LOGF(LogTemp, Warning, "Cannot load the package %ls from %ls.", *PackageName, *Filename);
            return nullptr;
        }

        Packages.Add(Loaded);
        return Loaded;
    }

private:
    /** Deletes the sandbox folder and its files; logs a warning when a file cannot be deleted. */
    void EmptyDirectory() const
    {
        IFileManager& FileManager = IFileManager::Get();
        if (!FileManager.DeleteDirectory(*Directory, false, true))
        {
            UE_LOGF(LogTemp, Warning, "Cannot empty the sandbox folder %ls.", *Directory);
        }
    }

private:
    /** The content root the sandbox folder is mounted as, which starts the names of its packages. */
    FString MountPoint;
    /** The full path of the sandbox folder, ending with a slash. */
    FString Directory;
    /** The packages created or loaded in the sandbox, whose loaders are reset before the folder is emptied. */
    TArray<TWeakObjectPtr<UPackage>> Packages;
};

/**
 * Replaces the editor transaction buffer with a private one while this object lives, so that a test has its own undo
 * history: it neither records into the undo history of the user nor depends on it. Needs GEditor.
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

    UE_NONCOPYABLE(FScopedTestTransactionBuffer);

private:
    /** Creates an initialized transaction buffer in the transient package. */
    [[nodiscard]] static UTransBuffer* MakeBuffer()
    {
        UPackage* const TransientPackage = GetTransientPackage();
        UTransBuffer* Buffer = NewObject<UTransBuffer>(TransientPackage);
        Buffer->Initialize(1024 * 1024);
        return Buffer;
    }

private:
    /** The buffer the editor records into during the test. */
    TStrongObjectPtr<UTransBuffer> TestBuffer;
    /** Keeps the buffer of the user alive while the editor does not reference it. */
    TStrongObjectPtr<UTransactor> OriginalBuffer;
    /** Swaps GEditor->Trans for TestBuffer, and restores the buffer of the user on destruction. */
    TGuardValue<TObjectPtr<UTransactor>> Guard;
};

/** The colors the scene of the vector tests fills the canvas with; asymmetric, so that swapped channels are detected. */
inline const FColor Fill(200, 40, 120, 255);
inline const FColor OtherFill(30, 180, 90, 255);
/** The color an uncolored scene is drawn with. */
inline const FColor Monochrome(160, 160, 160, 255);

/**
 * Creates an opaque 8-bit texture in an outer, holding the bytes Pattern returns for each of its pixels, without a layer stack
 * (see AddLayerStack()).
 * @param GammaSpace sRGB for a texture whose bytes are sRGB encoded colors, Linear for linear colors.
 * @param Size The size of the texture, in pixels.
 * @param Pattern Returns the bytes of the pixel at a column and a row.
 */
[[nodiscard]] inline UTexture2D* MakeBytesTexture(UObject* Outer, EGammaSpace GammaSpace, FIntPoint Size, TFunctionRef<FColor(int32, int32)> Pattern)
{
    UTexture2D* Texture = NewObject<UTexture2D>(Outer, NAME_None, RF_Public | RF_Transactional);
    FImage Image(Size.X, Size.Y, ERawImageFormat::BGRA8, GammaSpace);
    const TArrayView64<FColor> ImagePixels = Image.AsBGRA8();
    for (int32 PixelY = 0; PixelY < Size.Y; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Size.X; ++PixelX)
        {
            ImagePixels[PixelY * Size.X + PixelX] = Pattern(PixelX, PixelY);
        }
    }

    Texture->Source.Init(Image);
    Texture->SRGB = GammaSpace == EGammaSpace::sRGB;
    Texture->MipGenSettings = TMGS_NoMipmaps;
    Texture->UpdateResource();
    FTextureCompilingManager& CompilingManager = FTextureCompilingManager::Get();
    CompilingManager.FinishCompilation({ Texture });
    return Texture;
}

/** Returns the bytes of the pattern of the texture of the vector tests at a pixel: opaque, varying along the rows of PatternWidth pixels. */
inline FColor VectorPatternColor(int32 PixelX, int32 PixelY)
{
    const int32 Index = PixelY * PatternWidth + PixelX;
    return FColor(uint8(Index % 251), uint8((Index % 7) * 30), 60, 255);
}

/**
 * Creates an opaque 8-bit texture of PatternWidth x PatternHeight holding the bytes of VectorPatternColor(), with its layer stack
 * updated manually.
 */
inline UTexture2D* MakeTexture(UObject* Outer, bool bSRGB)
{
    EGammaSpace GammaSpace = EGammaSpace::Linear;
    if (bSRGB)
    {
        GammaSpace = EGammaSpace::sRGB;
    }

    UTexture2D* Texture = MakeBytesTexture(Outer, GammaSpace, FIntPoint(PatternWidth, PatternHeight), VectorPatternColor);
    AddLayerStack(Texture);
    return Texture;
}

/** Returns the first vector layer of a layer stack, or null when it has none. */
inline UOdysseyTextureLayerImageVector* FindVectorLayer(UOdysseyTextureLayerStack* Stack)
{
    for (UOdysseyLayer* Layer : Stack->GetLayers())
    {
        if (UOdysseyTextureLayerImageVector* VectorLayer = Cast<UOdysseyTextureLayerImageVector>(Layer))
        {
            return VectorLayer;
        }
    }
    return nullptr;
}

/** Adds a vector layer to a layer stack. */
inline UOdysseyTextureLayerImageVector* AddVectorLayer(UOdysseyTextureLayerStack* Stack)
{
    return CastChecked<UOdysseyTextureLayerImageVector>(Stack->AddLayer(UOdysseyTextureLayerImageVector::StaticClass()));
}

/**
 * Sets the color of the background of the scene, which fills the canvas when the scene is colored.
 * @param bRedraw False to change the scene without telling the layer, so that only a render of the whole canvas shows the change.
 */
inline void SetSceneColor(UOdysseyTextureLayerImageVector* Layer, const FColor& Color, bool bRedraw = true)
{
    FOdysseyVectorCell* Cell = Layer->GetVectorCell().Get();
    Cell->GetScene()->GetBackgroundBucket().SetSolidColor(Color.R, Color.G, Color.B, Color.A);
    if (bRedraw)
    {
        Cell->InvalidateRect();
        Cell->GetLayer()->RequestRedraw(Cell, 0);
    }
}

/** Adds to the layer stack of a texture a vector layer whose scene fills the canvas with Fill. The scene is not displayed yet. */
inline UOdysseyTextureLayerImageVector* AddFilledVectorLayer(TNotNull<UTexture2D*> Texture)
{
    UOdysseyTextureLayerStack* const Stack = GetLayerStack(Texture);
    UOdysseyTextureLayerImageVector* const Layer = AddVectorLayer(Stack);
    SetSceneColor(Layer, Fill);
    return Layer;
}

/** Returns the linear color the layers hold for an 8-bit color of the render: decoded when the texture is sRGB. */
inline FLinearColor Linear(const FColor& Color, bool bSRGB)
{
    return bSRGB ? FLinearColor::FromSRGBColor(Color) : Color.ReinterpretAsLinear();
}

/** The precision of the tiles: half floats for decoded colors, bytes otherwise. */
inline float Tolerance(bool bSRGB)
{
    return bSRGB ? 0.002f : 0.5f / 255.0f + 0.0001f;
}

/** Returns the color the layer stack renders for an opaque 8-bit color of the render: the bytes of the texture, as it blends encoded colors by default. */
inline FLinearColor Stacked(const FColor& Color)
{
    return Color.ReinterpretAsLinear();
}

/** The precision of the stack renders: an sRGB stack decodes its layers into half floats, and encodes them back. */
inline float StackTolerance(bool bSRGB)
{
    return bSRGB ? 0.003f : 0.5f / 255.0f + 0.0001f;
}

/**
 * Renders the pipeline of a node into a new float render target and reads it back.
 * @param SessionDisplay Shown to render as a view does, showing the active edit sessions.
 */
inline TArray<FLinearColor> ReadNode(const IOdysseyTextureRenderingAbility* Node, FIntPoint Size = FIntPoint(PatternWidth, PatternHeight),
    EEditSessionDisplay SessionDisplay = EEditSessionDisplay::Shown)
{
    return ReadRenderPipeline(Node, Size, SessionDisplay);
}

/** Renders the pipeline of a node of the default size as an editor view does: with the display options of the vector layers. */
inline TArray<FLinearColor> ReadEditorNode(const IOdysseyTextureRenderingAbility* Node)
{
    return ReadRenderPipeline(Node, FIntPoint(PatternWidth, PatternHeight), EEditSessionDisplay::Shown, EOdysseyRenderingType::Editor);
}

/** Renders the layer stack of the texture into the texture source and returns its bytes. */
inline TArray<FColor> ReadTextureBytes(UTexture2D* Texture)
{
    UOdysseyTextureLayerStack* const Stack = GetLayerStack(Texture);
    return ReadTextureBytes(Texture, Stack);
}

/** The channels CompareImageBytes() compares. */
enum class EComparedChannels : uint8
{
    /** The alpha of every pixel. */
    Alpha,
    /**
     * The alpha of every pixel, and the colors of the pixels expected to be visible: the colors a fully transparent pixel holds
     * are not established.
     */
    AlphaAndVisibleColors,
    /** The alpha and the colors of every pixel. */
    AlphaAndColors
};

/**
 * Compares the bytes of two whole images, reporting the first differing pixel.
 * @param ColorTolerance The difference allowed on each compared color channel, in byte units.
 * @param AlphaTolerance The difference allowed on the alpha, in byte units.
 * @param Channels The channels compared.
 * @param RowWidth The width of the images, to report the coordinates of the differing pixel.
 */
inline bool CompareImageBytes(FAutomationTestBase& Test, FStringView What, TConstArrayView<FColor> Expected, TConstArrayView<FColor> Actual,
    int32 ColorTolerance, int32 AlphaTolerance, EComparedChannels Channels, int32 RowWidth = PatternWidth)
{
    const FString Label(What);
    if (!Test.TestEqual(Label + TEXT(": pixel count"), Actual.Num(), Expected.Num()) || Actual.IsEmpty())
    {
        return false;
    }

    for (int32 Index = 0; Index < Expected.Num(); ++Index)
    {
        const FColor& ExpectedColor = Expected[Index];
        const FColor& ActualColor = Actual[Index];
        bool bMatches = FMath::Abs(ExpectedColor.A - ActualColor.A) <= AlphaTolerance;
        bool bComparesColors = Channels == EComparedChannels::AlphaAndColors;
        if (Channels == EComparedChannels::AlphaAndVisibleColors && ExpectedColor.A != 0)
        {
            bComparesColors = true;
        }

        if (bComparesColors)
        {
            const bool bRedMatches = FMath::Abs(ExpectedColor.R - ActualColor.R) <= ColorTolerance;
            const bool bGreenMatches = FMath::Abs(ExpectedColor.G - ActualColor.G) <= ColorTolerance;
            const bool bBlueMatches = FMath::Abs(ExpectedColor.B - ActualColor.B) <= ColorTolerance;
            bMatches = bMatches && bRedMatches && bGreenMatches && bBlueMatches;
        }

        if (!bMatches)
        {
            const FString ExpectedText = ExpectedColor.ToString();
            const FString ActualText = ActualColor.ToString();
            Test.AddError(FString::Printf(TEXT("%s: pixel (%d, %d) expected %s, got %s"), *Label, Index % RowWidth, Index / RowWidth, *ExpectedText,
                *ActualText));
            return false;
        }
    }
    return true;
}

/**
 * Returns the number of pixels expected to be opaque that are not: the bytes of an opaque pixel hold the alpha 255 exactly,
 * which a comparison within a tolerance does not establish. Pixels missing from Actual are counted too.
 */
inline int32 CountLostOpaqueAlpha(TConstArrayView<FColor> Expected, TConstArrayView<FColor> Actual)
{
    constexpr uint8 OpaqueAlpha = 255;
    int32 LostCount = 0;
    for (int32 Index = 0; Index < Expected.Num(); ++Index)
    {
        if (Expected[Index].A != OpaqueAlpha)
        {
            continue;
        }

        if (!Actual.IsValidIndex(Index) || Actual[Index].A != OpaqueAlpha)
        {
            ++LostCount;
        }
    }
    return LostCount;
}

/**
 * Checks that every pixel of a whole image has the bytes Expected returns for it; logs the first pixel that differs.
 * @param Expected Returns the expected bytes of the pixel at a column and a row.
 * @param Size The size of the image, in pixels.
 * @param ColorTolerance The difference allowed on each color channel, in byte units.
 * @param AlphaTolerance The difference allowed on the alpha, in byte units.
 */
inline bool CompareImageBytesWithPattern(FAutomationTestBase& Test, FStringView What, TFunctionRef<FColor(int32, int32)> Expected,
    TConstArrayView<FColor> Actual, FIntPoint Size, int32 ColorTolerance, int32 AlphaTolerance)
{
    TArray<FColor> ExpectedBytes;
    ExpectedBytes.Reserve(Size.X * Size.Y);
    for (int32 PixelY = 0; PixelY < Size.Y; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Size.X; ++PixelX)
        {
            const FColor ExpectedColor = Expected(PixelX, PixelY);
            ExpectedBytes.Add(ExpectedColor);
        }
    }
    return CompareImageBytes(Test, What, ExpectedBytes, Actual, ColorTolerance, AlphaTolerance, EComparedChannels::AlphaAndColors, Size.X);
}

/**
 * Checks that every pixel of a whole image of PatternWidth x PatternHeight has the given bytes, within one unit per color channel
 * and with the exact alpha.
 */
inline bool CheckUniformBytes(FAutomationTestBase& Test, const FString& What, const TArray<FColor>& Bytes, const FColor& Expected)
{
    const auto UniformColor = [&Expected](int32, int32) -> FColor
    {
        return Expected;
    };
    return CompareImageBytesWithPattern(Test, What, UniformColor, Bytes, FIntPoint(PatternWidth, PatternHeight), 1, 0);
}

/** The size of the texture of the color tests. */
constexpr int32 ColorPatternWidth = 37;
constexpr int32 ColorPatternHeight = 29;
/** The color of the layer blended over the pattern, as bytes. */
inline const FColor TopColor(200, 40, 120, 255);

/** Returns the bytes of the pattern at a pixel: opaque, covering dark and bright values. */
inline FColor PatternColor(int32 X, int32 Y)
{
    return FColor(uint8((X * 7) % 256), uint8((Y * 9) % 256), uint8((X * 3 + Y * 5) % 256), 255);
}

/**
 * Creates an opaque 8-bit texture of ColorPatternWidth x ColorPatternHeight in the transient package, holding the bytes of PatternColor(),
 * without a layer stack (see AddLayerStack()).
 */
inline UTexture2D* MakeTexture(bool bSRGB)
{
    EGammaSpace GammaSpace = EGammaSpace::Linear;
    if (bSRGB)
    {
        GammaSpace = EGammaSpace::sRGB;
    }

    UPackage* const TransientPackage = GetTransientPackage();
    return MakeBytesTexture(TransientPackage, GammaSpace, FIntPoint(ColorPatternWidth, ColorPatternHeight), PatternColor);
}

/** Adds an opaque layer of TopColor, blended at half opacity, and returns it. */
inline UOdysseyTextureLayerImageRaster* AddHalfOpaqueTopLayer(UOdysseyTextureLayerStack* Stack)
{
    UOdysseyTextureLayerImageRaster* Top = CastChecked<UOdysseyTextureLayerImageRaster>(Stack->AddLayer(UOdysseyTextureLayerImageRaster::StaticClass()));
    FOdysseyRasterContent& Content = Top->GetRasterContent();
    const FOdysseyRasterContent::FDescription Description = Content.Describe();
    TSharedPtr<ULIS::FBlock> Solid = MakeShared<ULIS::FBlock>(ColorPatternWidth, ColorPatternHeight, Description.Format);
    for (int32 PixelY = 0; PixelY < ColorPatternHeight; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < ColorPatternWidth; ++PixelX)
        {
            uint8* Pixel = Solid->PixelBits(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY));
            // BGRA8, as the blocks of a BGRA8 texture.
            Pixel[0] = TopColor.B;
            Pixel[1] = TopColor.G;
            Pixel[2] = TopColor.R;
            Pixel[3] = TopColor.A;
        }
    }
    const bool bWritten = Odyssey::RasterContentBlocks::WriteBlock(Content, *Solid, { FIntRect(0, 0, ColorPatternWidth, ColorPatternHeight) });
    if (!bWritten)
    {
        UE_LOGF(LogTemp, Error, "Cannot write the top layer of %ls.", *Stack->GetName());
    }

    Top->SetOpacity(0.5f);
    return Top;
}

/** The layer stack AddBlendedLayerPair() adds to a texture, and its two layers. */
struct FBlendedLayerPair
{
    /** The layer stack of the texture. */
    UOdysseyTextureLayerStack* Stack = nullptr;
    /** The layer holding the pattern of the texture. */
    UOdysseyLayer* Bottom = nullptr;
    /** The layer of TopColor, blended at half opacity over the bottom layer. */
    UOdysseyTextureLayerImageRaster* Top = nullptr;
};

/** The colors the layers of a layer stack are blended with. */
enum class ECompositingColors : uint8
{
    /** The layers are blended with the encoded colors of the texture. */
    Encoded,
    /** The layers are blended with linear colors. */
    Linear
};

/**
 * Adds a layer stack to a texture made by MakeTexture(bool), with a layer of TopColor blended at half opacity over the layer of the pattern.
 * @param Compositing Linear to blend the layers with linear colors, Encoded with the encoded colors of the texture.
 */
inline FBlendedLayerPair AddBlendedLayerPair(TNotNull<UTexture2D*> Texture, ECompositingColors Compositing)
{
    UOdysseyTextureLayerStackUserData* const UserData = AddLayerStack(Texture);
    FBlendedLayerPair Layers;
    Layers.Stack = UserData->LayerStack;
    UserData->bLinearCompositing = Compositing == ECompositingColors::Linear;
    Layers.Stack->ColorSettingsChanged();
    Layers.Bottom = Layers.Stack->GetCurrentLayer();
    Layers.Top = AddHalfOpaqueTopLayer(Layers.Stack);
    return Layers;
}

/**
 * Checks that every pixel of a whole image of ColorPatternWidth x ColorPatternHeight has the bytes Expected returns for it,
 * within Tolerance units per channel; logs the first pixel that differs.
 */
inline bool CompareBytes(FAutomationTestBase& Test, const TCHAR* What, TFunctionRef<FColor(int32, int32)> Expected, const TArray<FColor>& Actual, int32 Tolerance)
{
    return CompareImageBytesWithPattern(Test, What, Expected, Actual, FIntPoint(ColorPatternWidth, ColorPatternHeight), Tolerance, Tolerance);
}

/** The notifications SetSRGB() sends to the texture around the change of its sRGB setting. */
enum class ESRGBChangeNotification : uint8
{
    /** Only the notification that follows the change. */
    PostEditChange,
    /**
     * The notifications that precede and follow the change, once the build started by the last update of the texture is done:
     * a build in progress reads the setting, and changing it meanwhile breaks the build.
     */
    PreAndPostEditChange
};

/**
 * Sets the sRGB setting of a texture as the details view does.
 * @param Notification The notifications sent to the texture around the change.
 */
inline void SetSRGB(TNotNull<UTexture2D*> Texture, bool bSRGB, ESRGBChangeNotification Notification = ESRGBChangeNotification::PostEditChange)
{
    UClass* const TextureClass = UTexture::StaticClass();
    FProperty* const SRGBProperty = FindFProperty<FProperty>(TextureClass, GET_MEMBER_NAME_CHECKED(UTexture, SRGB));
    UTexture* const CompiledTexture = Texture;
    FTextureCompilingManager& CompilingManager = FTextureCompilingManager::Get();
    if (Notification == ESRGBChangeNotification::PreAndPostEditChange)
    {
        CompilingManager.FinishCompilation({ CompiledTexture });
        Texture->PreEditChange(SRGBProperty);
    }

    Texture->SRGB = bSRGB;
    FPropertyChangedEvent Event(SRGBProperty);
    Texture->PostEditChangeProperty(Event);
    CompilingManager.FinishCompilation({ CompiledTexture });
}

/** The area of the content the raster content tests write. */
inline const FIntRect WrittenRect(0, 0, 10, 10);

/**
 * Writes the opaque gray (0.5, 0.5, 0.5), as sRGB encoded colors decoded into the linear colors of the content,
 * into WrittenRect of a content of PatternWidth x PatternHeight.
 * @return False when the content cannot be written.
 */
inline bool WriteEncodedGray(FOdysseyRasterContent& Content)
{
    TStrongObjectPtr<UTextureRenderTarget2D> Encoded(NewObject<UTextureRenderTarget2D>());
    Encoded->ClearColor = FLinearColor(0.5f, 0.5f, 0.5f, 1.0f);
    Encoded->InitCustomFormat(PatternWidth, PatternHeight, PF_A32B32G32R32F, true);
    Encoded->UpdateResourceImmediate(true);
    return Content.Write(*Encoded, { WrittenRect }, EOdysseyColorConversion::Decode);
}

/** The opacity, between 0 and 1, BeginDisplayOnlyEmptyCurrentLayer() dims the layers other than the current one to. */
constexpr float DimmedOpacity = 0.5f;
/** The precision, in byte units, of a comparison of the alpha of a layer dimmed to DimmedOpacity. */
constexpr int32 DimmedTolerance = 2;
/** The precision, in byte units, of a comparison with the bytes of the raster test pattern: one rounding to 8 bits. */
constexpr int32 PatternBytesTolerance = 1;

/** Returns the byte an 8-bit image holds for a value between 0 and 1: the nearest of its 255 steps. */
inline uint8 ToByte(float Value)
{
    const int32 Rounded = FMath::RoundToInt(Value * 255.0f);
    return static_cast<uint8>(Rounded);
}

/**
 * Returns the bytes a linear BGRA8 image of PatternWidth x PatternHeight holds for the raster test pattern.
 * Derived from the fixture, not from a render: each channel of RasterPatternColor() rounded to 8 bits.
 * @param AlphaScale The opacity, between 0 and 1, the alpha of the pattern is multiplied by: DimmedOpacity for a dimmed layer.
 */
inline TArray<FColor> ExpectedPatternBytes(float AlphaScale = 1.0f)
{
    TArray<FColor> Bytes;
    Bytes.Reserve(PatternWidth * PatternHeight);
    for (int32 PixelY = 0; PixelY < PatternHeight; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < PatternWidth; ++PixelX)
        {
            const FLinearColor Pixel = RasterPatternColor(PixelX, PixelY);
            const uint8 Red = ToByte(Pixel.R);
            const uint8 Green = ToByte(Pixel.G);
            const uint8 Blue = ToByte(Pixel.B);
            const uint8 Alpha = ToByte(Pixel.A * AlphaScale);
            Bytes.Add(FColor(Red, Green, Blue, Alpha));
        }
    }
    return Bytes;
}

/**
 * Adds a layer stack to a texture made by MakePatternTexture(), with an empty current layer above the pattern layer, displays only
 * the current layer with the other layers at DimmedOpacity, begins the edition of the texture and renders its displayed pixels.
 * The caller ends the edition with InactivateTextureFastUpdate().
 */
inline UOdysseyTextureLayerStack* BeginDisplayOnlyEmptyCurrentLayer(TNotNull<UTexture2D*> Texture)
{
    UOdysseyTextureLayerImageRaster* const Layer = MakePatternLayer(Texture);
    UOdysseyLayerStack* const LayerStack = Layer->GetLayerStack();
    UOdysseyTextureLayerStack* const Stack = CastChecked<UOdysseyTextureLayerStack>(LayerStack);
    UClass* const RasterClass = UOdysseyTextureLayerImageRaster::StaticClass();
    UOdysseyLayer* const EmptyLayer = Stack->AddLayer(RasterClass);
    Stack->SetCurrentLayer(EmptyLayer);
    Stack->SetOtherLayersOpacity(DimmedOpacity * 100.0f);
    Stack->SetDisplayOnlyCurrentLayer(true);
    Stack->SetTextureUpdateMode(EOdysseyTexture2DUpdateMode::Instantaneous);
    Stack->ActivateTextureFastUpdate();
    Stack->UpdateTexture(true);
    return Stack;
}

/**
 * Returns the bytes a BGRA8 texture displays while it is edited, read from the surface of its layer stack at each call:
 * ending and beginning the edition again replaces the surface. Logs an error and returns an empty array when the layer
 * stack has no surface, which is the case of a texture that is not edited.
 */
inline TArray<FColor> ReadDisplayedBytes(TNotNull<UOdysseyTextureLayerStack*> Stack)
{
    const TSharedPtr<FOdysseySurfaceTexture2DEditable> Surface = Stack->GetSurface();
    if (!Surface)
    {
        UE_LOGF(LogTemp, Error, "Cannot read the displayed pixels of %ls: it has no surface.", *Stack->GetName());
        return {};
    }

    const TSharedPtr<::ULIS::FBlock> Block = Surface->Block();
    if (!Block)
    {
        UE_LOGF(LogTemp, Error, "Cannot read the displayed pixels of %ls: its surface has no block.", *Stack->GetName());
        return {};
    }

    const int32 BlockWidth = Block->Width();
    const int32 BlockHeight = Block->Height();
    TArray<FColor> Displayed;
    Displayed.Reserve(BlockWidth * BlockHeight);
    for (int32 PixelY = 0; PixelY < BlockHeight; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < BlockWidth; ++PixelX)
        {
            // The surface of a BGRA8 texture holds its bytes, in this order.
            const uint8* const Pixel = Block->PixelBits(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY));
            Displayed.Add(FColor(Pixel[2], Pixel[1], Pixel[0], Pixel[3]));
        }
    }
    return Displayed;
}

/**
 * Notifies a texture that its sRGB setting is about to change, through a property chain as the Details panel does:
 * an edited texture writes its source then.
 * @return False, after reporting a test error, when UTexture has no SRGB property.
 */
inline bool NotifySRGBPreChange(FAutomationTestBase& Test, TNotNull<UTexture2D*> Texture)
{
    UClass* const TextureClass = UTexture::StaticClass();
    FProperty* const SRGBProperty = FindFProperty<FProperty>(TextureClass, GET_MEMBER_NAME_CHECKED(UTexture, SRGB));
    if (!Test.TestNotNull(TEXT("UTexture has an SRGB property"), SRGBProperty))
    {
        return false;
    }

    FEditPropertyChain PropertyChain;
    PropertyChain.AddHead(SRGBProperty);
    PropertyChain.SetActivePropertyNode(SRGBProperty);
    Texture->PreEditChange(PropertyChain);
    return true;
}
}

#endif
