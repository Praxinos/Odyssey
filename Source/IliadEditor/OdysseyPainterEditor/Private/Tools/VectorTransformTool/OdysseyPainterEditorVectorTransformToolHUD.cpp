// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Tools/VectorTransformTool/OdysseyPainterEditorVectorTransformToolHUD.h"
#include "OdysseyPainterEditor.h"
// Vector engine
#include "OdysseyVector.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorLayer.h"
#include "OdysseyVectorTagInbetweener.h"
#include "OdysseyVectorCell.h"
#include "SOdysseyViewport.h"
#include "FOdysseySceneViewport.h"

#define LOCTEXT_NAMESPACE "PainterEditor"

FOdysseyPainterEditorVectorTransformToolHUD::~FOdysseyPainterEditorVectorTransformToolHUD()
{
}

FOdysseyPainterEditorVectorTransformToolHUD::FOdysseyPainterEditorVectorTransformToolHUD( UOdysseyPainterEditorVectorTransformTool* iTransformTool )
    : FOdysseyPainterEditorVectorBaseToolHUD( iTransformTool )
    , mFlags( 0 )
    , mCenterGizmo( true )
    , mShowSelectionBox( true )
    , mShowSelectionIfEmpty ( false )
{
    mTransformTool = iTransformTool;

    mShowSelectionIfEmpty = true;
}

uint32
FOdysseyPainterEditorVectorTransformToolHUD::GetFlags()
{
    return mFlags;
}

void
FOdysseyPainterEditorVectorTransformToolHUD::SetCenterGizmo( bool iCenterGizmo )
{
    mCenterGizmo = iCenterGizmo;
}

void
FOdysseyPainterEditorVectorTransformToolHUD::ShowSelectionBox( bool iShowSelectionBox )
{
    mShowSelectionBox = iShowSelectionBox;
}

void
FOdysseyPainterEditorVectorTransformToolHUD::OnMouseHover( const FOdysseyPoint& iPointInTexture )
{
    FOdysseyPainterEditorVectorBaseToolHUD::SetCursorPosition( iPointInTexture.x, iPointInTexture.y );

    Pick( iPointInTexture.x, iPointInTexture.y );
}

static void
GetWorldGizmo( FSelectionBox& iSelectionBox
             , FVector2D& iGizmo
             , FVector2D& oWorldPosition
             , FVector2D& oWorldXAxisStart
             , FVector2D& oWorldYAxisStart
             , FVector2D& oWorldXAxisLength
             , FVector2D& oWorldYAxisLength  )
{
    BLPoint worldGizmo = iSelectionBox.worldMatrix.map_point( iGizmo.X, iGizmo.Y );
    BLPoint worldXAxis = iSelectionBox.worldMatrix.map_vector( 1.0f, 0.0f );
    BLPoint worldYAxis = iSelectionBox.worldMatrix.map_vector( 0.0f, 1.0f );
    FVector2D XAxis = FVector2D( worldXAxis.x, worldXAxis.y );
    FVector2D YAxis = FVector2D( worldYAxis.x, worldYAxis.y );

    oWorldPosition = FVector2D( worldGizmo.x, worldGizmo.y );

    if( XAxis.SquaredLength() )
    {
        XAxis.Normalize();
        oWorldXAxisStart  = FVector2D( worldGizmo.x, worldGizmo.y )/* + ( XAxis * FOdysseyPainterEditorVectorTransformToolHUD::GIZMO_RADIUS )*/;
        //oWorldXAxisLength = XAxis * FOdysseyPainterEditorVectorTransformToolHUD::AXIS_LENGTH;
        oWorldXAxisLength = XAxis;
    }

    if( YAxis.SquaredLength() )
    {
        YAxis.Normalize();
        oWorldYAxisStart  = FVector2D( worldGizmo.x, worldGizmo.y )/* + ( YAxis * FOdysseyPainterEditorVectorTransformToolHUD::GIZMO_RADIUS )*/;
        //oWorldYAxisLength = YAxis * FOdysseyPainterEditorVectorTransformToolHUD::AXIS_LENGTH;
        oWorldYAxisLength = YAxis;
    }
}

