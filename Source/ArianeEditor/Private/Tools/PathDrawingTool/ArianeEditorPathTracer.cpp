// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// Ariane Editor Headers
#include "PathDrawingTool/ArianeEditorPathTracer.h"
// Unreal headers
#include "SceneView.h"
// Ariane Headers
#include "ArianeCore.h"
#include "ArianePath.h"
#include "ArianeVertex.h"
#include "ArianeSegment.h"
#include "ArianeSegmentCubic.h"
// Odyssey Headers
#include <OdysseyVector.h>

// Cubic Bezier functions
#include <ULIS>

FArianeEditorPathTracer::~FArianeEditorPathTracer()
{
}

FArianeEditorPathTracer::FArianeEditorPathTracer()
    : DotLimit ( 0.0 ) // 90 deg
    //, mDotLimit ( 0.7071f ) // cos 45deg
    , SampleDistance( 3.0f )
    , TracingWidth( 6.0f )
    , bRecordPressureProfile( true )
    , CubicPath(nullptr)
{
    PointBuffer.Reserve(100);
    RecordBuffer.Reserve(100);
    EdgeBuffer.Reserve(100);
}

void
FArianeEditorPathTracer::SetTracingWidth( double InTracingWidth )
{
    TracingWidth = InTracingWidth;
}

void
FArianeEditorPathTracer::SetRecordPressureProfile( bool bInRecordPressureProfile )
{
    bRecordPressureProfile = bInRecordPressureProfile;
}

void
FArianeEditorPathTracer::SetDotLimit( double InDotLimit )
{
    DotLimit = InDotLimit;
}

void
FArianeEditorPathTracer::Init()
{
    Reset();
}

void
FArianeEditorPathTracer::Reset()
{
    BestBezier.bInited = false;
    PointBuffer.Empty();
    RecordBuffer.Empty();
    EdgeBuffer.Empty();
    CubicPath = nullptr;
}

TArray<FArianeEditorPathTracer::FTracerPoint>&
FArianeEditorPathTracer::GetPointBuffer()
{
    return PointBuffer;
}

TArray<FArianeEditorPathTracer::FTracerRecord>&
FArianeEditorPathTracer::GetRecordBuffer()
{
    return RecordBuffer;
}

TArray<FArianeEditorPathTracer::FTracerEdge>&
FArianeEditorPathTracer::GetEdgeBuffer()
{
    return EdgeBuffer;
}

