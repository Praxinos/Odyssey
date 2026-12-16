// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Graph/InteractiveStoryboardBoardGraphNode.h"

#include "AssetCompilingManager.h"
#include "Blueprint/UserWidget.h"
#include "EdGraph/EdGraphPin.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/App.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintEditorUtils.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphSchema.h"
#include "Graph/SInteractiveStoryboardBoardGraphNode.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardPanel.h"
#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardScenePanel.h"

#define LOCTEXT_NAMESPACE "InteractiveStoryboardBoardGraphNode"

using Odyssey::InteractiveStoryboard::FInteractiveStoryboardBoardEditorNodeKey;
using Odyssey::InteractiveStoryboard::FInteractiveStoryboardBoardEditorOperations;
using Odyssey::InteractiveStoryboard::SInteractiveStoryboardBoardGraphNode;

//---

UInteractiveStoryboardBoardGraphNode::UInteractiveStoryboardBoardGraphNode()
{
    // The title of a node is the name of its value or of its panel, edited in place
    bCanRenameNode = true;
}

UInteractiveStoryboardBoard*
UInteractiveStoryboardBoardGraphNode::GetBoard() const
{
    const UInteractiveStoryboardBoardGraph* BoardGraph = Cast<UInteractiveStoryboardBoardGraph>( GetGraph() );
    return BoardGraph ? BoardGraph->GetBoard() : nullptr;
}

bool
UInteractiveStoryboardBoardGraphNode::SyncPins()
{
    TArray<FName> InputPinNames;
    TArray<FName> OutputPinNames;
    GetPinNames( InputPinNames, OutputPinNames );

    TArray<FName> CurrentInputPinNames;
    TArray<FName> CurrentOutputPinNames;
    for( const UEdGraphPin* Pin : Pins )
    {
        TArray<FName>& CurrentPinNames = Pin->Direction == EGPD_Input ? CurrentInputPinNames : CurrentOutputPinNames;
        CurrentPinNames.Add( Pin->PinName );
    }

    if( CurrentInputPinNames == InputPinNames && CurrentOutputPinNames == OutputPinNames )
        return false;

    // RemovePin() changes Pins: iterate on a copy
    const TArray<UEdGraphPin*> OldPins = Pins;
    for( UEdGraphPin* OldPin : OldPins )
    {
        OldPin->BreakAllPinLinks();
        RemovePin( OldPin );
    }

    for( const FName& PinName : InputPinNames )
    {
        CreatePin( EGPD_Input, UInteractiveStoryboardBoardGraphSchema::PinCategory, PinName );
    }
    for( const FName& PinName : OutputPinNames )
    {
        CreatePin( EGPD_Output, UInteractiveStoryboardBoardGraphSchema::PinCategory, PinName );
    }

    return true;
}

bool
UInteractiveStoryboardBoardGraphNode::SyncTitle()
{
    const FText Title = GetNodeTitle( ENodeTitleType::FullTitle );
    if( Title.EqualTo( SyncedTitle ) )
        return false;

    SyncedTitle = Title;
    return true;
}

bool
UInteractiveStoryboardBoardGraphNode::HasContentPreview() const
{
    return false;
}

UObject*
UInteractiveStoryboardBoardGraphNode::GetContentPreviewAsset() const
{
    return nullptr;
}

bool
UInteractiveStoryboardBoardGraphNode::SyncContentPreview()
{
    // A destroyed asset is not the same as no asset: the preview of the destroyed asset must go
    UObject* ContentPreviewAsset = GetContentPreviewAsset();
    const bool bHasContentPreviewAsset = ContentPreviewAsset != nullptr;
    if( ContentPreviewAsset == SyncedContentPreviewAsset.Get() && bHasContentPreviewAsset == bHasSyncedContentPreviewAsset )
        return false;

    StopFollowingContentPreviewAsset();
    SyncedContentPreviewAsset = ContentPreviewAsset;
    bHasSyncedContentPreviewAsset = bHasContentPreviewAsset;
    if( UBlueprint* ContentPreviewBlueprint = Cast<UBlueprint>( ContentPreviewAsset ) )
    {
        ContentPreviewAssetCompiledHandle = ContentPreviewBlueprint->OnCompiled().AddUObject( this, &UInteractiveStoryboardBoardGraphNode::HandleContentPreviewAssetCompiled );
    }

    // The image of the previous asset must not be shown for the new one
    ContentPreviewTexture = nullptr;
    bIsContentPreviewOutdated = true;
    if( bIsContentPreviewRequested )
    {
        ScheduleContentPreviewRender();
    }

    return true;
}

