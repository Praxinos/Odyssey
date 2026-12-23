// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "StoryboardViewport/SStoryboardLevelViewport.h"

#include "ActorTreeItem.h"
#include "AnimatedRange.h"
#include "Animation/SkeletalMeshActor.h"
#include "AssetEditorViewportLayout.h"
#include "BoxTypes.h"
#include "CanvasTypes.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Editor.h"
#include "EditorModes.h"
#include "EditorStyleSet.h"
#include "Framework/MetaData/DriverMetaData.h"
#include "Engine/Selection.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Commands/UICommandList.h"
#include "ILevelEditor.h"
#include "ISequencer.h"
#include "LevelEditor.h"
#include "LevelEditorSequencerIntegration.h"
#include "Math/UnitConversion.h"
#include "Modules/ModuleManager.h"
#include "MovieScene.h"
#include "MovieSceneSequence.h"
#include "Polygon2.h"
#include "PropertyCustomizationHelpers.h"
#include "SceneOutlinerModule.h"
#include "SceneView.h"
#include "SEnumCombo.h"
#include "SequencerKeyCollection.h"
#include "SequencerSettings.h"
#include "SlateOptMacros.h"
#include "SLevelViewport.h"
#include "ToolMenu.h"
#include "ToolMenus.h"
#include "ViewportTypeDefinition.h"
#include "Widgets/Input/NumericTypeInterface.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBar.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Input/NumericUnitTypeInterface.inl"

#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "EposSequenceEditorCommands.h"
#include "EposSequenceEditorToolkit.h"
#include "EposSequenceHelpers.h"
#include "FilmOverlayToolkit2.h"
#include "NoteTrack/MovieSceneNoteSection.h"
#include "OdysseyAnimationActor.h"
#include "OdysseyCommandList.h"
#include "ScalingComponent.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrackInstance.h"
#include "StoryNote.h"
#include "StoryboardViewport/StoryboardLevelViewportToolbarContext.h"
#include "StoryboardViewport/FilmOverlays.h"
#include "StoryboardViewport/SNotes.h"
#include "StoryboardViewport/SStoryboardLevelViewportCameraBounds.h"
#include "StoryboardViewport/SStoryboardViewportSettings.h"
#include "StoryboardViewport/SStoryboardTransportRange.h"
#include "StoryboardViewport/StoryboardViewportCommands.h"
#include "Styles/EposSequenceEditorStyle.h"
#include "Tools/EposSequenceTools.h"

#define LOCTEXT_NAMESPACE "SStoryboardLevelViewport"

#define ScrollbarThumbRatio 0.1f
#define ScrollbarSpaceRatio (1.f - ScrollbarThumbRatio)

namespace UE::StoryboardViewport::Private
{
    /** Every constructed storyboard viewport, with destroyed ones pruned when read, whether or not a level editor layout still shows it */
    static TArray<TWeakPtr<SStoryboardLevelViewport>> WeakLiveViewports;

    /** The level editor whose layouts show storyboard viewports, or null before it exists */
    static TSharedPtr<ILevelEditor> GetLevelEditor()
    {
        return FModuleManager::GetModuleChecked<FLevelEditorModule>( TEXT( "LevelEditor" ) ).GetFirstLevelEditor();
    }

    /** The live storyboard viewport wrapping InLevelViewport, or null when InLevelViewport is not one of theirs */
    static TSharedPtr<SStoryboardLevelViewport> FindLiveViewport( const TSharedPtr<SLevelViewport>& InLevelViewport )
    {
        WeakLiveViewports.RemoveAll( []( const TWeakPtr<SStoryboardLevelViewport>& InWeakViewport )
                                     {
                                         return !InWeakViewport.IsValid();
                                     } );
        if( InLevelViewport.IsValid() )
        {
            for( const TWeakPtr<SStoryboardLevelViewport>& WeakViewport : WeakLiveViewports )
            {
                const TSharedPtr<SStoryboardLevelViewport> Viewport = WeakViewport.Pin();
                if( Viewport->GetLevelViewport() == InLevelViewport )
                {
                    return Viewport;
                }
            }
        }
        return nullptr;
    }

    void AddOverlayOptionsEntry( UToolMenu* InMenu )
    {
        if( !InMenu )
        {
            return;
        }

        UStoryboardLevelViewportToolbarContext* const Context = InMenu->FindContext<UStoryboardLevelViewportToolbarContext>();
        if( !Context )
        {
            return;
        }

        FToolMenuInsert InsertPosition( "ViewportTypes", EToolMenuInsertType::After );
        FToolMenuSection& Section = InMenu->AddSection( NAME_None, FText(), InsertPosition );
        Section.AddSeparator( NAME_None );

        TWeakPtr<SStoryboardLevelViewport> StoryboardLevelViewport = Context->StoryboardLevelViewport;
        TAttribute<FSlateIcon> IconAttribute = TAttribute<FSlateIcon>::CreateLambda(
            [WeakViewport = StoryboardLevelViewport]()
            {
                if( TSharedPtr<SStoryboardLevelViewport> StoryboardViewportPinned = WeakViewport.Pin() )
                {
                    if( const TSharedPtr<SFilmOverlay>& OverlayWidget = StoryboardViewportPinned->GetOverlayWidget() )
                    {
                        FName CurrentPrimaryOverlay = OverlayWidget->GetPrimaryFilmOverlay();
                        if( !CurrentPrimaryOverlay.IsNone() )
                        {
                            // Combine strings to find the proper Icon
                            FName BrushName = FName( "FilmOverlay." + CurrentPrimaryOverlay.ToString() );
                            FSlateIcon Icon = FSlateIcon( FEposSequenceEditorStyle::Get().GetStyleSetName(), BrushName );
                            if( Icon.IsSet() )
                            {
                                return Icon;
                            }
                        }
                    }
                }

                return FSlateIcon( FEposSequenceEditorStyle::Get().GetStyleSetName(), "FilmOverlay.Disabled" );
            }
        );

        FToolMenuEntry Entry = Section.AddSubMenu(
            "OverlayOptions",
            LOCTEXT( "OverlayOptionsLabel", "Film Overlay Options" ),
            LOCTEXT(
                "OverlayOptionsTooltip",
                "Displays a list of available film overlays to apply to this viewport."
            ),
            FNewToolMenuDelegate::CreateLambda(
                [StoryboardLevelViewport]( UToolMenu* Submenu ) -> void
                {
                    if( TSharedPtr<SStoryboardLevelViewport> StoryboardLevelViewportPinned = StoryboardLevelViewport.Pin() )
                    {
                        TSharedRef<SFilmOverlayOptions> FilmOverlayOptions =
                            SNew( SFilmOverlayOptions, StoryboardLevelViewportPinned->GetOverlayWidget() ).IsComboButton( false );

                        Submenu->AddMenuEntry(
                            "FilmOverlay", FToolMenuEntry::InitWidget( "FilmOverlay", FilmOverlayOptions, FText() )
                        );
                    }
                }
            ),
            false,
            IconAttribute
        );

        Entry.SetShowInToolbarTopLevel( true );
        Section.AddEntry( Entry );
    }

    //---

    void AddStoryboardSettingsEntry( UToolMenu* InMenu )
    {
        if( !InMenu )
        {
            return;
        }

        UStoryboardLevelViewportToolbarContext* const Context = InMenu->FindContext<UStoryboardLevelViewportToolbarContext>();
        if( !Context )
        {
            return;
        }

        FToolMenuInsert InsertPosition( "ViewportTypes", EToolMenuInsertType::After );
        FToolMenuSection& Section = InMenu->AddSection( NAME_None, FText(), InsertPosition );
        Section.AddSeparator( NAME_None );

        //FToolMenuEntry Entry = Section.AddEntry(
        //    FToolMenuEntry::InitWidget( "StoryboardViewportDisplaySettings", SNew( SStoryboardViewportSettings ), FText() )
        //);

        TWeakPtr<SStoryboardLevelViewport> StoryboardLevelViewport = Context->StoryboardLevelViewport;

        FToolMenuEntry Entry = Section.AddSubMenu(
            "StoryboardViewportDisplaySettings",
            LOCTEXT( "StoryboardViewportSettingsLabel", "Viewport Display Settings" ),
            LOCTEXT( "StoryboardViewportSettingsTooltip", "Display Viewport Settings, such as notes, camera bounds, etc." ),
            FNewToolMenuDelegate::CreateLambda(
                [StoryboardLevelViewport]( UToolMenu* Submenu ) -> void
                {
                    if( TSharedPtr<SStoryboardLevelViewport> StoryboardLevelViewportPinned = StoryboardLevelViewport.Pin() )
                    {
                        TSharedRef<SStoryboardViewportSettings> StoryboardViewportSettings = SNew( SStoryboardViewportSettings );

                        //if( TSharedPtr<FUICommandList> CommandList = StoryboardLevelViewportPinned->GetCommandList() )
                        //{
                        //    FilmOverlayOptions->BindCommands( CommandList.ToSharedRef() );
                        //}

                        Submenu->AddMenuEntry(
                            "StoryboardViewportDisplaySettings", FToolMenuEntry::InitWidget( "StoryboardViewportDisplaySettings", StoryboardViewportSettings->GetMenuContent(), FText() )
                        );
                    }
                }
            ),
            false,
            FSlateIcon(FEposSequenceEditorStyle::Get().GetStyleSetName(),"Viewport.settings")
        );

        Entry.SetShowInToolbarTopLevel( true );
        Section.AddEntry( Entry );
    }

    void AddPanZoomRotateEntry( UToolMenu* InMenu )
    {
        if( !InMenu )
        {
            return;
        }

        UStoryboardLevelViewportToolbarContext* const Context = InMenu->FindContext<UStoryboardLevelViewportToolbarContext>();
        if( !Context )
        {
            return;
        }

        TWeakPtr<SStoryboardLevelViewport> StoryboardLevelViewport = Context->StoryboardLevelViewport;
        TSharedPtr<SStoryboardLevelViewport> StoryboardLevelViewportPinned = StoryboardLevelViewport.Pin();
        if( !StoryboardLevelViewportPinned )
            return;

        FToolMenuInsert InsertPosition( "ViewportTypes", EToolMenuInsertType::After );
        FToolMenuSection& Section = InMenu->AddSection( NAME_None, FText(), InsertPosition );
        Section.AddSeparator( NAME_None );

        {
            FToolMenuEntry Entry = FToolMenuEntry::InitWidget( "StoryboardViewportRotate",
                                                               StoryboardLevelViewportPinned->CreateRotationWidget(),
                                                               StoryboardLevelViewportPinned->GetRotationLabel(),
                                                               false,
                                                               false,
                                                               false,
                                                               StoryboardLevelViewportPinned->GetRotationTooltip()
            );

            //Entry.Icon = FSlateIcon( FEposSequenceEditorStyle::Get().GetStyleSetName(), "Viewport.ResetTransform" );
            Entry.SetShowInToolbarTopLevel( true );
            Section.AddEntry( Entry );
        }

        {
            FToolMenuEntry Entry = FToolMenuEntry::InitWidget( "StoryboardViewportZoom",
                                                               StoryboardLevelViewportPinned->CreateZoomWidget(),
                                                               StoryboardLevelViewportPinned->GetZoomLabel(),
                                                               false,
                                                               false,
                                                               false,
                                                               StoryboardLevelViewportPinned->GetZoomTooltip()
            );

            //Entry.Icon = FSlateIcon( FEposSequenceEditorStyle::Get().GetStyleSetName(), "Viewport.ResetTransform" );
            Entry.SetShowInToolbarTopLevel( true );
            Section.AddEntry( Entry );
        }

        {
            FToolMenuEntry Entry = Section.AddMenuEntryWithCommandList( FEposSequenceEditorCommands::Get().StoryboardViewportResetPanZoomRotate,
                                                                        StoryboardLevelViewportPinned->GetCommandList(),
                                                                        LOCTEXT( "StoryboardViewportResetTransform", "Reset Rotation & Zoom" ),
                                                                        TAttribute<FText>(),
                                                                        FSlateIcon( FEposSequenceEditorStyle::Get().GetStyleSetName(), "Viewport.ResetTransform" ),
                                                                        NAME_None );

            Entry.SetShowInToolbarTopLevel( true );
            Section.AddEntry( Entry );
        }
    }
} // namespace UE::StoryboardViewport::Private

template<typename T>
struct SNonThrottledSpinBox : SSpinBox<T>
{
    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
    {
        FReply Reply = SSpinBox<T>::OnMouseButtonDown(MyGeometry, MouseEvent);
        if (Reply.IsEventHandled())
        {
            Reply.PreventThrottling();
        }
        return Reply;
    }
};

struct FTypeInterfaceProxy : INumericTypeInterface<double>
{
    TSharedPtr<INumericTypeInterface<double>> Impl;

    /** Gets the minimum and maximum fractional digits. */
    virtual int32 GetMinFractionalDigits() const override
    {
        return 0;
    }
    virtual int32 GetMaxFractionalDigits() const override
    {
        return 0;
    }

    /** Sets the minimum and maximum fractional digits - A minimum greater than 0 will always have that many trailing zeros */
    virtual void SetMinFractionalDigits(const TAttribute<TOptional<int32>>& NewValue) override {}

    virtual void SetMaxFractionalDigits(const TAttribute<TOptional<int32>>& NewValue) override {}

    /** Convert the type to/from a string */
    virtual FString ToString(const double& Value) const override
    {
        if (Impl.IsValid())
        {
            return Impl->ToString(Value);
        }
        return FString();
    }

    virtual TOptional<double> FromString(const FString& InString, const double& InExistingValue) override
    {
        if (Impl.IsValid())
        {
            return Impl->FromString(InString, InExistingValue);
        }
        return TOptional<double>();
    }

    /** Check whether the typed character is valid */
    virtual bool IsCharacterValid(TCHAR InChar) const
    {
        if (Impl.IsValid())
        {
            return Impl->IsCharacterValid(InChar);
        }
        return false;
    }
};

FStoryboardLevelViewportClient::~FStoryboardLevelViewportClient()
{
}

FStoryboardLevelViewportClient::FStoryboardLevelViewportClient()
    : FLevelEditorViewportClient(nullptr)
    , mZoomController(this)
{
    bDrawAxes = false;
    bIsRealtime = true;
    SetAllowCinematicControl(true);
    bDisableInput = false;

}


bool
FStoryboardLevelViewportClient::IsPerspectiveViewportCameraCutEnabled() const
{
    if( !StoryboardViewportWidget.IsValid() )
        return false;

    ISequencer* sequencer = StoryboardViewportWidget.Pin()->GetSequencer();
    if( !sequencer )
        return false;

    return sequencer->IsPerspectiveViewportCameraCutEnabled();
}


FStoryboardViewportZoomController&
FStoryboardLevelViewportClient::GetZoomController()
{
    return mZoomController;
}

const FStoryboardViewportGeometry&
FStoryboardLevelViewportClient::GetViewportGeometry() const
{
    return ViewportGeometry;
}

const FStoryboardVisibleArea&
FStoryboardLevelViewportClient::GetZoomedVisibleArea() const
{
    return CachedZoomedVisibleArea;
}

