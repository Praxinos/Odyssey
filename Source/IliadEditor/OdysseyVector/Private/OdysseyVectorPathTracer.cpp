// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorPathTracer.h"
#include "OdysseyVectorSegmentCubic.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorLayer.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVector.h"

FOdysseyVectorPathTracer::~FOdysseyVectorPathTracer()
{
}

FOdysseyVectorPathTracer::FOdysseyVectorPathTracer()
    : DotLimit ( 0.0 ) // 90 deg
    //, DotLimit ( 0.7071f ) // cos 45deg
    , SampleDistance( 3.0f )
    , TracingWidth( 6.0f )
    , bRecordPressureProfile( true )
    , CubicPath( nullptr )
{
    PointBuffer.Reserve(100);
    RecordBuffer.Reserve(100);
    EdgeBuffer.Reserve(100);
}

void
FOdysseyVectorPathTracer::SetTracingWidth( double InTracingWidth )
{
    TracingWidth = InTracingWidth;
}

void
FOdysseyVectorPathTracer::SetRecordPressureProfile( bool bInRecordPressureProfile )
{
    bRecordPressureProfile = bInRecordPressureProfile;
}

void
FOdysseyVectorPathTracer::SetDotLimit( double InDotLimit )
{
    DotLimit = InDotLimit;
}

void
FOdysseyVectorPathTracer::Init( FOdysseyVectorGroupPaint* Scene )
{
    Reset();
}

void
FOdysseyVectorPathTracer::Reset()
{
    BestBezier.bInited = false;
    PointBuffer.Empty();
    RecordBuffer.Empty();
    EdgeBuffer.Empty();
    CubicPath = nullptr;
}

FOdysseyVectorSegment*
FOdysseyVectorPathTracer::Flush( FOdysseyVectorVertex* EndVertex )
{
    // the live segment is the last one added to the path
    FOdysseyVectorSegmentCubic* CurrentCubicSegment = static_cast<FOdysseyVectorSegmentCubic*>( CubicPath->GetSegmentList().Last() );
    FOdysseyVectorVertex* Vertex0 = CurrentCubicSegment->GetVertex( 0 );
    FOdysseyVectorVertex* Vertex1 = CurrentCubicSegment->GetVertex( 1 );
    FOdysseyVectorSegment* CommittedSegment = nullptr;

    // a segment that would loop on its own starting vertex is forbidden
    if( EdgeBuffer.Num() && ( EndVertex != Vertex0 ) )
    {
        FVector2D CandidateBezier[4];

        // the last bezier is fitted on all the remaining edges, fitting or not:
        // BestBezier may be stale (not computed since the last commit) or one record behind
        TestBezier( Vertex0->GetOtherSegment( CurrentCubicSegment ), Vertex0, CandidateBezier );

        memcpy( BestBezier.Points, CandidateBezier, sizeof( CandidateBezier ) );
        // CandidateBezier only holds positions: the records it is fitted on, whose radius
        // CommitBestBezier reads, must be updated as well
        BestBezier.FirstRecordIndex = 0;
        BestBezier.LastRecordIndex = RecordBuffer.Num() - 1;

        if( EndVertex )
        {
            // stitched at mouse up: the bezier ends on the targeted vertex, which keeps its position and radius.
            // The live segment's handle 1 is attached to Vertex1: a new segment replaces the live one
            FVector2D LocalHandle0 = GetLocalPosition( BestBezier.Points[1] );
            FVector2D LocalHandle1 = GetLocalPosition( BestBezier.Points[2] );
            FOdysseyVectorSegmentCubic* StitchedSegment = new FOdysseyVectorSegmentCubic( CubicPath
                                                                                        , Vertex0
                                                                                        , LocalHandle0.X
                                                                                        , LocalHandle0.Y
                                                                                        , LocalHandle1.X
                                                                                        , LocalHandle1.Y
                                                                                        , EndVertex
                                                                                        , true );

            ExportPressureProfile( StitchedSegment );

            CubicPath->RemoveSegment( CurrentCubicSegment );
            CubicPath->RemoveVertex( Vertex1 );
            CubicPath->AddSegment( StitchedSegment );

            delete CurrentCubicSegment;
            delete Vertex1;

            CommittedSegment = StitchedSegment;
        }
        else
        {
            CommitBestBezier( CurrentCubicSegment );

            // relocate the last vertex at the last entry
            Vertex1->SetPosition( GetLocalPosition( PointBuffer.Last().Position ) );
            // the stroke ends here: a stroke resumed from this vertex is free to leave it in any direction
            Vertex1->DisableHandleAlignment();

            CommittedSegment = CurrentCubicSegment;
        }
    }
    else
    {
        // a click without drag, or a loop on the starting vertex: remove the zero length segment
        // and its vertex created at mouse down, the tool then removes a path left with a single vertex
        CubicPath->RemoveSegment( CurrentCubicSegment );
        CubicPath->RemoveVertex( Vertex1 );

        delete CurrentCubicSegment;
        delete Vertex1;
    }

    Reset();

    return CommittedSegment;
}

