// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// Ariane Editor Headers
#include "ArianeEditorTool.h"
#include "ArianeEditorToolInputProcessor.h"
#include "ArianeEditor.h"
#include "ArianeEditorUserSettings.h"
#include "ArianeEditorCommands.h"
// Ariane Headers
#include "ArianeCore.h"
#include "ArianePainting3DComponent.h"
#include "ArianeLayerStack.h"
#include "ArianeLayerVector.h"
#include "ArianeDrawing.h"
#include "ArianeVertex.h"
#include "ArianeSegment.h"
#include "ArianeSegmentCubic.h"
#include "ArianePath.h"
#include "ArianeCycle.h"
#include "ArianeGroup.h"
// Odyssey
#include "IOdysseyStylusInputModule.h"
#include "OdysseyStylusInputSettings.h"
// Unreal
#include "TextureResource.h"
#include "Editor.h"
#include "EditorModeManager.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "BaseBehaviors/MouseHoverBehavior.h"
#include "BaseBehaviors/ClickDragBehavior.h"
#include "CanvasTypes.h"
#include "CanvasItem.h"
#include "Components/LineBatchComponent.h"
#include "Framework/Application/SlateApplication.h"
#include "InputBehavior.h"
#include "InteractiveToolManager.h"
#include "LevelEditorViewport.h"
#include "Misc/TransactionObjectEvent.h"
#include "PrimitiveDrawingUtils.h"
#include "SEditorViewport.h"
#include "Slate/SceneViewport.h"
#include "StylusInput.h"
#include "StylusInputTabletContext.h"

UArianeEditorTool::~UArianeEditorTool()
{
    if( PointQuadTree )
    {
        delete PointQuadTree;
    }

    if( SegmentQuadTree )
    {
        delete SegmentQuadTree;
    }
}

UArianeEditorTool::UArianeEditorTool()
    : Editor (nullptr)
    , bHasContextMenu ( false )
    , bInited ( false )
    , PointQuadTree ( nullptr )
    , SegmentQuadTree ( nullptr )
    , bHideSelectionOutline ( true )
    , bIsAdjustingRadius ( false )
    , RadiusAtDown ( 0.0 )
    , MousePositionAtDown ( FVector2D::ZeroVector )
    , VertexTexture( LoadObject<UTexture>( nullptr, TEXT("/Odyssey/HUD/T_HUD_Vector_Vertex_Full") ) )
    , VertexContourTexture( LoadObject<UTexture>( nullptr, TEXT("/Odyssey/HUD/T_HUD_Vector_Vertex_Contour") ) )
    , HandleTexture( LoadObject<UTexture>( nullptr, TEXT("/Odyssey/HUD/T_HUD_Vector_Handle_Full") ) )
    , LineOutlinedTexture( LoadObject<UTexture>( nullptr, TEXT("/Odyssey/HUD/T_HUD_Vector_Line_Outlined") ) )
    , GridBackgroundMaterial( LoadObject<UMaterialInterface>( nullptr, TEXT("/Odyssey/Materials/M_ArianeGridBackground.M_ArianeGridBackground") ) )
    , Icon ( nullptr )
{
    // For global key events
    InputProcessor = MakeShared<FArianeEditorToolInputProcessor>(this);
}

void
UArianeEditorTool::Setup()
{
    UInteractiveTool::Setup();

    if( bInited == false )
    {
        UClickDragInputBehavior* LeftClickDragInputBehavior = NewObject<UClickDragInputBehavior>(this);
        UMouseHoverBehavior* MouseHoverBehavior = NewObject<UMouseHoverBehavior>(this);

        LeftClickDragInputBehavior->Initialize(this);
        MouseHoverBehavior->Initialize(this);

        AddInputBehavior( LeftClickDragInputBehavior );
        AddInputBehavior( MouseHoverBehavior );

        bInited = true;
    }

    Activate();
}

void
UArianeEditorTool::Shutdown( EToolShutdownType ShutdownType )
{
    Inactivate();
}

void
UArianeEditorTool::Init( FArianeEditor* InEditor )
{
    Editor = InEditor;
}

FArianeEditor*
UArianeEditorTool::GetEditor() const
{
    return Editor;
}

bool
UArianeEditorTool::IsAdjustingRadius() const
{
    return bIsAdjustingRadius;
}

void
UArianeEditorTool::PostInitProperties()
{
    Super::PostInitProperties();
}

void UArianeEditorTool::PostDuplicate(EDuplicateMode::Type DuplicateMode)
{
}

void
UArianeEditorTool::Activate()
{
    FEditorViewportClient* viewportClient = GetActiveViewportClient();
    if( viewportClient )
    {
        TSharedPtr< SViewport > viewportWidget = viewportClient->GetEditorViewportWidget()->GetSceneViewport()->GetViewportWidget().Pin();
        if (viewportWidget.IsValid())
        {
            RegisterWindow(viewportWidget.ToSharedRef());
        }
    }

    // register IInputProcessor interface for handling global key press
    FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor);

    if( bHideSelectionOutline )
    {
        SetSelectionDisplayVisible( false );
    }

/* Gary
    mCommandList = MakeShared<FUICommandList>();
    BindShortcuts(mCommandList);

    const TSharedRef<FUICommandList> toolkitCommandList = GetEditor()->GetToolkit()->GetToolkitCommands();
    toolkitCommandList->Append(mCommandList.ToSharedRef());
*/
}

void
UArianeEditorTool::Inactivate()
{
    UnregisterWindow();

    // unregister IInputProcessor interface
    FSlateApplication::Get().UnregisterInputPreProcessor(InputProcessor);

    if( bHideSelectionOutline )
    {
        SetSelectionDisplayVisible( true );
    }

/* Gary
    //mToolContext->OnChanged().RemoveAll(this);
    Flush(); //Finish everything

    mCommandList = nullptr;
*/
}

// Temp
void
UArianeEditorTool::FlushStylusInput()
{
    /*UOdysseyStylusInputSubsystem* InputSubsystem = GEditor->GetEditorSubsystem<UOdysseyStylusInputSubsystem>();

    if( InputSubsystem )
        InputSubsystem->Flush();*/
}

// Temp
void
UArianeEditorTool::ListenStylusInput()
{
    /*UOdysseyStylusInputSubsystem* InputSubsystem = GEditor->GetEditorSubsystem<UOdysseyStylusInputSubsystem>();

    if( InputSubsystem )
        InputSubsystem->AddMessageHandler( *this );*/
}

// Temp
void
UArianeEditorTool::IgnoreStylusInput()
{
    /*UOdysseyStylusInputSubsystem* InputSubsystem = GEditor->GetEditorSubsystem<UOdysseyStylusInputSubsystem>();

    if( InputSubsystem )
        InputSubsystem->RemoveMessageHandler(*this);*/
}

bool
UArianeEditorTool::IsActivable() const
{
    return true;
}

bool
UArianeEditorTool::IsActivated() const
{
    return Editor->GetCurrentTool() == this;
}

bool
UArianeEditorTool::ProcessKeyUpGlobal(const FKeyEvent& InKeyEvent)
{
    return OnKeyUpGlobal(InKeyEvent);
}

bool
UArianeEditorTool::ProcessKeyDownGlobal(const FKeyEvent& InKeyEvent)
{
    return OnKeyDownGlobal(InKeyEvent);
}
/*
FVector
UArianeEditorTool::GetCenterFromSelection()
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UArianeLayerVector* CurrentVectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

        if( CurrentVectorLayer )
        {
            TArray<FArianeObject*> SelectedTrees;
            FBox CombinedBBox = FBox(ForceInit);

            CurrentVectorLayer->GetDrawing()->GetSelectedTrees( SelectedTrees );

            if( SelectedTrees.Num() )
            {
                for( FArianeObject* SelectedTree : SelectedTrees )
                {
                    CombinedBBox += SelectedTree->GetBoundingBox().TransformBy( SelectedTree->GetTransform() );
                }

                return CombinedBBox.GetCenter();
            }

            return CurrentVectorLayer->GetComponentLocation();
        }
    }

    return FVector::Zero();
}
*/
bool
UArianeEditorTool::OnKeyDownGlobal(const FKeyEvent& InKeyEvent)
{
    FEditorViewportClient* ViewportClient = GetActiveViewportClient();

    if( InKeyEvent.IsRepeat() == false )
    {
        //PressedKeys is a TSet. No need to check for duplicates, this is handled by TSet itself
        GlobalPressedKeys.Add( InKeyEvent.GetKey() );

        if( GlobalPressedKeys.Find( EKeys::LeftAlt ) || GlobalPressedKeys.Find( EKeys::RightAlt ) )
        {
            //ViewportClient->SetLookAtLocation( GetCenterFromSelection(), true );
            //ViewportClient->GetViewTransform().SetLookAt(GetCenterFromSelection());
        }
    }

    return false; //false means Unreal will continue as if we did nothing
}

bool
UArianeEditorTool::OnKeyUpGlobal(const FKeyEvent& InKeyEvent)
{
    GlobalPressedKeys.Remove( InKeyEvent.GetKey() );

    return false; //false means Unreal will continue as if we did nothing
}

bool UArianeEditorTool::OnMouseDown( FEditorViewportClient* iViewportClient
                                   , FSceneView* View
                                   , const FKey& Key
                                   , const FArianePointerState& State
                                   , bool iRepeat )
{
    return false;
}

bool
UArianeEditorTool::AreAllGlobalPressedKeysModifierKeys()
{
    if( GlobalPressedKeys.Num() )
    {
        for( const FKey& GlobalPressedKey : GlobalPressedKeys )
        {
            if( GlobalPressedKey.IsModifierKey() == false )
            {
                return false;
            }
        }

        return true;
    }

    return false;
}

bool
UArianeEditorTool::IsCommandHeld( const TSharedPtr<FUICommandInfo>& Command ) const
{
    // Active chords follow the user's bindings from the Editor Preferences
    for( uint8 ChordIndex = 0; ChordIndex < static_cast<uint8>( EMultipleKeyBindingIndex::NumChords ); ++ChordIndex )
    {
        if( GlobalPressedKeys.Contains( Command->GetActiveChord( static_cast<EMultipleKeyBindingIndex>( ChordIndex ) )->Key ) )
        {
            return true;
        }
    }

    return false;
}

void
UArianeEditorTool::HandleMouseDown( FEditorViewportClient* ViewportClient
                                  , FSceneView* View
                                  , const FKey& Key
                                  , const FArianePointerState& State )
{
    LastPointerState = State;

    // The radius shortcut takes over the whole drag: the tool receives neither its down, drag nor up
    if( ( HasRadius() ) && ( IsCommandHeld( FArianeEditorCommands::Get().SetToolRadius ) ) )
    {
        bIsAdjustingRadius = true;
        RadiusAtDown = GetRadius();
        MousePositionAtDown = FVector2D( State.ViewportX, State.ViewportY );
    }
    else
    {
        OnMouseDown( ViewportClient, View, Key, State );
    }
}

void
UArianeEditorTool::HandleMouseDrag( FEditorViewportClient* ViewportClient
                                  , FSceneView* View
                                  , const FKey& Key
                                  , const FArianePointerState& State )
{
    LastPointerState = State;

    if( bIsAdjustingRadius )
    {
        // Signed horizontal delta, as in OdysseyPainterEditorTool: right grows, left shrinks
        SetRadius( RadiusAtDown + ( State.ViewportX - MousePositionAtDown.X ) / 2.0 );
    }
    else
    {
        OnMouseDrag( ViewportClient, View, Key, State );
    }
}

void
UArianeEditorTool::HandleMouseUp( FEditorViewportClient* ViewportClient
                                , FSceneView* View
                                , const FKey& Key
                                , const FArianePointerState& State )
{
    if( bIsAdjustingRadius )
    {
        bIsAdjustingRadius = false;
        // Through the viewport rather than FSlateApplication::SetCursorPos(): it also updates the viewport's cached
        // mouse position, which the tools' HUD reads until the next real mouse move
        ViewportClient->Viewport->SetMouse( FMath::RoundToInt( MousePositionAtDown.X ), FMath::RoundToInt( MousePositionAtDown.Y ) );
    }
    else
    {
        OnMouseUp( ViewportClient, View, Key, State );
    }
}

void
UArianeEditorTool::OnMouseHover( FEditorViewportClient* iViewportClient
                               , FSceneView* View
                               , const FArianePointerState& State )
{
}

bool
UArianeEditorTool::OnMouseDrag( FEditorViewportClient* iViewportClient
                              , FSceneView* View
                              , const FKey& iKey
                              , const FArianePointerState& State )
{
    return false;
}

bool
UArianeEditorTool::OnMouseUp( FEditorViewportClient* iViewportClient
                            , FSceneView* View
                            , const FKey& Key
                            , const FArianePointerState& State )
{
    return false;
}

bool
UArianeEditorTool::OnMouseClick( FEditorViewportClient* iViewportClient
                               , FSceneView* View
                               , const FKey& Key
                               , const FArianePointerState& State )
{
    if( Key == EKeys::RightMouseButton )
    {
        if( bHasContextMenu )
        {
            PopupContextMenu();

            return true;
        }
    }

    return false;
}

bool UArianeEditorTool::OnMouseEnter( FEditorViewportClient* ViewportClient,
                                      FViewport* Viewport,
                                      int32 x,
                                      int32 y )
{
    if (bIsStylusDown)
        return false;

    bIsFocused = true;
    ClearQueue();

    return true;
}

