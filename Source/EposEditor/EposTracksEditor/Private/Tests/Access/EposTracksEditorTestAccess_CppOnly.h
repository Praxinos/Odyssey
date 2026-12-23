// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Delegates/Delegate.h"
#include "Misc/Guid.h"
#include "Types/SlateEnums.h"

class UMovieScene;
class UWorld;

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

// Wrappers of functions which exist only in a production .cpp (static or in an anonymous namespace).
// Each one is defined at the bottom of the .cpp owning the wrapped function, which stays untouched.

/** Call the file-static FindNextFreeAnimationLocation of Private/Tools/EposSequenceTools_Animation.cpp. */
FVector CallFindNextFreeAnimationLocation( UWorld* World, FVector AnimationLocation, FVector CameraLocation );

/** Call GetSubBindings of the anonymous namespace of Private/Tools/EposSequenceTools_Animation.cpp. */
TArray<FGuid> CallGetSubBindings( UMovieScene* MovieScene, FGuid AnimationBinding );

/** Call the file-static UnwindChannel of Private/Tools/EposSequenceTools.cpp. */
float CallUnwindChannel( const float& OldValue, float NewValue );

/** Call the file-static UnwindRotator of Private/Tools/EposSequenceTools.cpp. */
FRotator CallUnwindRotator( const FRotator& Old, const FRotator& New );

/** Call TextCommited of the anonymous namespace of Private/EposTracksToolbarHelpers.cpp. */
void CallTextCommited( const FText& NewText, ETextCommit::Type CommitType, TSharedRef<FString> CameraName, FSimpleDelegate OnTextCommit );

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