TArray<FOdysseyVectorPathTracer::FTracerPoint>&
FOdysseyVectorPathTracer::GetPointBuffer()
{
    return PointBuffer;
}

TArray<FOdysseyVectorPathTracer::FTracerRecord>&
FOdysseyVectorPathTracer::GetRecordBuffer()
{
    return RecordBuffer;
}

TArray<FOdysseyVectorPathTracer::FTracerEdge>&
FOdysseyVectorPathTracer::GetEdgeBuffer()
{
    return EdgeBuffer;
}

double
FOdysseyVectorPathTracer::GetEdgeChainLength()
{
    double Length = 0.0f;

    for( int32 i = 0; i < EdgeBuffer.Num(); i++ )
    {
        Length += EdgeBuffer[i].Length;
    }

    return Length;
}

/* AdjustBezier()
 *
 * The candidate cubic is built from the entry and exit vectors, with handles at 0.33 the edge chain length.
 * If it bulges more than the traced edges, we shorten both handles by the same ratio.
 *
 *                 M        M = middle of the candidate cubic, B(0.5)
 *                 |
 *        S .      | E      S = point at half the edge chain length
 *           \     |        E = M - C
 *   A ------------C------------ B     C = middle of the chord [A,B]
 *
 * Scaling both handles by Ratio moves M along E : M becomes C + E * Ratio.
 * Ratio is the projection of S - C on E, divided by the length of E : ( S - C ).E / |E|^2
 * (1 when S = M, 0 when S = C). The projection keeps only the part of S - C that runs along E.
 * Ratio is clamped to [0,1] : handles are only shortened, never lengthened.
 *
 * Projection-based adjustment suggested by Claude Opus 5.5 (Anthropic).
 */

FVector2D
FOdysseyVectorPathTracer::GetSamplePointAtParameter( double EdgeChainLength, double At )
{
    double CumulEdgeLength = 0.0f;
    double Ti, Tf = 0.0f;
    FVector2D SamplePoint = FVector2D::ZeroVector;

    for( int32 i = 0; i < EdgeBuffer.Num(); i++ )
    {
        CumulEdgeLength += EdgeBuffer[i].Length;

        Ti = Tf;
        Tf = CumulEdgeLength / EdgeChainLength;

        if( ( At >= Ti ) && ( At <= Tf ) )
        {
            // At is relative to the whole chain, T must be relative to this edge
            double T = ( Tf > Ti ) ? ( At - Ti ) / ( Tf - Ti ) : 0.0;

            SamplePoint = EdgeBuffer[i].P0.Position + ( EdgeBuffer[i].P1.Position - EdgeBuffer[i].P0.Position ) * T;

            break;
        }
    }

    return SamplePoint;
}

void
FOdysseyVectorPathTracer::AdjustBezier( FVector2D Bezier[4], double EdgeChainLength )
{
    FVector2D ExpectedPoint = ::ULIS::CubicBezierPointAtParameter( Bezier[0]
                                                                 , Bezier[1]
                                                                 , Bezier[2]
                                                                 , Bezier[3]
                                                                 , 0.5f );
    FVector2D SampledPoint = GetSamplePointAtParameter( EdgeChainLength, 0.5f );
    FVector2D ChordMiddle = ( Bezier[0] + Bezier[3] ) * 0.5;
    FVector2D ExpectedOffset = ExpectedPoint - ChordMiddle;
    double ExpectedOffsetSquaredLength = ExpectedOffset.SquaredLength();

    // a straight candidate has no offset to scale
    if( ExpectedOffsetSquaredLength > 0.0 )
    {
        double Ratio = ( SampledPoint - ChordMiddle ).Dot( ExpectedOffset ) / ExpectedOffsetSquaredLength;

        Ratio = ::FMath::Clamp( Ratio, 0.0, 1.0 );

        Bezier[1] = Bezier[0] + ( Bezier[1] - Bezier[0] ) * Ratio;
        Bezier[2] = Bezier[3] + ( Bezier[2] - Bezier[3] ) * Ratio;
    }
}

