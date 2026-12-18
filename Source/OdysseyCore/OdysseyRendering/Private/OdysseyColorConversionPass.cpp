// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyColorConversionPass.h"

#include "DataDrivenShaderPlatformInfo.h"
#include "OpenColorIOColorSpace.h"
#include "OpenColorIOConfiguration.h"
#include "OpenColorIORendering.h"
#include "OpenColorIOShaderCompilationManager.h"
#include "OpenColorIOWrapper.h"
#include "RenderGraphBuilder.h"
#include "RenderingThread.h"
#include "RenderGraphUtils.h"
#include "ScreenPass.h"
#include "ShaderCompiler.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyColorConversion, Log, All);

namespace
{
/** The built-in configuration holding the color spaces, and its names for them, newest first. */
const TCHAR* ConfigurationPath = TEXT("ocio://cg-config-latest");
const TCHAR* LinearColorSpaceNames[] = { TEXT("Linear Rec.709 (sRGB)"), TEXT("lin_rec709_srgb") };
const TCHAR* EncodedColorSpaceNames[] = { TEXT("sRGB Encoded Rec.709 (sRGB)"), TEXT("sRGB - Texture"), TEXT("srgb_tex") };

/** The OpenColorIO configuration and transforms converting between linear and sRGB encoded colors. */
class FOdysseyColorManagement
{
public:
    static FOdysseyColorManagement& Get()
    {
        static FOdysseyColorManagement Instance;
        return Instance;
    }

public:
    bool IsAvailable()
    {
        check(IsInGameThread());
        if (!bInitialized)
        {
            bInitialized = true;
            Initialize();
        }
        return bAvailable;
    }

    /** Returns the resources rendering a conversion; invalid when there is no conversion or when unavailable. */
    FOpenColorIORenderPassResources GetPassResources(EOdysseyColorConversion Conversion)
    {
        // Tested before IsAvailable(): cooked games only render without conversion, and cannot initialize OpenColorIO.
        if (Conversion == EOdysseyColorConversion::None)
        {
            return FOpenColorIORenderPassResources();
        }

        if (!IsAvailable())
        {
            return FOpenColorIORenderPassResources();
        }
        return FOpenColorIORendering::GetRenderPassResources(Conversion == EOdysseyColorConversion::Encode ? EncodeSettings : DecodeSettings, GMaxRHIFeatureLevel);
    }

private:
    /** Returns the first of Candidates the configuration defines. */
    static FString FindColorSpace(FOpenColorIOWrapperConfig& Wrapper, TArrayView<const TCHAR* const> Candidates)
    {
        for (const TCHAR* Candidate : Candidates)
        {
            for (int32 Index = 0; Index < Wrapper.GetNumColorSpaces(); ++Index)
            {
                if (Wrapper.GetColorSpaceName(Index) == Candidate)
                {
                    return Candidate;
                }
            }
        }
        return FString();
    }

    /** Processes the compilation of the transform shaders and the creation of their lookup textures until a transform is ready. */
    bool WaitUntilReady(const FOpenColorIOColorConversionSettings& Settings)
    {
        constexpr double TimeoutSeconds = 120.0;
        const double Deadline = FPlatformTime::Seconds() + TimeoutSeconds;
        while (!Configuration->IsTransformReady(Settings))
        {
            if (!Configuration->FindTransform(Settings) || FPlatformTime::Seconds() > Deadline)
            {
                return false;
            }
            if (GShaderCompilingManager)
            {
                GShaderCompilingManager->ProcessAsyncResults(false, true);
            }
#if WITH_EDITOR
            // In cooked builds the transform shaders are cooked: only the editor compiles them.
            GOpenColorIOShaderCompilationManager.ProcessAsyncResults();
#endif
            FlushRenderingCommands();
            FPlatformProcess::Sleep(0.01f);
        }
        return true;
    }

    void Initialize()
    {
        // Kept for the whole session: it holds the transform shaders.
        Configuration = NewObject<UOpenColorIOConfiguration>(GetTransientPackage(), NAME_None, RF_Transient);
        Configuration->AddToRoot();
        Configuration->SetConfigurationFile(FFilePath{ ConfigurationPath });
        FOpenColorIOWrapperConfig* Wrapper = Configuration->GetOrCreateConfigWrapper();
        if (!Wrapper)
        {
            UE_LOG(LogOdysseyColorConversion, Error, TEXT("OpenColorIO configuration %s cannot be loaded: colors are not converted."), ConfigurationPath);
            return;
        }

        const FString LinearName = FindColorSpace(*Wrapper, LinearColorSpaceNames);
        const FString EncodedName = FindColorSpace(*Wrapper, EncodedColorSpaceNames);
        if (LinearName.IsEmpty() || EncodedName.IsEmpty())
        {
            UE_LOG(LogOdysseyColorConversion, Error, TEXT("OpenColorIO configuration %s has no linear or sRGB encoded Rec.709 color space: colors are not converted."), ConfigurationPath);
            return;
        }

        // Declaring the color spaces creates the transforms between them.
        const FOpenColorIOColorSpace LinearSpace(LinearName, INDEX_NONE, FString());
        const FOpenColorIOColorSpace EncodedSpace(EncodedName, INDEX_NONE, FString());
        Configuration->DesiredColorSpaces = { LinearSpace, EncodedSpace };
        Configuration->ReloadExistingColorspaces(true);

        EncodeSettings.ConfigurationSource = Configuration;
        EncodeSettings.SourceColorSpace = LinearSpace;
        EncodeSettings.DestinationColorSpace = EncodedSpace;
        DecodeSettings.ConfigurationSource = Configuration;
        DecodeSettings.SourceColorSpace = EncodedSpace;
        DecodeSettings.DestinationColorSpace = LinearSpace;

        // Renders need the transform shaders now, rather than once their asynchronous compilation is done.
        for (const FOpenColorIOColorConversionSettings& Settings : { EncodeSettings, DecodeSettings })
        {
            if (!WaitUntilReady(Settings))
            {
                UE_LOG(LogOdysseyColorConversion, Error, TEXT("OpenColorIO transform %s is unavailable: colors are not converted."), *Settings.ToString());
                return;
            }
        }
        bAvailable = true;
    }

private:
    UOpenColorIOConfiguration* Configuration = nullptr;
    FOpenColorIOColorConversionSettings EncodeSettings;
    FOpenColorIOColorConversionSettings DecodeSettings;
    bool bInitialized = false;
    bool bAvailable = false;
};
}

