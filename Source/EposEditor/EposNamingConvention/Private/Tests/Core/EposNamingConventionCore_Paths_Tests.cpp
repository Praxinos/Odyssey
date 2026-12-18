// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "MovieSceneSequenceID.h"

#include "NamingConvention.h"
#include "SequenceNameElements.h"
#include "Tests/EposNamingConventionTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-038: the take index when the takes are not in increasing order, or when the index of the shot is not above the take indexes
//   (the tests use one or two takes in increasing order, under the index of the shot: the result is the same whatever the comparison);
// - EPOS-BUG-039: the takes of a section which is not a board section;
// - EPOS-BUG-043: the name elements when the parent is a shot, or when the root is not a board;
// - EPOS-BUG-044: a player without root sequence;
// - EPOS-BUG-045: the parent paths of the animations (never filled);
// - EPOS-BUG-046: the hierarchy read by the shots (the test player gives the same one by both ways).
// Not tested either:
// - a sibling playing a sequence which is neither a board nor a shot: FindSiblingNameElements stops on checkNoEntry();
// - the folders of the animations (FindAllAnimationPaths with animation actors holding a UOdysseyAnimation, and the same fallback in GetRootPath):
//   they need valid animation assets, deferred to an Assets test file;
// - the index 'between' two siblings: the index never depends on the frame, only the copied name elements do.
//
// Every sequence lives in a transient package of '/Temp/EposNamingConventionTests/<test>/...': the expected folders are these literal paths.
// The values of the settings come from FTestNamingSettings.

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetFolderOfSiblingsTest, "Odyssey.Epos.NamingConvention.BoardAsset.FolderIsTheMostUsedByTheSiblings", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetFolderOfSiblingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardSiblings/Storyboard" ) );
    UBoardSequence* Nested = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardSiblings/Seldom/Nested" ), 20 );
    FTestSequences::AddSection( Nested, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardSiblings/Elsewhere/ShotA" ), 10, 1 ), 0, 24 );
    FTestSequences::AddSection( Nested, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardSiblings/Elsewhere/ShotB" ), 20, 1 ), 24, 24 );
    FTestSequences::AddSection( Nested, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardSiblings/Elsewhere/ShotC" ), 30, 1 ), 48, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardSiblings/Often/ShotD" ), 40, 1 ), 0, 24 );
    FTestSequences::AddSection( Root, Nested, 24, 72 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardSiblings/Often/ShotE" ), 50, 1 ), 96, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "A new board goes in the folder most of the sequences of its parent board are in, whatever the folders of the other sequences" ), Path, FString( TEXT( "/Temp/EposNamingConventionTests/BoardSiblings/Often" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetFolderOfHierarchyTest, "Odyssey.Epos.NamingConvention.BoardAsset.FolderIsTheMostUsedOfTheHierarchyWithoutSibling", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetFolderOfHierarchyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardHierarchy/Storyboard" ) );
    UBoardSequence* Nested = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardHierarchy/Nested/Board" ), 20 );
    UBoardSequence* Empty = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardHierarchy/Empty/Board" ), 30 );
    FTestSequences::AddSection( Nested, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardHierarchy/Often/ShotA" ), 10, 1 ), 0, 24 );
    FTestSequences::AddSection( Nested, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardHierarchy/Often/ShotB" ), 20, 1 ), 24, 24 );
    FTestSequences::AddSection( Root, Nested, 0, 48 );
    FTestSequences::AddSection( Root, Empty, 48, 24 );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID EmptyID = Player.FindSequenceID( Empty );
    if( !EmptyID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the board the new sequence goes in" ) );
        return false;
    }

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Empty, EmptyID, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "The first board of an empty board goes in the folder most of the sequences of the storyboard are in" ), Path, FString( TEXT( "/Temp/EposNamingConventionTests/BoardHierarchy/Often" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetFolderOfRootTest, "Odyssey.Epos.NamingConvention.BoardAsset.FolderDerivesFromTheRootWithoutSubSequence", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetFolderOfRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardRoot/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "The first board of a storyboard goes in the folder named after the storyboard, with the suffix '_Private'" ), Path, FString( TEXT( "/Temp/EposNamingConventionTests/BoardRoot/Storyboard_Private" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetPathNameTest, "Odyssey.Epos.NamingConvention.BoardAsset.PathNameIsTheFolderThenThePrefixedName", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetPathNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardPathName/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    const FString PathName = NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "The asset name of a new board starts with the prefix of the boards" ), Name.Left( 3 ), FString( TEXT( "BS_" ) ) );
    FGuid ParsedGuid;
    TestTrue( TEXT( "The asset name of a new board ends, after the prefix, with a guid written as 32 hexadecimal digits" ), FGuid::ParseExact( Name.RightChop( 3 ), EGuidFormats::Digits, ParsedGuid ) );
    TestEqual( TEXT( "The path name of a new board is its folder followed by its asset name" ), PathName, FString( TEXT( "/Temp/EposNamingConventionTests/BoardPathName/Storyboard_Private/" ) ) + Name );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetNewNameTest, "Odyssey.Epos.NamingConvention.BoardAsset.NameIsNewAtEachCall", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetNewNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardNewName/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString FirstName;
    FString SecondName;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, FirstName, Elements );
    NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, SecondName, Elements );

    TestNotEqual( TEXT( "Two boards generated one after the other in the same storyboard get different asset names" ), FirstName, SecondName );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetIndexStartTest, "Odyssey.Epos.NamingConvention.BoardAsset.Index.StartsAtTheStartNumber", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetIndexStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardIndexStart/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "The first board of a storyboard gets the start number of the boards" ), Elements.Index, 7 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetIndexNextTest, "Odyssey.Epos.NamingConvention.BoardAsset.Index.FollowsTheHighestBoard", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetIndexNextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardIndexNext/Storyboard" ) );
    FTestSequences::AddSection( Root, Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardIndexNext/BoardA" ), 50 ), 0, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardIndexNext/BoardB" ), 30 ), 24, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "A new board gets the highest index of the boards of the storyboard, plus the increment of the boards" ), Elements.Index, 55 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetIndexNestedTest, "Odyssey.Epos.NamingConvention.BoardAsset.Index.CountsTheBoardsOfTheNestedBoards", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetIndexNestedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardIndexNested/Storyboard" ) );
    UBoardSequence* Nested = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardIndexNested/Nested" ), 20 );
    FTestSequences::AddSection( Nested, Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardIndexNested/Deep" ), 60 ), 0, 24 );
    FTestSequences::AddSection( Root, Nested, 0, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "A new board of the root follows the highest index of the whole storyboard, the boards of the nested boards included" ), Elements.Index, 65 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetIndexShotsTest, "Odyssey.Epos.NamingConvention.BoardAsset.Index.ShotsAreNotCounted", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetIndexShotsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardIndexShots/Storyboard" ) );
    FTestSequences::AddSection( Root, Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardIndexShots/Board" ), 20 ), 0, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardIndexShots/Shot" ), 80, 1 ), 24, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "A new board follows the highest index of the boards, not the higher index of a shot" ), Elements.Index, 25 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetIndexWithCopiedSiblingTest, "Odyssey.Epos.NamingConvention.BoardAsset.Index.IsKeptWhenTheSiblingIsCopied", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetIndexWithCopiedSiblingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardIndexCopied/Storyboard" ) );
    UBoardSequence* Sibling = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardIndexCopied/Sibling" ), 50 );
    Sibling->NameElements.StudioName = TEXT( "SiblingStudio" );
    FTestSequences::AddSection( Root, Sibling, 0, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );
    if( Elements.StudioName != TEXT( "SiblingStudio" ) )
    {
        AddError( TEXT( "The name elements of the sibling board are not copied: the test cannot tell if the copy keeps the new index" ) );
        return false;
    }

    TestEqual( TEXT( "A new board which copies the name elements of the board 50 gets the index 50 plus the increment of the boards, not the index of the board it copies" ), Elements.Index, 55 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetElementsOfSiblingAtFrameTest, "Odyssey.Epos.NamingConvention.BoardAsset.Elements.SiblingAtTheFrameIsCopied", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetElementsOfSiblingAtFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardElementsFrame/Storyboard" ) );
    UShotSequence* FirstShot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardElementsFrame/FirstShot" ), 10, 1 );
    FirstShot->NameElements.StudioName = TEXT( "FirstStudio" );
    UShotSequence* SecondShot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardElementsFrame/SecondShot" ), 20, 1 );
    SecondShot->NameElements.StudioName = TEXT( "SecondStudio" );
    FTestSequences::AddSection( Root, FirstShot, 0, 24 );
    FTestSequences::AddSection( Root, SecondShot, 24, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 30 ), Path, Name, Elements );

    TestEqual( TEXT( "A new board created on the frame 30 takes the name elements of the sequence played on [24, 48), not the ones of the sequence played on [0, 24)" ), Elements.StudioName, FString( TEXT( "SecondStudio" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetElementsOfNearestSiblingTest, "Odyssey.Epos.NamingConvention.BoardAsset.Elements.PreviousSiblingIsCopiedAfterTheLastSection", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetElementsOfNearestSiblingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardElementsNearest/Storyboard" ) );
    UShotSequence* FirstShot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardElementsNearest/FirstShot" ), 10, 1 );
    FirstShot->NameElements.StudioName = TEXT( "FirstStudio" );
    UShotSequence* SecondShot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardElementsNearest/SecondShot" ), 20, 1 );
    SecondShot->NameElements.StudioName = TEXT( "SecondStudio" );
    FTestSequences::AddSection( Root, FirstShot, 0, 24 );
    FTestSequences::AddSection( Root, SecondShot, 24, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 100 ), Path, Name, Elements );

    TestEqual( TEXT( "A new board created on the frame 100, after the last section, takes the name elements of the last sequence, played on [24, 48)" ), Elements.StudioName, FString( TEXT( "SecondStudio" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetElementsWholeCopyTest, "Odyssey.Epos.NamingConvention.BoardAsset.Elements.EveryElementOfTheSiblingIsCopied", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetElementsWholeCopyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    FTestNamingSettings NamingSettings;
    NamingSettings.Settings->GlobalNaming.IsSerie = false;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardElementsWhole/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardElementsWhole/Shot" ), 10, 1 );
    SetTestCommonNameElements( Shot->NameElements );
    Shot->NameElements.IsSerie = true;
    Shot->NameElements.Season = 2;
    Shot->NameElements.Episode = 9;
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "The studio name of the sibling is copied" ), Elements.StudioName, FString( TEXT( "Studio" ) ) );
    TestEqual( TEXT( "The studio acronym of the sibling is copied" ), Elements.StudioAcronym, FString( TEXT( "ST" ) ) );
    TestEqual( TEXT( "The license name of the sibling is copied" ), Elements.LicenseName, FString( TEXT( "License" ) ) );
    TestEqual( TEXT( "The license acronym of the sibling is copied" ), Elements.LicenseAcronym, FString( TEXT( "LI" ) ) );
    TestEqual( TEXT( "The production name of the sibling is copied" ), Elements.ProductionName, FString( TEXT( "Production" ) ) );
    TestEqual( TEXT( "The production acronym of the sibling is copied" ), Elements.ProductionAcronym, FString( TEXT( "PR" ) ) );
    TestTrue( TEXT( "The 'is a serie' choice of the sibling is copied, not the one of the settings" ), Elements.IsSerie );
    TestEqual( TEXT( "The season of the sibling is copied" ), Elements.Season, 2 );
    TestEqual( TEXT( "The episode of the sibling is copied" ), Elements.Episode, 9 );
    TestEqual( TEXT( "The part of the sibling is copied" ), Elements.Part, FString( TEXT( "B" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetElementsOfParentTest, "Odyssey.Epos.NamingConvention.BoardAsset.Elements.ParentBoardIsCopiedWhenTheSiblingHasNoStudio", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetElementsOfParentTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardElementsParent/Storyboard" ) );
    Root->NameElements.StudioName = TEXT( "RootStudio" );
    UBoardSequence* Nested = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardElementsParent/Nested" ), 20 );
    Nested->NameElements.StudioName = TEXT( "ParentStudio" );
    FTestSequences::AddSection( Nested, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardElementsParent/Shot" ), 10, 1 ), 0, 24 );
    FTestSequences::AddSection( Root, Nested, 0, 24 );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID NestedID = Player.FindSequenceID( Nested );
    if( !NestedID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the board the new sequence goes in" ) );
        return false;
    }

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Nested, NestedID, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "Beside a sibling without studio name, a new board takes the name elements of its parent board, before the ones of the root" ), Elements.StudioName, FString( TEXT( "ParentStudio" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetElementsOfRootTest, "Odyssey.Epos.NamingConvention.BoardAsset.Elements.RootBoardIsCopiedWhenTheParentHasNoStudio", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetElementsOfRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardElementsRoot/Storyboard" ) );
    Root->NameElements.StudioName = TEXT( "RootStudio" );
    UBoardSequence* Nested = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardElementsRoot/Nested" ), 20 );
    FTestSequences::AddSection( Nested, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardElementsRoot/Shot" ), 10, 1 ), 0, 24 );
    UShotSequence* OtherShot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardElementsRoot/OtherShot" ), 20, 1 );
    OtherShot->NameElements.StudioName = TEXT( "OtherStudio" );
    FTestSequences::AddSection( Root, Nested, 0, 24 );
    FTestSequences::AddSection( Root, OtherShot, 24, 24 );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID NestedID = Player.FindSequenceID( Nested );
    if( !NestedID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the board the new sequence goes in" ) );
        return false;
    }

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Nested, NestedID, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "Without studio name in its sibling and in its parent board, a new board takes the name elements of the root board, before the ones of another sequence" ), Elements.StudioName, FString( TEXT( "RootStudio" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetElementsOfAnySequenceTest, "Odyssey.Epos.NamingConvention.BoardAsset.Elements.AnotherSequenceIsCopiedWhenTheRootHasNoStudio", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetElementsOfAnySequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardElementsAny/Storyboard" ) );
    UShotSequence* OtherShot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardElementsAny/OtherShot" ), 20, 1 );
    OtherShot->NameElements.StudioName = TEXT( "OtherStudio" );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardElementsAny/Shot" ), 10, 1 ), 0, 24 );
    FTestSequences::AddSection( Root, OtherShot, 24, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "Without studio name in its sibling and in the root board, a new board takes the name elements of a sequence of the storyboard which has one, before the ones of the settings" ), Elements.StudioName, FString( TEXT( "OtherStudio" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetElementsOfSettingsTest, "Odyssey.Epos.NamingConvention.BoardAsset.Elements.GlobalSettingsAreCopiedWithoutAnyStudio", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetElementsOfSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardElementsSettings/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "The studio name of the settings is copied" ), Elements.StudioName, FString( TEXT( "GlobalStudio" ) ) );
    TestEqual( TEXT( "The studio acronym of the settings is copied" ), Elements.StudioAcronym, FString( TEXT( "GS" ) ) );
    TestEqual( TEXT( "The license name of the settings is copied" ), Elements.LicenseName, FString( TEXT( "GlobalLicense" ) ) );
    TestEqual( TEXT( "The license acronym of the settings is copied" ), Elements.LicenseAcronym, FString( TEXT( "GL" ) ) );
    TestEqual( TEXT( "The production name of the settings is copied" ), Elements.ProductionName, FString( TEXT( "GlobalProduction" ) ) );
    TestEqual( TEXT( "The production acronym of the settings is copied" ), Elements.ProductionAcronym, FString( TEXT( "GP" ) ) );
    TestTrue( TEXT( "The 'is a serie' choice of the settings is copied" ), Elements.IsSerie );
    TestEqual( TEXT( "The season of the settings is copied" ), Elements.Season, 4 );
    TestEqual( TEXT( "The episode of the settings is copied" ), Elements.Episode, 6 );
    TestEqual( TEXT( "The part of the settings is copied" ), Elements.Part, FString( TEXT( "GlobalPart" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingBoardAssetElementsInitialsTest, "Odyssey.Epos.NamingConvention.BoardAsset.Elements.InitialsAreTheOnesOfTheUser", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingBoardAssetElementsInitialsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/BoardElementsInitials/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/BoardElementsInitials/Shot" ), 10, 1 );
    SetTestCommonNameElements( Shot->NameElements );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FBoardNameElements Elements;
    NamingConvention::GenerateBoardAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "A new board gets the initials of the user settings, not the initials 'XY' of the sibling it copies" ), Elements.Initials, FString( TEXT( "TU" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingShotAssetFolderOfSiblingsTest, "Odyssey.Epos.NamingConvention.ShotAsset.FolderIsTheMostUsedByTheSiblings", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingShotAssetFolderOfSiblingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotSiblings/Storyboard" ) );
    UBoardSequence* Nested = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotSiblings/Boards/Nested" ), 20 );
    FTestSequences::AddSection( Nested, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotSiblings/Often/ShotA" ), 10, 1 ), 0, 24 );
    FTestSequences::AddSection( Nested, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotSiblings/Seldom/ShotB" ), 20, 1 ), 24, 24 );
    FTestSequences::AddSection( Nested, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotSiblings/Often/ShotC" ), 30, 1 ), 48, 24 );
    FTestSequences::AddSection( Root, Nested, 0, 72 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotSiblings/Elsewhere/ShotD" ), 40, 1 ), 72, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotSiblings/Elsewhere/ShotE" ), 50, 1 ), 96, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotSiblings/Elsewhere/ShotF" ), 60, 1 ), 120, 24 );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID NestedID = Player.FindSequenceID( Nested );
    if( !NestedID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the board the new sequence goes in" ) );
        return false;
    }

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateShotAssetPathName( Player, *Nested, NestedID, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "A new shot of a nested board goes in the folder most of the sequences of that board are in, whatever the folders of the other sequences" ), Path, FString( TEXT( "/Temp/EposNamingConventionTests/ShotSiblings/Often" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingShotAssetFolderOfHierarchyTest, "Odyssey.Epos.NamingConvention.ShotAsset.FolderIsTheMostUsedOfTheHierarchyWithoutSibling", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingShotAssetFolderOfHierarchyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotHierarchy/Storyboard" ) );
    UBoardSequence* Nested = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotHierarchy/Nested/Board" ), 20 );
    UBoardSequence* Empty = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotHierarchy/Empty/Board" ), 30 );
    FTestSequences::AddSection( Nested, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotHierarchy/Often/ShotA" ), 10, 1 ), 0, 24 );
    FTestSequences::AddSection( Nested, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotHierarchy/Often/ShotB" ), 20, 1 ), 24, 24 );
    FTestSequences::AddSection( Root, Nested, 0, 48 );
    FTestSequences::AddSection( Root, Empty, 48, 24 );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID EmptyID = Player.FindSequenceID( Empty );
    if( !EmptyID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the board the new sequence goes in" ) );
        return false;
    }

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateShotAssetPathName( Player, *Empty, EmptyID, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "The first shot of an empty board goes in the folder most of the sequences of the storyboard are in" ), Path, FString( TEXT( "/Temp/EposNamingConventionTests/ShotHierarchy/Often" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingShotAssetFolderOfRootTest, "Odyssey.Epos.NamingConvention.ShotAsset.FolderDerivesFromTheRootWithoutSubSequence", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingShotAssetFolderOfRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotRoot/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateShotAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "The first shot of a storyboard goes in the folder named after the storyboard, with the suffix '_Private'" ), Path, FString( TEXT( "/Temp/EposNamingConventionTests/ShotRoot/Storyboard_Private" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingShotAssetPathNameTest, "Odyssey.Epos.NamingConvention.ShotAsset.PathNameIsTheFolderThenThePrefixedName", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingShotAssetPathNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotPathName/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    const FString PathName = NamingConvention::GenerateShotAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "The asset name of a new shot starts with the prefix of the shots" ), Name.Left( 3 ), FString( TEXT( "SS_" ) ) );
    FGuid ParsedGuid;
    TestTrue( TEXT( "The asset name of a new shot ends, after the prefix, with a guid written as 32 hexadecimal digits" ), FGuid::ParseExact( Name.RightChop( 3 ), EGuidFormats::Digits, ParsedGuid ) );
    TestEqual( TEXT( "The path name of the first shot of a storyboard is the folder named after the storyboard with the suffix '_Private', followed by its asset name" ), PathName, FString( TEXT( "/Temp/EposNamingConventionTests/ShotPathName/Storyboard_Private/" ) ) + Name );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingShotAssetNewNameTest, "Odyssey.Epos.NamingConvention.ShotAsset.NameIsNewAtEachCall", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingShotAssetNewNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotNewName/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString FirstName;
    FString SecondName;
    FShotNameElements Elements;
    NamingConvention::GenerateShotAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, FirstName, Elements );
    NamingConvention::GenerateShotAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, SecondName, Elements );

    TestNotEqual( TEXT( "Two shots generated one after the other in the same storyboard get different asset names" ), FirstName, SecondName );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingShotAssetIndexStartTest, "Odyssey.Epos.NamingConvention.ShotAsset.Index.StartsAtTheStartNumber", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingShotAssetIndexStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotIndexStart/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateShotAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "The first shot of a storyboard gets the start number of the shots" ), Elements.Index, 8 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingShotAssetIndexNextTest, "Odyssey.Epos.NamingConvention.ShotAsset.Index.FollowsTheHighestShotOfTheStoryboard", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingShotAssetIndexNextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotIndexNext/Storyboard" ) );
    UBoardSequence* Nested = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotIndexNext/Nested" ), 20 );
    FTestSequences::AddSection( Nested, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotIndexNext/NestedShot" ), 60, 1 ), 0, 24 );
    FTestSequences::AddSection( Root, Nested, 0, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotIndexNext/Shot" ), 20, 1 ), 24, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateShotAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "A new shot of the root gets the highest index of the shots of the whole storyboard, the ones of the nested boards included, plus the increment of the shots" ), Elements.Index, 66 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingShotAssetIndexWithoutTakeTest, "Odyssey.Epos.NamingConvention.ShotAsset.Index.ShotWithoutTakeIndexIsNotCounted", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingShotAssetIndexWithoutTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotIndexWithoutTake/Storyboard" ) );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotIndexWithoutTake/ShotWithoutTake" ), 80, INDEX_NONE ), 0, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotIndexWithoutTake/Shot" ), 20, 1 ), 24, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateShotAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "A new shot follows the highest index of the shots having an index and a take index, not the higher index of a shot without take index" ), Elements.Index, 26 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingShotAssetIndexBoardsTest, "Odyssey.Epos.NamingConvention.ShotAsset.Index.BoardsAreNotCounted", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingShotAssetIndexBoardsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotIndexBoards/Storyboard" ) );
    FTestSequences::AddSection( Root, Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotIndexBoards/Board" ), 90 ), 0, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotIndexBoards/Shot" ), 20, 1 ), 24, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateShotAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "A new shot follows the highest index of the shots, not the higher index of a board" ), Elements.Index, 26 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingShotAssetIndexWithCopiedSiblingTest, "Odyssey.Epos.NamingConvention.ShotAsset.Index.IsKeptWhenTheSiblingIsCopied", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingShotAssetIndexWithCopiedSiblingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotIndexCopied/Storyboard" ) );
    UShotSequence* Sibling = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotIndexCopied/Sibling" ), 20, 9 );
    Sibling->NameElements.StudioName = TEXT( "SiblingStudio" );
    FTestSequences::AddSection( Root, Sibling, 0, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateShotAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );
    if( Elements.StudioName != TEXT( "SiblingStudio" ) )
    {
        AddError( TEXT( "The name elements of the sibling shot are not copied: the test cannot tell if the copy keeps the new index" ) );
        return false;
    }

    TestEqual( TEXT( "A new shot which copies the name elements of the shot 20 gets the index 20 plus the increment of the shots, not the index of the shot it copies" ), Elements.Index, 26 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingShotAssetTakeIndexTest, "Odyssey.Epos.NamingConvention.ShotAsset.TakeIndex.IsTheStartNumberOfTheTakes", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingShotAssetTakeIndexTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotTakeIndex/Storyboard" ) );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotTakeIndex/Shot" ), 20, 9 ), 0, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateShotAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "A new shot is its own first take: it gets the start number of the takes, whatever the take index of the other shots" ), Elements.TakeIndex, 3 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingShotAssetTakeIndexWithCopiedSiblingTest, "Odyssey.Epos.NamingConvention.ShotAsset.TakeIndex.IsKeptWhenTheSiblingIsCopied", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingShotAssetTakeIndexWithCopiedSiblingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotTakeIndexCopied/Storyboard" ) );
    UShotSequence* Sibling = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotTakeIndexCopied/Sibling" ), 20, 9 );
    Sibling->NameElements.StudioName = TEXT( "SiblingStudio" );
    FTestSequences::AddSection( Root, Sibling, 0, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateShotAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );
    if( Elements.StudioName != TEXT( "SiblingStudio" ) )
    {
        AddError( TEXT( "The name elements of the sibling shot are not copied: the test cannot tell if the copy keeps the new take index" ) );
        return false;
    }

    TestEqual( TEXT( "A new shot which copies the name elements of a shot whose take index is 9 gets the start number of the takes, not the take index of the shot it copies" ), Elements.TakeIndex, 3 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingShotAssetElementsOfSiblingAtFrameTest, "Odyssey.Epos.NamingConvention.ShotAsset.Elements.SiblingAtTheFrameIsCopied", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingShotAssetElementsOfSiblingAtFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotElementsFrame/Storyboard" ) );
    UShotSequence* FirstShot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotElementsFrame/FirstShot" ), 10, 1 );
    FirstShot->NameElements.StudioName = TEXT( "FirstStudio" );
    UShotSequence* SecondShot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotElementsFrame/SecondShot" ), 20, 1 );
    SecondShot->NameElements.StudioName = TEXT( "SecondStudio" );
    FTestSequences::AddSection( Root, FirstShot, 0, 24 );
    FTestSequences::AddSection( Root, SecondShot, 24, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateShotAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 30 ), Path, Name, Elements );

    TestEqual( TEXT( "A new shot created on the frame 30 takes the name elements of the sequence played on [24, 48), not the ones of the sequence played on [0, 24)" ), Elements.StudioName, FString( TEXT( "SecondStudio" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingShotAssetElementsOfSettingsTest, "Odyssey.Epos.NamingConvention.ShotAsset.Elements.GlobalSettingsAreCopiedWithoutAnyStudio", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingShotAssetElementsOfSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotElementsSettings/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateShotAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "The first shot of a storyboard without any studio name takes the studio name of the settings" ), Elements.StudioName, FString( TEXT( "GlobalStudio" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingShotAssetElementsInitialsTest, "Odyssey.Epos.NamingConvention.ShotAsset.Elements.InitialsAreTheOnesOfTheUser", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingShotAssetElementsInitialsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/ShotElementsInitials/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/ShotElementsInitials/Shot" ), 10, 1 );
    SetTestCommonNameElements( Shot->NameElements );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateShotAssetPathName( Player, *Root, MovieSceneSequenceID::Root, FrameToTick( 0 ), Path, Name, Elements );

    TestEqual( TEXT( "A new shot gets the initials of the user settings, not the initials 'XY' of the sibling it copies" ), Elements.Initials, FString( TEXT( "TU" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingTakeAssetFolderOfShotTest, "Odyssey.Epos.NamingConvention.TakeAsset.FolderIsTheOneOfTheShot", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingTakeAssetFolderOfShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/TakeFolder/Storyboard" ) );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeFolder/Often/ShotA" ), 10, 1 ), 0, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeFolder/Often/ShotB" ), 20, 1 ), 24, 24 );
    UMovieSceneCinematicBoardSection* ShotSection = FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeFolder/Alone/Shot" ), 30, 1 ), 48, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateTakeAssetPathName( Player, *Root, MovieSceneSequenceID::Root, ShotSection, Path, Name, Elements );

    TestEqual( TEXT( "A new take goes in the folder of the shot of its section, not in the folder most of the siblings are in" ), Path, FString( TEXT( "/Temp/EposNamingConventionTests/TakeFolder/Alone" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingTakeAssetPathNameTest, "Odyssey.Epos.NamingConvention.TakeAsset.PathNameIsTheFolderThenThePrefixedName", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingTakeAssetPathNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/TakePathName/Storyboard" ) );
    UMovieSceneCinematicBoardSection* ShotSection = FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakePathName/Shots/Shot" ), 30, 1 ), 0, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    const FString PathName = NamingConvention::GenerateTakeAssetPathName( Player, *Root, MovieSceneSequenceID::Root, ShotSection, Path, Name, Elements );

    TestEqual( TEXT( "The asset name of a new take starts with the prefix of the shots" ), Name.Left( 3 ), FString( TEXT( "SS_" ) ) );
    FGuid ParsedGuid;
    TestTrue( TEXT( "The asset name of a new take ends, after the prefix, with a guid written as 32 hexadecimal digits" ), FGuid::ParseExact( Name.RightChop( 3 ), EGuidFormats::Digits, ParsedGuid ) );
    TestEqual( TEXT( "The path name of a new take is the folder of its shot followed by its asset name" ), PathName, FString( TEXT( "/Temp/EposNamingConventionTests/TakePathName/Shots/" ) ) + Name );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingTakeAssetNewNameTest, "Odyssey.Epos.NamingConvention.TakeAsset.NameIsNewAtEachCall", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingTakeAssetNewNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/TakeNewName/Storyboard" ) );
    UMovieSceneCinematicBoardSection* ShotSection = FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeNewName/Shots/Shot" ), 30, 1 ), 0, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString FirstName;
    FString SecondName;
    FShotNameElements Elements;
    NamingConvention::GenerateTakeAssetPathName( Player, *Root, MovieSceneSequenceID::Root, ShotSection, Path, FirstName, Elements );
    NamingConvention::GenerateTakeAssetPathName( Player, *Root, MovieSceneSequenceID::Root, ShotSection, Path, SecondName, Elements );

    TestNotEqual( TEXT( "Two takes generated one after the other for the same shot get different asset names" ), FirstName, SecondName );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingTakeAssetIndexTest, "Odyssey.Epos.NamingConvention.TakeAsset.Index.IsTheOneOfTheShot", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingTakeAssetIndexTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/TakeIndex/Storyboard" ) );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeIndex/OtherShot" ), 70, 1 ), 0, 24 );
    UMovieSceneCinematicBoardSection* ShotSection = FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeIndex/Shot" ), 40, 1 ), 24, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateTakeAssetPathName( Player, *Root, MovieSceneSequenceID::Root, ShotSection, Path, Name, Elements );

    TestEqual( TEXT( "A new take keeps the index of the shot of its section" ), Elements.Index, 40 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingTakeAssetTakeIndexNextTest, "Odyssey.Epos.NamingConvention.TakeAsset.TakeIndex.FollowsTheLastTake", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingTakeAssetTakeIndexNextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/TakeNext/Storyboard" ) );
    UMovieSceneCinematicBoardSection* ShotSection = FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeNext/Shot" ), 40, 3 ), 0, 24 );
    ShotSection->AddTake( FBoardSectionTake( Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeNext/SecondTake" ), 40, 5 ) ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateTakeAssetPathName( Player, *Root, MovieSceneSequenceID::Root, ShotSection, Path, Name, Elements );

    TestEqual( TEXT( "After the takes 3 and 5 of the shot 40, a new take gets the take index 5 plus the increment of the takes" ), Elements.TakeIndex, 7 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingTakeAssetTakeIndexStartTest, "Odyssey.Epos.NamingConvention.TakeAsset.TakeIndex.StartsAtTheStartNumberWithoutNumberedTake", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingTakeAssetTakeIndexStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/TakeStart/Storyboard" ) );
    UMovieSceneCinematicBoardSection* ShotSection = FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeStart/Shot" ), 40, INDEX_NONE ), 0, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateTakeAssetPathName( Player, *Root, MovieSceneSequenceID::Root, ShotSection, Path, Name, Elements );

    TestEqual( TEXT( "A new take of a shot which has no take index gets the start number of the takes" ), Elements.TakeIndex, 3 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingTakeAssetElementsOfShotTest, "Odyssey.Epos.NamingConvention.TakeAsset.Elements.ShotOfTheSectionIsCopied", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingTakeAssetElementsOfShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/TakeElements/Storyboard" ) );
    Root->NameElements.StudioName = TEXT( "RootStudio" );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeElements/Shot" ), 40, 1 );
    Shot->NameElements.ProductionName = TEXT( "ShotProduction" );
    UMovieSceneCinematicBoardSection* ShotSection = FTestSequences::AddSection( Root, Shot, 0, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateTakeAssetPathName( Player, *Root, MovieSceneSequenceID::Root, ShotSection, Path, Name, Elements );

    TestEqual( TEXT( "A new take takes the production name of the shot of its section" ), Elements.ProductionName, FString( TEXT( "ShotProduction" ) ) );
    TestEqual( TEXT( "A new take takes the empty studio name of the shot of its section, not the one of the root board" ), Elements.StudioName, FString() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingTakeAssetElementsInitialsTest, "Odyssey.Epos.NamingConvention.TakeAsset.Elements.InitialsAreTheOnesOfTheUser", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingTakeAssetElementsInitialsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/TakeInitials/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeInitials/Shot" ), 40, 1 );
    SetTestCommonNameElements( Shot->NameElements );
    UMovieSceneCinematicBoardSection* ShotSection = FTestSequences::AddSection( Root, Shot, 0, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateTakeAssetPathName( Player, *Root, MovieSceneSequenceID::Root, ShotSection, Path, Name, Elements );

    TestEqual( TEXT( "A new take gets the initials of the user settings, not the initials 'XY' of its shot" ), Elements.Initials, FString( TEXT( "TU" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingTakeAssetEmptySectionFolderTest, "Odyssey.Epos.NamingConvention.TakeAsset.SectionWithoutShot.FolderIsTheMostUsedByTheSiblings", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingTakeAssetEmptySectionFolderTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyFolder/Storyboard" ) );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyFolder/Often/ShotA" ), 50, 1 ), 0, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyFolder/Often/ShotB" ), 60, 1 ), 24, 24 );
    UMovieSceneCinematicBoardSection* EmptySection = FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyFolder/Alone/Shot" ), 40, 1 ), 48, 24 );
    EmptySection->SetSequence( nullptr );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateTakeAssetPathName( Player, *Root, MovieSceneSequenceID::Root, EmptySection, Path, Name, Elements );

    TestEqual( TEXT( "A new take of a section which lost its shot goes in the folder most of the sequences of the board are in" ), Path, FString( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyFolder/Often" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingTakeAssetEmptySectionIndexTest, "Odyssey.Epos.NamingConvention.TakeAsset.SectionWithoutShot.IndexIsTheStartNumberOfTheShots", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingTakeAssetEmptySectionIndexTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyIndex/Storyboard" ) );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyIndex/Often/ShotA" ), 50, 1 ), 0, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyIndex/Often/ShotB" ), 60, 1 ), 24, 24 );
    UMovieSceneCinematicBoardSection* EmptySection = FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyIndex/Alone/Shot" ), 40, 1 ), 48, 24 );
    EmptySection->SetSequence( nullptr );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateTakeAssetPathName( Player, *Root, MovieSceneSequenceID::Root, EmptySection, Path, Name, Elements );

    TestEqual( TEXT( "A new take of a section which lost its shot gets the start number of the shots, whatever the indexes of the other shots" ), Elements.Index, 8 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingTakeAssetEmptySectionTakeIndexTest, "Odyssey.Epos.NamingConvention.TakeAsset.SectionWithoutShot.TakeIndexIsTheStartNumberOfTheTakes", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingTakeAssetEmptySectionTakeIndexTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyTakeIndex/Storyboard" ) );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyTakeIndex/Often/ShotA" ), 50, 5 ), 0, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyTakeIndex/Often/ShotB" ), 60, 7 ), 24, 24 );
    UMovieSceneCinematicBoardSection* EmptySection = FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyTakeIndex/Alone/Shot" ), 40, 9 ), 48, 24 );
    EmptySection->SetSequence( nullptr );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateTakeAssetPathName( Player, *Root, MovieSceneSequenceID::Root, EmptySection, Path, Name, Elements );

    TestEqual( TEXT( "A new take of a section which lost its shot gets the start number of the takes, whatever the take indexes of the other shots" ), Elements.TakeIndex, 3 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingTakeAssetEmptySectionElementsTest, "Odyssey.Epos.NamingConvention.TakeAsset.SectionWithoutShot.ElementsAreTheOnesOfTheParentBoard", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingTakeAssetEmptySectionElementsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyElements/Storyboard" ) );
    Root->NameElements.StudioName = TEXT( "RootStudio" );
    UShotSequence* OtherShot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyElements/OtherShot" ), 50, 1 );
    OtherShot->NameElements.StudioName = TEXT( "OtherStudio" );
    FTestSequences::AddSection( Root, OtherShot, 0, 24 );
    UMovieSceneCinematicBoardSection* EmptySection = FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/TakeEmptyElements/Shot" ), 40, 1 ), 24, 24 );
    EmptySection->SetSequence( nullptr );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    FShotNameElements Elements;
    NamingConvention::GenerateTakeAssetPathName( Player, *Root, MovieSceneSequenceID::Root, EmptySection, Path, Name, Elements );

    TestEqual( TEXT( "A new take of a section which lost its shot takes the name elements of the board of the section, not the ones of the shot of another section" ), Elements.StudioName, FString( TEXT( "RootStudio" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingNoteAssetFolderOfNotesTest, "Odyssey.Epos.NamingConvention.NoteAsset.FolderIsTheMostUsedByTheNotes", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingNoteAssetFolderOfNotesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/NoteFolder/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/NoteFolder/Shots/ShotA" ), 10, 1 );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/NoteFolder/Shots/ShotB" ), 20, 1 ), 24, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/NoteFolder/Shots/ShotC" ), 30, 1 ), 48, 24 );
    FTestSequences::AddNoteSection( Root, Sequences.CreateNote( TEXT( "/Temp/EposNamingConventionTests/NoteFolder/Seldom/NoteA" ) ) );
    FTestSequences::AddNoteSection( Shot, Sequences.CreateNote( TEXT( "/Temp/EposNamingConventionTests/NoteFolder/Often/NoteB" ) ) );
    FTestSequences::AddNoteSection( Shot, Sequences.CreateNote( TEXT( "/Temp/EposNamingConventionTests/NoteFolder/Often/NoteC" ) ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    NamingConvention::GenerateNoteAssetPathName( Player, *Root, MovieSceneSequenceID::Root, Path, Name );

    TestEqual( TEXT( "A new note goes in the folder most of the notes of the storyboard are in, the notes of the shots included, whatever the folders of the sequences" ), Path, FString( TEXT( "/Temp/EposNamingConventionTests/NoteFolder/Often" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingNoteAssetFolderOfSequencesTest, "Odyssey.Epos.NamingConvention.NoteAsset.FolderIsTheMostUsedBySequencesWithoutNote", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingNoteAssetFolderOfSequencesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/NoteSequences/Storyboard" ) );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/NoteSequences/Often/ShotA" ), 10, 1 ), 0, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/NoteSequences/Seldom/ShotB" ), 20, 1 ), 24, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/NoteSequences/Often/ShotC" ), 30, 1 ), 48, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    NamingConvention::GenerateNoteAssetPathName( Player, *Root, MovieSceneSequenceID::Root, Path, Name );

    TestEqual( TEXT( "The first note of a storyboard goes in the folder most of the sequences of the storyboard are in" ), Path, FString( TEXT( "/Temp/EposNamingConventionTests/NoteSequences/Often" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingNoteAssetFolderOfRootTest, "Odyssey.Epos.NamingConvention.NoteAsset.FolderDerivesFromTheRootWithoutNoteNorSubSequence", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingNoteAssetFolderOfRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/NoteRoot/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    NamingConvention::GenerateNoteAssetPathName( Player, *Root, MovieSceneSequenceID::Root, Path, Name );

    TestEqual( TEXT( "The first note of an empty storyboard goes in the folder named after the storyboard, with the suffix '_Private'" ), Path, FString( TEXT( "/Temp/EposNamingConventionTests/NoteRoot/Storyboard_Private" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingNoteAssetSectionWithoutNoteTest, "Odyssey.Epos.NamingConvention.NoteAsset.SectionWithoutNoteIsNotCounted", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingNoteAssetSectionWithoutNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/NoteWithoutNote/Storyboard" ) );
    FTestSequences::AddNoteSection( Root, nullptr );
    FTestSequences::AddNoteSection( Root, nullptr );
    FTestSequences::AddNoteSection( Root, Sequences.CreateNote( TEXT( "/Temp/EposNamingConventionTests/NoteWithoutNote/Notes/Note" ) ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    NamingConvention::GenerateNoteAssetPathName( Player, *Root, MovieSceneSequenceID::Root, Path, Name );

    TestEqual( TEXT( "A new note goes in the folder of the only note of the storyboard: the two note sections without note give no folder" ), Path, FString( TEXT( "/Temp/EposNamingConventionTests/NoteWithoutNote/Notes" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingNoteAssetPathNameTest, "Odyssey.Epos.NamingConvention.NoteAsset.PathNameIsTheFolderThenThePrefixedName", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingNoteAssetPathNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/NotePathName/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    const FString PathName = NamingConvention::GenerateNoteAssetPathName( Player, *Root, MovieSceneSequenceID::Root, Path, Name );

    TestEqual( TEXT( "The asset name of a new note starts with the prefix of the notes" ), Name.Left( 2 ), FString( TEXT( "N_" ) ) );
    FGuid ParsedGuid;
    TestTrue( TEXT( "The asset name of a new note ends, after the prefix, with a guid written as 32 hexadecimal digits" ), FGuid::ParseExact( Name.RightChop( 2 ), EGuidFormats::Digits, ParsedGuid ) );
    TestEqual( TEXT( "The path name of a new note is its folder followed by its asset name" ), PathName, FString( TEXT( "/Temp/EposNamingConventionTests/NotePathName/Storyboard_Private/" ) ) + Name );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingNoteAssetNewNameTest, "Odyssey.Epos.NamingConvention.NoteAsset.NameIsNewAtEachCall", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingNoteAssetNewNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/NoteNewName/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString FirstName;
    FString SecondName;
    NamingConvention::GenerateNoteAssetPathName( Player, *Root, MovieSceneSequenceID::Root, Path, FirstName );
    NamingConvention::GenerateNoteAssetPathName( Player, *Root, MovieSceneSequenceID::Root, Path, SecondName );

    TestNotEqual( TEXT( "Two notes generated one after the other in the same storyboard get different asset names" ), FirstName, SecondName );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingAnimationAssetFolderOfSequencesTest, "Odyssey.Epos.NamingConvention.AnimationAsset.FolderIsTheMostUsedBySequencesWithoutAnimation", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingAnimationAssetFolderOfSequencesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/AnimationSequences/Storyboard" ) );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/AnimationSequences/Often/ShotA" ), 10, 1 ), 0, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/AnimationSequences/Seldom/ShotB" ), 20, 1 ), 24, 24 );
    FTestSequences::AddSection( Root, Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/AnimationSequences/Often/ShotC" ), 30, 1 ), 48, 24 );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    NamingConvention::GenerateAnimationAssetPathName( Player, *Root, MovieSceneSequenceID::Root, Path, Name );

    TestEqual( TEXT( "The first animation of a storyboard goes in the folder most of the sequences of the storyboard are in" ), Path, FString( TEXT( "/Temp/EposNamingConventionTests/AnimationSequences/Often" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingAnimationAssetFolderOfRootTest, "Odyssey.Epos.NamingConvention.AnimationAsset.FolderDerivesFromTheRootWithoutSubSequence", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingAnimationAssetFolderOfRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/AnimationRoot/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    NamingConvention::GenerateAnimationAssetPathName( Player, *Root, MovieSceneSequenceID::Root, Path, Name );

    TestEqual( TEXT( "The first animation of an empty storyboard goes in the folder named after the storyboard, with the suffix '_Private'" ), Path, FString( TEXT( "/Temp/EposNamingConventionTests/AnimationRoot/Storyboard_Private" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingAnimationAssetPathNameTest, "Odyssey.Epos.NamingConvention.AnimationAsset.PathNameIsTheFolderThenThePrefixedName", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingAnimationAssetPathNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/AnimationPathName/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString Name;
    const FString PathName = NamingConvention::GenerateAnimationAssetPathName( Player, *Root, MovieSceneSequenceID::Root, Path, Name );

    TestEqual( TEXT( "The asset name of a new animation starts with the prefix of the animations" ), Name.Left( 2 ), FString( TEXT( "A_" ) ) );
    FGuid ParsedGuid;
    TestTrue( TEXT( "The asset name of a new animation ends, after the prefix, with a guid written as 32 hexadecimal digits" ), FGuid::ParseExact( Name.RightChop( 2 ), EGuidFormats::Digits, ParsedGuid ) );
    TestEqual( TEXT( "The path name of a new animation is its folder followed by its asset name" ), PathName, FString( TEXT( "/Temp/EposNamingConventionTests/AnimationPathName/Storyboard_Private/" ) ) + Name );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingAnimationAssetNewNameTest, "Odyssey.Epos.NamingConvention.AnimationAsset.NameIsNewAtEachCall", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingAnimationAssetNewNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/AnimationNewName/Storyboard" ) );
    const FTestNamingPlayer Player( Root );

    FString Path;
    FString FirstName;
    FString SecondName;
    NamingConvention::GenerateAnimationAssetPathName( Player, *Root, MovieSceneSequenceID::Root, Path, FirstName );
    NamingConvention::GenerateAnimationAssetPathName( Player, *Root, MovieSceneSequenceID::Root, Path, SecondName );

    TestNotEqual( TEXT( "Two animations generated one after the other in the same storyboard get different asset names" ), FirstName, SecondName );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
