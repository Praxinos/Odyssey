// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Tools/VectorCutTool/OdysseyPainterEditorVectorCutTool.h"

#include "Editor.h"
#include "ISinglePropertyView.h"
#include "Widgets/Layout/SWrapBox.h"

#include "Tools/VectorCutTool/OdysseyPainterEditorVectorCutToolHUD.h"
#include "Tools/VectorBaseTool/OdysseyPainterEditorVectorBaseToolHUD.h"
#include "Tools/VectorBaseTool/OdysseyPainterEditorVectorEraser.h"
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
#include "OdysseyVector.h"
#include "Undo/OdysseyVectorUndoErase.h"


#include <chrono>

#define LOCTEXT_NAMESPACE "PainterEditor"

//--------------------------------------------------------------------------------------
//----------------------------------------------------------- Construction / Destruction
UOdysseyPainterEditorVectorCutTool::~UOdysseyPainterEditorVectorCutTool()
{
}

UOdysseyPainterEditorVectorCutTool::UOdysseyPainterEditorVectorCutTool()
    : UOdysseyPainterEditorVectorBaseTool( MakeShared<FOdysseyPainterEditorVectorCutToolHUD>( this ), false, true )
{
    mIconStyleSet = FName(TEXT("PainterEditor.ToolsTab.PathCut64"));

    Shapes.AddShapeType( EOdysseyShapeType::kLine, nullptr );
    Shapes.AddShapeType( EOdysseyShapeType::kRectangle, nullptr );
    Shapes.AddShapeType( EOdysseyShapeType::kEllipse, nullptr );
    Shapes.AddShapeType( EOdysseyShapeType::kFreehand, nullptr );

    Shapes.SetActiveShapeType( EOdysseyShapeType::kFreehand );

    mPickHUD = static_cast<FOdysseyPainterEditorVectorCutToolHUD*>( mBaseHUD.Get() );
}

//--------------------------------------------------------------------------------------
//---------------------------------------------------------------- OdysseyPainterEditorTool overrides


bool
UOdysseyPainterEditorVectorCutTool::IsActivable() const
{
    uint64 HUDFlags = GetEditor()->GetVectorHUDFlags();

    return GetEditor()->GetCurrentMediaProvider().HasMedia<FOdysseyMediaVector>()
          && ( HUDFlags & FOdysseyVectorHUD::HUD_MODE_OBJECT
            || HUDFlags & FOdysseyVectorHUD::HUD_MODE_VERTEX );
}

uint64
UOdysseyPainterEditorVectorCutTool::LoadVector( FOdysseyVectorGroupPaint* iScene )
{
    // redetect paintgroups cycles in case the path drawing tool is not set to do so
    iScene->GetLayer()->Update( FOdysseyVectorObject::UPDATE_PAINTGROUPS );
    // force redrawing when we switch tool
    iScene->GetLayer()->RequestRedraw( iScene->GetCell(), 0 );

    return 0;
}

uint64
UOdysseyPainterEditorVectorCutTool::UnloadVector( FOdysseyVectorGroupPaint* iScene )
{
    // redetect paintgroups cycles in case the path drawing tool is not set to do so
    // Note: we use mworkingLayer because is not called in the same context as Load, so there could be
    // an orphan cell here in the case of a cell deletion for example.
    mWorkingLayer->Update( FOdysseyVectorObject::UPDATE_PAINTGROUPS );
    // force redrawing when we switch tool
    if( iScene->GetCell()->GetLayer() == mWorkingLayer )
    {
        mWorkingLayer->RequestRedraw( iScene->GetCell(), 0 );
    }

    return 0;
}

void
UOdysseyPainterEditorVectorCutTool::OnMouseHoverVector( FOdysseyVectorGroupPaint* iScene
                                                      , const FOdysseyPoint& iPointInTexture )
{
    mIsLayerHovered = !(
        ( iPointInTexture.x < 0 )
        || ( iPointInTexture.y < 0 )
        || ( iPointInTexture.x > iScene->GetLayer()->GetWidth() )
        || ( iPointInTexture.y > iScene->GetLayer()->GetHeight() ) );

    mMouseCursor = mIsLayerHovered ? EMouseCursor::Crosshairs : EMouseCursor::SlashedCircle;
}

