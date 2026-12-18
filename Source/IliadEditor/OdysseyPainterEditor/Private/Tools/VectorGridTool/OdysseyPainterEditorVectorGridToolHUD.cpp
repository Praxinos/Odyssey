// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Tools/VectorGridTool/OdysseyPainterEditorVectorGridToolHUD.h"
#include "Tools/VectorGridTool/OdysseyPainterEditorVectorGridTool.h"
#include "OdysseyPainterEditor.h"
#include "OdysseyVector.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorCell.h"
#include "OdysseyPainterEditor.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorPath.h"
#include "OdysseyVectorSegmentCubic.h"

#define LOCTEXT_NAMESPACE "PainterEditor"

FOdysseyPainterEditorVectorGridToolHUD::~FOdysseyPainterEditorVectorGridToolHUD()
{
}

FOdysseyPainterEditorVectorGridToolHUD::FOdysseyPainterEditorVectorGridToolHUD( UOdysseyPainterEditorVectorGridTool* iGridTool )
    : FOdysseyPainterEditorVectorBaseToolHUD( iGridTool )
{
    mGridTool = iGridTool;
}

FGridNode::~FGridNode()
{
}

FGridNode::FGridNode()
    : FOdysseyVectorPoint( 0.0f, 0.0f )
    , mSelected( false )
{
}

void
FGridNode::SetSelected( bool iSelected )
{
    mSelected = iSelected;
}

bool
FGridNode::IsSelected()
{
   return mSelected;
}

void
FOdysseyPainterEditorVectorGridToolHUD::Deform()
{
    if( mSelectionBox.rect.GetArea() )
    {
        for( FGridCell& cell : mCellArray )
        {
            DeformCell( cell );
        }
    }
}

void
FOdysseyPainterEditorVectorGridToolHUD::DeformCell( FGridCell& iCell )
{
    FVector2D& p0 = iCell.mNode[0]->GetPosition();
    FVector2D& p1 = iCell.mNode[1]->GetPosition();
    FVector2D& p2 = iCell.mNode[2]->GetPosition();
    FVector2D& p3 = iCell.mNode[3]->GetPosition();
    FVector2D p0p1 = p1 - p0;
    FVector2D p1p2 = p2 - p1;
    FVector2D p3p2 = p2 - p3; // same way as p0p1
    FVector2D p0p3 = p3 - p0; // same way as p1p2

    for( int i = 0; i < iCell.mPointArray.Num(); i++ )
    {
        FVector2D p0p1s = p0 + ( p0p1 * iCell.mPointArray[i].s );
        FVector2D p3p2s = p3 + ( p3p2 * iCell.mPointArray[i].s );
        FVector2D sLine = ( p3p2s - p0p1s );
        //FVector2D p1p2t = p1 + ( p1p2 * iCell.mPointArray[i].t );
        //FVector2D p0p3t = p0 + ( p0p3 * iCell.mPointArray[i].t );
        FVector2D newCoords = FVector2D::ZeroVector;
        BLPoint worldPt;
        BLPoint objectPt;
        //double isx;

        //FOdysseyVector::IntersectSegment( p0p1s, p3p2s, p1p2t, p0p3t, &isx, nullptr );
        //isxCoords = p0p1s + ( sLine * isx );

        newCoords = p0p1s + ( ( p3p2s - p0p1s ) * iCell.mPointArray[i].t );

        worldPt = mSelectionBox.worldMatrix.map_point( newCoords.X, newCoords.Y );
        objectPt = iCell.mPointArray[i].mDeformedObject->GetInverseWorldMatrix().map_point( worldPt.x, worldPt.y );

        iCell.mPointArray[i].mPoint->SetPosition( objectPt.x, objectPt.y );
    }
}

void
FOdysseyPainterEditorVectorGridToolHUD::StartSelectionRectangle( double iWorldX, double iWorldY )
{
    mWorldSelStart.X = iWorldX;
    mWorldSelStart.Y = iWorldY;
    mWorldSelDrag.X  = iWorldX;
    mWorldSelDrag.Y  = iWorldY;
}

void
FOdysseyPainterEditorVectorGridToolHUD::DragSelectionRectangle( double iWorldX, double iWorldY )
{
    mWorldSelDrag.X = iWorldX;
    mWorldSelDrag.Y = iWorldY;
}

