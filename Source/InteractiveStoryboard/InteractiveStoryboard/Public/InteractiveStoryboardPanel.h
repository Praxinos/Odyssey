// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Misc/Guid.h"
#include "UObject/Object.h"

#include "InteractiveStoryboardPanel.generated.h"

/**
 * A panel of a board: one step of an interactive storyboard.
 *
 * A panel references a content (a scene, another board, ...) and
 * exposes its input and output values, used by the links of the board.
 *
 * The panels are instanced inside their board: each derived class is a
 * kind of content, selectable in the Panels list of the board.
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this class stays in the global namespace.
 */
UCLASS( Abstract, EditInlineNew, DefaultToInstanced, CollapseCategories, BlueprintType, meta = ( DisplayName = "Interactive Storyboard Panel" ) )
class INTERACTIVESTORYBOARD_API UInteractiveStoryboardPanel
    : public UObject
{
    GENERATED_BODY()

    friend class UInteractiveStoryboardBoard;

public:
    UInteractiveStoryboardPanel( const FObjectInitializer& ObjectInitializer );

public:
    /**
     * Return the id of the panel, unique inside its board.
     *
     * The links of the board designate the panel by this id.
     */
    const FGuid& GetId() const;

    /**
     * Return the content of the panel (a scene class, a board, ...).
     *
     * Return null if no content is set.
     */
    virtual UObject* GetContent() const;

    /**
     * Return the name displayed for the panel.
     *
     * Return the label if set, else the name of the content.
     */
    UFUNCTION( BlueprintPure, Category = "Interactive Storyboard|Board|Advanced" )
    FText GetDisplayName() const;

    /** Set the name displayed for the panel, empty to display the content name. */
    void SetLabel( const FText& InLabel );

    /** Return the values a link can enter the panel with. */
    UFUNCTION( BlueprintPure, Category = "Interactive Storyboard|Board|Advanced" )
    virtual TArray<FName> GetInputValues() const;

    /** Return the values the panel can exit with. */
    UFUNCTION( BlueprintPure, Category = "Interactive Storyboard|Board|Advanced" )
    virtual TArray<FName> GetOutputValues() const;

    /** Return true if the value is one of the input values of the panel. */
    bool IsInputValue( FName Value ) const;

    /** Return true if the value is one of the output values of the panel. */
    bool IsOutputValue( FName Value ) const;

#if WITH_EDITOR
    /**
     * Return the position of the node of the panel in the board editor.
     *
     * Return an unset value if the node was never placed: the board
     * editor then chooses a position.
     */
    TOptional<FIntPoint> GetEditorNodePosition() const;

    /** Set the position of the node of the panel in the board editor. */
    void SetEditorNodePosition( const FIntPoint& Position );
#endif

    //~ Begin UObject
    virtual void PostInitProperties() override;
    //~ End UObject

private:
    /** Give a new id to the panel, when its id is already used in its board. */
    void RegenerateId();

private:
    /**
     * Id of the panel, unique inside its board.
     *
     * Copy it into the Panel field of a link, to link this panel.
     */
    UPROPERTY( VisibleAnywhere, AdvancedDisplay, Category = "Interactive Storyboard|Panel", meta = ( AllowPrivateAccess = "true" ) )
    FGuid Id;

    /**
     * Name displayed for the panel, in messages and logs.
     *
     * Leave it empty to display the name of the content.
     */
    UPROPERTY( EditAnywhere, Category = "Interactive Storyboard|Panel", meta = ( AllowPrivateAccess = "true" ) )
    FText Label;

#if WITH_EDITORONLY_DATA
    /** Position of the node of the panel in the board editor, if bHasEditorNodePosition. */
    UPROPERTY()
    FIntPoint EditorNodePosition { 0, 0 };

    /** True once the node of the panel is placed in the board editor. */
    UPROPERTY()
    bool bHasEditorNodePosition { false };
#endif
};
