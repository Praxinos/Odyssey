// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Templates/SharedPointer.h"

#include "EposSequenceEditorSubsystem.h"

class ISequencer;

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of UEposSequenceEditorSubsystem.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class UEposSequenceEditorSubsystem::FTest
{
public:
    /** Call the private UEposSequenceEditorSubsystem::GetActiveSequencer of the given subsystem. */
    static TSharedPtr<ISequencer>
    GetActiveSequencer( const UEposSequenceEditorSubsystem& Subsystem )
    {
        return Subsystem.GetActiveSequencer();
    }

    /** The private UEposSequenceEditorSubsystem::Sequencers of the given subsystem (Sequencers created, in creation order). */
    static const TArray<TWeakPtr<ISequencer>>&
    GetSequencers( const UEposSequenceEditorSubsystem& Subsystem )
    {
        return Subsystem.Sequencers;
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
