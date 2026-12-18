// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorCell.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorPath.h"
#include "OdysseyVectorSegmentCubic.h"
#include "OdysseyVectorTagInbetweener.h"
#include "OdysseyVectorLayer.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorLayer.h"
#include "HUD/OdysseyVectorHUD.h"

FOdysseyVectorCell::FOdysseyVectorCell( IOdysseyVectorCell* iCellInterface
                                      , FOdysseyVectorGroupPaint* iScene )
    : FOdysseyVectorObject("ROOT")
    , mCellInterface ( iCellInterface )
    , mScene ( nullptr )
    , mSelectionSpace( nullptr )
    //, mInvalidTileMap( 64, iCell->GetWidth(), iCell->GetHeight() )
    , mInvalidatedRect( ForceInit )
    , mBLMask ( nullptr )
    , bPendingRedraw ( false )
{
    bSystem = true;

    SetScene( iScene );
}

bool
FOdysseyVectorCell::HasBaseClass( uint32 iBaseClassID )
{
    if( mStaticClass == iBaseClassID )
    {
        return true;
    }

    return FOdysseyVectorObject::HasBaseClass( iBaseClassID );
}

TArray<FOdysseyVectorObject*>&
FOdysseyVectorCell::GetSelectedObjectList()
{
    return mSelectedObjectList;
}

FOdysseyVectorObject*
FOdysseyVectorCell::GetLastSelectedObject()
{
    return ( mSelectedObjectList.IsEmpty() == true ) ? nullptr : mSelectedObjectList.Last();
}

void
FOdysseyVectorCell::ClearObjectSelection()
{
    for( FOdysseyVectorObject *obj : mSelectedObjectList )
    {
        obj->SetSelected ( false );
    }

    mSelectedObjectList.Empty();

    Invalidate( FOdysseyVectorObjectInvalidationFlags().SetSelected() );
}

void
FOdysseyVectorCell::UnselectObject( FOdysseyVectorObject* iVecObj )
{
    iVecObj->SetSelected( false );

    mSelectedObjectList.Remove( iVecObj );

    Invalidate( FOdysseyVectorObjectInvalidationFlags().SetSelected() );
}

void
FOdysseyVectorCell::SelectObject( FOdysseyVectorObject* iVecObj )
{
    if( mSelectedObjectList.Contains( iVecObj ) == false )
    {
        iVecObj->SetSelected( true );

        mSelectedObjectList.Add( iVecObj );

        Invalidate( FOdysseyVectorObjectInvalidationFlags().SetSelected() );
    }
}

int32
FOdysseyVectorCell::GetIndex()
{
    return mCellInterface->GetIndex();
}

uint32
FOdysseyVectorCell::GetLength()
{
    return mCellInterface->GetLength();
}

uint32
FOdysseyVectorCell::GetFrame()
{
    return mCellInterface->GetFrame();
}

FOdysseyVectorGroupPaint*
FOdysseyVectorCell::GetScene()
{
    return static_cast<FOdysseyVectorGroupPaint*>(mChildrenList[0]);
}

FOdysseyVectorLayer*
FOdysseyVectorCell::GetLayer()
{
    return ( ( mParent )
          && ( mParent->GetClass() == FOdysseyVectorLayer::StaticClass() ) ) ? static_cast<FOdysseyVectorLayer*>(mParent)
                                                                             : nullptr;
}

IOdysseyVectorCell*
FOdysseyVectorCell::GetCellInterface()
{
    return mCellInterface;
}

bool
FOdysseyVectorCell::PendingRedraw()
{
    return bPendingRedraw;
}

void
FOdysseyVectorCell::SetPendingRedraw( bool iPendingRedraw )
{
    bPendingRedraw = iPendingRedraw;

    if( bPendingRedraw == false )
    {
        mInvalidatedRect = FBox2D( ForceInit );
    }
}

void
FOdysseyVectorCell::PostUpdate( EUpdateFlags InUpdateFlags )
{
    FOdysseyVectorObject::PostUpdate( InUpdateFlags );

    if( GetLayer() )
    {
        GetLayer()->InvalidateCell( this );
    }
}

void
FOdysseyVectorCell::InvalidateRect()
{
    if( mParent )
    {
        mInvalidatedRect = FBox2D( FVector2D::ZeroVector, FVector2D( GetLayer()->GetWidth(), GetLayer()->GetHeight() ) );
    }
}

