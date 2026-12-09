// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#include "InteractiveStoryboardPanel.h"

#include "InteractiveStoryboardBoardPanel.generated.h"

class UInteractiveStoryboardBoard;

/**
 * A panel playing another board.
 *
 * The panel has the input and output values of its board.
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this class stays in the global namespace.
 */
UCLASS( meta = ( DisplayName = "Board" ) )
class INTERACTIVESTORYBOARD_API UInteractiveStoryboardBoardPanel
    : public UInteractiveStoryboardPanel
{
    GENERATED_BODY()

public:
    UInteractiveStoryboardBoardPanel( const FObjectInitializer& ObjectInitializer );

public:
    /** Return the board played by the panel. */
    UFUNCTION( BlueprintPure, Category = "Interactive Storyboard|Board|Advanced" )
    UInteractiveStoryboardBoard* GetBoard() const;

    /** Set the board played by the panel. */
    void SetBoard( UInteractiveStoryboardBoard* InBoard );

    //~ Begin UInteractiveStoryboardPanel
    virtual UObject* GetContent() const override;
    virtual TArray<FName> GetInputValues() const override;
    virtual TArray<FName> GetOutputValues() const override;
    //~ End UInteractiveStoryboardPanel

private:
    /** Board played by the panel. */
    UPROPERTY( EditAnywhere, Category = "Interactive Storyboard|Panel", meta = ( AllowPrivateAccess = "true" ) )
    TObjectPtr<UInteractiveStoryboardBoard> Board;
};
