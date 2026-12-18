// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#include "PatternKeywordList.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace PatternTests
{

/** Flags of the automation tests of the Epos patterns. */
inline constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Create the list of the keywords {board} (id 1) and {shot} (id 2). */
inline FPatternKeywordList
CreateTestSequenceKeywordList()
{
    FPatternKeywordList KeywordList;
    KeywordList.AddKeyword( 1u, TEXT( "board" ), FText::GetEmpty() );
    KeywordList.AddKeyword( 2u, TEXT( "shot" ), FText::GetEmpty() );

    return KeywordList;
}

/** Create the list of the keyword {studio} (id 10). */
inline FPatternKeywordList
CreateTestStudioKeywordList()
{
    FPatternKeywordList KeywordList;
    KeywordList.AddKeyword( 10u, TEXT( "studio" ), FText::GetEmpty() );

    return KeywordList;
}

} // namespace PatternTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
