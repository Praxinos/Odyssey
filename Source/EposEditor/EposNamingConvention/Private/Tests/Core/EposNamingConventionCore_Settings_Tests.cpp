// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Tests/EposNamingConventionTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// The tests work on naming conventions built here, with their default values: the settings of the user are not read.

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingSettingsDefaultBoardPatternIsValidTest, "Odyssey.Epos.NamingConvention.Settings.DefaultBoardPatternIsValid", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingSettingsDefaultBoardPatternIsValidTest::RunTest( const FString& Parameters )
{
    FNamingConventionBoard BoardNaming;

    TestTrue( TEXT( "The default pattern of the boards only uses keywords the boards accept" ), BoardNaming.mPatternKeywordLists.IsValidPattern( BoardNaming.Pattern ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingSettingsDefaultBoardPatternHasItsIndexKeywordTest, "Odyssey.Epos.NamingConvention.Settings.DefaultBoardPatternHasItsIndexKeyword", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingSettingsDefaultBoardPatternHasItsIndexKeywordTest::RunTest( const FString& Parameters )
{
    FNamingConventionBoard BoardNaming;

    TestTrue( TEXT( "The default pattern of the boards has the index keyword of the boards" ), BoardNaming.Pattern.Contains( TEXT( "{board-index}" ), ESearchCase::CaseSensitive ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingSettingsDefaultShotPatternIsValidTest, "Odyssey.Epos.NamingConvention.Settings.DefaultShotPatternIsValid", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingSettingsDefaultShotPatternIsValidTest::RunTest( const FString& Parameters )
{
    FNamingConventionShot ShotNaming;

    TestTrue( TEXT( "The default pattern of the shots only uses keywords the shots accept" ), ShotNaming.mPatternKeywordLists.IsValidPattern( ShotNaming.Pattern ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingSettingsDefaultShotPatternHasItsIndexKeywordTest, "Odyssey.Epos.NamingConvention.Settings.DefaultShotPatternHasItsIndexKeywords", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingSettingsDefaultShotPatternHasItsIndexKeywordTest::RunTest( const FString& Parameters )
{
    FNamingConventionShot ShotNaming;

    TestTrue( TEXT( "The default pattern of the shots has the index keyword of the shots" ), ShotNaming.Pattern.Contains( TEXT( "{shot-index}" ), ESearchCase::CaseSensitive ) );
    TestTrue( TEXT( "The default pattern of the shots has the take index keyword: takes of a shot get different names" ), ShotNaming.Pattern.Contains( TEXT( "{take-index}" ), ESearchCase::CaseSensitive ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingSettingsDefaultCameraPatternIsValidTest, "Odyssey.Epos.NamingConvention.Settings.DefaultCameraPatternIsValid", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingSettingsDefaultCameraPatternIsValidTest::RunTest( const FString& Parameters )
{
    FNamingConventionCamera CameraNaming;

    TestTrue( TEXT( "The default pattern of the cameras only uses keywords the cameras accept" ), CameraNaming.mPatternKeywordLists.IsValidPattern( CameraNaming.Pattern ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingSettingsDefaultCameraPatternHasItsIndexKeywordTest, "Odyssey.Epos.NamingConvention.Settings.DefaultCameraPatternHasItsIndexKeyword", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingSettingsDefaultCameraPatternHasItsIndexKeywordTest::RunTest( const FString& Parameters )
{
    FNamingConventionCamera CameraNaming;

    TestTrue( TEXT( "The default pattern of the cameras has the index keyword of the cameras" ), CameraNaming.Pattern.Contains( TEXT( "{camera-index}" ), ESearchCase::CaseSensitive ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingSettingsDefaultAnimationPatternIsValidTest, "Odyssey.Epos.NamingConvention.Settings.DefaultAnimationPatternIsValid", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingSettingsDefaultAnimationPatternIsValidTest::RunTest( const FString& Parameters )
{
    FNamingConventionAnimation AnimationNaming;

    TestTrue( TEXT( "The default pattern of the animations only uses keywords the animations accept" ), AnimationNaming.mPatternKeywordLists.IsValidPattern( AnimationNaming.Pattern ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingSettingsDefaultAnimationPatternHasItsIndexKeywordTest, "Odyssey.Epos.NamingConvention.Settings.DefaultAnimationPatternHasItsIndexKeyword", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingSettingsDefaultAnimationPatternHasItsIndexKeywordTest::RunTest( const FString& Parameters )
{
    FNamingConventionAnimation AnimationNaming;

    TestTrue( TEXT( "The default pattern of the animations has the index keyword of the animations" ), AnimationNaming.Pattern.Contains( TEXT( "{animation-index}" ), ESearchCase::CaseSensitive ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingSettingsBoardAcceptsCommonKeywordsTest, "Odyssey.Epos.NamingConvention.Settings.BoardPatternAcceptsCommonKeywords", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingSettingsBoardAcceptsCommonKeywordsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    FNamingConventionBoard BoardNaming;

    TestTrue( TEXT( "A pattern of boards accepts the keywords shared by boards and shots" ), BoardNaming.mPatternKeywordLists.IsValidPattern( FString::Printf( TEXT( "%s_{season}_{episode}_{board-index}" ), TestCommonPattern ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingSettingsShotAcceptsCommonKeywordsTest, "Odyssey.Epos.NamingConvention.Settings.ShotPatternAcceptsCommonKeywords", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingSettingsShotAcceptsCommonKeywordsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    FNamingConventionShot ShotNaming;

    TestTrue( TEXT( "A pattern of shots accepts the keywords shared by boards and shots" ), ShotNaming.mPatternKeywordLists.IsValidPattern( FString::Printf( TEXT( "%s_{season}_{episode}_{shot-index}_{take-index}" ), TestCommonPattern ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingSettingsBoardRefusesShotKeywordsTest, "Odyssey.Epos.NamingConvention.Settings.BoardPatternRefusesShotKeywords", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingSettingsBoardRefusesShotKeywordsTest::RunTest( const FString& Parameters )
{
    FNamingConventionBoard BoardNaming;

    TestFalse( TEXT( "A pattern of boards refuses the index keyword of the shots" ), BoardNaming.mPatternKeywordLists.IsValidPattern( TEXT( "{shot-index}" ) ) );
    TestFalse( TEXT( "A pattern of boards refuses the take index keyword of the shots" ), BoardNaming.mPatternKeywordLists.IsValidPattern( TEXT( "{take-index}" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingSettingsShotRefusesBoardKeywordTest, "Odyssey.Epos.NamingConvention.Settings.ShotPatternRefusesBoardKeyword", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingSettingsShotRefusesBoardKeywordTest::RunTest( const FString& Parameters )
{
    FNamingConventionShot ShotNaming;

    TestFalse( TEXT( "A pattern of shots refuses the index keyword of the boards" ), ShotNaming.mPatternKeywordLists.IsValidPattern( TEXT( "{board-index}" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingSettingsCameraRefusesCommonKeywordsTest, "Odyssey.Epos.NamingConvention.Settings.CameraPatternRefusesCommonKeywords", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingSettingsCameraRefusesCommonKeywordsTest::RunTest( const FString& Parameters )
{
    FNamingConventionCamera CameraNaming;

    // The name of a camera is not formatted with the name elements of a sequence
    TestFalse( TEXT( "A pattern of cameras refuses a keyword shared by boards and shots" ), CameraNaming.mPatternKeywordLists.IsValidPattern( TEXT( "{studio-name}_{camera-index}" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingSettingsAnimationRefusesCommonKeywordsTest, "Odyssey.Epos.NamingConvention.Settings.AnimationPatternRefusesCommonKeywords", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingSettingsAnimationRefusesCommonKeywordsTest::RunTest( const FString& Parameters )
{
    FNamingConventionAnimation AnimationNaming;

    // The name of an animation is not formatted with the name elements of a sequence
    TestFalse( TEXT( "A pattern of animations refuses a keyword shared by boards and shots" ), AnimationNaming.mPatternKeywordLists.IsValidPattern( TEXT( "{studio-name}_{animation-index}" ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
