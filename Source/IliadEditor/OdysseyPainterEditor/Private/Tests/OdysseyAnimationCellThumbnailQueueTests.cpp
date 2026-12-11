// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationCellThumbnailQueue.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "OdysseyAnimationCellThumbnailRequester.h"

namespace Odyssey::AnimationCellThumbnailQueueTests
{
/** The flags shared by the tests of this file. */
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** A budget no render of a test reaches. */
constexpr double UnlimitedBudgetSeconds = 3600.0;

/** A requester that counts what the queue asks of it. */
class FCountingRequester
    : public IOdysseyAnimationCellThumbnailRequester
{
public:
    virtual bool IsThumbnailShown() const override
    {
        return bIsShown;
    }

    virtual void RenderRequestedThumbnail() override
    {
        ++RenderCount;
        if (QueueRequestedOnRender && RequesterRequestedOnRender)
        {
            QueueRequestedOnRender->Request(RequesterRequestedOnRender.ToSharedRef());
        }
    }

    virtual void CancelThumbnailRequest() override
    {
        ++CancelCount;
    }

public:
    /** Whether the thumbnail counts as drawn on screen. */
    bool bIsShown = true;

    /** The renders the queue asked for. */
    int32 RenderCount = 0;

    /** The requests the queue cancelled. */
    int32 CancelCount = 0;

    /** The queue that receives a request during a render. Null for no request. */
    FOdysseyAnimationCellThumbnailQueue* QueueRequestedOnRender = nullptr;

    /** The requester added to the queue during a render. */
    TSharedPtr<FCountingRequester> RequesterRequestedOnRender;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCellThumbnailQueueSpentBudgetTest, "Odyssey.PainterEditor.AnimationCellThumbnailQueue.SpentBudgetRendersOneThumbnailPerServe", Odyssey::AnimationCellThumbnailQueueTests::TestFlags)
/** A budget spent by the first render leaves the other thumbnails for the next serves, in the order of their requests. */
bool FOdysseyAnimationCellThumbnailQueueSpentBudgetTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCellThumbnailQueueTests;
    const TSharedRef<FCountingRequester> First = MakeShared<FCountingRequester>();
    const TSharedRef<FCountingRequester> Second = MakeShared<FCountingRequester>();
    FOdysseyAnimationCellThumbnailQueue Queue;
    Queue.Request(First);
    Queue.Request(Second);

    Queue.Serve(0.0);
    TestEqual(TEXT("Renders of the first requester after one serve"), First->RenderCount, 1);
    TestEqual(TEXT("Renders of the second requester after one serve"), Second->RenderCount, 0);
    TestFalse(TEXT("Queue empty after one serve"), Queue.IsEmpty());

    Queue.Serve(0.0);
    TestEqual(TEXT("Renders of the first requester after two serves"), First->RenderCount, 1);
    TestEqual(TEXT("Renders of the second requester after two serves"), Second->RenderCount, 1);
    TestTrue(TEXT("Queue empty after two serves"), Queue.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCellThumbnailQueueRepeatedRequestTest, "Odyssey.PainterEditor.AnimationCellThumbnailQueue.RepeatedRequestRendersOnce", Odyssey::AnimationCellThumbnailQueueTests::TestFlags)
/** A requester that requests twice before a serve renders once. */
bool FOdysseyAnimationCellThumbnailQueueRepeatedRequestTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCellThumbnailQueueTests;
    const TSharedRef<FCountingRequester> Requester = MakeShared<FCountingRequester>();
    FOdysseyAnimationCellThumbnailQueue Queue;
    Queue.Request(Requester);
    Queue.Request(Requester);

    Queue.Serve(UnlimitedBudgetSeconds);
    Queue.Serve(UnlimitedBudgetSeconds);
    TestEqual(TEXT("Renders of the requester"), Requester->RenderCount, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCellThumbnailQueueHiddenRequesterTest, "Odyssey.PainterEditor.AnimationCellThumbnailQueue.HiddenRequesterIsCancelled", Odyssey::AnimationCellThumbnailQueueTests::TestFlags)
/** A thumbnail no longer shown is cancelled and forgotten instead of rendered, and takes nothing from the shown ones. */
bool FOdysseyAnimationCellThumbnailQueueHiddenRequesterTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCellThumbnailQueueTests;
    const TSharedRef<FCountingRequester> Hidden = MakeShared<FCountingRequester>();
    const TSharedRef<FCountingRequester> Shown = MakeShared<FCountingRequester>();
    Hidden->bIsShown = false;
    FOdysseyAnimationCellThumbnailQueue Queue;
    Queue.Request(Hidden);
    Queue.Request(Shown);