bool UArianeEditorTool::OnMouseLeave( FEditorViewportClient* ViewportClient,
                                      FViewport* Viewport )
{
    if (bIsStylusDown)
        return false;

    bIsFocused = false;

    return true;
}

void
UArianeEditorTool::PopupContextMenu()
{
    TSharedPtr<SWidget> contextMenu = CreateContextMenu();

    TSharedPtr<SWindow> window = FSlateApplication::Get().GetActiveTopLevelWindow();
    if (!window)
        return;

    FSlateApplication::Get().PushMenu( window.ToSharedRef(),
                                       FWidgetPath(),
                                       contextMenu.ToSharedRef(),
                                       FSlateApplication::Get().GetCursorPos(),
                                       FPopupTransitionEffect(FPopupTransitionEffect::ContextMenu) );
}

TSharedPtr<SWidget>
UArianeEditorTool::CreateContextMenu()
{
    FMenuBuilder menu( true, CommandList );

    menu.BeginSection("Context Menu");
    if( bHasContextMenu )
        ExtendContextMenu( menu );
    menu.EndSection();

    return menu.MakeWidget();
}

void
UArianeEditorTool::ExtendContextMenu( FMenuBuilder& menu )
{
}

FText
UArianeEditorTool::GetTooltip() const
{
    return FText();
}

void
UArianeEditorTool::PropertyChanged(const FName& iPropertyName)
{
}

void
UArianeEditorTool::PostPropertyChanged(const FName& iPropertyName, bool iIsInteractive)
{
}

void
UArianeEditorTool::PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent)
{
    Super::PostEditChangeProperty( PropertyChangedEvent );

    PropertyChanged( PropertyChangedEvent.GetPropertyName()
                   , PropertyChangedEvent.GetMemberPropertyName()
                   , PropertyChangedEvent.ChangeType & EPropertyChangeType::Interactive );

    PostPropertyChanged( PropertyChangedEvent.GetMemberPropertyName()
                       , PropertyChangedEvent.ChangeType & EPropertyChangeType::Interactive );
}

void
UArianeEditorTool::PropertyChanged( const FName& iPropertyName
                                  , const FName& iMemberPropertyName
                                  , bool iIsInteractive )
{
    if (iIsInteractive)
        return;

    PropertyChanged(iPropertyName);
}

void
UArianeEditorTool::PostTransacted( const FTransactionObjectEvent& iTransactionEvent )
{
    Super::PostTransacted(iTransactionEvent);

/* Gary
    if ( iTransactionEvent.GetEventType() != ETransactionObjectEventType::UndoRedo )
        return;

    const TArray<FName>& changedPropertyNames = iTransactionEvent.GetChangedProperties();
    for ( const FName& propertyName : changedPropertyNames )
    {
        PropertyChanged(propertyName, propertyName, false);
        FOdysseyUndoDelegates::Get().OnAfterUndoRedo().AddLambda(
            [this, propertyName](bool iIsRedo)
            {
                PostPropertyChanged(propertyName, false);
            }
        );
    }
*/
}

void
UArianeEditorTool::RenderDrawingGrid( IToolsContextRenderAPI* RenderAPI )
{
    const UArianeEditorUserSettings* Settings = GetDefault<UArianeEditorUserSettings>();
    double GridSize = Settings->GetGridSize();
    double GridOpacity = Settings->GetGridOpacity();
    FLinearColor GridLineColor = Settings->GetGridLineColor().CopyWithNewOpacity( GridOpacity );
    // Translucency blends in linear space, but the screen shows linear values through the sRGB curve,
    // roughly Displayed = Linear^(1/2.2): 25% of white over black already looks like about 54%.
    // Raising the opacity to 2.2 inverts that curve, so the opacity slider looks linear (exact over black only)
    const double DisplayGamma = 2.2;
    double BackgroundOpacity = FMath::Pow( GridOpacity, DisplayGamma );
    FLinearColor GridBackgroundColor = Settings->GetGridBackgroundColor().CopyWithNewOpacity( BackgroundOpacity );
    FLinearColor GridXAxisColor = Settings->GetGridXAxisColor().CopyWithNewOpacity( GridOpacity );
    FLinearColor GridYAxisColor = Settings->GetGridYAxisColor().CopyWithNewOpacity( GridOpacity );

    FEditorViewportClient* ViewportClient = GetActiveViewportClient();

    // Null when the focused viewport was closed, or before any viewport got the focus: no view to draw in
    if( ViewportClient )
    {
        IToolsContextQueriesAPI* QueriesAPI = GetToolManager()->GetContextQueriesAPI();
        FPrimitiveDrawInterface* PDI = RenderAPI->GetPrimitiveDrawInterface();
        ULineBatchComponent* LineBatcher = GetWorld()->GetLineBatcher( UWorld::ELineBatcherType::World );
        //FTransform LayerTransform = VectorLayer->GetComponentTransform();
        //FMatrix LayerMatrix = LayerTransform.ToMatrixWithScale();;
        FVector WorldPlanePosition;
        FPlane DrawingPlane = GetDrawingPlane( ViewportClient, &WorldPlanePosition );
        FQuat WorldToPlaneRotationQuat = FQuat::FindBetweenNormals( FVector::ZAxisVector, DrawingPlane.GetNormal() );
        FMatrix WorldMatrix;
        float AdjustedThickness = 2.0f;
        FViewCameraState CameraState;
        float OriX, OriY;
        float EndX, EndY;

        QueriesAPI->GetCurrentViewState( CameraState );

        // Adjust line thickness relative to camera distance
        float Distance = FVector::Dist( CameraState.Position, WorldPlanePosition );

        double GridRadius = GridSize * 0.5f;
        static uint32 StepCount = 20, StepCountHalf = StepCount / 2;
        double Step = ( GridSize ) / StepCount;

        AdjustedThickness = ( Distance / 1000.0f ) * AdjustedThickness;

        switch( Editor->GetDrawingOrientation() )
        {
            case EArianeDrawingOrientation::XY:
            case EArianeDrawingOrientation::YZ:
            case EArianeDrawingOrientation::ZX:
            {
                FTransform LayerTranslationTransform;

                LayerTranslationTransform.SetTranslation( WorldPlanePosition );

                WorldMatrix = FTransform(WorldToPlaneRotationQuat).ToMatrixNoScale() * LayerTranslationTransform.ToMatrixNoScale();
            }
            break;

            case EArianeDrawingOrientation::View :
            {

    /* Commented out: CameraState isn't up to date at first. We need to click at least once in the viewport, which is not
     * what we want. we use FSceneView instead
                FVector CamForward = CameraState.Orientation.GetForwardVector();
                FVector CamUp = CameraState.Orientation.GetUpVector();
                FVector CamRight = CameraState.Orientation.GetRightVector();
                FMatrix ViewAlignedRot = FMatrix( CamUp, CamRight, -CamForward, FVector::ZeroVector );
                FTransform LayerTranslationTransform;

                LayerTranslationTransform.SetTranslation( VectorLayer->GetComponentLocation() );

                WorldMatrix = ViewAlignedRot * LayerTranslationTransform.ToMatrixNoScale();
    */
                FSceneViewFamilyContext ViewFamily( FSceneViewFamily::ConstructionValues( ViewportClient->Viewport
                                                                                        , ViewportClient->GetScene()
                                                                                        , ViewportClient->EngineShowFlags ) );
                // Note: View is not allocated, it will be destroyed by Unreal at the end of the scope
                FSceneView* View = ViewportClient->CalcSceneView( &ViewFamily );

                FVector CamForward = View->GetViewDirection();
                FVector CamUp = View->GetViewUp();
                FVector CamRight = View->GetViewRight();
                FMatrix ViewAlignedRot = FMatrix( CamUp, CamRight, -CamForward, FVector::ZeroVector );
                FTransform LayerTranslationTransform;

                LayerTranslationTransform.SetTranslation( WorldPlanePosition );

                WorldMatrix = FTransform(ViewAlignedRot).ToMatrixNoScale() * LayerTranslationTransform.ToMatrixNoScale();
                // --- End
            }
            break;

            default :
            break;
        }

        if( Settings->GetGridWithBackground() )
        {
            const FSceneView* SceneView = RenderAPI->GetSceneView();
            FVector BackgroundCenter = WorldMatrix.GetOrigin();
            double BackgroundSize = GridSize;

            if( SceneView->IsPerspectiveProjection() )
            {
                // Scaling the rectangle from the camera moves each corner along its own view ray: it covers exactly
                // the same pixels but lies slightly further, so the drawings lying on the plane win the depth test
                const double DepthOffsetScale = 1.001;
                FVector ViewOrigin = SceneView->ViewMatrices.GetViewOrigin();

                BackgroundCenter = ViewOrigin + ( BackgroundCenter - ViewOrigin ) * DepthOffsetScale;
                BackgroundSize *= DepthOffsetScale;
            }

            // Drawn before the lines so they stay on top
            DrawRectangleMesh( PDI
                             , BackgroundCenter
                             , WorldMatrix.GetUnitAxis( EAxis::X )
                             , WorldMatrix.GetUnitAxis( EAxis::Y )
                             , GridBackgroundColor.ToFColor( true ) // the vertex color is sRGB
                             , BackgroundSize
                             , BackgroundSize
                             , GridBackgroundMaterial->GetRenderProxy()
                             , SDPG_World );
        }

        // vertical lines
        OriX = -GridRadius;
        OriY = -GridRadius;
        EndY =  GridRadius;
        for ( uint32 i = 0; i <= StepCount; i++ )
        {
            EndX = OriX;

            FVector Origin = FVector( OriX, OriY, 0.0f );
            FVector EndPos = FVector( EndX, EndY, 0.0f );

            PDI->DrawTranslucentLine( WorldMatrix.TransformPosition( Origin )
                                    , WorldMatrix.TransformPosition( EndPos )
                                    , ( i == StepCountHalf ) ? GridXAxisColor : GridLineColor
                                    , SDPG_Foreground // SDPG_World
                                    , AdjustedThickness
                                    , 0.0f ); // Lifetime 1 frame

            OriX += Step;
        }

        // horizontal lines
        OriX = -GridRadius;
        OriY = -GridRadius;
        EndX =  GridRadius;
        for ( uint32 i = 0; i <= StepCount; i++ )
        {
            EndY = OriY;

            FVector Origin = FVector( OriX, OriY, 0.0f );
            FVector EndPos = FVector( EndX, EndY, 0.0f );

            PDI->DrawTranslucentLine( WorldMatrix.TransformPosition( Origin )
                                    , WorldMatrix.TransformPosition( EndPos )
                                    , ( i == StepCountHalf ) ? GridYAxisColor : GridLineColor
                                    , SDPG_Foreground // SDPG_World
                                    , AdjustedThickness
                                    , 0.0f ); // Lifetime 1 frame

            OriY += Step;
        }
    }
}

void
UArianeEditorTool::Render(IToolsContextRenderAPI* RenderAPI)
{
    // The HUD would lag behind the animated drawing
    if( Editor->IsSequencerPlaying() == false )
    {
        RenderHUD( RenderAPI );
    }
}

void
UArianeEditorTool::RenderHUD(IToolsContextRenderAPI* RenderAPI)
{
}

void
UArianeEditorTool::DrawHUD ( FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI )
{
    // The HUD would lag behind the animated drawing
    if( Editor->IsSequencerPlaying() == false )
    {
        // The tool's HUD follows the cursor, which moves while adjusting: show the adjustment circle instead
        if( bIsAdjustingRadius )
        {
            DrawRadiusAdjustmentHUD( Canvas );
        }
        else
        {
            DrawToolHUD( Canvas, RenderAPI );
        }
    }
}

void
UArianeEditorTool::DrawToolHUD ( FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI )
{
}

bool
UArianeEditorTool::SupportsColorType( EOdysseyPainterEditorColorType ColorType )
{
    return false;
}

bool
UArianeEditorTool::GetCursor( EMouseCursor::Type& OutCursor )
{
    if( CanDraw() == false )
    {
        OutCursor = EMouseCursor::Type::SlashedCircle;

        return true;
    }

    return false;
}

void UArianeEditorTool::OnTick(float DeltaTime)
{
    if (bIsRecordingStylus)
        ReadStylusInput(eStylusEventFence::kStylusUp);

    // SLevelViewport re-enables the selection flags on selection changes (game view, undo included): re-hide them
    if( bHideSelectionOutline && IsSelectionDisplayVisible() )
    {
        SetSelectionDisplayVisible( false );
    }
}