bool
UOdysseyPainterEditorVectorCutTool::OnMouseDownVector( FOdysseyVectorGroupPaint* iScene
                                                     , const FOdysseyPoint& iPointInTexture
                                                     , const FKey& iKey )
{
    if (iKey != EKeys::LeftMouseButton)
        return false;

    // Left mouse button clicked (Note: do not use iPointInTexture.keysDown.Find() in Down & Up events)
    if( ( mIsLayerHovered )
     && ( iKey == EKeys::LeftMouseButton ) )
    {
        mPointArray.Empty();

        switch( Shapes.GetActiveShapeType() )
        {
            case EOdysseyShapeType::kLine :
                mPointArray.Init( FVector2D::ZeroVector, 2 );

                mPointArray[0] = mPointArray[1] = FVector2D( iPointInTexture.x, iPointInTexture.y );
            break;

            default:
                mPointArray.Add( FVector2D( iPointInTexture.x, iPointInTexture.y ) );
            break;
        }
    }

    //iScene->GetLayer()->RequestRedraw( 0 );

    return true;
}

void
UOdysseyPainterEditorVectorCutTool::OnMouseDragVector( FOdysseyVectorGroupPaint* iScene
                                                     , const FOdysseyPoint& iPointInTexture )
{
    //FIntRect redrawRegion;

    if ( ( mIsLayerHovered )
      && ( iPointInTexture.keysDown.Find( EKeys::LeftMouseButton ) != INDEX_NONE ) )
    {
        FVector2D point = { iPointInTexture.x, iPointInTexture.y };

        switch( Shapes.GetActiveShapeType() )
        {
            case EOdysseyShapeType::kRectangle:
            case EOdysseyShapeType::kEllipse :
            {
                FVector2D downPoint = mPointArray[0];

                mPointArray.Empty();
                mPointArray.Add( downPoint );
                mPointArray.Add( point );
            }
            break;

            case EOdysseyShapeType::kFreehand :
                mPointArray.Add( point );
            break;

            case EOdysseyShapeType::kLine :
                mPointArray[1] = point;
            break;

            default:
            break;
        }
    }

    // force redraw
    //iScene->GetLayer()->RequestRedraw( iScene->GetCell(), FOdysseyVectorCell::REDRAW_INTERACTIVE );
}

FBox2D
UOdysseyPainterEditorVectorCutTool::GenerateMask( bool iStroke )
{
    FBox2D roi = FBox2D( ForceInit );

    mPickHUD->ClearMask();

    if( mPointArray.Num() > 1 )
    {
        switch( Shapes.GetActiveShapeType() )
        {
            case EOdysseyShapeType::kRectangle:
            {
                double xmin = ::ULIS::FMath::Min( mPointArray[0].X, mPointArray[1].X );
                double ymin = ::ULIS::FMath::Min( mPointArray[0].Y, mPointArray[1].Y );
                double xmax = ::ULIS::FMath::Max( mPointArray[0].X, mPointArray[1].X );
                double ymax = ::ULIS::FMath::Max( mPointArray[0].Y, mPointArray[1].Y );
                FBox2D rect = FBox2D( FVector2D( xmin, ymin ), FVector2D( xmax, ymax ) );

                return mPickHUD->GenerateRectangleMask( rect, iStroke );
            }

            case EOdysseyShapeType::kEllipse:
            {
                FVector2D diagonal = FVector2D( mPointArray[1] - mPointArray[0] );

                return mPickHUD->GenerateCircleMask( mPointArray[0].X
                                                   , mPointArray[0].Y
                                                   , diagonal.Length()
                                                   , iStroke );
            }

            case EOdysseyShapeType::kLine:
            {
                return mPickHUD->GenerateLineMask( mPointArray[0], mPointArray[1] );
            }

            case EOdysseyShapeType::kFreehand:
                return mPickHUD->GenerateFreehandMask( mPointArray, iStroke );

            default:
            break;
        }
    }

    return roi;
}

