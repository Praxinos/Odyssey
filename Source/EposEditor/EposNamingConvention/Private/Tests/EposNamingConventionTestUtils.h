// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameRate.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"

#include "Board/BoardSequence.h"
#include "Settings/NamingConventionSettings.h"
#include "Shot/ShotSequence.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace NamingConventionTests
{

/** Flags of the automation tests of the Epos naming convention. */
inline constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/**
 * Give known values to the naming convention settings, and restore the values of the user on destruction.
 *
 * Nothing is saved to the configuration file.
 *
 * Each number of digits differs from its default value and from the other ones:
 * - seasons on 3 digits, episodes on 5 digits;
 * - boards: pattern "tb_{board-index}", index on 3 digits;
 * - shots: pattern "ts_{shot-index}_{take-index}", index on 5 digits, take on 3 digits.
 */
struct FTestNamingSettings
{
    FTestNamingSettings()
        : Settings( GetMutableDefault<UNamingConventionSettings>() )
        , PreviousGlobalNaming( Settings->GlobalNaming )
        , PreviousBoardNaming( Settings->BoardNaming )
        , PreviousShotNaming( Settings->ShotNaming )
    {
        Settings->GlobalNaming.SeasonNumDigits = 3;
        Settings->GlobalNaming.EpisodeNumDigits = 5;

        Settings->BoardNaming.Pattern = TEXT( "tb_{board-index}" );
        Settings->BoardNaming.IndexFormat.NumDigits = 3;

        Settings->ShotNaming.Pattern = TEXT( "ts_{shot-index}_{take-index}" );
        Settings->ShotNaming.IndexFormat.NumDigits = 5;
        Settings->ShotNaming.TakeFormat.NumDigits = 3;
    }

    ~FTestNamingSettings()
    {
        Settings->GlobalNaming = PreviousGlobalNaming;
        Settings->BoardNaming = PreviousBoardNaming;
        Settings->ShotNaming = PreviousShotNaming;
    }

    FTestNamingSettings( const FTestNamingSettings& ) = delete;
    FTestNamingSettings& operator=( const FTestNamingSettings& ) = delete;

    /** The settings object of the editor. */
    UNamingConventionSettings* Settings;

private:
    FNamingConventionGlobal PreviousGlobalNaming;
    FNamingConventionBoard PreviousBoardNaming;
    FNamingConventionShot PreviousShotNaming;
};

/** Create an empty transient package for a test object. */
inline UPackage*
CreateTestPackage( const TCHAR* BaseName )
{
    const FString PackageName = FString::Printf( TEXT( "/Temp/EposNamingConventionTests/%s_%s" ), BaseName, *FGuid::NewGuid().ToString() );
    UPackage* Package = CreatePackage( *PackageName );
    Package->SetFlags( RF_Transient );

    return Package;
}

/** Create a transient board named "TestBoard", with the index of its name elements. */
inline UBoardSequence*
CreateTestBoard( int32 Index )
{
    UBoardSequence* Board = NewObject<UBoardSequence>( CreateTestPackage( TEXT( "Board" ) ), TEXT( "TestBoard" ), RF_Transient );
    Board->Initialize( FFrameRate( 24000, 1 ), FFrameRate( 24, 1 ) );
    Board->NameElements.Index = Index;

    return Board;
}

/** Create a transient shot named "TestShot", with the index and the take index of its name elements. */
inline UShotSequence*
CreateTestShot( int32 Index, int32 TakeIndex )
{
    UShotSequence* Shot = NewObject<UShotSequence>( CreateTestPackage( TEXT( "Shot" ) ), TEXT( "TestShot" ), RF_Transient );
    Shot->Initialize( FFrameRate( 24000, 1 ), FFrameRate( 24, 1 ) );
    Shot->NameElements.Index = Index;
    Shot->NameElements.TakeIndex = TakeIndex;

    return Shot;
}

/** Fill the name elements shared by boards and shots with one distinct value per element. */
inline void
SetTestCommonNameElements( FSequenceNameElements& NameElements )
{
    NameElements.StudioName = TEXT( "Studio" );
    NameElements.StudioAcronym = TEXT( "ST" );
    NameElements.LicenseName = TEXT( "License" );
    NameElements.LicenseAcronym = TEXT( "LI" );
    NameElements.ProductionName = TEXT( "Production" );
    NameElements.ProductionAcronym = TEXT( "PR" );
    NameElements.Part = TEXT( "B" );
    NameElements.Initials = TEXT( "XY" );
}

/** The pattern using every text keyword shared by boards and shots. */
inline const TCHAR* TestCommonPattern = TEXT( "{studio-name}|{studio-acronym}|{license-name}|{license-acronym}|{production-name}|{production-acronym}|{part}|{initials}" );

/** The name TestCommonPattern gives with the values of SetTestCommonNameElements(). */
inline const TCHAR* TestCommonName = TEXT( "Studio|ST|License|LI|Production|PR|B|XY" );

} // namespace NamingConventionTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
