// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Tools/VectorCutTool/OdysseyPainterEditorVectorCutToolHUD.h"
#include "OdysseyPainterEditor.h"
// Vector engine
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorLayer.h"
#include "OdysseyVectorCell.h"

// for 3D HUDs
#include "CanvasTypes.h"
//#include "Engine/Texture.h"
//#include "Input/OdysseyPoint.h"
//#include "OdysseyHUDElement.h"
//#include "TextureResource.h"

#define LOCTEXT_NAMESPACE "PainterEditor"

FOdysseyPainterEditorVectorCutToolHUD::~FOdysseyPainterEditorVectorCutToolHUD()
{
}

FOdysseyPainterEditorVectorCutToolHUD::FOdysseyPainterEditorVectorCutToolHUD( UOdysseyPainterEditorVectorCutTool* iSelectionTool )
    : FOdysseyPainterEditorVectorBaseToolHUD( iSelectionTool )
{
    mCutTool = iSelectionTool;
}

void
FOdysseyPainterEditorVectorCutToolHUD::Load()
{
    FOdysseyVectorGroupPaint* scene = mCutTool->GetWorkingCell()->GetScene();
    uint32 width = scene->GetLayer()->GetWidth();
    uint32 height = scene->GetLayer()->GetHeight();

    mBLSelectionMask.create( width, height, BL_FORMAT_A8 );

    mBLSelectionContext.begin( mBLSelectionMask );

    FOdysseyPainterEditorVectorBaseToolHUD::Load();
}

void
FOdysseyPainterEditorVectorCutToolHUD::Unload()
{
    mBLSelectionContext.end();
}

void
FOdysseyPainterEditorVectorCutToolHUD::Reset()
{
    uint64 hudFlags = mCutTool->GetEditor()->GetVectorHUDFlags();

    if( hudFlags & FOdysseyVectorHUD::HUD_MODE_INBETWEEN )
    {
        hudFlags &= (~FOdysseyVectorHUD::HUD_MODE_INBETWEEN);

        hudFlags |= FOdysseyVectorHUD::HUD_MODE_OBJECT;
    }

    UpdateSelectionBox( false, hudFlags );
}

BLImage*
FOdysseyPainterEditorVectorCutToolHUD::GetMask()
{
    return &mBLSelectionMask;
}

//3D HUD
void
FOdysseyPainterEditorVectorCutToolHUD::DrawHUD( const FOdysseyHUDElement::FDrawHUDParams& iParams )
{
    mCurrentHUDParams = iParams;

    if (!mBaseTool->GetWorkingCell() || !mBaseTool->GetWorkingCell()->GetScene())
        return;

    FLinearColor fgColor = FLinearColor( FOdysseyVectorHUD::GetForegroundColor() );
    FLinearColor bgColor = FLinearColor( FOdysseyVectorHUD::GetBackgroundColor() );
    FLinearColor hcColor = FLinearColor( FOdysseyVectorHUD::GetHighlightColor() );
    FOdysseyVectorGroupPaint* scene = mCutTool->GetWorkingCell()->GetScene();
    uint64 hudFlags = mCutTool->GetEditor()->GetVectorHUDFlags();

    // Draw object details only in vertex mode
    if( hudFlags & FOdysseyVectorHUD::HUD_MODE_VERTEX )
    {
        DrawHierarchy( iParams
                     , mCutTool->GetWorkingCell()->GetScene()
                     , fgColor
                     , bgColor
                     , hcColor
                     , hudFlags
                     | FOdysseyVectorHUD::HUD_PATH_VERTEX
                     | FOdysseyVectorHUD::HUD_PATH_SEGMENT );
    }

    if( ( hudFlags & FOdysseyVectorHUD::HUD_MODE_OBJECT    )
     || ( hudFlags & FOdysseyVectorHUD::HUD_MODE_INBETWEEN ) )
    {
        if( mCutTool->GetWorkingCell()->GetSelectedObjectList().size() )
        {
            DrawSelectionBox( iParams, fgColor, bgColor, hcColor, hudFlags );
        }
    }

    // TODO
    //DrawSelectionSpace( iBLContext, iScene, hudFlags );

    DrawPickingArea( iParams, fgColor, bgColor, hcColor );

    // invisible plane will get mouse events
    DrawDummyPlane( iParams );

    //FOdysseyHUDElement::DrawHUD( iParams );
}

