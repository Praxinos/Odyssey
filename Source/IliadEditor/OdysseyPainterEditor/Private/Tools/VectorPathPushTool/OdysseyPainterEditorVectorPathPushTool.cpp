// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Tools/VectorPathPushTool/OdysseyPainterEditorVectorPathPushTool.h"

#include "Editor.h"
#include "ISinglePropertyView.h"
#include "ToolMenu.h"
#include "Widgets/Layout/SBox.h"

#include "Tools/VectorPathPushTool/OdysseyPainterEditorVectorPathPushToolHUD.h"
#include "Undo/OdysseyVectorUndoSegmentReshape.h"
#include "OdysseyPainterEditorViewportTab.h"
#include "OdysseyPainterEditor.h"
#include "OdysseyPainterEditorSource.h"
#include "OdysseyMediaVector.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorLayer.h"
#include "SOdysseySinglePropertyView.h"

#define LOCTEXT_NAMESPACE "PainterEditor"

//--------------------------------------------------------------------------------------
//----------------------------------------------------------- Construction / Destruction
UOdysseyPainterEditorVectorPathPushTool::~UOdysseyPainterEditorVectorPathPushTool()
{
}

UOdysseyPainterEditorVectorPathPushTool::UOdysseyPainterEditorVectorPathPushTool()
    : UOdysseyPainterEditorVectorBaseTool( MakeShared<FOdysseyPainterEditorVectorPathPushToolHUD>( this ), false, true )
    , Radius( 20.0f )
    , RestrictToSelectedObjects( false )
{
    mIconStyleSet = FName(TEXT("PainterEditor.ToolsTab.PathPush64"));

    mPathPushHUD = static_cast<FOdysseyPainterEditorVectorPathPushToolHUD*>( mBaseHUD.Get() );
}

//--------------------------------------------------------------------------------------
//---------------------------------------------------------------- OdysseyPainterEditorTool overrides

bool
UOdysseyPainterEditorVectorPathPushTool::IsActivable() const
{
    uint64 HUDFlags = GetEditor()->GetVectorHUDFlags();

    return GetEditor()->GetCurrentMediaProvider().HasMedia<FOdysseyMediaVector>()
          && ( HUDFlags & FOdysseyVectorHUD::HUD_MODE_OBJECT
            || HUDFlags & FOdysseyVectorHUD::HUD_MODE_VERTEX );
}

bool
UOdysseyPainterEditorVectorPathPushTool::HasRadius() const
{
    return true;
}

void
UOdysseyPainterEditorVectorPathPushTool::SetRadius(float iRadius)
{
    Radius = iRadius;
}

float
UOdysseyPainterEditorVectorPathPushTool::GetRadius() const
{
    return Radius;
}

uint64
UOdysseyPainterEditorVectorPathPushTool::LoadVector( FOdysseyVectorGroupPaint* iScene )
{
    // redetect paintgroups cycles in case the path drawing tool is not set to do so
    iScene->GetLayer()->Update( FOdysseyVectorObject::EUpdateFlags::PaintGroups );
    // force redrawing when we switch tool
    iScene->GetLayer()->RequestRedraw( iScene->GetCell(), 0 );

     return 0;
}

uint64
UOdysseyPainterEditorVectorPathPushTool::UnloadVector( FOdysseyVectorGroupPaint* iScene )
{
    // redetect paintgroups cycles in case the path drawing tool is not set to do so
    // Note: we use mworkingLayer because is not called in the same context as Load, so there could be
    // an orphan cell here in the case of a cell deletion for example.
    mWorkingLayer->Update( FOdysseyVectorObject::EUpdateFlags::PaintGroups );
    // force redrawing when we switch tool
    if( iScene->GetCell()->GetLayer() == mWorkingLayer )
    {
        mWorkingLayer->RequestRedraw( iScene->GetCell(), 0 );
    }

     return 0;
}

