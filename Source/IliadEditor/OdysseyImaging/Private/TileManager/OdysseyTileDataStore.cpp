// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileDataStore.h"

#include "Logging/StructuredLog.h"

#include "TileManager/OdysseyTileData.h"
#include "TileManager/OdysseyTileManagerLog.h"

FOdysseyTileDataStore::FScope::FScope(FOdysseyTileDataStore& InStore)
    : Store(InStore)
    , Lock(&InStore.Mutex)
{
}

TSharedRef<FOdysseyTileData>
FOdysseyTileDataStore::FScope::FindOrAddUncompressed(const FIoHash& InHash, const FSharedBuffer& InBuffer)
{
    // Checking a candidate of the same hash may decompress, wait for the compression of, or read from disk its buffer
    // (residency lock, then possibly CacheStateMutex of the candidate).
    const FMemoryView BufferView = InBuffer.GetView();
    if (const TSharedPtr<FOdysseyTileData> TileData = Store.FindTileData(InHash, BufferView))
    {
        return TileData.ToSharedRef();
    }

    TSharedRef<FOdysseyTileData> TileData = FOdysseyTileData::FromUncompressedBuffer(Store.Services, InHash, InBuffer);
    Store.HashToTileData.Add(InHash, TileData);
    return TileData;
}

TSharedRef<FOdysseyTileData>
FOdysseyTileDataStore::FScope::FindOrAddCompressed(const FIoHash& InHash, const FCompressedBuffer& InCompressedBuffer)
{
    // Without a data of the same hash, the content is new: no need to decompress it. The new data is queued to the disk
    // cache under the store lock (disk file queue lock).
    if (!Store.HashToTileData.Contains(InHash))
    {
        TSharedRef<FOdysseyTileData> TileData = FOdysseyTileData::FromCompressedBuffer(Store.Services, InHash, InCompressedBuffer);
        Store.HashToTileData.Add(InHash, TileData);
        return TileData;
    }

    const FSharedBuffer Buffer = InCompressedBuffer.Decompress();
    const FMemoryView BufferView = Buffer.GetView();
    if (const TSharedPtr<FOdysseyTileData> TileData = Store.FindTileData(InHash, BufferView))
    {
        return TileData.ToSharedRef();
    }

    TSharedRef<FOdysseyTileData> TileData = FOdysseyTileData::FromBuffers(Store.Services, InHash, Buffer, InCompressedBuffer);
    Store.HashToTileData.Add(InHash, TileData);
    return TileData;
}

int64
FOdysseyTileDataStore::FScope::Num() const
{
    return Store.HashToTileData.Num();
}

FOdysseyTileDataStore::FOdysseyTileDataStore(const FOdysseyTileServices& InServices)
    : Services(InServices)
{
}

TSharedPtr<FOdysseyTileData>
FOdysseyTileDataStore::FindTileData(const FIoHash& InHash, FMemoryView InBuffer) const
{
    TArray<TSharedPtr<FOdysseyTileData>> Candidates;
    HashToTileData.MultiFind(InHash, Candidates, false);
    for (const TSharedPtr<FOdysseyTileData>& Candidate : Candidates)
    {
        FSharedBuffer CandidateBuffer;
        if (!Candidate->GetUncompressedBuffer(CandidateBuffer))
        {
            UE_LOGF(LogOdysseyTileManager, Warning, "FindTileData: cannot read the buffer of tile data %ls.", *LexToString(InHash));
            continue;
        }

        const FMemoryView CandidateView = CandidateBuffer.GetView();
        if (CandidateView.EqualBytes(InBuffer))
        {
            return Candidate;
        }
    }
    return nullptr;
}