void UArianeEditorTool::OnPacket( const UE::StylusInput::FStylusInputPacket& iPacket,
                                  UE::StylusInput::IStylusInputInstance* iInstance )
{
    StylusLastEventTime = std::chrono::steady_clock::now();

    // FIX: MOVE WINTAB COORDINATES WHEN MAIN SCREEN IS NOT ON THE (TOP) LEFT OF USER PHYSICAL DESKTOP - AWAITING FOR EPIC PULL REQUEST VALIDATION
#if PLATFORM_WINDOWS
    const UOdysseyStylusInputSettings* settings = GetDefault<UOdysseyStylusInputSettings>();
    FName selectedAPI = settings->StylusInputDriver;
    if (selectedAPI == "Wintab")
    {
        UE::StylusInput::FStylusInputPacket packetCopyWin = iPacket;

        if (iPacket.NormalPressure == 0)
        {
            mCurrentPenStatus = mCurrentPenStatus & ~UE::StylusInput::EPenStatus::CursorIsTouching;
            if (mCurrentPacketType == UE::StylusInput::EPacketType::OnDigitizer)
                mCurrentPacketType = UE::StylusInput::EPacketType::StylusUp;
            else
                mCurrentPacketType = UE::StylusInput::EPacketType::AboveDigitizer;
        }

        if (iPacket.NormalPressure != 0)
        {
            mCurrentPenStatus = mCurrentPenStatus | UE::StylusInput::EPenStatus::CursorIsTouching;
            if (mCurrentPacketType != UE::StylusInput::EPacketType::OnDigitizer && mCurrentPacketType != UE::StylusInput::EPacketType::StylusDown)
                mCurrentPacketType = UE::StylusInput::EPacketType::StylusDown;
            else
                mCurrentPacketType = UE::StylusInput::EPacketType::OnDigitizer;
        }
        else
        {
            mCurrentPenStatus = mCurrentPenStatus & ~UE::StylusInput::EPenStatus::CursorIsTouching;
        }

        packetCopyWin.PenStatus = mCurrentPenStatus;
        packetCopyWin.Type = mCurrentPacketType;

        if (packetCopyWin.Type == UE::StylusInput::EPacketType::StylusDown && mEventsConsumedSinceLastUp == 0)
            ClearQueue();

        mPacketQueue.Enqueue(packetCopyWin);
        return;
    }
#endif
    // FIX: MOVE WINTAB COORDINATES WHEN MAIN SCREEN IS NOT ON THE (TOP) LEFT OF USER PHYSICAL DESKTOP - AWAITING FOR EPIC PULL REQUEST VALIDATION

    // FIX: HAVE TO MANUALLY HANDLE UP AND DOWN UNTIL EPIC ACCEPT INTERNAL PULL REQUEST
#if PLATFORM_MAC
    UE::StylusInput::FStylusInputPacket packetCopyMac = iPacket;

    if (iPacket.NormalPressure == 0)
    {
        mCurrentPenStatus = mCurrentPenStatus & ~UE::StylusInput::EPenStatus::CursorIsTouching;
        if (mCurrentPacketType == UE::StylusInput::EPacketType::OnDigitizer)
            mCurrentPacketType = UE::StylusInput::EPacketType::StylusUp;
        else
            mCurrentPacketType = UE::StylusInput::EPacketType::AboveDigitizer;
    }

    if (iPacket.NormalPressure != 0)
    {
        mCurrentPenStatus = mCurrentPenStatus | UE::StylusInput::EPenStatus::CursorIsTouching;
        if (mCurrentPacketType != UE::StylusInput::EPacketType::OnDigitizer && mCurrentPacketType != UE::StylusInput::EPacketType::StylusDown)
            mCurrentPacketType = UE::StylusInput::EPacketType::StylusDown;
        else
            mCurrentPacketType = UE::StylusInput::EPacketType::OnDigitizer;
    }
    else
    {
        mCurrentPenStatus = mCurrentPenStatus & ~UE::StylusInput::EPenStatus::CursorIsTouching;
    }

    packetCopyMac.PenStatus = mCurrentPenStatus;
    packetCopyMac.Type = mCurrentPacketType;

    if (packetCopyMac.Type == UE::StylusInput::EPacketType::StylusDown && mEventsConsumedSinceLastUp == 0)
        ClearQueue();

    mPacketQueue.Enqueue(packetCopyMac);
    return;
#else// FIX: HAVE TO MANUALLY HANDLE UP AND DOWN UNTIL EPIC ACCEPT INTERNAL PULL REQUEST

    if (iPacket.Type == UE::StylusInput::EPacketType::StylusDown && mEventsConsumedSinceLastUp == 0)
    {
        ClearQueue();
    }
    mPacketQueue.Enqueue(iPacket);
#endif
}

void UArianeEditorTool::StartStylusInputRecord(const FKey& iMouseButton)
{
    if (bIsRecordingStylus)
        return;

    auto end_time = std::chrono::steady_clock::now();
    auto delta = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - StylusLastEventTime).count();
    if (delta > 500)
        return;

    bIsRecordingStylus = true;
    PressedKey = iMouseButton;
}

void UArianeEditorTool::StopStylusInputRecord()
{
    if (!bIsRecordingStylus)
        return;

    ClearQueue();

    bIsRecordingStylus = false;
    PressedKey = FKey();
}

void
UArianeEditorTool::ReadStylusInput( eStylusEventFence iUntilEventType )
{
    if (!bIsFocused || mPacketQueue.Num() == 0)
    {
        ClearQueue();
        return;
    }

    FEditorViewportClient* ViewportClient = GetActiveViewportClient();

    // Null when the focused viewport was closed, or before any viewport got the focus: no view to work in
    if( ViewportClient )
    {
        FSceneViewFamilyContext ViewFamily( FSceneViewFamily::ConstructionValues( ViewportClient->Viewport
                                                                                , ViewportClient->GetScene()
                                                                                , ViewportClient->EngineShowFlags ) );
        // Note: View is not allocated, it will be destroyed by Unreal at the end of the scope
        FSceneView* View = ViewportClient->CalcSceneView( &ViewFamily );
        UE::StylusInput::FStylusInputPacket packet;

        while (mPacketQueue.Dequeue(packet))
        {
            FArianePointerState arianePointerState = StylusPacketToArianePointerState(packet);

            if (packet.Type == UE::StylusInput::EPacketType::StylusDown && CanDraw())
            {
                //MouseDown
                bIsStylusDown = true;
                HandleMouseDown(ViewportClient, View, PressedKey, arianePointerState);
                mEventsConsumedSinceLastUp++;

                if (iUntilEventType == eStylusEventFence::kStylusDown)
                    return;
            }
            else if (packet.Type == UE::StylusInput::EPacketType::StylusUp && CanDraw())
            {
                //MouseUp
                HandleMouseUp(ViewportClient, View, PressedKey, arianePointerState);
                bIsStylusDown = false;
                mEventsConsumedSinceLastUp = 0;
                StopStylusInputRecord();

                if (iUntilEventType == eStylusEventFence::kStylusUp)
                    return;
            }
            else if (bIsStylusDown && CanDraw())
            {
                HandleMouseDrag(ViewportClient, View, PressedKey, arianePointerState);
                mEventsConsumedSinceLastUp++;
            }
        }
    }
    else
    {
        ClearQueue();
    }
    return;
}

FArianePointerState
UArianeEditorTool::StylusPacketToArianePointerState(const UE::StylusInput::FStylusInputPacket& iPacket)
{
    FEditorViewportClient* viewportClient = GetActiveViewportClient();
    if (!viewportClient)
        return FArianePointerState();

    TSharedPtr< SViewport > viewportWidget = viewportClient->GetEditorViewportWidget()->GetSceneViewport()->GetViewportWidget().Pin();
    if (!viewportWidget)
        return FArianePointerState();

    TSharedPtr<SWindow> Window = mStylusInputWindow.Pin();
    FVector2D packetPos = FVector2D(iPacket.X, iPacket.Y);

    //Fix wrong coordinates with Wintab, Epic should fix it in their code
#if PLATFORM_WINDOWS
    const UOdysseyStylusInputSettings* settings = GetDefault<UOdysseyStylusInputSettings>();
    FName selectedAPI = settings->StylusInputDriver;
    if (selectedAPI == "Wintab")
    {
        TSharedPtr<FGenericWindow> nativeWindow = Window->GetNativeWindow();
        void* osHandle = nativeWindow->GetOSWindowHandle();
        HWND hwnd = static_cast<HWND>(osHandle);
        RECT winRect;
        GetWindowRect(hwnd, &winRect);

        FVector2D slateTopLeft = Window->GetRectInScreen().GetTopLeft();

        FVector2D correction(slateTopLeft.X - winRect.left, slateTopLeft.Y - winRect.top);

        packetPos -= correction;
    }
#endif

    //Init our ArianePointer, having all the basic info to draw
    float scaleDPI = viewportWidget->GetCachedGeometry().GetAccumulatedLayoutTransform().GetScale();
    FVector2D positionInViewport = viewportWidget->GetCachedGeometry().AbsoluteToLocal(packetPos) * scaleDPI;
    positionInViewport += Window->GetRectInScreen().GetTopLeft();

    const UE::StylusInput::IStylusInputTabletContext* tabletContext = GetTabletContext(mStylusInputInstance, iPacket.TabletContextID);
    FArianePointerState arianePointerState;

#if PLATFORM_WINDOWS
    if (tabletContext)
    {
        UE::StylusInput::ETabletSupportedProperties capabilities = tabletContext->GetSupportedProperties();
        arianePointerState.ViewportX = EnumHasAnyFlags(capabilities, UE::StylusInput::ETabletSupportedProperties::X) ? positionInViewport.X : 0.f;
        arianePointerState.ViewportY = EnumHasAnyFlags(capabilities, UE::StylusInput::ETabletSupportedProperties::Y) ? positionInViewport.Y : 0.f;
        arianePointerState.Z = EnumHasAnyFlags(capabilities, UE::StylusInput::ETabletSupportedProperties::Z) ? iPacket.Z : 0.f;
        arianePointerState.Pressure = EnumHasAnyFlags(capabilities, UE::StylusInput::ETabletSupportedProperties::NormalPressure) ? iPacket.NormalPressure : 1.f;
        arianePointerState.Timer = EnumHasAnyFlags(capabilities, UE::StylusInput::ETabletSupportedProperties::TimerTick) ? iPacket.TimerTick : 1.f;
        arianePointerState.Altitude = EnumHasAnyFlags(capabilities, UE::StylusInput::ETabletSupportedProperties::AltitudeOrientation) ? iPacket.AltitudeOrientation : 1.f;
        arianePointerState.Azimuth = EnumHasAnyFlags(capabilities, UE::StylusInput::ETabletSupportedProperties::AzimuthOrientation) ? iPacket.AzimuthOrientation : 1.f;
        arianePointerState.Twist = EnumHasAnyFlags(capabilities, UE::StylusInput::ETabletSupportedProperties::TwistOrientation) ? iPacket.TwistOrientation : 1.f;
        //arianePointerState.mPoint.pitch = EnumHasAnyFlags(capabilities, UE::StylusInput::ETabletSupportedProperties::PitchRotation) ? iPacket.PitchRotation : 1.f;
        //arianePointerState.mPoint.roll = EnumHasAnyFlags(capabilities, UE::StylusInput::ETabletSupportedProperties::RollRotation) ? iPacket.RollRotation : 1.f;
        //arianePointerState.mPoint.yaw = EnumHasAnyFlags(capabilities, UE::StylusInput::ETabletSupportedProperties::YawRotation) ? iPacket.YawRotation : 1.f;
    }
#elif PLATFORM_MAC
    arianePointerState.ViewportX = positionInViewport.X;
    arianePointerState.ViewportY = positionInViewport.Y;
    arianePointerState.Z = iPacket.Z;
    arianePointerState.Pressure = iPacket.NormalPressure;
    arianePointerState.Timer = iPacket.TimerTick;
    arianePointerState.Altitude = iPacket.AltitudeOrientation;
    arianePointerState.Azimuth = iPacket.AzimuthOrientation;
    arianePointerState.Twist = iPacket.TwistOrientation;
#endif

    return arianePointerState;
}

void
UArianeEditorTool::SetSelectionDisplayVisible( bool bVisible )
{
    // All level viewports (the ones the Ariane mode is active in), so that Activate and Inactivate
    // work on the same context whatever the focused viewport
    for( FLevelEditorViewportClient* LevelViewportClient : GEditor->GetLevelViewportClients() )
    {
        // Selection too: without the outline, selected objects get tinted with the selection color
        LevelViewportClient->EngineShowFlags.SetSelection( bVisible );
        LevelViewportClient->EngineShowFlags.SetSelectionOutline( bVisible );
        LevelViewportClient->Invalidate();
    }

    GEditor->RedrawAllViewports();
}

bool
UArianeEditorTool::IsSelectionDisplayVisible() const
{
    for( FLevelEditorViewportClient* LevelViewportClient : GEditor->GetLevelViewportClients() )
    {
        if( LevelViewportClient->EngineShowFlags.Selection || LevelViewportClient->EngineShowFlags.SelectionOutline )
        {
            return true;
        }
    }

    return false;
}

FEditorViewportClient*
UArianeEditorTool::GetActiveViewportClient()
{
    // The level viewport the mode works in: the last one focused. Not GEditor->GetActiveViewport(): during a PIE
    // in the viewport, its client is the game one. Not GCurrentLevelEditingViewportClient: the Sequencer clears it
    // while capturing a thumbnail on save. Null when that viewport is closed
    return GLevelEditorModeTools().GetFocusedViewportClient();
}

// IHoverBehaviorTarget interface override
FInputRayHit
UArianeEditorTool::BeginHoverSequenceHitTest(const FInputDeviceRay& PressPos)
{
    FInputRayHit DummyHit;

    // No hover while the Sequencer plays: it swaps the drawings
    DummyHit.bHit = ( Editor->IsSequencerPlaying() == false );
    DummyHit.HitDepth = 1000000.0f;

    return DummyHit;
}