double
FArianeEditorPathTracer::GetEdgeChainLength( FTracerEdge* FirstEdge, FTracerEdge* LastEdge )
{
    double Length = 0.0f;

    for( int i = 0; i < EdgeBuffer.Num(); i++ )
    {
        FTracerEdge* CurrentEdge = &EdgeBuffer[i];

        // Pointer arithmetic
        if( ( CurrentEdge >= FirstEdge ) && ( CurrentEdge <= LastEdge ) )
        {
            Length += EdgeBuffer[i].LocalLength;
        }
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

FVector
FArianeEditorPathTracer::GetSamplePointAtParameter( double iEdgeChainLength, double iAt )
{
    double cumulEdgeLength = 0.0f;
    double ti, tf = 0.0f;
    FVector samplePoint;

    for( int i = 0; i < EdgeBuffer.Num(); i++ )
    {
        cumulEdgeLength += EdgeBuffer[i].LocalLength;

        ti = tf;
        tf = cumulEdgeLength / iEdgeChainLength;

        if( ( iAt >= ti ) && ( iAt <= tf ) )
        {
            // iAt is relative to the whole chain, t must be relative to this edge
            double t = ( tf > ti ) ? ( iAt - ti ) / ( tf - ti ) : 0.0;

            samplePoint = EdgeBuffer[i].P0.LocalPosition + ( EdgeBuffer[i].P1.LocalPosition - EdgeBuffer[i].P0.LocalPosition ) * t;

            break;
        }
    }

    return samplePoint;
}

void
FArianeEditorPathTracer::AdjustBezier( FVector Bezier[4], double EdgeChainLength )
{
    FVector ExpectedPoint = ::ULIS::CubicBezierPointAtParameter( Bezier[0]
                                                               , Bezier[1]
                                                               , Bezier[2]
                                                               , Bezier[3]
                                                               , 0.5f );
    FVector SampledPoint = GetSamplePointAtParameter( EdgeChainLength, 0.5f );
    FVector ChordMiddle = ( Bezier[0] + Bezier[3] ) * 0.5;
    FVector ExpectedOffset = ExpectedPoint - ChordMiddle;
    double ExpectedOffsetSquaredLength = ExpectedOffset.SquaredLength();

    // a straight candidate has no offset to scale
    if( ExpectedOffsetSquaredLength > 0.0 )
    {
        double Ratio = ( SampledPoint - ChordMiddle ).Dot( ExpectedOffset ) / ExpectedOffsetSquaredLength;

        Ratio = FMath::Clamp( Ratio, 0.0, 1.0 );

        Bezier[1] = Bezier[0] + ( Bezier[1] - Bezier[0] ) * Ratio;
        Bezier[2] = Bezier[3] + ( Bezier[2] - Bezier[3] ) * Ratio;
    }
}

bool
FArianeEditorPathTracer::TestBezier( FSceneView* View
                                   , FArianeSegment* PreviousSegment
                                   , FArianeVertex* FirstVertex
                                   , FTracerEdge* FirstEdge
                                   , FTracerEdge* LastEdge
                                   , FVector OutBezier[4] )
{
    FVector& FirstRecordLocalPosition = FirstEdge->P0.LocalPosition;
    FVector& LastRecordLocalPosition = LastEdge->P1.LocalPosition;
    double EdgeChainLength = GetEdgeChainLength( FirstEdge, LastEdge );
    FVector SmoothVector = PreviousSegment ? - PreviousSegment->GetVectorLeavingFromVertex( FirstVertex, true )
                                           : FirstEdge->LocalVector;
    FVector FirstEdgeVector = FirstVertex->IsHandleAligned() ? SmoothVector           * EdgeChainLength * 0.33f
                                                             : FirstEdge->LocalVector * EdgeChainLength * 0.33f;
    FVector LastEdgeVector = LastEdge->LocalVector * EdgeChainLength * 0.33f;

    OutBezier[0] = FirstRecordLocalPosition;
    OutBezier[1] = FirstRecordLocalPosition + FirstEdgeVector;
    OutBezier[2] = LastRecordLocalPosition - LastEdgeVector;
    OutBezier[3] = LastRecordLocalPosition;

    AdjustBezier( OutBezier, EdgeChainLength );

    return TestBezierSamples( View, OutBezier, FirstEdge, LastEdge, 5 );
}

bool
FArianeEditorPathTracer::TestBezierSamples( FSceneView* View
                                          , FVector Bezier[4]
                                          , FTracerEdge* FirstEdge
                                          , FTracerEdge* LastEdge
                                          , uint32 Samples )
{
    const FTransform& PathTransform = CubicPath->GetTransform();

    if( Samples )
    {
        float SampleStep = 1.0f / ( Samples + 1 );
        float SampleT = SampleStep;
        double Tolerance = TracingWidth * 0.5f;

        for( uint32 i = 0; i < Samples; i++ )
        {
            // take sample point to check how far it is from the edges in View
            FVector SampleAt = ::ULIS::CubicBezierPointAtParameter( Bezier[0]
                                                                  , Bezier[1]
                                                                  , Bezier[2]
                                                                  , Bezier[3]
                                                                  , SampleT );
            //FVector SampleAtWorld = CubicPath->GetTransform().TransformPosition( SampleAt );
            double MinDistance = DBL_MAX;
            FVector2D SampleAtViewport;

            View->WorldToPixel( PathTransform.TransformPosition( SampleAt ), SampleAtViewport );

            for( FTracerEdge& Edge : EdgeBuffer )
            {
                // Pointer arithmetic
                if( ( &Edge >= FirstEdge ) && ( &Edge <= LastEdge ) )
                {
                    double Dist;
                    double T = FArianeCore::DistanceToSegmentConstrained( SampleAtViewport
                                                                        , Edge.P0.ViewportPosition
                                                                        , Edge.P1.ViewportPosition
                                                                        , Dist );

                    if( Dist < MinDistance )
                    {
                        MinDistance = Dist;
                    }
                }
            }

            SampleT += SampleStep;

            if( MinDistance > Tolerance )
            {
                return false;
            }
        }

        return true;
    }

    return false;
}

FArianeEditorPathTracer::FTracerBezier&
FArianeEditorPathTracer::GetBestBezier()
{
    return BestBezier;
}

/*FArianeEditorPathTracer::FTracerBezier&
FArianeEditorPathTracer::GetRawBezier()
{
    return RawBezier;
}
*/

FArianeVertex*
FArianeEditorPathTracer::CommitVertex( const FTracerRecord& CommitRecord )
{
    FArianeVertex* NewVertex = CubicPath->AllocVertex( CommitRecord.LocalPosition
                                                     , CommitRecord.LocalNormal
                                                     , CommitRecord.Radius
                                                     , EArianeAllocationModel::InstancedStruct );

    CubicPath->AddVertex( NewVertex );

    return NewVertex;
}

void
FArianeEditorPathTracer::ExportBestBezier( FArianeSegmentCubic* CubicSegment )
{
    FArianeVertex* Vertex0 = CubicSegment->GetVertex(0);
    FArianeVertex* Vertex1 = CubicSegment->GetVertex(1);
    FArianeHandleSegment* Handle0 = CubicSegment->GetHandle( (uint32) 0 );
    FArianeHandleSegment* Handle1 = CubicSegment->GetHandle( (uint32) 1 );

    Vertex0->SetPosition( BestBezier.Points[0] );
    Handle0->SetPosition( BestBezier.Points[1] );
    Handle1->SetPosition( BestBezier.Points[2] );
    Vertex1->SetPosition( BestBezier.Points[3]);
}

void
FArianeEditorPathTracer::ExportPressureProfile( FArianeSegment* Segment )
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
            PressureProfile.Add( RecordBuffer[i].Radius );
        }
    }

    Segment->SetPressureProfile( PressureProfile );
}

