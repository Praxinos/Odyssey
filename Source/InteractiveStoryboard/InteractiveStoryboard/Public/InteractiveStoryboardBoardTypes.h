// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Misc/Guid.h"

#include "InteractiveStoryboardBoardTypes.generated.h"

class UInteractiveStoryboardPanel;

/**
 * An end of a link of a board.
 *
 * It designates a value of either:
 * - the board itself, when Panel is not valid: one of its input values
 *   (as a source) or one of its output values (as a target)
 * - a panel of the board, identified by its id: one of its output values
 *   (as a source) or one of its input values (as a target)
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this struct stays in the global namespace.
 */
USTRUCT()
struct INTERACTIVESTORYBOARD_API FInteractiveStoryboardEndpoint
{
    GENERATED_BODY()

public:
    FInteractiveStoryboardEndpoint() = default;
    FInteractiveStoryboardEndpoint( const FGuid& InPanel, FName InValue );

public:
    /** Return true if the endpoint designates a value of the board itself. */
    bool IsBoard() const;

    /** Return true if the endpoint designates a value (Value is not None). */
    bool IsValid() const;

    bool operator==( const FInteractiveStoryboardEndpoint& Other ) const;

public:
    /**
     * Id of the panel of the endpoint.
     *
     * Leave it empty (invalid) to designate the board itself.
     * The id of a panel is in its Advanced properties, to copy it here.
     */
    UPROPERTY( EditAnywhere, Category = "Interactive Storyboard|Board" )
    FGuid Panel;

    /** Input or output value of the panel, or of the board. */
    UPROPERTY( EditAnywhere, Category = "Interactive Storyboard|Board" )
    FName Value;
};

/**
 * A link of a board, from a source to a target.
 *
 * The source is an input value of the board, or an output value of a
 * panel. The target is an input value of a panel, or an output value
 * of the board.
 *
 * A source has at most one link, so the next step is never ambiguous.
 * A target can be reached by several links.
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this struct stays in the global namespace.
 */
USTRUCT()
struct INTERACTIVESTORYBOARD_API FInteractiveStoryboardLink
{
    GENERATED_BODY()

public:
    FInteractiveStoryboardLink() = default;
    FInteractiveStoryboardLink( const FInteractiveStoryboardEndpoint& InSource, const FInteractiveStoryboardEndpoint& InTarget );

public:
    /** Input value of the board, or output value of a panel. */
    UPROPERTY( EditAnywhere, Category = "Interactive Storyboard|Board" )
    FInteractiveStoryboardEndpoint Source;

    /** Input value of a panel, or output value of the board. */
    UPROPERTY( EditAnywhere, Category = "Interactive Storyboard|Board" )
    FInteractiveStoryboardEndpoint Target;
};

/**
 * Kind of a step of a board.
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this enum stays in the global namespace.
 */
UENUM( BlueprintType )
enum class EInteractiveStoryboardStepKind : uint8
{
    /** There is no next step: unknown value, or no link. */
    None,
    /** The next step enters a panel of the board. */
    Panel,
    /** The next step exits the board. */
    BoardOutput,
};

/**
 * Next step of a board, as returned to Blueprints.
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this struct stays in the global namespace.
 */
USTRUCT( BlueprintType )
struct INTERACTIVESTORYBOARD_API FInteractiveStoryboardStep
{
    GENERATED_BODY()

public:
    /** Kind of the step: enter a panel, exit the board, or nothing. */
    UPROPERTY( BlueprintReadOnly, Category = "Interactive Storyboard|Board|Advanced" )
    EInteractiveStoryboardStepKind Kind { EInteractiveStoryboardStepKind::None };

    /** Panel to enter, if Kind is Panel. */
    UPROPERTY( BlueprintReadOnly, Category = "Interactive Storyboard|Board|Advanced" )
    TObjectPtr<UInteractiveStoryboardPanel> Panel;

    /**
     * Value of the step.
     *
     * - Input value of the panel to enter, if Kind is Panel
     * - Output value of the board, if Kind is BoardOutput
     */
    UPROPERTY( BlueprintReadOnly, Category = "Interactive Storyboard|Board|Advanced" )
    FName Value;
};
