// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "Widgets/SCompoundWidget.h"

#include "OdysseySlateDriverIds.h"

//---

class FCinematicBoardSection;
class SInlineEditableTextBlock;

class EPOSTRACKSEDITOR_API SCinematicBoardSectionTitle
    : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS( SCinematicBoardSectionTitle )
        {}
        SLATE_ATTRIBUTE( EVisibility, OptionalWidgetsVisibility )
    SLATE_END_ARGS()

    SLATEDRIVER_IDS_BEGIN( SCinematicBoardSectionTitle )
        /** The text of the name of the section, edited in place. */
        SLATEDRIVER_ID( Name )
    SLATEDRIVER_IDS_END()

    // Construct the widget
    void Construct( const FArguments& InArgs, TSharedRef<FCinematicBoardSection> iBoardSection );

public:
    virtual void EnterRename();

protected:
    FText           HandleTitleText() const;
    FSlateColor     HandleTitleTextColor() const;

private:
    TWeakPtr<FCinematicBoardSection>    mBoardSection;
    TAttribute<EVisibility>             mOptionalWidgetsVisibility;

    TSharedPtr<SInlineEditableTextBlock> mWidgetName;
};