void FStoryboardLevelViewportClient::UpdateCameraBounds()
{
    const FVector2D CachedViewportSize = ViewportGeometry.WidgetSize;

    if (FMath::IsNearlyZero(CachedViewportSize.X) || FMath::IsNearlyZero(CachedViewportSize.Y))
    {
        CachedVisibleArea = FStoryboardVisibleArea();
        CachedZoomedVisibleArea = CachedVisibleArea;
    }

    FVector2D topLeft(ViewportGeometry.CameraBounds.Min.X, ViewportGeometry.CameraBounds.Min.Y);
    FVector2D topRight(ViewportGeometry.CameraBounds.Max.X, ViewportGeometry.CameraBounds.Min.Y);
    FVector2D bottomLeft(ViewportGeometry.CameraBounds.Min.X, ViewportGeometry.CameraBounds.Max.Y);
    FVector2D bottomRight(ViewportGeometry.CameraBounds.Max.X, ViewportGeometry.CameraBounds.Max.Y);

    FSlateRenderTransform transform = GetZoomController().GetTransform();
    CachedVisibleArea.TopLeft = transform.TransformPoint(topLeft - CachedViewportSize / 2.f) + CachedViewportSize / 2.f;
    CachedVisibleArea.TopRight = transform.TransformPoint(topRight - CachedViewportSize / 2.f) + CachedViewportSize / 2.f;
    CachedVisibleArea.BottomLeft = transform.TransformPoint(bottomLeft - CachedViewportSize / 2.f) + CachedViewportSize / 2.f;
    CachedVisibleArea.BottomRight = transform.TransformPoint(bottomRight - CachedViewportSize / 2.f) + CachedViewportSize / 2.f;

    CachedZoomedVisibleArea = CachedVisibleArea;

    /* CachedVisibleArea.VisibleSize = CachedViewportSize;
    CachedVisibleArea.AbsoluteSize = CachedViewportSize;
    CachedVisibleArea.DPIScale = ViewportGeometry.WidgetDPIScale;*/

    /*const FVector2D Center = CachedVisibleArea.AbsoluteSize * (FVector2D(0.5f, 0.5f) + FVector2D(mZoomController.GetPan()));
    CachedZoomedVisibleArea.Offset = Center - (VisibleSize * 0.5f);*/
}

void
FStoryboardLevelViewportClient::DrawCanvas(FViewport& InViewport, FSceneView& View, FCanvas& Canvas)
{
    ViewportGeometry.WidgetDPIScale = FMath::IsNearlyZero(Canvas.GetDPIScale()) ? 1.f : Canvas.GetDPIScale()
        * FSlateApplication::Get().GetApplicationScale();

    const FIntPoint CanvasSize = Canvas.GetViewRect().Size();

    if (CanvasSize.X > 0 && CanvasSize.Y > 0)
    {
        ViewportGeometry.WidgetSize = FVector2D(CanvasSize);
        ViewportGeometry.WidgetSize /= ViewportGeometry.WidgetDPIScale;
    }

    UpdateCameraBounds();

    FLevelEditorViewportClient::DrawCanvas(InViewport, View, Canvas);
}

float FStoryboardLevelViewportClient::GetDefaultFOV() const
{
    return 90.f;
}

float FStoryboardLevelViewportClient::GetFOV() const
{
    TSharedPtr<SStoryboardLevelViewport> storyboardViewport = StoryboardViewportWidget.Pin();
    if (!storyboardViewport)
        return GetDefaultFOV();

    float fov = FOVAngle;
    UCameraComponent* cameraComponent = GetCameraComponentForView();
    if (cameraComponent)
    {
        fov = cameraComponent->FieldOfView;
    }
    float initialZoom = FMath::Tan( FMath::DegreesToRadians((180.f - fov) / 2.f));
    initialZoom *= mZoomController.GetZoom();
    fov = ( FMath::RadiansToDegrees(FMath::Atan(initialZoom)) * 2 - 180 ) * -1.f;
    //fov = fov / mZoomController.GetZoom();

    return fov;
}

FSceneView*
FStoryboardLevelViewportClient::CalcSceneView(FSceneViewFamily* ViewFamily, const int32 StereoViewIndex)
{
    TSharedPtr<SStoryboardLevelViewport> storyboardViewport = StoryboardViewportWidget.Pin();
    if (!storyboardViewport)
    {
        bUseControllingActorViewInfo = false;
        FSceneView* const SceneView = FLevelEditorViewportClient::CalcSceneView(ViewFamily, StereoViewIndex);
        return SceneView;
    }

    ViewportGeometry.CameraBounds.Min = FVector2D::ZeroVector;
    ViewportGeometry.CameraBounds.Max = ViewportGeometry.WidgetSize;

    AspectRatio = ViewportGeometry.WidgetSize.X / ViewportGeometry.WidgetSize.Y;

    UCameraComponent* cameraComponent = GetCameraComponentForView();
    if (cameraComponent)
    {
        const float DesiredAspectRatio = cameraComponent->AspectRatio;

        if (!FMath::IsNearlyEqual(AspectRatio, DesiredAspectRatio))
        {
            if (AspectRatio > DesiredAspectRatio)
            {
                const float DesiredWidth = ViewportGeometry.WidgetSize.Y * DesiredAspectRatio;
                const float Slack = (ViewportGeometry.WidgetSize.X - DesiredWidth) * 0.5f;
                ViewportGeometry.CameraBounds.Min.X += Slack;
                ViewportGeometry.CameraBounds.Max.X -= Slack;
            }
            else
            {
                const float DesiredHeight = ViewportGeometry.WidgetSize.X / DesiredAspectRatio;
                const float Slack = (ViewportGeometry.WidgetSize.Y - DesiredHeight) * 0.5f;
                ViewportGeometry.CameraBounds.Min.Y += Slack;
                ViewportGeometry.CameraBounds.Max.Y -= Slack;
            }
        }

        ControllingActorViewInfo.Location = cameraComponent->GetComponentLocation();
        ControllingActorViewInfo.Rotation = cameraComponent->GetComponentRotation();
    }

    ViewFOV = GetFOV(); //ZoomController->GetFOV();
    ControllingActorViewInfo.OffCenterProjectionOffset = mZoomController.GetPan();

    // If the camera bounds are offset on X it means we need to increase the apparent horizontal fov to compensate.
    if (!FMath::IsNearlyZero(ViewportGeometry.CameraBounds.Min.X))
    {
        const float FocalLength = ViewportGeometry.CameraBounds.GetSize().X * 0.5f / FMath::Tan(FMath::DegreesToRadians(ViewFOV * 0.5f));

        if (!FMath::IsNearlyZero(FocalLength))
        {
            ViewFOV = 2.f * FMath::RadiansToDegrees(FMath::Atan(ViewportGeometry.WidgetSize.X * 0.5f / FocalLength));
        }
    }

    ControllingActorViewInfo.Rotation = FRotator(0, 0, mZoomController.GetRotation());
    ControllingActorViewInfo.AspectRatio = AspectRatio;
    ControllingActorViewInfo.bConstrainAspectRatio = false;

    bUseControllingActorViewInfo = true;
    ControllingActorViewInfo.FOV = ViewFOV;

    FSceneView* const SceneView = FLevelEditorViewportClient::CalcSceneView(ViewFamily, StereoViewIndex);

    SceneView->FOV = ViewFOV;
    SceneView->DesiredFOV = ViewFOV;

    return SceneView;
}

FMatrix
FStoryboardLevelViewportClient::CalcViewRotationMatrixForControllingActorView(const FRotator& InViewRotation) const
{
    return CalcViewRotationMatrix( InViewRotation - FRotator(0, 0, mZoomController.GetRotation()) );
}

FMatrix
FStoryboardLevelViewportClient::CalcViewRotationMatrix(const FRotator& InViewRotation) const
{
    const FViewportCameraTransform& ViewTransform = GetViewTransform();
    if (bUsingOrbitCamera)
    {
        return FTranslationMatrix(ViewTransform.GetLocation()) * ViewTransform.ComputeOrbitMatrix() * FInverseRotationMatrix(FRotator(0, 0, -mZoomController.GetRotation()));
    }

    return FEditorViewportClient::CalcViewRotationMatrix(InViewRotation);
}

const FKey&
FStoryboardLevelViewportInputProcessor::GetKey()
{
    return mKey;
}

bool
FStoryboardLevelViewportInputProcessor::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
    if (InKeyEvent.GetKey().IsModifierKey())
        return false;

    mKey = InKeyEvent.GetKey();
    return false; //false means Unreal will continue as if we did nothing
}

/** Key up input */
bool
FStoryboardLevelViewportInputProcessor::HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
    if (InKeyEvent.GetKey() == mKey)
    {
        mKey = FKey();
    }
    return false; //false means Unreal will continue as if we did nothing
}

// Duplicate of SPropertyEditorInteractiveActorPicker to be able to manage OnClicked()
class SStoryboardInteractiveActorPicker: public SButton
{
public:
    SLATE_BEGIN_ARGS( SStoryboardInteractiveActorPicker )
        {}
        /** Delegate used to filter allowed actors */
        SLATE_EVENT( FSimpleDelegate, OnBeginActorPickingMode )

        /** Delegate used to filter allowed actors */
        SLATE_EVENT( FOnGetAllowedClasses, OnGetAllowedClasses )

        /** Delegate used to filter allowed actors */
        SLATE_EVENT( FOnShouldFilterActor, OnShouldFilterActor )

        /** Delegate called when an actor is selected */
        SLATE_EVENT( FOnActorSelected, OnActorSelected )
    SLATE_END_ARGS()

    ~SStoryboardInteractiveActorPicker();

    void Construct( const FArguments& InArgs );

    /** Begin SWidget interface */
    virtual FReply OnKeyDown( const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent ) override;
    virtual bool SupportsKeyboardFocus() const override;
    /** End SWidget interface */

private:
    /** Delegate for when the button is clicked */
    FReply OnClicked();

    /** Delegate called when picking mode begins */
    FSimpleDelegate OnBeginActorPickingMode;

    /** Delegate used to filter allowed actors */
    FOnGetAllowedClasses OnGetAllowedClasses;

    /** Delegate used to filter allowed actors */
    FOnShouldFilterActor OnShouldFilterActor;

    /** Delegate called when an actor is selected */
    FOnActorSelected OnActorSelected;
};

SStoryboardInteractiveActorPicker::~SStoryboardInteractiveActorPicker()
{
    if( FActorPickerModeModule* ActorPickerMode = FModuleManager::Get().GetModulePtr<FActorPickerModeModule>( "ActorPickerMode" ) )
    {
        // make sure we are unregistered when this widget goes away
        if( ActorPickerMode->IsInActorPickingMode() )
        {
            ActorPickerMode->EndActorPickingMode();
        }
    }
}

void SStoryboardInteractiveActorPicker::Construct( const FArguments& InArgs )
{
    OnBeginActorPickingMode = InArgs._OnBeginActorPickingMode;
    OnActorSelected = InArgs._OnActorSelected;
    OnGetAllowedClasses = InArgs._OnGetAllowedClasses;
    OnShouldFilterActor = InArgs._OnShouldFilterActor;

    SButton::Construct(
        SButton::FArguments()
        .ButtonStyle( FAppStyle::Get(), "HoverHintOnly" )
        .OnClicked( this, &SStoryboardInteractiveActorPicker::OnClicked )
        .ContentPadding( 4.0f )
        .ForegroundColor( FSlateColor::UseForeground() )
        .IsFocusable( false )
        [
            SNew( SImage )
                .Image( FAppStyle::GetBrush( "Icons.EyeDropper" ) )
                .ColorAndOpacity( FSlateColor::UseForeground() )
        ]
    );
}

FReply SStoryboardInteractiveActorPicker::OnKeyDown( const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent )
{
    if( InKeyEvent.GetKey() == EKeys::Escape )
    {
        FActorPickerModeModule& ActorPickerMode = FModuleManager::Get().GetModuleChecked<FActorPickerModeModule>( "ActorPickerMode" );

        if( ActorPickerMode.IsInActorPickingMode() )
        {
            ActorPickerMode.EndActorPickingMode();
            return FReply::Handled();
        }
    }

    return FReply::Unhandled();
}

bool SStoryboardInteractiveActorPicker::SupportsKeyboardFocus() const
{
    return true;
}

FReply SStoryboardInteractiveActorPicker::OnClicked()
{
    FActorPickerModeModule& ActorPickerMode = FModuleManager::Get().GetModuleChecked<FActorPickerModeModule>( "ActorPickerMode" );

    if( ActorPickerMode.IsInActorPickingMode() )
    {
        ActorPickerMode.EndActorPickingMode();
    }
    else
    {
        OnBeginActorPickingMode.ExecuteIfBound();
        ActorPickerMode.BeginActorPickingMode( OnGetAllowedClasses, OnShouldFilterActor, OnActorSelected );
    }

    return FReply::Handled();
}

class SPreArrangedBox : public SCompoundWidget
{
public:
    DECLARE_DELEGATE_OneParam(FOnArrange, const FGeometry&);

    SLATE_BEGIN_ARGS(SPreArrangedBox){}
        SLATE_EVENT(FOnArrange, OnArrange)
        SLATE_DEFAULT_SLOT(FArguments, Content)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs)
    {
        OnArrange = InArgs._OnArrange;
        ChildSlot
        [
            InArgs._Content.Widget
        ];
    }

    virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override
    {
        OnArrange.ExecuteIfBound(AllottedGeometry);
        SCompoundWidget::OnArrangeChildren(AllottedGeometry, ArrangedChildren);
    }

private:

    FOnArrange OnArrange;
};

class SStoryboardPreviewViewport : public SLevelViewport
{
public:
    virtual ~SStoryboardPreviewViewport() override
    {
    }

    void Construct(const FArguments& InArgs, const FAssetEditorViewportConstructionArgs& InConstructionArguments, TSharedPtr<SStoryboardLevelViewport> iViewport)
    {
        StoryboardLevelViewport = iViewport;
        SLevelViewport::Construct(InArgs, InConstructionArguments);
    }

    void PopulateViewportOverlays(TSharedRef<SOverlay> Overlay)
    {
        SLevelViewport::PopulateViewportOverlays(Overlay);

        TSharedPtr<SStoryboardLevelViewport> viewport = StoryboardLevelViewport.Pin();
        if (viewport)
        {
            Overlay->AddSlot(-2)
            [
                SAssignNew(CameraBounds, SStoryboardLevelViewportCameraBounds, viewport)
            ];
        }
        ApplySettings(GetDefault<UEposSequenceEditorSettings>());
    }

    void OnSettingsChanged(const UEposSequenceEditorSettings* InSettings, FName InPropertyChanged)
    {
        ApplySettings(InSettings);
    }