void
FOdysseyPainterEditorVectorCutToolHUD::DrawSelectionSpace( BLContext* iBLContext
                                                         , uint64 iFlags )
{
    BLPoint topLeft = { 0, 0 };

    mBLSelectionContext.save();

    if( mCutTool->GetWorkingCell()->GetSelectionSpace() )
    {
        FOdysseyVectorGroup* selectionSpace = mCutTool->GetWorkingCell()->GetSelectionSpace();
        FBox2D selectionSpaceBBox = selectionSpace->GetBBox( false, false );
        BLRgba32 strokeColor = { 0x80, 0x80, 0x80, 0xFF };
        BLMatrix2D& worldMatrix = selectionSpace->GetWorldMatrix();

        //iScene->GetEngine()->UseImage( mSelectionMask );

        mBLSelectionContext.set_comp_op( BL_COMP_OP_SRC_COPY );

        mBLSelectionContext.clear_all();
        mBLSelectionContext.set_fill_style( BLRgba32( 0x80FFFFFF ) );
        mBLSelectionContext.fill_rect( 0, 0, mBLSelectionMask.width(), mBLSelectionMask.height() );

        mBLSelectionContext.set_transform( worldMatrix );
        mBLSelectionContext.set_fill_style( BLRgba32( 0x00000000/*0x800000FF*/ ) );
        mBLSelectionContext.fill_rect( selectionSpaceBBox.Min.X, selectionSpaceBBox.Min.Y, selectionSpaceBBox.GetSize().X, selectionSpaceBBox.GetSize().Y );

        //iScene->GetEngine()->UseImage( currentImage );
        // blit with current renderer
        iBLContext->blit_image( topLeft, mBLSelectionMask );
    }

    mBLSelectionContext.restore();
}

void
FOdysseyPainterEditorVectorCutToolHUD::DrawPickingArea( const FOdysseyHUDElement::FDrawHUDParams& iParams
                                                            , const FLinearColor& fgColor
                                                            , const FLinearColor& bgColor
                                                            , const FLinearColor& hcColor )
{
    std::vector<FVector2D>& pointArray = mCutTool->GetPointArray();

    if( pointArray.size() > 1 )
    {
        FBatchedElements* batchedElements = iParams.mCanvas->GetBatchedElements(FCanvas::ET_Line);

        switch( mCutTool->Shapes.GetActiveShapeType() )
        {
            case EOdysseyShapeType::kRectangle :
            {
                double xmin = ::ULIS::FMath::Min( pointArray[0].X, pointArray[1].X );
                double ymin = ::ULIS::FMath::Min( pointArray[0].Y, pointArray[1].Y );
                double xmax = ::ULIS::FMath::Max( pointArray[0].X, pointArray[1].X );
                double ymax = ::ULIS::FMath::Max( pointArray[0].Y, pointArray[1].Y );
                //FBox2D rect = FBox2D( FVector2D( xmin, ymin ), FVector2D( xmax, ymax ) );

                FVector2D p[4] = { TextureToHUD( FVector2D( xmin, ymin ) )
                                 , TextureToHUD( FVector2D( xmax, ymin ) )
                                 , TextureToHUD( FVector2D( xmax, ymax ) )
                                 , TextureToHUD( FVector2D( xmin, ymax ) ) };

                for( uint32 i = 0; i < 4; i++ )
                {
                    uint32 n = ( i + 1 ) % 4;

                    DrawPrimitiveLine( iParams, p[i], p[n], hcColor, 1.0f );
                }
            }
            break;

            case EOdysseyShapeType::kEllipse:
            {
                double xmin = ::ULIS::FMath::Min( pointArray[0].X, pointArray[1].X );
                double ymin = ::ULIS::FMath::Min( pointArray[0].Y, pointArray[1].Y );
                double xmax = ::ULIS::FMath::Max( pointArray[0].X, pointArray[1].X );
                double ymax = ::ULIS::FMath::Max( pointArray[0].Y, pointArray[1].Y );
                FVector2D diagonal = FVector2D( xmax, ymax ) - FVector2D( xmin, ymin );
                double radius = diagonal.Length();
                ::ULIS::TArray<::ULIS::FVec2I> points;

                ::ULIS::GenerateEllipsePoints( ::ULIS::FVec2I( pointArray[0].X, pointArray[0].Y ), radius, radius, points );

                for( uint32 i = 1; i < points.Size(); i++ )
                {
                    uint32 n = ( i - 1 );
                    FVector2D p0 = TextureToHUD( FVector2D( points[n].x, points[n].y ) );
                    FVector2D p1 = TextureToHUD( FVector2D( points[i].x, points[i].y ) );

                    DrawPrimitiveLine( iParams, p0, p1, hcColor, 1.0f );
                }
            }
            break;

            case EOdysseyShapeType::kLine :
            {
                FVector2D p0 = TextureToHUD( FVector2D( pointArray[0].X, pointArray[0].Y ) );
                FVector2D p1 = TextureToHUD( FVector2D( pointArray[1].X, pointArray[1].Y ) );

                DrawPrimitiveLine( iParams, p0, p1, hcColor, 1.0f );
            }
            break;

            case EOdysseyShapeType::kFreehand :
                for( int i = 0; i < pointArray.size(); i++ )
                {
                    int n = ( i + 1 ) % pointArray.size();
                    FVector2D p0 = TextureToHUD( FVector2D( pointArray[n].X, pointArray[n].Y ) );
                    FVector2D p1 = TextureToHUD( FVector2D( pointArray[i].X, pointArray[i].Y ) );

                    DrawPrimitiveLine( iParams, p0, p1, hcColor, 1.0f );
                }
            break;

            default:

            break;
        }
    }
}

