// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardEditorTestViewportClient.h"
#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardSceneFactory.h"
#include "InteractiveStoryboardScenePanel.h"
#include "InteractiveStoryboardSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace Tests
{

/** Flags of the Interactive Storyboard automation tests. */
inline constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Create an empty transient package for a test asset. */
inline UPackage*
CreateTestPackage( const TCHAR* BaseName )
{
    const FString PackageName = FString::Printf( TEXT( "/Temp/InteractiveStoryboardTests/%s_%s" ), BaseName, *FGuid::NewGuid().ToString() );
    UPackage* Package = CreatePackage( *PackageName );
    Package->SetFlags( RF_Transient );

    return Package;
}

/** Create a scene blueprint through the Content Browser factory, in an empty transient package. */
inline UWidgetBlueprint*
CreateSceneBlueprint()
{
    UInteractiveStoryboardSceneFactory* Factory = NewObject<UInteractiveStoryboardSceneFactory>();
    return Cast<UWidgetBlueprint>( Factory->FactoryCreateNew( UWidgetBlueprint::StaticClass(), CreateTestPackage( TEXT( "Scene" ) ), TEXT( "WBP_TestScene" ), RF_Public | RF_Standalone | RF_Transient, nullptr, GWarn ) );
}

/**
 * Set the output values of a scene, like the Details panel does.
 *
 * Return false if the OutputValues property is not found.
 */
inline bool
SetSceneOutputValues( UInteractiveStoryboardScene& Scene, const TArray<FName>& OutputValues )
{
    FArrayProperty* OutputValuesProperty = FindFProperty<FArrayProperty>( UInteractiveStoryboardScene::StaticClass(), TEXT( "OutputValues" ) );
    if( !OutputValuesProperty )
        return false;

    *OutputValuesProperty->ContainerPtrToValuePtr<TArray<FName>>( &Scene ) = OutputValues;
    return true;
}

/** Create a compiled scene blueprint with output values. */
inline UWidgetBlueprint*
CreateSceneBlueprintWithOutputs( const TArray<FName>& OutputValues )
{
    UWidgetBlueprint* SceneBlueprint = CreateSceneBlueprint();
    if( !SceneBlueprint )
        return nullptr;

    FKismetEditorUtilities::CompileBlueprint( SceneBlueprint );
    UInteractiveStoryboardScene* SceneDefaults = SceneBlueprint->GeneratedClass ? SceneBlueprint->GeneratedClass->GetDefaultObject<UInteractiveStoryboardScene>() : nullptr;
    if( !SceneDefaults || !SetSceneOutputValues( *SceneDefaults, OutputValues ) )
        return nullptr;

    // Compile again, so the instances get the new defaults (only the properties differing at compilation are copied)
    FKismetEditorUtilities::CompileBlueprint( SceneBlueprint );

    return SceneBlueprint;
}

/** Destroy a test blueprint and its generated class. */
inline void
DestroyTestBlueprint( UBlueprint* Blueprint )
{
    if( !Blueprint )
        return;

    if( UClass* GeneratedClass = Blueprint->GeneratedClass )
    {
        GeneratedClass->ClassFlags |= CLASS_NewerVersionExists;
        GeneratedClass->MarkAsGarbage();
    }

    Blueprint->MarkAsGarbage();
}

/**
 * Standalone game instance, with a game world and a game viewport.
 *
 * The viewport has no window: it records the widgets added to the
 * viewport, so the test can count them.
 */
struct FTestGame
{
    /** Create the game instance, its world and its viewport. Return false on failure. */
    bool Create()
    {
        GameInstance = NewObject<UGameInstance>( GEngine );
        GameInstance->InitializeStandalone();

        FWorldContext* WorldContext = GameInstance->GetWorldContext();
        if( !WorldContext || !GameInstance->GetWorld() )
            return false;

        ViewportClient = NewObject<UInteractiveStoryboardTestViewportClient>( GEngine );
        WorldContext->GameViewport = ViewportClient;

        Subsystem = GameInstance->GetSubsystem<UInteractiveStoryboardSubsystem>();
        return Subsystem != nullptr;
    }

    /** Destroy the world, like a level change does. */
    void DestroyWorld()
    {
        if( DestroyedWorld )
            return;

        if( UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr )
        {
            World->DestroyWorld( /* bInformEngineOfWorld */ false );
            DestroyedWorld = World;
        }
    }

    /** Destroy the world, the viewport and the game instance. */
    void Destroy()
    {
        if( !GameInstance )
            return;

        DestroyWorld();

        if( FWorldContext* WorldContext = GameInstance->GetWorldContext() )
        {
            WorldContext->GameViewport = nullptr;
        }
        GameInstance->Shutdown();
        if( DestroyedWorld )
        {
            GEngine->DestroyWorldContext( DestroyedWorld );
        }

        ViewportClient->MarkAsGarbage();
        GameInstance->MarkAsGarbage();
        GameInstance = nullptr;
        Subsystem = nullptr;
    }

    /** Return the number of widgets added to the viewport. */
    int32 GetViewportWidgetCount() const
    {
        return ViewportClient ? ViewportClient->GetViewportWidgetCount() : 0;
    }

    UGameInstance* GameInstance = nullptr;
    UInteractiveStoryboardTestViewportClient* ViewportClient = nullptr;
    UInteractiveStoryboardSubsystem* Subsystem = nullptr;
    UWorld* DestroyedWorld = nullptr;
};

/** Create a panel of a board, added to the board. */
template<typename PanelT>
PanelT*
AddTestPanel( UInteractiveStoryboardBoard& Board )
{
    PanelT* Panel = NewObject<PanelT>( &Board );
    Board.AddPanel( Panel );

    return Panel;
}

/** Return the endpoint of a value of a panel. */
inline FInteractiveStoryboardEndpoint
PanelValue( const UInteractiveStoryboardPanel* Panel, const TCHAR* Value )
{
    return FInteractiveStoryboardEndpoint( Panel ? Panel->GetId() : FGuid(), FName( Value ) );
}

/** Return the endpoint of a value of the board itself. */
inline FInteractiveStoryboardEndpoint
BoardValue( const TCHAR* Value )
{
    return FInteractiveStoryboardEndpoint( FGuid(), FName( Value ) );
}

/**
 * Emulate an edition of a property of a board in the Details panel.
 *
 * Call PreEditChange(), apply the edition, then call
 * PostEditChangeProperty(). Return false if the property is not found.
 */
inline bool
EditBoardProperty( UInteractiveStoryboardBoard& Board, const TCHAR* PropertyName, EPropertyChangeType::Type ChangeType, TFunctionRef<void()> Edit )
{
    FProperty* Property = FindFProperty<FProperty>( UInteractiveStoryboardBoard::StaticClass(), PropertyName );
    if( !Property )
        return false;

    Board.PreEditChange( Property );
    Edit();
    FPropertyChangedEvent PropertyChangedEvent( Property, ChangeType );
    Board.PostEditChangeProperty( PropertyChangedEvent );

    return true;
}

/**
 * Valid storyboard, without validation errors nor warnings:
 *
 *   Board 'Chapter' (inputs: Start, Retry / outputs: Win, Lose)
 *   - Start             -> Intro.Enter
 *   - Retry             -> Combat.Start
 *   - Intro.Next        -> Combat.Start
 *   - Combat.Won        -> End.Enter
 *   - Combat.Lost       -> Lose
 *   - End.Done          -> Win
 *   - End.Again         -> Intro.Enter
 *
 *   Board 'Combat' (inputs: Start / outputs: Won, Lost)
 *   - Start             -> Fight.Enter
 *   - Fight.Won         -> Won
 *   - Fight.Lost        -> Lost
 *
 * Intro, End and Fight are scene panels, Combat is a board panel.
 */
struct FTestStoryboard
{
    /** Create the scenes and the boards. Return false on failure. */
    bool Create()
    {
        IntroScene = CreateSceneBlueprintWithOutputs( { TEXT( "Next" ) } );
        EndScene = CreateSceneBlueprintWithOutputs( { TEXT( "Done" ), TEXT( "Again" ) } );
        FightScene = CreateSceneBlueprintWithOutputs( { TEXT( "Won" ), TEXT( "Lost" ) } );
        if( !IntroScene || !EndScene || !FightScene )
            return false;

        // A package per storyboard, so the fixed names of the boards never collide with the boards of a previous test
        UPackage* Package = CreateTestPackage( TEXT( "Storyboard" ) );

        CombatBoard = NewObject<UInteractiveStoryboardBoard>( Package, TEXT( "Combat" ) );
        CombatBoard->SetInputValues( { TEXT( "Start" ) } );
        CombatBoard->SetOutputValues( { TEXT( "Won" ), TEXT( "Lost" ) } );
        Fight = AddTestPanel<UInteractiveStoryboardScenePanel>( *CombatBoard );
        Fight->SetSceneClass( FightScene->GeneratedClass.Get() );
        CombatBoard->AddLink( BoardValue( TEXT( "Start" ) ), PanelValue( Fight, TEXT( "Enter" ) ) );
        CombatBoard->AddLink( PanelValue( Fight, TEXT( "Won" ) ), BoardValue( TEXT( "Won" ) ) );
        CombatBoard->AddLink( PanelValue( Fight, TEXT( "Lost" ) ), BoardValue( TEXT( "Lost" ) ) );

        ChapterBoard = NewObject<UInteractiveStoryboardBoard>( Package, TEXT( "Chapter" ) );
        ChapterBoard->SetInputValues( { TEXT( "Start" ), TEXT( "Retry" ) } );
        ChapterBoard->SetOutputValues( { TEXT( "Win" ), TEXT( "Lose" ) } );
        Intro = AddTestPanel<UInteractiveStoryboardScenePanel>( *ChapterBoard );
        Intro->SetSceneClass( IntroScene->GeneratedClass.Get() );
        Combat = AddTestPanel<UInteractiveStoryboardBoardPanel>( *ChapterBoard );
        Combat->SetBoard( CombatBoard );
        End = AddTestPanel<UInteractiveStoryboardScenePanel>( *ChapterBoard );
        End->SetSceneClass( EndScene->GeneratedClass.Get() );

        ChapterBoard->AddLink( BoardValue( TEXT( "Start" ) ), PanelValue( Intro, TEXT( "Enter" ) ) );
        ChapterBoard->AddLink( BoardValue( TEXT( "Retry" ) ), PanelValue( Combat, TEXT( "Start" ) ) );
        ChapterBoard->AddLink( PanelValue( Intro, TEXT( "Next" ) ), PanelValue( Combat, TEXT( "Start" ) ) );
        ChapterBoard->AddLink( PanelValue( Combat, TEXT( "Won" ) ), PanelValue( End, TEXT( "Enter" ) ) );
        ChapterBoard->AddLink( PanelValue( Combat, TEXT( "Lost" ) ), BoardValue( TEXT( "Lose" ) ) );
        ChapterBoard->AddLink( PanelValue( End, TEXT( "Done" ) ), BoardValue( TEXT( "Win" ) ) );
        ChapterBoard->AddLink( PanelValue( End, TEXT( "Again" ) ), PanelValue( Intro, TEXT( "Enter" ) ) );

        return true;
    }

    /** Destroy the boards and the scenes. */
    void Destroy()
    {
        const TArray<UInteractiveStoryboardBoard*> Boards { ChapterBoard, CombatBoard };
        for( UInteractiveStoryboardBoard* Board : Boards )
        {
            if( Board )
            {
                Board->MarkAsGarbage();
            }
        }
        ChapterBoard = nullptr;
        CombatBoard = nullptr;

        DestroyTestBlueprint( IntroScene );
        DestroyTestBlueprint( EndScene );
        DestroyTestBlueprint( FightScene );
    }

    UWidgetBlueprint* IntroScene = nullptr;
    UWidgetBlueprint* EndScene = nullptr;
    UWidgetBlueprint* FightScene = nullptr;

    UInteractiveStoryboardBoard* ChapterBoard = nullptr;
    UInteractiveStoryboardBoard* CombatBoard = nullptr;

    UInteractiveStoryboardScenePanel* Intro = nullptr;
    UInteractiveStoryboardBoardPanel* Combat = nullptr;
    UInteractiveStoryboardScenePanel* End = nullptr;
    UInteractiveStoryboardScenePanel* Fight = nullptr;
};

} // namespace Tests
} // namespace InteractiveStoryboard
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