void
FArianeEditorPathTracer::CommitBestBezier( FArianeSegmentCubic* CubicSegment )
{
    ExportBestBezier( CubicSegment );

    // the ending vertex was created at the start of the segment, its radius must match where it ends
    CubicSegment->GetVertex( 1 )->SetRadius( RecordBuffer[BestBezier.LastRecordIndex].Radius );

    ExportPressureProfile( CubicSegment );

    // very important. there is no best bezier anymore.
    BestBezier.bInited = false;

    CubicSegment->SetAutoFractioned( true );
}

FArianeSegmentCubic*
FArianeEditorPathTracer::CreateCubicSegment( FArianeVertex* StartingVertex, FArianeVertex* EndingVertex )
{
    //FArianeVertex* NewVertex = EndingVertex == nullptr ? CommitVertex( *PreviousRecord ) : EndingVertex;

    FArianeSegmentCubic* NewCubicSegment = CubicPath->AllocCubicSegment( StartingVertex
                                                                       , StartingVertex->GetPosition()
                                                                       , EndingVertex->GetPosition()
                                                                       , EndingVertex
                                                                       , EArianeAllocationModel::InstancedStruct );

    //CubicPath->AddVertex( EndingVertex );
    CubicPath->AddSegment( NewCubicSegment );

    NewCubicSegment->SetAutoFractioned( false );

    return NewCubicSegment;
}

