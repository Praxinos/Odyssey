// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Engine/TextureDefines.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/NotNull.h"
#include "Templates/Function.h"
#include "TickableEditorObject.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/WeakObjectPtr.h"

#include "OdysseyInvalidTileMap.h"
#include "OdysseyTexture2DUpdateMode.h"

#include <ULIS>

class FEditPropertyChain;
class FObjectPostSaveContext;
class FObjectPreSaveContext;
class FOdysseyRenderPreview;
class FOdysseySurfaceTexture2DEditable;
class IOdysseyTextureRenderingAbility;
class UPackage;
class UTexture2D;
struct FPropertyChangedEvent;

/**
 * Keeps a texture up to date with the render of a node.
 *
 * - The source of the texture, which is saved, holds the final render of the node (EOdysseyRenderingType::Render).
 * - While the texture is edited (between BeginEditing() and EndEditing()), the texture displays the edited render
 *   (EOdysseyRenderingType::Editor), which shows the view preview and the editor display options.
 *
 * The owner tells which areas of the render changed with Invalidate(); the update mode decides when they are rendered.
 * The node and the texture are not owned: the node must outlive the updater, and the updater does nothing once the
 * texture is destroyed. Game thread only.
 */
class FOdysseyTexture2DUpdater : public FTickableEditorObject
{
public:
    /** Returns the format of the render target the node is rendered into; read at each update. */
    using FGetCompositingFormat = TFunction<ETextureRenderTargetFormat()>;

    virtual ~FOdysseyTexture2DUpdater() override;

    /**
     * @param InNode The node rendered into the texture.
     * @param InTexture The texture to keep up to date; the areas to update are tiles of its source size.
     * @param InGetCompositingFormat See FGetCompositingFormat.
     */
    FOdysseyTexture2DUpdater(const IOdysseyTextureRenderingAbility& InNode, TNotNull<UTexture2D*> InTexture, FGetCompositingFormat InGetCompositingFormat);

    FOdysseyTexture2DUpdater(const FOdysseyTexture2DUpdater&) = delete;
    FOdysseyTexture2DUpdater& operator=(const FOdysseyTexture2DUpdater&) = delete;

    /** Uncompresses the texture so that it can display the edited render at each update. */
    void BeginEditing();

    /**
     * Restores the compression of the texture, writes the final render into its source, and drops the view preview
     * and the render target.
     */
    void EndEditing();

    /** Returns the surface holding the displayed pixels while the texture is edited, null otherwise. */
    TSharedPtr<FOdysseySurfaceTexture2DEditable> GetSurface() const;

    /**
     * Sets the view preview rendered into the texture while it is edited, e.g. the uncommitted edits of a tool.
     * The texture source never holds the preview.
     *
     * @param Preview The preview; null to render without preview.
     */
    void SetRenderPreview(TSharedPtr<FOdysseyRenderPreview> Preview);

    /**
     * Marks areas of the render of the node as changed, and updates the texture when the update mode is Instantaneous.
     *
     * @param Rects The changed areas; empty for the whole texture.
     */
    void Invalidate(TConstArrayView<FIntRect> Rects);

    /** Sets when the texture is updated, and updates it when the mode is Instantaneous. OnTick by default. */
    void SetUpdateMode(EOdysseyTexture2DUpdateMode Mode);

    /** Returns when the texture is updated. */
    EOdysseyTexture2DUpdateMode GetUpdateMode() const;

    /** Renders the changed areas into the texture now: its displayed pixels while it is edited, its source otherwise. */
    void Update();

    //~ Begin FTickableEditorObject interface
    /** Uploads the displayed pixels when asked, and updates the texture when the update mode is OnTick. */
    virtual void Tick(float DeltaTime) override;
    /** Returns the stat the ticks of the updaters are counted under. */
    virtual TStatId GetStatId() const override;
    //~ End FTickableEditorObject interface

public:
    //~ Begin Access for the automation tests only: nothing else must call these functions

    /** Returns true while the updater holds the render target the node is rendered into. For the automation tests only. */
    bool HasRenderTarget() const;