typedef struct _FSelectionBoxScaler
{
    BLPoint position;
    uint32 flag;
}
FSelectionBoxScaler;

static void
GetWorldScalers( FSelectionBox& iSelectionBox, FSelectionBoxScaler iScaler[4] )
{
    BLPoint handle[4] = { iSelectionBox.worldMatrix.map_point( iSelectionBox.rect.Min.X, iSelectionBox.rect.Min.Y )
                        , iSelectionBox.worldMatrix.map_point( iSelectionBox.rect.Max.X, iSelectionBox.rect.Min.Y )
                        , iSelectionBox.worldMatrix.map_point( iSelectionBox.rect.Max.X, iSelectionBox.rect.Max.Y )
                        , iSelectionBox.worldMatrix.map_point( iSelectionBox.rect.Min.X, iSelectionBox.rect.Max.Y ) };

    iScaler[0].position = handle[0];
    iScaler[0].flag     = FOdysseyPainterEditorVectorTransformToolHUD::PICK_SCALER_TOPLEFT;
    iScaler[1].position = handle[1];
    iScaler[1].flag     = FOdysseyPainterEditorVectorTransformToolHUD::PICK_SCALER_TOPRIGHT;
    iScaler[2].position = handle[2];
    iScaler[2].flag     = FOdysseyPainterEditorVectorTransformToolHUD::PICK_SCALER_BOTTOMRIGHT;
    iScaler[3].position = handle[3];
    iScaler[3].flag     = FOdysseyPainterEditorVectorTransformToolHUD::PICK_SCALER_BOTTOMLEFT;
}

void
FOdysseyPainterEditorVectorTransformToolHUD::DrawScalers( const FOdysseyHUDElement::FDrawHUDParams& iParams )
{
    FLinearColor fgColor = FLinearColor( FOdysseyVectorHUD::GetForegroundColor() );
    FLinearColor bgColor = FLinearColor( FOdysseyVectorHUD::GetBackgroundColor() );
    FLinearColor hcColor = FLinearColor( FOdysseyVectorHUD::GetHighlightColor() );
    double scalingRatioX = mSelectionBox.aabb ? mTransformTool->GetScalingRatioX() : 1.0f;
    double scalingRatioY = mSelectionBox.aabb ? mTransformTool->GetScalingRatioY() : 1.0f;
    FSelectionBoxScaler texScaler[4];

    GetWorldScalers( mSelectionBox, texScaler);



    for( int i = 0; i < 4; i++ )
    {
        // this is a small fix to resolve an inconsistency between the handle that is picked and the handle
        // that is highlighted, uniquely when the selection box is AABB (multiple objects are selected or
        // the world option is forced )
        int handleIndex = ( i + ( ( scalingRatioX < 0.0f ) ? 1 : 0 )
                              + ( ( scalingRatioY < 0.0f ) ? 1 : 0 ) ) % 4;

        FLinearColor scalerColor = ( mFlags & texScaler[handleIndex].flag ) ? hcColor : fgColor;
        FVector2D hudCoords = iParams.mTextureToHUD.Execute( FVector2D( texScaler[i].position.x
                                                                      , texScaler[i].position.y ) );

        DrawPrimitiveHandle( iParams, hudCoords, SCALER_RADIUS, scalerColor, bgColor );
    }
}

