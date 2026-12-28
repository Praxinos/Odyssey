// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019


#pragma once

// Unreal headers
#include "CoreMinimal.h"

// What changed in a Painting3DComponent since its last Update. Sent to OnPreUpdate / OnPostUpdate
struct ARIANE_API FArianePainting3DComponentInvalidationFlags
{
    FArianePainting3DComponentInvalidationFlags();

    FArianePainting3DComponentInvalidationFlags& OR( const FArianePainting3DComponentInvalidationFlags& RHS );
    FArianePainting3DComponentInvalidationFlags& SetAll();
    FArianePainting3DComponentInvalidationFlags& Clear();

    FArianePainting3DComponentInvalidationFlags& SetSelection() { Selection = 1; return *this; };
    FArianePainting3DComponentInvalidationFlags& SetHierarchy() { Hierarchy = 1; return *this; };
    FArianePainting3DComponentInvalidationFlags& SetDrawing()   { Drawing   = 1; return *this; };

    uint32 Selection : 1; // the layer selection changed
    uint32 Hierarchy : 1; // layers were added, removed or moved
    uint32 Drawing   : 1; // a vector layer displays another drawing (Sequencer keys)
};
