// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "MeshPaintTypes.h"

class IMeshPaintGeometryAdapter;
class UMeshComponent;

class FOdysseyViewportDrawingEditorUtils
{
public:
    static void RetrieveTexturesForComponent(const UMeshComponent* Component, TArray<FPaintableTexture>& OutTextures);
    /**
     * Draw in black, on a white SeamRenderTexture, the UV triangles of the mesh whose material uses Texture or RenderTargetTexture.
     *
     * @param iMeshAdapter Geometry adapter built for MeshComponent.
     * @param UVSet        Texture coordinate channel the triangles are drawn with.
     * @return Always false: the result is not used.
     */
    static bool GenerateSeamMask(UMeshComponent* MeshComponent, const IMeshPaintGeometryAdapter& iMeshAdapter, int32 UVSet, UTextureRenderTarget2D* SeamRenderTexture, UTexture* Texture, UTextureRenderTarget2D* RenderTargetTexture);
    static void CopyTextureToRenderTargetTexture(UTexture* SourceTexture, UTextureRenderTarget2D* RenderTargetTexture, ERHIFeatureLevel::Type FeatureLevel);

private:
    /** Triangles of the LOD 0 index buffer whose material uses iTexture or, when not null, iRenderTargetTexture; empty when iTexture is null. */
    static TArray<int32> FindTrianglesUsingTexture(TNotNull<const UMeshComponent*> iMeshComponent, const UTexture* iTexture, const UTextureRenderTarget2D* iRenderTargetTexture);
    static void InternalQueryPaintableTextures(int32 MaterialIndex, const UMeshComponent* MeshComponent, int32& OutDefaultIndex, TArray<struct FPaintableTexture>& InOutTextureList);
};
