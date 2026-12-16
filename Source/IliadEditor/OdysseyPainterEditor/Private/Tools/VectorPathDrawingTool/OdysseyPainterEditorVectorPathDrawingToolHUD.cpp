// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Tools/VectorPathDrawingTool/OdysseyPainterEditorVectorPathDrawingToolHUD.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorGroup.h"
#include "OdysseyPainterEditor.h"

#define LOCTEXT_NAMESPACE "PainterEditor"

FOdysseyPainterEditorVectorPathDrawingToolHUD::~FOdysseyPainterEditorVectorPathDrawingToolHUD()
{
}

FOdysseyPainterEditorVectorPathDrawingToolHUD::FOdysseyPainterEditorVectorPathDrawingToolHUD( UOdysseyPainterEditorVectorPathDrawingTool* iPathDrawingTool )
    : FOdysseyPainterEditorVectorBaseToolHUD( iPathDrawingTool )
    , mPathDrawingTool( iPathDrawingTool )
    , mOwnerObject ( "DummyOwnerObject" ) // unused . testing
    , mVertex { FOdysseyVectorVertex( 0.0f, 0.0f, 0.0f ) // unused . testing
              , FOdysseyVectorVertex( 0.0f, 0.0f, 0.0f ) } // unused . testing
    , mCubicSegment ( &mOwnerObject, &mVertex[0], &mVertex[1], true ) // unused . testing
{
}

void
FOdysseyPainterEditorVectorPathDrawingToolHUD::Reset()
{
    uint64 hudFlags = mPathDrawingTool->GetEditor()->GetVectorHUDFlags();

    MakePointQuadTree( false, hudFlags );

    // Updates the selection box (it is not used in this tool but whatever)
    UpdateSelectionBox( false, hudFlags );
}

void
FOdysseyPainterEditorVectorPathDrawingToolHUD::Load()
{
    FOdysseyPainterEditorVectorBaseToolHUD::Load();
}

void
FOdysseyPainterEditorVectorPathDrawingToolHUD::Unload()
{
}

//--------------------------------------------------------------------------------------
// we cannot use the HUD for event handling because we need the pressure
// so the get back to the tool handling all hover/down/drag/up events for consistency
void
FOdysseyPainterEditorVectorPathDrawingToolHUD::OnMouseHover( const FOdysseyPoint& iPointInTexture )
{
}

bool
FOdysseyPainterEditorVectorPathDrawingToolHUD::OnMouseDown( const FOdysseyPoint& iPointInTexture, const FKey& iKey )
{
    return false;
}

void
FOdysseyPainterEditorVectorPathDrawingToolHUD::OnMouseDrag( const FOdysseyPoint& iPointInTexture )
{
}

bool
FOdysseyPainterEditorVectorPathDrawingToolHUD::OnMouseUp( const FOdysseyPoint& iPointInTexture, const FKey& iKey )
{
    return false;
}
//--------------------------------------------------------------------------------------

TArray<FOdysseyVectorPoint*>&
FOdysseyPainterEditorVectorPathDrawingToolHUD::GetStitchedPointArray()
{
    return mStitchedPointArray;
}

void
FOdysseyPainterEditorVectorPathDrawingToolHUD::DrawHUD( const FOdysseyHUDElement::FDrawHUDParams& iParams )
{
    mCurrentHUDParams = iParams;

    if (!mBaseTool->GetWorkingCell() || !mBaseTool->GetWorkingCell()->GetScene())
        return;

    FLinearColor fgColor = FLinearColor( FOdysseyVectorHUD::GetForegroundColor() );
    FLinearColor bgColor = FLinearColor( FOdysseyVectorHUD::GetBackgroundColor() );
    FLinearColor hcColor = FLinearColor( FOdysseyVectorHUD::GetHighlightColor() );
    // PathTracer data
    FOdysseyVectorPathTracer& pathTracer = mPathDrawingTool->GetPathTracer();
    FOdysseyVectorPath* path = pathTracer.GetPath();
    uint64 hudFlags = mPathDrawingTool->GetEditor()->GetVectorHUDFlags();
    FVector2D hudCursor = iParams.mTextureToHUD.Execute( FVector2D( mX, mY ) );

    // Draw default
    // -> nothing in object mode.
    // -> vertices and segments in vertex mode.
    // -> inbetweens in inbetween mode.
    FOdysseyPainterEditorVectorBaseToolHUD::DrawHUD( iParams );

    if( mPathDrawingTool->Stitch )
    {
        DrawPrimitiveCircle( iParams, hudCursor, mPathDrawingTool->StitchingRadius, hcColor, 1.0f );

        if( mStitchedPointArray.Num() )
        {
            FOdysseyVectorPoint* point = mStitchedPointArray[0];

            if( point->GetClass() == FOdysseyVectorVertex::StaticClass() )
            {
                FOdysseyVectorVertex* vertex = static_cast<FOdysseyVectorVertex*>(point);

                if( vertex->GetSegmentCount() == 1 )
                {
                    FOdysseyVectorPath* stitchedPath = vertex->GetOwnerAsPath();

                    DrawPath( iParams
                            , stitchedPath
                            , hcColor
                            , bgColor
                            , hcColor
                            , FOdysseyVectorHUD::HUD_PATH_SEGMENT );
                }
            }
        }
    }

    if( mPathDrawingTool->GetWorkingGroup() )
    {
        if( mPathDrawingTool->GetWorkingGroup()->IsVisible(true) == false )
        {
            static FText warningText = LOCTEXT( "vector-path-drawing-tool-nodraw-warning"
                                              , "Cannot draw inside an invisible group" );
            static FLinearColor warningColor = FLinearColor( 1.0f, 0.5f, 0.0f );

            DrawInfo( iParams, warningText, warningColor );
        }
    }

    // invisible plane will get mouse events
    //DrawDummyPlane( iParams );
}

void
FOdysseyPainterEditorVectorPathDrawingToolHUD::SetCursorPosition( double iX, double iY )
{
    FOdysseyPainterEditorVectorBaseToolHUD::SetCursorPosition( iX, iY );

    // here we use the quadtree built buy the HUD to pick points
    if( ( mPathDrawingTool->Stitch || mPathDrawingTool->Snap ) && mPointQuadTree )
    {
        mStitchedPointArray.Empty();

        PickPoints( iX, iY, mPathDrawingTool->StitchingRadius, mStitchedPointArray );
    }
}

#undef LOCTEXT_NAMESPACE
