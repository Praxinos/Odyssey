// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "EposTracksToolbarHelpers.h"

#include "Framework/Application/SlateApplication.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "IDetailsView.h"
#include "IStructureDetailsView.h"
#include "Layout/WidgetPath.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "Widgets/Input/SEditableTextBox.h"

#include "Settings/EposTracksEditorSettings.h"
#include "Widgets/SOdysseyAnimationConfigureWindow.h"

#define LOCTEXT_NAMESPACE "EposTracksToolbarHelpers"

//---

//static
void
EposTracksToolbarHelpers::MakeAnimationSettingsEntries( FMenuBuilder& iMenuBuilder )
{
    iMenuBuilder.BeginSection( NAME_None, LOCTEXT( "animation-settings.section-title", "Default Animation Settings" ) );
    {
        FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>( "PropertyEditor" );

        // Create a detail view
        FDetailsViewArgs Args;
        Args.bAllowSearch = false;
        Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
        Args.ColumnWidth = .5f;
        TSharedRef<IDetailsView> DetailView = PropertyModule.CreateDetailView( Args );

        // Filter properties to only get CameraSettings ones
        auto visible_property = []( const FPropertyAndParent& iPropertyChain )
        {
            FName root_name = iPropertyChain.ParentProperties.Num() ? iPropertyChain.ParentProperties[0]->GetFName() : iPropertyChain.Property.GetFName();
            if( root_name == GET_MEMBER_NAME_CHECKED( UEposTracksEditorSettings, AnimationSettings ) )
            {
                // Don't display Width as it is auto-computed later
                if( iPropertyChain.Property.GetFName() == GET_MEMBER_NAME_CHECKED( FOdysseyAnimationSettings, Width ) )
                    return false;
                return true;
            }
            return false;
        };
        DetailView->SetIsPropertyVisibleDelegate( FIsPropertyVisible::CreateLambda( visible_property ) );
        // Set the object to view
        DetailView->SetObject( GetMutableDefault<UEposTracksEditorSettings>() );

        iMenuBuilder.AddWidget( DetailView, FText(), true );
    }
    iMenuBuilder.EndSection();
}

//static
void
EposTracksToolbarHelpers::MakeAnimationActorSettingsEntries( FMenuBuilder& iMenuBuilder )
{
    iMenuBuilder.BeginSection( NAME_None, LOCTEXT( "animation-actor-settings.section-title", "Default Animation Actor Settings" ) );
    {
        FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>( "PropertyEditor" );

        // Create a detail view
        FDetailsViewArgs Args;
        Args.bAllowSearch = false;
        Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
        Args.ColumnWidth = .5f;
        TSharedRef<IDetailsView> DetailView = PropertyModule.CreateDetailView( Args );

        // Filter properties to only get CameraSettings ones
        auto visible_property = []( const FPropertyAndParent& iPropertyChain )
        {
            FName root_name = iPropertyChain.ParentProperties.Num() ? iPropertyChain.ParentProperties[0]->GetFName() : iPropertyChain.Property.GetFName();
            if( root_name == GET_MEMBER_NAME_CHECKED( UEposTracksEditorSettings, AnimationActorSettings ) )
            {
                return true;
            }
            return false;
        };
        DetailView->SetIsPropertyVisibleDelegate( FIsPropertyVisible::CreateLambda( visible_property ) );
        // Set the object to view
        DetailView->SetObject( GetMutableDefault<UEposTracksEditorSettings>() );

        iMenuBuilder.AddWidget( DetailView, FText(), true );
    }
    iMenuBuilder.EndSection();
}

//static
void
EposTracksToolbarHelpers::MakeCameraSettingsEntries( FMenuBuilder& iMenuBuilder )
{
    iMenuBuilder.BeginSection( NAME_None, LOCTEXT( "camera-settings.section-title", "Default Camera Settings" ) );
    {
        FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>( "PropertyEditor" );

        // Create a detail view
        FDetailsViewArgs Args;
        Args.bAllowSearch = false;
        Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
        Args.ColumnWidth = .5f;
        TSharedRef<IDetailsView> DetailView = PropertyModule.CreateDetailView( Args );

        // Filter properties to only get CameraSettings ones
        auto visible_property = []( const FPropertyAndParent& iPropertyChain )
        {
            FName root_name = iPropertyChain.ParentProperties.Num() ? iPropertyChain.ParentProperties.Last()->GetFName() : iPropertyChain.Property.GetFName();
            return root_name == GET_MEMBER_NAME_CHECKED( UEposTracksEditorSettings, CameraSettings );
        };
        DetailView->SetIsPropertyVisibleDelegate( FIsPropertyVisible::CreateLambda( visible_property ) );
        // Set the object to view
        DetailView->SetObject( GetMutableDefault<UEposTracksEditorSettings>() );

        iMenuBuilder.AddWidget( DetailView, FText(), true );
    }
    iMenuBuilder.EndSection();

}

namespace
{
static
void
TextCommited( const FText& iNewText, ETextCommit::Type iType, TSharedRef<FString> ioCameraName, FSimpleDelegate iOnTextCommit )
{
    if( iType == ETextCommit::OnCleared )
        return;

    *ioCameraName = iNewText.ToString();

    if( iType == ETextCommit::OnEnter )
        iOnTextCommit.Execute();
}
}

