// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

class UOdysseyAnimation;

/**
 * Completes the animations loaded from an older version of Odyssey: gives them the editor data their legacy
 * properties describe, and reports those saved with one texture per frame for the user to save them.
 */
class FOdysseyLegacyAnimationLoadHandler
{
public:
    /** Starts handling the animations loaded from an older version. */
    void Start();

    /** Stops handling them. */
    void Stop();

private:
    /** Handler of UOdysseyAnimation::OnLegacyEditorDataLoaded(): creates the layer stack user data of the animation, and its palettes and tool collections user data when it holds legacy ones. */
    static void CreateEditorData(UOdysseyAnimation* Animation);

    /** Handler of UOdysseyAnimation::OnLegacyFramesLoaded(): reports the package of the animation, see FOdysseyLegacyMigrationNotifier. */
    static void ReportLegacyFrames(UOdysseyAnimation* Animation);

private:
    /** The subscription to the animations loaded with legacy editor content. */
    FDelegateHandle EditorDataLoadedHandle;

    /** The subscription to the animations loaded with frame textures. */
    FDelegateHandle FramesLoadedHandle;
};