    //~ End Access for the automation tests only

private:
    /** Creates the render target when missing, and gives it the compositing format and the size of the texture. */
    void PrepareRenderTarget(TNotNull<UTexture2D*> TextureToRender);

    /** Removes the compression and the mipmaps of the texture, saving its settings, so that its resource can be edited. */
    void UncompressTexture();

    /** Restores the settings UncompressTexture() saved and writes the final render into the texture source. */
    void CompressTexture();

    /** Renders Rects of the edited render (EOdysseyRenderingType::Editor) into the edited texture, which displays it. */
    void UpdateDisplayedPixels(TNotNull<UTexture2D*> TextureToRender, const TArray<FIntRect>& Rects);

    /** Renders Rects of the final render (EOdysseyRenderingType::Render) into the same areas of InOutDestination. */
    void RenderFinalPixels(TNotNull<UTexture2D*> TextureToRender, TConstArrayView<FIntRect> Rects, ::ULIS::FBlock& InOutDestination);

    /** Writes the final render of the whole texture into its source; the displayed pixels are kept. */
    void UpdateTextureSource();

    /**
     * Uploads the edited render the surface holds into the texture resource, without rendering it again.
     * Called once the texture resource was rebuilt from the source, which holds the final render.
     */
    void UploadDisplayedPixels();

    /** Returns true when the view preview replaces a node of the render. */
    bool HasPreviewOverrides() const;

    /** Stops listening to the engine events BeginEditing() listens to. */
    void UnbindEditingEvents();

    /** Stops listening to the view preview. */
    void UnbindRenderPreview();

    /** Invalidates the areas the view preview changed; empty for the whole texture. */
    void OnRenderPreviewInvalidated(const TArray<FIntRect>& Rects);
    /** Writes the texture source before a property of the texture changes: the engine may read it. */
    void OnPreObjectPropertyChanged(UObject* Object, const FEditPropertyChain& PropertyChain);
    /** Asks to upload the displayed pixels after a property change which rebuilds the texture resource from the source. */
    void OnObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& PropertyChangedEvent);
    /** Restores the compression of the texture and writes its source before its package is saved. */
    void OnPackagePreSave(UPackage* Package, FObjectPreSaveContext ObjectSaveContext);
    /** Uncompresses the texture again once its package is saved, and uploads the displayed pixels. */
    void OnPackageSaved(const FString& PackageFilename, UPackage* Package, FObjectPostSaveContext ObjectSaveContext);

private:
    /** The node rendered into the texture. */
    const IOdysseyTextureRenderingAbility& Node;
    /** The texture kept up to date. */
    TWeakObjectPtr<UTexture2D> Texture;
    /** Provides the format of the render target; see FGetCompositingFormat. */
    FGetCompositingFormat GetCompositingFormat;

    /** The render target the node is rendered into, created at the first update and dropped when the edition ends. */
    TStrongObjectPtr<UTextureRenderTarget2D> RenderTarget;

    /** The displayed pixels of the texture while it is edited. */
    TSharedPtr<FOdysseySurfaceTexture2DEditable> Surface;
    /** The compression setting of the texture, restored when the edition ends. */
    uint8 SavedCompressionNone = 0;
    /** The mipmap setting of the texture, restored when the edition ends. */
    TextureMipGenSettings SavedMipGenSettings = TMGS_FromTextureGroup;

    /** When the changed areas are rendered into the texture. */
    EOdysseyTexture2DUpdateMode UpdateMode = EOdysseyTexture2DUpdateMode::OnTick;
    /** The areas of the render changed since the last update. */
    FOdysseyInvalidTileMap InvalidTileMap;
    /** The view preview rendered while the texture is edited; may be null. */
    TSharedPtr<FOdysseyRenderPreview> RenderPreview;
    /** The subscription of OnRenderPreviewInvalidated() to RenderPreview. */
    FDelegateHandle RenderPreviewInvalidatedHandle;
    /** Set by OnObjectPropertyChanged(); the next Tick() uploads the displayed pixels. */
    bool bUploadDisplayedPixels = false;
};
