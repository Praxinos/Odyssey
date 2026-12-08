// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

// Unreal
#include "CoreMinimal.h"

class FSceneView;
struct FArianeSegment;

/**
 * Software depth buffer of segments over a screen rectangle: for each pixel, the view depth
 * of the closest segment. The depth is linear, in world units, measured along the view direction.
 * Triangles are filled with horizontal lines, as in FOdysseyVectorEngine::TracePolygon.
 */
class ARIANEEDITOR_API FArianeEditorLinearDepthBuffer
{
public:
    /**
     * Rasterizes the triangles of the segments, keeping the closest depth for each pixel
     * @param View          view the segments are seen from
     * @param InRect        screen rectangle covered by the buffer, in pixels, same space as FSceneView::WorldToPixel
     * @param InSegments    segments to rasterize
     */
    void Build( FSceneView* View
              , const FIntRect& InRect
              , const TArray<FArianeSegment*>& InSegments );

    /**
     * Gets the depth of the closest segment under a screen position
     * @param ScreenPosition    position to look at, in pixels, same space as FSceneView::WorldToPixel
     * @param OutDepth          view depth of the segment found
     * @return true when a segment covers the pixel
     */
    bool GetDepth( const FVector2D& ScreenPosition
                 , double& OutDepth ) const;

private:
    /** Horizontal extent of a triangle on one row, with the interpolated value at both ends */
    struct FDepthHLine
    {
        int32 X0 = TNumericLimits<int32>::Max();
        int32 X1 = TNumericLimits<int32>::Lowest();
        double Value0 = 0.0;
        double Value1 = 0.0;
    };

    /**
     * Traces an edge with Bresenham, widening the horizontal lines of the rows it goes through
     * @param From          edge start, in pixels
     * @param FromValue     interpolated value at the start: 1/z in perspective, z in orthographic
     * @param To            edge end, in pixels
     * @param ToValue       interpolated value at the end
     */
    void TraceEdge( const FIntPoint& From
                  , double FromValue
                  , const FIntPoint& To
                  , double ToValue );

    /** Widens the horizontal line of row Y with pixel X */
    FORCEINLINE void AddToHLine( int32 X, int32 Y, double Value );

    /**
     * Traces the horizontal lines of the rows into the depth buffer, then resets them for the next triangle
     * @param FromY first row, in pixels
     * @param ToY   last row, in pixels
     */
    void TraceHLines( int32 FromY, int32 ToY );

private:
    FIntRect Rect;
    TArray<float> Depths;
    TArray<FDepthHLine> HLines;
    bool bPerspective = true;
};
