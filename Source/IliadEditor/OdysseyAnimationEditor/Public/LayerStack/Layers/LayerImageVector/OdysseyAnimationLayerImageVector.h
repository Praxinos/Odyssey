// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "OdysseyAnimationLayer.h"
#include "OdysseyBlendingMode.h"

#if WITH_EDITOR
#include "OdysseyVector.h"
#include "OdysseyVectorLayer.h" // interface
#endif

#include "OdysseyAnimationLayerImageVector.generated.h"

#if WITH_EDITOR
class IOdysseyVectorCell;
class FInbetweenerBreakdown;
class FOdysseyVectorTagInbetweener;
#endif

#if !WITH_EDITOR
class IOdysseyVectorLayer {};
#endif

UCLASS(BlueprintType)
class ODYSSEYANIMATIONEDITOR_API UOdysseyAnimationLayerImageVector
    : public UOdysseyAnimationLayer
    , public IOdysseyVectorLayer
{
    GENERATED_BODY()

public:
    UOdysseyAnimationLayerImageVector();
    //IOdysseyRenderingAbility overrides
    virtual void PostInitProperties() override;

#if WITH_EDITOR
    ~UOdysseyAnimationLayerImageVector();

public:
    // UObject overrides
    virtual void PostLoad() override;
    virtual void PostDuplicate(EDuplicateMode::Type iDuplicateMode) override;
    virtual void PreEditChange( FProperty* PropertyAboutToChange ) override;
    virtual void PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent ) override;

public:
    //UOdysseyLayer overrides
    virtual FOdysseyMediaProvider GetMediaProvider(uint32 iFrameIndex) const override;
    virtual void Merge(const TArray<UOdysseyLayer*>& Layers) override;

public:
    static uint32 GetInbetweeningRowHeight();

    // vector data shared between all cells
    TSharedPtr<FOdysseyVectorLayer> GetVectorLayer();
    void UpdateSharedEnv();

public:
    // Implements Interface IOdysseyVectorLayer
    virtual FOdysseyVectorCell* GetCellByIndex( uint32 iIndex ) override;
    virtual FOdysseyVectorCell* GetFirstCell() override;
    virtual FOdysseyVectorCell* GetLastCell() override;
    virtual bool Contains( FOdysseyVectorCell* iCandidateCell )override;
    virtual uint32 GetWidth() override;
    virtual uint32 GetHeight() override;
    virtual FOdysseyVectorCell* GetMaxCellFrom( uint32 iIndex ) override;
    virtual FOdysseyVectorCell* GetMinCellFrom( uint32 iIndex ) override;
    virtual FGuid GetPaletteSetID( UOdysseyPalette* iPalette ) override;
    virtual const TArray<UOdysseyPaletteSet*> GetPaletteSets() const override;

protected:
    virtual void CellsChanged() override;
    void MakeBreakdownTargetMap( std::list<FOdysseyVectorTagInbetweener*>& oInbetweenerTagList );
    void CheckBreakdownTargetMap();
    /** Tells the contents of the vector cells that the display flags changed. */
    void DrawingFlagsChanged();

public:
    virtual TArray<FName> GetRows() const override;
    virtual int GetRowHeight(FName iSubRowName) const override;
    virtual bool IsRowVisible(FName iSubRowName) const override;
    virtual void PostTransacted(const FTransactionObjectEvent& iTransactionEvent) override;

private:
    TSharedPtr<IOdysseyMedia> CreateMediaVector(int iFrameIndex);
    TSharedPtr<IOdysseyMedia> GetCellMediaVector(uint32 iFrameIndex) const;
    void AutoCreateCell(int iFrameIndex);

public:
    /**
     * Enable or disable the wireframe mode of this Vector Layer.
     *
     * Wireframe mode helps to identify gaps in the vector object.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void SetIsWireframe(bool Value);

    /**
     * Show or hide the vector Paint Buckets of this Vector Layer.
     *
     * Passing false enables the monochrome mode, which hides all
     * vector Paint Buckets.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void SetIsColored(bool Value);

    /** Return true if the wireframe mode of this Vector Layer is enabled. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    bool IsWireframe() const;

    /**
     * Return true if vector Paint Buckets are displayed.
     *
     * Return false when the Vector Layer is in monochrome mode.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    bool IsColored() const;

private:
    friend class FOdysseyAnimationLayerImageVectorImport;
    TSharedPtr<FOdysseyVectorLayer> mVectorLayer;
    TMap<FInbetweenerBreakdown*, FOdysseyVectorCell*> mBreakdownTargetMap;
#endif


#if WITH_EDITORONLY_DATA
public:
    virtual void Serialize(FArchive& Ar) override;

protected:
    UPROPERTY(NonTransactional)
    bool bIsWireframe = false;

    UPROPERTY(NonTransactional)
    bool bIsColored = true;
#endif
};
