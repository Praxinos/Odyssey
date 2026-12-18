// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Tools/VectorSelectionTool/OdysseyPainterEditorVectorSelectionTool.h"

#include "Editor.h"
#include "ISinglePropertyView.h"
#include "Widgets/Layout/SWrapBox.h"

#include "Tools/VectorSelectionTool/OdysseyPainterEditorVectorSelectionToolHUD.h"
#include "Tools/VectorBaseTool/OdysseyPainterEditorVectorBaseToolHUD.h"
#include "OdysseyPainterEditor.h"
#include "OdysseyPainterEditorSource.h"
#include "OdysseyPainterEditorViewportTab.h"
#include "OdysseyPainterEditorSource.h"
#include "OdysseyMediaVector.h"
#include "SOdysseySinglePropertyView.h"
// Vector engine
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorLayer.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorTagInbetweener.h"
#include "Undo/OdysseyVectorUndoSelectObject.h"
#include "Undo/OdysseyVectorUndoSelectVertex.h"


#include <chrono>

#define LOCTEXT_NAMESPACE "PainterEditor"

//--------------------------------------------------------------------------------------
//----------------------------------------------------------- Construction / Destruction
UOdysseyPainterEditorVectorSelectionTool::~UOdysseyPainterEditorVectorSelectionTool()
{
}

UOdysseyPainterEditorVectorSelectionTool::UOdysseyPainterEditorVectorSelectionTool()
    : UOdysseyPainterEditorVectorBaseTool( MakeShared<FOdysseyPainterEditorVectorSelectionToolHUD>( this ), false, true )
{
    mIconStyleSet = FName(TEXT("PainterEditor.ToolsTab.Lasso64"));

    Shapes.AddShapeType( EOdysseyShapeType::kRectangle, nullptr );
    Shapes.AddShapeType( EOdysseyShapeType::kEllipse, nullptr );
    Shapes.AddShapeType( EOdysseyShapeType::kFreehand, nullptr );

    Shapes.SetActiveShapeType( EOdysseyShapeType::kFreehand );

    mPickHUD = static_cast<FOdysseyPainterEditorVectorSelectionToolHUD*>( mBaseHUD.Get() );
}

UOdysseyPainterEditorVectorSelectionTool::UOdysseyPainterEditorVectorSelectionTool( TSharedPtr<FOdysseyPainterEditorVectorBaseToolHUD> iHUD )
    : UOdysseyPainterEditorVectorBaseTool( iHUD, false, true )
{
    mIconStyleSet = FName(TEXT("PainterEditor.ToolsTab.Lasso64"));

    Shapes.AddShapeType( EOdysseyShapeType::kRectangle, nullptr );
    Shapes.AddShapeType( EOdysseyShapeType::kEllipse, nullptr );
    Shapes.AddShapeType( EOdysseyShapeType::kFreehand, nullptr );

    Shapes.SetActiveShapeType( EOdysseyShapeType::kFreehand );

    mPickHUD = static_cast<FOdysseyPainterEditorVectorSelectionToolHUD*>( mBaseHUD.Get() );
}

//--------------------------------------------------------------------------------------
//---------------------------------------------------------------- OdysseyPainterEditorTool overrides

bool
UOdysseyPainterEditorVectorSelectionTool::IsActivable() const
{
    return GetEditor()->GetCurrentMediaProvider().HasMedia<FOdysseyMediaVector>();
}

uint64
UOdysseyPainterEditorVectorSelectionTool::LoadVector( FOdysseyVectorGroupPaint* iScene )
{
    uint32 width = GetViewportWidth();
    uint32 height = GetViewportHeight();

    // redetect paintgroups cycles in case the path drawing tool is not set to do so
    iScene->GetLayer()->Update( FOdysseyVectorObject::EUpdateFlags::PaintGroups );
    // force redrawing when we switch tool
    iScene->GetLayer()->RequestRedraw( iScene->GetCell(), 0 );

    return 0;
}

uint64
UOdysseyPainterEditorVectorSelectionTool::UnloadVector( FOdysseyVectorGroupPaint* iScene )
{
    // redetect paintgroups cycles in case the path drawing tool is not set to do so
    // Note: we use mworkingLayer because is not called in the same context as Load, so there could be
    // an orphan cell here in the case of a cell deletion for example.
    mWorkingLayer->Update( FOdysseyVectorObject::EUpdateFlags::PaintGroups );
    // force redrawing when we switch tool
    if( iScene->GetCell()->GetLayer() == mWorkingLayer )
    {
        mWorkingLayer->RequestRedraw( iScene->GetCell(), 0 );
    }

    return 0;
}

