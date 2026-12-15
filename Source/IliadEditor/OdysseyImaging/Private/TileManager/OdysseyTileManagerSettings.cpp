// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "TileManager/OdysseyTileManagerSettings.h"

#include "TileManager/OdysseyTileManager.h"

//Static
UOdysseyTileManagerSettings*
UOdysseyTileManagerSettings::Get()
{
    return CastChecked<UOdysseyTileManagerSettings>(UOdysseyTileManagerSettings::StaticClass()->GetDefaultObject());
}

void
UOdysseyTileManagerSettings::PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent )
{
    // Every budget applies at once.
    const FName Property = PropertyChangedEvent.GetMemberPropertyName();
    if (Property == GET_MEMBER_NAME_CHECKED(UOdysseyTileManagerSettings, MaxUncompressedSize)
        || Property == GET_MEMBER_NAME_CHECKED(UOdysseyTileManagerSettings, MaxCompressedSize)
        || Property == GET_MEMBER_NAME_CHECKED(UOdysseyTileManagerSettings, MaxGPUSize))
    {
        FOdysseyTileManager::Get().EvictTiles();
    }

    Super::PostEditChangeProperty( PropertyChangedEvent );
}

uint64
UOdysseyTileManagerSettings::GetMaxUncompressedBytes() const
{
    return MegabytesToBytes(MaxUncompressedSize);
}

uint64
UOdysseyTileManagerSettings::GetMaxCompressedBytes() const
{
    return MegabytesToBytes(MaxCompressedSize);
}

uint64
UOdysseyTileManagerSettings::GetMaxGPUBytes() const
{
    return MegabytesToBytes(MaxGPUSize);
}

//Static
uint64
UOdysseyTileManagerSettings::MegabytesToBytes( uint64 InMegabytes )
{
    // Clamping the MB count before the multiplication keeps the product below MAX_int64, so it cannot wrap.
    constexpr uint64 BytesPerMB = 1000 * 1000;
    return FMath::Min<uint64>(InMegabytes, MAX_int64 / BytesPerMB) * BytesPerMB;
}
