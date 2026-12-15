// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include <Brush/OdysseyVectorBrushSegment.h>
#include <OdysseyVectorSegment.h>
#include <OdysseyVectorPath.h>

FOdysseyVectorBrushSegment::~FOdysseyVectorBrushSegment()
{
}

FOdysseyVectorBrushSegment::FOdysseyVectorBrushSegment( FOdysseyVectorSegment* iSegment
                                                      , const FBox2D& iBoundingBox )
{
    BLMatrix2D& worldMatrix = iSegment->GetOwnerAsPath()->GetWorldMatrix();
    std::vector<FOdysseyVectorFraction>& fractionCache = iSegment->GetFractionCache();

    if( fractionCache.size() )
    {
        BLPoint worldFirstPoint = worldMatrix.map_point( fractionCache.front().polygon.point[1].X
                                                      , fractionCache.front().polygon.point[1].Y );
        BLPoint worldLastPoint  = worldMatrix.map_point( fractionCache.front().polygon.point[5].X
                                                      , fractionCache.front().polygon.point[5].Y );

        mBLPath.move_to( ( worldFirstPoint.x - iBoundingBox.Min.X ) / iBoundingBox.GetSize().X
                      , ( worldFirstPoint.y - iBoundingBox.Min.Y ) / iBoundingBox.GetSize().Y );

        for( std::vector<FOdysseyVectorFraction>::iterator it = fractionCache.begin(); it != fractionCache.end(); ++it )
        {
            FOdysseyVectorFraction& fraction = (*it);
            BLPoint worldPoint = worldMatrix.map_point( fraction.polygon.point[2].X
                                                     , fraction.polygon.point[2].Y );

            // convert to coords in the 0.0f - 1.0f range
            mBLPath.line_to( ( worldPoint.x - iBoundingBox.Min.X ) / iBoundingBox.GetSize().X
                          , ( worldPoint.y - iBoundingBox.Min.Y ) / iBoundingBox.GetSize().Y );
        }

        for( std::vector<FOdysseyVectorFraction>::reverse_iterator it = fractionCache.rbegin(); it != fractionCache.rend(); ++it )
        {
            FOdysseyVectorFraction& fraction = (*it);
            BLPoint worldPoint = worldMatrix.map_point( fraction.polygon.point[4].X
                                                     , fraction.polygon.point[4].Y );

            // convert to coords in the 0.0f - 1.0f range
            mBLPath.line_to( ( worldPoint.x - iBoundingBox.Min.X ) / iBoundingBox.GetSize().X
                          , ( worldPoint.y - iBoundingBox.Min.Y ) / iBoundingBox.GetSize().Y );
        }

        mBLPath.line_to( ( worldLastPoint.x - iBoundingBox.Min.X ) / iBoundingBox.GetSize().X
                      , ( worldLastPoint.y - iBoundingBox.Min.Y ) / iBoundingBox.GetSize().Y );

        //mBLPath.close();
    }
}

// this is too slow, we'll have to change our technique by building a BSP tree.
FOdysseyVectorFraction*
FOdysseyVectorBrushSegment::GetSegmentFraction( FOdysseyVectorSegment* iSegment
                                              , double iU )
{
    std::vector<FOdysseyVectorFraction>& fractionCache = iSegment->GetFractionCache();

    for( FOdysseyVectorFraction& fraction : fractionCache )
    {
        if ( ( iU >= fraction.polygon.U[0] ) && ( iU <= fraction.polygon.U[3] ) )
        {
            return &fraction;
        }
    }

    return nullptr;
}

void
FOdysseyVectorBrushSegment::Draw( BLContext* iBLContext
                                , const FBox2D& iInvalidationArea
                                , double iAncestorsOpacity
                                , FOdysseyVectorChain* iChain
                                , uint64 iDrawingFlags )
{
    iChain->IterateSegments( [ this
                             , iBLContext
                                ]( FOdysseyVectorVertex* vertex
                                 , FOdysseyVectorSegment* segment ) -> bool
        {
            std::vector<FOdysseyVectorFraction>& fractionCache = segment->GetFractionCache();
            const BLPoint* vertexData = mBLPath.vertex_data();
            BLPath brushPath;

            //iBLContext->set_stroke_width( 3.0f );
            iBLContext->set_fill_style( BLRgba32( 0, 0, 0, 255 ) );
            iBLContext->set_fill_rule( BL_FILL_RULE_EVEN_ODD );

            if( fractionCache.size() )
            {
                for( int i = 0; i < mBLPath.size(); i++ )
                {
                    FOdysseyVectorFraction* fraction = GetSegmentFraction( segment
                                                                         , vertexData[i].x );
                    FVector2D* polyPoint = fraction->polygon.point;
                    double difu = ( fraction->polygon.U[3] - fraction->polygon.U[0] );
                    double u = difu ? ( vertexData[i].x - fraction->polygon.U[0] ) / difu : 0.0f;
                    double x, y;
                    FVector2D p03 = ( polyPoint[0] + ( ( polyPoint[3] - polyPoint[0] ) * u ) );
                    FVector2D p12 = ( polyPoint[1] + ( ( polyPoint[2] - polyPoint[1] ) * u ) );
                    FVector2D p54 = ( polyPoint[5] + ( ( polyPoint[4] - polyPoint[5] ) * u ) );

                    {
                        double v = 1.0f - vertexData[i].y;

                        x = p12.X + ( p54.X - p12.X ) * v;
                        y = p12.Y + ( p54.Y - p12.Y ) * v;
                    }

/*
                    if ( vertexData[i].y < 0.5f )
                    {
                        double v = vertexData[i].y / 0.5f;

                        x = p12.X + ( p03.X - p12.X ) * v;
                        y = p12.Y + ( p03.Y - p12.Y ) * v;
                    }
                    else
                    {
                        double v = 0.5f + ( vertexData[i].y / 0.5f );

                        x = p03.X + ( p54.X - p03.X ) * v;
                        y = p03.Y + ( p54.Y - p03.Y ) * v;
                    }
*/

                    // if this is the first point it will equal a move_to command.
                    if( i == 0 ) brushPath.move_to( x, y );
                    else         brushPath.line_to( x, y );


                }

                //brushPath.close();
            }

  //brushPath.move_to(26, 31);
  //brushPath.line_to(642, 132);
  //brushPath.line_to(882, 404);

            iBLContext->fill_path( brushPath );

            return false; // continue
        } );
}
