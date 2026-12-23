// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Containers/Map.h"
#include "Input/Reply.h"
#include "Math/Color.h"
#include "Math/Transform.h"
#include "Math/Vector2D.h"
#include "Misc/Guid.h"
#include "Templates/SharedPointer.h"
#include "Widgets/Input/NumericTypeInterface.h"

class FEposSequenceEditorToolkit;
class IMovieScenePlaybackClient;
class ISequencer;
class SLevelViewport;
class SNewStoryboardSettings;
class SStoryboardLevelViewport;
class SWidget;
class SWindow;
class UEposMovieSceneSequence;
class UMovieScene;
class UMovieSceneFolder;
class UMovieSceneSection;
class UToolMenu;
class UWorld;
struct FFilmOverlay_LetterBox;
struct FFilmOverlay_SafeFrame;
struct FMovieScenePasteSectionsParams;
struct FNotificationInfo;
struct IFilmOverlay;

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

// Wrappers of functions, variables and types which exist only in a production .cpp (static, anonymous namespace,
// or declared in no header). Each one is defined at the bottom of the .cpp owning what it wraps, which stays untouched.
// A wrapper only forwards: see the wrapped function for the behavior.

//--- Private/EposSequenceEditorBlueprintLibrary.cpp

/** The CurrentSequencer of the anonymous namespace of Private/EposSequenceEditorBlueprintLibrary.cpp (the Sequencer the libraries address). */
TWeakPtr<ISequencer>& GetBlueprintLibraryCurrentSequencer();

/** Call the file-static HasChannelNamed of Private/EposSequenceEditorBlueprintLibrary.cpp. */
bool CallHasChannelNamed( ISequencer& Sequencer, const UMovieSceneSection* Section, FName Name );

//--- Private/EposSequenceEditorSubsystem.cpp

/** Call RaisePasteErrors of the anonymous namespace of Private/EposSequenceEditorSubsystem.cpp. */
void CallRaisePasteErrors( const TArray<FNotificationInfo>& PasteErrors, const TCHAR* PastedKind );

/** Call ContainsFolder of the anonymous namespace of Private/EposSequenceEditorSubsystem.cpp. */
bool CallContainsFolder( UMovieScene* MovieScene, const UMovieSceneFolder* Target );

/** Call CanPasteSectionsInto of the anonymous namespace of Private/EposSequenceEditorSubsystem.cpp. */
bool CallCanPasteSectionsInto( const FMovieScenePasteSectionsParams& PasteSectionsParams );

//--- Private/ToolkitHelpers.cpp

/** Call GetTransformOrigin of Private/ToolkitHelpers.cpp (declared in no header). */
FTransform CallGetTransformOrigin( TSharedPtr<ISequencer> Sequencer );

//--- Private/EposSequenceEditorToolkit.cpp

/** The file-static sgOpenToolkits of Private/EposSequenceEditorToolkit.cpp (the toolkits initialized and not closed yet). */
const TArray<FEposSequenceEditorToolkit*>& GetOpenToolkits();

//--- Private/Misc/EposSequenceEditorPlaybackContext.cpp

/** Call the file-static UE::MovieScene2::FindPlaybackClientActors of Private/Misc/EposSequenceEditorPlaybackContext.cpp. */
void CallFindPlaybackClientActors( const UWorld* World, const UEposMovieSceneSequence* EposSequence, TArray<IMovieScenePlaybackClient*>& OutClients );

//--- Private/Board/BoardSequenceCustomization.cpp

/** Call the file-static GetSelectedOrAllAnimationBindings of Private/Board/BoardSequenceCustomization.cpp. */
TArray<FGuid> CallBoardGetSelectedOrAllAnimationBindings( TSharedPtr<ISequencer> Sequencer );

/** Call the file-static GetSelectedOrAllAttachedAnimationBindings of Private/Board/BoardSequenceCustomization.cpp. */
TArray<FGuid> CallBoardGetSelectedOrAllAttachedAnimationBindings( TSharedPtr<ISequencer> Sequencer );

