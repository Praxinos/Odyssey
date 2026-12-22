// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "Widgets/SCompoundWidget.h"

#include "OdysseySlateDriverIds.h"

//---

class FNoteSection;
class SInlineEditableTextBlock;

class EPOSTRACKSEDITOR_API SNoteSectionContent
    : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS( SNoteSectionContent )
        {}
    SLATE_END_ARGS()

    SLATEDRIVER_IDS_BEGIN( SNoteSectionContent )
        /** The tool bar shown while the mouse is over the section, holding the button which opens the note in its editor. */
        SLATEDRIVER_ID( ToolBar )
        /** The text of the note, edited in place. */
        SLATEDRIVER_ID( Text )
    SLATEDRIVER_IDS_END()

    // Construct the widget
    void Construct(const FArguments& InArgs, TSharedRef<FNoteSection> iNoteSection);

    virtual void OnMouseEnter( const FGeometry& MyGeometry, const FPointerEvent& MouseEvent );
    virtual void OnMouseLeave( const FPointerEvent& MouseEvent );
    virtual int32 OnPaint( const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled ) const override;

    virtual FReply OnMouseButtonDoubleClick( const FGeometry& InMyGeometry, const FPointerEvent& InMouseEvent ) override;

protected:
    FText           GetNoteText() const;
    void            OnNoteTextCommited( const FText& iText, ETextCommit::Type CommitType );

public:
    EVisibility OptionalWidgetsVisibility() const;

private:
    TWeakPtr<FNoteSection> mNoteSection;

    TSharedPtr<SInlineEditableTextBlock> mNoteTextWidget;

    EVisibility mOptionalWidgetsVisibility = EVisibility::Collapsed; // By default Collapsed, it's ok as we manage only 1 toolbar and that's we want

public:
    /** Access of the automation tests to the non-public members, defined in Private/Tests/Access. */
    class FTest;
};
