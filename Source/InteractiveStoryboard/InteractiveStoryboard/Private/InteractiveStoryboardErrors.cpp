// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardErrors.h"

#include "Blueprint/BlueprintExceptionInfo.h"
#include "Logging/MessageLog.h"
#include "Logging/TokenizedMessage.h"
#include "Misc/UObjectToken.h"
#include "UObject/Script.h"
#include "UObject/Stack.h"

#include "InteractiveStoryboardModule.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

void
ReportError( const FString& Message, TArrayView<const UObject* const> Objects )
{
    UE_LOG( LogInteractiveStoryboard, Error, TEXT( "%s" ), *Message );

#if WITH_EDITOR
    if( !GIsEditor )
        return;

#if DO_BLUEPRINT_GUARD
    // A Blueprint runs: the error is attributed to its calling node, like the errors of the engine nodes.
    // The frames above it are native functions called through ProcessEvent (dynamic delegates, ...): skipped
    TArrayView<FFrame* const> ScriptStack = FBlueprintContextTracker::Get().GetCurrentScriptStackWritable();
    for( int32 FrameIndex = ScriptStack.Num() - 1; FrameIndex >= 0; --FrameIndex )
    {
        FFrame* Frame = ScriptStack[FrameIndex];
        if( !Frame || !Frame->Object || !Frame->Node || Frame->Node->HasAnyFunctionFlags( FUNC_Native ) )
            continue;

        const FBlueprintExceptionInfo Info( EBlueprintExceptionType::UserRaisedError, FText::FromString( Message ) );
        FBlueprintCoreDelegates::ThrowScriptException( Frame->Object, *Frame, Info );
        return;
    }
#endif // DO_BLUEPRINT_GUARD

    // Already logged above
    FMessageLog Log( TEXT( "PIE" ) );
    Log.SuppressLoggingToOutputLog( true );
    TSharedRef<FTokenizedMessage> TokenizedMessage = Log.Error( FText::FromString( Message ) );
    for( const UObject* Object : Objects )
    {
        if( Object )
        {
            TokenizedMessage->AddToken( FUObjectToken::Create( Object ) );
        }
    }
#endif // WITH_EDITOR
}

} // namespace InteractiveStoryboard
} // namespace Odyssey