void
UOdysseyPainterEditorVectorSelectionTool::OnVectorLayerUpdate( EOdysseyVectorUpdateFlags InUpdateFlags )
{
    bool bResetHUD = false;

    FOdysseyVectorObject::Traverse( mWorkingLayer
                                  , FOdysseyVectorObject::ETraversalPolicy::InvalidatedChildren
                                  , [ &bResetHUD ]( FOdysseyVectorObject* Object ) -> FOdysseyVectorObject::ETraversalReturnValue
    {
        FOdysseyVectorPathInvalidationFlags Flags;
        Flags.OR( Object->GetInvalidationFlags() );

        if( ( Flags.Transform )
         || ( Flags.VertexAddedOrRemoved )
         || ( Flags.SegmentAddedOrRemoved )
         || ( Flags.Altered ) )
        {
            bResetHUD = true;

            return FOdysseyVectorObject::ETraversalReturnValue::Stop;
        }

        for( FOdysseyVectorTag* Tag : Object->GetInvalidatedTags() )
        {
            FOdysseyVectorTagInbetweenerInvalidationFlags InbetweenerTagFlags;
            InbetweenerTagFlags.OR( Tag->GetInvalidationFlags() );

            if( InbetweenerTagFlags.Matrix )
            {
                bResetHUD = true;

                return FOdysseyVectorObject::ETraversalReturnValue::Stop;
            }
        }

        return FOdysseyVectorObject::ETraversalReturnValue::Continue;
    } );

    if( bResetHUD )
    {
        if( mBaseHUD )
        {
            mBaseHUD->Reset();
        }
    }

    // will react to Selected.
    // Will also Reset the HUD. the HUD in that case might be reset twice
    UOdysseyPainterEditorVectorBaseTool::OnVectorLayerUpdate( InUpdateFlags );
}

bool
UOdysseyPainterEditorVectorSelectionTool::OnMouseDownVector( FOdysseyVectorGroupPaint* iScene
                                                           , const FOdysseyPoint& iPointInTexture
                                                           , const FKey& iKey )
{
    if (iKey != EKeys::LeftMouseButton)
        return false;

    // Left mouse button clicked (Note: do not use iPointInTexture.keysDown.Find() in Down & Up events)
    if( iKey == EKeys::LeftMouseButton )
    {
        mPressedMouseCoords.X = iPointInTexture.x;
        mPressedMouseCoords.Y = iPointInTexture.y;

        mPointArray.Empty();

        mPointArray.Add( FVector2D( iPointInTexture.x, iPointInTexture.y ) );
    }

    //iScene->GetLayer()->RequestRedraw( 0 );

    return true;
}

void
UOdysseyPainterEditorVectorSelectionTool::OnMouseDragVector( FOdysseyVectorGroupPaint* iScene
                                                           , const FOdysseyPoint& iPointInTexture )
{
    //FIntRect redrawRegion;

    if( iPointInTexture.keysDown.Find( EKeys::LeftMouseButton ) != INDEX_NONE )
    {
        FVector2D point = { iPointInTexture.x, iPointInTexture.y };

        switch( Shapes.GetActiveShapeType() )
        {
            case EOdysseyShapeType::kRectangle:
            {
                mPointArray.Empty();
                mPointArray.Add( FVector2D( mPressedMouseCoords.X, mPressedMouseCoords.Y ) );
                mPointArray.Add( FVector2D( iPointInTexture.x    , mPressedMouseCoords.Y ) );
                mPointArray.Add( FVector2D( iPointInTexture.x    , iPointInTexture.y     ) );
                mPointArray.Add( FVector2D( mPressedMouseCoords.X, iPointInTexture.y     ) );
            }
            break;

            case EOdysseyShapeType::kEllipse:
            {
                mPointArray.Empty();
                mPointArray.Add( FVector2D( mPressedMouseCoords.X, mPressedMouseCoords.Y ) );
                mPointArray.Add( FVector2D( iPointInTexture.x    , iPointInTexture.y     ) );
            }
            break;

            case EOdysseyShapeType::kFreehand :
                mPointArray.Add( point );
            break;

            default:
            break;
        }
    }

    // force redraw
    //iScene->GetLayer()->RequestRedraw( iScene->GetCell(), FOdysseyVectorCell::REDRAW_INTERACTIVE );
}