// IHoverBehaviorTarget interface override
void
UArianeEditorTool::OnBeginHover( const FInputDeviceRay& DevicePos )
{
    //FEditorViewportClient* ViewportClient = GetActiveViewportClient();
}

// IHoverBehaviorTarget interface override
bool
UArianeEditorTool::OnUpdateHover( const FInputDeviceRay& DevicePos )
{
    // The Sequencer swaps the drawings while it plays: stop hovering them
    bool bContinueHover = ( Editor->IsSequencerPlaying() == false );

    if( bContinueHover )
    {
        bIsFocused = true;

        FEditorViewportClient* ViewportClient = GetActiveViewportClient();

        if( ViewportClient )
        {
            FSceneViewFamilyContext ViewFamily( FSceneViewFamily::ConstructionValues( ViewportClient->Viewport
                                                                                    , ViewportClient->GetScene()
                                                                                    , ViewportClient->EngineShowFlags ) );
            // Note: View is not allocated, it will be destroyed by Unreal at the end of the scope
            FSceneView* View = ViewportClient->CalcSceneView( &ViewFamily );

            OnMouseHover( ViewportClient
                        , View
                        , FArianePointerState( DevicePos.ScreenPosition.X
                                             , DevicePos.ScreenPosition.Y ) );
        }
    }

    return bContinueHover;
}

// IHoverBehaviorTarget interface override
void
UArianeEditorTool::OnEndHover()
{
    //FEditorViewportClient* ViewportClient = GetActiveViewportClient();
}

// Implements IClickDragBehaviorTarget::CanBeginClickSequence
FInputRayHit
UArianeEditorTool::CanBeginClickDragSequence(const FInputDeviceRay& PressPos)
{
    FInputRayHit DummyHit;

    // No drag while the Sequencer plays: it swaps the drawings
    DummyHit.bHit = ( Editor->IsSequencerPlaying() == false );
    DummyHit.HitDepth = 1000000.0f;

    // On mémorise quel bouton commence le drag
    if ( FSlateApplication::Get().GetPressedMouseButtons().Contains(EKeys::LeftMouseButton))
    {
        PressedKey = EKeys::LeftMouseButton;
    }

    if ( FSlateApplication::Get().GetPressedMouseButtons().Contains(EKeys::MiddleMouseButton))
    {
        PressedKey = EKeys::MiddleMouseButton;
    }

    if (FSlateApplication::Get().GetPressedMouseButtons().Contains(EKeys::RightMouseButton))
    {
        PressedKey = EKeys::RightMouseButton;
    }

    return DummyHit;
}

FPlane
UArianeEditorTool::GetDrawingPlane( FEditorViewportClient* ViewportClient
                                  , FVector* OutPlaneWorldPosition )
{
    UArianeLayerVector* VectorLayer = Editor->GetCurrentVectorLayer();

    if( VectorLayer )
    {
        FTransform CoordSystemTransform;
        FVector LayerWorldPosition = VectorLayer->GetComponentLocation();
        float DrawingDistanceToPlane = Editor->GetDrawingDistanceToPlane();
        // the tools context camera state (GetCurrentViewState) is stale until the user interacts with the viewport,
        // the scene view is always up to date
        FSceneViewFamilyContext ViewFamily( FSceneViewFamily::ConstructionValues( ViewportClient->Viewport
                                                                                , ViewportClient->GetScene()
                                                                                , ViewportClient->EngineShowFlags ) );
        // Note: View is not allocated, it will be destroyed by Unreal at the end of the scope
        FSceneView* View = ViewportClient->CalcSceneView( &ViewFamily );

        FVector CameraLocation = View->ViewMatrices.GetViewOrigin();
        FVector CameraDirection = View->GetViewDirection();
        FVector PlaneWorldDirection = FVector( 0.0f, 0.0f, 0.0f );
        FVector PlaneWorldPosition = FVector( 0.0f, 0.0f, 0.0f );

        switch ( Editor->GetDrawingCoordinateSystem() )
        {
            case EArianeDrawingCoordinateSystem::World :
                CoordSystemTransform = FTransform( FQuat(), VectorLayer->GetComponentLocation(), FVector::One() );
            break;

            case EArianeDrawingCoordinateSystem::Layer :
                CoordSystemTransform = VectorLayer->GetComponentTransform();
            break;

            case EArianeDrawingCoordinateSystem::CommonGroup :
                CoordSystemTransform = FTransform::Identity;
            break;

            case EArianeDrawingCoordinateSystem::Object :
            {
                const TArray<FArianeObject*>& SelectedObjects = VectorLayer->GetDrawing()->GetSelectedObjects();

                if( SelectedObjects.Num() == 1 )
                {
                    FArianeObject* SelectedObject = SelectedObjects[0];
                    const FTransform& SelectedObjectTransform = SelectedObject->GetTransform();

                    CoordSystemTransform = FTransform( SelectedObjectTransform.GetRotation()
                                                     , VectorLayer->GetComponentLocation()
                                                     , FVector::One() );
                }
            }
            break;

            default :
            break;
        }

        switch ( Editor->GetDrawingOrientation() )
        {
            case EArianeDrawingOrientation::XY :
                PlaneWorldDirection = CoordSystemTransform.TransformVector( FVector( 0.0f, 0.0f, 1.0f ) );
            break;

            case EArianeDrawingOrientation::YZ :
                PlaneWorldDirection = CoordSystemTransform.TransformVector( FVector( 1.0f, 0.0f, 0.0f ) );
            break;

            case EArianeDrawingOrientation::ZX :
                PlaneWorldDirection = CoordSystemTransform.TransformVector( FVector( 0.0f, 1.0f, 0.0f ) );

            break;

            default : // View
                PlaneWorldDirection = CameraDirection;
            break;
        }

        switch ( Editor->GetDrawingOrigin() )
        {
            case EArianeDrawingOrigin::Layer :
                PlaneWorldPosition = LayerWorldPosition;
            break;

            case EArianeDrawingOrigin::View :
                PlaneWorldPosition = CameraLocation;
            break;

            case EArianeDrawingOrigin::Surface :
            break;

            default :
            break;
        }

        if( OutPlaneWorldPosition )
        {
            *OutPlaneWorldPosition = PlaneWorldPosition + ( DrawingDistanceToPlane * PlaneWorldDirection );
        }

        return FPlane( PlaneWorldPosition  + ( DrawingDistanceToPlane * PlaneWorldDirection ), PlaneWorldDirection );
    }

    return FPlane();
}

// Helper function
UArianeLayer*
UArianeEditorTool::GetCurrentLayer()
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();
    UArianeLayerStack* LayerStack = Painting3DComponent ? Painting3DComponent->GetLayerStack()
                                                        : nullptr;
    UArianeLayer* CurrentLayer = LayerStack ? LayerStack->GetCurrentLayer()
                                            : nullptr;

    return CurrentLayer;
}

bool
UArianeEditorTool::CanDraw()
{
    UArianeLayer* CurrentLayer = GetCurrentLayer();

    return ( CurrentLayer && ( CurrentLayer->IsLocked( true ) == false ) ) ? true
                                                                           : false;
};

// Implements IClickDragBehaviorTarget::OnClickPress
void
UArianeEditorTool::OnClickPress( const FInputDeviceRay& PressPos )
{
    StartStylusInputRecord(PressedKey);

    if (bIsRecordingStylus)
    {
        ReadStylusInput();
    }
    else
    {
        FEditorViewportClient* ViewportClient = GetActiveViewportClient();

        // Null when the focused viewport was closed, or before any viewport got the focus: no view to work in
        if( ViewportClient )
        {
            FSceneViewFamilyContext ViewFamily( FSceneViewFamily::ConstructionValues( ViewportClient->Viewport
                                                                                    , ViewportClient->GetScene()
                                                                                    , ViewportClient->EngineShowFlags ) );
            // Note: View is not allocated, it will be destroyed by Unreal at the end of the scope
            FSceneView* View = ViewportClient->CalcSceneView( &ViewFamily );
            FArianePointerState Pointerstate = FArianePointerState( PressPos.ScreenPosition.X
                                                                  , PressPos.ScreenPosition.Y );

            if (CanDraw())
                HandleMouseDown( ViewportClient
                               , View
                               , PressedKey
                               , Pointerstate);
        }
    }
}

// Implements IClickDragBehaviorTarget::OnClickDrag
void
UArianeEditorTool::OnClickDrag( const FInputDeviceRay& DragPos )
{
    if (bIsRecordingStylus)
    {
        ReadStylusInput();
    }
    else
    {
        FEditorViewportClient* ViewportClient = GetActiveViewportClient();

        // Null when the focused viewport was closed, or before any viewport got the focus: no view to work in
        if( ViewportClient )
        {
            FSceneViewFamilyContext ViewFamily( FSceneViewFamily::ConstructionValues( ViewportClient->Viewport
                                                                                    , ViewportClient->GetScene()
                                                                                    , ViewportClient->EngineShowFlags ) );
            // Note: View is not allocated, it will be destroyed by Unreal at the end of the scope
            FSceneView* View = ViewportClient->CalcSceneView( &ViewFamily );
            FArianePointerState Pointerstate = FArianePointerState( DragPos.ScreenPosition.X
                                                                  , DragPos.ScreenPosition.Y);

            if (CanDraw())
                HandleMouseDrag( ViewportClient
                               , View
                               , PressedKey
                               , Pointerstate );
        }
    }
}

// Implements IClickDragBehaviorTarget::OnClickRelease
void
UArianeEditorTool::OnClickRelease(const FInputDeviceRay& ReleasePos)
{
    if (bIsRecordingStylus)
    {
        ReadStylusInput(eStylusEventFence::kStylusUp);
    }
    else
    {
        FEditorViewportClient* ViewportClient = GetActiveViewportClient();

        // Null when the focused viewport was closed, or before any viewport got the focus: no view to work in
        if( ViewportClient )
        {
            FSceneViewFamilyContext ViewFamily( FSceneViewFamily::ConstructionValues( ViewportClient->Viewport
                                                                                    , ViewportClient->GetScene()
                                                                                    , ViewportClient->EngineShowFlags ) );
            // Note: View is not allocated, it will be destroyed by Unreal at the end of the scope
            FSceneView* View = ViewportClient->CalcSceneView( &ViewFamily );
            FArianePointerState Pointerstate = FArianePointerState( ReleasePos.ScreenPosition.X
                                                                  , ReleasePos.ScreenPosition.Y );

            if (CanDraw())
                HandleMouseUp( ViewportClient
                             , View
                             , PressedKey
                             , Pointerstate);
        }
    }
}

FVector2D
UArianeEditorTool::WorldToPlane( const FVector& WorldPosition, const FPlane& ProjectionPlane )
{
    FVector ProjectionPlaneOrigin = ProjectionPlane.GetOrigin();
    // find the angle between the Z axis and the plane's normal vector in order to find the rotation matrix.
    // we will then use it to convert 3D points coordinates in a 2D coordinate system (with Z = 0).
    FQuat WorldToPlaneRotationQuat = FQuat::FindBetweenNormals( ProjectionPlane.GetNormal(), FVector::UpVector );

    return FVector2D( WorldToPlaneRotationQuat * ( WorldPosition - ProjectionPlaneOrigin ) );
}

// static
bool
UArianeEditorTool::WorldToHUD( FEditorViewportClient* ViewportClient
                             , FSceneView* View
                             , const FVector& WorldPosition
                             , FVector2D& OutHUDPosition )
{
    FVector2D ScreenPosition;
    float Dot = ( WorldPosition - ViewportClient->GetViewLocation() ).Dot( View->GetViewDirection() );

    if( Dot > 0.0f ) // in front of the camera
    {
        if( WorldToPixel( View, WorldPosition, ScreenPosition ) )
        {
            OutHUDPosition = ScreenToHUD ( ViewportClient, ScreenPosition );

            return true;
        }
    }

    return false;
}

// static
bool
UArianeEditorTool::WorldToPixel( FSceneView* View, const FVector& WorldPosition, FVector2D& OutScreenPosition )
{
    return View->WorldToPixel( WorldPosition, OutScreenPosition );
}

// FSceneView::DeprojectFVector2D truncates the screen position to whole pixels,
// which loses the sub-pixel precision of DPI-scaled and stylus input.
// static
void
UArianeEditorTool::DeprojectViewportPosition( const FSceneView* View
                                            , const FVector2D& ViewportPosition
                                            , FVector& OutRayOrigin
                                            , FVector& OutRayDirection )
{
    const FIntRect& ViewRect = View->UnscaledViewRect;
    const double NormalizedX = ( ViewportPosition.X - ViewRect.Min.X ) / ViewRect.Width();
    const double NormalizedY = ( ViewportPosition.Y - ViewRect.Min.Y ) / ViewRect.Height();
    const double ScreenSpaceX = ( NormalizedX - 0.5 ) * 2.0;
    const double ScreenSpaceY = ( ( 1.0 - NormalizedY ) - 0.5 ) * 2.0;
    const FMatrix& ClipToWorld = View->ViewMatrices.GetInvViewProjectionMatrix();
    // same near (z=1) and direction (z=0.01) points as the engine
    const FVector4 RayStart = ClipToWorld.TransformFVector4( FVector4( ScreenSpaceX, ScreenSpaceY, 1.0, 1.0 ) );
    const FVector4 RayEnd = ClipToWorld.TransformFVector4( FVector4( ScreenSpaceX, ScreenSpaceY, 0.01, 1.0 ) );

    OutRayOrigin = FVector( RayStart ) / RayStart.W;
    OutRayDirection = ( FVector( RayEnd ) / RayEnd.W - OutRayOrigin ).GetSafeNormal();
}

