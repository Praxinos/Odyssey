// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

// Unreal headers
#include "CoreMinimal.h"
#include "PrimitiveSceneProxy.h"
#include "StaticMeshResources.h"
#include "LocalVertexFactory.h"
#include "RenderResource.h"
#include "RawIndexBuffer.h"
#include "StructUtils/InstancedStruct.h"

#include "DynamicMeshBuilder.h"

// Ariane Headers
#include "ArianeID.h"
#include "ArianeObject.h"
#include "ArianeMesh.h"
#include "ArianePoint.h"
#include "ArianeGraph.h"
// Earcut headers
#include "mapbox/earcut.hpp"

#include "ArianeCycle.generated.h"

struct FArianeSegment;
struct FArianeSegmentCubic;
struct FArianeVertex;
class UMaterial;
class UArianeLayerVector;
struct FArianeCycle;
class UMaterialInterface;

namespace mapbox { namespace util {

template <> struct nth<0, FVector2D> { static auto get(const FVector2D& p) { return p.X; } };
template <> struct nth<1, FVector2D> { static auto get(const FVector2D& p) { return p.Y; } };

}} // namespace mapbox::util

// Must be a USTRUCT: FInstancedStruct::Make allocates from StaticStruct(), and a plain struct would inherit the smaller base one.
USTRUCT(BlueprintType)
struct ARIANE_API FArianeCycleInvalidationFlags : public FArianeObjectInvalidationFlags
{
GENERATED_BODY()

    public:
        static const uint32 StaticClass() { return  0xcb3b9b90; }; // value is crc32 FArianeCycleInvalidationFlags
        virtual uint32 GetClass() override { return StaticClass(); };
        virtual bool HasBaseClass( uint32 BaseClass ) const override;

    public:
        virtual FArianeCycleInvalidationFlags& AND( const FArianeObjectInvalidationFlags& RHS ) override;
        virtual FArianeCycleInvalidationFlags& OR( const FArianeObjectInvalidationFlags& RHS ) override;
        virtual FArianeCycleInvalidationFlags& SetAll() override;
        virtual FArianeCycleInvalidationFlags& Clear() override;
        virtual bool HasAny() override;

    public:
        FArianeCycleInvalidationFlags& SetPointAltered()  { PointAltered  = 1; return *this; };
        FArianeCycleInvalidationFlags& SetUVAltered()     { UVAltered     = 1; return *this; };

    public:
        uint32 PointAltered : 1  = 0;
        uint32 UVAltered    : 1  = 0;
};

class FArianeCycleVertexBuffer : public FVertexBuffer
{
public:
    uint32 VertexCount = 4; // minimum default value to have a valid buffer at Init

    void Resize( uint32 InBufferSize, FRHICommandListBase& RHICmdList );
    virtual void InitRHI(FRHICommandListBase& RHICmdList) override;
};

class ARIANE_API FArianeCycleGeometry3D : public FArianeMeshGeometry3D
{
    public:
        ~FArianeCycleGeometry3D();
        FArianeCycleGeometry3D( FArianeCycle* InCycle );

        virtual void Build() override;
        FArianeCycle* GetCycle();
};

UENUM(BlueprintType)
enum class EArianeCycleFittingRule : uint8
{
    FitToPlane = 0,
    FitToPaths = 1,
};

USTRUCT(BlueprintType)
struct ARIANE_API FArianeCycle : public FArianeMesh
{
GENERATED_BODY()

public:
    static uint32 StaticClass() { return 0x99a570f4; }; // value is crc32 FArianeCycle
    virtual uint32 GetClass() override { return StaticClass(); };
    virtual bool HasBaseClass( uint32 iBaseClassID );

public:
    virtual ~FArianeCycle();
    FArianeCycle();
    FArianeCycle( UArianeDrawing* InDrawing
                , const FName& InName
                , EArianeAllocationModel InAllocationModel );

public:
    /** overriden from ArianeObject */
    virtual void UpdateShape( EUpdateFlags UpdateFlags ) override;
    /** overriden from ArianeObject */
    virtual void UpdateBoundingBox( EUpdateFlags UpdateFlags ) override;
    /** overriden from ArianeObject */
    virtual void PostLoad() override;
    /** overriden from ArianeObject */
    virtual void PostEditUndo() override;
    virtual void ExportProperties( FArianeObject* DestObject ) override;
    virtual void Added() override;
    virtual void Removed() override;

    FArianeCycleGeometry3D& GetGeometry3D();
    TArray<int32>& GetEarcutIndices();
    void ImportGraphCycle( FArianeGraph* Graph, FArianeGraph::FCycle* GraphCycle, EArianeCycleFittingRule FittingRule );
    TArray<FArianePoint>& GetPoints();
    TArray<int32>& GetContourPointCounts();
    TArray<FVector2f>& GetUVs();
    virtual FArianeCycleInvalidationFlags& GetInvalidationFlags() override;
    void SetUVs( const TArray<FVector2f>& UVRect, const FVector& WorldNormal );

protected:
    virtual FArianeObject* CopyShape( const FCopyArgs& CopyArgs ) override;
    virtual void CopySettings( FArianeObject* DestinationObject, const FCopyArgs& CopyArgs, bool bInvalidate ) override;
    static inline uint32 EvaluateSectionPointCount( FArianeGraph::FSection* Section );
    static uint32 EvaluateContourPointCount( FArianeGraph::FCycle* Cycle );
    static uint32 EvaluateGraphCyclePointCount( FArianeGraph::FCycle* Cycle
                                              , std::vector<std::vector<FVector2D>>& EarcutContours );
    void ContourToCoords( FArianeGraph* Graph
                        , FArianeGraph::FCycle* GraphCycle
                        , std::vector<FVector2D>& EarcutContour
                        , TArray<FArianePoint>& OutPoints
                        , TArray<FVector2f>& OutUVs
                        , EArianeCycleFittingRule FittingRule );
    void GraphCycleToCoords(  FArianeGraph* Graph
                            , FArianeGraph::FCycle* GraphCycle
                            , std::vector<std::vector<FVector2D>>& EarcutContours
                            , TArray<FArianePoint>& OutPoints
                            , TArray<FVector2f>& OutUVs
                            , EArianeCycleFittingRule FittingRule );
    FVector GetNodeFittedPosition( FArianeGraph* Graph, FArianeGraph::FNode* Node, EArianeCycleFittingRule FittingRule );
    virtual void ResetDrawing( UArianeDrawing* InDrawing ) override;
    virtual void PostReset() override;

protected:
    //UPROPERTY( EditAnywhere )
    //TArray<FVector> Vertices;
    UPROPERTY( EditAnywhere, Category = "Default" )
    TArray<int32> EarcutIndices;

    UPROPERTY( EditAnywhere, Category = "Default" )
    TArray<FArianePoint> Points;

    // number of points of each contour in Points: the outer contour first, then the holes
    UPROPERTY()
    TArray<int32> ContourPointCounts;

    UPROPERTY( EditAnywhere, Category = "Default" )
    TArray<FVector2f> UVs;

    UPROPERTY()
    FVector UVMappingLocalNormal;
};

template<>
struct TStructOpsTypeTraits<FArianeCycle> : public TStructOpsTypeTraitsBase2<FArianeCycle>
{
    enum
    {
        // Reflection copies (templates, spawnables) go property by property: runtime pointers keep the
        // default constructor values instead of being shared with the source.
        WithCopy = false
    };
};
