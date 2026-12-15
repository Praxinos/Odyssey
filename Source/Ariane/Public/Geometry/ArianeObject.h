// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

// Unreal headers
#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "DynamicMeshBuilder.h"
// Ariane Headers
#include "ArianeID.h"
#include "ArianeCoreEnums.h"

#include "ArianeObject.generated.h"

class UArianePainting3DComponent;
struct FArianeObject;
struct FArianeGroup;
struct FArianeTag;
class UArianeLayerVector;
class UArianeDrawing;
struct FArianeKeyedObject;

// we create our own flag structure to allow any number of flags
USTRUCT(BlueprintType)
struct ARIANE_API FArianeObjectInvalidationFlags
{
GENERATED_BODY()

public:
    static const uint32 StaticClass() { return 0xd8793c00; }; // value is crc32 FArianeObjectInvalidationFlags
    virtual uint32 GetClass() { return StaticClass(); };
    virtual bool HasBaseClass( uint32 BaseClass ) const;

public:
    virtual FArianeObjectInvalidationFlags& AND( const FArianeObjectInvalidationFlags& RHS );
    virtual FArianeObjectInvalidationFlags& OR( const FArianeObjectInvalidationFlags& RHS );
    virtual FArianeObjectInvalidationFlags& SetAll();
    virtual FArianeObjectInvalidationFlags& Clear();
    virtual bool HasAny();

public:
    FArianeObjectInvalidationFlags& SetAltered()   { Altered   = 1; return *this; };
    FArianeObjectInvalidationFlags& SetSelected()  { Selected  = 1; return *this; };
    FArianeObjectInvalidationFlags& SetHierarchy() { Hierarchy = 1; return *this; };
    FArianeObjectInvalidationFlags& SetColor()     { Color     = 1; return *this; };
    FArianeObjectInvalidationFlags& SetTags()      { Tags      = 1; return *this; };
    FArianeObjectInvalidationFlags& SetName()      { Name      = 1; return *this; };
    FArianeObjectInvalidationFlags& SetTransform() { Transform = 1; return *this; };
    FArianeObjectInvalidationFlags& SetVisibility() { Visibility = 1; return *this; };

public:
    uint32 Selected  : 1 = 0;
    uint32 Altered   : 1 = 0;
    uint32 Hierarchy : 1 = 0;
    uint32 Color     : 1 = 0;
    uint32 Tags      : 1 = 0;
    uint32 Name      : 1 = 0;
    uint32 Transform : 1 = 0;
    uint32 Visibility : 1 = 0;
};

USTRUCT(BlueprintType)
struct ARIANE_API FArianeObject
{
GENERATED_BODY()

public:
    enum class ECopyFlags : uint8
    {
        IgnoreTags             = ( 1 << 0 ),
        Rename                 = ( 1 << 1 ),
        AsBezier               = ( 1 << 2 ),
        AsPolyline             = ( 1 << 3 ),
        PrimitiveAsPath        = ( 1 << 4 ),
    };

    struct FCopyArgs
    {
        ECopyFlags Flags = {}; // init as zero
        EArianeAllocationModel AllocationModel;
        UArianeDrawing* Drawing = nullptr;
    };

    enum class ETraversalReturnValue{ Continue, IgnoreChildren, Stop };
    enum class ETraversalPolicy{ AllChildren, InvalidatedChildren };
    enum class ETransformPolicy{ KeepRelative, KeepAbsolute };

    enum class EUpdateFlags : uint8
    {
        None            =          0,
        Interactive     = ( 1 << 0 ),
        KeepInvalidated = ( 1 << 1 ),
    };

public:
    /**
        * @brief Get the class type
        * @return the class type
        */
    static uint32 StaticClass() { return 0x7b527cb6; }; // value is crc32 FArianeObject

    /**
        * @brief Get the object type
        * @return the object type
        */
    virtual uint32 GetClass() { return StaticClass(); };
    virtual bool HasBaseClass( uint32 iBaseClassID );

public:
    virtual ~FArianeObject();