// static
bool
UArianeEditorTool::WorldToScreen( FSceneView* View, const FVector& WorldPosition, FVector2D& OutScreenPosition )
{
    return WorldToPixel( View, WorldPosition, OutScreenPosition );
}

// static
FVector
UArianeEditorTool::ScreenToWorld( const FSceneView* View
                                , const FVector2D& ScreenPosition
                                , double Depth )
{
    const FVector ViewOrigin = FVector( View->ViewMatrices.GetViewOrigin() );
    const FVector ViewDirection = View->GetViewDirection();
    FVector RayOrigin, RayDirection;

    DeprojectViewportPosition( View, ScreenPosition, RayOrigin, RayDirection );

    // the ray starts on the near plane in perspective: its own depth is not 0
    double RayOriginDepth = FVector::DotProduct( RayOrigin - ViewOrigin, ViewDirection );

    // along the ray until the depth is reached. In orthographic RayDirection == ViewDirection
    return RayOrigin + RayDirection * ( ( Depth - RayOriginDepth ) / FVector::DotProduct( RayDirection, ViewDirection ) );
}

// static
FVector2D
UArianeEditorTool::ScreenToHUD( FEditorViewportClient* ViewportClient, const FVector2D& ScreenPosition )
{
    float DPIScale = ViewportClient->GetDPIScale();
    double X = ScreenPosition.X / DPIScale;
    double Y = ScreenPosition.Y / DPIScale;

    return FVector2D( X, Y );
}

void
UArianeEditorTool::OnTerminateDragSequence()
{
    // The engine calls this instead of OnClickRelease when it ends the capture itself (tool shortcut, focus loss, PIE):
    // the gesture is ended like a release at the last known position, so that the tool closes its transaction
    // In stylus mode, the up is only due if the stylus down was handled
    bool bIsGestureDown = ( bIsRecordingStylus == false ) || bIsStylusDown;
    FEditorViewportClient* ViewportClient = GetActiveViewportClient();

    // Null when the focused viewport was closed, or before any viewport got the focus: no view to end the gesture in
    if( bIsGestureDown && CanDraw() && ViewportClient )
    {
        FSceneViewFamilyContext ViewFamily( FSceneViewFamily::ConstructionValues( ViewportClient->Viewport
                                                                                , ViewportClient->GetScene()
                                                                                , ViewportClient->EngineShowFlags ) );
        // Note: View is not allocated, it will be destroyed by Unreal at the end of the scope
        FSceneView* View = ViewportClient->CalcSceneView( &ViewFamily );

        HandleMouseUp( ViewportClient, View, PressedKey, LastPointerState );
    }

    // After HandleMouseUp, which reads PressedKey: StopStylusInputRecord clears it
    bIsStylusDown = false;
    mEventsConsumedSinceLastUp = 0;
    StopStylusInputRecord();
}

// Segment Picking
UArianeEditorTool::FSegmentQuadTree::~FSegmentQuadTree()
{
    for( int i = 0 ; i < 4; i++ )
    {
        if( Children[i] )
        {
            delete Children[i];
        }
    }
}

UArianeEditorTool::FSegmentQuadTree::FSegmentQuadTree( const FBox2D& InHUDRect
                                                     , uint32 MaxSegmentsPerQuad
                                                     , TArray<FSegmentQuadTreeEntry>& InSegmentQuadTreeEntries
                                                     , uint32 Depth
                                                     , uint32 MaxDepth )
    : Children { nullptr, nullptr, nullptr, nullptr }
    , ScreenRect( InHUDRect )
{
    Build( MaxSegmentsPerQuad, InSegmentQuadTreeEntries, Depth, MaxDepth );
}

void
UArianeEditorTool::FSegmentQuadTree::Build( uint32 MaxSegmentsPerQuad
                                          , TArray<FSegmentQuadTreeEntry>& ParentSegmentQuadTreeEntries
                                          , uint32 Depth
                                          , uint32 MaxDepth )
{
    SegmentQuadTreeEntries.Reserve( ParentSegmentQuadTreeEntries.Num() );

    for( int i = 0; i < ParentSegmentQuadTreeEntries.Num(); i++ )
    {
        FVector2D SegmentScreenRectMin = ParentSegmentQuadTreeEntries[i].ScreenRect.Min;
        FVector2D SegmentScreenRectMax = ParentSegmentQuadTreeEntries[i].ScreenRect.Max;
        FBox2D SegmentScreenRect = FBox2D( SegmentScreenRectMin, SegmentScreenRectMax );

        if( ScreenRect.Intersect( SegmentScreenRect ) )
        {
            SegmentQuadTreeEntries.Add( ParentSegmentQuadTreeEntries[i] );
        }
    }

    if( ( SegmentQuadTreeEntries.Num() > (int32) MaxSegmentsPerQuad ) && ( Depth < MaxDepth ) )
    {
        double MinX =   ScreenRect.Min.X;
        double MinY =   ScreenRect.Min.Y;
        double MaxX =   ScreenRect.Max.X;
        double MaxY =   ScreenRect.Max.Y;
        double AvgX = ( ScreenRect.Min.X + ScreenRect.Max.X ) * 0.5f;
        double AvgY = ( ScreenRect.Min.Y + ScreenRect.Max.Y ) * 0.5f;

        FBox2D ChildRects[4] = { FBox2D( FVector2D( MinX, MinY ), FVector2D( AvgX, AvgY ) )
                               , FBox2D( FVector2D( AvgX, MinY ), FVector2D( MaxX, AvgY ) )
                               , FBox2D( FVector2D( AvgX, AvgY ), FVector2D( MaxX, MaxY ) )
                               , FBox2D( FVector2D( MinX, AvgY ), FVector2D( AvgX, MaxY ) ) };

        // An entry goes down only into the child that contains it entirely, otherwise it stays here:
        // copying it into every overlapped child down to MaxDepth blows up memory for long segments
        TArray<FSegmentQuadTreeEntry> ChildEntries[4];
        TArray<FSegmentQuadTreeEntry> StraddlingEntries;

        for( const FSegmentQuadTreeEntry& Entry : SegmentQuadTreeEntries )
        {
            int32 ChildIndex = INDEX_NONE;

            for( int32 It = 0; It < 4; It++ )
            {
                if( ChildRects[It].IsInside( Entry.ScreenRect ) )
                {
                    ChildIndex = It;
                    break;
                }
            }

            if( ChildIndex == INDEX_NONE )
            {
                StraddlingEntries.Add( Entry );
            }
            else
            {
                ChildEntries[ChildIndex].Add( Entry );
            }
        }

        for( int32 It = 0; It < 4; It++ )
        {
            Children[It] = new FSegmentQuadTree( ChildRects[It]
                                               , MaxSegmentsPerQuad
                                               , ChildEntries[It]
                                               , Depth + 1
                                               , MaxDepth );
        }

        SegmentQuadTreeEntries = MoveTemp( StraddlingEntries );
    }
}

void
UArianeEditorTool::FSegmentQuadTree::PickSegmentsInRect( FSceneView* View
                                                       , const FBox2D& ScreenPickingRect
                                                       , TArray<FArianeSegment*>& OutPickedSegments )
{
    FVector2D ScreenPickingRectCorners[4] = { FVector2D( ScreenPickingRect.Min.X, ScreenPickingRect.Min.Y )
                                            , FVector2D( ScreenPickingRect.Min.X, ScreenPickingRect.Max.Y )
                                            , FVector2D( ScreenPickingRect.Max.X, ScreenPickingRect.Max.Y )
                                            , FVector2D( ScreenPickingRect.Max.X, ScreenPickingRect.Min.Y ) };

    if( ScreenRect.Intersect( ScreenPickingRect ) )
    {
        for( int i = 0; i < SegmentQuadTreeEntries.Num(); i++ )
        {
            FSegmentQuadTreeEntry& SegmentQuadTreeEntry = SegmentQuadTreeEntries[i];
            const FBox2D& SegmentScreenRect = SegmentQuadTreeEntry.ScreenRect;
            FArianeObject* Owner = SegmentQuadTreeEntry.Segment->GetOwner();
            const FTransform& OwnerTransform = Owner->GetTransform();

            if( SegmentScreenRect.Intersect( ScreenPickingRect ) )
            {
                for( const FArianeSegment::FFraction& Fraction : SegmentQuadTreeEntry.Segment->GetFractions() )
                {
                    FVector P0WorldPoition = OwnerTransform.TransformPosition( Fraction.Steps[0]->Point->GetPosition() );
                    FVector P1WorldPoition = OwnerTransform.TransformPosition( Fraction.Steps[1]->Point->GetPosition() );
                    FVector2D P0ScreenPosition;
                    FVector2D P1ScreenPosition;

                    if( WorldToScreen( View, P0WorldPoition, P0ScreenPosition )
                     && WorldToScreen( View, P1WorldPoition, P1ScreenPosition ) )
                    {
                        if(  ScreenPickingRect.IsInside( P0ScreenPosition )
                          || ScreenPickingRect.IsInside( P1ScreenPosition )
                          || FArianeCore::IntersectSegment( ScreenPickingRectCorners[0]
                                                          , ScreenPickingRectCorners[1]
                                                          , P0ScreenPosition
                                                          , P1ScreenPosition
                                                          , nullptr
                                                          , nullptr )
                          || FArianeCore::IntersectSegment( ScreenPickingRectCorners[1]
                                                          , ScreenPickingRectCorners[2]
                                                          , P0ScreenPosition
                                                          , P1ScreenPosition
                                                          , nullptr
                                                          , nullptr )
                          || FArianeCore::IntersectSegment( ScreenPickingRectCorners[2]
                                                          , ScreenPickingRectCorners[3]
                                                          , P0ScreenPosition
                                                          , P1ScreenPosition
                                                          , nullptr
                                                          , nullptr )
                          || FArianeCore::IntersectSegment( ScreenPickingRectCorners[3]
                                                          , ScreenPickingRectCorners[0]
                                                          , P0ScreenPosition
                                                          , P1ScreenPosition
                                                          , nullptr
                                                          , nullptr ) )
                        {
                            OutPickedSegments.AddUnique( SegmentQuadTreeEntries[i].Segment );

                            break;
                        }
                    }
                }
            }
        }

        if( Children[0] )
        {
            for( int i = 0; i < 4; i++ )
            {
                Children[i]->PickSegmentsInRect( View, ScreenPickingRect, OutPickedSegments );
            }
        }
    }
}

void
UArianeEditorTool::FSegmentQuadTree::PickSegments( FEditorViewportClient* ViewportClient
                                                 , FSceneView* View
                                                 , const FVector2D& ScreenMousePosition
                                                 , double SelectionRadius
                                                 , TArray<FArianeSegment*>& OutPickedSegments )
{
    FBox2D LargeBBox = FBox2D( FVector2D( ScreenRect.Min.X - SelectionRadius
                                        , ScreenRect.Min.Y - SelectionRadius )
                             , FVector2D( ScreenRect.Max.X + SelectionRadius
                                        , ScreenRect.Max.Y + SelectionRadius ) );

    if( LargeBBox.IsInside( ScreenMousePosition ) )
    {
        for( int i = 0; i < SegmentQuadTreeEntries.Num(); i++ )
        {
            FSegmentQuadTreeEntry& SegmentQuadTreeEntry = SegmentQuadTreeEntries[i];
            FBox2D LargeSegmentBBox = FBox2D ( SegmentQuadTreeEntry.ScreenRect.Min - SelectionRadius
                                             , SegmentQuadTreeEntry.ScreenRect.Max + SelectionRadius );
            FArianeObject* Owner = SegmentQuadTreeEntry.Segment->GetOwner();
            const FTransform& OwnerTransform = Owner->GetTransform();

            if( LargeSegmentBBox.IsInside( ScreenMousePosition ) )
            {
                for( const FArianeSegment::FFraction& Fraction : SegmentQuadTreeEntry.Segment->GetFractions() )
                {
                    FVector P0WorldPoition = OwnerTransform.TransformPosition( Fraction.Steps[0]->Point->GetPosition() );
                    FVector P1WorldPoition = OwnerTransform.TransformPosition( Fraction.Steps[1]->Point->GetPosition() );
                    FVector2D P0ScreenPosition;
                    FVector2D P1ScreenPosition;

                    if( WorldToScreen( View, P0WorldPoition, P0ScreenPosition )
                     && WorldToScreen( View, P1WorldPoition, P1ScreenPosition ) )
                    {
                        double Distance;

                        FArianeCore::DistanceToSegmentConstrained( ScreenMousePosition
                                                                 , P0ScreenPosition
                                                                 , P1ScreenPosition
                                                                 , Distance );

                        if( Distance <= SelectionRadius )
                        {
                            OutPickedSegments.AddUnique( SegmentQuadTreeEntries[i].Segment );

                            break; // break the for-loop
                        }
                    }
                }
            }
        }

        if( Children[0] )
        {
            for( int i = 0; i < 4; i++ )
            {
                Children[i]->PickSegments( ViewportClient, View, ScreenMousePosition, SelectionRadius, OutPickedSegments );
            }
        }
    }
}

