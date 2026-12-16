// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyLegacyAnimationLoadHandler.h"

#include "UObject/Package.h"

#include "LayerStack/OdysseyAnimationLayerStackUserData.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationPalettesUserData.h"
#include "OdysseyAnimationToolCollectionsUserData.h"
#include "Legacy/OdysseyLegacyMigrationNotifier.h"

void
FOdysseyLegacyAnimationLoadHandler::Start()
{
    EditorDataLoadedHandle = UOdysseyAnimation::OnLegacyEditorDataLoaded().AddStatic(&FOdysseyLegacyAnimationLoadHandler::CreateEditorData);
    FramesLoadedHandle = UOdysseyAnimation::OnLegacyFramesLoaded().AddStatic(&FOdysseyLegacyAnimationLoadHandler::ReportLegacyFrames);
}

void
FOdysseyLegacyAnimationLoadHandler::Stop()
{
    UOdysseyAnimation::OnLegacyFramesLoaded().Remove(FramesLoadedHandle);
    FramesLoadedHandle.Reset();
    UOdysseyAnimation::OnLegacyEditorDataLoaded().Remove(EditorDataLoadedHandle);
    EditorDataLoadedHandle.Reset();
}

//static
void
FOdysseyLegacyAnimationLoadHandler::CreateEditorData(UOdysseyAnimation* Animation)
{
    // Each user data moves the legacy content it replaces out of the animation when it is created.
    UOdysseyAnimationLayerStackUserData::FindOrCreate(Animation);
    if (Animation->HasLegacyPalettes())
    {
        UOdysseyAnimationPalettesUserData::FindOrCreate(Animation);
    }

    if (Animation->HasLegacyToolCollections())
    {
        UOdysseyAnimationToolCollectionsUserData::FindOrCreate(Animation);
    }
}

//static
void
FOdysseyLegacyAnimationLoadHandler::ReportLegacyFrames(UOdysseyAnimation* Animation)
{
    // Its images are dirty until an editor save renders them: a cook refuses the animation meanwhile.
    UPackage* const Package = Animation->GetPackage();
    FOdysseyLegacyMigrationNotifier::Add(Package);
}