    void ApplySettings(const UEposSequenceEditorSettings* InSettings)
    {
        if (!IsValid(InSettings))
        {
            return;
        }

        if (CameraBounds.IsValid())
        {
            CameraBounds->SetVisibility(InSettings->ViewportSettings.bDisplayCameraBounds ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
        }
    }

    virtual const FSlateBrush* OnGetViewportBorderBrush() const override { return nullptr; }
    virtual bool IsActorEditorContextVisible() const { return false; }
    virtual EVisibility GetSelectedActorsCurrentLevelTextVisibility() const override { return EVisibility::Collapsed; }

    virtual TSharedPtr<SWidget> BuildViewportToolbar() override
    {
        //Build our own toolbar
        //Calling this here creates the toolbar before the end of SLevelViewport::Construct to ensure DPIScale is set correctly
        //see last line of SLevelViewport::Construct
        MakeExternalViewportToolbar();
        return nullptr; //return nullptr to hide the default toolbar and let us place it like we want
    }

    // Used to add StoryboardViewportContext to LevelViewport
    virtual void ExtendToolbarContext(FToolMenuContext& InToolMenuContext) override
    {
        UStoryboardLevelViewportToolbarContext* StoryboardViewportContext =
            NewObject<UStoryboardLevelViewportToolbarContext>();

        StoryboardViewportContext->StoryboardLevelViewport = StoryboardLevelViewport;

        InToolMenuContext.AddObject( StoryboardViewportContext);
    }

    void SetStoryboardLevelViewport(const TWeakPtr<SStoryboardLevelViewport>& InStoryboardLevelViewport)
    {
        StoryboardLevelViewport = InStoryboardLevelViewport;
    }

    static void ExtendLevelToolbar()
    {
        if (UToolMenu* const Submenu = UToolMenus::Get()->ExtendMenu("LevelEditor.ViewportToolbar.Camera"))
        {
            Submenu->AddDynamicSection(
                "StoryboardCameraExtensionDynamicSection",
                FNewToolMenuDelegate::CreateLambda(
                    [](UToolMenu* InDynamicMenu)
                    {
                        UE::StoryboardViewport::Private::AddOverlayOptionsEntry(InDynamicMenu);
                        UE::StoryboardViewport::Private::AddPanZoomRotateEntry( InDynamicMenu );
                        UE::StoryboardViewport::Private::AddStoryboardSettingsEntry( InDynamicMenu );
                    }
                )
            );
        }
    }

    TSharedPtr<SWidget> GetExternalViewportToolbar()
    {
        return ExternalViewportToolbar;
    }

    FSlateColor GetBorderColorAndOpacity() const
    {
        return OnGetViewportBorderColorAndOpacity();
    }

    const FSlateBrush* GetBorderBrush() const
    {
        return SLevelViewport::OnGetViewportBorderBrush();
    }

    EVisibility GetBorderVisibility() const
    {
        const EVisibility ViewportContentVisibility = SLevelViewport::OnGetViewportContentVisibility();
        return ViewportContentVisibility == EVisibility::Visible ? EVisibility::HitTestInvisible : ViewportContentVisibility;
    }

    virtual EVisibility OnGetFocusedViewportIndicatorVisibility() const override
    {
        return EVisibility::Collapsed;
    }

    EVisibility OnGetStoryboardViewportIndicatorVisibility() const
    {
        return SLevelViewport::OnGetFocusedViewportIndicatorVisibility();
    }

private:
    void MakeExternalViewportToolbar()
    {
        // Adding Film Overlay Options widget to new toolbars
        ExtendLevelToolbar();

        // clang-format off
        ExternalViewportToolbar =
            SNew(SVerticalBox)
            + SVerticalBox::Slot()
            .AutoHeight()
            [
                SNew(SBox)
                [
                    SLevelViewport::BuildViewportToolbar().ToSharedRef()
                ]
            ]
            + SVerticalBox::Slot()
            .MaxHeight(1.0f)
            [
                CreateViewportIndicatorWidget(
                    TAttribute<EVisibility>::CreateSP(this, &SStoryboardPreviewViewport::OnGetStoryboardViewportIndicatorVisibility)
                    ).ToSharedRef()
            ];
        // clang-format on
    }

private:
    bool bShowToolbar;
    TSharedPtr<SStoryboardLevelViewportCameraBounds> CameraBounds;
    TWeakPtr<SStoryboardLevelViewport> StoryboardLevelViewport;
    TSharedPtr<SWidget> ExternalViewportToolbar;
};


SStoryboardLevelViewport::~SStoryboardLevelViewport()
{
    FSlateApplication::Get().UnregisterInputPreProcessor(mInputProcessor);

    if( ViewportClient->GetModeTools() )
    {
        ViewportClient->GetModeTools()->OnEditorModeIDChanged().RemoveAll( this );
    }
}

BEGIN_SLATE_FUNCTION_BUILD_OPTIMIZATION
void SStoryboardLevelViewport::Construct(const FArguments& InArgs)
{
    UE::StoryboardViewport::Private::WeakLiveViewports.Add( SharedThis( this ) );

    CreateCommandList();

    ParentLayout = InArgs._ParentLayout;
    LayoutName = InArgs._LayoutName;
    RevertToLayoutName = InArgs._RevertToLayoutName;

    mInputProcessor = MakeShared<FStoryboardLevelViewportInputProcessor>();
    FSlateApplication::Get().RegisterInputPreProcessor(mInputProcessor);

    ViewportClient = MakeShareable( new FStoryboardLevelViewportClient() );

    FAssetEditorViewportConstructionArgs ViewportConstructionArgs;
    ViewportConstructionArgs.ConfigKey = LayoutName;
    ViewportConstructionArgs.ParentLayout = ParentLayout.Pin();
    ViewportConstructionArgs.bRealtime = true;
    ViewportWidget = SNew( SStoryboardPreviewViewport, ViewportConstructionArgs, SharedThis(this) )
        .LevelEditorViewportClient(ViewportClient)
        .ParentLevelEditor(InArgs._ParentLevelEditor);

    ViewportWidget->SetStoryboardLevelViewport( SharedThis( this ) );
    ViewportClient->SetViewportWidget(ViewportWidget);
    ViewportClient->SetStoryboardLevelViewport(SharedThis(this));

    // Automatically engage game-view to hide editor only sprites. This needs to be done
    // after the Viewport Client and Widget are constructed as they reset the view to defaults
    // as part of their initialization.
    ViewportClient->SetGameView(true);

    TypeInterfaceProxy = MakeShareable( new FTypeInterfaceProxy );

    FLevelEditorSequencerIntegration::Get().GetOnSequencersChanged().AddSP( this, &SStoryboardLevelViewport::OnSequencerChanged );

    FLinearColor Gray(.3f, .3f, .3f, 1.f);

    // Created in the above CreateCommandList()
    //CommandList = MakeShared<FUICommandList>();

    // Ensure the commands are registered
    FStoryboardViewportCommands::Register();
    FEposSequenceEditorCommands::Register();

    OverlayWidget = SNew( SFilmOverlay ).Visibility( EVisibility::HitTestInvisible );

    // Register default overlays and bind overlay shortcuts to persistent objects so the shortcuts
    // continue to work after toolbar refreshes (e.g. after Save All) destroy transient SFilmOverlayOptions.
    SFilmOverlayOptions::RegisterDefaultOverlays();
    {
        const FStoryboardViewportCommands& Commands = FStoryboardViewportCommands::Get();
        TWeakPtr<SFilmOverlay> WeakOverlay = OverlayWidget;

        auto MakePrimaryAction = [WeakOverlay]( FName OverlayName ) -> FExecuteAction
            {
                return FExecuteAction::CreateLambda( [WeakOverlay, OverlayName]
                                                     {
                                                         if( TSharedPtr<SFilmOverlay> Pinned = WeakOverlay.Pin() )
                                                         {
                                                             Pinned->SetPrimaryFilmOverlay( OverlayName );
                                                         }
                                                     } );
            };

        auto MakeToggleAction = []( FName OverlayName ) -> FExecuteAction
            {
                return FExecuteAction::CreateLambda( [OverlayName]
                                                     {
                                                         if( const TSharedPtr<IFilmOverlay>* Overlay = UFilmOverlayToolkit2::GetToggleableFilmOverlays().Find( OverlayName ) )
                                                         {
                                                             if( Overlay->IsValid() )
                                                             {
                                                                 ( *Overlay )->SetEnabled( !( *Overlay )->IsEnabled() );
                                                             }
                                                         }
                                                     } );
            };

        CommandList->MapAction( Commands.Disabled, MakePrimaryAction( NAME_None ) );
        CommandList->MapAction( Commands.Grid3x3, MakePrimaryAction( FName( "Grid3x3" ) ) );
        CommandList->MapAction( Commands.Grid2x2, MakePrimaryAction( FName( "Grid2x2" ) ) );
        CommandList->MapAction( Commands.Crosshair, MakePrimaryAction( FName( "Crosshair" ) ) );
        CommandList->MapAction( Commands.Rabatment, MakePrimaryAction( FName( "Rabatment" ) ) );
        CommandList->MapAction( Commands.ActionSafe, MakeToggleAction( FName( "ActionSafe" ) ) );
        CommandList->MapAction( Commands.TitleSafe, MakeToggleAction( FName( "TitleSafe" ) ) );
        CommandList->MapAction( Commands.CustomSafe, MakeToggleAction( FName( "CustomSafe" ) ) );
        CommandList->MapAction( Commands.Letterbox, MakeToggleAction( FName( "LetterBox" ) ) );
    }

    ViewportClient->GetModeTools()->OnEditorModeIDChanged().AddSP( this, &SStoryboardLevelViewport::OnPickEditorModeChanged );

    //---

    DecoratedTransportControls = SNew(SHorizontalBox)
        + SHorizontalBox::Slot()
        [
            SNew(SSpacer)
        ]

        + SHorizontalBox::Slot()
        .AutoWidth()
        .Padding(5.f, 0.f)
        .VAlign(VAlign_Center)
        .HAlign(HAlign_Center)
        [
            SNew(SBorder)
            .Padding(0)
            .BorderImage(nullptr)
            .ForegroundColor(FAppStyle::Get().GetSlateColor("SelectionColor").GetColor(FWidgetStyle()))
            [
                SNew(SNonThrottledSpinBox<double>)
                .AddMetaData( FDriverMetaData::Id( FSlateDriverId::TimeBox ) )
                .TypeInterface(TypeInterfaceProxy)
                .Style(FAppStyle::Get(), "Sequencer.HyperlinkSpinBox")
                .Font(FAppStyle::Get().GetFontStyle("Sequencer.FixedFont"))
                .OnValueCommitted(this, &SStoryboardLevelViewport::OnTimeCommitted)
                .OnValueChanged(this, &SStoryboardLevelViewport::SetTime)
                .MinValue(TOptional<double>())
                .MaxValue(TOptional<double>())
                .OnEndSliderMovement(this, &SStoryboardLevelViewport::SetTime)
                .Value(this, &SStoryboardLevelViewport::GetTime)
                .ToolTipText(LOCTEXT("TimeLocalToCurrentSequence", "The current time of the sequence relative to the focused sequence."))
                .Delta_Lambda([this]()
                {
                    return UIData.OuterResolution.AsDecimal() * UIData.OuterPlayRate.AsInterval();
                })
                .LinearDeltaSensitivity(25)
                .MinDesiredWidth(this, &SStoryboardLevelViewport::GetPlayTimeMinDesiredWidth)
            ]
        ]

        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign(VAlign_Center)
        .HAlign(HAlign_Center)
        [
            SAssignNew(TransportControlsContainer, SBox)
        ]

        + SHorizontalBox::Slot()
        [
            SNew(SSpacer)
        ];

    //---

    mActorInteractivePickerWidget = SNew( SStoryboardInteractiveActorPicker )
        .ToolTipText( LOCTEXT( "PickButtonLabel", "Pick Actor from scene" ) )
        .OnBeginActorPickingMode_Lambda( [this]()
                                         {
                                             mStartStoryboardActorPicking = true;
                                         } )
        .OnGetAllowedClasses( FOnGetAllowedClasses::CreateSP( this, &SStoryboardLevelViewport::OnGetAllowedClassesForActorDistance ) )
        .OnShouldFilterActor( FOnShouldFilterActor::CreateSP( this, &SStoryboardLevelViewport::OnShouldFilterActorForActorDistance ) )
        .OnActorSelected( FOnActorSelected::CreateSP( this, &SStoryboardLevelViewport::OnActorSelectedForActorDistance ) );


    //-

    mActorPickerComboList = SNew( SComboButton )
        .ButtonStyle( FAppStyle::Get(), "PropertyEditor.AssetComboStyle" )
        .ForegroundColor( FAppStyle::GetColor( "PropertyEditor.AssetName.ColorAndOpacity" ) )
        .OnGetMenuContent( this, &SStoryboardLevelViewport::OnActorPickerListMenuContent )
        .OnMenuOpenChanged_Lambda( [this]( bool bOpen ) -> void
                                   {
                                       if( !bOpen )
                                       {
                                           mActorPickerComboList->SetMenuContent( SNullWidget::NullWidget );
                                       }
                                   } )
        .IsEnabled( true )
        .ContentPadding( 2.0f )
        //.ButtonContent()
        //[
        //    SNew( SHorizontalBox )

        //    + SHorizontalBox::Slot()
        //    .FillWidth( 1.0f )
        //    .VAlign( VAlign_Center )
        //    [
        //        SNew( SImage )
        //        .Image( FAppStyle::GetBrush( "Icons.EyeDropper" ) )
        //        .ColorAndOpacity( FSlateColor::UseForeground() )
        //    ]
        //]
        ;

    //---

    TSharedRef<SCheckBox> viewportCameraViewWidget = SNew( SCheckBox )
        .AddMetaData( FDriverMetaData::Id( FSlateDriverId::CameraViewLockCheckBox ) )
        .Style( FAppStyle::Get(), "ToggleButtonCheckbox" )
        .Type( ESlateCheckBoxType::ToggleButton )
        .IsChecked( this, &SStoryboardLevelViewport::AreCameraViewLocked )
        .OnCheckStateChanged( this, &SStoryboardLevelViewport::OnLockCameraViewClicked )
        .ToolTipText( this, &SStoryboardLevelViewport::GetLockCameraViewToolTip )
        [
            SNew( SBox )
            .VAlign( VAlign_Center ) // Only to not stretch the image inside the SCheckBox
            [
                SNew( SImage )
                .Image( FEposSequenceEditorStyle::Get().GetBrush( "Viewport.CameraView" ) )
            ]
        ];

    //---

    // It doesn't work, the option popup can't be displayed if the previous widget is from AddToolBarWidget()

    //FSlimHorizontalToolBarBuilder menu( nullptr, FMultiBoxCustomization::None );

    // The following option button WON'T be displayed -_-
    //menu.AddToolBarWidget( PropertyCustomizationHelpers::MakeInteractiveActorPicker(
    //    FOnGetAllowedClasses::CreateSP( this, &SStoryboardLevelViewport::OnGetAllowedClassesForActorDistance ),
    //    FOnShouldFilterActor::CreateSP( this, &SStoryboardLevelViewport::OnShouldFilterActorForActorDistance ),
    //    FOnActorSelected::CreateSP( this, &SStoryboardLevelViewport::OnActorSelectedForActorDistance ) ) );

    // The following option button WILL be displayed -_-
    ////menu.AddToolBarButton( FEposSequenceEditorCommands::Get().StoryboardViewportResetPanZoomRotate );

    //menu.AddComboButton(
    //    FUIAction(),
    //    FOnGetContent::CreateLambda( [this]()
    //                                 {
    //                                     return mActorPickerList.ToSharedRef();
    //                                 } ),
    //    LOCTEXT( "TextureOptions", "Options" ),
    //    LOCTEXT( "TextureOptionsToolTip", "Texture Options" ),
    //    TAttribute<FSlateIcon>(),
    //    true );

    //---

    const UEnum* scaleActorEnum = FindObject<UEnum>( nullptr, TEXT( "/Script/EposTracksEditor.EScaleActor" ) );

    mNoteSplitter = SNew( SSplitter )
        .Orientation( Orient_Vertical )
        .Style( FAppStyle::Get(), "SplitterDark" )
        .PhysicalSplitterHandleSize( 2.0f )
        .MinimumSlotHeight( 3 * 16.f ) // Roughly 3 lines (this is also used for the first (3D scene) part)
        + SSplitter::Slot()
        [
            SNew(SPreArrangedBox)
            .OnArrange(this, &SStoryboardLevelViewport::CacheDesiredViewportSize)
            [
                SNew(SVerticalBox)

                + SVerticalBox::Slot()
                [
                    SNew(SOverlay)

                    + SOverlay::Slot()
                    [
                        ViewportWidget.ToSharedRef()
                    ]

                    + SOverlay::Slot()
                    [
                        OverlayWidget.ToSharedRef()
                    ]

                    + SOverlay::Slot()
                    [
                        SAssignNew( mWidgetNotesAsOverlay, SNotesAsOverlay )
                        .AddMetaData( FDriverMetaData::Id( FSlateDriverId::NotesAsOverlay ) )
                        .Visibility_Lambda( [=]() { return ( GetMutableDefault<UEposSequenceEditorSettings>()->NoteSettings.DisplayNoteAsOverlay /*&& SStoryboardLevelViewport::GetVisibleWidgetIndex() == 0*/ ) ? EVisibility::HitTestInvisible : EVisibility::Collapsed; } )
                        .ListItemsSource( &mNotes )
                    ]
                ]

                + SVerticalBox::Slot()
                .AutoHeight()
                .HAlign(HAlign_Center)
                .Padding(10.f, 0.f)
                [
                    SAssignNew(ViewportControls, SBox)
                    .AddMetaData( FDriverMetaData::Id( FSlateDriverId::ViewportControls ) )
                    .Visibility(this, &SStoryboardLevelViewport::GetControlsVisibility)
                    .WidthOverride(this, &SStoryboardLevelViewport::GetDesiredViewportWidth)
                    .Padding(FMargin(0.f, 10.f, 0.f, 0.f))
                    [
                        SNew(SVerticalBox)

                        + SVerticalBox::Slot()
                        [
                            SNew(SHorizontalBox)
                            .AddMetaData( FDriverMetaData::Id( FSlateDriverId::SequenceInfos ) )
                            .Visibility_Lambda([](){ return GetMutableDefault<UEposSequenceEditorSettings>()->ViewportSettings.DisplaySequenceInfos ? EVisibility::Visible : EVisibility::Collapsed; })

                            + SHorizontalBox::Slot()
                            .HAlign(HAlign_Left)
                            [
                                SNew(SHorizontalBox)

                                + SHorizontalBox::Slot()
                                .HAlign(HAlign_Left)
                                .AutoWidth()
                                [
                                    SNew(STextBlock)
                                    .ColorAndOpacity(Gray)
                                    .Text_Lambda([this]{ return UIData.ShotName; })
                                    .ToolTipText(LOCTEXT("CurrentSequence", "The name of the currently evaluated sequence."))
                                ]

                                + SHorizontalBox::Slot()
                                .HAlign(HAlign_Right)
                                .AutoWidth()
                                .Padding(FMargin(5.f, 0.f, 0.f, 0.f))
                                [
                                    SNew(STextBlock)
                                    .ColorAndOpacity(Gray)
                                    .Text_Lambda([this] { return UIData.CameraName; })
                                    .ToolTipText(LOCTEXT("CurrentCamera", "The name of the current camera."))
                                ]

                                + SHorizontalBox::Slot()
                                .HAlign(HAlign_Right)
                                .AutoWidth()
                                .Padding(FMargin(5.f, 0.f, 0.f, 0.f))
                                [
                                    SNew(STextBlock)
                                    .ColorAndOpacity(Gray)
                                    .Text_Lambda([this] { return FText::Join( FText::FromString( TEXT(", ") ), UIData.SelectedAnimations ); })
                                    .ToolTipText(LOCTEXT("SelectedAnimations", "The name of all selected animations."))
                                ]
                            ]

                            + SHorizontalBox::Slot()
                            .HAlign(HAlign_Center)
                            .AutoWidth()
                            [
                                SNew(STextBlock)
                                .ColorAndOpacity(Gray)
                                .Text_Lambda([this] { return UIData.Filmback; })
                                .ToolTipText(LOCTEXT("CurrentFilmback", "The name of the current shot's filmback (the imaging area of the frame/sensor)."))
                            ]

                            + SHorizontalBox::Slot()
                            .HAlign(HAlign_Right)
                            [
                                SNew(STextBlock)
                                .Font(FAppStyle::Get().GetFontStyle("Sequencer.FixedFont"))
                                .ColorAndOpacity(Gray)
                                .Text_Lambda([this] { return UIData.LocalPlaybackTime; })
                                .ToolTipText(LOCTEXT("LocalPlaybackTime", "The current playback time relative to the currently evaluated sequence."))
                                .MinDesiredWidth( this, &SStoryboardLevelViewport::GetPlayTimeMinDesiredWidth )
                            ]
                        ]

                        + SVerticalBox::Slot()
                        .AutoHeight()
                        .HAlign(HAlign_Center)
                        .Padding(0, 5, 0, 2)
                        [
                            SNew( SWidgetSwitcher )
                            .AddMetaData( FDriverMetaData::Id( FSlateDriverId::ActorControls ) )
                            .Visibility_Lambda([](){ return GetMutableDefault<UEposSequenceEditorSettings>()->ViewportSettings.DisplayActorControls ? EVisibility::Visible : EVisibility::Collapsed; })
                            .WidgetIndex( this, &SStoryboardLevelViewport::GetScaleVisibleWidgetIndex )

                            + SWidgetSwitcher::Slot()
                            [
                                SNew( SHorizontalBox )
                                .Visibility( this, &SStoryboardLevelViewport::GetMoveAndScaleActorVisibility )

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                .VAlign(VAlign_Center)
                                .Padding( 10, 0 )
                                [
                                    SNew(STextBlock)
                                    .ColorAndOpacity(Gray)
                                    .Text_Lambda([this] { return FText::Format( LOCTEXT( "ActorDistanceLabel", "{0} Distance" ), mActorToMove.IsValid() ? FText::FromString( mActorToMove->GetActorLabel() ) : FText::GetEmpty() ); })
                                ]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                [
                                    SNew( SSpinBox<float> )
                                    .AddMetaData( FDriverMetaData::Id( FSlateDriverId::ActorDistanceBox ) )
                                    .ToolTipText( LOCTEXT( "ActorDistanceTooltip", "Modify the distance between the selected actor and its parent camera." ) )
                                    .Justification( ETextJustify::Right )
                                    .MinDesiredWidth( 50.f )
                                    .MinFractionalDigits( 2 )
                                    .MaxFractionalDigits( 2 )
                                    .PreventThrottling( true ) // To refresh the viewport during value change
                                    .Delta( 1.f )
                                    .SliderExponent( 0.8f )
                                    // see comment in EndMoveAndScaleActorDistanceTransaction()
                                    // 0 is not a valid value, but it is managed (or to be more accurate, it would be "not managed")
                                    // via ShotSequenceTools::CanMoveAndScaleActor()
                                    // so this value can natively not being set via all delegates
                                    //
                                    // and if something like 0.0001f is used, once this value is set,
                                    // then, when dragging to increase, all values would be 120.0001f
                                    .MinValue( 0.f )
                                    .MinSliderValue( 0.f )
                                    .Value( this, &SStoryboardLevelViewport::GetMoveAndScaleActorDistance )
                                    .OnBeginSliderMovement( this, &SStoryboardLevelViewport::BeginMoveAndScaleActorDistanceTransaction )
                                    .OnValueChanged( this, &SStoryboardLevelViewport::SetMoveAndScaleActorDistanceInteractive )
                                    .OnEndSliderMovement( this, &SStoryboardLevelViewport::EndMoveAndScaleActorDistanceTransaction )
                                    .OnValueCommitted( this, &SStoryboardLevelViewport::SetMoveAndScaleActorDistanceCommitted )
                                ]

                                //+ SHorizontalBox::Slot()
                                //.AutoWidth()
                                //.HAlign( HAlign_Fill )
                                //[
                                //    menu.MakeWidget()
                                //]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                [
                                    mActorInteractivePickerWidget.ToSharedRef()
                                ]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                [
                                    mActorPickerComboList.ToSharedRef()
                                ]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                .VAlign( VAlign_Center )
                                .Padding( 10, 0 )
                                [
                                    SNew(SSeparator)
                                    .Orientation( EOrientation::Orient_Vertical )
                                ]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                [
                                    SNew( SEnumComboBox, scaleActorEnum )
                                    .CurrentValue( this, &SStoryboardLevelViewport::GetScaleActorType )
                                    //.ButtonStyle( FAppStyle::Get(), "FlatButton.Light" )
                                    //.ContentPadding( FMargin( 2, 0 ) )
                                    //.Font( FAppStyle::Get().GetFontStyle( "Sequencer.AnimationOutliner.RegularFont" ) )
                                    .OnEnumSelectionChanged( this, &SStoryboardLevelViewport::OnScaleActorTypeChanged )
                                    .ToolTipText( LOCTEXT( "ActorScaleTooltip", "Scale the actor accordingly to its parent camera." ) )
                                ]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                .VAlign( VAlign_Center )
                                .Padding( 10, 0 )
                                [
                                    SNew(SSeparator)
                                    .Orientation( EOrientation::Orient_Vertical )
                                ]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                [
                                    SNew( SButton )
                                    .AddMetaData( FDriverMetaData::Id( FSlateDriverId::ActorDistanceFitButton ) )
                                    .VAlign( VAlign_Center )
                                    .OnClicked( this, &SStoryboardLevelViewport::OnFitActorToCameraView )
                                    .ToolTipText( LOCTEXT( "ActorFitToCameraViewTooltip", "Fit the actor to 100% of its parent camera view." ) )
                                    [
                                        SNew( SImage )
                                        .Image( FEposSequenceEditorStyle::Get().GetBrush( "Viewport.FitToCameraView" ) )
                                    ]
                                ]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                .VAlign( VAlign_Center )
                                .Padding( 10, 0 )
                                [
                                    SNew(SSeparator)
                                    .Orientation( EOrientation::Orient_Vertical )
                                ]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                [
                                    viewportCameraViewWidget
                                ]
                            ]

                            + SWidgetSwitcher::Slot()
                            [
                                SNew( SHorizontalBox )
                                .Visibility( this, &SStoryboardLevelViewport::GetCameraFocalLengthVisibility )

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                .VAlign(VAlign_Center)
                                .Padding( 10, 0 )
                                [
                                    SNew(STextBlock)
                                    .ColorAndOpacity(Gray)
                                    .Text_Lambda([this] { return FText::Format( LOCTEXT( "CameraFocalLengthLabel", "{0} Focal Length" ), mCameraToFocalLength.IsValid() ? FText::FromString( mCameraToFocalLength->GetActorLabel() ) : FText::GetEmpty() ); })
                                ]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                [
                                    SNew( SSpinBox<float> )
                                    .AddMetaData( FDriverMetaData::Id( FSlateDriverId::FocalLengthBox ) )
                                    .ToolTipText( LOCTEXT( "CameraFocalLengthTooltip", "Modify the current focal length of the camera." ) )
                                    .Justification( ETextJustify::Right )
                                    .MinDesiredWidth( 50.f )
                                    .MinFractionalDigits( 0 )
                                    .MaxFractionalDigits( 2 )
                                    .PreventThrottling( true ) // To refresh the viewport during value change
                                    .Delta( 1.f )
                                    .SliderExponent( 0.8f )
                                    .Value( this, &SStoryboardLevelViewport::GetCameraFocalLength )
                                    .OnBeginSliderMovement( this, &SStoryboardLevelViewport::BeginCameraFocalLengthTransaction )
                                    .OnValueChanged( this, &SStoryboardLevelViewport::SetCameraFocalLengthInteractive )
                                    .OnEndSliderMovement( this, &SStoryboardLevelViewport::EndCameraFocalLengthTransaction )
                                    .OnValueCommitted( this, &SStoryboardLevelViewport::SetCameraFocalLengthCommitted )
                                ]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                .VAlign( VAlign_Center )
                                .Padding( 10, 0 )
                                [
                                    SNew( SSeparator )
                                    .Orientation( EOrientation::Orient_Vertical )
                                ]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                [
                                    SNew( SEnumComboBox, scaleActorEnum )
                                    .CurrentValue( this, &SStoryboardLevelViewport::GetScaleActorType )
                                    //.ButtonStyle( FAppStyle::Get(), "FlatButton.Light" )
                                    //.ContentPadding( FMargin( 2, 0 ) )
                                    //.Font( FAppStyle::Get().GetFontStyle( "Sequencer.AnimationOutliner.RegularFont" ) )
                                    .OnEnumSelectionChanged( this, &SStoryboardLevelViewport::OnScaleActorTypeChanged )
                                    .ToolTipText( LOCTEXT( "ActorScaleTooltip", "Scale the actor accordingly to its parent camera." ) )
                                ]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                .VAlign( VAlign_Center )
                                .Padding( 10, 0 )
                                [
                                    SNew(SSeparator)
                                    .Orientation( EOrientation::Orient_Vertical )
                                ]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                [
                                    SNew( SButton )
                                    .AddMetaData( FDriverMetaData::Id( FSlateDriverId::FocalLengthFitButton ) )
                                    .VAlign( VAlign_Center )
                                    .OnClicked( this, &SStoryboardLevelViewport::OnFitActorToCameraView )
                                    .ToolTipText( LOCTEXT( "ActorFitToCameraViewTooltip", "Fit the actor to 100% of its parent camera view." ) )
                                    [
                                        SNew( SImage )
                                        .Image( FEposSequenceEditorStyle::Get().GetBrush( "Viewport.FitToCameraView" ) )
                                    ]
                                ]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                .VAlign( VAlign_Center )
                                .Padding( 10, 0 )
                                [
                                    SNew(SSeparator)
                                    .Orientation( EOrientation::Orient_Vertical )
                                ]

                                + SHorizontalBox::Slot()
                                .AutoWidth()
                                [
                                    viewportCameraViewWidget
                                ]
                            ]
                        ]
                    ]
                ]
            ]
        ]