//static
void
UArianeEditorTool::MapPathSegments( FEditorViewportClient* ViewportClient
                                  , FSceneView* View
                                  , FArianePath* Path
                                  , const FBox2D& Rect
                                  , TArray<FSegmentQuadTreeEntry>& OutSegmentQuadTreeEntries )
{
    const FTransform& PathTransform = Path->GetTransform();
    UArianeDrawing* Image = Path->GetDrawing();

    for( FArianeSegment* Segment : Path->GetSegments() )
    {
        const FBox& SegmentBox = Segment->GetBoundingBox();
        FVector Corners[8] = { FVector( SegmentBox.Min.X, SegmentBox.Min.Y, SegmentBox.Min.Z )
                             , FVector( SegmentBox.Min.X, SegmentBox.Min.Y, SegmentBox.Max.Z )
                             , FVector( SegmentBox.Min.X, SegmentBox.Max.Y, SegmentBox.Min.Z )
                             , FVector( SegmentBox.Min.X, SegmentBox.Max.Y, SegmentBox.Max.Z )
                             , FVector( SegmentBox.Max.X, SegmentBox.Min.Y, SegmentBox.Min.Z )
                             , FVector( SegmentBox.Max.X, SegmentBox.Min.Y, SegmentBox.Max.Z )
                             , FVector( SegmentBox.Max.X, SegmentBox.Max.Y, SegmentBox.Min.Z )
                             , FVector( SegmentBox.Max.X, SegmentBox.Max.Y, SegmentBox.Max.Z ) };
        FVector2D ScreenCorners[8];
        bool bImport = true;

        for( int i = 0; i < 8; i++ )
        {
            FVector WorldCornerPosition = PathTransform.TransformPosition( Corners[i] );

            if( WorldToScreen( View, WorldCornerPosition, ScreenCorners[i] ) == false )
            {
                bImport = false;
            }
        }

        if( bImport )
        {
            double XMin = ScreenCorners[0].X
                 , YMin = ScreenCorners[0].Y
                 , XMax = ScreenCorners[0].X
                 , YMax = ScreenCorners[0].Y;

            for( int i = 1; i < 8; i++ )
            {
                XMin = FMath::Min( ScreenCorners[i].X, XMin );
                YMin = FMath::Min( ScreenCorners[i].Y, YMin );
                XMax = FMath::Max( ScreenCorners[i].X, XMax );
                YMax = FMath::Max( ScreenCorners[i].Y, YMax );
            }

            //FVector LocalVertexPosition = Vertex->GetPosition();
            //FVector WorldVertexPosition = PathTransform.TransformPosition( Vertex->GetPosition() );
            //FVector2D HUDVertexPosition;

            FBox2D SegmentRect = FBox2D( FVector2D( XMin, YMin ), FVector2D( XMax, YMax ) );

            if( Rect.Intersect( SegmentRect ) )
            {
                OutSegmentQuadTreeEntries.Emplace( Segment, SegmentRect );
            }
        }
    }
}

//static
void
UArianeEditorTool::MapSegments( FEditorViewportClient* ViewportClient
                              , FSceneView* View
                              , FArianeObject* Object
                              , const FBox2D& Rect
                              , TArray<FSegmentQuadTreeEntry>& OutSegmentQuadTreeEntries )
{
    if( Object->GetClass() == FArianePath::StaticClass() )
    {
        FArianePath* Path = static_cast<FArianePath*>( Object );

        MapPathSegments( ViewportClient, View, Path, Rect, OutSegmentQuadTreeEntries );
    }
}

void
UArianeEditorTool::MakeSegmentQuadTree( FEditorViewportClient* ViewportClient
                                      , FSceneView* View
                                      , TArray<FArianeObject*> MappedTrees
                                      , bool bFocusedObjectsOnly )
{
    FBox2D ScreenRect = FBox2D( FVector2D::Zero()
                              , FVector2D( ViewportClient->Viewport->GetSizeXY().X
                                         , ViewportClient->Viewport->GetSizeXY().Y ) );
    TArray<FSegmentQuadTreeEntry> SegmentQuadTreeEntries;

    for( FArianeObject* MappedTree : MappedTrees )
    {
        SegmentQuadTreeEntries.Reserve( 200 );

        FArianeObject::Traverse( MappedTree
                               , FArianeObject::ETraversalPolicy::AllChildren
                               , [ ViewportClient
                                 , View
                                 , &ScreenRect
                                 , &SegmentQuadTreeEntries ]( FArianeObject* Object ) -> FArianeObject::ETraversalReturnValue
        {
            if( /*( iFocusedObjectsOnly == false ) || scene->GetCell()->ObjectHasFocus( object, traverseFlags )*/1 )
            {
                MapSegments( ViewportClient, View, Object, ScreenRect, SegmentQuadTreeEntries );

                return FArianeObject::ETraversalReturnValue::Continue;
            }
        } );
    }

    // Built even with no tree: an empty tree never keeps the previous segments
    if( SegmentQuadTree )
    {
        delete SegmentQuadTree;
    }

    SegmentQuadTree = new FSegmentQuadTree( ScreenRect, 100, SegmentQuadTreeEntries, 0, 8 );
}

// Point Picking
UArianeEditorTool::FPointQuadTree::~FPointQuadTree()
{
    for( int i = 0 ; i < 4; i++ )
    {
        if( Children[i] )
        {
            delete Children[i];
        }
    }
}

UArianeEditorTool::FPointQuadTree::FPointQuadTree( const FIntRect& InRect
                                                 , uint32 MaxPointsPerQuad
                                                 , TArray<FPointQuadTreeEntry>& PointQuadTreeEntries
                                                 , uint32 Depth
                                                 , uint32 MaxDepth )
    : Children { nullptr, nullptr, nullptr, nullptr }
    , Rect( InRect )
{
    Build( MaxPointsPerQuad, PointQuadTreeEntries, Depth, MaxDepth );
}

void
UArianeEditorTool::FPointQuadTree::Build( uint32 MaxPointsPerQuad
                                        , TArray<FPointQuadTreeEntry>& ParentPointQuadTreeEntries
                                        , uint32 Depth
                                        , uint32 MaxDepth )
{
    PointQuadTreeEntries.Reserve( ParentPointQuadTreeEntries.Num() );

    for( int i = 0; i < ParentPointQuadTreeEntries.Num(); i++ )
    {
        if( Rect.Contains( FIntPoint( ParentPointQuadTreeEntries[i].ScreenPosition.X
                                    , ParentPointQuadTreeEntries[i].ScreenPosition.Y ) ) )
        {
            PointQuadTreeEntries.Add( ParentPointQuadTreeEntries[i] );
        }
    }

    if( ( PointQuadTreeEntries.Num() > (int32) MaxPointsPerQuad ) && ( Depth < MaxDepth ) )
    {
        double MinX =   Rect.Min.X;
        double MinY =   Rect.Min.Y;
        double MaxX =   Rect.Max.X;
        double MaxY =   Rect.Max.Y;
        double AvgX = ( Rect.Min.X + Rect.Max.X ) * 0.5f;
        double AvgY = ( Rect.Min.Y + Rect.Max.Y ) * 0.5f;

        Children[0] = new FPointQuadTree( FIntRect( MinX, MinY, AvgX, AvgY ), MaxPointsPerQuad, PointQuadTreeEntries, Depth + 1, MaxDepth );
        Children[1] = new FPointQuadTree( FIntRect( AvgX, MinY, MaxX, AvgY ), MaxPointsPerQuad, PointQuadTreeEntries, Depth + 1, MaxDepth );
        Children[2] = new FPointQuadTree( FIntRect( AvgX, AvgY, MaxX, MaxY ), MaxPointsPerQuad, PointQuadTreeEntries, Depth + 1, MaxDepth );
        Children[3] = new FPointQuadTree( FIntRect( MinX, AvgY, AvgX, MaxY ), MaxPointsPerQuad, PointQuadTreeEntries, Depth + 1, MaxDepth );

        PointQuadTreeEntries.Empty();
    }
}

void
UArianeEditorTool::FPointQuadTree::PickPoints( const FVector2D& HUDPosition
                                             , double SelectionRadius
                                             , TArray<FArianePoint*>& OutPickedPoints )
{
   FIntRect LargeRect = FIntRect( Rect.Min.X - SelectionRadius
                                , Rect.Min.Y - SelectionRadius
                                , Rect.Max.X + SelectionRadius
                                , Rect.Max.Y + SelectionRadius );

    if( LargeRect.Contains( FIntPoint( HUDPosition.X, HUDPosition.Y ) ) )
    {
        if( Children[0] == nullptr )
        {
            for( int i = 0; i < PointQuadTreeEntries.Num(); i++ )
            {
                FVector2D Dif = FVector2D( PointQuadTreeEntries[i].ScreenPosition.X - HUDPosition.X
                                         , PointQuadTreeEntries[i].ScreenPosition.Y - HUDPosition.Y );

                if( Dif.Length() <= SelectionRadius )
                {
                    OutPickedPoints.Add( PointQuadTreeEntries[i].Point );
                }
            }
        }
        else
        {
            for( int i = 0; i < 4; i++ )
            {
                Children[i]->PickPoints( HUDPosition, SelectionRadius, OutPickedPoints );
            }
        }
    }
}

//static
void
UArianeEditorTool::MapPath( FEditorViewportClient* ViewportClient
                          , FSceneView* View
                          , FArianePath* Path
                          , const FIntRect& Rect
                          , TArray<FPointQuadTreeEntry>& OutPointQuadTreeEntries )
{
    const FTransform& PathTransform = Path->GetTransform();
    UArianeDrawing* Image = Path->GetDrawing();

    for( FArianeVertex* Vertex : Path->GetVertices() )
    {
        FVector LocalVertexPosition = Vertex->GetPosition();
        FVector WorldVertexPosition = PathTransform.TransformPosition( Vertex->GetPosition() );
        FVector2D ScreenVertexPosition;

        if( WorldToScreen( View, WorldVertexPosition, ScreenVertexPosition ) )
        {
            if( Rect.Contains( FIntPoint( ScreenVertexPosition.X, ScreenVertexPosition.Y ) ) )
            {
                OutPointQuadTreeEntries.Emplace( Vertex, ScreenVertexPosition );
            }
        }
    }
}

//static
void
UArianeEditorTool::MapPoints( FEditorViewportClient* ViewportClient
                            , FSceneView* View
                            , FArianeObject* Object
                            , const FIntRect& Rect
                            , TArray<FPointQuadTreeEntry>& OutPointQuadTreeEntries )
{
    if( Object->HasBaseClass( FArianePath::StaticClass() ) )
    {
        FArianePath* Path = static_cast<FArianePath*>( Object );

        MapPath( ViewportClient, View, Path, Rect, OutPointQuadTreeEntries );
    }
}

void
UArianeEditorTool::MakePointQuadTree( FEditorViewportClient* ViewportClient
                                    , FSceneView* View
                                    , TArray<FArianeObject*> MappedTrees
                                    , bool bFocusedObjectsOnly )
{
    FIntRect ScreenRect = FIntRect( 0, 0, ViewportClient->Viewport->GetSizeXY().X, ViewportClient->Viewport->GetSizeXY().Y );
    TArray<FPointQuadTreeEntry> PointQuadTreeEntries;

    for( FArianeObject* MappedTree : MappedTrees )
    {
        PointQuadTreeEntries.Reserve( 200 );

        FArianeObject::Traverse( MappedTree
                               , FArianeObject::ETraversalPolicy::AllChildren
                                , [ ViewportClient
                                  , View
                                  , &ScreenRect
                                  , &PointQuadTreeEntries ]( FArianeObject* Object ) -> FArianeObject::ETraversalReturnValue
        {
            if( /*( iFocusedObjectsOnly == false ) || scene->GetCell()->ObjectHasFocus( object, traverseFlags )*/1 )
            {
                MapPoints( ViewportClient, View, Object, ScreenRect, PointQuadTreeEntries );

                return FArianeObject::ETraversalReturnValue::Continue;
            }
        } );
    }

    // Built even with no tree: an empty tree never keeps the previous points
    if( PointQuadTree )
    {
        delete PointQuadTree;
    }

    PointQuadTree = new FPointQuadTree( ScreenRect, 100, PointQuadTreeEntries, 0, 8 );
}