FArianeSegment*
FArianeEditorPathTracer::Trace( FSceneView *View
                              , FArianeSegment* PreviousSegment
                              , FArianeVertex* StartingVertex
                              , FArianeSegmentCubic* CurrentCubicSegment
                              , const FVector2D& ViewportPosition
                              , const FVector& LocalPosition
                              , const FVector& LocalNormal
                              , double Radius )
{
    uint32 Indexn = PointBuffer.Num();
    FArianeVertex* EndingVertex;

    PointBuffer.Emplace( ViewportPosition, LocalPosition, LocalNormal, Radius );

    if( CurrentCubicSegment == nullptr )
    {
        CurrentCubicSegment = CreateCubicSegment ( StartingVertex, CommitVertex( PointBuffer[0] ) );
    }

    if( Indexn == 0 )
    {
        RecordBuffer.Emplace( ViewportPosition, LocalPosition, LocalNormal, Radius );
    }
    else
    {
        FTracerRecord* PreviousRecord = &RecordBuffer.Last();
        double LineLength = FVector2D( PreviousRecord->ViewportPosition - ViewportPosition ).Length();
        FArianeHandleSegment* Handles[2] = { CurrentCubicSegment->GetHandle((uint32)0)
                                           , CurrentCubicSegment->GetHandle((uint32)1) };

        EndingVertex = CurrentCubicSegment->GetVertex( 1 );


        // A record is a point that is separated from the previous Record by at least some distance (in viewport units, i.e pixels)
        if( LineLength > SampleDistance )
        {
            FTracerEdge* PreviousEdge = EdgeBuffer.Num() ? &EdgeBuffer.Last() : nullptr;
            // Note: FirstEdge can be equal to NewEdge
            FTracerEdge* FirstEdge = EdgeBuffer.Num() ? &EdgeBuffer[0] : nullptr;

            EndingVertex->SetPosition( LocalPosition );

            Handles[0]->SetPosition( StartingVertex->GetPosition() );
            Handles[1]->SetPosition( EndingVertex->GetPosition() );

            if( PreviousEdge && FirstEdge )
            {
                FVector CandidateBezier[4];
                bool bBezierFits = TestBezier( View
                                             , PreviousSegment
                                             , StartingVertex
                                             , FirstEdge
                                             , PreviousEdge
                                             , CandidateBezier );
                FVector2D NewEdgeViewportVector = ( ViewportPosition - PreviousEdge->P1.ViewportPosition ).GetSafeNormal();
                // detect if smooth or not
                bool PreviousRecordSmooth = PreviousEdge->ViewportVector.Dot( NewEdgeViewportVector ) > DotLimit;

                // the first Bezier fits no matter what,
                // and a corner must end the Bezier, fitting or not
                if( ( BestBezier.bInited == false ) || ( PreviousRecordSmooth == false ) )
                {
                    bBezierFits = true;
                }

                if( bBezierFits )
                {
                    BestBezier.bInited = true;

                    // the fit runs from the first record to PreviousRecord, the last record so far
                    BestBezier.FirstRecordIndex = 0;
                    BestBezier.LastRecordIndex = RecordBuffer.Num() - 1;

                    // that will allow the function Segment->GetTangentVectorAt(...) to work properly, or else
                    // the handles position would match the position at mouse down and stay in place during
                    // the whole tracing.
                    Handles[0]->SetPosition( CandidateBezier[1] );
                    Handles[1]->SetPosition( CandidateBezier[2] );

                    memcpy( BestBezier.Points, CandidateBezier, sizeof( CandidateBezier ) );
                }

                if( PreviousRecordSmooth )
                {
                    EndingVertex->EnableHandleAlignment( FArianeVertex::EHandleAlignmentPolicy::None );
                }
                else
                {
                    EndingVertex->DisableHandleAlignment();
                }

                FTracerRecord PreviousRecordCopy = *PreviousRecord;
                // the Emplace() funcs must be put after we are done with all the pointers form EdgeBuffer and RecordBuffer.
                FTracerRecord* NewRecord = &RecordBuffer.Emplace_GetRef( ViewportPosition, LocalPosition, LocalNormal, Radius );
                // PreviousRecord may have been reallocated by the Emplace above
                FTracerEdge* NewEdge = &EdgeBuffer.Emplace_GetRef( PreviousRecordCopy, *NewRecord );

                // if the angle between the last 2 edges has passed a certain limit, commit the segment no matter what
                if( ( PreviousRecordSmooth == false )
                // if the angle is smooth BUT the bezier does not fit anymore, commit the segment as well
                 || ( bBezierFits == false    ) )
                {
                    FTracerRecord NewRecordCopy = *NewRecord;
                    FTracerEdge NewEdgeCopy = *NewEdge;
                    FTracerRecord BestBezierLastRecord = RecordBuffer[BestBezier.LastRecordIndex];

                    CommitBestBezier( CurrentCubicSegment );

                    // start a new bezier
                    CurrentCubicSegment = CreateCubicSegment ( EndingVertex
                                                             , CommitVertex( NewRecordCopy ) );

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

                        EdgeBuffer.Emplace( BestBezierLastRecord, PreviousRecordCopy );
                    }

                    PointBuffer.Add( PreviousRecordCopy );
                    RecordBuffer.Add( PreviousRecordCopy );

                    PointBuffer.Add( NewRecordCopy );
                    RecordBuffer.Add( NewRecordCopy );

                    EdgeBuffer.Add( NewEdgeCopy );
                }
            }
            else
            {
                // PreviousRecord may be reallocated by the Emplace below
                FTracerRecord PreviousRecordCopy = *PreviousRecord;
                FTracerRecord* NewRecord = &RecordBuffer.Emplace_GetRef( ViewportPosition, LocalPosition, LocalNormal, Radius );

                EdgeBuffer.Emplace( PreviousRecordCopy, *NewRecord );
            }
        }
    }

    if( CurrentCubicSegment && ( CurrentCubicSegment->IsAutoFractioned() == false ) )
    {
        if( RecordBuffer.Num() >= 2 )
        {
            const FTransform& CubicPathTransform = CubicPath->GetTransform();
            TArray<FArianePoint> FractionPoints;
            TArray<float> FractionRadii;

            FractionPoints.Reserve( RecordBuffer.Num() );
            FractionRadii.Reserve( RecordBuffer.Num() );

            for( const FTracerPoint& Record : RecordBuffer )
            {
                FractionPoints.Add( Record.LocalPosition );
                FractionRadii.Add( Record.Radius );
            }

            //ExportBestBezier( static_cast<FArianeSegmentCubic*>(CurrentCubicSegment) );
            CurrentCubicSegment->SetFractions( FractionPoints, FractionRadii );
        }
    }

    return CurrentCubicSegment;
}