uint64
UOdysseyPainterEditorVectorCutTool::OnMouseUpVectorObjectMode( FOdysseyVectorGroupPaint* iScene
                                                             , const FOdysseyPoint& iPointInTexture
                                                             , const FKey& iKey )
{
    TArray<FOdysseyVectorObject*> pickedObjectArray;
    FBox2D roi = FBox2D( ForceInit );

    // deselect all if control key is not pressed
    if( FSlateApplication::Get().GetModifierKeys().IsControlDown() == false )
    {
        iScene->GetCell()->ClearObjectSelection();
    }

    // dragging occured
    if ( mPointArray.Num() > 1 )
    {
        TArray<FOdysseyVectorObject*> addedObjectArray;
        TArray<FOdysseyVectorVertex*> addedVertexArray;
        TArray<FOdysseyVectorSegment*> addedSegmentArray;
        TArray<FOdysseyVectorVertex*> removedVertexArray;
        TArray<FOdysseyVectorSegment*> removedSegmentArray;
        TArray<FOdysseyVectorObject*> removedObjectArray;

        // the mask as strokes
        roi = GenerateMask( true );

        CutPaths( iScene
                , roi
                , addedObjectArray
                , addedVertexArray
                , addedSegmentArray
                , removedVertexArray
                , removedSegmentArray
                , removedObjectArray );

        if( Shapes.GetActiveShapeType() != EOdysseyShapeType::kLine )
        {
            // the mask now becomes a filled area
            roi = GenerateMask( false );

            // we then select the path that were newly added
/*refactor
            iScene->GetCell()->Pick( iScene, roi, pickedObjectArray, FOdysseyVectorObject::PICK_MASK_BASED );
*/
            // when dragging occured, we select all objects lying in the selection area.
            for ( int i = 0; i < pickedObjectArray.Num(); i++ )
            {
                iScene->GetCell()->SelectObject( pickedObjectArray[i] );
            }
        }

        // needed for valid GUndo pointer
        GEditor->BeginTransaction(LOCTEXT("vector-cut-tool.transaction.cut","Cut"));
        if( GUndo )
        {
            FOdysseyVectorUndo *undo = new FOdysseyVectorUndoErase( iScene
                                                                  , addedObjectArray
                                                                  , addedVertexArray
                                                                  , addedSegmentArray
                                                                  , removedObjectArray
                                                                  , removedVertexArray
                                                                  , removedSegmentArray );

            GUndo->StoreUndo( GEditor, TUniquePtr<FOdysseyVectorUndo>(undo) );

            TSharedPtr<FOdysseyPainterEditorSource> source = GetEditor()->GetSource();
            if (source)
                source->RecordCurrentFrameUndo();
        }
        GEditor->EndTransaction();
    }

    return 0;
}

