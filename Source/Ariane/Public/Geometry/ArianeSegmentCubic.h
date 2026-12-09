// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

// Unreal headers
#include "CoreMinimal.h"
// Ariane headers
#include "ArianeSegment.h"
#include "ArianePoint.h"
#include "ArianeHandleSegment.h"

#include "ArianeSegmentCubic.generated.h"

struct FArianeHandleSegment;

USTRUCT(BlueprintType)
struct ARIANE_API FArianeSegmentCubic : public FArianeSegment
{
    GENERATED_BODY()

public:
    struct FSubPoint
    {
        FArianePoint* Point;
        FVector Position;
        double T;
        double Radius;
        int32 Index;

       ~FSubPoint();
        FSubPoint();
        FSubPoint( const FVector& Position
                 , double T
                 , double TRadius
                 , int32 InIndex  );
        FSubPoint( FArianePoint* InPoint
                 , double T
                 , double TRadius
                 , int32 InIndex  );
    };

    struct FSubLine
    {
        FArianePoint* Point[2];
        double T[2];
        double Length;

       ~FSubLine();
        FSubLine( FArianePoint* Point0
                , double T0
                , FArianePoint* Point1
                , double T1 );
    };

public:
    /**
        * @brief Get the class type
        * @return the class type
        */
    static uint32 StaticClass() { return   0xebcb886e; }; // value is crc32 FArianeSegmentCubic

    /**
        * @brief Get the object type
        * @return the object type
        */
    virtual uint32 GetClass() override { return StaticClass(); };
    virtual bool HasBaseClass( uint32 BaseClassID );

public:
    ~FArianeSegmentCubic();
    FArianeSegmentCubic();
    FArianeSegmentCubic( FArianeObject* Owner
                       , FArianeVertex* iVertex0
                       , double Handle0X
                       , double Handle0Y
                       , double Handle0Z
                       , double Handle1X
                       , double Handle1Y
                       , double Handle1Z
                       , FArianeVertex* iVertex1
                       , EArianeAllocationModel InAllocationModel );

    virtual void Update() override;
    virtual FVector GetPointAt( double T ) override;
    virtual FArianeSegmentCubic* Extract( FArianeObject* NewSegmentOwner
                                        , FArianeVertex* NewSegmentVertex0
                                        , float T0
                                        , FArianeVertex* NewSegmentVertex1
                                        , float T1
                                        , EArianeAllocationModel InAllocationModel ) override;
    virtual FVector GetVectorLeavingFromVertex( FArianeVertex* Vertex, bool bNormalize ) override;
    virtual FVector GetTangentVectorAt( double T, bool bNormalize ) override;

    virtual FArianeHandleSegment* GetHandle( uint32 Index );
    virtual FArianeHandleSegment* GetHandle( FArianeVertex* Vertex );
    FVector GetHandleVector( uint32 HandleID, bool bNormalize );
    FVector GetHandleVector( FArianeVertex* Vertex, bool bNormalize );

protected:
    void BuildVariable( uint32 MinRecurse
                      , uint32 MaxRecurse );

    void BuildVariableAdaptive( TArray<FSubPoint>& SubPoints
                              , int32 FromSubPointIndex
                              , int32 ToSubPointIndex
                              , FVector Bezier[4]
                              , uint32 RecurseDepth
                              , uint32 MinRecurse
                              , uint32 MaxRecurse
                              , double PressureTolerance
                              , uint32& InOutPointCount );

    /**
     * @brief Tell if the pressure profile strays from the line between two sub points
     * @param From the sub point at the start of the interval
     * @param To the sub point at the end of the interval
     * @param Tolerance the radius gap allowed
     * @return true if a radius of the profile inside the interval is further than Tolerance from the line
     */
    bool HasPressureVariation( const FSubPoint& From, const FSubPoint& To, double Tolerance );

protected:
    UPROPERTY( EditAnywhere, Category = "Default" )
    FArianeHandleSegment Handle0;

    UPROPERTY( EditAnywhere, Category = "Default" )
    FArianeHandleSegment Handle1;
};

template<>
struct TStructOpsTypeTraits<FArianeSegmentCubic> : public TStructOpsTypeTraitsBase2<FArianeSegmentCubic>
{
    enum
    {
        // Reflection copies (templates, spawnables) go property by property: runtime pointers keep the
        // default constructor values instead of being shared with the source.
        WithCopy = false
    };
};