void
UOdysseyPainterEditorVectorSelectionTool::OnMouseUpVectorObjectMode( FOdysseyVectorGroupPaint* iScene
                                                                   , const FOdysseyPoint& iPointInTexture
                                                                   , const FKey& iKey )
{
    TArray<FOdysseyVectorObject*> pickedObjectArray;
    FBox2D roi = FBox2D( ForceInit );

    if( UOdysseyPainterEditorVectorBaseTool::DoubleClicked() == true )
    {
        FOdysseyVectorGroup* pickedGroup = nullptr;

        roi = FBox2D( FVector2D( iPointInTexture.x, iPointInTexture.y ), FVector2D( iPointInTexture.x, iPointInTexture.y ) );

        mPickHUD->SelectObject( iScene, pickedObjectArray );

        if( pickedObjectArray.Num() )
        {
            FOdysseyVectorObject* pickedObject = pickedObjectArray[0];

            if( pickedObject->HasBaseClass( FOdysseyVectorGroup::StaticClass() ) )
            {
                pickedGroup = static_cast<FOdysseyVectorGroup*>(pickedObject);
            }
        }

        iScene->GetCell()->SetSelectionSpace( pickedGroup );
    }
    else
    {
        // needed for valid GUndo pointer
        GEditor->BeginTransaction(LOCTEXT("vector-object-selection-tool.transaction.select-object","Vector Object Pick Tool"));
        if( GUndo )
        {
            FOdysseyVectorUndo* undo = new FOdysseyVectorUndoSelectObject( iScene->GetLayer()
                                                                         , iScene->GetCell() );

            GUndo->StoreUndo( GEditor, TUniquePtr<FOdysseyVectorUndo>(undo) );

            TSharedPtr<FOdysseyPainterEditorSource> source = GetEditor()->GetSource();
            if (source)
                source->RecordCurrentFrameUndo();
        }
        GEditor->EndTransaction();

        // deselect all if control key is not pressed
        if( FSlateApplication::Get().GetModifierKeys().IsControlDown() == false )
        {
            iScene->GetCell()->ClearObjectSelection();
        }

        // dragging occured
        if ( mPointArray.Num() > 1 )
        {
            mPickHUD->SelectObject( iScene, pickedObjectArray );

            // when dragging occured, we select all objects lying in the selection area.
            for ( int i = 0; i < pickedObjectArray.Num(); i++ )
            {
                iScene->GetCell()->SelectObject( pickedObjectArray[i] );
            }
        }

        // no dragging occured
        if ( mPointArray.Num() == 1 )
        {
            roi = FBox2D( mPointArray[0], mPointArray[0] );

            mPickHUD->SelectObject( iScene, pickedObjectArray );

            // if no dragging occured, we only select the object that is the most forward
            if( pickedObjectArray.Num() )
            {
                iScene->GetCell()->SelectObject( pickedObjectArray.Last() );
            }
        }
    }
}