FPushedPoint*
UOdysseyPainterEditorVectorPathPushTool::GetPushedPoint( FOdysseyVectorPoint* iPoint )
{
    for( int i = 0; i < mPushedPointArray.Num(); i++ )
    {
        if( mPushedPointArray[i].point == iPoint )
        {
             return &mPushedPointArray[i];
        }
    }

    return nullptr;
}

bool
UOdysseyPainterEditorVectorPathPushTool::OnMouseDownVector( FOdysseyVectorGroupPaint* iScene
                                                          , const FOdysseyPoint& iPointInTexture
                                                          , const FKey& iKey )
{
    TSharedPtr<FOdysseyPainterEditorViewportTab> viewportTab = GetEditor()->FindTab<FOdysseyPainterEditorViewportTab>();

    if (iKey != EKeys::LeftMouseButton)
        return false;

    // Left mouse button clicked (Note: do not use iPointInTexture.keysDown.Find() in Down & Up events)
    if( iKey == EKeys::LeftMouseButton )
    {
        TArray<double> pickedSegmentDistanceArray;
        TArray<FOdysseyVectorVertex*> vertexArray; // for undo/redo

        // this callback crashes if I dont reserve memory. I have no idea why. To troubleshoot later.
        vertexArray.Reserve( 100 );
        mSegmentArray.Reserve( 100 );
        pickedSegmentDistanceArray.Reserve( 100 ); // unused for now

        mSegmentArray.Empty();
        mPushedPointArray.Empty();

        TArray<FOdysseyVectorObject*> SearchedTrees;

        if( RestrictToSelectedObjects )
        {
            GetSelectedTrees( iScene->GetCell(), SearchedTrees );
        }
        else
        {
            SearchedTrees.Add( iScene );
        }

        FOdysseyVectorObject::Traverse
        ( SearchedTrees
        , FOdysseyVectorObject::ETraversalPolicy::AllChildren
        , [ this
          , &iPointInTexture
          , &pickedSegmentDistanceArray ]( FOdysseyVectorObject* object ) -> FOdysseyVectorObject::ETraversalReturnValue
          {
              if( object->HasBaseClass( FOdysseyVectorPath::StaticClass() ) )
              {
                  FOdysseyVectorPath* path = static_cast<FOdysseyVectorPath*>(object);

                  path->PickSegments( iPointInTexture.x
                                    , iPointInTexture.y
                                    , Radius
                                    , mSegmentArray
                                    , &pickedSegmentDistanceArray );
              }

              return FOdysseyVectorObject::ETraversalReturnValue::Continue;
          } );

        mMaxDistance = 0.0f;

        // First step: find farthest distance to mouse pointer
        for( int i = 0; i < mSegmentArray.Num(); i++ )
        {
            FOdysseyVectorSegment* segment = mSegmentArray[i];
            FOdysseyVectorPath* path = segment->GetOwnerAsPath();
            BLMatrix2D& pathWorldMatrix = path->GetWorldMatrix();

            if( segment->GetClass() == FOdysseyVectorSegmentCubic::StaticClass() )
            {
                FOdysseyVectorSegmentCubic* cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(segment);
                FOdysseyVectorHandleSegment* handle0 = cubicSegment->GetHandle(0);
                FOdysseyVectorHandleSegment* handle1 = cubicSegment->GetHandle(1);
                FOdysseyVectorVertex* vertex0 = cubicSegment->GetVertex(0);
                FOdysseyVectorVertex* vertex1 = cubicSegment->GetVertex(1);
                FVector2D& ctrlPoint0 = handle0->GetPosition();
                FVector2D& ctrlPoint1 = handle1->GetPosition();
                FVector2D& point0 = vertex0->GetPosition();
                FVector2D& point1 = vertex1->GetPosition();
                BLPoint worldCtrlPoint0 = pathWorldMatrix.map_point( ctrlPoint0.X, ctrlPoint0.Y );
                BLPoint worldCtrlPoint1 = pathWorldMatrix.map_point( ctrlPoint1.X, ctrlPoint1.Y );
                BLPoint worldPoint0 = pathWorldMatrix.map_point( point0.X, point0.Y );
                BLPoint worldPoint1 = pathWorldMatrix.map_point( point1.X, point1.Y );
                double pointDistance0 = FVector2D( iPointInTexture.x - worldPoint0.x
                                                 , iPointInTexture.y - worldPoint0.y ).Length();
                double pointDistance1 = FVector2D( iPointInTexture.x - worldPoint1.x
                                                 , iPointInTexture.y - worldPoint1.y ).Length();
                double ctrlPointDistance0 = FVector2D( iPointInTexture.x - worldCtrlPoint0.x
                                                     , iPointInTexture.y - worldCtrlPoint0.y ).Length();
                double ctrlPointDistance1 = FVector2D( iPointInTexture.x - worldCtrlPoint1.x
                                                     , iPointInTexture.y - worldCtrlPoint1.y ).Length();

                if( pointDistance0 > mMaxDistance )
                {
                    mMaxDistance = pointDistance0;
                }

                if( pointDistance1 > mMaxDistance )
                {
                    mMaxDistance = pointDistance1;
                }

                if( ctrlPointDistance0 > mMaxDistance )
                {
                    mMaxDistance = ctrlPointDistance0;
                }

                if( ctrlPointDistance1 > mMaxDistance )
                {
                    mMaxDistance = ctrlPointDistance1;
                }

                mPushedPointArray.Emplace( handle0, ctrlPointDistance0, nullptr );
                mPushedPointArray.Emplace( handle1, ctrlPointDistance1, nullptr );

                if( GetPushedPoint( vertex0 ) == nullptr )
                {
                    mPushedPointArray.Emplace( vertex0, pointDistance0, segment );
                    vertexArray.Add( vertex0 );
                }

                if( GetPushedPoint( vertex1 ) == nullptr )
                {
                    mPushedPointArray.Emplace( vertex1, pointDistance1, segment );
                    vertexArray.Add( vertex1 );
                }
            }
        }

        // static call
        //FOdysseyVectorVertex::ArrayToSegmentArray( vertexArray, savedSegmentArray );

        // needed for valid GUndo pointer
        GEditor->BeginTransaction(LOCTEXT("vector-path-push-tool.transaction.push-path","Vector Path Push Tool"));
        if( GUndo )
        {
            FOdysseyVectorUndo *undo = new FOdysseyVectorUndoSegmentReshape( iScene
                                                                           , vertexArray );

            GUndo->StoreUndo( GEditor, TUniquePtr<FOdysseyVectorUndo>(undo) );

            TSharedPtr<FOdysseyPainterEditorSource> source = GetEditor()->GetSource();
            if (source)
                source->RecordCurrentFrameUndo();
        }
        GEditor->EndTransaction();
    }

    return true;
}

