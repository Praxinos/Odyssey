// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// Ariane headers
#include "ArianeSegment.h"
#include "ArianeVertex.h"
#include "ArianeObject.h"
#include "ArianePath.h"

FArianeSegment::~FArianeSegment()
{
}

FArianeSegment::FArianeSegment( )
    : Guid( FGuid::NewGuid() )
    , OwnerID()
    , Vertices { FArianeVertexID(), FArianeVertexID() }
    , AllocationModel( EArianeAllocationModel::InstancedStruct )
    , Drawing ( nullptr )
    , BoundingBox ( FBox(ForceInit) )
    , Length ( 0.0f )
    , bInvalidated ( false )
    , bAutoFractioned ( true )
{
}

FArianeSegment::FArianeSegment( FArianeObject* Owner
                              , FArianeVertex* InVertex0
                              , FArianeVertex* InVertex1
                              , EArianeAllocationModel InAllocationModel )
    : Guid( FGuid::NewGuid() )
    , OwnerID( Owner )
    , Vertices { InVertex0, InVertex1 }
    , AllocationModel( InAllocationModel )
    , Drawing ( Owner->GetDrawing() )
    , BoundingBox ( FBox(ForceInit) )
    , Length ( 0.0f )
    , bInvalidated ( false )
    , bAutoFractioned ( true )
{
    Init();
}

void
FArianeSegment::SetDrawing( UArianeDrawing* InDrawing )
{
    Drawing = InDrawing;

    FractionPoints.Empty();
    FractionSteps.Empty();
    Fractions.Empty();
    ModelVertexCache.Empty();
    IndexCache.Empty();
    BoundingBox = FBox( ForceInit );
    Length = 0.0f;
    bInvalidated = false;
    bAutoFractioned = true;
}

UArianeDrawing*
FArianeSegment::GetDrawing()
{
    return Drawing;
}

EArianeAllocationModel
FArianeSegment::GetAllocationModel()
{
    return AllocationModel;
}

bool
FArianeSegment::HasBaseClass( uint32 BaseClassID )
{
    if( StaticClass() == BaseClassID )
    {
        return true;
    }

    return false;
}

void
FArianeSegment::PostLoad()
{
    Init();
}

void
FArianeSegment::PostEditUndo()
{
    Init();
}

FArianeObject*
FArianeSegment::GetOwner()
{
    return OwnerID.GetObject( Drawing );
}

void
FArianeSegment::Link()
{
    Vertices[0].GetVertex( Drawing )->AddSegment( this );
    Vertices[1].GetVertex( Drawing )->AddSegment( this );
}

void
FArianeSegment::Unlink()
{
    Vertices[0].GetVertex( Drawing )->RemoveSegment( this );
    Vertices[1].GetVertex( Drawing )->RemoveSegment( this );
}

FArianeVertex*
FArianeSegment::GetVertex( uint32 Index )
{
    return Vertices[Index].GetVertex( GetOwner()->GetDrawing() );
}

void
FArianeSegment::AllocateCache( uint32 VertexCount, uint32 TriangleCount )
{
    ModelVertexCache.SetNumZeroed( VertexCount );
    IndexCache.SetNumZeroed( TriangleCount * 3 );
}

const TArray<FArianeSegment::FFraction>&
FArianeSegment::GetFractions()
{
    return Fractions;
}

const TArray<FArianeSegment::FFractionStep>&
FArianeSegment::GetFractionSteps() const
{
    return FractionSteps;
}

TArray<FArianeSegment::FFractionStep>&
FArianeSegment::GetFractionSteps()
{
    return FractionSteps;
}

uint32
FArianeSegment::GetFractionCount()
{
    return Fractions.Num();
}

const TArray<FDynamicMeshVertex>&
FArianeSegment::GetModelVertexCache()
{
    return ModelVertexCache;
}

const TArray<uint32>&
FArianeSegment::GetIndexCache()
{
    return IndexCache;
}

FArianeVertex*
FArianeSegment::GetOtherVertex( FArianeVertex* Vertex )
{
    if( ( Vertices[0].GetVertex( Drawing ) != Vertex ) && ( Vertices[1].GetVertex( Drawing ) != Vertex )  )
    {
        return nullptr;
    }

    return ( Vertices[0].GetVertex( Drawing ) == Vertex ) ? Vertices[1].GetVertex( Drawing )
                                                        : Vertices[0].GetVertex( Drawing );
}

const FBox&
FArianeSegment::GetBoundingBox()
{
    return BoundingBox;
}

