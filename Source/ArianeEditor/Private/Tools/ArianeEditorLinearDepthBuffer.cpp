// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// Ariane Editor headers
#include "ArianeEditorLinearDepthBuffer.h"
// Ariane headers
#include "ArianeObject.h"
#include "ArianeSegment.h"
// Unreal headers
#include "SceneView.h"

void
FArianeEditorLinearDepthBuffer::Build( FSceneView* View
                                     , const FIntRect& InRect
                                     , const TArray<FArianeSegment*>& InSegments )
{
    const FVector ViewOrigin = FVector( View->ViewMatrices.GetViewOrigin() );
    const FVector ViewDirection = View->GetViewDirection();

    Rect = InRect;
    bPerspective = View->IsPerspectiveProjection();
    // max depth: no segment under the pixel
    Depths.Init( TNumericLimits<float>::Max(), Rect.Area() );
    HLines.Init( FDepthHLine(), Rect.Height() );

    for( FArianeSegment* Segment : InSegments )
    {
        const FTransform& OwnerTransform = Segment->GetOwner()->GetTransform();
        const TArray<FDynamicMeshVertex>& Vertices = Segment->GetModelVertexCache();
        const TArray<uint32>& Indices = Segment->GetIndexCache();

        for( int32 i = 0; i < Indices.Num(); i += 3 )
        {
            FIntPoint Pixel[3];
            double Value[3];
            bool bInFront = true;

            for( int32 j = 0; ( j < 3 ) && bInFront; j++ )
            {
                FVector WorldPosition = OwnerTransform.TransformPosition( FVector( Vertices[ Indices[i + j] ].Position ) );
                double Depth = FVector::DotProduct( WorldPosition - ViewOrigin, ViewDirection );
                FVector2D ScreenPosition;

                // no near plane clipping: WorldToPixel fails behind the camera and the whole triangle is skipped
                bInFront = View->WorldToPixel( WorldPosition, ScreenPosition );

                Pixel[j] = FIntPoint( FMath::FloorToInt32( ScreenPosition.X ), FMath::FloorToInt32( ScreenPosition.Y ) );
                // in perspective 1/z is linear on screen, z is not. In orthographic z is
                Value[j] = bPerspective ? ( 1.0 / Depth ) : Depth;
            }

            if( bInFront == false )
            {
                continue;
            }

            const int32 MinX = FMath::Min3( Pixel[0].X, Pixel[1].X, Pixel[2].X );
            const int32 MaxX = FMath::Max3( Pixel[0].X, Pixel[1].X, Pixel[2].X );
            const int32 MinY = FMath::Min3( Pixel[0].Y, Pixel[1].Y, Pixel[2].Y );
            const int32 MaxY = FMath::Max3( Pixel[0].Y, Pixel[1].Y, Pixel[2].Y );

            // outside the buffer: not even traced
            if( ( MaxX < Rect.Min.X ) || ( MinX >= Rect.Max.X ) || ( MaxY < Rect.Min.Y ) || ( MinY >= Rect.Max.Y ) )
            {
                continue;
            }

            TraceEdge( Pixel[0], Value[0], Pixel[1], Value[1] );
            TraceEdge( Pixel[1], Value[1], Pixel[2], Value[2] );
            TraceEdge( Pixel[2], Value[2], Pixel[0], Value[0] );

            TraceHLines( FMath::Max( MinY, Rect.Min.Y ), FMath::Min( MaxY, Rect.Max.Y - 1 ) );
        }
    }
}

bool
FArianeEditorLinearDepthBuffer::GetDepth( const FVector2D& ScreenPosition
                                        , double& OutDepth ) const
{
    const FIntPoint Pixel( FMath::FloorToInt32( ScreenPosition.X ), FMath::FloorToInt32( ScreenPosition.Y ) );

    // the position can be outside the buffer, outside the viewport for instance
    if( Rect.Contains( Pixel ) == false )
    {
        return false;
    }

    OutDepth = Depths[ ( ( Pixel.Y - Rect.Min.Y ) * Rect.Width() ) + ( Pixel.X - Rect.Min.X ) ];

    return OutDepth < TNumericLimits<float>::Max();
}

// defined before TraceEdge so that the compiler sees its body where it is called
FORCEINLINE void
FArianeEditorLinearDepthBuffer::AddToHLine( int32 X, int32 Y, double Value )
{
    // rows outside the buffer are not needed. Columns outside are kept: the horizontal line ends
    // must be the real ones for the interpolation, the line is clipped when traced
    if( ( Y >= Rect.Min.Y ) && ( Y < Rect.Max.Y ) )
    {
        FDepthHLine& HLine = HLines[Y - Rect.Min.Y];

        if( X < HLine.X0 )
        {
            HLine.X0 = X;
            HLine.Value0 = Value;
        }

        if( X > HLine.X1 )
        {
            HLine.X1 = X;
            HLine.Value1 = Value;
        }
    }
}

void
FArianeEditorLinearDepthBuffer::TraceEdge( const FIntPoint& From
                                         , double FromValue
                                         , const FIntPoint& To
                                         , double ToValue )
{
    const int32 DX = FMath::Abs( To.X - From.X );
    const int32 DY = FMath::Abs( To.Y - From.Y );
    const int32 StepX = ( To.X > From.X ) ? 1 : -1;
    const int32 StepY = ( To.Y > From.Y ) ? 1 : -1;
    const int32 StepCount = FMath::Max( DX, DY );
    const double ValueStep = StepCount ? ( ( ToValue - FromValue ) / StepCount ) : 0.0;
    int32 X = From.X;
    int32 Y = From.Y;
    double Value = FromValue;
    int32 Cumul = 0;

    // one step per pixel along the major axis, as in FOdysseyVectorEngine::TraceLine
    for( int32 Step = 0; Step <= StepCount; Step++ )
    {
        AddToHLine( X, Y, Value );

        Value += ValueStep;

        if( DX > DY )
        {
            X += StepX;
            Cumul += DY;

            if( Cumul >= DX )
            {
                Cumul -= DX;
                Y += StepY;
            }
        }
        else
        {
            Y += StepY;
            Cumul += DX;

            if( Cumul >= DY )
            {
                Cumul -= DY;
                X += StepX;
            }
        }
    }
}

void
FArianeEditorLinearDepthBuffer::TraceHLines( int32 FromY, int32 ToY )
{
    for( int32 Y = FromY; Y <= ToY; Y++ )
    {
        FDepthHLine& HLine = HLines[Y - Rect.Min.Y];

        // a row of the bounding box may have no horizontal line (an edge end outside the buffer)
        if( HLine.X0 <= HLine.X1 )
        {
            const double ValueStep = ( HLine.X1 > HLine.X0 ) ? ( ( HLine.Value1 - HLine.Value0 ) / ( HLine.X1 - HLine.X0 ) ) : 0.0;
            const int32 FromX = FMath::Max( HLine.X0, Rect.Min.X );
            const int32 ToX = FMath::Min( HLine.X1, Rect.Max.X - 1 );
            float* DepthRow = &Depths[ ( Y - Rect.Min.Y ) * Rect.Width() ];
            double Value = HLine.Value0 + ( ValueStep * ( FromX - HLine.X0 ) );

            for( int32 X = FromX; X <= ToX; X++ )
            {
                double Depth = bPerspective ? ( 1.0 / Value ) : Value;

                DepthRow[X - Rect.Min.X] = FMath::Min( DepthRow[X - Rect.Min.X], (float) Depth );

                Value += ValueStep;
            }
        }

        // ready for the next triangle
        HLine = FDepthHLine();
    }
}