UTexture*
UInteractiveStoryboardBoardGraphNode::GetContentPreviewTexture() const
{
    return ContentPreviewTexture;
}

bool
UInteractiveStoryboardBoardGraphNode::IsContentPreviewOutdated() const
{
    return bIsContentPreviewOutdated;
}

void
UInteractiveStoryboardBoardGraphNode::RequestContentPreview()
{
    bIsContentPreviewRequested = true;
    if( bIsContentPreviewOutdated )
    {
        ScheduleContentPreviewRender();
    }
}

FSimpleMulticastDelegate&
UInteractiveStoryboardBoardGraphNode::OnContentPreviewRendered()
{
    return ContentPreviewRenderedEvent;
}

bool
UInteractiveStoryboardBoardGraphNode::RenderContentPreview()
{
    UWidgetBlueprint* ContentPreviewBlueprint = Cast<UWidgetBlueprint>( GetContentPreviewAsset() );
    if( !ContentPreviewBlueprint )
    {
        ContentPreviewTexture = nullptr;
        bIsContentPreviewOutdated = false;
        return false;
    }

    if( !FApp::CanEverRender() || !GEditor )
    {
        bIsContentPreviewOutdated = false;
        return false;
    }

    // Not yet: the image would show an asset half compiled, or the placeholders of the assets it uses
    if( ContentPreviewBlueprint->bBeingCompiled || FAssetCompilingManager::Get().GetNumRemainingAssets() > 0 )
        return false;

    bIsContentPreviewOutdated = false;

    UClass* ContentPreviewClass = ContentPreviewBlueprint->GeneratedClass;
    if( !IsValid( ContentPreviewClass ) || !ContentPreviewClass->IsChildOf<UUserWidget>() || ContentPreviewClass->HasAnyClassFlags( CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists ) )
    {
        ContentPreviewTexture = nullptr;
        return false;
    }

    // The asset is drawn from a widget of its last compiled class, as in the designer of the asset
    UUserWidget* ContentPreviewWidget = NewObject<UUserWidget>( GEditor->GetEditorWorldContext().World(), ContentPreviewClass, NAME_None, RF_Transient );
    ContentPreviewWidget->SetDesignerFlags( EWidgetDesignFlags::Designing | EWidgetDesignFlags::ExecutePreConstruct );
    ContentPreviewWidget->Initialize();

    // The drawing has the proportions of the asset: it is as large as the asset asks for, scaled to the resolution of the preview
    UTextureRenderTarget2D* RenderTarget = NewObject<UTextureRenderTarget2D>( GetTransientPackage(), NAME_None, RF_Transient );
    const FVector2D Resolution( ContentPreviewResolution, ContentPreviewResolution );
    const TOptional<FWidgetBlueprintEditorUtils::FWidgetThumbnailProperties> Drawing = FWidgetBlueprintEditorUtils::DrawSWidgetInRenderTargetForThumbnail( ContentPreviewWidget, RenderTarget, Resolution, TOptional<FVector2D>(), EThumbnailPreviewSizeMode::Desired );
    if( !Drawing.IsSet() )
    {
        // Nothing to draw: an asset without size
        ContentPreviewTexture = nullptr;
        return false;
    }

    // The image is a copy of the drawing: the engine does not keep the content of a render target, which is
    // cleared when an asset editor is opened or closed
    TArray<FColor> Pixels;
    FTextureRenderTargetResource* RenderTargetResource = RenderTarget->GameThread_GetRenderTargetResource();
    const int32 Width = RenderTarget->SizeX;
    const int32 Height = RenderTarget->SizeY;
    if( !RenderTargetResource || !RenderTargetResource->ReadPixels( Pixels ) || Width < 1 || Height < 1 || Pixels.Num() != Width * Height )
    {
        ContentPreviewTexture = nullptr;
        return false;
    }

    UTexture2D* Texture = UTexture2D::CreateTransient( Width, Height, PF_B8G8R8A8 );
    if( !Texture )
    {
        ContentPreviewTexture = nullptr;
        return false;
    }

    void* TexturePixels = Texture->GetPlatformData()->Mips[0].BulkData.Lock( LOCK_READ_WRITE );
    FMemory::Memcpy( TexturePixels, Pixels.GetData(), Pixels.Num() * sizeof( FColor ) );
    Texture->GetPlatformData()->Mips[0].BulkData.Unlock();
    Texture->SRGB = true;
    Texture->UpdateResource();

    ContentPreviewTexture = Texture;
    ContentPreviewRenderedEvent.Broadcast();

    return true;
}