void
FOdysseyPainterEditorVectorTransformToolHUD::DrawGizmo( const FOdysseyHUDElement::FDrawHUDParams& iParams )
{
    FLinearColor fgColor = FLinearColor( FOdysseyVectorHUD::GetForegroundColor() );
    FLinearColor bgColor = FLinearColor( FOdysseyVectorHUD::GetBackgroundColor() );
    FLinearColor hcColor = FLinearColor( FOdysseyVectorHUD::GetHighlightColor() );
    FLinearColor gizmoColor = ( mFlags & PICK_ZAXIS ) ? hcColor : fgColor;
    FLinearColor xAxisColor = ( mFlags & PICK_XAXIS ) ? hcColor : fgColor;
    FLinearColor yAxisColor = ( mFlags & PICK_YAXIS ) ? hcColor : fgColor;
    FVector2D worldXAxisStart = FVector2D::ZeroVector;
    FVector2D worldYAxisStart = FVector2D::ZeroVector;
    FVector2D worldXAxisVector = FVector2D::ZeroVector;
    FVector2D worldYAxisVector = FVector2D::ZeroVector;
    FVector2D worldGizmo = FVector2D::ZeroVector;
    FVector2D hudXAxisStart;
    FVector2D hudYAxisStart;
    FVector2D hudXAxisVector;
    FVector2D hudYAxisVector;
    FVector2D hudCoords;

    GetWorldGizmo( mSelectionBox
                 , mGizmo
                 , worldGizmo
                 , worldXAxisStart
                 , worldYAxisStart
                 , worldXAxisVector
                 , worldYAxisVector );

    hudCoords = WorldPointToHUD( FVector2D( worldGizmo.X, worldGizmo.Y ) );
    hudXAxisStart = WorldPointToHUD( FVector2D( worldXAxisStart.X, worldXAxisStart.Y ) );
    hudYAxisStart = WorldPointToHUD( FVector2D( worldYAxisStart.X, worldYAxisStart.Y ) );
    hudXAxisVector = WorldVectorToHUD( hudXAxisStart
                                     , FVector2D( worldXAxisVector.X
                                                , worldXAxisVector.Y ) );
    hudYAxisVector = WorldVectorToHUD( hudYAxisStart
                                     , FVector2D( worldYAxisVector.X
                                                , worldYAxisVector.Y ) );

    hudXAxisVector.Normalize();
    hudXAxisStart  += ( hudXAxisVector * FOdysseyPainterEditorVectorTransformToolHUD::GIZMO_RADIUS );
    hudXAxisVector *= FOdysseyPainterEditorVectorTransformToolHUD::AXIS_LENGTH;

    hudYAxisVector.Normalize();
    hudYAxisStart  += ( hudYAxisVector * FOdysseyPainterEditorVectorTransformToolHUD::GIZMO_RADIUS );
    hudYAxisVector *= FOdysseyPainterEditorVectorTransformToolHUD::AXIS_LENGTH;

    // Central circle
    DrawPrimitiveHandle( iParams
                       , hudCoords
                       , FOdysseyPainterEditorVectorTransformToolHUD::GIZMO_RADIUS
                       , gizmoColor
                       , bgColor );
/*
    iBLContext->set_fill_style( gizmoColor );
    iBLContext->fill_circle( worldGizmo.X, worldGizmo.Y, GIZMO_RADIUS );
    iBLContext->set_stroke_width( 1.0f );
    iBLContext->set_stroke_style( bgColor );
    iBLContext->stroke_circle( worldGizmo.X, worldGizmo.Y, GIZMO_RADIUS );
*/
    // Axises
    DrawPrimitiveLine( iParams, hudXAxisStart, hudXAxisStart + hudXAxisVector, bgColor, 2.0f );
    DrawPrimitiveLine( iParams, hudYAxisStart, hudYAxisStart + hudYAxisVector, bgColor, 2.0f );

    DrawPrimitiveLine( iParams, hudXAxisStart, hudXAxisStart + hudXAxisVector, xAxisColor, 1.0f );
    DrawPrimitiveLine( iParams, hudYAxisStart, hudYAxisStart + hudYAxisVector, yAxisColor, 1.0f );
}

uint32
FOdysseyPainterEditorVectorTransformToolHUD::Pick( double iWorldX, double iWorldY )
{
    uint32 newFlags = 0;

    //mFlags &= (~PICK_CHANGED);
    mFlags = 0;

    if( mSelectionBox.rect.GetArea() )
    {
        newFlags = PickGizmo( iWorldX, iWorldY );

        if( newFlags == 0 )
        {
            newFlags = PickScalers( iWorldX, iWorldY );

            if( newFlags == 0 )
            {
                newFlags = PickSelectionBox( iWorldX, iWorldY );
            }
        }
    }

    mFlags = newFlags | ( ( mFlags != newFlags ) ? PICK_CHANGED : 0 );

    return mFlags;
}

