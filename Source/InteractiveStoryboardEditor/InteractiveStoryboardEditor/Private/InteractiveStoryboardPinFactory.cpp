// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardPinFactory.h"

#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_K2.h"
#include "SGraphPin.h"
#include "SGraphPinNameList.h"

#include "InteractiveStoryboardPinValueOptions.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

TSharedPtr<SGraphPin>
FInteractiveStoryboardPinFactory::CreatePin( UEdGraphPin* Pin ) const //override
{
    if( !Pin || Pin->Direction != EGPD_Input || Pin->PinType.PinCategory != UEdGraphSchema_K2::PC_Name || Pin->PinType.IsContainer() )
        return nullptr;

    const IInteractiveStoryboardPinValueOptions* OptionsNode = Cast<IInteractiveStoryboardPinValueOptions>( Pin->GetOwningNodeUnchecked() );
    TArray<FName> Options;
    if( !OptionsNode || !OptionsNode->GetPinValueOptions( *Pin, Options ) )
        return nullptr;

    TArray<TSharedPtr<FName>> NameList;
    for( const FName& Option : Options )
    {
        NameList.Add( MakeShared<FName>( Option ) );
    }

    return SNew( SGraphPinNameList, Pin, NameList );
}

} // namespace InteractiveStoryboard
} // namespace Odyssey