bool
UArianeEditorTool::PickPathPoints( FEditorViewportClient* ViewportClient
                                 , FSceneView* View
                                 , FArianePath* Path
                                 , const FVector2D& ScreenPosition
                                 , double PickingRadius
                                 , TArray<FArianeVertex*>& OutPickedVertices
                                 , TArray<FArianeHandleSegment*>& OutPickedHandles
                                 , const FPickingFlags& PickingFlags )
{
    const FTransform& PathTransform = Path->GetTransform();
    bool bAnythingPicked = false;
    UArianeDrawing* Image = Path->GetDrawing();

    // Pick segment handles
    if( PickingFlags.PathSegmentHandle )
    {
        for( const FArianeSegmentID& SegmentID : Path->GetSegments() )
        {
            FArianeSegment* Segment = const_cast<FArianeSegmentID&>(SegmentID).GetSegment( Image );

            if( Segment->GetClass() == FArianeSegmentCubic::StaticClass() )
            {
                FArianeSegmentCubic* CubicSegment = static_cast<FArianeSegmentCubic*>(Segment);

                for( uint32 i = 0; i < 2; i++ )
                {
                    // TODO: hit-test with segment's bounding box.
                    FArianeHandleSegment* Handle = CubicSegment->GetHandle( (uint32) i );
                    const FVector& LocalHandlePosition = Handle->GetPosition();
                    // convert handles coordinates to world coordinates. Easier to detect collision inside
                    // the picking circle.
                    FVector WorldHandlePosition = PathTransform.TransformPosition( LocalHandlePosition );
                    FVector2D ScreenHandlePosition;

                    if( WorldToScreen( View, WorldHandlePosition, ScreenHandlePosition ) )
                    {
                        FVector2D Dif0 = ScreenHandlePosition - ScreenPosition;

                        if( Dif0.Length() <= PickingRadius )
                        {
                            OutPickedHandles.Add( Handle );

                            bAnythingPicked = true;

                            break; // forbid multiple selection
                        }
                    }
                }

                if( bAnythingPicked )
                {
                   break; // forbid multiple selection
                }
            }
        }
    }

    // executed after the segment handles because we want the segment handles to have priority.
    for( const FArianeVertexID& VertexID : Path->GetVertices() )
    {
        FArianeVertex* Vertex = const_cast<FArianeVertexID&>(VertexID).GetVertex( Image );

        // Pick vertex
        if ( PickingFlags.PathVertex )
        {
            const FVector& LocalVertexPosition = Vertex->GetPosition();
            const FVector& WorldVertexPosition = PathTransform.TransformPosition( LocalVertexPosition );
            FVector2D ScreenVertexPosition;

            if( WorldToScreen( View, WorldVertexPosition, ScreenVertexPosition ) )
            {
                FVector2D Dif = ScreenVertexPosition - ScreenPosition;

                if( Dif.Length() < PickingRadius )
                {
                    OutPickedVertices.Add( Vertex );

                    bAnythingPicked = true;
                }
            }
        }

        // Pick vertex handle
        if( PickingFlags.PathVertexHandle )
        {
            FVector LocalHandlePosition[2];

            GetVertexHandlePositions( Vertex, LocalHandlePosition );

            for( int i = 0; i < 2; i++ )
            {
                FVector WorldHandlePosition = PathTransform.TransformPosition( LocalHandlePosition[i] );
                FVector2D ScreenHandlePosition;

                if( WorldToScreen( View, WorldHandlePosition, ScreenHandlePosition ) )
                {
                    FVector2D Dif = ScreenHandlePosition - ScreenPosition;

                    if( Dif.Length() <= PickingRadius )
                    {
                        OutPickedVertices.Add( Vertex );

                        bAnythingPicked = true;

                        break; // forbid multiple selection
                    }
                }
            }
        }
    }

    return bAnythingPicked;
}

// HUD
FLinearColor
UArianeEditorTool::GetForegroundColor()
{
    return FLinearColor( FColor( 0, 169, 157, 255 ) ); // Odyssey's teal
}

FLinearColor
UArianeEditorTool::GetBackgroundColor()
{
    return FLinearColor::Black;
}

FLinearColor
UArianeEditorTool::GetHighlightColor()
{
    return FLinearColor::Red;
}

// static
void
UArianeEditorTool::RemovePaths( const TArray<FArianePath*>& Paths )
{
    TArray<FArianePath*> RemovedTrees;

    // Before any removal: a removal frees a subtree, whose paths could not be read afterwards
    for( FArianePath* Path : Paths )
    {
        bool bAncestorRemoved = Paths.ContainsByPredicate( [ Path ]( FArianePath* OtherPath ) -> bool
            {
                return Path->HasAncestor( OtherPath );
            } );

        if( bAncestorRemoved == false )
        {
            RemovedTrees.Add( Path );
        }
    }

    for( FArianePath* RemovedTree : RemovedTrees )
    {
        RemovedTree->GetParent()->RemoveChild( RemovedTree, true );
    }
}

void
UArianeEditorTool::GetVertexHandlePositions( FArianeVertex* Vertex, FVector OutVertexHandlePositions[2] )
{
    switch ( Vertex->GetSegments().Num() )
    {
        case 1:
        {
            FArianeSegment* FirstSegment = Vertex->GetFirstSegment();
            FVector Cross = FVector::CrossProduct( Vertex->GetNormal(), FirstSegment->GetVectorLeavingFromVertex( Vertex, false ) ).GetSafeNormal();

            OutVertexHandlePositions[0] = ( Vertex->GetPosition() + ( Cross * Vertex->GetRadius() ) );
            OutVertexHandlePositions[1] = ( Vertex->GetPosition() - ( Cross * Vertex->GetRadius() ) );
        }
        break;

        case 2 :
        {
            FArianeSegment* FirstSegment = Vertex->GetFirstSegment();
            FArianeSegment* OtherSegment = Vertex->GetOtherSegment( FirstSegment );
            FVector Average = ( - FirstSegment->GetVectorLeavingFromVertex( Vertex, true )
                                + OtherSegment->GetVectorLeavingFromVertex( Vertex, true ) ).GetSafeNormal();
            FVector Cross = FVector::CrossProduct( Vertex->GetNormal(), Average ).GetSafeNormal();

            OutVertexHandlePositions[0] = ( Vertex->GetPosition() + ( Cross * Vertex->GetRadius() ) );
            OutVertexHandlePositions[1] = ( Vertex->GetPosition() - ( Cross * Vertex->GetRadius() ) );
        }
        break;

        default :
        break;
    }
}

void
UArianeEditorTool::DrawCircleHUD( FCanvas* Canvas
                                , FEditorViewportClient* ViewportClient
                                , FSceneView* View
                                , const FVector2D& HUDCoords
                                , double Radius
                                , const FLinearColor& Color
                                , float Thickness )
{
    uint32 Steps = 64;
    double Point0Angle = 0.0f;
    double AngleStep = ( 2.0f * PI ) / Steps;
    FVector Point0 =  FVector ( HUDCoords.X + FMath::Cos( Point0Angle ) * Radius,
                                HUDCoords.Y + FMath::Sin( Point0Angle ) * Radius,
                                0.0f );

    for ( uint32 i = 0; i < Steps; i++ )
    {
        double Point1Angle = Point0Angle + AngleStep;
        FVector Point1 =  FVector ( HUDCoords.X + FMath::Cos( Point1Angle ) * Radius,
                                    HUDCoords.Y + FMath::Sin( Point1Angle ) * Radius,
                                    0.0f );

        DrawLineHUD( Canvas, ViewportClient, View, FVector2D( Point0 ), FVector2D( Point1 ), Color, Thickness );

        Point0 = Point1;

        Point0Angle = Point1Angle;
    }
}

double
UArianeEditorTool::GetRadiusHUD( FEditorViewportClient* ViewportClient
                               , FSceneView* View
                               , const FVector2D& CenterViewportPosition )
{
    return GetRadius();
}

void
UArianeEditorTool::DrawRadiusAdjustmentHUD( FCanvas* Canvas )
{
    FEditorViewportClient* ViewportClient = GetActiveViewportClient();

    // Null when the focused viewport was closed, or before any viewport got the focus: no view to draw in
    if( ViewportClient )
    {
        FSceneViewFamilyContext ViewFamily( FSceneViewFamily::ConstructionValues( ViewportClient->Viewport
                                                                                , ViewportClient->GetScene()
                                                                                , ViewportClient->EngineShowFlags ) );
        // Note: View is not allocated, it will be destroyed by Unreal at the end of the scope
        FSceneView* View = ViewportClient->CalcSceneView( &ViewFamily );
        const FLinearColor HcColor = GetHighlightColor();
        const FVector2D Center = ScreenToHUD( ViewportClient, MousePositionAtDown );
        const double Radius = GetRadiusHUD( ViewportClient, View, MousePositionAtDown );

        // Not the virtual call: PathDrawingTool's override ignores the center and draws under the cursor
        UArianeEditorTool::DrawCircleHUD( Canvas, ViewportClient, View, Center, Radius, HcColor, 1.0f );
        DrawLineHUD( Canvas, ViewportClient, View, Center - FVector2D( Radius, 0.0 ), Center + FVector2D( Radius, 0.0 ), FLinearColor::Gray, 1.0f );
        DrawLineHUD( Canvas, ViewportClient, View, Center - FVector2D( 0.0, Radius ), Center + FVector2D( 0.0, Radius ), FLinearColor::Gray, 1.0f );
    }
}

void
UArianeEditorTool::DrawLineHUD( FCanvas* Canvas
                              , FEditorViewportClient* ViewportClient
                              , FSceneView* View
                              , const FVector2D& HUDCoordsP0
                              , const FVector2D& HUDCoordsP1
                              , const FLinearColor& Color
                              , float Thickness )
{
    // use FCanvasLineItem if opaque, as it is faster
    if( Color.A == 1.0f )
    {
        FCanvasLineItem line = FCanvasLineItem( HUDCoordsP0, HUDCoordsP1 );

        line.LineThickness = Thickness;
        line.SetColor( Color );

        Canvas->DrawItem( line );
    }
    else
    {
        FBatchedElements* BatchedElements = Canvas->GetBatchedElements(FCanvas::ET_Line);

        BatchedElements->AddTranslucentLine( FVector( HUDCoordsP0, 0.f)
                                           , FVector( HUDCoordsP1, 0.f)
                                           , Color
                                           , FHitProxyId::InvisibleHitProxyId
                                           , Thickness
                                           , 0.f
                                           , true );
    }
}

void
UArianeEditorTool::DraweOutlinedLineHUD( FCanvas* Canvas
                                       , FEditorViewportClient* ViewportClient
                                       , FSceneView* View
                                       , const FVector2D& HUDCoordsP0
                                       , const FVector2D& HUDCoordsP1
                                       , const FLinearColor& Color
                                       , float Thickness )
{
    DrawLineHUD( Canvas, ViewportClient, View, HUDCoordsP0, HUDCoordsP1, Color, Thickness );

/*
    FBatchedElements* batchedElements = iParams.mCanvas->GetBatchedElements(FCanvas::ET_Triangle);
    FVector2D vec = ( iHUDCoordsP1 - iHUDCoordsP0 );
    FVector2D perpendicular = FVector2D( -vec.Y, vec.X );
    double radius = ( iThickness + 1.0f ) * 0.5f;

    if( perpendicular.SizeSquared() )
    {
        perpendicular.Normalize();

        FVector4 vertex[4] = { FVector4( iHUDCoordsP0.X + ( perpendicular.X * radius )
                                       , iHUDCoordsP0.Y + ( perpendicular.Y * radius )
                                       , 0.0f
                                       , 1.0f )
                             , FVector4( iHUDCoordsP1.X + ( perpendicular.X * radius )
                                       , iHUDCoordsP1.Y + ( perpendicular.Y * radius )
                                       , 0.0f
                                       , 1.0f )
                             , FVector4( iHUDCoordsP1.X - ( perpendicular.X * radius )
                                       , iHUDCoordsP1.Y - ( perpendicular.Y * radius )
                                       , 0.0f
                                       , 1.0f )
                             , FVector4( iHUDCoordsP0.X - ( perpendicular.X * radius )
                                       , iHUDCoordsP0.Y - ( perpendicular.Y * radius )
                                       , 0.0f
                                       , 1.0f ) };
        int32 idx0, idx1, idx2, idx3;

        idx0 = batchedElements->AddVertex( vertex[0], FVector2D(0, 0), iColor, iParams.mCanvas->GetHitProxyId() );
        idx1 = batchedElements->AddVertex( vertex[1], FVector2D(1, 0), iColor, iParams.mCanvas->GetHitProxyId() );
        idx2 = batchedElements->AddVertex( vertex[2], FVector2D(1, 1), iColor, iParams.mCanvas->GetHitProxyId() );
        idx3 = batchedElements->AddVertex( vertex[3], FVector2D(0, 1), iColor, iParams.mCanvas->GetHitProxyId() );

        batchedElements->AddTriangle( idx0, idx1, idx2, mLineOutlinedTexture->GetResource(), BLEND_Translucent );
        batchedElements->AddTriangle( idx2, idx3, idx0, mLineOutlinedTexture->GetResource(), BLEND_Translucent );
    }
*/
}