void
UInteractiveStoryboardBoardGraphNode::ReleaseContentPreview()
{
    StopFollowingContentPreviewAsset();
    if( ContentPreviewRenderHandle.IsValid() )
    {
        FTSTicker::RemoveTicker( ContentPreviewRenderHandle );
        ContentPreviewRenderHandle.Reset();
    }

    SyncedContentPreviewAsset.Reset();
    bHasSyncedContentPreviewAsset = false;
    ContentPreviewTexture = nullptr;
    bIsContentPreviewOutdated = true;
    bIsContentPreviewRequested = false;
}

void
UInteractiveStoryboardBoardGraphNode::BeginDestroy() //override
{
    ReleaseContentPreview();

    Super::BeginDestroy();
}

void
UInteractiveStoryboardBoardGraphNode::ScheduleContentPreviewRender()
{
    if( ContentPreviewRenderHandle.IsValid() )
        return;

    // Not now: the asset may be in the middle of its compilation, and the graph in the middle of a rebuild
    const TWeakObjectPtr<UInteractiveStoryboardBoardGraphNode> WeakThis( this );
    ContentPreviewRenderHandle = FTSTicker::GetCoreTicker().AddTicker( FTickerDelegate::CreateLambda( [WeakThis]( float DeltaTime )
    {
        UInteractiveStoryboardBoardGraphNode* This = WeakThis.Get();
        if( !This )
            return false;

        This->RenderContentPreview();

        // Again on the next tick while the asset cannot be drawn yet
        if( This->bIsContentPreviewOutdated )
            return true;

        This->ContentPreviewRenderHandle.Reset();
        return false;
    } ) );
}

void
UInteractiveStoryboardBoardGraphNode::HandleContentPreviewAssetCompiled( UBlueprint* CompiledBlueprint )
{
    bIsContentPreviewOutdated = true;
    if( bIsContentPreviewRequested )
    {
        ScheduleContentPreviewRender();
    }
}

void
UInteractiveStoryboardBoardGraphNode::StopFollowingContentPreviewAsset()
{
    if( UBlueprint* ContentPreviewBlueprint = Cast<UBlueprint>( SyncedContentPreviewAsset.Get() ) )
    {
        ContentPreviewBlueprint->OnCompiled().Remove( ContentPreviewAssetCompiledHandle );
    }
    ContentPreviewAssetCompiledHandle.Reset();
}

void
UInteractiveStoryboardBoardGraphNode::AllocateDefaultPins() //override
{
    SyncPins();
}

TSharedPtr<SGraphNode>
UInteractiveStoryboardBoardGraphNode::CreateVisualWidget() //override
{
    return SNew( SInteractiveStoryboardBoardGraphNode, this );
}

bool
UInteractiveStoryboardBoardGraphNode::CanDuplicateNode() const //override
{
    // A node is a view of the board: duplicating it without its value or its panel makes no sense
    return false;
}

//---

FName
UInteractiveStoryboardBoardGraphNode_Input::GetValue() const
{
    return Value;
}

void
UInteractiveStoryboardBoardGraphNode_Input::SetValue( FName InValue )
{
    Value = InValue;
}

FInteractiveStoryboardBoardEditorNodeKey
UInteractiveStoryboardBoardGraphNode_Input::GetKey() const //override
{
    return FInteractiveStoryboardBoardEditorNodeKey::MakeInputValue( Value );
}

