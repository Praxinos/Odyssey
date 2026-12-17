// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"

#include "OdysseyAnimationSource.generated.h"

class IOdysseyTextureRenderingAbility;

UINTERFACE(MinimalAPI, meta=(CannotImplementInterfaceInBlueprint))
class UOdysseyAnimationSource : public UInterface
{
    GENERATED_BODY()
};

/**
 * @brief The source, in editor, of the rendering of the UOdysseyAnimation owning the asset user data implementing it
 *
 * At runtime, an animation only plays its saved images. In editor, it renders, composes and bounds itself through
 * the rendering ability returned by the first of its asset user data implementing this interface, so that edits
 * are displayed live. The layer stack user data, owned by an editor module, implements it.
 */
class ODYSSEYANIMATION_API IOdysseyAnimationSource
{
    GENERATED_BODY()

public:
#if WITH_EDITOR
    /**
     * @brief Returns the rendering ability rendering the animation in editor
     *
     * @return The rendering ability of this source, or nullptr when it has none
     */
    virtual const IOdysseyTextureRenderingAbility* GetRenderingAbility() const = 0;
#endif
};