void
FOdysseyPainterEditorVectorCutToolHUD::Draw( BLContext* iBLContext )
{
    FColor& fg = FOdysseyVectorHUD::GetForegroundColor();
    FColor& bg = FOdysseyVectorHUD::GetBackgroundColor();
    FColor& hc = FOdysseyVectorHUD::GetHighlightColor();
    BLRgba32 fgColor = BLRgba32( fg.R, fg.G, fg.B, fg.A );
    BLRgba32 bgColor = BLRgba32( bg.R, bg.G, bg.B, bg.A );
    BLRgba32 hcColor = BLRgba32( hc.R, hc.G, hc.B, hc.A );
    uint64 hudFlags = mCutTool->GetEditor()->GetVectorHUDFlags();

    DrawSelectionSpace( iBLContext, hudFlags );
}

void
FOdysseyPainterEditorVectorCutToolHUD::ClearMask()
{
    mBLSelectionContext.save();

    mBLSelectionContext.set_comp_op( BL_COMP_OP_SRC_COPY );
    mBLSelectionContext.set_fill_alpha( 0.0f );
    mBLSelectionContext.clear_all();
    mBLSelectionContext.flush( BL_CONTEXT_FLUSH_SYNC );

    mBLSelectionContext.restore();
}

FBox2D
FOdysseyPainterEditorVectorCutToolHUD::GenerateCircleMask( double iX, double iY, double iRadius, bool iStroke )
{
    mBLSelectionContext.save();
    mBLSelectionContext.set_comp_op( BL_COMP_OP_SRC_COPY );
    mBLSelectionContext.set_fill_alpha( 0.0f );
    mBLSelectionContext.clear_all();

    if( iStroke )
    {
        mBLSelectionContext.set_stroke_alpha( 1.0f );
        mBLSelectionContext.set_stroke_width( 1.0f );
        mBLSelectionContext.stroke_circle( iX, iY, iRadius );
    }
    else
    {
        mBLSelectionContext.set_fill_alpha( 1.0f );
        mBLSelectionContext.fill_circle( iX, iY, iRadius );
    }

    mBLSelectionContext.flush( BL_CONTEXT_FLUSH_SYNC );
    mBLSelectionContext.restore();

    return FBox2D( FVector2D( iX - iRadius
                            , iY - iRadius )
                 , FVector2D( iX + iRadius
                            , iY + iRadius ) );
}

