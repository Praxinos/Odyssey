// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"

#include "InteractiveStoryboardBoardTypes.h"

#include "InteractiveStoryboardBoard.generated.h"

class UInteractiveStoryboardPanel;

/**
 * A board of an interactive storyboard.
 *
 * A board is a graph of panels (scenes, other boards, ...):
 * - InputValues are the ways to enter the board
 * - OutputValues are the ways to exit the board
 * - Panels are the steps of the board
 * - Links tell where to go from an input value of the board, or from
 *   an output value of a panel
 *
 * The board holds no play state: it only answers where to go next, so
 * the same board can be played several times at once. Playing it is
 * the job of the caller (a Blueprint, or a subsystem).
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this class stays in the global namespace.
 */
UCLASS( BlueprintType, meta = ( DisplayName = "Interactive Storyboard Board" ) )
class INTERACTIVESTORYBOARD_API UInteractiveStoryboardBoard
    : public UObject
{
    GENERATED_BODY()

public:
    UInteractiveStoryboardBoard( const FObjectInitializer& ObjectInitializer );

public:
    /** Return the ways to enter the board. */
    UFUNCTION( BlueprintPure, Category = "Interactive Storyboard|Board" )
    const TArray<FName>& GetInputValues() const;

    /** Set the ways to enter the board. */
    void SetInputValues( const TArray<FName>& Values );

    /** Return the ways to exit the board. */
    UFUNCTION( BlueprintPure, Category = "Interactive Storyboard|Board" )
    const TArray<FName>& GetOutputValues() const;

    /** Set the ways to exit the board. */
    void SetOutputValues( const TArray<FName>& Values );

    /** Return true if the value is one of the input values of the board. */
    bool IsInputValue( FName Value ) const;

    /** Return true if the value is one of the output values of the board. */
    bool IsOutputValue( FName Value ) const;

    /** Return the panels of the board. */
    UFUNCTION( BlueprintPure, Category = "Interactive Storyboard|Board|Advanced" )
    TArray<UInteractiveStoryboardPanel*> GetPanels() const;

    /**
     * Add a panel to the board.
     *
     * The panel must be created with the board as outer. It gets a new
     * id if its id is already used in the board.
     */
    void AddPanel( UInteractiveStoryboardPanel* Panel );

    /**
     * Remove a panel from the board.
     *
     * The links of the panel are kept: they become invalid, and are
     * reported by the validation of the board.
     */
    void RemovePanel( UInteractiveStoryboardPanel* Panel );

    /**
     * Find a panel of the board by its id.
     *
     * Return null if no panel has this id.
     */
    UInteractiveStoryboardPanel* FindPanel( const FGuid& Id ) const;

    /** Return the links of the board. */
    const TArray<FInteractiveStoryboardLink>& GetLinks() const;

    /** Add a link to the board, without checking it. */
    void AddLink( const FInteractiveStoryboardEndpoint& Source, const FInteractiveStoryboardEndpoint& Target );

    /**
     * Remove the links of a source.
     *
     * Return the number of removed links.
     */
    int32 RemoveLinks( const FInteractiveStoryboardEndpoint& Source );

    /**
     * Remove the links leading to a target.
     *
     * Return the number of removed links.
     */
    int32 RemoveLinksTo( const FInteractiveStoryboardEndpoint& Target );

    /**
     * Return true if a link from a source to a target is valid.
     *
     * The source must be an input value of the board, or an output
     * value of one of its panels. The target must be an input value of
     * one of its panels, or an output value of the board.
     * When the link is not valid, OutReason (if not null) tells why.
     */
    bool CanLink( const FInteractiveStoryboardEndpoint& Source, const FInteractiveStoryboardEndpoint& Target, FText* OutReason = nullptr ) const;

    /**
     * Return where a source leads to.
     *
     * The source is an input value of the board, or an output value of
     * a panel of the board.
     * Return the target of the link of the source: an input value of a
     * panel, or an output value of the board.
     * Return an invalid endpoint if the source is unknown, has no link,
     * or if its link leads to an unknown target.
     */
    FInteractiveStoryboardEndpoint ResolveLink( const FInteractiveStoryboardEndpoint& Source ) const;

    /**
     * Return the step entering the board with an input value.
     *
     * Return a step of kind None if the value is unknown or has no link.
     */
    UFUNCTION( BlueprintCallable, BlueprintPure = false, Category = "Interactive Storyboard|Board|Advanced" )
    FInteractiveStoryboardStep GetEntryStep( FName InputValue ) const;
    //DEV: "BlueprintPure = false" must be added here because it's a const function
    // UHT considers by default BlueprintPure for:
    // - const function
    // - only 1 output parameter

    /**
     * Return the step following a panel exiting with an output value.
     *
     * Return a step of kind None if the panel is not in the board, if
     * the value is unknown, or if it has no link.
     */
    UFUNCTION( BlueprintCallable, BlueprintPure = false, Category = "Interactive Storyboard|Board|Advanced" )
    FInteractiveStoryboardStep GetNextStep( UInteractiveStoryboardPanel* Panel, FName OutputValue ) const;
    //DEV: see above comment for GetEntryStep()

    /**
     * Return the name displayed for a panel of the board.
     *
     * Panels with the same name get an index, like "End", "End (2)".
     */
    UFUNCTION( BlueprintPure, Category = "Interactive Storyboard|Board|Advanced" )
    FText GetPanelDisplayName( UInteractiveStoryboardPanel* Panel ) const;

#if WITH_EDITOR
    /**
     * Return the position, in the board editor, of the node of an input
     * value of the board.
     *
     * Return an unset value if the node was never placed: the board
     * editor then chooses a position.
     */
    TOptional<FIntPoint> GetInputValueNodePosition( FName Value ) const;

    /**
     * Set the position, in the board editor, of the node of an input
     * value of the board.
     */
    void SetInputValueNodePosition( FName Value, const FIntPoint& Position );

    /**
     * Forget the position, in the board editor, of the node of an input
     * value of the board: the node is not placed anymore.
     */
    void ClearInputValueNodePosition( FName Value );

    /**
     * Return the position, in the board editor, of the node of an output
     * value of the board.
     *
     * Return an unset value if the node was never placed: the board
     * editor then chooses a position.
     */
    TOptional<FIntPoint> GetOutputValueNodePosition( FName Value ) const;

    /**
     * Set the position, in the board editor, of the node of an output
     * value of the board.
     */
    void SetOutputValueNodePosition( FName Value, const FIntPoint& Position );

    /**
     * Forget the position, in the board editor, of the node of an output
     * value of the board: the node is not placed anymore.
     */
    void ClearOutputValueNodePosition( FName Value );

    //~ Begin UObject
    virtual EDataValidationResult IsDataValid( FDataValidationContext& Context ) const override;
    virtual void PreEditChange( FProperty* PropertyAboutToChange ) override;
    virtual void PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent ) override;
    //~ End UObject
