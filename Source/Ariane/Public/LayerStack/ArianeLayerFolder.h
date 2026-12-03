// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019


#pragma once

// Unreal headers
#include "CoreMinimal.h"
// Ariane Headers
#include "ArianeLayer.h"

#include "ArianeLayerFolder.generated.h"

UCLASS()
class ARIANE_API UArianeLayerFolder : public UArianeLayer
{
    GENERATED_BODY()

public:
    ~UArianeLayerFolder();
    UArianeLayerFolder();

    virtual void Update( bool bInteractive ) override;

    /**
     * @brief Set the expansion status of the folder's tree
     * @param bInExpanded true for expanded, false otherwise
     */
    void SetExpanded( bool bInExpanded );

    /** Get the expansion status of the folder's tree **/
    bool IsExpanded();

    /** Get child layers **/
    TArray<UArianeLayer*>& GetChildLayers();
    const TArray<UArianeLayer*>& GetChildLayers() const;

    /**
     * @brief Remove a child layer from this folder
     * @param Child the child layer
     */
    void RemoveChild( UArianeLayer* Child, bool bDestroy );

    virtual void OnChildDetached( USceneComponent* ChildComponent ) override;

    /**
     * @brief Invalidate a child layer
     * @param Child the child layer
     */
    void InvalidateChildLayer( UArianeLayer* Child );

    virtual void ResetRuntimeState() override;

    /**
     * @brief Recursively execute a function
     * @param Callback the function to run
     */
    static void Traverse( UArianeLayerFolder* FolderLayer, TFunctionRef<ETraversalReturnValue(UArianeLayer*)> Callback );

    //virtual FBoxSphereBounds CalcBounds( const FTransform& LocalToWorld ) const override;
    virtual void OnRegister() override;

    virtual bool IsNavigationRelevant() const override;

    void AppendChild( UArianeLayer* Child, FAttachmentTransformRules TransformRules );
    void PrependChild( UArianeLayer* Child, FAttachmentTransformRules TransformRules );
    void InsertChild( UArianeLayer* Child, UArianeLayer* InsertAfter, FAttachmentTransformRules TransformRules );
    UArianeLayer* GetNextChild( UArianeLayer* Child );
    UArianeLayer* GetPreviousChild( UArianeLayer* Child );

protected:
    static ETraversalReturnValue Traverse_Private( UArianeLayerFolder* FolderLayer, TFunctionRef<ETraversalReturnValue(UArianeLayer*)> Callback );
    virtual void OnVisibilityChanged() override;


protected:
    UPROPERTY()
    bool bExpanded;

    // Even though unreal has the list of attached Actors, it does not take the order into consideration.
    // so we have to have our own list.
    UPROPERTY()
    TArray<UArianeLayer*> ChildLayers;

    // Runtime state, see UArianeLayer::ResetRuntimeState
    TArray<UArianeLayer*> InvalidatedChildLayers;
};