void
FArianeEditorPathTracer::Flush( FSceneView* View
                              , FArianeVertex* FirstSegmentVertex
                              , FArianeVertex* LastSegmentVertex ) // for loops
{
    if( CubicPath && CubicPath->GetSegments().Num() )
    {
        UArianeDrawing* Image = CubicPath->GetDrawing();
        FArianeSegmentCubic* CurrentCubicSegment = static_cast<FArianeSegmentCubic*>(CubicPath->GetSegments().Last());

        // forbid path with a single vertex that has a segment that loops on itself
        if ( ( CubicPath->GetVertices().Num() == 1 )
          && ( CubicPath->GetVertices()[0] == LastSegmentVertex ) )
        {
            Reset();

            return;
        }

        if( EdgeBuffer.Num() )
        {
            FArianeVertex* FirstVertex = CurrentCubicSegment->GetVertex( 0 );
            FVector CandidateBezier[4];

            // like Odyssey, the last bezier is fitted on all the remaining edges, fitting or not:
            // BestBezier may be stale (not computed since the last commit) or one record behind
            TestBezier( View
                      , FirstVertex->GetOtherSegment( CurrentCubicSegment )
                      , FirstVertex
                      , &EdgeBuffer[0]
                      , &EdgeBuffer.Last()
                      , CandidateBezier );

            memcpy( BestBezier.Points, CandidateBezier, sizeof( CandidateBezier ) );
            // CandidateBezier only holds positions: the records it is fitted on, whose radii
            // CommitBestBezier applies to the segment, must be updated as well
            BestBezier.FirstRecordIndex = 0;
            BestBezier.LastRecordIndex = RecordBuffer.Num() - 1;

            CommitBestBezier( CurrentCubicSegment );

            // relocate the last vertex at the last entry
            if( ( LastSegmentVertex == nullptr ) && PointBuffer.Num() )
            {
                const FTransform& CubicPathTransform = CubicPath->GetTransform();
                FVector LocalPoint = PointBuffer.Last().LocalPosition;

                CurrentCubicSegment->GetVertex(1)->SetPosition( LocalPoint.X, LocalPoint.Y, LocalPoint.Z );
                // keep the radius of the last record: the points read after it, less than SampleDistance
                // away, are the pen being lifted on the spot and their pressure falls to zero
            }
        }
        else
        {
            // a click without drag: remove the zero length segment created at mouse down,
            // the tool then removes the empty path
            CubicPath->RemoveSegment( CurrentCubicSegment, true );
        }

        Reset();
    }
}

void
FArianeEditorPathTracer::AttachPath( FArianePath* InCubicPath )
{
    CubicPath = InCubicPath;
}

FArianePath*
FArianeEditorPathTracer::GetPath()
{
    return CubicPath;
}