FInteractiveStoryboardEndpoint
UInteractiveStoryboardBoardGraphNode_Input::GetPinEndpoint( const UEdGraphPin& Pin ) const //override
{
    return FInteractiveStoryboardEndpoint( FGuid(), Value );
}

TOptional<FIntPoint>
UInteractiveStoryboardBoardGraphNode_Input::GetStoredPosition() const //override
{
    const UInteractiveStoryboardBoard* Board = GetBoard();
    return Board ? Board->GetInputValueNodePosition( Value ) : TOptional<FIntPoint>();
}

void
UInteractiveStoryboardBoardGraphNode_Input::StorePosition() //override
{
    if( UInteractiveStoryboardBoard* Board = GetBoard() )
    {
        FInteractiveStoryboardBoardEditorOperations::SetInputValueNodePosition( *Board, Value, FIntPoint( NodePosX, NodePosY ) );
    }
}

FText
UInteractiveStoryboardBoardGraphNode_Input::GetNodeTitle( ENodeTitleType::Type TitleType ) const //override
{
    return FText::FromName( Value );
}

FLinearColor
UInteractiveStoryboardBoardGraphNode_Input::GetNodeTitleColor() const //override
{
    return FLinearColor( 0.10f, 0.55f, 0.20f );
}

FText
UInteractiveStoryboardBoardGraphNode_Input::GetTooltipText() const //override
{
    return LOCTEXT( "input.tooltip", "Input value of the board: a way to enter the board" );
}

void
UInteractiveStoryboardBoardGraphNode_Input::GetPinNames( TArray<FName>& OutInputPinNames, TArray<FName>& OutOutputPinNames ) const //override
{
    OutOutputPinNames.Add( Value );
}

//---

FName
UInteractiveStoryboardBoardGraphNode_Output::GetValue() const
{
    return Value;
}

void
UInteractiveStoryboardBoardGraphNode_Output::SetValue( FName InValue )
{
    Value = InValue;
}

FInteractiveStoryboardBoardEditorNodeKey
UInteractiveStoryboardBoardGraphNode_Output::GetKey() const //override
{
    return FInteractiveStoryboardBoardEditorNodeKey::MakeOutputValue( Value );
}

FInteractiveStoryboardEndpoint
UInteractiveStoryboardBoardGraphNode_Output::GetPinEndpoint( const UEdGraphPin& Pin ) const //override
{
    return FInteractiveStoryboardEndpoint( FGuid(), Value );
}

TOptional<FIntPoint>
UInteractiveStoryboardBoardGraphNode_Output::GetStoredPosition() const //override
{
    const UInteractiveStoryboardBoard* Board = GetBoard();
    return Board ? Board->GetOutputValueNodePosition( Value ) : TOptional<FIntPoint>();
}

void
UInteractiveStoryboardBoardGraphNode_Output::StorePosition() //override
{
    if( UInteractiveStoryboardBoard* Board = GetBoard() )
    {
        FInteractiveStoryboardBoardEditorOperations::SetOutputValueNodePosition( *Board, Value, FIntPoint( NodePosX, NodePosY ) );
    }
}

FText
UInteractiveStoryboardBoardGraphNode_Output::GetNodeTitle( ENodeTitleType::Type TitleType ) const //override
{
    return FText::FromName( Value );
}

FLinearColor
UInteractiveStoryboardBoardGraphNode_Output::GetNodeTitleColor() const //override
{
    return FLinearColor( 0.65f, 0.15f, 0.10f );
}

FText
UInteractiveStoryboardBoardGraphNode_Output::GetTooltipText() const //override
{
    return LOCTEXT( "output.tooltip", "Output value of the board: a way to exit the board" );
}

void
UInteractiveStoryboardBoardGraphNode_Output::GetPinNames( TArray<FName>& OutInputPinNames, TArray<FName>& OutOutputPinNames ) const //override
{
    OutInputPinNames.Add( Value );
}

//---

UInteractiveStoryboardPanel*
UInteractiveStoryboardBoardGraphNode_Panel::GetPanel() const
{
    return Panel.Get();
}

