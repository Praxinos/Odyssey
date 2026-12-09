// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019


#pragma once
// Unreal headers
#include "CoreMinimal.h"
#if WITH_EDITOR
#include "MovieSceneClipboard.h"
#endif
// Ariane Headers
#include "ArianeKeyedObject.h"

#include "ArianeDrawingKeyData.generated.h"

class UArianeDrawing;

USTRUCT(BlueprintType)
struct FArianeDrawingKeyData
{
    GENERATED_BODY()

public:
    void RecordGeometry( UArianeDrawing* RecordedDrawing );
    FArianeKeyedObject* GetKeyedObject( const FGuid& ObjectGuid );
    void PostLoad();
    void PostEditUndo();

protected:
    void BuildLookup();

public:
    UPROPERTY(EditAnywhere, Instanced, Category = "Ariane")
    UArianeDrawing* Drawing = nullptr;

protected:
    UPROPERTY( EditAnywhere, Category = "Default" )
    TArray<FInstancedStruct> InstancedKeyedObjects;

    // Cache: Guid -> index in InstancedKeyedObjects. Not serialized, rebuilt on first use by GetKeyedObject()
    TMap<FGuid, int32> KeyedObjectLookup;
};

#if WITH_EDITOR
namespace MovieSceneClipboard
{
    template<>
    inline FName GetKeyTypeName<FArianeDrawingKeyData>()
    {
        return "ArianeDrawingKeyData";
    }
}
#endif
