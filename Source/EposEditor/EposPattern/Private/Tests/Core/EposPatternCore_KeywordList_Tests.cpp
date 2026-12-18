// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Tests/EposPatternTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md, EPOS-BUG-052):
// a keyword used twice, an opening brace without its closing one, the case of the keywords.

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposPatternKeywordListAddedKeywordGetsBracesTest, "Odyssey.Epos.Pattern.KeywordList.AddedKeywordGetsBraces", Odyssey::Epos::PatternTests::TestFlags )

bool
FEposPatternKeywordListAddedKeywordGetsBracesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::PatternTests;

    const FPatternKeywordList KeywordList = CreateTestSequenceKeywordList();

    const FPatternKeyword* ShotKeyword = KeywordList.mKeywordList.Find( 2u );
    if( TestNotNull( TEXT( "The keyword is stored under its id" ), ShotKeyword ) )
    {
        TestEqual( TEXT( "The keyword to write in a pattern is the name between braces" ), ShotKeyword->mKeywordWithBraces, FString( TEXT( "{shot}" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposPatternKeywordListPatternOfKnownKeywordsIsValidTest, "Odyssey.Epos.Pattern.KeywordList.PatternOfKnownKeywordsIsValid", Odyssey::Epos::PatternTests::TestFlags )

bool
FEposPatternKeywordListPatternOfKnownKeywordsIsValidTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::PatternTests;

    FPatternKeywordList KeywordList = CreateTestSequenceKeywordList();

    TestTrue( TEXT( "A pattern mixing free text and keywords of the list is valid" ), KeywordList.IsValidPattern( TEXT( "sq_{board}_sh{shot}_v1" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposPatternKeywordListPatternWithoutKeywordIsValidTest, "Odyssey.Epos.Pattern.KeywordList.PatternWithoutKeywordIsValid", Odyssey::Epos::PatternTests::TestFlags )

bool
FEposPatternKeywordListPatternWithoutKeywordIsValidTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::PatternTests;

    FPatternKeywordList KeywordList = CreateTestSequenceKeywordList();

    TestTrue( TEXT( "A pattern of free text only is valid" ), KeywordList.IsValidPattern( TEXT( "storyboard_v1" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposPatternKeywordListPatternWithUnknownKeywordIsInvalidTest, "Odyssey.Epos.Pattern.KeywordList.PatternWithUnknownKeywordIsInvalid", Odyssey::Epos::PatternTests::TestFlags )

bool
FEposPatternKeywordListPatternWithUnknownKeywordIsInvalidTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::PatternTests;

    FPatternKeywordList KeywordList = CreateTestSequenceKeywordList();

    TestFalse( TEXT( "A pattern with a keyword which is not in the list is invalid" ), KeywordList.IsValidPattern( TEXT( "{board}_{camera}" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposPatternKeywordListPatternWithEmptyBracesIsInvalidTest, "Odyssey.Epos.Pattern.KeywordList.PatternWithEmptyBracesIsInvalid", Odyssey::Epos::PatternTests::TestFlags )

bool
FEposPatternKeywordListPatternWithEmptyBracesIsInvalidTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::PatternTests;

    FPatternKeywordList KeywordList = CreateTestSequenceKeywordList();

    TestFalse( TEXT( "A pattern with braces around nothing is invalid" ), KeywordList.IsValidPattern( TEXT( "{board}_{}" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposPatternKeywordListsKeywordIsFoundInAnyListTest, "Odyssey.Epos.Pattern.KeywordLists.KeywordIsFoundInAnyList", Odyssey::Epos::PatternTests::TestFlags )

bool
FEposPatternKeywordListsKeywordIsFoundInAnyListTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::PatternTests;

    const FPatternKeywordList SequenceKeywordList = CreateTestSequenceKeywordList();
    const FPatternKeywordList StudioKeywordList = CreateTestStudioKeywordList();
    FPatternKeywordLists KeywordLists;
    KeywordLists.AddKeywordList( &SequenceKeywordList );
    KeywordLists.AddKeywordList( &StudioKeywordList );

    TestEqual( TEXT( "A keyword of the first list is found by its id" ), KeywordLists.GetKeyword( 2u ).mKeywordWithBraces, FString( TEXT( "{shot}" ) ) );
    TestEqual( TEXT( "A keyword of the second list is found by its id" ), KeywordLists.GetKeyword( 10u ).mKeywordWithBraces, FString( TEXT( "{studio}" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposPatternKeywordListsUnknownIdGivesEmptyKeywordTest, "Odyssey.Epos.Pattern.KeywordLists.UnknownIdGivesEmptyKeyword", Odyssey::Epos::PatternTests::TestFlags )

bool
FEposPatternKeywordListsUnknownIdGivesEmptyKeywordTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::PatternTests;

    const FPatternKeywordList SequenceKeywordList = CreateTestSequenceKeywordList();
    FPatternKeywordLists KeywordLists;
    KeywordLists.AddKeywordList( &SequenceKeywordList );

    // A formatter replaces the text of the keyword it gets: an empty text replaces nothing
    TestEqual( TEXT( "An id which is in no list gives a keyword without text" ), KeywordLists.GetKeyword( 99u ).mKeywordWithBraces, FString() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposPatternKeywordListsPatternOfKeywordsOfSeveralListsIsValidTest, "Odyssey.Epos.Pattern.KeywordLists.PatternOfKeywordsOfSeveralListsIsValid", Odyssey::Epos::PatternTests::TestFlags )

bool
FEposPatternKeywordListsPatternOfKeywordsOfSeveralListsIsValidTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::PatternTests;

    const FPatternKeywordList SequenceKeywordList = CreateTestSequenceKeywordList();
    const FPatternKeywordList StudioKeywordList = CreateTestStudioKeywordList();
    FPatternKeywordLists KeywordLists;
    KeywordLists.AddKeywordList( &SequenceKeywordList );
    KeywordLists.AddKeywordList( &StudioKeywordList );

    TestTrue( TEXT( "A pattern with a keyword of each list is valid" ), KeywordLists.IsValidPattern( TEXT( "{studio}_{shot}" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposPatternKeywordListsPatternWithKeywordOfNoListIsInvalidTest, "Odyssey.Epos.Pattern.KeywordLists.PatternWithKeywordOfNoListIsInvalid", Odyssey::Epos::PatternTests::TestFlags )

bool
FEposPatternKeywordListsPatternWithKeywordOfNoListIsInvalidTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::PatternTests;

    const FPatternKeywordList SequenceKeywordList = CreateTestSequenceKeywordList();
    const FPatternKeywordList StudioKeywordList = CreateTestStudioKeywordList();
    FPatternKeywordLists KeywordLists;
    KeywordLists.AddKeywordList( &SequenceKeywordList );
    KeywordLists.AddKeywordList( &StudioKeywordList );

    TestFalse( TEXT( "A pattern with a keyword which is in no list is invalid" ), KeywordLists.IsValidPattern( TEXT( "{studio}_{camera}" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposPatternKeywordListsKeywordIsInvalidWithoutListTest, "Odyssey.Epos.Pattern.KeywordLists.KeywordIsInvalidWithoutList", Odyssey::Epos::PatternTests::TestFlags )

bool
FEposPatternKeywordListsKeywordIsInvalidWithoutListTest::RunTest( const FString& Parameters )
{
    FPatternKeywordLists KeywordLists;

    TestFalse( TEXT( "Without any list, a pattern with a keyword is invalid" ), KeywordLists.IsValidPattern( TEXT( "{shot}" ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
