// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// Ariane headers
#include "ArianePrimitiveToolShapeTypeCustomization.h"

// Ariane Editor headers
#include "Styles/ArianeEditorStyle.h"
#include "Tools/PrimitiveDrawingTool/ArianeEditorPrimitiveDrawingTool.h"
// Unreal Editor headers
#include "Widgets/Input/SSegmentedControl.h"
#include "DetailWidgetRow.h"

TSharedRef<IPropertyTypeCustomization>
FArianePrimitiveToolShapeTypeCustomization::MakeInstance()
{
    return MakeShared<FArianePrimitiveToolShapeTypeCustomization>();
}

void
FArianePrimitiveToolShapeTypeCustomization::CustomizeHeader( TSharedRef<IPropertyHandle> PropertyHandle, FDetailWidgetRow& HeaderRow, IPropertyTypeCustomizationUtils& CustomizationUtils )
{
    TSharedRef<SSegmentedControl<EArianePrimitiveToolShapeType>> SegmentedControl =
        SNew( SSegmentedControl<EArianePrimitiveToolShapeType> )
        .SupportsEmptySelection( false )
        .SupportsMultiSelection( false )
        .Value_Lambda( [PropertyHandle]()
            {
                uint8 Value = 0;
                PropertyHandle->GetValue( Value );

                return static_cast<EArianePrimitiveToolShapeType>( Value );
            } )
        .OnValueChanged_Lambda( [PropertyHandle]( EArianePrimitiveToolShapeType NewValue )
            {
                PropertyHandle->SetValue( static_cast<uint8>( NewValue ) );
            } );

    SegmentedControl->AddSlot( EArianePrimitiveToolShapeType::Ellipse )
        .Icon( FArianeEditorStyle::Get().GetBrush( "ArianeEditor.Shapes.Ellipse16" ) )
        .ToolTip( UEnum::GetDisplayValueAsText( EArianePrimitiveToolShapeType::Ellipse ) );

    SegmentedControl->AddSlot( EArianePrimitiveToolShapeType::Rectangle )
        .Icon( FArianeEditorStyle::Get().GetBrush( "ArianeEditor.Shapes.Rectangle16" ) )
        .ToolTip( UEnum::GetDisplayValueAsText( EArianePrimitiveToolShapeType::Rectangle ) );

    SegmentedControl->AddSlot( EArianePrimitiveToolShapeType::Line )
        .Icon( FArianeEditorStyle::Get().GetBrush( "ArianeEditor.Shapes.Line16" ) )
        .ToolTip( UEnum::GetDisplayValueAsText( EArianePrimitiveToolShapeType::Line ) );

    SegmentedControl->AddSlot( EArianePrimitiveToolShapeType::Polygon )
        .Icon( FArianeEditorStyle::Get().GetBrush( "ArianeEditor.Shapes.Polygon16" ) )
        .ToolTip( UEnum::GetDisplayValueAsText( EArianePrimitiveToolShapeType::Polygon ) );

    HeaderRow
        .NameContent()
        [
            PropertyHandle->CreatePropertyNameWidget()
        ]
        .ValueContent()
        .MinDesiredWidth( 200.0f )
        [
            SegmentedControl
        ];
}

void
FArianePrimitiveToolShapeTypeCustomization::CustomizeChildren( TSharedRef<IPropertyHandle> PropertyHandle, IDetailChildrenBuilder& ChildBuilder, IPropertyTypeCustomizationUtils& CustomizationUtils )
{
}