void
FArianeSegment::UpdateBoundingBox()
{
    FVector Min = FVector (  DBL_MAX,  DBL_MAX,  DBL_MAX );
    FVector Max = FVector ( -DBL_MAX, -DBL_MAX, -DBL_MAX );

    BoundingBox = FBox(ForceInit);

    if( Length )
    {
        for( int32 i = 0; i < FractionSteps.Num(); i++ )
        {
            FFractionStep& Step = FractionSteps[i];
            FArianePoint* Point = Step.Point;
            float PointRadius = Step.Radius;
            const FVector PointPosition = Point->GetPosition();
            FVector PointMax = FVector( PointPosition.X + PointRadius
                                      , PointPosition.Y + PointRadius
                                      , PointPosition.Z + PointRadius );
            FVector PointMin = FVector( PointPosition.X - PointRadius
                                      , PointPosition.Y - PointRadius
                                      , PointPosition.Z - PointRadius );

            if( PointMin.X < Min.X ) Min.X = PointMin.X;
            if( PointMin.Y < Min.Y ) Min.Y = PointMin.Y;
            if( PointMin.Z < Min.Z ) Min.Z = PointMin.Z;
            if( PointMax.X > Max.X ) Max.X = PointMax.X;
            if( PointMax.Y > Max.Y ) Max.Y = PointMax.Y;
            if( PointMax.Z > Max.Z ) Max.Z = PointMax.Z;
        }

        BoundingBox.Min = Min;
        BoundingBox.Max = Max;
        BoundingBox.IsValid = 1;
    }
}

void
FArianeSegment::Update()
{
    if( bAutoFractioned )
    {
        Length = ( GetVertex(1)->GetPosition() - GetVertex(0)->GetPosition() ).Length();
    }

    UpdateBoundingBox();

    bInvalidated = false;
}

void
FArianeSegment::SetAutoFractioned( bool bInAutoFractioned )
{
    bAutoFractioned = bInAutoFractioned;

    Invalidate();
}

bool
FArianeSegment::IsAutoFractioned()
{
    return bAutoFractioned;
}

void
FArianeSegment::SetFractions( const TArray<FArianePoint>& InFractionPoints
                            , const TArray<float>& Radii )
{
    FractionPoints.Empty();
    FractionSteps.Empty();
    Fractions.Empty();
    Length = 0.0f;

    if( InFractionPoints.Num() >= 2 )
    {
        uint32 FractionStepCount = InFractionPoints.Num();

        FractionPoints = InFractionPoints;
        FractionSteps.Reserve( FractionStepCount );
        Fractions.Reserve( FractionStepCount - 1 );

        FFractionStep* Step0 = &FractionSteps.Emplace_GetRef( Vertices[0].GetVertex( Drawing )
                                                            , 0
                                                            , Vertices[0].GetVertex( Drawing )->GetRadius() );

        Vertices[0].GetVertex( Drawing )->SetPosition( FractionPoints[0].GetPosition() );

        for( int32 i = 1, n = 2; i < FractionPoints.Num() - 1; i++, n++ )
        {
            FFractionStep* Step1 = &FractionSteps.Emplace_GetRef ( &FractionPoints[i], ( float ) n / FractionStepCount, Radii[i] );

            Length += Fractions.Emplace_GetRef( Step0, Step1 ).Length;

            Step0 = Step1;
        }

        FFractionStep* Step1 = &FractionSteps.Emplace_GetRef( Vertices[1].GetVertex( Drawing )
                                                            , 1
                                                            , Vertices[1].GetVertex( Drawing )->GetRadius() );

        Vertices[1].GetVertex( Drawing )->SetPosition( FractionPoints.Last().GetPosition() );

        Length += Fractions.Emplace_GetRef( Step0, Step1 ).Length;
    }

    Invalidate();
}

void
FArianeSegment::SetPressureProfile( const TArray<float>& InPressureProfile )
{
    PressureProfile = InPressureProfile;

    Invalidate();
}

void
FArianeSegment::ScalePressureProfile( double Ratio )
{
    for( float& Radius : PressureProfile )
    {
        Radius *= Ratio;
    }

    Invalidate();
}

double
FArianeSegment::GetRadiusAt( double T, bool bReadPressureProfile )
{
    double Radius0 = Vertices[0].GetVertex( Drawing )->GetRadius();
    double Radius1 = Vertices[1].GetVertex( Drawing )->GetRadius();
    int32 Count = PressureProfile.Num();

    // without a profile to read, the radius is linear between the vertices
    if( ( bReadPressureProfile == false ) || ( Count == 0 ) )
    {
        return Radius0 + ( Radius1 - Radius0 ) * T;
    }
    else
    {
        // the sequence R0, profile, R1 has Count + 1 intervals
        double X = T * ( Count + 1 );
        // T == 1 must read the last interval, not overflow
        int32 Index = FMath::Min( (int32) X, Count );
        double Frac = X - Index;
        // the ends of the sequence are the vertices' radii
        double RadiusFrom = ( Index == 0 ) ? Radius0 : PressureProfile[Index - 1];
        double RadiusTo = ( Index == Count ) ? Radius1 : PressureProfile[Index];

        return RadiusFrom + ( RadiusTo - RadiusFrom ) * Frac;
    }
}

void
FArianeSegment::ExtractPressureProfile( float T0, float T1, FArianeSegment* NewSegment )
{
    // inner radii covered by the cut ; 0 makes a linear segment
    int32 Count = FMath::RoundToInt( ( T1 - T0 ) * PressureProfile.Num() );
    // Count inner radii make Count + 1 intervals
    double TStep = ( T1 - T0 ) / ( Count + 1 );
    TArray<float> NewPressureProfile;

    NewPressureProfile.SetNum( Count );

    for( int32 i = 0; i < Count; i++ )
    {
        NewPressureProfile[i] = GetRadiusAt( T0 + TStep * ( i + 1 ), true );
    }

    NewSegment->SetPressureProfile( NewPressureProfile );
}

