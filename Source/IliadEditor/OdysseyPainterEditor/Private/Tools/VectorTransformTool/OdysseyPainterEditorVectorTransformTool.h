// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "Tools/VectorBaseTool/OdysseyPainterEditorVectorBaseTool.h"

#include "OdysseyPainterEditorVectorTransformTool.generated.h"

class FOdysseyPainterEditorVectorTransformToolHUD;
class FOdysseyVectorTagInbetweener;
class FOdysseyVectorUndo;
class FInbetweenerBreakdown;
class FOdysseyVectorObject;

UENUM()
enum class ETransformToolScalingCenter: uint8
{
    OppositeCorner = 0,
    BoxCenter = 1,
    Gizmo = 2
};

UCLASS( HideCategories = (SelectionTool) )
class ODYSSEYPAINTEREDITOR_API UOdysseyPainterEditorVectorTransformTool : public UOdysseyPainterEditorVectorBaseTool
{
    struct TransformedObject
    {
        FOdysseyVectorObject* object;
        BLMatrix2D worldMatrix;
        BLMatrix2D parentInverseWorldMatrix;
    };

    struct TransformedBreakdown
    {
        FInbetweenerBreakdown* breakdown;
        BLMatrix2D worldMatrix;
        BLMatrix2D ownerInverseWorldMatrix;
    };

    public:
        GENERATED_BODY()

    public:
        // Destructor
        virtual ~UOdysseyPainterEditorVectorTransformTool();

        //Constructor
        UOdysseyPainterEditorVectorTransformTool();

        virtual bool IsActivable() const override;

        virtual FText GetTooltip() const override;

        virtual void ExtendToolbar( UToolMenu* iToolMenu ) override;

        double GetScalingRatioX();
        double GetScalingRatioY();

    protected:
        //OdysseyPainterVectorBaseEditorTool overrides
        virtual uint64 LoadVector( FOdysseyVectorGroupPaint* iScene ) override;
        virtual uint64 UnloadVector( FOdysseyVectorGroupPaint* iScene ) override;
        virtual bool OnKeyDownVector( FOdysseyVectorGroupPaint* iScene
                                    , const FKey& iKey ) override;
        virtual bool OnKeyUpVector( FOdysseyVectorGroupPaint* iScene, const FKey& iKey ) override;
        virtual bool OnMouseDownVector( FOdysseyVectorGroupPaint* iScene
                                      , const FOdysseyPoint& iPointInTexture
                                      , const FKey& iKey ) override;
        virtual void OnMouseHoverVector( FOdysseyVectorGroupPaint* iScene
                                       , const FOdysseyPoint& iPointInTexture ) override;
        virtual void OnMouseDragVector( FOdysseyVectorGroupPaint* iScene
                                      , const FOdysseyPoint& iPointInTexture ) override;
        virtual bool OnMouseUpVector( FOdysseyVectorGroupPaint* iScene
                                    , const FOdysseyPoint& iPointInTexture
                                    , const FKey& iKey ) override;
        virtual void PropertyChangedVector( FOdysseyVectorGroupPaint* iScene
                                            , const FName& iPropertyName ) override;
        virtual void OnVectorLayerUpdate( const FOdysseyVectorObjectInvalidationFlags& iInvalidationFlags
                                        , uint32 iUpdateFlags ) override;
        bool OnKeyDownGlobalVector( FOdysseyVectorGroupPaint* iScene
                                  , const FKeyEvent& InKeyEvent );
        bool OnKeyUpGlobalVector( FOdysseyVectorGroupPaint* iScene
                                , const FKeyEvent& InKeyEvent );

    private:
        void TranslateObjectSelection( FOdysseyVectorGroupPaint* iScene
                                     , const FOdysseyPoint& iPointInTexture );
        void RotateObjectSelection( FOdysseyVectorGroupPaint* iScene
                                  , const FOdysseyPoint& iPointInTexture );
        double GetRotationAngle( const FOdysseyPoint& iPointInTexture );
        void ScaleObjectSelection( FOdysseyVectorGroupPaint* iScene
                                 , const FOdysseyPoint& iPointInTexture );
        void GetTransformedObjectList( FOdysseyVectorGroupPaint* iScene
                                     , std::list<FOdysseyVectorObject*>& oObjectList );

        EVisibility IsModeInbetween() const;
        void MakeSpaceMatrixForScaling();
        void MakeSpaceMatrixForRotation();
        void MakeSpaceMatrixForTranslation();
        void MakeSpaceMatrix();
        void TransformGizmo( BLMatrix2D& iTransformationMatrix );
        void SetScalingCenter( ETransformToolScalingCenter iScalingCenter );
        const FSlateBrush* GetBackgroundColor( ETransformToolScalingCenter iScalingCenter ) const;
        TSharedRef<SWidget> CreateModifierSegmentControl();

    private:
        std::list<FInbetweenerBreakdown*> mTransformedBreakdownList;
        FOdysseyPainterEditorVectorTransformToolHUD* mTransformHUD;
        std::vector<FOdysseyVectorVertex*> mTransformedVertexArray;
        std::vector<FVector2D> mTransformedVertexPositionArray;
        std::vector<FOdysseyVectorHandleSegment*> mTransformedHandleArray;
        std::vector<FVector2D> mTransformedHandlePositionArray;
        FOdysseyVectorUndo* mUndo;

        FVector2D* mPickedPivot;
        bool mDragging;
        FVector2D mScreenMouseAtDown;
        FVector2D mMouseAtDown = FVector2D::ZeroVector;
        BLMatrix2D mSpaceMatrix;
        BLMatrix2D mInverseSpaceMatrix;
        FVector2D mSpaceGizmo = FVector2D::ZeroVector;
        std::vector<TransformedObject> mTransformedObjectBuffer;
        std::vector<TransformedBreakdown> mTransformedBreakdownBuffer;
        double mScalingRatioX;
        double mScalingRatioY;

    public:
        UPROPERTY( EditAnywhere
                 , Category = TransformTool
                 , meta = ( ToolTip = "Show Inbetweens"
                          , EditCondition = "bInbetweenMode"
                          , EditConditionHides ) )
        eShowInbetweens ShowInbetweens;

        UPROPERTY( EditAnywhere
                 , Category=TransformTool
                 , meta = ( ToolTip  = "PickingRadius"
                          , ClampMin = "0"
                          , UIMin    = "0"
                          , LinearDeltaSensitivity = "15"
                          , Delta = "1" ) )
        uint32 PickingRadius;

        UPROPERTY( EditAnywhere
                 , Category=TransformTool
                 , meta = ( ToolTip = "Uniform" ) )
        bool Uniform;
        bool UniformAtKeyDown;

        //UPROPERTY( EditAnywhere
        //         , Category=TransformTool
        //         , meta = ( ToolTip = "Scaling Center" ) )
        ETransformToolScalingCenter ScalingCenter;

        UPROPERTY( EditAnywhere
                 , Category=TransformTool
                 , meta = ( ToolTip = "World" ) )
        bool World;

        /**
         * True when the tool is used in the Inbetweener mode.
         *
         * Enable Inbetweener-only options such as Show Inbetweens.
         */
        UPROPERTY( EditDefaultsOnly
                 , Category = TransformTool )
        bool bInbetweenMode;
};
