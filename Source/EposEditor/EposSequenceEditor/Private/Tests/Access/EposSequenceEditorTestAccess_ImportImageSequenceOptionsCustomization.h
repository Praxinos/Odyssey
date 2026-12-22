// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "PropertyHandle.h"

#include "Import/ImportImageSequenceSettingsCustomization.h"

struct FImportImageSequenceOptions;

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FImportImageSequenceOptionsCustomization.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class FImportImageSequenceOptionsCustomization::FTest
{
public:
    /** Call the private FImportImageSequenceOptionsCustomization::GetTooltipText of the given customization. */
    static FText
    GetTooltipText( const FImportImageSequenceOptionsCustomization& Customization )
    {
        return Customization.GetTooltipText();
    }

    /** Call the private FImportImageSequenceOptionsCustomization::GetEditStruct of the given customization. */
    static FImportImageSequenceOptions*
    GetEditStruct( const FImportImageSequenceOptionsCustomization& Customization, TSharedRef<IPropertyHandle> StructPropertyHandle )
    {
        return Customization.GetEditStruct( StructPropertyHandle );
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