        + SSplitter::Slot()
        .Value( 0.1 )
        [
            SAssignNew( mWidgetNotesInViewport, SNotesInViewport )
            .AddMetaData( FDriverMetaData::Id( FSlateDriverId::NotesInViewport ) )
            .Visibility_Lambda( [this]() { return ( GetMutableDefault<UEposSequenceEditorSettings>()->NoteSettings.DisplayNoteInViewport && SStoryboardLevelViewport::GetVisibleWidgetIndex() == 0 ) ? EVisibility::Visible : EVisibility::Collapsed; } )
            .ListItemsSource( &mNotes )
        ];

    //---

    TSharedRef<SWidget> ToolBar = SNew(SHorizontalBox)
        .Visibility_Lambda([] { return GLevelEditorModeTools().IsViewportUIHidden() ? EVisibility::Hidden : EVisibility::SelfHitTestInvisible; })
        + SHorizontalBox::Slot()
        [
            ViewportWidget->GetExternalViewportToolbar().ToSharedRef()
        ];

    TSharedRef<SWidget> ViewportAndToolBar =
            SNew(SVerticalBox)

            // Toolbar
            + SVerticalBox::Slot()
            //.Padding(5.f)
            .AutoHeight()
            [
                ToolBar
            ]

            + SVerticalBox::Slot()
            //.Padding( 5.f, 0.f )
            [
                mNoteSplitter.ToSharedRef()
            ];

    // clang-format off
    TSharedRef<SWidget> MainViewport = SNew(SBorder)
        .BorderImage(FAppStyle::Get().GetBrush("BlackBrush"))
        .ForegroundColor(Gray)
        .Padding(0)
        [
            SNew(SVerticalBox)

            // ScrollBar
            + SVerticalBox::Slot()
            [
                SNew(SHorizontalBox)

                // ScrollBar
                + SHorizontalBox::Slot()
                [
                    ViewportAndToolBar
                ]
                + SHorizontalBox::Slot()
                .AutoWidth()
                [
                    SAssignNew(mVerticalScrollBar, SScrollBar)
                    .AlwaysShowScrollbar(true)
                    .Thickness(FVector2D(10.f, 10.f))
                    .OnUserScrolled(this, &SStoryboardLevelViewport::OnVerticalScrollBarScrolled)
                    .PreventThrottling(true)
                ]
            ]

            + SVerticalBox::Slot()
            .AutoHeight()
            [
                SAssignNew(mHorizontalScrollBar, SScrollBar)
                    .Orientation( Orient_Horizontal )
                    .AlwaysShowScrollbar(true)
                    .Thickness(FVector2D(10.f, 10.f))
                    .OnUserScrolled(this, &SStoryboardLevelViewport::OnHorizontalScrollBarScrolled)
                    .PreventThrottling(true)
            ]

            // Timeline + playback
            + SVerticalBox::Slot()
            .Padding(5.f)
            .AutoHeight()
            [
                SNew(SWidgetSwitcher)
                .WidgetIndex(this, &SStoryboardLevelViewport::GetVisibleWidgetIndex)

                + SWidgetSwitcher::Slot()
                [
                    SNew(SVerticalBox)

                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(5.f)
                    [
                        SAssignNew(TransportRange, SStoryboardTransportRange)
                        .AddMetaData( FDriverMetaData::Id( FSlateDriverId::TransportRange ) )
                        .Visibility_Lambda([](){ return GetMutableDefault<UEposSequenceEditorSettings>()->ViewportSettings.DisplayPlaybackTrack ? EVisibility::Visible : EVisibility::Collapsed; })
                    ]

                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .Padding(5.f, 0.f)
                    [
                        SAssignNew(TimeRangeContainer, SBox)
                        .AddMetaData( FDriverMetaData::Id( FSlateDriverId::PlaybackControls ) )
                        .Visibility_Lambda([](){ return GetMutableDefault<UEposSequenceEditorSettings>()->ViewportSettings.DisplayPlaybackControls ? EVisibility::Visible : EVisibility::Collapsed; })
                    ]
                ]

                + SWidgetSwitcher::Slot()
                .VAlign(VAlign_Center)
                .HAlign(HAlign_Center)
                [
                    SNew(SBox)
                    .Padding(FMargin(5.f, 10.f))
                    [
                        SNew(STextBlock)
                        .ColorAndOpacity(Gray)
                        .Text(LOCTEXT("NoSequencerMessage", "No active Board/Shot Sequence Editor detected. Please edit a Board/Shot Sequence to enable full controls."))
                    ]
                ]
            ]
        ];
    // clang-format on