bool
FOdysseyVectorPathTracer::TestBezier( FOdysseyVectorSegment* PreviousSegment
                                    , FOdysseyVectorVertex* FirstVertex
                                    , FVector2D OutBezier[4] )
{
    FTracerEdge& FirstEdge = EdgeBuffer[0];
    FTracerEdge& LastEdge = EdgeBuffer.Last();
    FVector2D& FirstRecordPosition = FirstEdge.P0.Position;
    FVector2D& LastRecordPosition = LastEdge.P1.Position;
    double EdgeChainLength = GetEdgeChainLength();
    FVector2D FirstEdgeDirection = FirstEdge.Vector;
    FVector2D FirstEdgeVector = FVector2D::ZeroVector;
    FVector2D LastEdgeVector = LastEdge.Vector * EdgeChainLength * 0.33f;

    // a smooth vertex continues the previous segment: the new bezier leaves it along the previous segment's tangent.
    // The segment is in local coordinates, the tracer in world coordinates
    if( PreviousSegment && FirstVertex->IsHandleAligned() )
    {
        FVector2D LocalDirection = - PreviousSegment->GetVectorFromVertex( FirstVertex, true );
        BLPoint WorldDirection = CubicPath->GetWorldMatrix().map_vector( LocalDirection.X, LocalDirection.Y );

        FirstEdgeDirection = FVector2D( WorldDirection.x, WorldDirection.y ).GetSafeNormal();
    }

    FirstEdgeVector = FirstEdgeDirection * EdgeChainLength * 0.33f;

    OutBezier[0] = FirstRecordPosition;
    OutBezier[1] = FirstRecordPosition + FirstEdgeVector;
    OutBezier[2] = LastRecordPosition - LastEdgeVector;
    OutBezier[3] = LastRecordPosition;

    AdjustBezier( OutBezier, EdgeChainLength );

    return TestBezierSamples( OutBezier, 5 );
}

bool
FOdysseyVectorPathTracer::TestBezierSamples( FVector2D Bezier[4]
                                           , uint32 Samples )
{
    float SampleStep = 1.0f / ( Samples + 1 );
    double Tolerance = TracingWidth * 0.5f;

    for( uint32 i = 0; i < Samples; i++ )
    {
        // take sample point to check how far it is from the edges
        FVector2D SampleAt = ::ULIS::CubicBezierPointAtParameter( Bezier[0]
                                                                , Bezier[1]
                                                                , Bezier[2]
                                                                , Bezier[3]
                                                                , SampleStep * ( i + 1 ) );
        double MinDistance = DBL_MAX;

        for( FTracerEdge& Edge : EdgeBuffer )
        {
            double Dist;

            FOdysseyVector::DistanceToSegmentConstrained( SampleAt, Edge.P0.Position, Edge.P1.Position, Dist );

            if( Dist < MinDistance )
            {
                MinDistance = Dist;
            }
        }

        // one sample too far from the traced edges is enough to reject the bezier
        if( MinDistance > Tolerance )
        {
            return false;
        }
    }

    return true;
}

FOdysseyVectorPathTracer::FTracerBezier&
FOdysseyVectorPathTracer::GetBestBezier()
{
    return BestBezier;
}

FVector2D
FOdysseyVectorPathTracer::GetLocalPosition( const FVector2D& Position )
{
    BLPoint LocalPoint = CubicPath->GetInverseWorldMatrix().map_point( Position.X, Position.Y );

    return FVector2D( LocalPoint.x, LocalPoint.y );
}

double
FOdysseyVectorPathTracer::GetLocalRadius( double Radius )
{
    BLPoint LocalVector = CubicPath->GetInverseWorldMatrix().map_vector( Radius * 0.7071f, Radius * 0.7071f );

    return FVector2D( LocalVector.x, LocalVector.y ).Length();
}

FOdysseyVectorVertex*
FOdysseyVectorPathTracer::CommitVertex( const FTracerRecord& CommitRecord )
{
    FVector2D LocalPosition = GetLocalPosition( CommitRecord.Position );
    FOdysseyVectorVertex* NewVertex = new FOdysseyVectorVertex( LocalPosition.X
                                                              , LocalPosition.Y
                                                              , GetLocalRadius( CommitRecord.Radius ) );

    CubicPath->AddVertex( NewVertex );

    return NewVertex;
}

