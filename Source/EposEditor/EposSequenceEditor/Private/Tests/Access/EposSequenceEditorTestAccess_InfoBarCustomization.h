// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "PropertyHandle.h"

#include "Settings/EposSequenceEditorSettingsCustomization.h"

struct FInfoBarSettings;

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FInfoBarCustomization.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class FInfoBarCustomization::FTest
{
public:
    /** Call the private FInfoBarCustomization::GetTooltipText of the given customization. */
    static FText
    GetTooltipText( const FInfoBarCustomization& Customization )
    {
        return Customization.GetTooltipText();
    }

    /** Call the private FInfoBarCustomization::GetEditStruct of the given customization. */
    static FInfoBarSettings*
    GetEditStruct( const FInfoBarCustomization& Customization, TSharedRef<IPropertyHandle> StructPropertyHandle )
    {
        return Customization.GetEditStruct( StructPropertyHandle );
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
