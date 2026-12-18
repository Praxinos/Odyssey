// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "HAL/FileManager.h"
#include "LevelSequence.h"
#include "Logging/StructuredLog.h"
#include "Misc/NotNull.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "MovieScene.h"
#include "UObject/Linker.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/WeakObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationEditorData.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationTimelineSection.h"
#include "OdysseyAnimationTimelineSectionEditorData.h"
#include "OdysseyLayerStack.h"

/** Fixtures shared by the automation tests of the OdysseyAnimationTracksEditor module. */
namespace Odyssey::AnimationTimelineCutsTests
{
/** A section of a 24 fps sequence on frames 0 to 20, showing an animation of one layer of two cells exposed on 2 and 3 frames. */
struct FCutsFixture
{
    /** The sequence holding the section. */
    TStrongObjectPtr<ULevelSequence> Sequence;
    /** The animation the section shows. */
    TStrongObjectPtr<UOdysseyAnimation> Animation;
    /** The section of the sequence, showing the animation. */
    TStrongObjectPtr<UOdysseyAnimationTimelineSection> Section;
    /** The first cell of the animation, exposed on 2 frames. */
    UOdysseyAnimationCell* First = nullptr;
    /** The second cell of the animation, exposed on 3 frames. */
    UOdysseyAnimationCell* Second = nullptr;

    /** Creates the sequence, the animation and the section. */
    FCutsFixture()
    {
        ULevelSequence* const NewSequence = NewObject<ULevelSequence>();
        Sequence.Reset(NewSequence);
        Sequence->Initialize();
        UMovieScene* const MovieScene = Sequence->GetMovieScene();
        MovieScene->SetTickResolutionDirectly(FFrameRate(24, 1));
        UOdysseyAnimation* const NewAnimation = NewObject<UOdysseyAnimation>();
        Animation.Reset(NewAnimation);
        Animation->Init(16, 16, EOdysseyAnimationFormat::BGRA8, 24.f);
        UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetOrCreateLayerStack(Animation.Get());
        UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
        UOdysseyLayer* const AddedLayer = LayerStack->AddLayer(RasterLayerClass);
        UOdysseyAnimationLayer* Layer = CastChecked<UOdysseyAnimationLayer>(AddedLayer);
        UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
        First = Layer->AddCell(RasterCellClass);
        Second = Layer->AddCell(RasterCellClass);
        First->SetExposure(2);
        Second->SetExposure(3);
        UOdysseyAnimationTimelineSection* const NewSection = NewObject<UOdysseyAnimationTimelineSection>(MovieScene);
        Section.Reset(NewSection);
        Section->SetRange(TRange<FFrameNumber>(0, 20));
        Section->SetAnimation(Animation.Get());
    }

    /** Returns the editor data of the section, created on the first call. */
    UOdysseyAnimationTimelineSectionEditorData* GetData() const
    {
        return UOdysseyAnimationTimelineSectionEditorData::GetOrCreate(*Section);
    }
};

/**
 * The folder where the tests of the module save assets, mounted as the content root "/OdysseyAnimationTracksEditorTests/" while this
 * object lives. Declare one sandbox per test: a second one would empty the folder of the first.
 */
class FTestAssetSandbox
{
public:
    /** Empties the sandbox folder, so that leftovers of a crashed run do no harm, and mounts it. */
    FTestAssetSandbox()
        : MountPoint(TEXT("/OdysseyAnimationTracksEditorTests/"))
    {
        const FString TransientDir = FPaths::AutomationTransientDir();
        const FString FullDirectory = FPaths::ConvertRelativePathToFull(TransientDir / TEXT("OdysseyAnimationTracksEditorTests"));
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
}

#endif