bool
FOdysseyColorConversionPass::IsValid() const
{
    return Resources.IsValid();
}

namespace Odyssey::Rendering
{
void
AddColorConversionPass(FRDGBuilder& GraphBuilder, EShaderPlatform ShaderPlatform,
    const FOdysseyColorConversionPass& Conversion,
    FRDGTextureRef Input, const FIntRect& InputRect, FRDGTextureRef Output, const FIntRect& OutputRect)
{
    check(Input != Output);
    if (!Conversion.Resources)
    {
        return;
    }

    FIntRect InputViewport = InputRect;
    InputViewport.Clip(FIntRect(FIntPoint::ZeroValue, Input->Desc.Extent));
    FIntRect OutputViewport = OutputRect;
    OutputViewport.Clip(FIntRect(FIntPoint::ZeroValue, Output->Desc.Extent));
    if (InputViewport.Width() <= 0 || InputViewport.Height() <= 0 || OutputViewport.Width() <= 0 || OutputViewport.Height() <= 0)
    {
        return;
    }
    const ERHIFeatureLevel::Type FeatureLevel = GetMaxSupportedFeatureLevel(ShaderPlatform);
    // A gamma of 1 applies the transform only.
    FOpenColorIORendering::AddPass_RenderThread(GraphBuilder, FScreenPassViewInfo(FeatureLevel), FeatureLevel,
        FScreenPassTexture(Input, InputViewport), FScreenPassRenderTarget(Output, OutputViewport, ERenderTargetLoadAction::ELoad),
        *Conversion.Resources, 1.0f, EOpenColorIOTransformAlpha::None);
}
}

FOdysseyColorConversionPass
FOdysseyColorConversions::Prepare(EOdysseyColorConversion Conversion)
{
    check(IsInGameThread());
    FOdysseyColorConversionPass Pass;
    FOpenColorIORenderPassResources PassResources = FOdysseyColorManagement::Get().GetPassResources(Conversion);
    if (PassResources.IsValid())
    {
        Pass.Resources = MakeShared<const FOpenColorIORenderPassResources, ESPMode::ThreadSafe>(MoveTemp(PassResources));
    }
    return Pass;
}

bool
FOdysseyColorConversions::IsAvailable()
{
    return FOdysseyColorManagement::Get().IsAvailable();
}

namespace Odyssey::Rendering
{
IOdysseyTextureRenderingAbility::FRenderFunction
BuildColorConvertRenderFunction(IOdysseyTextureRenderingAbility::FRenderFunction RenderFunction, EOdysseyColorConversion Conversion)
{
    if (!RenderFunction)
    {
        return RenderFunction;
    }
    FOdysseyColorConversionPass Pass = FOdysseyColorConversions::Prepare(Conversion);
    if (!Pass.IsValid())
    {
        return RenderFunction;
    }

    return [RenderFunction = MoveTemp(RenderFunction), Pass = MoveTemp(Pass)](FRDGBuilder& GraphBuilder, EShaderPlatform ShaderPlatform,
        FRDGTextureRef Destination, const FIntRect& SourceRect, const FIntRect& DestinationRect, const FMatrix& Transform)
    {
        // Only the visible part of the destination area is converted.
        FIntRect Visible = DestinationRect;
        Visible.Clip(FIntRect(FIntPoint::ZeroValue, Destination->Desc.Extent));
        if (Visible.Width() <= 0 || Visible.Height() <= 0)
        {
            return;
        }

        // The intermediate covers the destination area only, not the whole destination: a node rendered into a small
        // area of a large canvas does not allocate a canvas-sized texture. The function renders into it at (0, 0).
        // Full float precision, so that the conversion is not altered by an intermediate quantization.
        const FIntRect IntermediateRect(FIntPoint::ZeroValue, DestinationRect.Size());
        FRDGTextureRef Intermediate = GraphBuilder.CreateTexture(FRDGTextureDesc::Create2D(DestinationRect.Size(),
            PF_A32B32G32R32F, FClearValueBinding::Transparent, TexCreate_ShaderResource | TexCreate_RenderTargetable),
            TEXT("Odyssey.ColorSpace.Intermediate"));
        AddClearRenderTargetPass(GraphBuilder, Intermediate, FLinearColor::Transparent);
        RenderFunction(GraphBuilder, ShaderPlatform, Intermediate, SourceRect, IntermediateRect, Transform);
        AddColorConversionPass(GraphBuilder, ShaderPlatform, Pass, Intermediate, Visible - DestinationRect.Min, Destination, Visible);
    };
}
}