void
UOdysseyPainterEditorVectorCutTool::CutPaths( FOdysseyVectorGroupPaint* iScene
                                            , const FBox2D& iErasureArea
                                            , TArray<FOdysseyVectorObject*>& oAddedObjectArray
                                            , TArray<FOdysseyVectorVertex*>& oAddedVertexArray
                                            , TArray<FOdysseyVectorSegment*>& oAddedSegmentArray
                                            , TArray<FOdysseyVectorVertex*>& oRemovedVertexArray
                                            , TArray<FOdysseyVectorSegment*>& oRemovedSegmentArray
                                            , TArray<FOdysseyVectorObject*>& oRemovedObjectArray )
{
    FOdysseyPainterEditorVectorEraser Eraser( *mPickHUD->GetMask(), true, EOdysseyPainterEditorVectorEraserPrimitiveBehaviour::ConvertToPath );

    FOdysseyVectorObject::Traverse
    ( iScene
    , GetEditor()->GetVectorHUDFlags()
    , [ this
      , iScene
      , &iErasureArea
      , &Eraser
      , &oAddedObjectArray
      , &oAddedVertexArray
      , &oAddedSegmentArray
      , &oRemovedVertexArray
      , &oRemovedSegmentArray
      , &oRemovedObjectArray ]( FOdysseyVectorObject* object, uint64 traversalFlags ) -> uint64
      {
          if( iScene->GetCell()->ObjectHasFocus( object, traversalFlags ) )
          {
              if( object->HasBaseClass( FOdysseyVectorPath::StaticClass() ) )
              {
                  FOdysseyVectorPath* path = static_cast<FOdysseyVectorPath*>(object);
                  FBox2D pathWorldBBox = path->GetBBox( false, true );

                  if( pathWorldBBox.Intersect( iErasureArea ) )
                  {
                      if( Eraser.ErasePath( path
                                            , oAddedObjectArray
                                            , oAddedVertexArray
                                            , oAddedSegmentArray
                                            , oRemovedVertexArray
                                            , oRemovedSegmentArray
                                            , false ) )
                      {
                          oRemovedObjectArray.Add( path );
                      }
                  }
              }

              return FOdysseyVectorObject::TRAVERSE_OBJECT_ACCEPTED;
          }

          return 0;
      } );

    for( int i = 0; i < oAddedObjectArray.Num(); i++ )
    {
        // parent is stored in mParent variable byt the Erase function even though it does not
        // belong to the parent. It kinda sucks but it is easier that way, otherwise Traverse()
        // will have some problems because we change the children list, and Traverse is recursive.
        oAddedObjectArray[i]->GetParent()->AppendChild( oAddedObjectArray[i] );
    }

    // Also here, we remove AFTER the Traverse() has been executed, because traverse is recursive
    // so we can't alter the hierarchy, unless traverse works on copies of the children list but that
    // would be very inefficient.
    for( int i = 0; i < oRemovedObjectArray.Num(); i++ )
    {
        if( oRemovedObjectArray[i]->GetChildrenList().Num() == 0 )
        {
            oRemovedObjectArray[i]->GetParent()->RemoveChild( oRemovedObjectArray[i] );

            if( oRemovedObjectArray[i]->IsSelected() )
            {
                iScene->GetCell()->UnselectObject( oRemovedObjectArray[i] );
            }
        }
    }

    iScene->UpdateMatrix();

    iScene->GetLayer()->Update( FOdysseyVectorObject::UPDATE_PAINTGROUPS );
    iScene->GetLayer()->RequestRedraw( iScene->GetCell(), 0 );
}

bool
UOdysseyPainterEditorVectorCutTool::OnMouseUpVector( FOdysseyVectorGroupPaint* iScene
                                                         , const FOdysseyPoint& iPointInTexture
                                                         , const FKey& iKey )
{
    if (iKey != EKeys::LeftMouseButton)
        return false;

    FOdysseyVectorCell* vectorCell = iScene->GetCell();
    FBox2D roi = FBox2D( ForceInit );

    // Left mouse button clicked (Note: do not use iPointInTexture.keysDown.Find() in Down & Up events)
    if( ( mIsLayerHovered )
     && ( iKey == EKeys::LeftMouseButton ) )
    {
/*refactor
        mCutToolHUD->GenerateMask( true );
*/
        if( ( mEditor->GetVectorHUDFlags() & FOdysseyVectorHUD::HUD_MODE_OBJECT )
         || ( mEditor->GetVectorHUDFlags() & FOdysseyVectorHUD::HUD_MODE_VERTEX ) )
        {
            OnMouseUpVectorObjectMode( iScene, iPointInTexture, iKey );
        }

        mPointArray.Empty();
    }

    // force redraw
    iScene->GetLayer()->Update( FOdysseyVectorObject::UPDATE_PAINTGROUPS );
    iScene->GetLayer()->ResetHUD( iScene );

    //iScene->GetLayer()->RequestRedraw( iScene->GetCell(), 0 );

    return true;
}

TArray<FVector2D>&
UOdysseyPainterEditorVectorCutTool::GetPointArray()
{
    return mPointArray;
}

void
UOdysseyPainterEditorVectorCutTool::ExtendToolbar( UToolMenu* iToolMenu )
{
    Super::ExtendToolbar(iToolMenu);
}

FText
UOdysseyPainterEditorVectorCutTool::GetTooltip() const
{
    return LOCTEXT("vector-cut-tool.tooltip", "Cut Tool");
}

#undef LOCTEXT_NAMESPACE
