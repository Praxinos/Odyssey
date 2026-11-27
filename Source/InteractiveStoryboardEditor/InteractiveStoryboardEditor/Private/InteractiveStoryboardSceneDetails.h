// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Details customization of UInteractiveStoryboardScene.
 *
 * Show the "Interactive Storyboard" category first and expanded, and
 * turn each of its subcategories (like "Scene") into a group expanded
 * by default.
 */
class FInteractiveStoryboardSceneDetails
    : public IDetailCustomization
{
public:
    /** Return the name of the category shown first. */
    static FName GetCategoryName();

    /** Create a customization instance, for the property editor module. */
    static TSharedRef<IDetailCustomization> MakeInstance();

public:
    //~ Begin IDetailCustomization
    virtual void CustomizeDetails( IDetailLayoutBuilder& DetailBuilder ) override;
    //~ End IDetailCustomization
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