void
FOdysseyVectorCell::InvalidateRect( const FBox2D& iRect )
{
    // extended the rectangle a bit in order to be sure to invalidate the borders
    FBox2D extendedRect = iRect.ExpandBy( 2 );

    if( mInvalidatedRect.GetArea() == 0.0f )
    {
        mInvalidatedRect = extendedRect;
    }
    else // combine the rectangles
    {
        mInvalidatedRect = mInvalidatedRect + extendedRect;
    }
}

void
FOdysseyVectorCell::SetSelectionSpace( FOdysseyVectorGroup* iSelectionSpace )
{
   mSelectionSpace = iSelectionSpace;
}

FOdysseyVectorGroup*
FOdysseyVectorCell::GetSelectionSpace()
{
    return mSelectionSpace;
}

FBox2D
FOdysseyVectorCell::GetInvalidatedRect()
{
    return mInvalidatedRect;
}

void
FOdysseyVectorCell::SelectAllInSelectionSpace()
{
    FOdysseyVectorGroupPaint* scene = GetScene();

    // TODO: set scene as the default selection space
    FOdysseyVectorGroup* selectionSpace = mSelectionSpace ? mSelectionSpace : scene;

    ClearObjectSelection();

    for( FOdysseyVectorObject *child : selectionSpace->GetChildrenList() )
    {
        SelectObject( child );
    }
}

void
FOdysseyVectorCell::GetSelectedVerticesFromFocusedObjects( TArray<FOdysseyVectorVertex*>& oVertexArray )
{
    TArray<FOdysseyVectorObject*> FocusedTrees;

    GetSelectedTrees( FocusedTrees );

    // nothing selected: the whole scene has the focus
    if( FocusedTrees.IsEmpty() )
    {
        FocusedTrees.Add( GetScene() );
    }

    FOdysseyVectorObject::Traverse( FocusedTrees
                                  , FOdysseyVectorObject::ETraversalPolicy::AllChildren
                                  , [ &oVertexArray ]( FOdysseyVectorObject* Object ) -> FOdysseyVectorObject::ETraversalReturnValue
        {
            if( Object->HasBaseClass( FOdysseyVectorPath::StaticClass() ) )
            {
                FOdysseyVectorPath* Path = static_cast<FOdysseyVectorPath*>(Object);

                for( FOdysseyVectorVertex* Vertex : Path->GetSelectedVertexList() )
                {
                    oVertexArray.Add( Vertex );
                }
            }

            return FOdysseyVectorObject::ETraversalReturnValue::Continue;
        } );
}

FOdysseyVectorCell::FRequestRedrawDelegate&
FOdysseyVectorCell::OnRequestRedrawDelegate()
{
    return mOnRequestRedrawDelegate;
}

void
FOdysseyVectorCell::SetScene( FOdysseyVectorGroupPaint* iScene )
{
    if( mScene )
    {
        RemoveChild( mScene );
    }

    AppendChild( iScene );

    ClearObjectSelection();

    //mEngine.ResetHUD();

    mScene = iScene;
    mScene->UpdateMatrix();
}

void
FOdysseyVectorCell::GetSelectedInbetweenerTagList( TArray<FOdysseyVectorTagInbetweener*>& oSelectedInbetweenerTagList )
{
    for( FOdysseyVectorObject* selectedObject : mSelectedObjectList )
    {
        FOdysseyVectorTag* tag = selectedObject->GetTagByType( FOdysseyVectorTagInbetweener::StaticClass() );

        if( tag )
        {
            FOdysseyVectorTagInbetweener* inbetweenerTag = static_cast<FOdysseyVectorTagInbetweener*>(tag);

            oSelectedInbetweenerTagList.Add( inbetweenerTag );
        }
    }
}

void
FOdysseyVectorCell::GetFocusedInbetweenerTagList( TArray<FOdysseyVectorTagInbetweener*>& oFocusedInbetweenerTagList )
{
    TArray<FOdysseyVectorObject*> FocusedTrees;

    GetSelectedTrees( FocusedTrees );

    // nothing selected: the whole scene has the focus
    if( FocusedTrees.IsEmpty() )
    {
        FocusedTrees.Add( GetScene() );
    }

    FOdysseyVectorObject::Traverse( FocusedTrees
                                  , FOdysseyVectorObject::ETraversalPolicy::AllChildren
                                  , [ &oFocusedInbetweenerTagList ]( FOdysseyVectorObject* Object ) -> FOdysseyVectorObject::ETraversalReturnValue
        {
            FOdysseyVectorTag* Tag = Object->GetTagByType( FOdysseyVectorTagInbetweener::StaticClass() );

            if( Tag )
            {
                oFocusedInbetweenerTagList.Add( static_cast<FOdysseyVectorTagInbetweener*>(Tag) );
            }

            return FOdysseyVectorObject::ETraversalReturnValue::Continue;
        } );
}

