// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019
#pragma once

#include "CoreMinimal.h"

#include "OdysseyRenderingFlags.h"
#include "OdysseyRenderingType.h"
#include "OdysseyTextureRenderingAbility.h"

struct FOdysseyRenderOverride;

/**
 * Render settings owned by a module, added to a request with FOdysseyRenderContext::FindOrAddExtension<T>().
 * T must define "static FName TypeName()", the key of the extension. Implementations are copied with the request (Clone()).
 * E.g. FOdysseyAnimationRenderContext (the frame to render), FOdysseyLayerStackRenderContext (overrides of layer properties).
 */
struct ODYSSEYRENDERING_API IOdysseyRenderContextExtension
{
    virtual ~IOdysseyRenderContextExtension() = default;
    virtual TUniquePtr<IOdysseyRenderContextExtension> Clone() const = 0;
};

/**
 * Render callbacks of one node of a request, registered in FOdysseyRenderContext::Overrides by rendering id.
 * IOdysseyTextureRenderingAbility::BuildRenderFunction() applies them in this order:
 *   1. FOdysseyRenderContext::Filter may skip the node;
 *   2. RenderReplacement replaces the whole render of the node, or else the node builds its own;
 *   3. ContentReplacement replaces the content of the node, rendered with its content transform
 *      (e.g. the target of an edit session);
 *   4. ContentDecorator wraps the content render, even when the node has no content;
 *   5. the color conversion of the content of non-composite nodes, from the node itself (GetContentColorConversion());
 *   6. the underlay and the overlay of the node are drawn under and over its content: the content callbacks leave them as they are;
 *   7. RenderDecorator wraps the whole render of the node.
 * When RenderReplacement is set, steps 3 to 6 are skipped. Every callback is optional. Module-specific settings live in extensions.
 */
struct ODYSSEYRENDERING_API FOdysseyRenderOverride
{
    using FRenderFunction = IOdysseyTextureRenderingAbility::FRenderFunction;
    using FDecorator = TFunction<FRenderFunction(FRenderFunction)>;

    FRenderFunction RenderReplacement;
    FDecorator RenderDecorator;
    FRenderFunction ContentReplacement;
    FDecorator ContentDecorator;
};

/** Per-request state, resolved on the game thread when the render function is built. Never store on an asset. */
struct ODYSSEYRENDERING_API FOdysseyRenderContext
{
    /** Returns false to skip a node, with everything it renders. */
    using FFilter = TFunction<bool(const IOdysseyTextureRenderingAbility&)>;

    FOdysseyRenderContext() = default;
    FOdysseyRenderContext(const FOdysseyRenderContext& Other);
    FOdysseyRenderContext& operator=(const FOdysseyRenderContext& Other);
    FOdysseyRenderContext(FOdysseyRenderContext&&) = default;
    FOdysseyRenderContext& operator=(FOdysseyRenderContext&&) = default;

    template <typename T> T& FindOrAddExtension()
    {
        TUniquePtr<IOdysseyRenderContextExtension>& Entry = Extensions.FindOrAdd(T::TypeName());
        if (!Entry)
        {
            Entry = MakeUnique<T>();
        }
        return static_cast<T&>(*Entry);
    }
    template <typename T> const T* GetExtension() const
    {
        const TUniquePtr<IOdysseyRenderContextExtension>* Entry = Extensions.Find(T::TypeName());
        return Entry ? static_cast<const T*>(Entry->Get()) : nullptr;
    }
    bool ShouldRender(const IOdysseyTextureRenderingAbility& Node) const;
    const FOdysseyRenderOverride* Find(const IOdysseyTextureRenderingAbility& Node) const;

    TMap<FGuid, FOdysseyRenderOverride> Overrides;
    FFilter Filter;
    /** What every node of this request shows. */
    EOdysseyRenderingType Type = EOdysseyRenderingType::Render;
    /** The options shared by every node of this request. */
    EOdysseyRenderingFlags Flags = EOdysseyRenderingFlags::None;

private:
    TMap<FName, TUniquePtr<IOdysseyRenderContextExtension>> Extensions;
};

/** View-local preview; callbacks must retain resources by value until GPU work completes. */
class ODYSSEYRENDERING_API FOdysseyRenderPreview
{
public:
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnInvalidated, const TArray<FIntRect>&);
    const FOdysseyRenderContext& GetContext() const;
    FOnInvalidated& OnInvalidated();
    /**
     * @param InContext The context of the next renders.
     * @param bInvalidate False when the new context renders the same pixels as the previous one, e.g. a replacement
     *                    showing the current content, so that nothing needs to be rendered again.
     */
    void SetContext(FOdysseyRenderContext InContext, bool bInvalidate = true);
    /** Empty rectangles invalidate everything; otherwise use destination-space bounds. */
    void Invalidate(const TArray<FIntRect>& Rects);
    void Reset();
private:
    FOdysseyRenderContext Context;
    FOnInvalidated Invalidated;
};