void
UOdysseyPainterEditorVectorPathPushTool::OnMouseHoverVector( FOdysseyVectorGroupPaint* iScene
                                                           , const FOdysseyPoint& iPointInTexture )
{
    mPathPushHUD->SetCursorPosition( iPointInTexture.x, iPointInTexture.y );
}

void
UOdysseyPainterEditorVectorPathPushTool::OnMouseDragVector( FOdysseyVectorGroupPaint* iScene
                                                          , const FOdysseyPoint& iPointInTexture )
{
    // Left mouse button clicked
    if( iPointInTexture.keysDown.Find( EKeys::LeftMouseButton ) != INDEX_NONE )
    {
        mPathPushHUD->SetCursorPosition( iPointInTexture.x, iPointInTexture.y );

        // first step : move vertices
        for( int i = 0; i < mPushedPointArray.Num(); i++ )
        {
            double ratio = 1.0f - ( mPushedPointArray[i].distance / mMaxDistance );
            FOdysseyVectorPoint* point = mPushedPointArray[i].point;

            if( point->GetClass() == FOdysseyVectorVertex::StaticClass() )
            {
                FOdysseyVectorVertex* vertex = static_cast<FOdysseyVectorVertex*>(point);
                FOdysseyVectorPath* path = vertex->GetOwnerAsPath();
                BLPoint delta = path->GetInverseWorldMatrix().map_vector( iPointInTexture.deltaPosition.X
                                                                       , iPointInTexture.deltaPosition.Y );

                point->SetPosition( mPushedPointArray[i].originalCoords.X + ( delta.x * ratio )
                          , mPushedPointArray[i].originalCoords.Y + ( delta.y * ratio ) );

                mPushedPointArray[i].originalCoords.X = point->GetX();
                mPushedPointArray[i].originalCoords.Y = point->GetY();
            }
        }

        // second step : move handles. We do it in to steps otherwise some shaking appears are handles
        // when they are aligned are positionned depending on vertices.
        for( int i = 0; i < mPushedPointArray.Num(); i++ )
        {
            double ratio = 1.0f - ( mPushedPointArray[i].distance / mMaxDistance );
            FOdysseyVectorPoint* point = mPushedPointArray[i].point;

            if( point->GetClass() == FOdysseyVectorHandleSegment::StaticClass() )
            {
                FOdysseyVectorHandleSegment* handleSegment = static_cast<FOdysseyVectorHandleSegment*>(point);
                FOdysseyVectorPath* path = handleSegment->GetOwner()->GetOwnerAsPath();
                BLPoint delta = path->GetInverseWorldMatrix().map_vector( iPointInTexture.deltaPosition.X
                                                                       , iPointInTexture.deltaPosition.Y );

                point->SetPosition( mPushedPointArray[i].originalCoords.X + ( delta.x * ratio )
                          , mPushedPointArray[i].originalCoords.Y + ( delta.y * ratio ) );

                mPushedPointArray[i].originalCoords.X = point->GetX();
                mPushedPointArray[i].originalCoords.Y = point->GetY();
            }
        }

        // update vector scene. It will request a redraw as well
        iScene->GetLayer()->Update( FOdysseyVectorObject::EUpdateFlags::Interactive
                                  | FOdysseyVectorObject::EUpdateFlags::NoInbetweening );
        iScene->GetLayer()->RequestRedraw( iScene->GetCell(), FOdysseyVectorCell::REDRAW_INTERACTIVE );
    }
}