bool
FArianeSegment::IsInvalidated()
{
    return bInvalidated;
}

void
FArianeSegment::SetInvalidated( bool bInInvalidated )
{
    bInvalidated = bInInvalidated;
}

void
FArianeSegment::Invalidate()
{
    FArianeObject* Owner = OwnerID.GetObject( Drawing );

    if( Owner )
    {
        if( Owner->HasBaseClass( FArianePath::StaticClass() ) )
        {
            FArianePath* Path = static_cast<FArianePath*>( Owner );

            Path->InvalidateSegment( this );
        }
    }
}

void
FArianeSegment::Init()
{
    Fractions.Empty();
    FractionSteps.Empty();

    FractionSteps.Emplace( Vertices[0].GetVertex( Drawing ), 0.0f, Vertices[0].GetVertex( Drawing )->GetRadius() );
    FractionSteps.Emplace( Vertices[1].GetVertex( Drawing ), 1.0f, Vertices[1].GetVertex( Drawing )->GetRadius() );

    Fractions.Emplace( &FractionSteps[0], &FractionSteps[1] );

    Invalidate();
}

double
FArianeSegment::GetLength()
{
    return Length;
}

const FGuid&
FArianeSegment::GetGuid()
{
    return Guid;
}

FVector
FArianeSegment::GetPointAt( double T )
{
    FVector V0Coords = GetVertex(0)->GetPosition();
    FVector V1Coords = GetVertex(1)->GetPosition();

    return V0Coords + ( V1Coords - V0Coords ) * T;
}

FVector
FArianeSegment::GetNormalAt( double T )
{
    FVector V0Coords = GetVertex(0)->GetNormal();
    FVector V1Coords = GetVertex(1)->GetNormal();

    return V0Coords + ( V1Coords - V0Coords ) * T;
}

FArianeSegment*
FArianeSegment::Extract( FArianeObject* NewSegmentOwner
                       , FArianeVertex* NewSegmentVertex0
                       , float T0
                       , FArianeVertex* NewSegmentVertex1
                       , float T1
                       , EArianeAllocationModel InAllocationModel )
{
    FVector DeltaPosition = GetVertex(1)->GetPosition() - GetVertex(0)->GetPosition();
    FVector DeltaNormal = GetVertex(1)->GetNormal() - GetVertex(0)->GetNormal();

    NewSegmentVertex0->SetPosition( GetVertex(0)->GetPosition() + DeltaPosition * T0 );
    NewSegmentVertex0->SetNormal( GetVertex(0)->GetNormal() + DeltaNormal * T0 );
    NewSegmentVertex0->SetRadius( GetRadiusAt( T0, true ) );

    NewSegmentVertex1->SetPosition( GetVertex(0)->GetPosition() + DeltaPosition * T1 );
    NewSegmentVertex1->SetNormal( GetVertex(0)->GetNormal() + DeltaNormal * T1 );
    NewSegmentVertex1->SetRadius( GetRadiusAt( T1, true ) );

    if( NewSegmentOwner->GetClass() == FArianePath::StaticClass() )
    {
        FArianePath* Path = static_cast<FArianePath*>( NewSegmentOwner );
        FArianeSegment* NewSegment = Path->AllocSegment( NewSegmentVertex0
                                                       , NewSegmentVertex1
                                                       , InAllocationModel );

        ExtractPressureProfile( T0, T1, NewSegment );

        return NewSegment;
    }

    return nullptr;
}

double
FArianeSegment::GetVertexT( FArianeVertex* Vertex )
{
    if( Vertex == GetVertex(0) )
    {
        return 0.0f;
    }

    if( Vertex == GetVertex(1) )
    {
        return 1.0f;
    }

    return -1.0f;
}

FVector
FArianeSegment::GetVectorLeavingFromVertex( FArianeVertex* Vertex, bool bNormalize )
{
    FVector RetVector;

    if( Vertex == Vertices[0].GetVertex( Drawing ) )
    {
        RetVector = Vertices[1].GetVertex( Drawing )->GetPosition() - Vertices[0].GetVertex( Drawing )->GetPosition();
    }

    if( Vertex == Vertices[1].GetVertex( Drawing ) )
    {
        RetVector = Vertices[0].GetVertex( Drawing )->GetPosition() - Vertices[1].GetVertex( Drawing )->GetPosition();
    }

    if( bNormalize && ( RetVector.SquaredLength() != 0.0f ) )
    {
        RetVector.Normalize();
    }

    return RetVector;
}

FVector
FArianeSegment::GetTangentVectorAt( double T, bool bNormalize )
{
    FVector RetVector = ( Vertices[1].GetVertex( Drawing )->GetPosition() - Vertices[0].GetVertex( Drawing )->GetPosition() );

    if( bNormalize && ( RetVector.SquaredLength() != 0.0f ) )
    {
        RetVector.Normalize();
    }

    return RetVector;
}
