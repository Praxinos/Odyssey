// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Tools/VectorChartTool/OdysseyPainterEditorVectorChartToolHUD.h"
#include "Tools/VectorChartTool/OdysseyPainterEditorVectorChartTool.h"
#include "OdysseyPainterEditor.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorTagInbetweener.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorLayer.h"
#include "OdysseyVector.h"
// for 3D HUDs

#include "CanvasTypes.h"
#include "CanvasItem.h"
#include "Engine/Engine.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"

#define LOCTEXT_NAMESPACE "PainterEditor"

#define INBETWEENER_INDICATOR_RADIUS 10.0f
#define BREAKDOWN_INDICATOR_RADIUS   20.0f
#define FONT_SIZE                    9.0f
#define DEFAULT_SURFACE              (1920*1080)

FOdysseyPainterEditorVectorChartToolHUD::~FOdysseyPainterEditorVectorChartToolHUD()
{
}

FOdysseyPainterEditorVectorChartToolHUD::FOdysseyPainterEditorVectorChartToolHUD( UOdysseyPainterEditorVectorChartTool* iChartTool )
    : FOdysseyPainterEditorVectorBaseToolHUD( iChartTool )
    , mChartTool( iChartTool )
    , mChartRect( FVector2D( 200.0f, 40 ), FVector2D( 600.0f, 80 ) )
{
    if (GEngine)
        mChartFontInfo = FSlateFontInfo( GEngine->GetSmallFont(), FONT_SIZE );
    /*mChartFontInfo = FSlateFontInfo( LoadObject<UFont>( nullptr, TEXT("/Odyssey/Fonts/LoveStruck_Font") ), FONT_SIZE );*/
}

void
FOdysseyPainterEditorVectorChartToolHUD::Load()
{
    FText ctrlInfoText = LOCTEXT("vector-chart-tool-hud-info-ctrl", "Relative" );
    FText shiftInfoText = LOCTEXT("vector-chart-tool-hud-info-shift", "Ease in or out" );
    FText altInfoText = LOCTEXT("vector-chart-tool-hud-info-alt", "Magnet" );

    FormatModifierInfo( &ctrlInfoText, &shiftInfoText, &altInfoText );

    FOdysseyPainterEditorVectorBaseToolHUD::Load();
}

void
FOdysseyPainterEditorVectorChartToolHUD::Reset()
{
    uint64 hudFlags = mChartTool->GetEditor()->GetVectorHUDFlags();

    if( hudFlags & FOdysseyVectorHUD::HUD_MODE_INBETWEEN )
    {
        UpdateBreakdownList();
    }
}

std::list<FInbetweenerBreakdown*>&
FOdysseyPainterEditorVectorChartToolHUD::GetBreakdownList()
{
    return mBreakdownList;
}

void
FOdysseyPainterEditorVectorChartToolHUD::UpdateBreakdownList()
{
    uint32 cellIndex = mBaseTool->GetWorkingCell()->GetIndex();

    mBreakdownList.clear();

    for( FOdysseyVectorTag* tag : mBaseTool->GetWorkingCell()->GetLayer()->GetSharedTagList() )
    {
        if( tag->GetOwner()->IsSelected() )
        {
            if( tag->GetClass() == FOdysseyVectorTagInbetweener::StaticClass() )
            {
                FOdysseyVectorTagInbetweener* inbetweenerTag = static_cast<FOdysseyVectorTagInbetweener*>( tag );

                for( FInbetweenerBreakdown* breakdown : inbetweenerTag->GetBreakdownList() )
                {
                    uint32 sourceCellIndex = inbetweenerTag->GetSourceCellIndex();
                    uint32 sourceDrawingIndex = breakdown->GetSourceDrawingIndex();
                    uint32 targetDrawingIndex = breakdown->GetTargetDrawingIndex();
                    int32 relativeDrawingIndex = ( inbetweenerTag->GetInterpolationDirection() == eInbetweenerInterpolationDirection::Forward ) ? ( cellIndex - sourceCellIndex )
                                                                                                                                                : ( sourceCellIndex - cellIndex );
                    if( mChartTool->ChartType == eChartType::Partial )
                    {
                        if( ( relativeDrawingIndex >= (int32)sourceDrawingIndex )
                         && ( relativeDrawingIndex <= (int32)targetDrawingIndex ) )
                        {
                            mBreakdownList.push_back( breakdown );

                            return; // display chart only for a single breakdown
                        }
                    }

                    if( mChartTool->ChartType == eChartType::Full )
                    {
                        mBreakdownList.push_back( breakdown );
                    }
                }
            }

            return; // display charts only for a single tag
        }
    }
}