/** Call the file-static GetLighttableWarning of Private/Board/BoardSequenceCustomization.cpp. */
const FText& CallBoardGetLighttableWarning();

//--- Private/Shot/ShotSequenceCustomization.cpp

/** Call the file-static GetSelectedOrAllAnimationBindings of Private/Shot/ShotSequenceCustomization.cpp. */
TArray<FGuid> CallShotGetSelectedOrAllAnimationBindings( TSharedPtr<ISequencer> Sequencer );

/** Call the file-static GetSelectedOrAllAttachedAnimationBindings of Private/Shot/ShotSequenceCustomization.cpp. */
TArray<FGuid> CallShotGetSelectedOrAllAttachedAnimationBindings( TSharedPtr<ISequencer> Sequencer );

//--- Private/StoryboardViewport/FilmOverlays.cpp
// FFilmOverlay_SafeFrame and FFilmOverlay_LetterBox are defined in that .cpp: the tests only hold them.

/** Create a FFilmOverlay_None of Private/StoryboardViewport/FilmOverlays.cpp, registered nowhere. */
TSharedRef<IFilmOverlay> MakeFilmOverlayNone();

/** Create a FFilmOverlay_Grid of Private/StoryboardViewport/FilmOverlays.cpp, registered nowhere. */
TSharedRef<IFilmOverlay> MakeFilmOverlayGrid( int32 NumDivsH, int32 NumDivsV );

/** Create a FFilmOverlay_Rabatment of Private/StoryboardViewport/FilmOverlays.cpp, registered nowhere. */
TSharedRef<IFilmOverlay> MakeFilmOverlayRabatment();

/** Create a FFilmOverlay_Crosshair of Private/StoryboardViewport/FilmOverlays.cpp, registered nowhere. */
TSharedRef<IFilmOverlay> MakeFilmOverlayCrosshair();

/** Create a FFilmOverlay_SafeFrame of Private/StoryboardViewport/FilmOverlays.cpp, registered nowhere. */
TSharedRef<FFilmOverlay_SafeFrame> MakeFilmOverlaySafeFrame( FText DisplayName, int32 SizePercentage, const FLinearColor& Color );

/** Create a FFilmOverlay_LetterBox of Private/StoryboardViewport/FilmOverlays.cpp, registered nowhere. */
TSharedRef<FFilmOverlay_LetterBox> MakeFilmOverlayLetterBox();

/** The given FFilmOverlay_SafeFrame as the IFilmOverlay it derives from. */
TSharedRef<IFilmOverlay> AsFilmOverlay( const TSharedRef<FFilmOverlay_SafeFrame>& SafeFrame );

/** The given FFilmOverlay_LetterBox as the IFilmOverlay it derives from. */
TSharedRef<IFilmOverlay> AsFilmOverlay( const TSharedRef<FFilmOverlay_LetterBox>& LetterBox );

/** Call FFilmOverlay_SafeFrame::GetSizePercentage of the given safe frame. */
int32 CallSafeFrameGetSizePercentage( const FFilmOverlay_SafeFrame& SafeFrame );

/** Call FFilmOverlay_SafeFrame::SetSizePercentage of the given safe frame. */
void CallSafeFrameSetSizePercentage( FFilmOverlay_SafeFrame& SafeFrame, int32 SizePercentage );

/** Call FFilmOverlay_LetterBox::GetAspectRatio of the given letterbox. */
FVector2D CallLetterBoxGetAspectRatio( const FFilmOverlay_LetterBox& LetterBox );

/** Call FFilmOverlay_LetterBox::SetAspectRatio of the given letterbox. */
void CallLetterBoxSetAspectRatio( FFilmOverlay_LetterBox& LetterBox, float Width, float Height );