    FArianeObject();
    FArianeObject( UArianeDrawing* InDrawing
                 , const FName& InName
                 , EArianeAllocationModel InAllocationModel );

    /**
        * @brief Add a child to this object at the end of the list of children.
        * @param Child the child to add
        * @param TransformPolicy
        * @param bRenumber update the children's ChildIndex. false only while the hierarchy is rebuilt, see SortChildren()
        */
    void AppendChild( FArianeObject* Child, FArianeObject::ETransformPolicy TransformPolicy, bool bRenumber = true );

    /**
        * @brief Add a child to this object at the beginning of the list of children.
        * @param Child the child to add
        */
    void PrependChild( FArianeObject* Child, FArianeObject::ETransformPolicy TransformPolicy );

    /**
        * @brief Insert a child to this object's list of children.
        * @param Child the child to add
        * @param InsertAfter insert the added child after this one.
        * @param bRenumber update the children's ChildIndex. false only while the hierarchy is rebuilt, see SortChildren()
        */
    void InsertChild( FArianeObject* Child, FArianeObject* InsertAfter, FArianeObject::ETransformPolicy TransformPolicy, bool bRenumber = true );

    /**
        * @brief Mark the object as invalidated. It will also invalidate the whole chain of parents.
        * @param InInvalidationFlags the setted flags. They will be combined with the existing ones (via the OR operand).
        */
    void Invalidate( const FArianeObjectInvalidationFlags& InInvalidationFlags );

    /**
        * @brief Get the list of invalidated children, recursively if desired.
        * @param OutInvalidatedObjects the array to fill with invalidated children.
        * @param bRecurse recurse inside sub-objects.
        */
    void GetInvalidatedChildren( TArray<FArianeObject*>& OutInvalidatedObjects, bool bRecurse );

    TArray<FArianeObject*>& GetInvalidatedChildren();

    /**
        * @brief Update the object
        * @param bRecurse Update recursively
        */
    virtual bool Update( EUpdateFlags UpdateFlags, bool bRecurse );

    /** Get the invalidation flags */
    virtual FArianeObjectInvalidationFlags& GetInvalidationFlags();

    /** Get object's bounds */
    const FBox& GetBoundingBox() const;

    /** Update object's bounds */
    virtual void UpdateBoundingBox( EUpdateFlags UpdateFlags );

    /** Run any object-specific task required immediately after loading an object */
    virtual void PostLoad();

    /** Run any object-specific task required immediately after undoing / redoing */
    virtual void PostEditUndo();

    /**
        * @brief Export object's properties to another object
        * @param DestObject the object that will receive the properties
        */
    virtual void ExportProperties( FArianeObject* DestObject );

    /** Get object's translation */
    FVector GetTranslation();

    /** Get object's rotation */
    FVector GetRotation();

    /** Get object's scaling */
    FVector GetScaling();

    /** Get object's Guid */
    FGuid GetGuid();

    /**
        * @brief Run a function to each object of the object tree
        * @param Callback the function to run
        */
    static void Traverse( FArianeObject* Object
                        , ETraversalPolicy TraversalPolicy
                        , TFunctionRef<ETraversalReturnValue(FArianeObject*)> Callback );

    static void Traverse( TArray<FArianeObject*>& Objects
                       , ETraversalPolicy TraversalPolicy
                       , TFunctionRef<ETraversalReturnValue(FArianeObject*)> Callback );

    /** Get object's parent object */
    FArianeObject* GetParent();

    /**
        * @brief Set this objects' parent object
        * @param Parent the parent
        */
    void SetParent( FArianeObject* Parent );

    /**
        * @brief Remove a child object from this object
        * @param bRemoveFromInstancedObjects true to also unallocate the child.
        */
    void RemoveChild( FArianeObject* ChildToRemove, bool bRemoveFromInstancedObjects );

    /**
        * @brief Get the object's visibility
        * @param bInHierarchical true if it should consider the whole chain of parent objects as well, false otherwise
        * @return true or false
        */
    virtual bool IsVisible( bool bInHierarchical );