void
FOdysseyPainterEditorVectorChartToolHUD::DrawBreakdownChart( const FOdysseyHUDElement::FDrawHUDParams& iParams
                                                           , const FLinearColor& iFgColor
                                                           , const FLinearColor& iBgColor
                                                           , const FLinearColor& iHcColor
                                                           , FInbetweenerBreakdown* iBreakdown
                                                           , FInbetweenerChart::HUDBezier* iHUDBezier
                                                           , uint32 iRenderedCellIndex
                                                           , bool iDrawSourceIndicator )
{
    FOdysseyVectorTagInbetweener* inbetweenerTag = iBreakdown->GetInbetweenerTag();
    FInbetweenerBreakdown* prevBreakdown = iBreakdown->GetPrevBreakdown();
    FInbetweenerBreakdown* nextBreakdown = iBreakdown->GetNextBreakdown();
    FInbetweenerChart* chart = iBreakdown->GetChart();
    double cursorRadius = mChartRect.GetSize().Y *.5f;
    float indicatorY = mChartRect.Min.Y + cursorRadius;
    float fontSize = mChartFontInfo.Size;
    FLinearColor chartColor = FLinearColor( inbetweenerTag->GetChartColor() );
    FLinearColor inbetweenColor = FLinearColor( inbetweenerTag->GetInbetweenColor() );
    FLinearColor blackColor = FLinearColor( 0.0f, 0.0f, 0.0f, 1.0f );
    FLinearColor greyColor  = FLinearColor( 0.5f, 0.5f, 0.5f, 1.0f );
    FLinearColor whiteColor = FLinearColor( 1.0f, 1.0f, 1.0f, 1.0f );
    uint32 sourceDrawingIndex = iBreakdown->GetSourceDrawingIndex();
    uint32 targetDrawingIndex = iBreakdown->GetTargetDrawingIndex();
    FInbetweenerDrawing* sourceDrawing = inbetweenerTag->GetDrawing( sourceDrawingIndex );
    FInbetweenerDrawing* targetDrawing = inbetweenerTag->GetDrawing( targetDrawingIndex );
    FVector2D texCoords[3] = { iHUDBezier->GetPoints()[0].GetPosition()
                             , iHUDBezier->GetPoints()[1].GetPosition()
                             , iHUDBezier->GetPoints()[2].GetPosition() };
    FVector2D hudCoords[3] = { TextureToHUD( FVector2D( texCoords[0].X, texCoords[0].Y ) )
                             , TextureToHUD( FVector2D( texCoords[1].X, texCoords[1].Y ) )
                             , TextureToHUD( FVector2D( texCoords[2].X, texCoords[2].Y ) ) };
    const UFont* font = Cast<UFont>(mChartFontInfo.FontObject);

    // force inbetween opacity
    inbetweenColor.A = 1.0f;

    // chart quadratic bezier line
    {
        DrawPrimitiveBezierQuadratic( iParams
                                    , hudCoords[0]
                                    , hudCoords[1]
                                    , hudCoords[2]
                                    , 24
                                    , chartColor
                                    , 2.0f );
    }

    // vertical lines
    for( uint32 i = 0; i < iBreakdown->GetDrawingCount(); i++ )
    {
        FInbetweenerChart::Inbetween* inbetween = &iBreakdown->GetChart()->GetInbetweenBuffer()[i];
        float indicatorX = mChartRect.Min.X + ( inbetween->GetSpacing() * mChartRect.GetSize().X );
        double quadraticT = iHUDBezier->GetQuadraticT( inbetween->GetSpacing() );
        FVector2D texIndicatorPosition = ::ULIS::QuadraticBezierPointAtParameter( FVector2D( texCoords[0].X, texCoords[0].Y ),
                                                                                  FVector2D( texCoords[1].X, texCoords[1].Y ),
                                                                                  FVector2D( texCoords[2].X, texCoords[2].Y ),
                                                                                  quadraticT );
        FVector2D texIndicatorTangent = ::ULIS::QuadraticBezierTangentAtParameter( FVector2D( texCoords[0].X, texCoords[0].Y ),
                                                                                   FVector2D( texCoords[1].X, texCoords[1].Y ),
                                                                                   FVector2D( texCoords[2].X, texCoords[2].Y ),
                                                                                   quadraticT );
        if( texIndicatorTangent.SquaredLength() )
        {
            texIndicatorTangent.Normalize();

            FVector2D texIndicatorPerpendicular = FVector2D( -texIndicatorTangent.Y, texIndicatorTangent.X );

            float lengthFactor = ( ( inbetween->GetSpacing() == 0.0f ) || ( inbetween->GetSpacing() == 1.0f ) ) ? 1.0f : 0.6f;
            FVector2D hudIndicatorPosition = WorldPointToHUD( texIndicatorPosition );
            FVector2D hudIndicatorTangent = WorldVectorToHUD( texIndicatorPosition, texIndicatorTangent );
            FVector2D hudIndicatorPerpendicular = FVector2D( -hudIndicatorTangent.Y, hudIndicatorTangent.X );
            bool hovered = ( inbetween == mChartTool->GetHoveredInbetween() );
            bool current = ( inbetween->GetCellIndex() == iRenderedCellIndex );

             // Note: "* 0.1f" helps positionning the circle surrounding the numbers a bit away from the indicator
            FVector2D texFrameInfoPosition = FVector2D( texIndicatorPosition.X + ( texIndicatorPerpendicular.X * 1.1f * ( FONT_SIZE + ( BREAKDOWN_INDICATOR_RADIUS ) ) )
                                                      , texIndicatorPosition.Y + ( texIndicatorPerpendicular.Y * 1.1f * ( FONT_SIZE + ( BREAKDOWN_INDICATOR_RADIUS ) ) ) );
            FText glyphText = FText::AsNumber( iBreakdown->GetSourceDrawingIndex() + i + 1 );
            FVector2D texFrameNumberPosition = FVector2D::ZeroVector;
            UE::Slate::FDeprecateVector2DResult glyphMesure;
            int32 glyphW, glyphH;

            glyphMesure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure ( glyphText.ToString()
                                                                                                   , mChartFontInfo
                                                                                                   , 1.0f );
            glyphW = glyphMesure.X;
            glyphH = glyphMesure.Y;

            hudIndicatorPerpendicular.Normalize();

            if( ( ( inbetween->GetSpacing() == 0.0f ) && iDrawSourceIndicator ) || ( inbetween->GetSpacing() == 1.0f ) )
            {
                FVector2D hudFrameInfoPosition = hudIndicatorPosition + ( 1.1f * hudIndicatorPerpendicular * ( BREAKDOWN_INDICATOR_RADIUS + FONT_SIZE ) );
                FVector2D hudFrameNumberPosition = FVector2D( hudFrameInfoPosition.X - ( glyphW    * 0.5f )
                                                            , hudFrameInfoPosition.Y - ( FONT_SIZE * 0.5f ) );
                FCanvasTextItem textItem = FCanvasTextItem( FVector2D( hudFrameNumberPosition.X
                                                                     , hudFrameNumberPosition.Y )
                                                          , glyphText
                                                          , mChartFontInfo
                                                          , chartColor );


                if( ( ( inbetween->GetSpacing() == 0.0f ) && prevBreakdown )
                 || ( ( inbetween->GetSpacing() == 1.0f ) && nextBreakdown ) )
                {
                    FVector2D lineP0 = FVector2D ( hudFrameNumberPosition.X         , hudFrameNumberPosition.Y + FONT_SIZE + 2 );
                    FVector2D lineP1 = FVector2D ( hudFrameNumberPosition.X + glyphW, hudFrameNumberPosition.Y + FONT_SIZE + 2 );

                    // underline
                    DrawPrimitiveLineOutlined( iParams, lineP0, lineP1, chartColor, 1.0f );
                }
                else
                {
                    FVector2D circleCenter = FVector2D ( hudFrameInfoPosition.X, hudFrameInfoPosition.Y );

                    DrawPrimitiveCircle( iParams, circleCenter, FONT_SIZE, chartColor, 1.0f );
                }

                // draw indicator
                DrawPrimitiveLineOutlined( iParams
                                         , FVector2D( hudIndicatorPosition.X + ( hudIndicatorPerpendicular.X * BREAKDOWN_INDICATOR_RADIUS )
                                                    , hudIndicatorPosition.Y + ( hudIndicatorPerpendicular.Y * BREAKDOWN_INDICATOR_RADIUS ) )
                                         , FVector2D( hudIndicatorPosition.X - ( hudIndicatorPerpendicular.X * BREAKDOWN_INDICATOR_RADIUS )
                                                    , hudIndicatorPosition.Y - ( hudIndicatorPerpendicular.Y * BREAKDOWN_INDICATOR_RADIUS ) )
                                         , chartColor
                                         , 1.0f );

                if( current )
                {
                    textItem.EnableShadow( blackColor );
                }

                iParams.mCanvas->DrawItem( textItem );
            }

            if ( ( inbetween->GetSpacing() > 0.0f ) && ( inbetween->GetSpacing() < 1.0f ) )
            {
                FVector2D hudFrameInfoPosition = hudIndicatorPosition + ( 1.1f * hudIndicatorPerpendicular * ( INBETWEENER_INDICATOR_RADIUS + FONT_SIZE ) );
                FVector2D hudFrameNumberPosition = FVector2D( hudFrameInfoPosition.X - ( glyphW * 0.5f )
                                                            , hudFrameInfoPosition.Y - ( glyphH * 0.5f ) );
                FCanvasTextItem textItem = FCanvasTextItem( FVector2D( hudFrameNumberPosition.X
                                                                     , hudFrameNumberPosition.Y )
                                                          , glyphText
                                                          , mChartFontInfo
                                                          , hovered ? iHcColor : inbetweenColor );

                // draw indicator
                DrawPrimitiveLineOutlined( iParams
                                         , FVector2D( hudIndicatorPosition.X + ( hudIndicatorPerpendicular.X * INBETWEENER_INDICATOR_RADIUS )
                                                    , hudIndicatorPosition.Y + ( hudIndicatorPerpendicular.Y * INBETWEENER_INDICATOR_RADIUS ) )
                                         , FVector2D( hudIndicatorPosition.X - ( hudIndicatorPerpendicular.X * INBETWEENER_INDICATOR_RADIUS )
                                                    , hudIndicatorPosition.Y - ( hudIndicatorPerpendicular.Y * INBETWEENER_INDICATOR_RADIUS ) )
                                         , hovered ? iHcColor : inbetweenColor
                                         , hovered ? 2.0f: 1.0f );

                if( current )
                {
                    textItem.EnableShadow( blackColor );
                }

                iParams.mCanvas->DrawItem( textItem );

            }
        }
    }

    if( mChartTool->GetEditionMode() == eVectorChartEditionMode::Reshape )
    {
        DrawPrimitiveLineOutlined( iParams, hudCoords[0], hudCoords[1], iFgColor, 1.0f );
        DrawPrimitiveLineOutlined( iParams, hudCoords[1], hudCoords[2], iFgColor, 1.0f );

        for( uint32 i = 0; i < 3; i++ )
        {
            DrawPrimitiveHandle( iParams, hudCoords[i], 3.0f, iFgColor, iBgColor );
        }
    }
}

