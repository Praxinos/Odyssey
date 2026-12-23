// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Input/Reply.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SWidget.h"
#include "Widgets/SCompoundWidget.h"

#include "OdysseySlateDriverIds.h"

class SBox;

/** A custom widget that comprises a combo box displaying all available storyboard viewport options
*
*   This class is not really used, only the static function is really used...
*/
class SStoryboardViewportSettings
    : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS( SStoryboardViewportSettings )
    {}
    SLATE_END_ARGS()

    SLATEDRIVER_IDS_BEGIN( SStoryboardViewportSettings )
        /** The button opening the menu of the settings of the storyboard viewport. */
        SLATEDRIVER_ID( ComboButton )
        /** The box of the color block of the shade of the camera bounds, in the menu: a click on it opens the color picker. */
        SLATEDRIVER_ID( CameraBoundsColorBox )
    SLATEDRIVER_IDS_END()

    /** Construct this widget */
    void Construct(const FArguments& InArgs);

public:
    /** Generate menu content for the combo button */
    static TSharedRef<SWidget> GetMenuContent();

private:
    static FReply OnCameraBoundsColorBlockMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent, TSharedPtr<SBox> iWidget);

public:
    /** Access of the automation tests to the non-public members, defined in Private/Tests/Access. */
    class FTest;
};