void
FOdysseyVectorPathTracer::ExportBestBezier( FOdysseyVectorSegmentCubic* CubicSegment )
{
    FVector2D LocalPoints[4] = { GetLocalPosition( BestBezier.Points[0] )
                               , GetLocalPosition( BestBezier.Points[1] )
                               , GetLocalPosition( BestBezier.Points[2] )
                               , GetLocalPosition( BestBezier.Points[3] ) };

    CubicSegment->GetVertex(0)->SetPosition( LocalPoints[0] );
    CubicSegment->GetHandle( 0 )->SetPosition( LocalPoints[1] );
    CubicSegment->GetHandle( 1 )->SetPosition( LocalPoints[2] );
    CubicSegment->GetVertex(1)->SetPosition( LocalPoints[3] );
}

void
FOdysseyVectorPathTracer::ExportPressureProfile( FOdysseyVectorSegment* Segment )
{
    int32 FirstRecordIndex = BestBezier.FirstRecordIndex;
    int32 LastRecordIndex = BestBezier.LastRecordIndex;
    TArray<float> PressureProfile;

    // the first and last records are the vertices' ones: the profile holds the records in between.
    // Without recording, the profile stays empty: the radius is linear between the vertices
    if( bRecordPressureProfile )
    {
        PressureProfile.Reserve( FMath::Max( LastRecordIndex - FirstRecordIndex - 1, 0 ) );

        for( int32 i = FirstRecordIndex + 1; i < LastRecordIndex; i++ )
        {
            PressureProfile.Add( (float) GetLocalRadius( RecordBuffer[i].Radius ) );
        }
    }

    Segment->SetPressureProfile( PressureProfile );
}

void
FOdysseyVectorPathTracer::CommitBestBezier( FOdysseyVectorSegmentCubic* CubicSegment )
{
    ExportBestBezier( CubicSegment );

    // the ending vertex was created at the start of the segment, its radius must match where it ends
    CubicSegment->GetVertex(1)->SetRadius( GetLocalRadius( RecordBuffer[BestBezier.LastRecordIndex].Radius ) );

    ExportPressureProfile( CubicSegment );

    // very important. there is no best bezier anymore.
    BestBezier.bInited = false;

    CubicSegment->SetAutoFractioned( true );
}

FOdysseyVectorSegmentCubic*
FOdysseyVectorPathTracer::CreateCubicSegment( FOdysseyVectorVertex* StartingVertex
                                            , FOdysseyVectorVertex* EndingVertex )
{
    FVector2D StartingPosition = StartingVertex->GetPosition();
    FVector2D EndingPosition = EndingVertex->GetPosition();
    FOdysseyVectorSegmentCubic* NewCubicSegment = new FOdysseyVectorSegmentCubic( CubicPath
                                                                                , StartingVertex
                                                                                , StartingPosition.X
                                                                                , StartingPosition.Y
                                                                                , EndingPosition.X
                                                                                , EndingPosition.Y
                                                                                , EndingVertex
                                                                                , true );

    CubicPath->AddSegment( NewCubicSegment );

    NewCubicSegment->SetAutoFractioned( false );

    // a live segment always has fractions: the joints and the rendering read them
    NewCubicSegment->SetFractions( { StartingPosition, EndingPosition }
                                 , { StartingVertex->GetRadius(), EndingVertex->GetRadius() } );

    return NewCubicSegment;
}