void
FOdysseyPainterEditorVectorChartToolHUD::DrawHUD( const FOdysseyHUDElement::FDrawHUDParams& iParams )
{
    mCurrentHUDParams = iParams;

    if (!mBaseTool->GetWorkingCell() || !mBaseTool->GetWorkingCell()->GetScene())
        return;

    FColor& fg = FOdysseyVectorHUD::GetForegroundColor();
    FColor& bg = FOdysseyVectorHUD::GetBackgroundColor();
    FColor& hc = FOdysseyVectorHUD::GetHighlightColor();
    FLinearColor fgColor = FLinearColor( fg );
    FLinearColor bgColor = FLinearColor( bg );
    FLinearColor hcColor = FLinearColor( hc );
    uint64 hudFlags = mChartTool->GetEditor()->GetVectorHUDFlags();
    uint32 cellIndex = mBaseTool->GetWorkingCell()->GetIndex();

    // Draw default
    // -> nothing in object mode.
    // -> vertices and segments in vertex mode.
    // -> inbetweens in inbetween mode.
    //FOdysseyPainterEditorVectorBaseToolHUD::Draw( iBLContext, iScene );

    if( hudFlags & FOdysseyVectorHUD::HUD_MODE_INBETWEEN )
    {
        for( FInbetweenerBreakdown* breakdown : mBreakdownList )
        {
            FInbetweenerBreakdown* prevBreakdown = breakdown->GetPrevBreakdown();

            breakdown->GetInbetweenerTag()->GetOwner()->LockDrawing();

            DrawBreakdown( iParams
                         , breakdown
                         , FLinearColor( 0.5f, 0.5f, 0.5f, 1.0f )
                         , FLinearColor( 1.0f, 0.5f, 0.5f, 1.0f )
                         , FOdysseyVectorHUD::HUD_BREAKDOWN_SOURCE
                         | FOdysseyVectorHUD::HUD_BREAKDOWN_INBETWEEN
                         //| HUD_INBETWEEN_FADEFROMTARGET
                         | FOdysseyVectorHUD::HUD_BREAKDOWN_TARGET );

            if( mChartTool->ChartType == eChartType::Full )
            {
                DrawBreakdownChart( iParams
                                  , fgColor
                                  , bgColor
                                  , hcColor
                                  , breakdown
                                  , breakdown->GetChart()->GetHUDBezier()
                                  , mBaseTool->GetWorkingCell()->GetIndex()
                                  , prevBreakdown ? false : true );
            }

            if( mChartTool->ChartType == eChartType::Partial )
            {
                DrawBreakdownChart( iParams
                                  , fgColor
                                  , bgColor
                                  , hcColor
                                  , breakdown
                                  , breakdown->GetChart()->GetHUDBezier()
                                  , mBaseTool->GetWorkingCell()->GetIndex()
                                  , true );
            }

           breakdown->GetInbetweenerTag()->GetOwner()->UnlockDrawing();
        }
    }

    // invisible plane will get mouse events
    DrawDummyPlane( iParams );

    //DrawModifierInfo( iParams );
}