void
FOdysseyPainterEditorVectorGridToolHUD::EndSelectionRectangle( TArray<FGridNode*>& oNodeArray )
{
    double xmin = ::ULIS::FMath::Min( mWorldSelDrag.X, mWorldSelStart.X );
    double ymin = ::ULIS::FMath::Min( mWorldSelDrag.Y, mWorldSelStart.Y );
    double xmax = ::ULIS::FMath::Max( mWorldSelDrag.X, mWorldSelStart.X );
    double ymax = ::ULIS::FMath::Max( mWorldSelDrag.Y, mWorldSelStart.Y );
    FBox2D worldRect = FBox2D( FVector2D( xmin, ymin ), FVector2D( xmax, ymax ) );

    mWorldSelDrag.X = mWorldSelStart.X = 0.0f;
    mWorldSelDrag.Y = mWorldSelStart.Y = 0.0f;

    PickNodes( worldRect, oNodeArray );
}

void
FOdysseyPainterEditorVectorGridToolHUD::GetSelection( TArray<FGridNode*>& oNodeArray )
{
    oNodeArray.Empty();

    for( int i = 0; i < mNodeArray.Num(); i++ )
    {
        if( mNodeArray[i].IsSelected() )
        {
            oNodeArray.Add( &mNodeArray[i] );
        }
    }
}

void
FOdysseyPainterEditorVectorGridToolHUD::ClearSelection()
{
    for( int i = 0; i < mNodeArray.Num(); i++ )
    {
        mNodeArray[i].SetSelected( false );
    }
}

void
FOdysseyPainterEditorVectorGridToolHUD::PickNodes( double iTexX
                                                 , double iTexY
                                                 , double iRadius
                                                 , TArray<FGridNode*>& oNodeArray )
{
    FVector2D hudCoords = TextureToHUD( iTexX, iTexY );
    bool picked = false;

    if( mSelectionBox.rect.GetArea() )
    {
        BLMatrix2D worldMatrix = mSelectionBox.worldMatrix;

        for( int i = 0; i < mNodeArray.Num(); i++ )
        {
            FGridNode* node = &mNodeArray[i];
            FVector2D worldNode = FOdysseyVector::MapPoint( worldMatrix, node->GetX(), node->GetY() );
            FVector2D hudNode = TextureToHUD( worldNode.X, worldNode.Y );

            FVector2D vec = hudCoords - hudNode;

            if ( vec.Length() <= iRadius )
            {
                oNodeArray.Add( node );
            }
        }
    }
}

void
FOdysseyPainterEditorVectorGridToolHUD::PickNodes( FBox2D& iWorldRect
                                                  , TArray<FGridNode*>& oNodeArray )
{
    if( mSelectionBox.rect.GetArea() )
    {
        BLMatrix2D worldMatrix = mSelectionBox.worldMatrix;

        for( int i = 0; i < mNodeArray.Num(); i++ )
        {
            FGridNode* node = &mNodeArray[i];
            BLPoint pt = worldMatrix.map_point( node->GetX(), node->GetY() );
            FVector2D coords = FVector2D( pt.x, pt.y );

            if ( iWorldRect.IsInsideOrOn( coords ) )
            {
                oNodeArray.Add( node );
            }
        }
    }
}

void
FOdysseyPainterEditorVectorGridToolHUD::DrawSelectionRectangle( const FOdysseyHUDElement::FDrawHUDParams& iParams
                                                              , FLinearColor& iHighlightColor )
{
    if( mWorldSelDrag != mWorldSelStart )
    {
        if( mSelectionBox.rect.GetArea() )
        {
            double xmin = ::ULIS::FMath::Min( mWorldSelDrag.X, mWorldSelStart.X );
            double ymin = ::ULIS::FMath::Min( mWorldSelDrag.Y, mWorldSelStart.Y );
            double xmax = ::ULIS::FMath::Max( mWorldSelDrag.X, mWorldSelStart.X );
            double ymax = ::ULIS::FMath::Max( mWorldSelDrag.Y, mWorldSelStart.Y );
            FVector2D hudCoords[4] = { TextureToHUD( xmin, ymin )
                                     , TextureToHUD( xmax, ymin )
                                     , TextureToHUD( xmax, ymax )
                                     , TextureToHUD( xmin, ymax ) };

            for( uint32 i = 0; i < 4; i++ )
            {
                uint32 n = ( i + 1 ) % 4;

                DrawPrimitiveLine( iParams
                                 , hudCoords[i]
                                 , hudCoords[n]
                                 , iHighlightColor
                                 , 1.0f );
            }
        }
    }
}