uint32
FOdysseyPainterEditorVectorTransformToolHUD::PickScalers( double iWorldX, double iWorldY )
{
    uint32 newFlags = 0;
    FSelectionBoxScaler scaler[4];

    GetWorldScalers( mSelectionBox, scaler );

    for( int i = 0; i < 4; i++ )
    {
        double distToScaler = FVector2D( iWorldX - scaler[i].position.x
                                       , iWorldY - scaler[i].position.y ).Length();

        if( distToScaler < mTransformTool->PickingRadius )
        {
            newFlags = scaler[i].flag;
        }
    }

    return newFlags;
}

uint32
FOdysseyPainterEditorVectorTransformToolHUD::PickSelectionBox( double iWorldX, double iWorldY )
{
    BLPoint localPt = mSelectionBox.inverseWorldMatrix.map_point( iWorldX, iWorldY );
    uint32 newFlags = 0;

    // inside = translate
    if( mSelectionBox.rect.IsInsideOrOn( FVector2D( localPt.x, localPt.y ) ) )
    {
        newFlags = PICK_TRANSLATE;
    }
    // outside = rotate
    else
    {
        newFlags = PICK_ROTATE;
    }

    return newFlags;
}

uint32
FOdysseyPainterEditorVectorTransformToolHUD::PickGizmo( double iWorldX, double iWorldY )
{
    FVector2D worldGizmo = FVector2D::ZeroVector;
    FVector2D worldXAxisStart = FVector2D::ZeroVector;
    FVector2D worldYAxisStart = FVector2D::ZeroVector;
    FVector2D worldXAxisVector = FVector2D::ZeroVector;
    FVector2D worldYAxisVector = FVector2D::ZeroVector;
    double distToXAxis = DBL_MAX;
    double distToYAxis = DBL_MAX;
    FVector2D toPivot = FVector2D::ZeroVector;
    uint32 newFlags = 0;
    FVector2D hudMouse;
    FVector2D hudGizmo;
    FVector2D hudXAxisStart;
    FVector2D hudYAxisStart;
    FVector2D hudXAxisVector;
    FVector2D hudYAxisVector;

    GetWorldGizmo( mSelectionBox
                 , mGizmo
                 , worldGizmo
                 , worldXAxisStart
                 , worldYAxisStart
                 , worldXAxisVector
                 , worldYAxisVector );

    hudMouse = WorldPointToHUD( FVector2D( iWorldX, iWorldY ) );
    hudGizmo = WorldPointToHUD( FVector2D( worldGizmo.X, worldGizmo.Y ) );
    hudXAxisStart = WorldPointToHUD( FVector2D( worldXAxisStart.X, worldXAxisStart.Y ) );
    hudYAxisStart = WorldPointToHUD( FVector2D( worldYAxisStart.X, worldYAxisStart.Y ) );
    hudXAxisVector = WorldVectorToHUD( hudXAxisStart
                                     , FVector2D( worldXAxisVector.X
                                                , worldXAxisVector.Y ) );
    hudYAxisVector = WorldVectorToHUD( hudYAxisStart
                                     , FVector2D( worldYAxisVector.X
                                                , worldYAxisVector.Y ) );

    hudXAxisVector.Normalize();
    hudXAxisStart  += ( hudXAxisVector *FOdysseyPainterEditorVectorTransformToolHUD::GIZMO_RADIUS );
    hudXAxisVector *= FOdysseyPainterEditorVectorTransformToolHUD::AXIS_LENGTH;

    hudYAxisVector.Normalize();
    hudYAxisStart  += ( hudYAxisVector *FOdysseyPainterEditorVectorTransformToolHUD::GIZMO_RADIUS );
    hudYAxisVector *= FOdysseyPainterEditorVectorTransformToolHUD::AXIS_LENGTH;


    toPivot = FVector2D( hudGizmo.X - hudMouse.X, hudGizmo.Y - hudMouse.Y );

    if( toPivot.Length() < mTransformTool->PickingRadius )
    {
        newFlags = PICK_ZAXIS;
    }
    else
    {
        FOdysseyVector::DistanceToSegment( FVector2D( hudMouse.X, hudMouse.Y )
                                         , FVector2D( hudXAxisStart.X
                                                    , hudXAxisStart.Y )
                                         , FVector2D( hudXAxisStart.X + hudXAxisVector.X
                                                    , hudXAxisStart.Y + hudXAxisVector.Y )
                                         , distToXAxis );

        if( distToXAxis < mTransformTool->PickingRadius )
        {
            newFlags = PICK_XAXIS;
        }

        FOdysseyVector::DistanceToSegment( FVector2D( hudMouse.X, hudMouse.Y )
                                         , FVector2D( hudYAxisStart.X
                                                    , hudYAxisStart.Y )
                                         , FVector2D( hudYAxisStart.X + hudYAxisVector.X
                                                    , hudYAxisStart.Y + hudYAxisVector.Y )
                                         , distToYAxis );

        if( distToYAxis < mTransformTool->PickingRadius )
        {
            newFlags = PICK_YAXIS;
        }
    }

    return newFlags;
}