FOdysseyVectorSegmentCubic*
FOdysseyVectorPathTracer::Trace( FOdysseyVectorVertex* StartingVertex
                               , FOdysseyVectorSegmentCubic* CurrentCubicSegment
                               , const FVector2D& Position
                               , double Radius )
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyVectorPathTracer::Trace);
    int32 Indexn = PointBuffer.Num();

    PointBuffer.Emplace( Position, Radius );

    if( CurrentCubicSegment == nullptr )
    {
        CurrentCubicSegment = CreateCubicSegment( StartingVertex, CommitVertex( PointBuffer[0] ) );
    }

    if( Indexn == 0 )
    {
        RecordBuffer.Emplace( Position, Radius );
    }
    else
    {
        // a copy: the Emplace() calls below may reallocate RecordBuffer
        FTracerRecord PreviousRecord = RecordBuffer.Last();
        FOdysseyVectorVertex* EndingVertex = CurrentCubicSegment->GetVertex( 1 );

        // A record is a point that is separated from the previous record by at least SampleDistance
        if( ( Position - PreviousRecord.Position ).Length() > SampleDistance )
        {
            if( EdgeBuffer.Num() )
            {
                FVector2D CandidateBezier[4];
                // the candidate is fitted on the edges so far, up to PreviousRecord
                bool bBezierFits = TestBezier( StartingVertex->GetOtherSegment( CurrentCubicSegment )
                                             , StartingVertex
                                             , CandidateBezier );
                FVector2D NewEdgeVector = ( Position - PreviousRecord.Position ).GetSafeNormal();
                // detect if smooth or not
                bool bPreviousRecordSmooth = EdgeBuffer.Last().Vector.Dot( NewEdgeVector ) > DotLimit;

                // the first bezier fits no matter what,
                // and a corner must end the bezier, fitting or not
                if( ( BestBezier.bInited == false ) || ( bPreviousRecordSmooth == false ) )
                {
                    bBezierFits = true;
                }

                if( bBezierFits )
                {
                    BestBezier.bInited = true;

                    // the fit runs from the first record to PreviousRecord, the last record so far
                    BestBezier.FirstRecordIndex = 0;
                    BestBezier.LastRecordIndex = RecordBuffer.Num() - 1;

                    memcpy( BestBezier.Points, CandidateBezier, sizeof( CandidateBezier ) );

                    // the live handles follow the fit, so that the tangents of the live segment are right
                    CurrentCubicSegment->GetHandle( 0 )->SetPosition( GetLocalPosition( CandidateBezier[1] ) );
                    CurrentCubicSegment->GetHandle( 1 )->SetPosition( GetLocalPosition( CandidateBezier[2] ) );
                }

                if( bPreviousRecordSmooth )
                {
                    EndingVertex->EnableHandleAlignment( FOdysseyVectorVertex::EHandleAlignmentPolicy::None );
                }
                else
                {
                    EndingVertex->DisableHandleAlignment();
                }

                RecordBuffer.Emplace( Position, Radius );
                EdgeBuffer.Emplace( PreviousRecord, RecordBuffer.Last() );

                // if the angle between the last 2 edges has passed a certain limit, commit the segment no matter what
                if( ( bPreviousRecordSmooth == false )
                // if the angle is smooth BUT the bezier does not fit anymore, commit the segment as well
                 || ( bBezierFits == false ) )
                {
                    FTracerRecord NewRecord = RecordBuffer.Last();
                    FTracerEdge NewEdge = EdgeBuffer.Last();
                    FTracerRecord BestBezierLastRecord = RecordBuffer[BestBezier.LastRecordIndex];

                    CommitBestBezier( CurrentCubicSegment );

                    // start a new bezier
                    CurrentCubicSegment = CreateCubicSegment( EndingVertex, CommitVertex( NewRecord ) );

                    PointBuffer.Empty();
                    RecordBuffer.Empty();
                    EdgeBuffer.Empty();

                    // repopulate buffers from the end of the committed bezier, so that the shared vertex
                    // stays where the bezier was fitted and the next bezier starts on it.
                    // When it did not fit, the best bezier ends one record before PreviousRecord.
                    if( bBezierFits == false )
                    {
                        PointBuffer.Add( BestBezierLastRecord );
                        RecordBuffer.Add( BestBezierLastRecord );

                        EdgeBuffer.Emplace( BestBezierLastRecord, PreviousRecord );
                    }

                    PointBuffer.Add( PreviousRecord );
                    RecordBuffer.Add( PreviousRecord );

                    PointBuffer.Add( NewRecord );
                    RecordBuffer.Add( NewRecord );

                    EdgeBuffer.Add( NewEdge );
                }
            }
            else
            {
                RecordBuffer.Emplace( Position, Radius );
                EdgeBuffer.Emplace( PreviousRecord, RecordBuffer.Last() );
            }
        }
    }

    // the live segment shows the records traced since the last commit
    if( RecordBuffer.Num() >= 2 )
    {
        TArray<FVector2D> FractionPoints;
        TArray<double> FractionRadii;

        FractionPoints.Reserve( RecordBuffer.Num() );
        FractionRadii.Reserve( RecordBuffer.Num() );

        for( const FTracerRecord& Record : RecordBuffer )
        {
            FractionPoints.Add( GetLocalPosition( Record.Position ) );
            FractionRadii.Add( GetLocalRadius( Record.Radius ) );
        }

        CurrentCubicSegment->SetFractions( FractionPoints, FractionRadii );
    }

    return CurrentCubicSegment;
}

void
FOdysseyVectorPathTracer::AttachPath( FOdysseyVectorPath* InCubicPath )
{
    CubicPath = InCubicPath;
}

FOdysseyVectorPath*
FOdysseyVectorPathTracer::GetPath()
{
    return CubicPath;
}