void
FOdysseyPainterEditorVectorGridToolHUD::Reset( )
{
    MakeGrid( mGridTool->GetEditor()->GetVectorHUDFlags() );
}

void
FOdysseyPainterEditorVectorGridToolHUD::Load()
{
    FText shiftInfoText = LOCTEXT("vector-grid-tool-hud-info-shift", "multi selection" );

    FormatModifierInfo( nullptr, &shiftInfoText, nullptr );
}

void
FOdysseyPainterEditorVectorGridToolHUD::Draw( BLContext* iBLContext )
{
}

void
FOdysseyPainterEditorVectorGridToolHUD::DrawHUD( const FOdysseyHUDElement::FDrawHUDParams& iParams )
{
    mCurrentHUDParams = iParams;

    if (!mBaseTool->GetWorkingCell() || !mBaseTool->GetWorkingCell()->GetScene())
        return;

    FLinearColor fgColor = FLinearColor( FOdysseyVectorHUD::GetForegroundColor() );
    FLinearColor bgColor = FLinearColor( FOdysseyVectorHUD::GetBackgroundColor() );
    FLinearColor hcColor = FLinearColor( FOdysseyVectorHUD::GetHighlightColor() );
    uint64 hudFlags = mGridTool->GetEditor()->GetVectorHUDFlags();

    // Draw default
    // -> nothing in object mode.
    // -> vertices and segments in vertex mode.
    // -> inbetweens in inbetween mode.
    FOdysseyPainterEditorVectorBaseToolHUD::DrawHUD( iParams );

    if( mSelectionBox.rect.GetArea() )
    {
        BLMatrix2D worldMatrix = mSelectionBox.worldMatrix;

        DrawSelectionRectangle( iParams, hcColor );

        for( int i = 0; i < mCellArray.Num(); i++ )
        {
            FVector2D texCoords[4] = { FOdysseyVector::MapPoint( worldMatrix, mCellArray[i].mNode[0]->GetPosition() ),
                                       FOdysseyVector::MapPoint( worldMatrix, mCellArray[i].mNode[1]->GetPosition() ),
                                       FOdysseyVector::MapPoint( worldMatrix, mCellArray[i].mNode[2]->GetPosition() ),
                                       FOdysseyVector::MapPoint( worldMatrix, mCellArray[i].mNode[3]->GetPosition() ) };
            FVector2D hudCoords[4] = { TextureToHUD( texCoords[0].X, texCoords[0].Y )
                                     , TextureToHUD( texCoords[1].X, texCoords[1].Y )
                                     , TextureToHUD( texCoords[2].X, texCoords[2].Y )
                                     , TextureToHUD( texCoords[3].X, texCoords[3].Y ) };

            for( uint32 j = 0; j < 4; j ++ )
            {
                uint32 n = ( j + 1 ) % 4;

                DrawPrimitiveLine( iParams, hudCoords[j], hudCoords[n], fgColor, 1.0f );
            }
        }

        for( int i = 0; i < mNodeArray.Num(); i++ )
        {
            FVector2D texCoords = FOdysseyVector::MapPoint( worldMatrix, mNodeArray[i].GetPosition() );
            FVector2D hudCoords = TextureToHUD( texCoords.X, texCoords.Y );

            DrawPrimitiveHandle( iParams
                               , hudCoords
                               , FOdysseyPainterEditorVectorGridToolHUD::HANDLE_RADIUS
                               , mNodeArray[i].IsSelected() ? hcColor : fgColor
                               , bgColor );
        }
    }

    // invisible plane will get mouse events
    DrawDummyPlane( iParams );

    //DrawModifierInfo( iParams );
}

