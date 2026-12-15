// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Tools/VectorScenePanTool/OdysseyPainterEditorVectorScenePanToolHUD.h"
#include "OdysseyPainterEditor.h"
// Vector engine
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorGroupPaint.h"
//
#include "SOdysseyViewport.h"
#include "FOdysseySceneViewport.h"
// for 3D HUDs
#include "CanvasTypes.h"
#include "CanvasItem.h"

#define LOCTEXT_NAMESPACE "PainterEditor"

FOdysseyPainterEditorVectorScenePanToolHUD::~FOdysseyPainterEditorVectorScenePanToolHUD()
{
}

FOdysseyPainterEditorVectorScenePanToolHUD::FOdysseyPainterEditorVectorScenePanToolHUD( UOdysseyPainterEditorVectorScenePanTool* iScenePanTool )
    : FOdysseyPainterEditorVectorBaseToolHUD( iScenePanTool )
    , mScenePanTool( iScenePanTool )
{

}

void
FOdysseyPainterEditorVectorScenePanToolHUD::Reset()
{
    //UpdateSelectionBox( false, mScenePanTool->GetEditor()->GetVectorHUDFlags() );
}

void
FOdysseyPainterEditorVectorScenePanToolHUD::Load()
{
    FOdysseyPainterEditorVectorBaseToolHUD::Load();
}

void
FOdysseyPainterEditorVectorScenePanToolHUD::Unload()
{
}

void
FOdysseyPainterEditorVectorScenePanToolHUD::DrawFrame( const FOdysseyHUDElement::FDrawHUDParams& iParams
                                                     , FIntRect& iFrame
                                                     , FIntPoint& iFrameLength
                                                     , const FLinearColor& iFgColor
                                                     , const FLinearColor& iBgColor )
{
    FVector2D texCoords[4] = { FVector2D( iFrame.Min.X, iFrame.Min.Y )
                             , FVector2D( iFrame.Max.X, iFrame.Min.Y )
                             , FVector2D( iFrame.Max.X, iFrame.Max.Y )
                             , FVector2D( iFrame.Min.X, iFrame.Max.Y ) };

    FVector2D hudCoords[12] = { iParams.mTextureToHUD.Execute( FVector2D( texCoords[0].X, texCoords[0].Y ) )
                              , iParams.mTextureToHUD.Execute( FVector2D( texCoords[1].X, texCoords[1].Y ) )
                              , iParams.mTextureToHUD.Execute( FVector2D( texCoords[2].X, texCoords[2].Y ) )
                              , iParams.mTextureToHUD.Execute( FVector2D( texCoords[3].X, texCoords[3].Y ) )

                              , iParams.mTextureToHUD.Execute( FVector2D( texCoords[0].X + iFrameLength.X, texCoords[0].Y                  ) )
                              , iParams.mTextureToHUD.Execute( FVector2D( texCoords[0].X                 , texCoords[0].Y + iFrameLength.Y ) )

                              , iParams.mTextureToHUD.Execute( FVector2D( texCoords[1].X - iFrameLength.X, texCoords[1].Y                  ) )
                              , iParams.mTextureToHUD.Execute( FVector2D( texCoords[1].X                 , texCoords[1].Y + iFrameLength.Y ) )

                              , iParams.mTextureToHUD.Execute( FVector2D( texCoords[2].X - iFrameLength.X, texCoords[2].Y                  ) )
                              , iParams.mTextureToHUD.Execute( FVector2D( texCoords[2].X                 , texCoords[2].Y - iFrameLength.Y ) )

                              , iParams.mTextureToHUD.Execute( FVector2D( texCoords[3].X + iFrameLength.X, texCoords[3].Y                  ) )
                              , iParams.mTextureToHUD.Execute( FVector2D( texCoords[3].X                 , texCoords[3].Y - iFrameLength.Y ) ) };

    DrawPrimitiveLine( iParams, hudCoords[0], hudCoords[4] , iFgColor, 1.0f );
    DrawPrimitiveLine( iParams, hudCoords[0], hudCoords[5] , iFgColor, 1.0f );

    DrawPrimitiveLine( iParams, hudCoords[1], hudCoords[6] , iFgColor, 1.0f );
    DrawPrimitiveLine( iParams, hudCoords[1], hudCoords[7] , iFgColor, 1.0f );

    DrawPrimitiveLine( iParams, hudCoords[2], hudCoords[8] , iFgColor, 1.0f );
    DrawPrimitiveLine( iParams, hudCoords[2], hudCoords[9] , iFgColor, 1.0f );

    DrawPrimitiveLine( iParams, hudCoords[3], hudCoords[10], iFgColor, 1.0f );
    DrawPrimitiveLine( iParams, hudCoords[3], hudCoords[11], iFgColor, 1.0f );
}

void
FOdysseyPainterEditorVectorScenePanToolHUD::DrawHUD( const FOdysseyHUDElement::FDrawHUDParams& iParams )
{
    mCurrentHUDParams = iParams;

    if (!mBaseTool->GetWorkingCell() || !mBaseTool->GetWorkingCell()->GetScene())
        return;

    FOdysseyVectorGroupPaint* scene = mBaseTool->GetWorkingCell()->GetScene();
    FLinearColor fgColor = FLinearColor( FOdysseyVectorHUD::GetForegroundColor() );
    FLinearColor bgColor = FLinearColor( FOdysseyVectorHUD::GetBackgroundColor() );
    FLinearColor hcColor = FLinearColor( FOdysseyVectorHUD::GetHighlightColor() );
    FIntPoint frameLength = FIntPoint::ZeroValue;
    FIntRect frame;
    uint64 hudFlags = mScenePanTool->GetEditor()->GetVectorHUDFlags();
    //char panText[255];
    //char zoomText[255];
    FText infoText = FText::Format( LOCTEXT("vector-scene-pan-tool-hud-info"
                                          , "Pan[x:{0} y:{1}]     Zoom[x:{2} y:{3}]" )
                                  , scene->GetTranslationX()
                                  , scene->GetTranslationY()
                                  , scene->GetScalingX()
                                  , scene->GetScalingY() );

/*
    const UFont* font = Cast<UFont>(mFontInfo.FontObject);
    FVector2D infoAt = FVector2D( iParams.mCanvas->GetViewRect().Width() * 0.5f
                                , iParams.mCanvas->GetViewRect().Height() - 20 );
*/
    frame.Min.X = iParams.mTextureWidth  * 0.05f;
    frame.Min.Y = iParams.mTextureHeight * 0.05f;
    frame.Max.X = frame.Min.X + iParams.mTextureWidth  * 0.90f;
    frame.Max.Y = frame.Min.Y + iParams.mTextureHeight * 0.90f;

    frameLength.X = iParams.mTextureWidth  * 0.125f;
    frameLength.Y = iParams.mTextureHeight * 0.125f;

    // Draw default
    // -> nothing in object mode.
    // -> vertices and segments in vertex mode.
    // -> inbetweens in inbetween mode.
    FOdysseyPainterEditorVectorBaseToolHUD::DrawHUD( iParams );

    DrawFrame( iParams, frame, frameLength, fgColor, bgColor );

    // invisible plane will get mouse events
    DrawDummyPlane( iParams );

    DrawInfo( iParams, infoText, fgColor );
}

void
FOdysseyPainterEditorVectorScenePanToolHUD::Draw( BLContext* iBLContext )
{
}

#undef LOCTEXT_NAMESPACE
