// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/Package.h"

#include "InteractiveStoryboardBoard.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/** Flags of the automation tests of the board editor. */
inline constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Create an empty board, in an empty transient package. */
inline UInteractiveStoryboardBoard*
CreateTestBoard()
{
    const FString PackageName = FString::Printf( TEXT( "/Temp/InteractiveStoryboardBoardEditorTests/Board_%s" ), *FGuid::NewGuid().ToString() );
    UPackage* Package = CreatePackage( *PackageName );
    Package->SetFlags( RF_Transient );

    return NewObject<UInteractiveStoryboardBoard>( Package, TEXT( "TestBoard" ), RF_Public | RF_Standalone | RF_Transient );
}

/** Return the asset editor subsystem, or nullptr if there is no editor. */
inline UAssetEditorSubsystem*
GetAssetEditorSubsystem()
{
    return GEditor ? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>() : nullptr;
}

/** Close the editors of a test board, and destroy the board. */
inline void
DestroyTestBoard( UInteractiveStoryboardBoard* Board )
{
    if( !Board )
        return;

    if( UAssetEditorSubsystem* AssetEditorSubsystem = GetAssetEditorSubsystem() )
    {
        AssetEditorSubsystem->CloseAllEditorsForAsset( Board );
    }

    Board->MarkAsGarbage();
}

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