void
UArianeEditorTool::DrawVertexHUD( FCanvas* Canvas
                                , FEditorViewportClient* ViewportClient
                                , FSceneView* View
                                , FArianeVertex* Vertex
                                , const FLinearColor& FgColor
                                , const FLinearColor& BgColor
                                , const FLinearColor& HcColor
                                , const FArianeEditorHUD::FDrawingFlags& HUDDrawingFlags )
{
    FIntRect Screen = FIntRect( FIntPoint(0,0), ViewportClient->Viewport->GetSizeXY() );
    const FTransform& PathTransform = static_cast<FArianePath*>(Vertex->GetOwner())->GetTransform();
    // TODO: compute that once and pass it as parameter for all vertices
    FVector WorldVertexPoint = PathTransform.TransformPosition( Vertex->GetPosition() );
    FVector2D HUDVertexPoint;

    if( WorldToHUD( ViewportClient, View, WorldVertexPoint, HUDVertexPoint ) )
    {
        static FLinearColor GreenColor = FLinearColor::Green;
        static FLinearColor LightGrayColor = FLinearColor(  0.5f,  0.5f,  0.5f, 1.0f );
        static FLinearColor DarkGrayColor = FLinearColor( 0.25f, 0.25f, 0.25f, 1.0f );
        static FLinearColor RedColor = FLinearColor::Red;
        double HUDVertexRadius = FArianeEditorHUD::VERTEXRADIUS;
        double HUDHandleRadius = FArianeEditorHUD::HANDLERADIUS;
        FIntRect HUDVertexBBox = FIntRect( HUDVertexPoint.X - HUDVertexRadius
                                         , HUDVertexPoint.Y - HUDVertexRadius
                                         , HUDVertexPoint.X + HUDVertexRadius
                                         , HUDVertexPoint.Y + HUDVertexRadius );

        if ( HUDDrawingFlags.PathVertexHandle )
        {
            static FLinearColor WhiteColor = FLinearColor::White;
            static FLinearColor BlackColor = FLinearColor::Black;
            FVector LocalHandlePosition[2];

            GetVertexHandlePositions( Vertex, LocalHandlePosition );

            for( uint32 i = 0; i < 2; i++ )
            {
                FVector WorldHandlePosition = PathTransform.TransformPosition( LocalHandlePosition[i] );
                FVector2D HUDHandlePosition;

                if ( WorldToHUD( ViewportClient, View, WorldHandlePosition, HUDHandlePosition ) )
                {
                    FCanvasLineItem HudHandleLine = FCanvasLineItem( HUDVertexPoint, HUDHandlePosition );
                    FIntRect HUDHandle0BBox = FIntRect( FMath::Min( HUDVertexPoint.X, HUDHandlePosition.X ) - HUDHandleRadius
                                                      , FMath::Min( HUDVertexPoint.Y, HUDHandlePosition.Y ) - HUDHandleRadius
                                                      , FMath::Max( HUDVertexPoint.X, HUDHandlePosition.X ) + HUDHandleRadius
                                                      , FMath::Max( HUDVertexPoint.Y, HUDHandlePosition.Y ) + HUDHandleRadius );

                    if( Screen.Contains( HUDHandle0BBox ) )
                    {
                        // Line to handle
                        DraweOutlinedLineHUD( Canvas
                                            , ViewportClient
                                            , View
                                            , HUDVertexPoint
                                            , HUDHandlePosition
                                            , WhiteColor
                                            , 1.0f );

                        // handle
                        Canvas->DrawTile( HUDHandlePosition.X - HUDHandleRadius
                                        , HUDHandlePosition.Y - HUDHandleRadius
                                        , HUDHandleRadius * 2.0f
                                        , HUDHandleRadius * 2.0f
                                        , 0.0f
                                        , 0.0f
                                        , 1.0f
                                        , 1.0f
                                        , WhiteColor
                                        , HandleTexture->GetResource()
                                        , ESimpleElementBlendMode::SE_BLEND_Masked );
                    }
                }
            }
        }

        if( Screen.Contains( HUDVertexBBox ) )
        {
            if( Vertex->IsLocked() == false )
            {
                Canvas->DrawTile( HUDVertexPoint.X - HUDVertexRadius
                                , HUDVertexPoint.Y - HUDVertexRadius
                                , HUDVertexRadius * 2.0f
                                , HUDVertexRadius * 2.0f
                                , 0.0f
                                , 0.0f
                                , 1.0f
                                , 1.0f
                                , Vertex->IsSelected() && ( HUDDrawingFlags.Mode == FArianeEditorHUD::EMode::Vertex ) ? HcColor
                                                                                                                      : FgColor
                                , VertexTexture->GetResource()
                                , ESimpleElementBlendMode::SE_BLEND_Masked );
            }
            else
            {
                Canvas->DrawTile( HUDVertexPoint.X - HUDVertexRadius
                                , HUDVertexPoint.Y - HUDVertexRadius
                                , HUDVertexRadius * 2.0f
                                , HUDVertexRadius * 2.0f
                                , 0.0f
                                , 0.0f
                                , 1.0f
                                , 1.0f
                                , Vertex->IsSelected() && ( HUDDrawingFlags.Mode == FArianeEditorHUD::EMode::Vertex ) ? ( HcColor * 0.5f )
                                                                                                                      : LightGrayColor
                                , VertexTexture->GetResource()
                                , ESimpleElementBlendMode::SE_BLEND_Masked );
            }
        }
    }
}

void
UArianeEditorTool::DrawSegmentHUD( FCanvas* Canvas
                                 , FEditorViewportClient* ViewportClient
                                 , FSceneView* View
                                 , FArianeSegment* Segment
                                 , const FLinearColor& FgColor
                                 , const FLinearColor& BgColor
                                 , const FLinearColor& HcColor
                                 , const FArianeEditorHUD::FDrawingFlags& HUDDrawingFlags )
{
    const FTransform& PathTransform = static_cast<FArianePath*>(Segment->GetOwner())->GetTransform();

    // Draw structure
    {
        FCanvasLineItem LineItem;

        LineItem.BlendMode = ESimpleElementBlendMode::SE_BLEND_Translucent;

        LineItem.SetColor( FgColor );

        for( const FArianeSegment::FFraction& Fraction : Segment->GetFractions() )
        {
            FVector P0 = PathTransform.TransformPosition( Fraction.Steps[0]->Point->GetPosition() );
            FVector P1 = PathTransform.TransformPosition( Fraction.Steps[1]->Point->GetPosition() );
            FVector2D HUDP0;
            FVector2D HUDP1;

            if( WorldToHUD( ViewportClient, View, P0, HUDP0 ) && WorldToHUD( ViewportClient, View, P1, HUDP1 ) )
            {
                LineItem.Origin = FVector( HUDP0.X, HUDP0.Y, 0.0f );
                LineItem.EndPos = FVector( HUDP1.X, HUDP1.Y, 0.0f );

                Canvas->DrawItem( LineItem );
            }
        }
    }
}

void
UArianeEditorTool::DrawCubicSegmentHUD( FCanvas* Canvas
                                      , FEditorViewportClient* ViewportClient
                                      , FSceneView* View
                                      , FArianeSegmentCubic* CubicSegment
                                      , const FLinearColor& FgColor
                                      , const FLinearColor& BgColor
                                      , const FLinearColor& HcColor
                                      , const FArianeEditorHUD::FDrawingFlags& HUDDrawingFlags )
{
    const FTransform& PathTransform = static_cast<FArianePath*>(CubicSegment->GetOwner())->GetTransform();
    FArianeVertex* Vertex0 = CubicSegment->GetVertex(0);
    FArianeVertex* Vertex1 = CubicSegment->GetVertex(1);
    FVector V0 = PathTransform.TransformPosition( Vertex0->GetPosition() );
    FVector V1 = PathTransform.TransformPosition( Vertex1->GetPosition() );
    double HUDHandleRadius = FArianeEditorHUD::HANDLERADIUS;
    FCanvasLineItem LineItem;

    DrawSegmentHUD( Canvas, ViewportClient, View, CubicSegment, FgColor, BgColor, HcColor, HUDDrawingFlags );

    LineItem.BlendMode = ESimpleElementBlendMode::SE_BLEND_Translucent;

    if( HUDDrawingFlags.PathSegmentHandle)
    {
        for( uint32 i = 0; i < 2; i++ )
        {
            FArianeVertex* Vertex = CubicSegment->GetVertex((uint32)i);
            FVector WorldVertexPosition = PathTransform.TransformPosition( CubicSegment->GetVertex((uint32)i)->GetPosition() );
            FVector WorldHandlePosition = PathTransform.TransformPosition( CubicSegment->GetHandle((uint32)i)->GetPosition() );
            FVector2D HUDVertexPosition;
            FVector2D HUDHandlePosition;

            WorldToHUD( ViewportClient, View, WorldVertexPosition, HUDVertexPosition );
            WorldToHUD( ViewportClient, View, WorldHandlePosition, HUDHandlePosition );

            LineItem.SetColor( Vertex->IsHandleAligned() ? FLinearColor::Green : FLinearColor::White );

            LineItem.Origin = FVector( HUDVertexPosition.X, HUDVertexPosition.Y, 0.0f );
            LineItem.EndPos = FVector( HUDHandlePosition.X, HUDHandlePosition.Y, 0.0f );

            Canvas->DrawItem( LineItem );
            Canvas->DrawTile( HUDHandlePosition.X - HUDHandleRadius
                            , HUDHandlePosition.Y - HUDHandleRadius
                            , HUDHandleRadius * 2.0f
                            , HUDHandleRadius * 2.0f
                            , 0.0f
                            , 0.0f
                            , 1.0f
                            , 1.0f
                            , FLinearColor::White
                            , HandleTexture->GetResource()
                            , ESimpleElementBlendMode::SE_BLEND_Masked );
        }
    }
}

void
UArianeEditorTool::DrawPathHUD( FCanvas* Canvas
                              , FEditorViewportClient* ViewportClient
                              , FSceneView* View
                              , FArianePath* Path
                              , const FLinearColor& FgColor
                              , const FLinearColor& BgColor
                              , const FLinearColor& HcColor
                              , const FArianeEditorHUD::FDrawingFlags& HUDDrawingFlags )
{
    if( HUDDrawingFlags.PathSegment )
    {
        for( const FArianeSegmentID& SegmentID : Path->GetSegments() )
        {
            UArianeDrawing* Image = Path->GetDrawing();
            FArianeSegment* Segment = const_cast<FArianeSegmentID&>(SegmentID).GetSegment( Image );

            if( Segment->GetClass() == FArianeSegmentCubic::StaticClass() )
            {
                FArianeSegmentCubic* CubicSegment = static_cast<FArianeSegmentCubic*>(Segment);

                DrawCubicSegmentHUD( Canvas, ViewportClient, View, CubicSegment, FgColor, BgColor, HcColor, HUDDrawingFlags );
            }

            if( Segment->GetClass() == FArianeSegment::StaticClass() )
            {
                DrawSegmentHUD( Canvas, ViewportClient, View, Segment, FgColor, BgColor, HcColor, HUDDrawingFlags );
            }
        }
    }

    // Points and Point size handles
    for( const FArianeVertexID& VertexID : Path->GetVertices() )
    {
        UArianeDrawing* Image = Path->GetDrawing();
        FArianeVertex* Vertex = const_cast<FArianeVertexID&>(VertexID).GetVertex( Image );
        uint32 Valence = Vertex->GetSegments().Num();

        if( HUDDrawingFlags.PathVertex || ( ( Valence == 0 ) && HUDDrawingFlags.PathVertexValence0 ) )
        {
            DrawVertexHUD( Canvas, ViewportClient, View, Vertex, FgColor, BgColor, HcColor, HUDDrawingFlags );
        }
        else
        if( HUDDrawingFlags.PathVertex || ( ( Valence == 1 ) && HUDDrawingFlags.PathVertexValence1 ) )
        {
            DrawVertexHUD( Canvas, ViewportClient, View, Vertex, FgColor, BgColor, HcColor, HUDDrawingFlags );
        }
        else
        if( HUDDrawingFlags.PathVertex || ( ( Valence == 2 ) && HUDDrawingFlags.PathVertexValence2 ) )
        {
            DrawVertexHUD( Canvas, ViewportClient, View, Vertex, FgColor, BgColor, HcColor, HUDDrawingFlags );
        }
    }
}

void
UArianeEditorTool::DrawCycleHUD( FCanvas* Canvas
                               , FEditorViewportClient* ViewportClient
                               , FSceneView* View
                               , FArianeCycle* Cycle
                               , const FLinearColor& FgColor
                               , const FLinearColor& BgColor
                               , const FLinearColor& HcColor
                               , float LineThickness
                               , const FArianeEditorHUD::FDrawingFlags& HUDDrawingFlags )
{
    if( HUDDrawingFlags.CycleContour )
    {
        const FTransform& CycleTransform = Cycle->GetTransform();
        TArray<FArianePoint>& Points = Cycle->GetPoints();
        int32 ContourStart = 0;
        FCanvasLineItem LineItem;

        LineItem.BlendMode = ESimpleElementBlendMode::SE_BLEND_Translucent;

        LineItem.SetColor( FgColor );
        LineItem.LineThickness = LineThickness;

        // contours are linked one by one so the end of a contour is not joined to the start of the next one
        for( int32 ContourPointCount : Cycle->GetContourPointCounts() )
        {
            int32 ContourEnd = ContourStart + ContourPointCount - 1;

            // each contour already repeats its first point at its end, so consecutive points are linked without wrapping
            for( int32 i = ContourStart; i < ContourEnd; i++ )
            {
                FVector P0 = CycleTransform.TransformPosition( Points[i].GetPosition() );
                FVector P1 = CycleTransform.TransformPosition( Points[i + 1].GetPosition() );
                FVector2D HUDP0;
                FVector2D HUDP1;

                if( WorldToHUD( ViewportClient, View, P0, HUDP0 ) && WorldToHUD( ViewportClient, View, P1, HUDP1 ) )
                {
                    LineItem.Origin = FVector( HUDP0.X, HUDP0.Y, 0.0f );
                    LineItem.EndPos = FVector( HUDP1.X, HUDP1.Y, 0.0f );

                    Canvas->DrawItem( LineItem );
                }
            }

            ContourStart += ContourPointCount;
        }
    }
}

void
UArianeEditorTool::ExtendToolbar( UToolMenu* iToolMenu )
{
}