FVector2D&
FOdysseyPainterEditorVectorTransformToolHUD::GetGizmo()
{
    return mGizmo;
}

void
FOdysseyPainterEditorVectorTransformToolHUD::SetGizmo( double iLocalX, double iLocalY )
{
    mGizmo.X = iLocalX;
    mGizmo.Y = iLocalY;
}

void
FOdysseyPainterEditorVectorTransformToolHUD::CenterGizmo()
{
    SetGizmo( mSelectionBox.rect.Min.X + ( mSelectionBox.rect.GetSize().X * 0.5f )
            , mSelectionBox.rect.Min.Y + ( mSelectionBox.rect.GetSize().Y * 0.5f ) );
}

void
FOdysseyPainterEditorVectorTransformToolHUD::Reset( )
{
    uint64 hudFlags = mTransformTool->GetEditor()->GetVectorHUDFlags();

    if( hudFlags & FOdysseyVectorHUD::HUD_MODE_INBETWEEN )
    {
        UpdateSelectionInbetweenMode( true );
    }

    UpdateSelectionBox( mTransformTool->World, mTransformTool->GetEditor()->GetVectorHUDFlags() );

    if( mCenterGizmo )
    {
        CenterGizmo();
    }
}

void
FOdysseyPainterEditorVectorTransformToolHUD::DrawHUD( const FOdysseyHUDElement::FDrawHUDParams& iParams )
{
    mCurrentHUDParams = iParams;

    if (!mBaseTool->GetWorkingCell() || !mBaseTool->GetWorkingCell()->GetScene())
        return;

    FLinearColor fgColor = FLinearColor( FOdysseyVectorHUD::GetForegroundColor() );
    FLinearColor bgColor = FLinearColor( FOdysseyVectorHUD::GetBackgroundColor() );
    FLinearColor hcColor = FLinearColor( FOdysseyVectorHUD::GetHighlightColor() );
    uint64 hudFlags = mTransformTool->GetEditor()->GetVectorHUDFlags();

    // Draw default
    // -> nothing in object mode.
    // -> vertices and segments in vertex mode.
    // -> inbetweens in inbetween mode.
    if( hudFlags & FOdysseyVectorHUD::HUD_MODE_VERTEX )
    {
        FOdysseyPainterEditorVectorBaseToolHUD::DrawHUD( iParams );
    }

    if( hudFlags & FOdysseyVectorHUD::HUD_MODE_INBETWEEN )
    {
        for( FInbetweenerBreakdown* breakdown : mSelectedBreakdownList )
        {
            DrawInbetweens( iParams
                          , breakdown
                          , mTransformTool->ShowInbetweens
                          , 0
                          , 0 );
        }
    }

    if( mSelectionBox.rect.GetArea() )
    {
        BLMatrix2D worldMatrix = mSelectionBox.worldMatrix;

        if( mShowSelectionBox )
        {
            DrawSelectionBox( iParams, fgColor, bgColor, hcColor, hudFlags );

            DrawScalers( iParams );
        }

        DrawGizmo( iParams );
    }

    // invisible plane will get mouse events
    DrawDummyPlane( iParams );
}

void
FOdysseyPainterEditorVectorTransformToolHUD::Draw( BLContext* iBLContext )
{
}

#undef LOCTEXT_NAMESPACE