    //---

    ChildSlot
    [
        SNew(SOverlay)

        + SOverlay::Slot()
        [
            MainViewport
        ]

        +SOverlay::Slot()
        [
            SNew(SBorder)
            .BorderImage(ViewportWidget.Get(), &SStoryboardPreviewViewport::GetBorderBrush)
            .BorderBackgroundColor(ViewportWidget.Get(), &SStoryboardPreviewViewport::GetBorderColorAndOpacity)
            .Visibility(ViewportWidget.Get(), &SStoryboardPreviewViewport::GetBorderVisibility)
            .Padding(0.0f)
            .ShowEffectWhenDisabled( false )
        ]
    ];

    ViewportClient->UpdateCameraBounds();

    OnSequencerChanged();
}
END_SLATE_FUNCTION_BUILD_OPTIMIZATION

TArray<TSharedRef<SStoryboardLevelViewport>>
SStoryboardLevelViewport::GetOpenViewports()
{
    using namespace UE::StoryboardViewport::Private;

    TArray<TSharedRef<SStoryboardLevelViewport>> Viewports;

    const TSharedPtr<ILevelEditor> LevelEditor = GetLevelEditor();
    if( !LevelEditor.IsValid() )
    {
        return Viewports;
    }

    for( const TSharedPtr<SLevelViewport>& LevelViewport : LevelEditor->GetViewports() )
    {
        if( const TSharedPtr<SStoryboardLevelViewport> Viewport = FindLiveViewport( LevelViewport ) )
        {
            Viewports.Add( Viewport.ToSharedRef() );
        }
    }

    return Viewports;
}

TSharedPtr<SLevelViewport>
SStoryboardLevelViewport::GetActiveLevelViewport()
{
    using namespace UE::StoryboardViewport::Private;
    const TSharedPtr<ILevelEditor> LevelEditor = GetLevelEditor();
    return LevelEditor.IsValid() ? LevelEditor->GetActiveViewportInterface() : nullptr;
}

TSharedPtr<SStoryboardLevelViewport>
SStoryboardLevelViewport::GetActiveViewport()
{
    return UE::StoryboardViewport::Private::FindLiveViewport( GetActiveLevelViewport() );
}

FName
SStoryboardLevelViewport::GetLevelViewportType( const TSharedPtr<SLevelViewport>& InLevelViewport )
{
    FName Type;

    if( !InLevelViewport.IsValid() )
    {
        return Type;
    }

    // The layout binds every registered type's activation command into the viewport's command list, checked for the current type
    const TSharedPtr<FUICommandList> CommandList = InLevelViewport->GetCommandList();
    FModuleManager::GetModuleChecked<FLevelEditorModule>( TEXT( "LevelEditor" ) ).IterateViewportTypes( [&Type, &CommandList]( const FName InTypeName, const FViewportTypeDefinition& InDefinition )
                                                                                                        {
                                                                                                            const FUIAction* const Action = InDefinition.ActivationCommand.IsValid()
                                                                                                                ? CommandList->GetActionForCommand( InDefinition.ActivationCommand ) : nullptr;
                                                                                                            if( Action && Action->GetCheckState() == ECheckBoxState::Checked )
                                                                                                            {
                                                                                                                Type = InTypeName;
                                                                                                            }
                                                                                                        } );

    return Type;
}

bool
SStoryboardLevelViewport::SetLevelViewportType( const TSharedPtr<SLevelViewport>& InLevelViewport, const FName InType )
{
    if( !InLevelViewport.IsValid() )
    {
        return false;
    }

    // The command is found first so the layout rebuild it causes runs after the registered types have been iterated
    TSharedPtr<FUICommandInfo> ActivationCommand;
    FModuleManager::GetModuleChecked<FLevelEditorModule>( TEXT( "LevelEditor" ) ).IterateViewportTypes(
        [&ActivationCommand, InType]( const FName InTypeName, const FViewportTypeDefinition& InDefinition )
        {
            if( InTypeName == InType )
            {
                ActivationCommand = InDefinition.ActivationCommand;
            }
        } );

    return ActivationCommand.IsValid()
        && InLevelViewport->GetCommandList()->TryExecuteAction( ActivationCommand.ToSharedRef() );
}

void
SStoryboardLevelViewport::CreateCommandList()
{
    CommandList = MakeShareable( new FOdysseyCommandList() );
    //CommandList = ViewportWidget->GetCommandList();

    CommandList->MapAction(
        FEposSequenceEditorCommands::Get().StoryboardViewportAdd10Rotate,
        FUIAction( FExecuteAction::CreateSP( this, &SStoryboardLevelViewport::AddViewportRotation, 10.f ) )
    );
    CommandList->MapAction(
        FEposSequenceEditorCommands::Get().StoryboardViewportSubstract10Rotate,
        FUIAction( FExecuteAction::CreateSP( this, &SStoryboardLevelViewport::AddViewportRotation, -10.f ) )
    );

    for( auto command : FEposSequenceEditorCommands::Get().StoryboardViewportSetRotationX )
    {
        CommandList->MapAction(
            command.Value,
            FUIAction(
                FExecuteAction::CreateLambda(
                    [this, command]()
                    {
                        ViewportClient->GetZoomController().SetRotation(float( command.Key ));
                    }
                ),
                FCanExecuteAction(),
                FIsActionChecked::CreateSP( this, &SStoryboardLevelViewport::IsViewportRotationChecked, float( command.Key ) )
            )
        );
    }

    CommandList->MapAction(
        FEposSequenceEditorCommands::Get().StoryboardViewportAdd10Zoom,
        FUIAction( FExecuteAction::CreateSP( this, &SStoryboardLevelViewport::AddViewportZoom, 0.1f ) )
    );
    CommandList->MapAction(
        FEposSequenceEditorCommands::Get().StoryboardViewportSubstract10Zoom,
        FUIAction( FExecuteAction::CreateSP( this, &SStoryboardLevelViewport::AddViewportZoom, -0.1f ) )
    );
    CommandList->MapAction(
        FEposSequenceEditorCommands::Get().StoryboardViewportResetPanZoomRotate,
        FUIAction(
            FExecuteAction::CreateLambda(
                [this]()
                {
                    ViewportClient->GetZoomController().Reset();
                }
            )
        )
    );

    for( auto command : FEposSequenceEditorCommands::Get().StoryboardViewportSetZoomX )
    {
        CommandList->MapAction(
            command.Value,
            FUIAction(
                FExecuteAction::CreateLambda(
                    [this, command]()
                    {
                        ViewportClient->GetZoomController().SetZoom(float( command.Key ));
                    }
                ),
                FCanExecuteAction(),
                FIsActionChecked::CreateSP( this, &SStoryboardLevelViewport::IsViewportZoomChecked, float( command.Key ) )
            )
        );
    }

    // Ensure the commands are registered
    FStoryboardViewportCommands::Register();
    //FLevelSequenceEditorCommands::Register(); //TODO: !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
}

FText
SStoryboardLevelViewport::GetRotationLabel()
{
    return LOCTEXT( "ViewportRotationLabel", "Rotation" );
}

FText
SStoryboardLevelViewport::GetRotationTooltip()
{
    return LOCTEXT( "ViewportRotationTooltip", "Change the viewport rotation." );
}


TSharedRef<SWidget>
SStoryboardLevelViewport::CreateRotationWidget()
{
    return
        // clang-format off
        SNew( SBox )
        .HAlign( HAlign_Right )
        [
            SNew( SComboButton )
            .ComboButtonStyle(FEposSequenceEditorStyle::Get(), "Viewport.Toolbar.SpinBox.ComboButton")
            .ButtonStyle(FEposSequenceEditorStyle::Get(), "Viewport.Toolbar.SpinBox.Button")
            //.ButtonStyle(FAppStyle::Get(), "NoBorder")
            .ForegroundColor(FSlateColor::UseStyle())
            .ToolTipText( GetRotationTooltip() )
            .OnGetMenuContent( this, &SStoryboardLevelViewport::OnGetViewportRotationMenuContent )
            .ContentPadding(FMargin(2))
            .ButtonContent()
            [
                SNew( SSpinBox<float> )
                .AddMetaData( FDriverMetaData::Id( FSlateDriverId::RotationBox ) )
                .Style(FEposSequenceEditorStyle::Get(), "Viewport.Toolbar.SpinBox")
                .TypeInterface( MakeShareable( new TNumericUnitTypeInterface<float>( EUnit::Degrees ) ) )
                .MinDesiredWidth( 65 )
                .Justification( ETextJustify::Right )
                .ToolTipText( GetRotationTooltip() )
                .PreventThrottling( true ) // To refresh the viewport during value change
                .LinearDeltaSensitivity( 15 )  // If we're an unbounded spinbox, what value do we divide mouse movement by before multiplying by Delta. Requires Delta to be set.
                .Delta( 1 )
                .SliderExponent( 0.8f ) // Can't work properly if the following options are in use :  .LinearDeltaSensitivity .MinValue .MaxValue
                .MinFractionalDigits( 2 )
                .MaxFractionalDigits( 2 )
                .OnValueCommitted_Lambda( [this] ( float Value, ETextCommit::Type) { ViewportClient->GetZoomController().SetRotation(Value); } )
                .OnValueChanged_Lambda( [this] ( float Value) { ViewportClient->GetZoomController().SetRotation(Value); } )
                .Value_Lambda( [this] () { return ViewportClient->GetZoomController().GetRotation(); } )
            ]
        ];
        // clang-format on
}

FText
SStoryboardLevelViewport::GetZoomLabel()
{
    return LOCTEXT( "ViewportZoomLabel", "Zoom" );
}

FText
SStoryboardLevelViewport::GetZoomTooltip()
{
    return LOCTEXT( "ViewportZoomTooltip", "Change the viewport zoom." );
}


TSharedRef<SWidget>
SStoryboardLevelViewport::CreateZoomWidget()
{
    return
        // clang-format off
        SNew( SBox )
        .HAlign( HAlign_Right )
        [
            SNew( SComboButton )
            .ComboButtonStyle(FEposSequenceEditorStyle::Get(), "Viewport.Toolbar.SpinBox.ComboButton")
            .ButtonStyle(FEposSequenceEditorStyle::Get(), "Viewport.Toolbar.SpinBox.Button")
            .ForegroundColor(FSlateColor::UseStyle())
            .ToolTipText( GetZoomTooltip() )
            .OnGetMenuContent( this, &SStoryboardLevelViewport::OnGetViewportZoomMenuContent )
            .ContentPadding(FMargin(2))
            .ButtonContent()
            [
                SNew( SSpinBox<float> )
                .AddMetaData( FDriverMetaData::Id( FSlateDriverId::ZoomBox ) )
                .Style(FEposSequenceEditorStyle::Get(), "Viewport.Toolbar.SpinBox")
                .TypeInterface( MakeShareable( new TNumericUnitTypeInterface<float>( EUnit::Percentage ) ) )
                .MinDesiredWidth( 65 )
                .Justification( ETextJustify::Right )
                .ToolTipText( GetZoomTooltip() )
                .PreventThrottling( true ) // To refresh the viewport during value change
                .Delta( 1 )
                .SliderExponent( 0.8f ) // Can't work properly if the following options are in use :  .LinearDeltaSensitivity .MinValue .MaxValue
                .MinFractionalDigits( 2 )
                .MaxFractionalDigits( 2 )
                .OnValueCommitted_Lambda( [this] ( float Value, ETextCommit::Type) { ViewportClient->GetZoomController().SetZoom(Value / 100.f); } )
                .OnValueChanged_Lambda( [this] ( float Value) { ViewportClient->GetZoomController().SetZoom(Value / 100.f); } )
                .Value_Lambda( [this] () { return ViewportClient->GetZoomController().GetZoom() * 100.f; } )
            ]
        ];
        // clang-format on
}

TSharedRef<SWidget>
SStoryboardLevelViewport::NoteSettingsGetMenuContent()
{
    FMenuBuilder menuBuilder( true, nullptr );

    auto ExecuteDisplayNoteInViewport = [=]()
    {
        GetMutableDefault<UEposSequenceEditorSettings>()->NoteSettings.DisplayNoteInViewport = !GetMutableDefault<UEposSequenceEditorSettings>()->NoteSettings.DisplayNoteInViewport;
    };

    auto IsDisplayNoteInViewport = [=]() -> bool
    {
        return GetMutableDefault<UEposSequenceEditorSettings>()->NoteSettings.DisplayNoteInViewport;
    };

    menuBuilder.AddMenuEntry( LOCTEXT( "note-settings.display-in-viewport-label", "Display notes in viewport" ),
                              LOCTEXT( "note-settings.display-in-viewport-tooltip", "Display the notes at the current frame under the 3D scene." ),
                              FSlateIcon(),
                              FUIAction( FExecuteAction::CreateLambda( ExecuteDisplayNoteInViewport ),
                                         FCanExecuteAction(),
                                         FIsActionChecked::CreateLambda( IsDisplayNoteInViewport ) ),
                              NAME_None,
                              EUserInterfaceActionType::ToggleButton );

    //

    auto ExecuteDisplayNoteAsOverlay = [=]()
    {
        GetMutableDefault<UEposSequenceEditorSettings>()->NoteSettings.DisplayNoteAsOverlay = !GetMutableDefault<UEposSequenceEditorSettings>()->NoteSettings.DisplayNoteAsOverlay;
    };

    auto IsDisplayNoteAsOverlay = [=]() -> bool
    {
        return GetMutableDefault<UEposSequenceEditorSettings>()->NoteSettings.DisplayNoteAsOverlay;
    };

    menuBuilder.AddMenuEntry( LOCTEXT( "note-settings.display-as-overlay-label", "Display notes as overlay" ),
                              LOCTEXT( "note-settings.display-as-overlay-tooltip", "Display the notes at the current frame on the 3D scene." ),
                              FSlateIcon(),
                              FUIAction( FExecuteAction::CreateLambda( ExecuteDisplayNoteAsOverlay ),
                                         FCanExecuteAction(),
                                         FIsActionChecked::CreateLambda( IsDisplayNoteAsOverlay ) ),
                              NAME_None,
                              EUserInterfaceActionType::ToggleButton );

    return menuBuilder.MakeWidget();
}

TSharedPtr<SLevelViewport> SStoryboardLevelViewport::GetLevelViewport() const
{
    return ViewportWidget;
}

int32 SStoryboardLevelViewport::GetVisibleWidgetIndex() const
{
    return mCurrentSquencer.IsValid() ? 0 : 1;
}

EVisibility SStoryboardLevelViewport::GetControlsVisibility() const
{
    return mCurrentSquencer.IsValid() ? EVisibility::Visible : EVisibility::Collapsed;
}

