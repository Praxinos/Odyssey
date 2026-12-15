// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTile.h"

#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "RHIGPUReadback.h"

#include "TileManager/OdysseyTileData.h"
#include "TileManager/OdysseyTileTextureHandle.h"

FOdysseyTile::FOdysseyTile(const FOdysseyTileId& InId)
    : Id(InId)
{
}

void
FOdysseyTile::Initialize()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTile::Initialize);
    CreationTexturePromise = MakeUnique<TPromise<TSharedPtr<FOdysseyTileTextureHandle>>>();
    CreationTexture = CreationTexturePromise->GetFuture().Share();
    TileData = TileDataPromise.GetFuture();

    GPUReadbackPromise = MakeUnique<TPromise<FPartialTextureReadback>>();
    GPUReadback = GPUReadbackPromise->GetFuture();
    GPUIsEmptyReadbackPromise = MakeUnique<TPromise<FPartialBufferReadback>>();
    GPUIsEmptyReadback = GPUIsEmptyReadbackPromise->GetFuture();
    GPUReadbackState = EGPUReadbackState::Idle;
}

void
FOdysseyTile::Initialize(TSharedPtr<FOdysseyTileData> InTileData)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTile::InitializeWithTileData);
    TileData = TileDataPromise.GetFuture();
    TileDataPromise.SetValue(InTileData);

    GPUReadbackState = EGPUReadbackState::Done;
}

void
FOdysseyTile::CompleteReadback(const TSharedPtr<FOdysseyTileData>& InTileData)
{
    CreationTexture = {};
    CreationTexturePromise.Reset();
    TileDataPromise.SetValue(InTileData);
    GPUIsEmptyReadback.Reset();
    GPUIsEmptyReadbackPromise.Reset();
    GPUReadback.Reset();
    GPUReadbackPromise.Reset();
    GPUReadbackState = EGPUReadbackState::Done;
}