    /** Get the drawing layer this object belongs to */
    UArianeDrawing* GetDrawing();

    /** Set the drawing layer this object belongs to */
    virtual void ResetDrawing( UArianeDrawing* InDrawing );

    //FSimpleMulticastDelegate & GetOnPostInvalidatedDelegate();

    /** Called when the object is added to a parent object */
    virtual void Added(){};

    /** Called when the object is removed from a parent object */
    virtual void Removed(){};

    /**
        * @brief Get the object's name
        * @return a reference to the object's name.
        */
    const FName& GetName();

    const FTransform& GetTransform();

#if WITH_EDITOR
    virtual FColor GetHUDForegroundColor();
#endif
    FArianeObject* GetAncestorByClass( uint32 iClass, bool iBaseClass, bool iSelf );
    bool HasAncestor( FArianeObject* CandidateAncestor );
    TArray<FArianeObject*>& GetChildren();
    const TArray<FArianeObject*>& GetChildren() const;

    void SetExpanded( bool bInExpanded );
    bool IsExpanded();
    bool IsSelected();
    UArianePainting3DComponent* GetPainting3DComponent();
    // Null for a detached drawing (not displayed: sequencer key, orphan)
    UArianeLayerVector* GetVectorLayer();
    // Rewrites the render item of a mesh (see ArianeLayerVector.cpp). Nothing for the other objects
    virtual void RefreshRenderItem();
    // Invalidates this object and every object below it: a change that applies below (inherited visibility, HUD color)
    void InvalidateTree( const FArianeObjectInvalidationFlags& InInvalidationFlags );
    FArianeTag* GetTagByGuid( const FGuid& InGuid );
    const TArray<FArianeTagID>& GetTags() const;
    TArray<FArianeTagID>& GetTags();
    FArianeGroup* GetRootGroup();
    void TransferChild( FArianeObject* FosterChild, FArianeObject* InsertAfter );
    FArianeObject* GetPreviousChild( FArianeObject* Child );
    void SetVisible( bool bInVisible );
    void SetName( const FName& InName );
    void SetSelected( bool bInSelected );
    static void TraverseBackwards( FArianeObject* Object, TFunctionRef<ETraversalReturnValue(FArianeObject*)> Callback );

    FArianeObject* Copy( const FCopyArgs& CopyArgs
                       , TFunctionRef<void( FArianeObject*, const FCopyArgs& )> PreCallback
                       , TFunctionRef<void( FArianeObject*, FArianeObject*, const FCopyArgs& )> PostCallback );
    FArianeObject* Copy( const FCopyArgs& CopyArgs );
    void AddTag( FArianeTag* Tag );
    EArianeAllocationModel GetAllocationModel();
    static uint32 GetCommonClass( const TArray<FArianeObject*>& Objects );
    virtual void UpdateShape( EUpdateFlags UpdateFlags );
    void UpdateTransform();
    void SetTranslation( double InX, double InY, double InZ );
    void SetTranslation( const FVector& InTranslation );
    void SetRotation( double InX, double InY, double InZ );
    void SetRotation( const FVector& InRotation );
    void SetScaling( double InX, double InY, double InZ );
    void SetScaling( const FVector& InScaling );
    const FTransform& GetLocalTransform();
    void GetTransform( FVector& OutTranslation
                     , FVector& OutRotation
                     , FVector& OutScaling
                     , FVector& OutSkewing );

    void SetTransform( const FVector& InTranslation
                     , const FVector& InRotation
                     , const FVector& InScaling
                     , const FVector& InSkewing );

    void ResetTransform();
    FArianeObject* GetNextChild( FArianeObject* Child );
    virtual void Animate( const FArianeKeyedObject* KeyedObject, const FArianeKeyedObject* NextKeyedObject, float T );
    const FGuid& GetElementGenerationGuid();
    virtual void PostReset();
    /** Called once every object of the drawing is PostReset: sorts the children back in their saved order. */
    void SortChildren();
    bool IsInvalidatedInParent();
    /** True if this object or one of its descendants is still invalidated after an update. */
    bool IsInvalidated();
    void SetInvalidatedInParent( bool bInInvalidateInParent );

protected:
    /**
        * @brief Invalidate a child. It will also invalidate the whole chain of parents.
        * @param Child the child to invalidate.
        */
    void InvalidateChild( FArianeObject* Child );