/** The file-static UE::EposSequenceEditor::FilmOverlays::DefaultSafeFrames of Private/StoryboardViewport/FilmOverlays.cpp. */
TMap<FName, TWeakPtr<FFilmOverlay_SafeFrame>>& GetDefaultSafeFrames();

/** The file-static UE::EposSequenceEditor::FilmOverlays::DefaultLetterBox of Private/StoryboardViewport/FilmOverlays.cpp. */
TWeakPtr<FFilmOverlay_LetterBox>& GetDefaultLetterBox();

//--- Private/StoryboardViewport/SStoryboardLevelViewport.cpp

/** The file-static UE::StoryboardViewport::Private::WeakLiveViewports of Private/StoryboardViewport/SStoryboardLevelViewport.cpp. */
TArray<TWeakPtr<SStoryboardLevelViewport>>& GetWeakLiveViewports();

/** Call the file-static UE::StoryboardViewport::Private::FindLiveViewport of Private/StoryboardViewport/SStoryboardLevelViewport.cpp. */
TSharedPtr<SStoryboardLevelViewport> CallFindLiveViewport( const TSharedPtr<SLevelViewport>& LevelViewport );

/** Call UE::StoryboardViewport::Private::AddOverlayOptionsEntry of Private/StoryboardViewport/SStoryboardLevelViewport.cpp (declared in no header). */
void CallAddOverlayOptionsEntry( UToolMenu* Menu );

/** Call UE::StoryboardViewport::Private::AddStoryboardSettingsEntry of Private/StoryboardViewport/SStoryboardLevelViewport.cpp (declared in no header). */
void CallAddStoryboardSettingsEntry( UToolMenu* Menu );

/** Call UE::StoryboardViewport::Private::AddPanZoomRotateEntry of Private/StoryboardViewport/SStoryboardLevelViewport.cpp (declared in no header). */
void CallAddPanZoomRotateEntry( UToolMenu* Menu );

/** Create a FTypeInterfaceProxy of Private/StoryboardViewport/SStoryboardLevelViewport.cpp, with no implementation behind it. */
TSharedRef<INumericTypeInterface<double>> MakeTypeInterfaceProxy();

//--- Private/StoryboardCreationDialog/NewStoryboardDialog.cpp
// SNewStoryboardSettings is defined in that .cpp: the tests only hold it.

/** Create a SNewStoryboardSettings of the dialog type EDialogType::kCreation, in the given window (required, never shown by this call). */
TSharedRef<SNewStoryboardSettings> MakeNewStoryboardCreationSettings( TSharedPtr<SWindow> ParentWindow );

/** The given SNewStoryboardSettings as the SWidget it derives from. */
TSharedRef<SWidget> AsWidget( const TSharedRef<SNewStoryboardSettings>& Settings );

/** Call the private SNewStoryboardSettings::GetActiveTabIndex of the given widget. */
int32 CallNewStoryboardSettingsGetActiveTabIndex( const SNewStoryboardSettings& Settings );

/** Call the private SNewStoryboardSettings::GetFullPath of the given widget. */
FText CallNewStoryboardSettingsGetFullPath( const SNewStoryboardSettings& Settings );

/** Call the private SNewStoryboardSettings::GetErrorText of the given widget. */
FText CallNewStoryboardSettingsGetErrorText( const SNewStoryboardSettings& Settings );

/** Call the private SNewStoryboardSettings::GetWarningText of the given widget. */
FText CallNewStoryboardSettingsGetWarningText( const SNewStoryboardSettings& Settings );

/** Call the private SNewStoryboardSettings::CanCreateStoryboard of the given widget. */
bool CallNewStoryboardSettingsCanCreateStoryboard( const SNewStoryboardSettings& Settings );

/** Call the private SNewStoryboardSettings::OnCreateStoryboard of the given widget (it opens the editor of the created board). */
FReply CallNewStoryboardSettingsOnCreateStoryboard( SNewStoryboardSettings& Settings );

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