//static
void
EposTracksToolbarHelpers::MakeCameraEntries( FMenuBuilder& iMenuBuilder, TSharedRef<FString> ioCameraName, FSimpleDelegate iOnTextCommit, bool iFocus )
{
    TSharedPtr<SEditableTextBox> text_widget;

    iMenuBuilder.BeginSection( NAME_None, LOCTEXT( "camera-options.section-title", "Camera" ) );
    {
        //iMenuBuilder.AddEditableText( ... ); // This won't display the section ... so use the classic widget ...

        iMenuBuilder.AddWidget( SNew( SBox )
                                .Padding( FAppStyle::Get().GetMargin( "Menu.Block.IndentedPadding" ) ) // If no label, the widget will be at the full menu width without margin
                                [
                                    SNew( SHorizontalBox )
                                    + SHorizontalBox::Slot()
                                    .FillWidth( 1.f )
                                    [
                                        SNew( STextBlock )
                                        .Text( LOCTEXT( "camera-set-name-label", "Name" ) )
                                        .ToolTipText( LOCTEXT( "camera-set-name-tooltip", "Set the camera name" ) )
                                    ]
                                    + SHorizontalBox::Slot()
                                    .FillWidth( 5.f )
                                    [
                                        SAssignNew( text_widget, SEditableTextBox )
                                        .Text( FText::FromString( *ioCameraName ) )
                                        .ToolTipText( LOCTEXT( "camera-set-name-tooltip", "Set the camera name" ) )
                                        .OnTextCommitted( FOnTextCommitted::CreateStatic( TextCommited, ioCameraName, iOnTextCommit ) )
                                        .SelectAllTextWhenFocused( true )
                                    ]
                               ],
                               FText::GetEmpty() );
    }
    iMenuBuilder.EndSection();

    if( iFocus )
    {
        // Same as in D:\Epic Games\UE_4.27\Engine\Source\Editor\ContentBrowser\Private\SAssetPicker.cpp
        text_widget->RegisterActiveTimer( 0.f, FWidgetActiveTimerDelegate::CreateLambda( [=]( double InCurrentTime, float InDeltaTime ) -> EActiveTimerReturnType
                                                                                         {
                                                                                             if( text_widget.IsValid() )
                                                                                             {
                                                                                                 FWidgetPath WidgetToFocusPath;
                                                                                                 FSlateApplication::Get().GeneratePathToWidgetUnchecked( text_widget.ToSharedRef(), WidgetToFocusPath );
                                                                                                 FSlateApplication::Get().SetKeyboardFocus( WidgetToFocusPath, EFocusCause::SetDirectly );
                                                                                                 WidgetToFocusPath.GetWindow()->SetWidgetToFocusOnActivate( text_widget );

                                                                                                 return EActiveTimerReturnType::Stop;
                                                                                             }

                                                                                             return EActiveTimerReturnType::Continue;
                                                                                         } ) );
    }
}

//static
void
EposTracksToolbarHelpers::MakeAnimationEntries( FMenuBuilder& iMenuBuilder, TSharedRef<FString> ioAnimationName, FSimpleDelegate iOnTextCommit, bool iFocus )
{
    TSharedPtr<SEditableTextBox> text_widget;

    iMenuBuilder.BeginSection( NAME_None, LOCTEXT( "animation-options.section-title", "Animation" ) );
    {
        //MenuBuilder.AddEditableText( ... ); // This won't display the section ... so use the classic widget ...

        iMenuBuilder.AddWidget( SNew( SBox )
                                .Padding( FAppStyle::Get().GetMargin( "Menu.Block.IndentedPadding" ) ) // If no label, the widget will be at the full menu width without margin
                                [
                                    SNew( SHorizontalBox )
                                    + SHorizontalBox::Slot()
                                    .FillWidth( 1.f )
                                    [
                                        SNew( STextBlock )
                                        .Text( LOCTEXT( "animation-set-name-label", "Name" ) )
                                        .ToolTipText( LOCTEXT( "animation-set-name-tooltip", "Set the animation name" ) )
                                    ]
                                    + SHorizontalBox::Slot()
                                    .FillWidth( 5.f )
                                    [
                                        SAssignNew( text_widget, SEditableTextBox )
                                        .Text( FText::FromString( *ioAnimationName ) )
                                        .ToolTipText( LOCTEXT( "animation-set-name-tooltip", "Set the animation name" ) )
                                        .OnTextCommitted( FOnTextCommitted::CreateStatic( TextCommited, ioAnimationName, iOnTextCommit ) )
                                        .SelectAllTextWhenFocused( true )
                                    ]
                               ],
                               FText::GetEmpty() );
    }
    iMenuBuilder.EndSection();

    if( iFocus )
    {
        // Same as in D:\Epic Games\UE_4.27\Engine\Source\Editor\ContentBrowser\Private\SAssetPicker.cpp
        text_widget->RegisterActiveTimer( 0.f, FWidgetActiveTimerDelegate::CreateLambda( [=]( double InCurrentTime, float InDeltaTime ) -> EActiveTimerReturnType
                                                                                         {
                                                                                             if( text_widget.IsValid() )
                                                                                             {
                                                                                                 FWidgetPath WidgetToFocusPath;
                                                                                                 FSlateApplication::Get().GeneratePathToWidgetUnchecked( text_widget.ToSharedRef(), WidgetToFocusPath );
                                                                                                 FSlateApplication::Get().SetKeyboardFocus( WidgetToFocusPath, EFocusCause::SetDirectly );
                                                                                                 WidgetToFocusPath.GetWindow()->SetWidgetToFocusOnActivate( text_widget );

                                                                                                 return EActiveTimerReturnType::Stop;
                                                                                             }

                                                                                             return EActiveTimerReturnType::Continue;
                                                                                         } ) );
    }
}

#undef LOCTEXT_NAMESPACE

//---

#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/Access/EposTracksEditorTestAccess_CppOnly.h"

// Wrappers giving the automation tests access to the functions which exist only in this file.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

void
CallTextCommited( const FText& NewText, ETextCommit::Type CommitType, TSharedRef<FString> CameraName, FSimpleDelegate OnTextCommit )
{
    ::TextCommited( NewText, CommitType, CameraName, OnTextCommit );
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
