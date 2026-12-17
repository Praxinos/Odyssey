// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the preview of the content of the nodes of the graph of a
// board: the thumbnail of the scene of a scene panel.
//
// The image itself is not tested: it needs rendering, which the
// automation tests run without. The tests check when the image is
// outdated, which is when the node renders it again.

#include "Containers/Ticker.h"
#include "EdGraph/EdGraph.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectGlobals.h"
#include "WidgetBlueprint.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "Graph/SInteractiveStoryboardBoardGraphNode.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardScenePanel.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/**
 * The test boards (see FTestBoards), with a scene panel added to the
 * root board, and the graph of the root board.
 *
 * The scene panel is named Intro, so the title of its node does not
 * depend on its scene. It plays no scene until SetScene() is called.
 */
struct FTestSceneGraph
{
    /** Create the boards, the scene panel and the graph of the root board. */
    void Create()
    {
        Boards.Create();
        ScenePanel = NewObject<UInteractiveStoryboardScenePanel>( Boards.Root );
        Boards.Root->AddPanel( ScenePanel );
        FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, ScenePanel, FText::FromString( TEXT( "Intro" ) ) );

        Graph = UInteractiveStoryboardBoardGraph::CreateForBoard( *Boards.Root );
    }

    /** Destroy the graph, the boards and the scenes. */
    void Destroy()
    {
        if( Graph )
        {
            Graph->Detach();
            Graph = nullptr;
        }
        Boards.Destroy();
        DestroyTestScene( Scene );
        DestroyTestScene( OtherScene );
        Scene = nullptr;
        OtherScene = nullptr;
    }

    /**
     * Make the scene panel play a scene, like its edition in the
     * Details panel does: the graph is told of the edition.
     *
     * @param SceneBlueprint    Blueprint of the scene, or null for no scene.
     */
    void SetScene( const UWidgetBlueprint* SceneBlueprint )
    {
        ScenePanel->SetSceneClass( SceneBlueprint ? static_cast<UClass*>( SceneBlueprint->GeneratedClass ) : nullptr );
        FPropertyChangedEvent PropertyChangedEvent( nullptr );
        FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast( ScenePanel, PropertyChangedEvent );
    }

    /** Return the node of the scene panel, or null. */
    UInteractiveStoryboardBoardGraphNode* GetSceneNode() const
    {
        return Graph ? Graph->FindPanelNode( ScenePanel ) : nullptr;
    }

    /** Create the widget of a node of the graph, or null if the node is null. */
    static TSharedPtr<SInteractiveStoryboardBoardGraphNode> CreateNodeWidget( UEdGraphNode* Node )
    {
        // The nodes of the graph of a board all have this widget
        return Node ? StaticCastSharedPtr<SInteractiveStoryboardBoardGraphNode>( Node->CreateVisualWidget() ) : nullptr;
    }

    /** Boards of the test. */
    FTestBoards Boards;

    /** Scene panel of the root board, named Intro. */
    UInteractiveStoryboardScenePanel* ScenePanel = nullptr;

    /** Graph of the root board. */
    UInteractiveStoryboardBoardGraph* Graph = nullptr;

    /** Blueprint of a scene, created by the test with CreateTestScene(); destroyed with the fixture. */
    UWidgetBlueprint* Scene = nullptr;

    /** Blueprint of another scene, created by the test with CreateTestScene(); destroyed with the fixture. */
    UWidgetBlueprint* OtherScene = nullptr;
};

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorContentPreviewOnlyScenePanelsTest, "Odyssey.InteractiveStoryboard.BoardEditor.ContentPreview.OnlyNodesOfScenePanelsHavePreview", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorContentPreviewOnlyScenePanelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestSceneGraph Test;
    Test.Create();

    const UInteractiveStoryboardBoardGraphNode* SceneNode = Test.GetSceneNode();
    const UInteractiveStoryboardBoardGraphNode* BoardPanelNode = Test.Graph->FindPanelNode( Test.Boards.A );
    const UInteractiveStoryboardBoardGraphNode* InputNode = Test.Graph->FindNode( InputKey( TEXT( "Start" ) ) );
    const UInteractiveStoryboardBoardGraphNode* OutputNode = Test.Graph->FindNode( OutputKey( TEXT( "End" ) ) );
    if( TestNotNull( TEXT( "The scene panel has a node" ), SceneNode ) && TestNotNull( TEXT( "The board panel has a node" ), BoardPanelNode ) && TestNotNull( TEXT( "The input value has a node" ), InputNode ) && TestNotNull( TEXT( "The output value has a node" ), OutputNode ) )
    {
        TestTrue( TEXT( "The node of a scene panel has a preview of its content" ), SceneNode->HasContentPreview() );
        TestFalse( TEXT( "The node of a board panel has no preview" ), BoardPanelNode->HasContentPreview() );
        TestFalse( TEXT( "The node of an input value has no preview" ), InputNode->HasContentPreview() );
        TestFalse( TEXT( "The node of an output value has no preview" ), OutputNode->HasContentPreview() );
    }

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorContentPreviewShowsSceneTest, "Odyssey.InteractiveStoryboard.BoardEditor.ContentPreview.NodeOfScenePanelPreviewsBlueprintOfItsScene", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorContentPreviewShowsSceneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestSceneGraph Test;
    Test.Create();
    Test.Scene = CreateTestScene();

    if( TestNotNull( TEXT( "The scene is created" ), Test.Scene ) && TestNotNull( TEXT( "The scene panel has a node" ), Test.GetSceneNode() ) )
    {
        TestNull( TEXT( "The node previews nothing before its panel plays a scene" ), Test.GetSceneNode()->GetContentPreviewAsset() );

        Test.SetScene( Test.Scene );

        TestTrue( TEXT( "The node previews the blueprint of the scene played by its panel" ), Test.GetSceneNode()->GetContentPreviewAsset() == Test.Scene );
    }

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorContentPreviewGraphRefreshedTest, "Odyssey.InteractiveStoryboard.BoardEditor.ContentPreview.GraphIsRefreshedWhenSceneOfPanelChanges", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorContentPreviewGraphRefreshedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestSceneGraph Test;
    Test.Create();
    Test.Scene = CreateTestScene();
    Test.OtherScene = CreateTestScene();

    if( TestNotNull( TEXT( "The scene is created" ), Test.Scene ) && TestNotNull( TEXT( "The other scene is created" ), Test.OtherScene ) )
    {
        Test.SetScene( Test.Scene );

        // A refresh of the graph creates the widgets of its nodes again, with their previews
        int32 RefreshCount = 0;
        const FDelegateHandle Handle = Test.Graph->AddOnGraphChangedHandler( FOnGraphChanged::FDelegate::CreateLambda( [&RefreshCount]( const FEdGraphEditAction& ) { ++RefreshCount; } ) );

        // The two scenes have the same values, and the panel has a name of its own: only the previewed scene changes
        Test.SetScene( Test.OtherScene );

        TestEqual( TEXT( "The graph is refreshed once when its scene panel plays another scene" ), RefreshCount, 1 );

        Test.Graph->RemoveOnGraphChangedHandler( Handle );
    }

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorContentPreviewGraphNotRefreshedTest, "Odyssey.InteractiveStoryboard.BoardEditor.ContentPreview.GraphIsNotRefreshedWhenSceneOfPanelIsUnchanged", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorContentPreviewGraphNotRefreshedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestSceneGraph Test;
    Test.Create();
    Test.Scene = CreateTestScene();

    if( TestNotNull( TEXT( "The scene is created" ), Test.Scene ) )
    {
        Test.SetScene( Test.Scene );

        int32 RefreshCount = 0;
        const FDelegateHandle Handle = Test.Graph->AddOnGraphChangedHandler( FOnGraphChanged::FDelegate::CreateLambda( [&RefreshCount]( const FEdGraphEditAction& ) { ++RefreshCount; } ) );

        Test.Graph->RebuildFromBoard();

        TestEqual( TEXT( "A rebuild of the graph with the same scene does not refresh the graph" ), RefreshCount, 0 );

        Test.Graph->RemoveOnGraphChangedHandler( Handle );
    }

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorContentPreviewRenderedIsUpToDateTest, "Odyssey.InteractiveStoryboard.BoardEditor.ContentPreview.RenderedPreviewIsUpToDate", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorContentPreviewRenderedIsUpToDateTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestSceneGraph Test;
    Test.Create();
    Test.Scene = CreateTestScene();

    if( TestNotNull( TEXT( "The scene is created" ), Test.Scene ) && TestNotNull( TEXT( "The scene panel has a node" ), Test.GetSceneNode() ) )
    {
        Test.SetScene( Test.Scene );
        TestTrue( TEXT( "The preview of a scene never rendered is outdated" ), Test.GetSceneNode()->IsContentPreviewOutdated() );

        Test.GetSceneNode()->RenderContentPreview();

        TestFalse( TEXT( "The preview is up to date once it is rendered" ), Test.GetSceneNode()->IsContentPreviewOutdated() );
    }

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorContentPreviewCompiledSceneTest, "Odyssey.InteractiveStoryboard.BoardEditor.ContentPreview.CompilingSceneOutdatesPreviewOfItsNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorContentPreviewCompiledSceneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestSceneGraph Test;
    Test.Create();
    Test.Scene = CreateTestScene();

    if( TestNotNull( TEXT( "The scene is created" ), Test.Scene ) && TestNotNull( TEXT( "The scene panel has a node" ), Test.GetSceneNode() ) )
    {
        Test.SetScene( Test.Scene );
        Test.GetSceneNode()->RenderContentPreview();
        TestFalse( TEXT( "The preview is up to date before the compilation" ), Test.GetSceneNode()->IsContentPreviewOutdated() );

        CompileTestScene( Test.Scene );

        TestTrue( TEXT( "The preview is outdated after the compilation of its scene: it is rendered again" ), Test.GetSceneNode()->IsContentPreviewOutdated() );
    }

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorContentPreviewCompiledOtherSceneTest, "Odyssey.InteractiveStoryboard.BoardEditor.ContentPreview.CompilingOtherSceneKeepsPreviewOfNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorContentPreviewCompiledOtherSceneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestSceneGraph Test;
    Test.Create();
    Test.Scene = CreateTestScene();
    Test.OtherScene = CreateTestScene();

    if( TestNotNull( TEXT( "The scene is created" ), Test.Scene ) && TestNotNull( TEXT( "The other scene is created" ), Test.OtherScene ) && TestNotNull( TEXT( "The scene panel has a node" ), Test.GetSceneNode() ) )
    {
        Test.SetScene( Test.Scene );
        Test.GetSceneNode()->RenderContentPreview();

        CompileTestScene( Test.OtherScene );

        TestFalse( TEXT( "The preview stays up to date after the compilation of a scene which is not its scene" ), Test.GetSceneNode()->IsContentPreviewOutdated() );
    }

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorContentPreviewChangedSceneTest, "Odyssey.InteractiveStoryboard.BoardEditor.ContentPreview.ChangingSceneOfPanelOutdatesPreviewOfItsNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorContentPreviewChangedSceneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestSceneGraph Test;
    Test.Create();
    Test.Scene = CreateTestScene();
    Test.OtherScene = CreateTestScene();

    if( TestNotNull( TEXT( "The scene is created" ), Test.Scene ) && TestNotNull( TEXT( "The other scene is created" ), Test.OtherScene ) && TestNotNull( TEXT( "The scene panel has a node" ), Test.GetSceneNode() ) )
    {
        Test.SetScene( Test.Scene );
        Test.GetSceneNode()->RenderContentPreview();
        TestFalse( TEXT( "The preview is up to date before the panel plays another scene" ), Test.GetSceneNode()->IsContentPreviewOutdated() );

        Test.SetScene( Test.OtherScene );

        TestTrue( TEXT( "The preview is outdated once the panel plays another scene" ), Test.GetSceneNode()->IsContentPreviewOutdated() );
    }

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorContentPreviewWidgetEmptyTest, "Odyssey.InteractiveStoryboard.BoardEditor.ContentPreview.WidgetOfScenePanelNodeWithoutSceneKeepsPlaceOfPreview", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorContentPreviewWidgetEmptyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestSceneGraph Test;
    Test.Create();

    const TSharedPtr<SInteractiveStoryboardBoardGraphNode> SceneNodeWidget = FTestSceneGraph::CreateNodeWidget( Test.GetSceneNode() );

    if( TestTrue( TEXT( "The node of the scene panel has a widget" ), SceneNodeWidget.IsValid() ) )
    {
        TestNull( TEXT( "The panel plays no scene" ), Test.GetSceneNode()->GetContentPreviewAsset() );
        TestTrue( TEXT( "The widget keeps the place of the preview while its panel plays no scene" ), SceneNodeWidget->HasContentPreview() );
    }

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorContentPreviewWidgetOfBoardPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.ContentPreview.WidgetOfBoardPanelNodeHasNoPreview", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorContentPreviewWidgetOfBoardPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestSceneGraph Test;
    Test.Create();

    const TSharedPtr<SInteractiveStoryboardBoardGraphNode> BoardPanelNodeWidget = FTestSceneGraph::CreateNodeWidget( Test.Graph->FindPanelNode( Test.Boards.A ) );

    if( TestTrue( TEXT( "The node of the board panel has a widget" ), BoardPanelNodeWidget.IsValid() ) )
    {
        TestFalse( TEXT( "The widget of the node of a board panel has no place for a preview" ), BoardPanelNodeWidget->HasContentPreview() );
    }

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorContentPreviewSizeTest, "Odyssey.InteractiveStoryboard.BoardEditor.ContentPreview.PreviewHasSameFixedSizeWithOrWithoutScene", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorContentPreviewSizeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestSceneGraph Test;
    Test.Create();
    Test.Scene = CreateTestScene();

    if( TestNotNull( TEXT( "The scene is created" ), Test.Scene ) )
    {
        const TSharedPtr<SInteractiveStoryboardBoardGraphNode> EmptyNodeWidget = FTestSceneGraph::CreateNodeWidget( Test.GetSceneNode() );
        Test.SetScene( Test.Scene );
        const TSharedPtr<SInteractiveStoryboardBoardGraphNode> SceneNodeWidget = FTestSceneGraph::CreateNodeWidget( Test.GetSceneNode() );

        if( TestTrue( TEXT( "The node has a widget without scene" ), EmptyNodeWidget.IsValid() ) && TestTrue( TEXT( "The node has a widget with a scene" ), SceneNodeWidget.IsValid() ) )
        {
            TestEqual( TEXT( "The preview of a panel without scene is a square of 128" ), EmptyNodeWidget->GetContentPreviewDesiredSize(), FVector2D( 128., 128. ) );
            TestEqual( TEXT( "The preview of a panel with a scene is a square of 128" ), SceneNodeWidget->GetContentPreviewDesiredSize(), FVector2D( 128., 128. ) );
        }
    }

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorContentPreviewShownNodeTest, "Odyssey.InteractiveStoryboard.BoardEditor.ContentPreview.PreviewOfShownNodeIsRenderedOnNextTick", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorContentPreviewShownNodeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestSceneGraph Test;
    Test.Create();
    Test.Scene = CreateTestScene();

    if( TestNotNull( TEXT( "The scene is created" ), Test.Scene ) && TestNotNull( TEXT( "The scene panel has a node" ), Test.GetSceneNode() ) )
    {
        Test.SetScene( Test.Scene );
        // The widget of the node asks for the preview
        const TSharedPtr<SInteractiveStoryboardBoardGraphNode> SceneNodeWidget = FTestSceneGraph::CreateNodeWidget( Test.GetSceneNode() );
        TestTrue( TEXT( "The preview is not rendered when the widget of the node is created" ), Test.GetSceneNode()->IsContentPreviewOutdated() );

        FTSTicker::GetCoreTicker().Tick( 0.f );

        TestFalse( TEXT( "The preview of a node with a widget is rendered on the next tick" ), Test.GetSceneNode()->IsContentPreviewOutdated() );
    }

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorContentPreviewNeverShownNodeTest, "Odyssey.InteractiveStoryboard.BoardEditor.ContentPreview.PreviewOfNodeNeverShownIsNotRendered", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorContentPreviewNeverShownNodeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestSceneGraph Test;
    Test.Create();
    Test.Scene = CreateTestScene();

    if( TestNotNull( TEXT( "The scene is created" ), Test.Scene ) && TestNotNull( TEXT( "The scene panel has a node" ), Test.GetSceneNode() ) )
    {
        Test.SetScene( Test.Scene );

        FTSTicker::GetCoreTicker().Tick( 0.f );

        TestTrue( TEXT( "The preview of a node without widget is not rendered" ), Test.GetSceneNode()->IsContentPreviewOutdated() );
    }

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorContentPreviewRenderedAgainTest, "Odyssey.InteractiveStoryboard.BoardEditor.ContentPreview.PreviewOfShownNodeIsRenderedAgainAfterCompilationOfItsScene", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorContentPreviewRenderedAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestSceneGraph Test;
    Test.Create();
    Test.Scene = CreateTestScene();

    if( TestNotNull( TEXT( "The scene is created" ), Test.Scene ) && TestNotNull( TEXT( "The scene panel has a node" ), Test.GetSceneNode() ) )
    {
        Test.SetScene( Test.Scene );
        const TSharedPtr<SInteractiveStoryboardBoardGraphNode> SceneNodeWidget = FTestSceneGraph::CreateNodeWidget( Test.GetSceneNode() );
        FTSTicker::GetCoreTicker().Tick( 0.f );
        CompileTestScene( Test.Scene );
        TestTrue( TEXT( "The preview is outdated after the compilation of its scene" ), Test.GetSceneNode()->IsContentPreviewOutdated() );

        FTSTicker::GetCoreTicker().Tick( 0.f );

        TestFalse( TEXT( "The preview is rendered again on the tick following the compilation" ), Test.GetSceneNode()->IsContentPreviewOutdated() );
    }

    Test.Destroy();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