void
FOdysseyPainterEditorVectorGridToolHUD::Export( TArray<FOdysseyVectorPoint*>& oPointArray )
{
    uint32 count = 0;

    if( mSelectionBox.rect.GetArea() ) // else, mPointCount is undefined
    {
        oPointArray.SetNumZeroed( mPointCount );

        for( uint32 i = 0; i < mGridTool->DivisionsY * mGridTool->DivisionsX; i++ )
        {
            for( int32 j = 0; j < mCellArray[i].mPointArray.Num(); j++ )
            {
                oPointArray[count++] = mCellArray[i].mPointArray[j].mPoint;
            }
        }
    }
}

uint32
FOdysseyPainterEditorVectorGridToolHUD::MapPoint( FOdysseyVectorObject* iObject
                                                , FOdysseyVectorPoint* iPoint
                                                , double iSpaceX
                                                , double iSpaceY )
{
    double paramX = iSpaceX / mSelectionBox.rect.GetSize().X;
    double paramY = iSpaceY / mSelectionBox.rect.GetSize().Y;

    if( ( paramX >= 0.0f ) && ( paramX < 1.0f ) && ( paramY >= 0.0f ) && ( paramY < 1.0f ) )
    {
        uint32 rowid = paramX * mGridTool->DivisionsX;
        uint32 colid = paramY * mGridTool->DivisionsY;
        uint32 offset = ( colid * mGridTool->DivisionsX ) + rowid;
        double s = ( iSpaceX - (double) rowid * mCellSizeX ) / mCellSizeX;
        double t = ( iSpaceY - (double) colid * mCellSizeY ) / mCellSizeY;
        FGridPoint gridPoint = { iObject, iPoint, s, t };

        mCellArray[offset].mPointArray.Add( gridPoint );

        return 1;
    }

    return 0;
}

void
FOdysseyPainterEditorVectorGridToolHUD::Map()
{
    mPointCount = 0;

    TArray<FOdysseyVectorObject*> SelectedTrees;

    mGridTool->GetSelectedTrees( mGridTool->GetWorkingCell(), SelectedTrees );

    FOdysseyVectorObject::Traverse
    ( SelectedTrees
    , FOdysseyVectorObject::ETraversalPolicy::AllChildren
    , [ this ]( FOdysseyVectorObject* object ) -> FOdysseyVectorObject::ETraversalReturnValue
      {
          BLMatrix2D& inverseSpaceMatrix = mSelectionBox.inverseWorldMatrix;

          if( object->HasBaseClass( FOdysseyVectorGroupPaint::StaticClass() ) )
          {
              FOdysseyVectorGroupPaint* paintGroup = static_cast<FOdysseyVectorGroupPaint*>(object);

              mPointCount += MapPaintGroupBuckets( paintGroup, inverseSpaceMatrix );
          }

          if( object->GetClass() == FOdysseyVectorPath::StaticClass() )
          {
              FOdysseyVectorPath* path = static_cast<FOdysseyVectorPath*>(object);

              mPointCount += MapPath( path, inverseSpaceMatrix );
          }

          return FOdysseyVectorObject::ETraversalReturnValue::Continue;
      } );
}

uint32
FOdysseyPainterEditorVectorGridToolHUD::MapPath( FOdysseyVectorPath* iPath
                                               , BLMatrix2D& iInverseGridMatrix )
{
    TArray<FOdysseyVectorVertex*>& vertexList = iPath->GetVertexList();
    TArray<FOdysseyVectorSegment*>& segmentList = iPath->GetSegmentList();
    BLMatrix2D conversionMatrix = iInverseGridMatrix;
    uint32 pointCount = 0;

    conversionMatrix.transform( iPath->GetWorldMatrix() );

    for( FOdysseyVectorVertex* vertex : vertexList )
    {
        BLPoint pt = conversionMatrix.map_point( vertex->GetX(), vertex->GetY() );
        double spaceX = pt.x - mSelectionBox.rect.Min.X;
        double spaceY = pt.y - mSelectionBox.rect.Min.Y;

        pointCount += MapPoint( iPath, vertex, spaceX, spaceY );
    }

    for( FOdysseyVectorSegment* segment : segmentList )
    {
        if( segment->GetClass() == FOdysseyVectorSegmentCubic::StaticClass() )
        {
            FOdysseyVectorSegmentCubic* cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(segment);
            FOdysseyVectorPoint* point[2] = { cubicSegment->GetHandle(0), cubicSegment->GetHandle(1) };

            for( int i = 0; i < 2; i++ )
            {
                BLPoint pt = conversionMatrix.map_point( point[i]->GetX(), point[i]->GetY() );
                double spaceX = pt.x - mSelectionBox.rect.Min.X; // Hi again, Elon :) !
                double spaceY = pt.y - mSelectionBox.rect.Min.Y;

                pointCount += MapPoint( iPath, point[i], spaceX, spaceY );
            }
        }
    }

    return pointCount;
}