void
FOdysseyVectorCell::AppendSelectedTrees( TArray<FOdysseyVectorObject*>& SelectedTrees )
{
    TArray<FOdysseyVectorObject*> Parents;

    SelectedTrees.Reserve( SelectedTrees.Num() + GetSelectedObjectList().Num() );

    for( FOdysseyVectorObject* SelectedObject : GetSelectedObjectList() )
    {
        if( SelectedObject->HasSelectedAncestor() == false )
        {
            Parents.AddUnique( SelectedObject->GetParent() );
        }
    }

    // Only the direct children, in stacking order: a parent can be the ancestor of another parent,
    // a recursive traversal would find the deeper trees twice
    for( FOdysseyVectorObject* Parent : Parents )
    {
        for( FOdysseyVectorObject* Child : Parent->GetChildrenList() )
        {
            if( Child->IsSelected() )
            {
                SelectedTrees.Add( Child );
            }
        }
    }
}

void
FOdysseyVectorCell::GetSelectedTrees( TArray<FOdysseyVectorObject*>& SelectedTrees )
{
    SelectedTrees.Empty();

    AppendSelectedTrees( SelectedTrees );
}

void
FOdysseyVectorCell::GetFocusedObjectList( TArray<FOdysseyVectorObject*>& oObjectList )
{
    TArray<FOdysseyVectorObject*> FocusedTrees;

    GetSelectedTrees( FocusedTrees );

    // nothing selected: the whole scene has the focus
    if( FocusedTrees.IsEmpty() )
    {
        FocusedTrees.Add( GetScene() );
    }

    FOdysseyVectorObject::Traverse( FocusedTrees
                                  , FOdysseyVectorObject::ETraversalPolicy::AllChildren
                                  , [ &oObjectList ]( FOdysseyVectorObject* Object ) -> FOdysseyVectorObject::ETraversalReturnValue
        {
            oObjectList.Add( Object );

            return FOdysseyVectorObject::ETraversalReturnValue::Continue;
        } );
}
/*
void
FOdysseyVectorCell::PickPathPoints( FOdysseyVectorGroupPaint* iScene
                                  , double iWorldX
                                  , double iWorldY
                                  , double iWorldRadius
                                  , uint64 iPickingFlags
                                  , bool iStopAtFirstSuccess
                                  , TArray<FOdysseyVectorVertex*>& oPickedVertexArray
                                  , TArray<FOdysseyVectorHandleSegment*>& oPickedHandleArray )
{
    FOdysseyVectorGroupPaint* scene = GetScene();

    FOdysseyVectorObject::Traverse
    ( scene
    , 0
    , [ this
      , scene
      , iScene
      , &iWorldX
      , &iWorldY
      , &iWorldRadius
      , &iPickingFlags
      , &iStopAtFirstSuccess
      , &oPickedVertexArray
      , &oPickedHandleArray ]( FOdysseyVectorObject* object, uint64 traversalFlags ) -> uint64
      {
          if( ObjectHasFocus( object, traversalFlags ) )
          {
              if( object->HasBaseClass( FOdysseyVectorPath::StaticClass() ) )
              {
                  FOdysseyVectorPath* path = static_cast<FOdysseyVectorPath*>(object);

                  if( path->PickPoint( iWorldX
                                     , iWorldY
                                     , iWorldRadius
                                     , oPickedVertexArray
                                     , oPickedHandleArray
                                     , iPickingFlags ) )
                  {
                      if( iStopAtFirstSuccess )
                      {
                          return FOdysseyVectorObject::TRAVERSE_STOP;
                      }
                  }
              }

              return FOdysseyVectorObject::TRAVERSE_OBJECT_ACCEPTED;
          }

          return 0;
      } );
}
*/