void
FOdysseyPainterEditorVectorChartToolHUD::Draw( BLContext* iBLContext )
{
}

FInbetweenerChart::Inbetween*
FOdysseyPainterEditorVectorChartToolHUD::PickInbetween( double iWorldX
                                                      , double iWorldY )
{
    FInbetweenerChart::Inbetween* closestInbetween = nullptr;
    double minDistance = DBL_MAX;

    for( FInbetweenerBreakdown* breakdown : mBreakdownList )
    {
        FOdysseyVectorTagInbetweener* inbetweenerTag = breakdown->GetInbetweenerTag();
        FInbetweenerChart* chart = breakdown->GetChart();
        FInbetweenerChart::HUDBezier* HUDBezier = chart->GetHUDBezier();

        for( uint32 i = 1; i < breakdown->GetDrawingCount() - 1; i++ )
        {
            FInbetweenerChart::Inbetween* inbetween = &breakdown->GetChart()->GetInbetweenBuffer()[i];
            FVector2D indicatorPosition = ::ULIS::QuadraticBezierPointAtParameter( HUDBezier->GetPoints()[0].GetPosition(),
                                                                                   HUDBezier->GetPoints()[1].GetPosition(),
                                                                                   HUDBezier->GetPoints()[2].GetPosition(),
                                                                                   chart->GetHUDBezier()->GetQuadraticT( inbetween->GetSpacing() ) );
            double distance = FVector2D( iWorldX - indicatorPosition.X
                                       , iWorldY - indicatorPosition.Y ).Length();

            if( distance < ( BREAKDOWN_INDICATOR_RADIUS + ( FONT_SIZE * 0.5f ) ) )
            {
                if( distance < minDistance )
                {
                    closestInbetween = inbetween;

                    minDistance = distance;
                }
            }
        }
    }

    return closestInbetween;
}