uint32
FOdysseyPainterEditorVectorGridToolHUD::MapPaintGroupBuckets( FOdysseyVectorGroupPaint* iPaintGroup
                                                            , BLMatrix2D& iInverseGridMatrix )
{
    TArray<FOdysseyVectorBucket*>& bucketList = iPaintGroup->GetBucketList();
    BLMatrix2D conversionMatrix = iInverseGridMatrix;
    uint32 pointCount = 0;

    conversionMatrix.transform( iPaintGroup->GetWorldMatrix() );

    // map buckets
    for( FOdysseyVectorBucket* bucket : bucketList )
    {
        BLPoint pt = conversionMatrix.map_point( bucket->GetX(), bucket->GetY() );
        double spaceX = pt.x - mSelectionBox.rect.Min.X;
        double spaceY = pt.y - mSelectionBox.rect.Min.Y;

        pointCount += MapPoint( iPaintGroup, bucket, spaceX, spaceY );
    }

    return pointCount;
}

void
FOdysseyPainterEditorVectorGridToolHUD::MakeNodes()
{
    double y = mSelectionBox.rect.Min.Y;

    mNodeArray.Empty();

    mCellSizeX = mSelectionBox.rect.GetSize().X / mGridTool->DivisionsX;
    mCellSizeY = mSelectionBox.rect.GetSize().Y / mGridTool->DivisionsY;

    mNodeCountX = mGridTool->DivisionsX + 1;
    mNodeCountY = mGridTool->DivisionsY + 1;

    mNodeArray.SetNum( mNodeCountX * mNodeCountY );

    for( uint32 i = 0; i < mNodeCountY; i++ )
    {
        double x = mSelectionBox.rect.Min.X;

        for( uint32 j = 0; j < mNodeCountX; j++ )
        {
            uint32 offset = ( i * mNodeCountX ) + j;

            mNodeArray[offset].SetPosition( x, y );

            x += mCellSizeX;
        }
        y += mCellSizeY;
    }
}

void
FOdysseyPainterEditorVectorGridToolHUD::MakeCells()
{
    mCellArray.Empty();

    mCellArray.SetNumZeroed( mGridTool->DivisionsX * mGridTool->DivisionsY );

    for( uint32 i = 0; i < mGridTool->DivisionsY; i++ )
    {
        uint32 n = i + 1;

        for( uint32 j = 0; j < mGridTool->DivisionsX; j++ )
        {
            uint32 k = j + 1;
            uint32 node0idx = ( i * mNodeCountX ) + j;
            uint32 node1idx = ( i * mNodeCountX ) + k;
            uint32 node2idx = ( n * mNodeCountX ) + k;
            uint32 node3idx = ( n * mNodeCountX ) + j;
            uint32 offset = ( i * mGridTool->DivisionsX ) + j;

            mCellArray[offset].mNode[0] = &mNodeArray[node0idx];
            mCellArray[offset].mNode[1] = &mNodeArray[node1idx];
            mCellArray[offset].mNode[2] = &mNodeArray[node2idx];
            mCellArray[offset].mNode[3] = &mNodeArray[node3idx];
        }
    }
}

void
FOdysseyPainterEditorVectorGridToolHUD::MakeGrid( uint64 iHUDFlags )
{
    // Updates the selection box
    UpdateSelectionBox( mGridTool->World, iHUDFlags );

    if( mSelectionBox.rect.GetArea() )
    {
        // Make the box a little bit bigger in order to have coordinates > 0.0f and < 1.0f.
        mSelectionBox.rect = mSelectionBox.rect.ExpandBy( mSelectionBox.rect.GetSize() * 0.01f );

        MakeNodes();
        MakeCells();

        Map();
    }
}

#undef LOCTEXT_NAMESPACE
