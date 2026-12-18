// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardPanel.h"

UInteractiveStoryboardPanel::UInteractiveStoryboardPanel( const FObjectInitializer& ObjectInitializer )
    : Super( ObjectInitializer )
{
}

const FGuid&
UInteractiveStoryboardPanel::GetId() const
{
    return Id;
}

UObject*
UInteractiveStoryboardPanel::GetContent() const
{
    return nullptr;
}

FText
UInteractiveStoryboardPanel::GetDisplayName() const
{
    if( !Label.IsEmpty() )
        return Label;

    UObject* Content = GetContent();
    if( !Content )
    {
#if WITH_EDITOR
        return GetClass()->GetDisplayNameText();
#else
        // The display name of a class only exists in the editor
        return FText::FromString( GetClass()->GetName() );
#endif
    }

    // A scene is a blueprint class: display the name of the blueprint, without the suffix of its generated class
    FString ContentName = Content->GetName();
    if( Content->IsA<UClass>() )
    {
        ContentName.RemoveFromEnd( TEXT( "_C" ) );
    }

    return FText::FromString( ContentName );
}

void
UInteractiveStoryboardPanel::SetLabel( const FText& InLabel )
{
    Label = InLabel;
}

TArray<FName>
UInteractiveStoryboardPanel::GetInputValues() const
{
    return {};
}

TArray<FName>
UInteractiveStoryboardPanel::GetOutputValues() const
{
    return {};
}

bool
UInteractiveStoryboardPanel::IsInputValue( FName Value ) const
{
    return !Value.IsNone() && GetInputValues().Contains( Value );
}

bool
UInteractiveStoryboardPanel::IsOutputValue( FName Value ) const
{
    return !Value.IsNone() && GetOutputValues().Contains( Value );
}

#if WITH_EDITOR

TOptional<FIntPoint>
UInteractiveStoryboardPanel::GetEditorNodePosition() const
{
    if( !bHasEditorNodePosition )
        return TOptional<FIntPoint>();

    return EditorNodePosition;
}

void
UInteractiveStoryboardPanel::SetEditorNodePosition( const FIntPoint& Position )
{
    EditorNodePosition = Position;
    bHasEditorNodePosition = true;
}

#endif // WITH_EDITOR

void
UInteractiveStoryboardPanel::PostInitProperties() //override
{
    Super::PostInitProperties();

    // A loaded panel gets its id from its archive
    if( !HasAnyFlags( RF_ClassDefaultObject | RF_ArchetypeObject | RF_NeedLoad ) && !Id.IsValid() )
    {
        Id = FGuid::NewGuid();
    }
}

void
UInteractiveStoryboardPanel::RegenerateId()
{
    Modify();
    Id = FGuid::NewGuid();
}