void
UInteractiveStoryboardBoardGraphNode_Panel::SetPanel( UInteractiveStoryboardPanel* InPanel )
{
    Panel = InPanel;
}

FInteractiveStoryboardBoardEditorNodeKey
UInteractiveStoryboardBoardGraphNode_Panel::GetKey() const //override
{
    const UInteractiveStoryboardPanel* PanelPtr = GetPanel();
    return FInteractiveStoryboardBoardEditorNodeKey::MakePanel( PanelPtr ? PanelPtr->GetId() : FGuid() );
}

FInteractiveStoryboardEndpoint
UInteractiveStoryboardBoardGraphNode_Panel::GetPinEndpoint( const UEdGraphPin& Pin ) const //override
{
    const UInteractiveStoryboardPanel* PanelPtr = GetPanel();
    return FInteractiveStoryboardEndpoint( PanelPtr ? PanelPtr->GetId() : FGuid(), Pin.PinName );
}

TOptional<FIntPoint>
UInteractiveStoryboardBoardGraphNode_Panel::GetStoredPosition() const //override
{
    const UInteractiveStoryboardPanel* PanelPtr = GetPanel();
    return PanelPtr ? PanelPtr->GetEditorNodePosition() : TOptional<FIntPoint>();
}

void
UInteractiveStoryboardBoardGraphNode_Panel::StorePosition() //override
{
    UInteractiveStoryboardBoard* Board = GetBoard();
    if( Board )
    {
        FInteractiveStoryboardBoardEditorOperations::SetPanelNodePosition( *Board, GetPanel(), FIntPoint( NodePosX, NodePosY ) );
    }
}

bool
UInteractiveStoryboardBoardGraphNode_Panel::HasContentPreview() const //override
{
    return GetPanel() && GetPanel()->IsA<UInteractiveStoryboardScenePanel>();
}

UObject*
UInteractiveStoryboardBoardGraphNode_Panel::GetContentPreviewAsset() const //override
{
    // The asset of a scene is the blueprint its class is generated by
    const UInteractiveStoryboardScenePanel* ScenePanel = Cast<UInteractiveStoryboardScenePanel>( GetPanel() );
    const UClass* SceneClass = ScenePanel ? ScenePanel->GetSceneClass().Get() : nullptr;

    return SceneClass ? SceneClass->ClassGeneratedBy.Get() : nullptr;
}

FText
UInteractiveStoryboardBoardGraphNode_Panel::GetNodeTitle( ENodeTitleType::Type TitleType ) const //override
{
    UInteractiveStoryboardPanel* PanelPtr = GetPanel();
    const UInteractiveStoryboardBoard* Board = GetBoard();
    if( !PanelPtr || !Board )
        return LOCTEXT( "panel.title.none", "None" );

    // The edited name is the name of the panel alone, without the index the board adds to panels with the same name
    if( TitleType == ENodeTitleType::EditableTitle )
        return PanelPtr->GetDisplayName();

    return Board->GetPanelDisplayName( PanelPtr );
}

FLinearColor
UInteractiveStoryboardBoardGraphNode_Panel::GetNodeTitleColor() const //override
{
    // Color of the boards in the Content Browser
    return FLinearColor( FColor( 70, 160, 200 ) );
}

FText
UInteractiveStoryboardBoardGraphNode_Panel::GetTooltipText() const //override
{
    const UInteractiveStoryboardPanel* PanelPtr = GetPanel();
    if( !PanelPtr )
        return FText::GetEmpty();

    return FText::Format( LOCTEXT( "panel.tooltip", "{0} panel of the board" ), PanelPtr->GetClass()->GetDisplayNameText() );
}

void
UInteractiveStoryboardBoardGraphNode_Panel::GetPinNames( TArray<FName>& OutInputPinNames, TArray<FName>& OutOutputPinNames ) const //override
{
    if( const UInteractiveStoryboardPanel* PanelPtr = GetPanel() )
    {
        OutInputPinNames = PanelPtr->GetInputValues();
        OutOutputPinNames = PanelPtr->GetOutputValues();
    }
}

#undef LOCTEXT_NAMESPACE
