// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyFrameRendererVersion.h"

#if WITH_EDITORONLY_DATA
FGuid
FOdysseyFrameRendererVersion::GetCurrent()
{
    // Replace this id whenever the renderer gives other pixels for the same content.
    return FGuid(0x3E0B6D54, 0x7C1A4F92, 0xA85D2B61, 0x19F4C7E3);
}
#endif