TOptional<double> SStoryboardLevelViewport::GetMinTime() const
{
    ISequencer* Sequencer = GetSequencer();
    if (Sequencer)
    {
        FFrameRate   PlayRate      = Sequencer->GetLocalTime().Rate;
        UMovieScene* MovieScene    = Sequencer->GetFocusedMovieSceneSequence()->GetMovieScene();
        double       TimeInSeconds = MovieScene->GetEditorData().WorkStart;

        return (TimeInSeconds*PlayRate).GetFrame().Value;
    }
    return TOptional<double>();
}

TOptional<double> SStoryboardLevelViewport::GetMaxTime() const
{
    ISequencer* Sequencer = GetSequencer();
    if (Sequencer)
    {
        FFrameRate   PlayRate      = Sequencer->GetLocalTime().Rate;
        UMovieScene* MovieScene    = Sequencer->GetFocusedMovieSceneSequence()->GetMovieScene();
        double       TimeInSeconds = MovieScene->GetEditorData().WorkEnd;

        return (TimeInSeconds*PlayRate).GetFrame().Value;
    }
    return TOptional<double>();
}

void SStoryboardLevelViewport::OnTimeCommitted(double Value, ETextCommit::Type)
{
    SetTime(Value);
}

void SStoryboardLevelViewport::SetTime(double Value)
{
    // Clamp the value as the UI can't due to needing an unbounded spinbox for value-change-rate purposes.
    Value = FMath::Clamp(Value, GetMinTime().GetValue(), GetMaxTime().GetValue());

    ISequencer* Sequencer = GetSequencer();
    if (Sequencer)
    {
        FFrameRate SequencerPlayRate = Sequencer->GetLocalTime().Rate;
        Sequencer->SetLocalTime(FFrameTime::FromDecimal(Value));
    }
}

double SStoryboardLevelViewport::GetTime() const
{
    ISequencer* Sequencer = GetSequencer();
    if (Sequencer)
    {
        return Sequencer->GetLocalTime().Time.GetFrame().Value;
    }
    return 0;
}

float SStoryboardLevelViewport::GetPlayTimeMinDesiredWidth() const
{
    ISequencer* Sequencer = GetSequencer();
    if (Sequencer)
    {
        TRange<double> ViewRange = Sequencer->GetViewRange();

        FString LowerBoundStr = Sequencer->GetNumericTypeInterface()->ToString(ViewRange.GetLowerBoundValue());
        FString UpperBoundStr = Sequencer->GetNumericTypeInterface()->ToString(ViewRange.GetUpperBoundValue());

        // Always measure with the negative and subframe indicator so that the size doesn't change when there is and isn't a subframe
        if( !LowerBoundStr.Contains( TEXT( "*" ) ) )
        {
            LowerBoundStr += TEXT( "*" );
        }
        if( !LowerBoundStr.Contains( TEXT( "-" ) ) )
        {
            LowerBoundStr += TEXT( "-" );
        }
        if( !UpperBoundStr.Contains( TEXT( "*" ) ) )
        {
            UpperBoundStr += TEXT( "*" );
        }
        if( !UpperBoundStr.Contains( TEXT( "-" ) ) )
        {
            UpperBoundStr += TEXT( "-" );
        }

        const FSlateFontInfo PlayTimeFont = FAppStyle::Get().GetFontStyle("Sequencer.FixedFont");

        const TSharedRef< FSlateFontMeasure > FontMeasureService = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

        FVector2D LowerTextSize = FontMeasureService->Measure(LowerBoundStr, PlayTimeFont);
        FVector2D UpperTextSize = FontMeasureService->Measure(UpperBoundStr, PlayTimeFont);

        return FMath::Max(LowerTextSize.X, UpperTextSize.X);
    }

    return 0.f;
}

void SStoryboardLevelViewport::CacheDesiredViewportSize(const FGeometry& AllottedGeometry)
{
    FVector2D AllowableSpace = AllottedGeometry.GetLocalSize();
    AllowableSpace.Y -= ViewportControls->GetVisibility().IsVisible() ? ViewportControls->GetDesiredSize().Y : 0.f;

    if (ViewportClient->IsAspectRatioConstrained() && ViewportClient->AspectRatio > 0)
    {
        const double MinSize = FMath::Min( AllowableSpace.X / (double)ViewportClient->AspectRatio, AllowableSpace.Y );
        DesiredViewportSize = FVector2D( (double)ViewportClient->AspectRatio * MinSize, MinSize );
    }
    else
    {
        DesiredViewportSize = AllowableSpace;
    }
}

FOptionalSize SStoryboardLevelViewport::GetDesiredViewportWidth() const
{
    return DesiredViewportSize.X;
}

FOptionalSize SStoryboardLevelViewport::GetDesiredViewportHeight() const
{
    return DesiredViewportSize.Y;
}

//---

FReply
SStoryboardLevelViewport::OnViewportResetTransformButtonClicked()
{
    ViewportClient->GetZoomController().Reset();
    return FReply::Handled();
}

void
SStoryboardLevelViewport::AddViewportRotation( float iDeltaRotation )
{
    ViewportClient->GetZoomController().SetRotation( ViewportClient->GetZoomController().GetRotation() + iDeltaRotation );
}

bool
SStoryboardLevelViewport::IsViewportRotationChecked( float iRotation )
{
    return FMath::IsNearlyEqual( ViewportClient->GetZoomController().GetRotation(), iRotation );
}

TSharedRef<SWidget>
SStoryboardLevelViewport::OnGetViewportRotationMenuContent() const
{
    // create zoom menu
    FMenuBuilder ViewportRotationMenuBuilder( true, CommandList );
    {
        TNumericUnitTypeInterface<int> degrees( EUnit::Degrees );

        ViewportRotationMenuBuilder.BeginSection( NAME_None, LOCTEXT( "storyboard-viewport-add-rotation-section", "Add Viewport Rotation" ) );
        ViewportRotationMenuBuilder.AddMenuEntry( FEposSequenceEditorCommands::Get().StoryboardViewportAdd10Rotate, NAME_None, FText::FromString( TEXT( "+" ) + degrees.ToString( 10 ) ) );
        ViewportRotationMenuBuilder.AddMenuEntry( FEposSequenceEditorCommands::Get().StoryboardViewportSubstract10Rotate, NAME_None, FText::FromString( degrees.ToString( -10 ) ) );
        ViewportRotationMenuBuilder.EndSection();

        ViewportRotationMenuBuilder.BeginSection( NAME_None, LOCTEXT( "storyboard-viewport-set-rotation-section", "Set Viewport Rotation" ) );
        for( auto command : FEposSequenceEditorCommands::Get().StoryboardViewportSetRotationX )
        {
            ViewportRotationMenuBuilder.AddMenuEntry( command.Value, NAME_None, FText::FromString( degrees.ToString( command.Key ) ) );
        }
        ViewportRotationMenuBuilder.EndSection();
    }

    return ViewportRotationMenuBuilder.MakeWidget();
}

//---

void
SStoryboardLevelViewport::AddViewportZoom( float iDeltaZoom )
{
    ViewportClient->GetZoomController().SetZoom(ViewportClient->GetZoomController().GetZoom() + iDeltaZoom);
}

bool
SStoryboardLevelViewport::IsViewportZoomChecked( float iZoom )
{
    return FMath::IsNearlyEqual( ViewportClient->GetZoomController().GetZoom(), iZoom );
}

TSharedRef<SWidget>
SStoryboardLevelViewport::OnGetViewportZoomMenuContent() const
{
    // create zoom menu
    FMenuBuilder ViewportZoomMenuBuilder( true, CommandList );
    {
        TNumericUnitTypeInterface<int> percentage( EUnit::Percentage );

        ViewportZoomMenuBuilder.BeginSection( NAME_None, LOCTEXT( "storyboard-viewport-add-zoom-section", "Add Viewport Zoom" ) );
        ViewportZoomMenuBuilder.AddMenuEntry( FEposSequenceEditorCommands::Get().StoryboardViewportAdd10Zoom, NAME_None, FText::FromString( TEXT( "+" ) + percentage.ToString( 10 ) ) );
        ViewportZoomMenuBuilder.AddMenuEntry( FEposSequenceEditorCommands::Get().StoryboardViewportSubstract10Zoom, NAME_None, FText::FromString( percentage.ToString( -10 ) ) );
        ViewportZoomMenuBuilder.EndSection();

        ViewportZoomMenuBuilder.BeginSection( NAME_None, LOCTEXT( "storyboard-viewport-set-zoom-section", "Set Viewport Zoom" ) );
        for( auto command : FEposSequenceEditorCommands::Get().StoryboardViewportSetZoomX )
        {
            ViewportZoomMenuBuilder.AddMenuEntry( command.Value, NAME_None, FText::FromString( percentage.ToString( FMath::RoundToInt32(command.Key * 100.f) ) ) );
        }
        ViewportZoomMenuBuilder.EndSection();
    }

    return ViewportZoomMenuBuilder.MakeWidget();
}

//---

void
SStoryboardLevelViewport::UpdateScrollBars()
{
    FVector2D size = ViewportClient->GetViewportGeometry().WidgetSize;
    const FStoryboardVisibleArea& visibleArea = ViewportClient->GetZoomedVisibleArea();

    FVector2D topLeft = visibleArea.TopLeft;
    FVector2D topRight = visibleArea.TopRight;
    FVector2D bottomLeft = visibleArea.BottomLeft;
    FVector2D bottomRight = visibleArea.BottomRight;

    ::UE::Geometry::FPolygon2d polygon(
        {
            topLeft,
            topRight,
            bottomRight,
            bottomLeft,
        }
    );

    ::UE::Geometry::FAxisAlignedBox2d bounds = polygon.Bounds();

    if (size.X + bounds.Width() == 0.f || size.Y + bounds.Height()  == 0.f)
        return;

    float offsetX = FMath::Clamp((1.0f - bounds.Max.X / (size.X + bounds.Width())) * ScrollbarSpaceRatio, 0.f, ScrollbarSpaceRatio);
    float offsetY = FMath::Clamp((1.0f - bounds.Max.Y / (size.Y + bounds.Height())) * ScrollbarSpaceRatio, 0.f, ScrollbarSpaceRatio);
    mHorizontalScrollBar->SetState(offsetX, ScrollbarThumbRatio);
    mVerticalScrollBar->SetState(offsetY, ScrollbarThumbRatio);
}

FVector2D
SStoryboardLevelViewport::GetTranslationFromSlidersOffsets( float InScrollOffsetFractionX, float InScrollOffsetFractionY )
{

    FVector2D size = ViewportClient->GetViewportGeometry().WidgetSize;
    const FStoryboardVisibleArea& visibleArea = ViewportClient->GetZoomedVisibleArea();

    FVector2D topLeft = visibleArea.TopLeft;
    FVector2D topRight = visibleArea.TopRight;
    FVector2D bottomLeft = visibleArea.BottomLeft;
    FVector2D bottomRight = visibleArea.BottomRight;

    ::UE::Geometry::FPolygon2d polygon(
        {
            topLeft,
            topRight,
            bottomRight,
            bottomLeft,
        }
    );

    ::UE::Geometry::FAxisAlignedBox2d bounds = polygon.Bounds();

    float centerX = (1.0f - (InScrollOffsetFractionX / ScrollbarSpaceRatio)) * (size.X + bounds.Width()) - bounds.Width() / 2.f - ViewportClient->GetViewportGeometry().WidgetSize.X / 2.f;
    float centerY = (1.0f - (InScrollOffsetFractionY / ScrollbarSpaceRatio)) * (size.Y + bounds.Height()) - bounds.Height() / 2.f - ViewportClient->GetViewportGeometry().WidgetSize.Y / 2.f;

    FVector2D center(centerX, centerY);

    //delta is expressed in percentage
    center /= ViewportClient->GetViewportGeometry().WidgetSize;

    //a movement from center of the screen to a extremity of the screen is a movement of 1.f
    //so we must multiply by 2 to match the pan amount with the mouse
    center *= 2.f;

    //Viewport offset is expressed with inverted X values
    //so we must invert mouse movement on X too
    center *= FVector2D(-1.f, 1.0f);

    return center;
}

void
SStoryboardLevelViewport::OnHorizontalScrollBarScrolled(float InScrollOffsetFraction)
{
    FVector2D translation = GetTranslationFromSlidersOffsets(InScrollOffsetFraction, mVerticalScrollBar->DistanceFromTop());
    ViewportClient->GetZoomController().SetPan(FVector2D(translation.X, ViewportClient->GetZoomController().GetPan().Y));
}


void
SStoryboardLevelViewport::OnVerticalScrollBarScrolled( float InScrollOffsetFraction )
{
    FVector2D translation = GetTranslationFromSlidersOffsets(mHorizontalScrollBar->DistanceFromTop(), InScrollOffsetFraction);
    ViewportClient->GetZoomController().SetPan(FVector2D(ViewportClient->GetZoomController().GetPan().X, translation.Y));
}

//---

int32
SStoryboardLevelViewport::GetScaleVisibleWidgetIndex() const
{
    if( GetCameraFocalLengthVisibility().IsVisible() )
        return 1;

    return 0;
}

EVisibility
SStoryboardLevelViewport::GetMoveAndScaleActorVisibility() const
{
    if( !mActorToMove.IsValid() )
        return EVisibility::Hidden;

    ACineCameraActor* camera = Cast<ACineCameraActor>( mActorToMove->GetAttachParentActor() );

    return ShotSequenceTools::CanMoveAndScaleActor( mActorToMove.Get(), camera ) ? EVisibility::Visible : EVisibility::Hidden;
}

float
SStoryboardLevelViewport::GetMoveAndScaleActorDistance() const
{
    if( !mActorToMove.IsValid() )
        return 0.f;

    ACineCameraActor* camera = Cast<ACineCameraActor>( mActorToMove->GetAttachParentActor() );

    if( !ShotSequenceTools::CanMoveAndScaleActor( mActorToMove.Get(), camera ) )
        return 0.f;

    float distance = camera->GetDistanceTo( mActorToMove.Get() );

    return distance;
}
void
SStoryboardLevelViewport::BeginMoveAndScaleActorDistanceTransaction()
{
    if( !mActorToMove.IsValid() )
        return;

    GEditor->BeginTransaction( LOCTEXT( "transaction.move-and-scale-actor-distance", "Move and Scale Actor Distance" ) );
}
void
SStoryboardLevelViewport::EndMoveAndScaleActorDistanceTransaction( float iNewDistance )
{
    if( !mActorToMove.IsValid() )
        return;

    // The slider is clamped from 0:
    // - GetMoveAndScaleActorDistance() is always positive (like 150)
    // - but never 0.f (as ShotSequenceTools::CanMoveAndScaleActor() return false in this case)
    // That's why a first check is done with 0 because GetMoveAndScaleActorDistance() can never return 0 but the slider does
    check( FMath::IsNearlyZero( iNewDistance ) || GetMoveAndScaleActorDistance() == iNewDistance );

    SetMoveAndScaleActorDistance( iNewDistance, false );

    GEditor->EndTransaction();
}

void
SStoryboardLevelViewport::SetMoveAndScaleActorDistanceInteractive( float iNewDistance )
{
    if( !mActorToMove.IsValid() )
        return;

    SetMoveAndScaleActorDistance( iNewDistance, true );
}

void
SStoryboardLevelViewport::SetMoveAndScaleActorDistanceCommitted( float iNewDistance, ETextCommit::Type iCommitType )
{
    if( iCommitType == ETextCommit::OnCleared )
        return;

    if( !mActorToMove.IsValid() )
        return;

    if( GetMoveAndScaleActorDistance() == iNewDistance )
        return;

    const FScopedTransaction transaction( LOCTEXT( "transaction.move-and-scale-actor-distance", "Move and Scale Actor Distance" ) );

    SetMoveAndScaleActorDistance( iNewDistance, false );
}


void
SStoryboardLevelViewport::SetMoveAndScaleActorDistance( float iNewDistance, bool iInteractive )
{
    check( mActorToMove.IsValid() );

    ACineCameraActor* camera = Cast<ACineCameraActor>( mActorToMove->GetAttachParentActor() );

    ShotSequenceTools::MoveAndScaleActor( mActorToMove.Get(), camera, iNewDistance, mScaleActorType, iInteractive ? nullptr : mCurrentSquencer.Pin() );
}