// static
FOdysseyVectorVertex*
FOdysseyVectorCell::Stitch( FOdysseyVectorVertex* iVertexA
                          , FOdysseyVectorVertex* iVertexB
                          , TArray<FOdysseyVectorSegment*>& oAddedSegmentArray
                          , TArray<FOdysseyVectorSegment*>& oRemovedSegmentArray
                          , bool iSmooth )
{
    if( ( iVertexA->GetSegmentCount() == 1 )
     && ( iVertexB->GetSegmentCount() == 1 )
     && ( iVertexA->GetOwnerAsPath() == iVertexB->GetOwnerAsPath() ) )
    {
        FVector2D& vertexACoords = iVertexA->GetPosition();
        FVector2D& vertexBCoords = iVertexB->GetPosition();
        FVector2D averageCoords = ( vertexACoords + vertexBCoords ) * 0.5f;
        double vertexARadius = iVertexA->GetRadius();
        double vertexBRadius = iVertexB->GetRadius();
        double averageRadius = ( vertexARadius + vertexBRadius ) * 0.5f;
        FOdysseyVectorPath* path = iVertexA->GetOwnerAsPath();

        if( path->GetClass() == FOdysseyVectorPath::StaticClass() )
        {
            FOdysseyVectorPath* cubicPath = static_cast<FOdysseyVectorPath*>(path);
            FOdysseyVectorSegmentCubic* vertexBSegment = static_cast<FOdysseyVectorSegmentCubic*>(iVertexB->GetFirstSegment());
            FOdysseyVectorSegmentCubic* vertexASegment = static_cast<FOdysseyVectorSegmentCubic*>(iVertexA->GetFirstSegment());
            FOdysseyVectorVertex* prevVertex = static_cast<FOdysseyVectorVertex*>(vertexASegment->GetOtherVertex( iVertexA ));
            FOdysseyVectorVertex* nextVertex = static_cast<FOdysseyVectorVertex*>(vertexBSegment->GetOtherVertex( iVertexB ));
            FOdysseyVectorVertex* knotVertex = new FOdysseyVectorVertex( averageCoords.X, averageCoords.Y, averageRadius );
            FOdysseyVectorSegmentCubic* newCubicSegment[2] = { new FOdysseyVectorSegmentCubic( cubicPath
                                                                                            ,  prevVertex
                                                                                            ,  knotVertex
                                                                                            ,  true ),
                                                               new FOdysseyVectorSegmentCubic( cubicPath
                                                                                            ,  knotVertex
                                                                                            ,  nextVertex
                                                                                            ,  true ) };
            FVector2D vertexAToHandle = vertexASegment->GetHandle( iVertexA  )->GetPosition() - iVertexA->GetPosition();
            FVector2D vertexBToHandle = vertexBSegment->GetHandle( iVertexB  )->GetPosition() - iVertexB->GetPosition();

            newCubicSegment[0]->GetHandle(0)->SetPosition( vertexASegment->GetHandle(prevVertex)->GetPosition() );
            newCubicSegment[0]->GetHandle(1)->SetPosition( knotVertex->GetPosition() + vertexAToHandle );
            newCubicSegment[1]->GetHandle(0)->SetPosition( knotVertex->GetPosition() + vertexBToHandle );
            newCubicSegment[1]->GetHandle(1)->SetPosition( vertexBSegment->GetHandle(nextVertex)->GetPosition() );

            path->RemoveSegment( vertexASegment );
            path->RemoveSegment( vertexBSegment );
            path->RemoveVertex( iVertexA );
            path->RemoveVertex( iVertexB );

            oRemovedSegmentArray.Add( vertexASegment );
            oRemovedSegmentArray.Add( vertexBSegment );

            path->AddVertex( knotVertex );
            path->AddSegment( newCubicSegment[0] );
            path->AddSegment( newCubicSegment[1] );

            oAddedSegmentArray.Add( newCubicSegment[0] );
            oAddedSegmentArray.Add( newCubicSegment[1] );
/*
            if( iSmooth )
            {
                FOdysseyVectorPath::SmoothSegments( knotVertex, false, true );
            }
*/
            path->InvalidateAllSegments();

            //mScene->Update( 0 );

            return knotVertex;
        }
    }

    return nullptr;
}

void
FOdysseyVectorCell::RemoveObjects( const TArray<FOdysseyVectorObject*>& iObjectList
                                 , TArray<FOdysseyVectorObject*>& oRemovedObjectArray )
{
    for( FOdysseyVectorObject* vectorObject : iObjectList )
    {
        if( vectorObject != GetScene() )
        {
            if( vectorObject->GetParent()->RemoveChild( vectorObject ) == FOdysseyVectorObject::HIERARCHY_CHANGE_SUCCESS )
            {
                oRemovedObjectArray.Add( vectorObject );
            }
        }
    }
}