FInbetweenerChart::HUDBezier::Point*
FOdysseyPainterEditorVectorChartToolHUD::PickBezierPoint( double iWorldX
                                                        , double iWorldY
                                                        , double iRadius )
{
    for( FInbetweenerBreakdown* breakdown : mBreakdownList )
    {
        FOdysseyVectorTagInbetweener* inbetweenerTag = breakdown->GetInbetweenerTag();
        FInbetweenerChart* chart = breakdown->GetChart();
        FInbetweenerChart::HUDBezier* HUDBezier = chart->GetHUDBezier();

        for( uint32 i = 0; i < 3; i++ )
        {
            if( FVector2D( iWorldX - HUDBezier->GetPoints()[i].GetPosition().X
                         , iWorldY - HUDBezier->GetPoints()[i].GetPosition().Y ).Length() < iRadius )
            {
                return &HUDBezier->GetPoints()[i];
            }
        }
    }

    return nullptr;
}

FInbetweenerBreakdown*
FOdysseyPainterEditorVectorChartToolHUD::PickBreakdown( double iWorldX
                                                      , double iWorldY
                                                      , double iRadius )
{
    for( FInbetweenerBreakdown* breakdown : mBreakdownList )
    {
        FOdysseyVectorTagInbetweener* inbetweenerTag = breakdown->GetInbetweenerTag();
        FInbetweenerChart* chart = breakdown->GetChart();
        FInbetweenerChart::HUDBezier* HUDBezier = chart->GetHUDBezier();

        double t = FOdysseyVector::QuadraticBezierHitTest( FVector2D ( iWorldX, iWorldY )
                                                         , HUDBezier->GetPoints()[0].GetPosition()
                                                         , HUDBezier->GetPoints()[1].GetPosition()
                                                         , HUDBezier->GetPoints()[2].GetPosition()
                                                         , 24
                                                         , iRadius );

        if( ( t > 0.0f ) && ( t < 1.0f ) )
        {
            return breakdown;
        }
    }

    return nullptr;
}

void
FOdysseyPainterEditorVectorChartToolHUD::MoveInbetween( FOdysseyVectorTagInbetweener* iInbetweenerTag
                                                      , FInbetweenerChart::Inbetween* iInbetween
                                                      , double iWorldX
                                                      , double iWorldY
                                                      , bool iRelative )
{
    double newSpacing = ( iWorldX - mChartRect.Min.X ) / mChartRect.GetSize().X;

    iInbetweenerTag->MoveInbetween( iInbetween, newSpacing, iRelative );
}

#undef LOCTEXT_NAMESPACE
