// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Framework/Commands/UICommandList.h"
#include "Framework/MultiBox/MultiBoxExtender.h"
#include "SequencerSettings.h"

#include "EposSequenceEditorModule.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FEposSequenceEditorModule.
 *
 * Each function only gives the member of the same name.
 */
class FEposSequenceEditorModule::FTest
{
public:
    /** The private FEposSequenceEditorModule::mCommandList of the given module. */
    static TSharedPtr<FUICommandList>
    GetCommandList( const FEposSequenceEditorModule& Module )
    {
        return Module.mCommandList;
    }

    /** The private FEposSequenceEditorModule::mCinematicsMenuExtender of the given module. */
    static TSharedPtr<FExtender>
    GetCinematicsMenuExtender( const FEposSequenceEditorModule& Module )
    {
        return Module.mCinematicsMenuExtender;
    }

    /** The private FEposSequenceEditorModule::mSequencerSettings of the given module. */
    static USequencerSettings*
    GetSequencerSettings( const FEposSequenceEditorModule& Module )
    {
        return Module.mSequencerSettings;
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