void
SStoryboardLevelViewport::OnPickEditorModeChanged( const FEditorModeID& iMode, bool bIsEntering )
{
    if( iMode != FBuiltinEditorModes::EM_ActorPicker )
        return;

    if( !mStartStoryboardActorPicking )
        return;

    if( bIsEntering )
    {
        HideAllActors<AOdysseyAnimationActor>();
    }
    else
    {
        ShowAllActors<AOdysseyAnimationActor>();
        mStartStoryboardActorPicking = false;
    }
}

template<typename T>
void
SStoryboardLevelViewport::HideAllActors()
{
    UWorld* world = ViewportClient->GetWorld();
    for( TActorIterator<T> it( world ); it; ++it )
    {
        T* actor = *it;

        if( actor->IsHiddenEd() )
            continue;

        actor->SetIsTemporarilyHiddenInEditor( true );
        mActorsTemporaryHidden.Add( actor );
    }
}

template<typename T>
void
SStoryboardLevelViewport::ShowAllActors()
{
    for( AActor* actor : mActorsTemporaryHidden )
    {
        actor->SetIsTemporarilyHiddenInEditor( false );
    }

    mActorsTemporaryHidden.Empty();
}

void
SStoryboardLevelViewport::OnGetAllowedClassesForActorDistance( TArray<const UClass*>& ioAllowedClasses )
{
    //ioAllowedClasses.Add( AStaticMeshActor::StaticClass() );
    //ioAllowedClasses.Add( ASkeletalMeshActor::StaticClass() );
    ioAllowedClasses.Add( AActor::StaticClass() );
}

bool
SStoryboardLevelViewport::OnShouldFilterActorForActorDistance( const AActor* const iActor )
{
    ////if( iActor->IsA<A****Actor>() )
    //    return false;

    return true;
}

void
SStoryboardLevelViewport::OnActorSelectedForActorDistance( AActor* ioActor )
{
    if( !mActorToMove.IsValid() )
        return;

    ACineCameraActor* camera = Cast<ACineCameraActor>( mActorToMove->GetAttachParentActor() );
    if( !camera )
        return;

    // The destination plane on the selected actor is parallel to camera plane (which is orthogonal to camera forward vector)
    // When the plane to move is moved, it will overlap this destination plane
    // Then the new distance can be computed and set

    TArray<float> distances;

    // Get all vertices of the bounding box of the selected actor
    FBox3d bounding_box = ioActor->GetComponentsBoundingBox();
    FVector3d vertices[8];
    bounding_box.GetVertices( vertices );
    // For each vertex of the bounding box
    for( const FVector4d vertex : vertices )
    {
        // Compute the destination plane corresponding to the current vertex
        FPlane4d destination_plane( vertex, camera->GetActorForwardVector() );

        // Project the camera location on the destination plane
        FVector4d projection_point_on_destination_plane = FMath::RayPlaneIntersection( camera->GetActorLocation(), camera->GetActorForwardVector(), destination_plane );

        // Compute the distance from the camera to the destination plane
        float distance = FVector::Distance( camera->GetActorLocation(), projection_point_on_destination_plane );

        // Store the distance of the destination plane of each vertices
        distances.Add( distance );
    }

    // Select the closest distance from the camera to move the "plane to move"
    ShotSequenceTools::MoveAndScaleActor( mActorToMove.Get(), camera, FMath::Min( distances ), mScaleActorType, mCurrentSquencer.Pin() );
}

static
FSceneView*
CreateSceneViewFromCamera( ACameraActor* iCamera, FStoryboardLevelViewportClient* iViewportClient )
{
    UCameraComponent* PreviewCameraComponent = iCamera->GetCameraComponent();
    if( !PreviewCameraComponent )
    {
        return nullptr;
    }

    FMinimalViewInfo ViewInfo;
    PreviewCameraComponent->GetCameraView( FApp::GetDeltaTime(), ViewInfo );

    UWorld* World = PreviewCameraComponent->GetWorld();

    FSceneViewFamilyContext ViewFamily( FSceneViewFamily::ConstructionValues( iViewportClient->Viewport, World->Scene, FEngineShowFlags( ESFIM_Game ) )
                                        .SetTime( FGameTime::GetTimeSinceAppStart() )
                                        .SetResolveScene( true ) );

    FSceneViewStateInterface* ViewStateInterface = nullptr;

    // Screen percentage is not supported in thumbnail.
    ViewFamily.EngineShowFlags.ScreenPercentage = false;

    ViewFamily.EngineShowFlags.DisableAdvancedFeatures();
    ViewFamily.EngineShowFlags.SetPostProcessing( false );

    FSceneViewInitOptions ViewInitOptions;

    // Use target exposure without blend.
    ViewInitOptions.bInCameraCut = true;
    ViewInitOptions.SceneViewStateInterface = ViewStateInterface;

    ViewInitOptions.BackgroundColor = FLinearColor::Black;
    ViewInitOptions.SetViewRectangle( FIntRect( FIntPoint::ZeroValue, iViewportClient->Viewport->GetSizeXY() ) );
    ViewInitOptions.ViewFamily = &ViewFamily;

    ViewInitOptions.ViewOrigin = ViewInfo.Location;
    ViewInitOptions.ViewRotationMatrix = FInverseRotationMatrix( ViewInfo.Rotation ) * FMatrix(
        FPlane( 0, 0, 1, 0 ),
        FPlane( 1, 0, 0, 0 ),
        FPlane( 0, 1, 0, 0 ),
        FPlane( 0, 0, 0, 1 ) );

    ViewInitOptions.ProjectionMatrix = ViewInfo.CalculateProjectionMatrix();

    FSceneView* NewView = new FSceneView( ViewInitOptions );

    return NewView;
}

TOptional<FConvexVolume>
SStoryboardLevelViewport::GetCameraFrustum() const
{
    if( !mActorToMove.IsValid() )
        return TOptional<FConvexVolume>();

    ACineCameraActor* camera = Cast<ACineCameraActor>( mActorToMove->GetAttachParentActor() );
    if( !camera )
        return TOptional<FConvexVolume>();

    FSceneView* sceneview = CreateSceneViewFromCamera( camera, ViewportClient.Get() );
    if( !sceneview )
        return TOptional<FConvexVolume>();

    FConvexVolume frustum_volume = sceneview->ViewFrustum;
    delete sceneview;

    return frustum_volume;
}

TSharedRef<SWidget>
SStoryboardLevelViewport::OnActorPickerListMenuContent()
{
    FMenuBuilder menuBuilder( true, nullptr );

    //---

    //menuBuilder.BeginSection( NAME_None, LOCTEXT( "storyboard-viewport-actor-picker-list-options-section", "Options" ) );

    //// Add options here

    //menuBuilder.EndSection();

    //---

    menuBuilder.BeginSection( NAME_None, LOCTEXT( "storyboard-viewport-actor-picker-list-section", "Select actor" ) );

    // GetCameraFrustum() create a scene view, so compute it outside the IsActorValidForAssignment() loop in the actor filter predicate, and just copy the volume as parameter
    TOptional<FConvexVolume> frustum_volume = GetCameraFrustum();

    auto IsActorValidForAssignment = [frustum_volume]( const AActor* iActor )
        {
            auto is_valid_class = []( const AActor* iActor )
                {
                    return iActor->IsA<AStaticMeshActor>()
                        || iActor->IsA<ASkeletalMeshActor>();
                };

            auto is_invalid_class = []( const AActor* iActor )
                {
                    return iActor->IsA<AOdysseyAnimationActor>()
                        || iActor->IsA<ACameraActor>();
                };

            auto is_invalid_property = []( const AActor* iActor )
                {
                    return iActor->IsChildActor()
                        || iActor->GetClass()->HasAnyClassFlags( CLASS_Interface );
                };

            auto is_in_frustum = [frustum_volume]( const AActor* iActor )
                {
                    if( !frustum_volume.IsSet() )
                        return false;

                    return frustum_volume->IntersectSphere( iActor->GetActorLocation(), iActor->GetSimpleCollisionRadius() );
                };

            const bool IsAllowed =
                is_valid_class( iActor )
                && !is_invalid_class( iActor )
                && !is_invalid_property( iActor )
                && is_in_frustum( iActor );

            // if( !mActorToMove.IsValid() )
            //     return;
            //
            // ACineCameraActor* camera = Cast<ACineCameraActor>( mActorToMove->GetAttachParentActor() );
            // if( !camera )
            //     return;
            //
            //https://stackoverflow.com/questions/32082239/ue4-is-there-a-method-of-getting-all-actors-in-camera-view
            //https://forums.unrealengine.com/t/perform-frustum-check/287524/5

            return IsAllowed;
        };

    // Set up a menu entry to assign an actor to the object binding node
    FSceneOutlinerInitializationOptions InitOptions;
    {
        // We hide the header row to keep the UI compact.
        InitOptions.bShowHeaderRow = false;
        InitOptions.bShowSearchBox = true;
        InitOptions.bShowCreateNewFolder = false;
        InitOptions.bFocusSearchBoxWhenOpened = true;
        // Only want the actor label column
        InitOptions.ColumnMap.Add( FSceneOutlinerBuiltInColumnTypes::Label(), FSceneOutlinerColumnInfo( ESceneOutlinerColumnVisibility::Visible, 0 ) );

        // Only display actors that are not possessed already
        InitOptions.Filters->AddFilterPredicate<FActorTreeItem>( FActorTreeItem::FFilterPredicate::CreateLambda( IsActorValidForAssignment ) );
    }

    // actor selector to allow the user to choose an actor
    FSceneOutlinerModule& SceneOutlinerModule = FModuleManager::LoadModuleChecked<FSceneOutlinerModule>( "SceneOutliner" );
    menuBuilder.AddWidget( SNew( SBox )
                           .MaxDesiredHeight( 500.0f )
                           .WidthOverride( 400.0f )
                           .Padding( 5.f )
                           [
                               SceneOutlinerModule.CreateActorPicker( InitOptions, FOnActorPicked::CreateLambda( [this]( AActor* Actor )
                                                                                                                 {
                                                                                                                     FSlateApplication::Get().DismissAllMenus();
                                                                                                                     OnActorSelectedForActorDistance( Actor );
                                                                                                                 } ) )
                           ],
                           FText::GetEmpty()
    );

    menuBuilder.EndSection();

    return menuBuilder.MakeWidget();
}

int32
SStoryboardLevelViewport::GetScaleActorType() const
{
    return int32( mScaleActorType );
}
void
SStoryboardLevelViewport::OnScaleActorTypeChanged( int32 iScaleActorType, ESelectInfo::Type iSelectType )
{
    mScaleActorType = EScaleActor( iScaleActorType );
}

FReply
SStoryboardLevelViewport::OnFitActorToCameraView()
{
    if( mActorToMove.IsValid() )
    {
        ACineCameraActor* camera = Cast<ACineCameraActor>( mActorToMove->GetAttachParentActor() );

        ShotSequenceTools::FitActorToCameraView( mActorToMove.Get(), camera, mCurrentSquencer.Pin() );
    }

    if( mCameraToFocalLength.IsValid() )
    {
        TArray<AActor*> children;
        mCameraToFocalLength->GetAttachedActors( children );

        TArray<TWeakObjectPtr<AActor>> actors;
        for( auto child : children )
        {
            UScalingComponent* scaling_component = child->FindComponentByClass<UScalingComponent>();
            if( scaling_component )
                actors.Add( child );
        }

        for( TWeakObjectPtr<AActor> actor : actors )
        {
            ShotSequenceTools::FitActorToCameraView( actor.Get(), mCameraToFocalLength.Get(), mCurrentSquencer.Pin() );
        }
    }

    return FReply::Handled();
}

EVisibility
SStoryboardLevelViewport::GetCameraFocalLengthVisibility() const
{
    if( !mCameraToFocalLength.IsValid() )
        return EVisibility::Hidden;

    return EVisibility::Visible;
}

float
SStoryboardLevelViewport::GetCameraFocalLength() const
{
    if( !mCameraToFocalLength.IsValid() )
        return 0.f;

    float focal_length = mCameraToFocalLength->GetCineCameraComponent()->CurrentFocalLength;

    return focal_length;
}
void
SStoryboardLevelViewport::BeginCameraFocalLengthTransaction()
{
    if( !mCameraToFocalLength.IsValid() )
        return;

    GEditor->BeginTransaction( LOCTEXT( "transaction.set-camera-focal-length-and-scale-actor", "Set Camera Focal Length and Scale Actor" ) );
}

void
SStoryboardLevelViewport::EndCameraFocalLengthTransaction( float iNewFocalLength )
{
    if( !mCameraToFocalLength.IsValid() )
        return;

    check( GetCameraFocalLength() == iNewFocalLength );

    SetCameraFocalLength( iNewFocalLength, false );

    GEditor->EndTransaction();
}

void
SStoryboardLevelViewport::SetCameraFocalLengthInteractive( float iNewFocalLength )
{
    if( !mCameraToFocalLength.IsValid() )
        return;

    SetCameraFocalLength( iNewFocalLength, true );
}

void
SStoryboardLevelViewport::SetCameraFocalLengthCommitted( float iNewFocalLength, ETextCommit::Type iCommitType )
{
    if( iCommitType == ETextCommit::OnCleared )
        return;

    if( !mCameraToFocalLength.IsValid() )
        return;

    if( GetCameraFocalLength() == iNewFocalLength )
        return;

    const FScopedTransaction transaction( LOCTEXT( "transaction.set-camera-focal-length-and-scale-actor", "Set Camera Focal Length and Scale Actor" ) );

    SetCameraFocalLength( iNewFocalLength, false );
}

void
SStoryboardLevelViewport::SetCameraFocalLength( float iNewFocalLength, bool iInteractive )
{
    check( mCameraToFocalLength.IsValid() );

    TArray<AActor*> children;
    mCameraToFocalLength->GetAttachedActors( children );

    TArray<TWeakObjectPtr<AActor>> actors;
    for( auto child : children )
    {
        UScalingComponent* scaling_component = child->FindComponentByClass<UScalingComponent>();
        if( scaling_component )
            actors.Add( child );
    }

    ShotSequenceTools::SetCameraFocalLengthAndScaleActor( actors, mCameraToFocalLength.Get(), iNewFocalLength, mScaleActorType, iInteractive ? nullptr : mCurrentSquencer.Pin() );
}

ECheckBoxState
SStoryboardLevelViewport::AreCameraViewLocked() const
{
    if( GetSequencer() && GetSequencer()->IsPerspectiveViewportCameraCutEnabled() )
    {
        return ECheckBoxState::Checked;
    }
    else
    {
        return ECheckBoxState::Unchecked;
    }
}

void
SStoryboardLevelViewport::OnLockCameraViewClicked( ECheckBoxState iCheckBoxState )
{
    ISequencer* sequencer = GetSequencer();
    if( !sequencer )
        return;

    const bool bEnableCameraCuts = ( iCheckBoxState == ECheckBoxState::Checked );
    sequencer->SetPerspectiveViewportCameraCutEnabled( bEnableCameraCuts );

    bool bNeedsRestoreViewport = true;
    if( const USequencerSettings* SequencerSettings = sequencer->GetSequencerSettings() )
    {
        bNeedsRestoreViewport = SequencerSettings->GetRestoreOriginalViewportOnCameraCutUnlock();
    }

    UMovieSceneEntitySystemLinker* Linker = sequencer->GetEvaluationTemplate().GetEntitySystemLinker();
    UMovieSceneSingleCameraCutTrackInstance::ToggleCameraCutLock( Linker, bEnableCameraCuts, bNeedsRestoreViewport );

    sequencer->ForceEvaluate();
}