FBox2D
FOdysseyPainterEditorVectorCutToolHUD::GenerateRectangleMask( const FBox2D& iRect, bool iStroke )
{
    mBLSelectionContext.save();
    mBLSelectionContext.set_comp_op( BL_COMP_OP_SRC_COPY );
    mBLSelectionContext.set_fill_alpha( 0.0f );
    mBLSelectionContext.clear_all();

    if( iStroke )
    {
        mBLSelectionContext.set_stroke_alpha( 1.0f );
        mBLSelectionContext.set_stroke_width( 1.0f );
        mBLSelectionContext.stroke_rect( iRect.Min.X, iRect.Min.Y, iRect.GetSize().X, iRect.GetSize().Y );
    }
    else
    {
        mBLSelectionContext.set_fill_alpha( 1.0f );
        mBLSelectionContext.fill_rect( iRect.Min.X, iRect.Min.Y, iRect.GetSize().X, iRect.GetSize().Y );
    }

    mBLSelectionContext.flush( BL_CONTEXT_FLUSH_SYNC );
    mBLSelectionContext.restore();

    return iRect;
}

FBox2D
FOdysseyPainterEditorVectorCutToolHUD::GenerateLineMask( const FVector2D& iPoint0
                                                       , const FVector2D& iPoint1 )
{
    mBLSelectionContext.save();
    mBLSelectionContext.set_comp_op( BL_COMP_OP_SRC_COPY );
    mBLSelectionContext.set_fill_alpha( 0.0f );
    mBLSelectionContext.clear_all();

    mBLSelectionContext.set_stroke_alpha( 1.0f );
    mBLSelectionContext.set_stroke_width( 1.0f );
    mBLSelectionContext.stroke_line( iPoint0.X, iPoint0.Y, iPoint1.X, iPoint1.Y );

    mBLSelectionContext.flush( BL_CONTEXT_FLUSH_SYNC );
    mBLSelectionContext.restore();

    return FBox2D( FVector2D( ::ULIS::FMath::Min( iPoint0.X, iPoint1.X )
                            , ::ULIS::FMath::Min( iPoint0.Y, iPoint1.Y ) )
                 , FVector2D( ::ULIS::FMath::Max( iPoint0.X, iPoint1.X )
                            , ::ULIS::FMath::Max( iPoint0.Y, iPoint1.Y ) ) );
}

FBox2D
FOdysseyPainterEditorVectorCutToolHUD::GenerateFreehandMask( std::vector<FVector2D>& iPointArray, bool iStroke  )
{
    FBox2D rect = FBox2D( ForceInit );
    BLPath path;

    mBLSelectionContext.save();

    mBLSelectionContext.set_comp_op(BL_COMP_OP_SRC_COPY);
    /*blctx.set_fill_style( BLRgba32(0x00000000) );*/
    mBLSelectionContext.set_fill_alpha(0.0f);
    mBLSelectionContext.clear_all();

    if( iPointArray.size() )
    {
        double x1 = iPointArray[0].X, y1 = iPointArray[0].Y
             , x2 = iPointArray[0].X, y2 = iPointArray[0].Y;

        path.move_to( iPointArray[0].X, iPointArray[0].Y );

        for( uint32 i = 1; i < iPointArray.size(); i++ )
        {
            path.line_to( iPointArray[i].X, iPointArray[i].Y );

            if( iPointArray[i].X < x1 )
            {
                x1 = iPointArray[i].X;
            }

            if( iPointArray[i].Y < y1 )
            {
                y1 = iPointArray[i].Y;
            }

            if( iPointArray[i].X > x2 )
            {
                x2 = iPointArray[i].X;
            }

            if( iPointArray[i].Y > y2 )
            {
                y2 = iPointArray[i].Y;
            }
        }

        path.line_to( iPointArray[0].X, iPointArray[0].Y );

        rect = FBox2D( FVector2D( x1, y1 ), FVector2D( x2, y2 ) );

        if( iStroke )
        {
            mBLSelectionContext.set_stroke_alpha(1.0f);
            mBLSelectionContext.set_stroke_width( 1.0f );
            mBLSelectionContext.stroke_path( path );
        }
        else
        {
            mBLSelectionContext.set_fill_alpha(1.0f);
            mBLSelectionContext.fill_path( path );
        }
    }

    mBLSelectionContext.flush(BL_CONTEXT_FLUSH_SYNC);
    mBLSelectionContext.restore();

    return rect;
}

#undef LOCTEXT_NAMESPACE
