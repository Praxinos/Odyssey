// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// Ariane Editor Headers
#include "SArianeEditorToolSelector.h"
#include "ArianeEditor.h"
#include "LayerTransformTool/ArianeEditorLayerTransformTool.h"
#include "ArianeEditorStyle.h"

// Unreal
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/SBoxPanel.h"


/* Gary
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Input/SCheckBox.h"
*/

SArianeEditorToolSelector::~SArianeEditorToolSelector()
{
}

SArianeEditorToolSelector::SArianeEditorToolSelector()
{
}

void
SArianeEditorToolSelector::Construct(const FArguments& InArgs, FArianeEditor* InEditor)
{
    Editor = InEditor;

    const FCheckBoxStyle* checkboxStyle = &FArianeEditorStyle::Get().GetWidgetStyle<FCheckBoxStyle>("ArianeEditorCheckBoxStyle.ToggleButton");
    TSharedRef<SVerticalBox> verticalBox = SNew(SVerticalBox);

    for ( UArianeEditorTool* Tool : Editor->GetTools() )
    {
        if( Tool->GetType() != UArianeEditorLayerTransformTool::GetStaticType() )
        {
            verticalBox->AddSlot()
            .AutoHeight()
            .Padding(4)
            [
                SNew(SCheckBox)
                .Style( checkboxStyle )
                .IsFocusable(false)
                .OnCheckStateChanged(this, &SArianeEditorToolSelector::OnToolCheckStateChanged, Tool)
                .IsChecked(this, &SArianeEditorToolSelector::IsToolChecked, Tool)
                .Visibility(this, &SArianeEditorToolSelector::ToolVisibility, Tool)
                .ToolTipText(this, &SArianeEditorToolSelector::ToolTooltip, Tool)
                .Padding(FMargin(4.f))
                [
                    SNew(SImage)
                    .Image(Tool->Icon)
                    .DesiredSizeOverride(FVector2D(20.f, 20.f))
                ]
            ];
        }
    }

    ChildSlot
    .HAlign(HAlign_Fill)
    .VAlign(VAlign_Fill)
    .Padding(4)
    [
        verticalBox
    ];

    // No tool change while the Sequencer plays, like the scene tree
    SetEnabled( TAttribute<bool>::CreateSP( this, &SArianeEditorToolSelector::IsEditable ) );
}

void
SArianeEditorToolSelector::OnToolCheckStateChanged( ECheckBoxState InValue, UArianeEditorTool* iTool )
{
    if ( InValue == ECheckBoxState::Checked )
    {
        Editor->SetCurrentTool( iTool, EToolShutdownType::Accept, true );
    }
}

EVisibility
SArianeEditorToolSelector::ToolVisibility(UArianeEditorTool* iTool) const
{
    return iTool->IsActivable() ? EVisibility::Visible : EVisibility::Collapsed;
}

ECheckBoxState
SArianeEditorToolSelector::IsToolChecked(UArianeEditorTool* iTool) const
{
    return iTool->IsActivated() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

FText
SArianeEditorToolSelector::ToolTooltip(UArianeEditorTool* iTool) const
{
    return iTool->GetTooltip();
}

bool
SArianeEditorToolSelector::IsEditable() const
{
    return Editor->IsSequencerPlaying() == false;
}