    virtual FArianeObject* CopyShape( const FCopyArgs& CopyArgs );
    virtual void CopySettings( FArianeObject* DestinationObject, const FCopyArgs& CopyArgs, bool bInvalidate );

    static ETraversalReturnValue Traverse_Private( FArianeObject* Object
                                                 , ETraversalPolicy TraversalPolicy
                                                 , TFunctionRef<ETraversalReturnValue(FArianeObject*)> Callback );
    static ETraversalReturnValue TraverseBackwards_Private( FArianeObject* Object, TFunctionRef<ETraversalReturnValue(FArianeObject*)> Callback );

    static uint32 CheckCommonClass( const TArray<FArianeObject*>& Objects, uint32 CommonClass );

    /** Stores in each child its position in Children. Call it after each change of Children. */
    void RenumberChildren();


protected:
    UPROPERTY( EditAnywhere, Category = "Default" )
    FName Name;

    UPROPERTY( EditAnywhere, Category = "Default", meta = (IgnoreForMemberInitializationTest) )
    FGuid Guid;

    UPROPERTY( EditAnywhere, Category = "Default" )
    FArianeObjectID ParentID;

protected:
    UPROPERTY( EditAnywhere, Category = "Default" )
    bool bVisible;

    UPROPERTY( EditAnywhere, Category = "Default" )
    bool bExpanded;

    UPROPERTY( EditAnywhere, Category = "Default" )
    TArray<FArianeTagID> Tags;

    UPROPERTY( EditAnywhere, Category = "Default" )
    TArray<FInstancedStruct> InstancedTags;

    UPROPERTY( EditAnywhere, Category = "Default" )
    EArianeAllocationModel AllocationModel;

    UPROPERTY( EditAnywhere, Category = "Default" )
    FTransform LocalTransform;

    // Position among the parent's children. Children is not serialized: it is rebuilt in allocation order at load
    // and sorted back with it. 0 everywhere in drawings saved before it existed, so their order is kept.
    UPROPERTY()
    int32 ChildIndex = 0;

    // Transient: neither saved nor copied, but recorded by the transactions so that undo restores the selection.
    // UArianeDrawing::Reset rebuilds SelectedObjects from it.
    UPROPERTY( Transient )
    bool bSelected;

protected:
    // Declared UPROPERTY to prevent GC.
    // Transient because it's rebuilt by UArianeDrawing::Reset: a copy from a template (spawnable, blueprint) still
    // points to the template drawing, see UArianeDrawing::PostInitProperties.
    UPROPERTY( Transient )
    UArianeDrawing* Drawing;

    FInstancedStruct InstancedInvalidationFlags;
    // Changed whenever the vertices, segments and tags may have been recreated: the vertex/segment/tag ID caches
    // compare it to know if their pointer is still valid. See ArianeID.h
    FGuid ElementGenerationGuid = FGuid::NewGuid();
    FTransform WorldTransform;
    uint32 WorldTransformVersion;
    TArray<FArianeObject*> InvalidatedChildren;
    TArray<FArianeObject*> Children;
    FBox BoundingBox;
    bool bInvalidatedInParent;
    //FSimpleMulticastDelegate  OnPostInvalidated;
};

template<>
struct TStructOpsTypeTraits<FArianeObject> : public TStructOpsTypeTraitsBase2<FArianeObject>
{
    enum
    {
        // Reflection copies (templates, spawnables) go property by property: runtime pointers keep the
        // default constructor values instead of being shared with the source.
        WithCopy = false
    };
};

// define bitwise op
ENUM_CLASS_FLAGS(FArianeObject::ECopyFlags)
ENUM_CLASS_FLAGS(FArianeObject::EUpdateFlags)