    Queue.Serve(0.0);
    TestEqual(TEXT("Cancels of the hidden requester"), Hidden->CancelCount, 1);
    TestEqual(TEXT("Renders of the shown requester"), Shown->RenderCount, 1);

    // Shown again without a new request, the requester stays forgotten.
    Hidden->bIsShown = true;
    Queue.Serve(UnlimitedBudgetSeconds);
    TestEqual(TEXT("Renders of the requester cancelled earlier"), Hidden->RenderCount, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCellThumbnailQueueDestroyedRequesterTest, "Odyssey.PainterEditor.AnimationCellThumbnailQueue.DestroyedRequesterIsSkipped", Odyssey::AnimationCellThumbnailQueueTests::TestFlags)
/** A requester destroyed while it waits is skipped, and the requesters after it render. */
bool FOdysseyAnimationCellThumbnailQueueDestroyedRequesterTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCellThumbnailQueueTests;
    TSharedPtr<FCountingRequester> Destroyed = MakeShared<FCountingRequester>();
    const TSharedRef<FCountingRequester> Kept = MakeShared<FCountingRequester>();
    FOdysseyAnimationCellThumbnailQueue Queue;
    Queue.Request(Destroyed.ToSharedRef());
    Queue.Request(Kept);
    Destroyed.Reset();

    Queue.Serve(0.0);
    TestEqual(TEXT("Renders of the requester after the destroyed one"), Kept->RenderCount, 1);
    TestTrue(TEXT("Queue empty"), Queue.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCellThumbnailQueueServedRequesterTest, "Odyssey.PainterEditor.AnimationCellThumbnailQueue.ServedRequesterRendersAgainAfterNewRequest", Odyssey::AnimationCellThumbnailQueueTests::TestFlags)
/** A served requester is forgotten: it renders again only after a new request. */
bool FOdysseyAnimationCellThumbnailQueueServedRequesterTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCellThumbnailQueueTests;
    const TSharedRef<FCountingRequester> Requester = MakeShared<FCountingRequester>();
    FOdysseyAnimationCellThumbnailQueue Queue;
    Queue.Request(Requester);
    Queue.Serve(UnlimitedBudgetSeconds);

    Queue.Request(Requester);
    Queue.Serve(UnlimitedBudgetSeconds);
    TestEqual(TEXT("Renders of the requester"), Requester->RenderCount, 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCellThumbnailQueueRequestDuringServeTest, "Odyssey.PainterEditor.AnimationCellThumbnailQueue.RequestDuringServeWaitsBehindLeftRequests", Odyssey::AnimationCellThumbnailQueueTests::TestFlags)
/** A request made during a serve is served after the requests the budget left waiting. */
bool FOdysseyAnimationCellThumbnailQueueRequestDuringServeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCellThumbnailQueueTests;
    const TSharedRef<FCountingRequester> First = MakeShared<FCountingRequester>();
    const TSharedRef<FCountingRequester> Left = MakeShared<FCountingRequester>();
    const TSharedRef<FCountingRequester> Late = MakeShared<FCountingRequester>();
    FOdysseyAnimationCellThumbnailQueue Queue;
    First->QueueRequestedOnRender = &Queue;
    First->RequesterRequestedOnRender = Late;
    Queue.Request(First);
    Queue.Request(Left);

    // The first serve renders First, which requests Late while Left still waits.
    Queue.Serve(0.0);
    Queue.Serve(0.0);
    TestEqual(TEXT("Renders of the requester left waiting, after two serves"), Left->RenderCount, 1);
    TestEqual(TEXT("Renders of the requester added during the first serve, after two serves"), Late->RenderCount, 0);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