bool
UOdysseyPainterEditorVectorPathPushTool::OnMouseUpVector( FOdysseyVectorGroupPaint* iScene
                                                        , const FOdysseyPoint& iPointInTexture
                                                        , const FKey& iKey )
{
    if (iKey != EKeys::LeftMouseButton)
        return false;

    // Left mouse button clicked (Note: do not use iPointInTexture.keysDown.Find() in Down & Up events)
    if( iKey == EKeys::LeftMouseButton )
    {
        iScene->GetLayer()->Update( FOdysseyVectorObject::EUpdateFlags::PaintGroups ); // update invalidated objects
        iScene->GetLayer()->RequestRedraw( iScene->GetCell(), 0 );
    }

    return true;
}

void
UOdysseyPainterEditorVectorPathPushTool::ExtendToolbar( UToolMenu* iToolMenu )
{
    Super::ExtendToolbar(iToolMenu);

    FToolMenuSection& section = iToolMenu->AddSection(NAME_None);
    section.AddEntry(
        FToolMenuEntry::InitWidget(
            NAME_None,
            SNew(SBox)
            .Padding(10.f, 0.f, 10.f, 0.f)
            [
                SNew(SOdysseySinglePropertyView, this, GET_MEMBER_NAME_CHECKED( UOdysseyPainterEditorVectorPathPushTool, Radius ), FSinglePropertyParams())
                .InnerPadding(10.f)
                .ValueWidthOverride(100.f)
            ],
            FText()
        )
    );
}

FText
UOdysseyPainterEditorVectorPathPushTool::GetTooltip() const
{
    return LOCTEXT("vector-path-push-tool.tooltip", "Path Push Tool");
}

#undef LOCTEXT_NAMESPACE