FText
SStoryboardLevelViewport::GetLockCameraViewToolTip() const
{
    return AreCameraViewLocked() == ECheckBoxState::Checked ?
        LOCTEXT( "CameraView.Unlock", "Unlock Viewport from Camera View" ) :
        LOCTEXT( "CameraView.Lock", "Lock Viewport to Camera View" );
}

//---

FReply
SStoryboardLevelViewport::OnPreviewMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& iMouseEvent)
{
    FModifierKeysState ModifierKeysState = FSlateApplication::Get().GetModifierKeys();
    const FInputChord activeChord(mInputProcessor->GetKey(),
        EModifierKey::FromBools(
            ModifierKeysState.IsControlDown(),
            ModifierKeysState.IsAltDown(),
            ModifierKeysState.IsShiftDown(),
            ModifierKeysState.IsCommandDown()
        )
    );

    if (!activeChord.IsValidChord())
        return SCompoundWidget::OnPreviewMouseButtonDown( MyGeometry, iMouseEvent );


    if (FEposSequenceEditorCommands::Get().StoryboardViewportHoldToPanZoom->HasActiveChord(activeChord))
    {
        if (iMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
        {
            mIsPaning = true;
            mPanMouseInitialPosition = MyGeometry.AbsoluteToLocal(iMouseEvent.GetScreenSpacePosition());
            mPanInitialPan = ViewportClient->GetZoomController().GetPan();
            return FReply::Handled().CaptureMouse(AsShared()).PreventThrottling();
        }
        else if (iMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
        {
            mIsZooming = true;
            mZoomInitialZoom = FMath::Loge(ViewportClient->GetZoomController().GetZoom());
            mZoomMouseInitialPosition = MyGeometry.AbsoluteToLocal(iMouseEvent.GetScreenSpacePosition());
            return FReply::Handled().CaptureMouse(AsShared()).PreventThrottling();
        }
    }

    if (FEposSequenceEditorCommands::Get().StoryboardViewportHoldToRotate->HasActiveChord(activeChord))
    {
        mIsRotating = true;

        mRotateMouseInitialPosition = MyGeometry.AbsoluteToLocal(iMouseEvent.GetScreenSpacePosition());
        FVector2D size = MyGeometry.GetLocalSize(); //mOdysseyPainterEditorViewportPtr.Pin()->GetViewport()->GetSizeXY();
        FVector2D center = FVector2D( size.X / 2.f, size.Y / 2.f );
        mRotateCenter = center;

        FVector2D deltaCenter = mRotateMouseInitialPosition - mRotateCenter;
        mRotateInitialMouseAngle = FMath::Atan2( -deltaCenter.Y, deltaCenter.X );
        mRotateInitialRotation = ViewportClient->GetZoomController().GetRotation();

        return FReply::Handled().CaptureMouse(AsShared()).PreventThrottling();
    }

    return SCompoundWidget::OnPreviewMouseButtonDown( MyGeometry, iMouseEvent );
}

FReply
SStoryboardLevelViewport::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& iMouseEvent)
{
    if( mIsPaning )
    {
        FVector2D mousePosition = MyGeometry.AbsoluteToLocal(iMouseEvent.GetScreenSpacePosition());
        FVector2D delta = (mousePosition - mPanMouseInitialPosition);

        //delta is expressed in percentage
        delta /= ViewportClient->GetViewportGeometry().WidgetSize;

        //a movement from center of the screen to a extremity of the screen is a movement of 1.f
        //so we must multiply by 2 to match the pan amount with the mouse
        delta *= 2.f;

        //Viewport offset is expressed with inverted X values
        //so we must invert mouse movement on X too
        delta *= FVector2D(-1.f, 1.0f);

        ViewportClient->GetZoomController().SetPan(mPanInitialPan + delta);

        return FReply::Handled();
    }
    else if (mIsZooming)
    {
        FVector2D mousePosition = MyGeometry.AbsoluteToLocal(iMouseEvent.GetScreenSpacePosition());
        float delta = mousePosition.X - mZoomMouseInitialPosition.X;
        float smoothness = 200.f; //TODO: do a Setting to let the user change it at will
        FVector2D size = ViewportClient->GetViewportGeometry().WidgetSize;
        FVector2D center = FVector2D( size.X / 2.f, size.Y / 2.f );

        if (delta > KINDA_SMALL_NUMBER || delta < KINDA_SMALL_NUMBER)
        {
            float zoom = FMath::Exp(mZoomInitialZoom + (delta / smoothness));

            FVector2D zoomPosition = mZoomMouseInitialPosition - center;
            //delta is expressed in percentage
            zoomPosition /= ViewportClient->GetViewportGeometry().WidgetSize;

            //a movement from center of the screen to a extremity of the screen is a movement of 1.f
            //so we must multiply by 2 to match the pan amount with the mouse
            zoomPosition *= 2.f;

            //Viewport offset is expressed with inverted X values
            //so we must invert mouse movement on X too
            zoomPosition *= FVector2D(-1.f, 1.0f);
            ViewportClient->GetZoomController().SetZoom(zoom, zoomPosition);
        }

        return FReply::Handled();
    }
    else if( mIsRotating )
    {
        FVector2D mousePosition = MyGeometry.AbsoluteToLocal(iMouseEvent.GetScreenSpacePosition());
        FVector2D deltaCenter = mousePosition - mRotateCenter;
        float newAngle = FMath::Atan2( -deltaCenter.Y, deltaCenter.X );
        float deltaAngle = mRotateInitialMouseAngle - newAngle;
        float degrees = FUnitConversion::Convert( deltaAngle, EUnit::Radians, EUnit::Degrees );
        ViewportClient->GetZoomController().SetRotation(mRotateInitialRotation + degrees);

        return FReply::Handled();
    }

    return SCompoundWidget::OnMouseMove( MyGeometry, iMouseEvent );
}

FReply
SStoryboardLevelViewport::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& iMouseEvent)
{
    if (mIsPaning)
    {
        mIsPaning = false;
        return FReply::Handled().ReleaseMouseCapture();
    }
    else if (mIsZooming)
    {
        mIsZooming = false;
        return FReply::Handled().ReleaseMouseCapture();
    }
    else if (mIsRotating)
    {
        mIsRotating = false;
        return FReply::Handled().ReleaseMouseCapture();
    }

    return SCompoundWidget::OnMouseButtonUp( MyGeometry, iMouseEvent );
}

FReply SStoryboardLevelViewport::OnKeyDown( const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent )
{
    // Explicitly disallow the following keys which are by default mapped to navigate the sequencer timeline
    // because we don't want viewport and timeline navigation at the same time. Viewport takes precedence.
    if( InKeyEvent.GetKey() == EKeys::Up ||
        InKeyEvent.GetKey() == EKeys::Down ||
        InKeyEvent.GetKey() == EKeys::Left ||
        InKeyEvent.GetKey() == EKeys::Right ||
        InKeyEvent.GetKey() == EKeys::PageUp ||
        InKeyEvent.GetKey() == EKeys::PageDown )
    {
        return FReply::Unhandled();
    }

    if (CommandList->ProcessCommandBindings(InKeyEvent))
    {
        return FReply::Handled();
    }

    //If Odyssey encountered a shortcut that could not be executed
    //then don't let Unreal have a chance to execute a shorcut of its own.
    if (CommandList->HasActionForKeyEvent(InKeyEvent))
    {
        return FReply::Handled();
    }

    ISequencer* Sequencer = GetSequencer();
    if (Sequencer && Sequencer->GetCommandBindings()->ProcessCommandBindings(InKeyEvent))
    {
        return FReply::Handled();
    }

    return FReply::Unhandled();
}

void SStoryboardLevelViewport::Setup()
{
    ISequencer* Sequencer = GetSequencer();
    if (Sequencer)
    {
        TypeInterfaceProxy->Impl = Sequencer->GetNumericTypeInterface();

        if (TransportRange.IsValid())
        {
            TransportRange->SetSequencer(Sequencer->AsShared());
        }

        if (TransportControlsContainer.IsValid())
        {
            TransportControlsContainer->SetContent(Sequencer->MakeTransportControls(true));
        }

        if (TimeRangeContainer.IsValid())
        {
            const bool bShowWorkingRange = false, bShowViewRange = true, bShowPlaybackRange = true;
            TimeRangeContainer->SetContent(Sequencer->MakeTimeRange(DecoratedTransportControls.ToSharedRef(), bShowWorkingRange, bShowViewRange, bShowPlaybackRange));
        }
    }
}

void SStoryboardLevelViewport::CleanUp()
{
    if( TransportControlsContainer )
        TransportControlsContainer->SetContent(SNullWidget::NullWidget);
    if( TimeRangeContainer )
        TimeRangeContainer->SetContent(SNullWidget::NullWidget);

}

void SStoryboardLevelViewport::OnSequencerChanged()
{
    CleanUp();
    mCurrentSquencer = nullptr;

    //---

    TArray<TWeakPtr<ISequencer>> sequencers = FLevelEditorSequencerIntegration::Get().GetSequencers();
    if( !sequencers.Num() )
        return;

    mCurrentSquencer = sequencers.Last();

    Setup();
}

ISequencer* SStoryboardLevelViewport::GetSequencer() const
{
    return mCurrentSquencer.Pin().Get();
}

void SStoryboardLevelViewport::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

    UpdateScrollBars();

    ISequencer* Sequencer = GetSequencer();
    if (!Sequencer)
    {
        return;
    }

    UMovieSceneSequence* Sequence = Sequencer->GetFocusedMovieSceneSequence();
    if (!Sequence)
    {
        return;
    }

    // Find the cinematic shot track
    UMovieSceneCinematicBoardTrack* CinematicBoardTrack = Cast<UMovieSceneCinematicBoardTrack>(Sequence->GetMovieScene()->FindTrack(UMovieSceneCinematicBoardTrack::StaticClass()));

    const FFrameRate OuterResolution = Sequencer->GetFocusedTickResolution();
    const FFrameRate OuterPlayRate   = Sequencer->GetFocusedDisplayRate();

    const FFrameTime OuterTime       = Sequencer->GetLocalTime().ConvertTo(OuterResolution);
    UIData.OuterResolution = OuterResolution;
    UIData.OuterPlayRate = OuterPlayRate;

    UMovieSceneCinematicBoardSection* CinematicBoardSection = nullptr;
    if (CinematicBoardTrack)
    {
        for (UMovieSceneSection* Section : CinematicBoardTrack->GetAllSections())
        {
            if (Section->GetRange().Contains(OuterTime.FrameNumber))
            {
                CinematicBoardSection = CastChecked<UMovieSceneCinematicBoardSection>(Section);
            }
        }
    }

    FText TimeFormat = LOCTEXT("TimeFormat", "{0}");

    TSharedPtr<INumericTypeInterface<double>> TimeDisplayFormatInterface = Sequencer->GetNumericTypeInterface();

    UMovieSceneSequence* SubSequence = CinematicBoardSection ? CinematicBoardSection->GetSequence() : nullptr;
    if (SubSequence)
    {
        FFrameRate                   InnerResolution       = SubSequence->GetMovieScene()->GetTickResolution();
        FMovieSceneSequenceTransform OuterToInnerTransform = CinematicBoardSection ? CinematicBoardSection->OuterToInnerTransform() : FMovieSceneSequenceTransform();
        const FFrameTime             InnerShotPosition     = OuterTime * OuterToInnerTransform;

        UIData.LocalPlaybackTime = FText::Format(
            TimeFormat,
            FText::FromString(TimeDisplayFormatInterface->ToString(InnerShotPosition.GetFrame().Value))
        );

        if (CinematicBoardSection)
        {
            UIData.ShotName = FText::FromString(CinematicBoardSection->GetBoardDisplayName());
        }
    }
    else
    {
        const FFrameTime DisplayTime = Sequencer->GetLocalTime().Time;

        UIData.LocalPlaybackTime = FText::Format(
            TimeFormat,
            FText::FromString(TimeDisplayFormatInterface->ToString(DisplayTime.GetFrame().Value))
            );

        UIData.ShotName = Sequence->GetDisplayName();
    }

    const FMovieSceneEditorData& EditorData = Sequence->GetMovieScene()->GetEditorData();

    FQualifiedFrameTime MasterStartTime(EditorData.WorkStart * OuterPlayRate, OuterPlayRate);
    UIData.MasterStartText = FText::Format(
        TimeFormat,
        FText::FromString(TimeDisplayFormatInterface->ToString(MasterStartTime.Time.GetFrame().Value))
    );

    FQualifiedFrameTime MasterEndTime(EditorData.WorkEnd * OuterPlayRate, OuterPlayRate);
    UIData.MasterEndText = FText::Format(
        TimeFormat,
        FText::FromString(TimeDisplayFormatInterface->ToString(MasterEndTime.Time.GetFrame().Value))
    );

    UIData.CameraName = FText::GetEmpty();

    UCameraComponent* CameraComponent = ViewportClient->GetCameraComponentForView();
    if (CameraComponent)
    {
        AActor* OuterActor = Cast<AActor>(CameraComponent->GetOuter());
        if (OuterActor != nullptr)
        {
            UIData.CameraName = FText::FromString(OuterActor->GetActorLabel());
        }

        UIData.Filmback = CameraComponent->GetFilmbackText();
    }
    else
    {
        UIData.Filmback = FText();
    }

    //-

    UIData.SelectedAnimations.Empty();

    USelection* SelectedActors = GEditor->GetSelectedActors();
    TArray<AOdysseyAnimationActor*> selected_animations;
    TArray<ACineCameraActor*> selected_cameras;
    SelectedActors->GetSelectedObjects( selected_animations );
    SelectedActors->GetSelectedObjects( selected_cameras );

    for( auto selected_animation : selected_animations )
        UIData.SelectedAnimations.Add( FText::FromString( selected_animation->GetActorNameOrLabel() ) );

    //-

    mActorToMove = nullptr;
    if( selected_animations.Num() == 1 )
        mActorToMove = selected_animations[0];

    mCameraToFocalLength = nullptr;
    if( selected_cameras.Num() == 1 )
        mCameraToFocalLength = selected_cameras[0];

    //-

    mNotes.Empty();
    TArray<TWeakObjectPtr<UMovieSceneNoteSection>> note_sections = EposSequenceHelpers::GetNotesRecursive( *Sequencer, Sequence, Sequencer->GetFocusedTemplateID(), OuterTime.FrameNumber );
    for( auto note_section : note_sections )
        mNotes.Add( note_section->GetNote() );

    if( mWidgetNotesInViewport.IsValid() )
        mWidgetNotesInViewport->RefreshList();
    if( mWidgetNotesAsOverlay.IsValid() )
        mWidgetNotesAsOverlay->RefreshList();
}

#undef LOCTEXT_NAMESPACE

#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"

namespace Odyssey::Epos::SequenceEditorTests
{

TArray<TWeakPtr<SStoryboardLevelViewport>>&
GetWeakLiveViewports()
{
    return UE::StoryboardViewport::Private::WeakLiveViewports;
}

TSharedPtr<SStoryboardLevelViewport>
CallFindLiveViewport( const TSharedPtr<SLevelViewport>& LevelViewport )
{
    return UE::StoryboardViewport::Private::FindLiveViewport( LevelViewport );
}

void
CallAddOverlayOptionsEntry( UToolMenu* Menu )
{
    UE::StoryboardViewport::Private::AddOverlayOptionsEntry( Menu );
}

void
CallAddStoryboardSettingsEntry( UToolMenu* Menu )
{
    UE::StoryboardViewport::Private::AddStoryboardSettingsEntry( Menu );
}

void
CallAddPanZoomRotateEntry( UToolMenu* Menu )
{
    UE::StoryboardViewport::Private::AddPanZoomRotateEntry( Menu );
}

TSharedRef<INumericTypeInterface<double>>
MakeTypeInterfaceProxy()
{
    return MakeShared<FTypeInterfaceProxy>();
}

} // namespace Odyssey::Epos::SequenceEditorTests

#endif // WITH_DEV_AUTOMATION_TESTS