#endif

private:
    /** Problem of an endpoint of a link. */
    enum class EEndpointError : uint8
    {
        None,
        UnknownPanel,
        UnknownValue,
    };

private:
    /** Check an endpoint used as source (bIsSource) or as target of a link. */
    EEndpointError CheckEndpoint( const FInteractiveStoryboardEndpoint& Endpoint, bool bIsSource ) const;

    /** Return the link of a source, or null if the source has no link. */
    const FInteractiveStoryboardLink* FindLink( const FInteractiveStoryboardEndpoint& Source ) const;

    /** Build the step of a target returned by ResolveLink(). */
    FInteractiveStoryboardStep MakeStep( const FInteractiveStoryboardEndpoint& Target ) const;

    /** Return a description of an endpoint for messages, like "panel 'End' value 'Done'". */
    FText DescribeEndpoint( const FInteractiveStoryboardEndpoint& Endpoint ) const;

    /** Give a new id to the panels without id, or with the id of a previous panel. */
    void EnsureUniquePanelIds();

    /** Return true if this board is reachable from a board, through its board panels. */
    bool IsReachableFrom( const UInteractiveStoryboardBoard* Board, TSet<const UInteractiveStoryboardBoard*>& VisitedBoards ) const;

#if WITH_EDITOR
    /**
     * Rename the board values of the links and of the node positions,
     * after a value of InputValues or OutputValues is renamed.
     */
    void RenameBoardValuesInLinks( const TArray<FName>& OldValues, const TArray<FName>& NewValues, bool bIsInput );
#endif

private:
    /**
     * Ways to enter the board.
     *
     * Each value is linked to an input value of a panel.
     */
    UPROPERTY( EditAnywhere, Category = "Interactive Storyboard|Board", meta = ( AllowPrivateAccess = "true" ) )
    TArray<FName> InputValues;

    /**
     * Ways to exit the board.
     *
     * Output values of panels are linked to these values.
     */
    UPROPERTY( EditAnywhere, Category = "Interactive Storyboard|Board", meta = ( AllowPrivateAccess = "true" ) )
    TArray<FName> OutputValues;

    /** Steps of the board: scenes, other boards, ... */
    UPROPERTY( EditAnywhere, Instanced, Category = "Interactive Storyboard|Board", meta = ( AllowPrivateAccess = "true" ) )
    TArray<TObjectPtr<UInteractiveStoryboardPanel>> Panels;

    /**
     * Links between the values of the board and of its panels.
     *
     * - From an input value of the board to an input value of a panel
     * - From an output value of a panel to an input value of a panel
     * - From an output value of a panel to an output value of the board
     */
    UPROPERTY( EditAnywhere, Category = "Interactive Storyboard|Board", meta = ( AllowPrivateAccess = "true" ) )
    TArray<FInteractiveStoryboardLink> Links;

#if WITH_EDITORONLY_DATA
    /** InputValues before the current edition, to rename the links. */
    TOptional<TArray<FName>> InputValuesBeforeEdit;

    /** OutputValues before the current edition, to rename the links. */
    TOptional<TArray<FName>> OutputValuesBeforeEdit;

    /** Positions of the nodes of the input values, in the board editor. */
    UPROPERTY()
    TMap<FName, FIntPoint> InputNodePositions;

    /** Positions of the nodes of the output values, in the board editor. */
    UPROPERTY()
    TMap<FName, FIntPoint> OutputNodePositions;
#endif
};