void
UOdysseyPainterEditorVectorSelectionTool::OnMouseUpVectorVertexMode( FOdysseyVectorGroupPaint* iScene
                                                                   , const FOdysseyPoint& iPointInTexture
                                                                   , const FKey& iKey )
{
    TArray<FOdysseyVectorObject*> objectList;
    TArray<FOdysseyVectorVertex*> pickedVertexArray;
    TArray<FOdysseyVectorBucket*> pickedBucketArray;
    BLPath selectionPath;

    selectionPath.move_to( mPointArray[0].X, mPointArray[0].Y );
    for( int32 i = 1; i < mPointArray.Num(); i++ )
    {
        selectionPath.line_to( mPointArray[i].X, mPointArray[i].Y );
    }
    selectionPath.close();

    TArray<FOdysseyVectorObject*> SelectedTrees;

    GetSelectedTrees( iScene->GetCell(), SelectedTrees );

    // run lambda on object tree
    FOdysseyVectorObject::Traverse
    ( SelectedTrees
    , FOdysseyVectorObject::ETraversalPolicy::AllChildren
    , [ &selectionPath
      , &objectList
      , &pickedVertexArray
      , &pickedBucketArray ]( FOdysseyVectorObject* object ) -> FOdysseyVectorObject::ETraversalReturnValue
    {
        // all focused object are concerned, as their selection
        // might be cleared in case no vertex is selected.
        objectList.Add( object );

        if( object->HasBaseClass( FOdysseyVectorPath::StaticClass() ) )
        {
            FOdysseyVectorPath* path = static_cast<FOdysseyVectorPath*>(object);

            path->PickVertex( pickedVertexArray, selectionPath );
        }

        if( object->HasBaseClass( FOdysseyVectorGroupPaint::StaticClass() ) )
        {
            FOdysseyVectorGroupPaint* paintGroup = static_cast<FOdysseyVectorGroupPaint*>(object);

            // note: bucket selection is invisible to the User. We nevertheless select bucket to be able to move
            // them with the vertices that are selected in the same area.
            paintGroup->PickBucket( pickedBucketArray, selectionPath );
        }

        return FOdysseyVectorObject::ETraversalReturnValue::Continue;
    } );

    // needed for valid GUndo pointer
    GEditor->BeginTransaction(LOCTEXT("vector-object-selection-tool.transaction.select-vertex","Vector Vertex Pick Tool"));
    if( GUndo )
    {
        FOdysseyVectorUndo* undo = new FOdysseyVectorUndoSelectVertex( iScene
                                                                     , objectList );

        GUndo->StoreUndo( GEditor, TUniquePtr<FOdysseyVectorUndo>(undo) );

        TSharedPtr<FOdysseyPainterEditorSource> source = GetEditor()->GetSource();
        if (source)
            source->RecordCurrentFrameUndo();
    }
    GEditor->EndTransaction();

    // the actual selection

    // deselect all if control key is not pressed
    for( FOdysseyVectorObject* object : objectList )
    {
        if( object->HasBaseClass( FOdysseyVectorPath::StaticClass() ) )
        {
            FOdysseyVectorPath* path = static_cast<FOdysseyVectorPath*>(object);

            if( FSlateApplication::Get().GetModifierKeys().IsControlDown() == false )
            {
                path->UnselectAllVertices();
            }
        }

        if( object->HasBaseClass( FOdysseyVectorGroupPaint::StaticClass() ) )
        {
            FOdysseyVectorGroupPaint* paintGroup = static_cast<FOdysseyVectorGroupPaint*>(object);

            if( FSlateApplication::Get().GetModifierKeys().IsControlDown() == false )
            {
                paintGroup->UnselectAllBuckets();
            }
        }
    }

    // select
    for( FOdysseyVectorVertex* vertex : pickedVertexArray )
    {
        if( vertex->IsSelected() == false )
        {
            vertex->GetOwnerAsPath()->SelectVertex( vertex );
        }
    }

    for( int i = 0; i < pickedBucketArray.Num(); i++ )
    {
        FOdysseyVectorBucket* bucket = pickedBucketArray[i];
        FOdysseyVectorObject* ownerObject = bucket->GetOwner();

        if( ownerObject->HasBaseClass( FOdysseyVectorGroupPaint::StaticClass() ) )
        {
            FOdysseyVectorGroupPaint* paintGroup = static_cast<FOdysseyVectorGroupPaint*>(ownerObject);

            //note:  bucket selection is checked in SelectBucket()
            paintGroup->SelectBucket( bucket );
        }
    }
}

bool
UOdysseyPainterEditorVectorSelectionTool::OnMouseUpVector( FOdysseyVectorGroupPaint* iScene
                                                         , const FOdysseyPoint& iPointInTexture
                                                         , const FKey& iKey )
{
    if (iKey != EKeys::LeftMouseButton)
        return false;

    FOdysseyVectorCell* vectorCell = iScene->GetCell();

    // Left mouse button clicked (Note: do not use iPointInTexture.keysDown.Find() in Down & Up events)
    if( iKey == EKeys::LeftMouseButton )
    {
        mPickHUD->GenerateMask( mPointArray, Shapes.GetActiveShapeType() );

        if( ( mEditor->GetVectorHUDFlags() & FOdysseyVectorHUD::HUD_MODE_OBJECT    )
         || ( mEditor->GetVectorHUDFlags() & FOdysseyVectorHUD::HUD_MODE_INBETWEEN ) )
        {
            OnMouseUpVectorObjectMode( iScene, iPointInTexture, iKey );
        }

        if( mEditor->GetVectorHUDFlags() & FOdysseyVectorHUD::HUD_MODE_VERTEX )
        {
            OnMouseUpVectorVertexMode( iScene, iPointInTexture, iKey );
        }

        mPointArray.Empty();
    }

    // force redraw
    iScene->GetLayer()->Update( FOdysseyVectorObject::EUpdateFlags::PaintGroups );
    iScene->GetLayer()->ResetHUD( iScene );

    //iScene->GetLayer()->RequestRedraw( iScene->GetCell(), 0 );

    return true;
}

TArray<FVector2D>&
UOdysseyPainterEditorVectorSelectionTool::GetPointArray()
{
    return mPointArray;
}

void
UOdysseyPainterEditorVectorSelectionTool::ExtendToolbar( UToolMenu* iToolMenu )
{
    Super::ExtendToolbar(iToolMenu);
}

FText
UOdysseyPainterEditorVectorSelectionTool::GetTooltip() const
{
    return LOCTEXT("vector-selection-tool.tooltip", "Selection Tool");
}

#undef LOCTEXT_NAMESPACE
