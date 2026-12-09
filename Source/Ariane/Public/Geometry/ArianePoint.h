// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

// Unreal headers
#include "CoreMinimal.h"

#include "ArianePoint.generated.h"

USTRUCT(BlueprintType)
struct ARIANE_API FArianePoint
{
    GENERATED_BODY()

public:
    /**
        * @brief Get the class type
        * @return the class type
        */
    static uint32 StaticClass() { return 0x9e865243; }; // value is crc32 FArianePoint

    /**
        * @brief Get the object type
        * @return the object type
        */
    virtual uint32 GetClass() { return StaticClass(); };
    virtual bool HasBaseClass( uint32 BaseClassID );

public:
    virtual ~FArianePoint();
    FArianePoint();


    /**
        * @brief Constructor
        * @param X coordinate along the X axis.
        * @param Y coordinate along the Y axis.
        * @param Z coordinate along the Z axis.
        */
    FArianePoint( double X, double Y, double Z );

    /**
        * @brief Constructor
        * @param InPosition vertex's position.
        */
    FArianePoint( const FVector& InPosition );

    /** Get the vertex's position */
    const FVector& GetPosition();

    /**
        * @brief Set the vertex's position in space.
        * @param X coordinate along the X axis.
        * @param Y coordinate along the Y axis.
        * @param Z coordinate along the Z axis.
        */
    void SetPosition( double X, double Y, double Z );

    /**
        * @brief Set the vertex's position in space.
        * @param InPosition vertex's position.
        */
    void SetPosition( const FVector& InPosition );

    /** Run any object-specific task required immediately after undoing / redoing */
    virtual void PostEditUndo(){};

    /** Run any object-specific task required immediately after loading */
    virtual void PostLoad(){};

protected:
    /**
        * @brief Set the handle's position
        * @param InPosition the desired handle's position
        */
    virtual void SetPosition_Private( const FVector& InPosition );

protected:
    UPROPERTY( EditAnywhere, Category = "Default" )
    FVector Position;
};

template<>
struct TStructOpsTypeTraits<FArianePoint> : public TStructOpsTypeTraitsBase2<FArianePoint>
{
    enum
    {
        // Reflection copies (templates, spawnables) go property by property: runtime pointers keep the
        // default constructor values instead of being shared with the source.
        WithCopy = false
    };
};
