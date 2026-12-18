// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include <blend2d.h>
#include <ULIS>
#include "OdysseyVectorBucket.h"
#include "OdysseyVectorObjectEnums.h"

class FOdysseyVectorEngine;
class FOdysseyVectorGroupPaint;
class FOdysseyVectorGroup;
class FOdysseyVectorTag;
class FOdysseyVectorLayer;
class FOdysseyVectorCell;

struct ODYSSEYVECTOR_API FOdysseyVectorObjectInvalidationFlags
{
public:
    virtual ~FOdysseyVectorObjectInvalidationFlags() {};

public:
    static const uint32 StaticClass() { return 0xada5e641; }; // value is crc32 FOdysseyVectorObjectInvalidationFlags
    virtual uint32 GetClass() { return StaticClass(); };
    virtual bool HasBaseClass( uint32 BaseClass ) const;

public:
    virtual FOdysseyVectorObjectInvalidationFlags& AND( const FOdysseyVectorObjectInvalidationFlags& RHS );
    virtual FOdysseyVectorObjectInvalidationFlags& OR( const FOdysseyVectorObjectInvalidationFlags& RHS );
    virtual FOdysseyVectorObjectInvalidationFlags& SetAll();
    virtual FOdysseyVectorObjectInvalidationFlags& Clear();
    virtual bool HasAny();

public:
    FOdysseyVectorObjectInvalidationFlags& SetSelected()   { Selected   = 1; return *this; };
    FOdysseyVectorObjectInvalidationFlags& SetAltered()    { Altered    = 1; return *this; };
    FOdysseyVectorObjectInvalidationFlags& SetHierarchy()  { Hierarchy  = 1; return *this; };
    FOdysseyVectorObjectInvalidationFlags& SetColor()      { Color      = 1; return *this; };
    FOdysseyVectorObjectInvalidationFlags& SetTags()       { Tags       = 1; return *this; };
    FOdysseyVectorObjectInvalidationFlags& SetName()       { Name       = 1; return *this; };
    FOdysseyVectorObjectInvalidationFlags& SetTransform()  { Transform  = 1; return *this; };
    FOdysseyVectorObjectInvalidationFlags& SetVisibility() { Visibility = 1; return *this; };
    FOdysseyVectorObjectInvalidationFlags& SetDefault()    { Default    = 1; return *this; };

public:
    uint32 Selected   : 1 = 0;
    uint32 Altered    : 1 = 0;
    uint32 Hierarchy  : 1 = 0;
    uint32 Color      : 1 = 0;
    uint32 Tags       : 1 = 0;
    uint32 Name       : 1 = 0;
    uint32 Transform  : 1 = 0;
    uint32 Visibility : 1 = 0;
    uint32 Default    : 1 = 0;
};


class ODYSSEYVECTOR_API FOdysseyVectorObject
{
    private:
        static const uint32 mStaticClass = 0x84cd3d16; // value is crc32 FOdysseyVectorObject

    public:
        static uint32 StaticClass() { return mStaticClass; };
        virtual uint32 GetClass() { return mStaticClass; };
        virtual bool HasBaseClass( uint32 iBaseClassID );

        static const uint32 PICK_MATH_BASED = ( 1 << 0 );
        static const uint32 PICK_MASK_BASED = ( 1 << 3 );

        // values for hierarchy change (AddChild, RemoveChild, TransferChild)
        static const uint32 HIERARCHY_CHANGE_SUCCESS   = 0;
        static const uint32 HIERARCHY_CHANGE_FORBIDDEN = 1;
        static const uint32 HIERARCHY_CHANGE_ERROR     = 2;

        // copy flags
        using ECopyFlags = EOdysseyVectorCopyFlags;

        // traversal
        enum class ETraversalReturnValue{ Continue, IgnoreChildren, Stop };
        enum class ETraversalPolicy{ AllChildren, InvalidatedChildren };

        // update flags
        using EUpdateFlags = EOdysseyVectorUpdateFlags;

        static const uint8 FOREGROUNDCOLOR_DEFAULT_R = 0;
        static const uint8 FOREGROUNDCOLOR_DEFAULT_G = 0;
        static const uint8 FOREGROUNDCOLOR_DEFAULT_B = 0;
        static const uint8 FOREGROUNDCOLOR_DEFAULT_A = 255;

        static const uint8 BACKGROUNDCOLOR_DEFAULT_R = 0;
        static const uint8 BACKGROUNDCOLOR_DEFAULT_G = 0;
        static const uint8 BACKGROUNDCOLOR_DEFAULT_B = 0;
        static const uint8 BACKGROUNDCOLOR_DEFAULT_A = 0;

    public:
        static uint32 TreeToList( FOdysseyVectorObject* iObject, TArray<FOdysseyVectorObject*>& iOutList );
        static uint32 TreeToArray( FOdysseyVectorObject* iObject, TArray<FOdysseyVectorObject*>& iOutArray );
        static FBox2D GetBoundingBoxFromList( TArray<FOdysseyVectorObject*>& iObjectList );
        static uint32 GetCommonClass( TArray<FOdysseyVectorObject*>& iObjectList );

        virtual ~FOdysseyVectorObject();
        FOdysseyVectorObject( const FString& iName );

    protected:
        /** InInvalidationFlags is owned by the object, its type is given by the most derived class */
        FOdysseyVectorObject( const FString& iName, FOdysseyVectorObjectInvalidationFlags* InInvalidationFlags );

    public:
        void SetName( const FString& iName );
        void CopySettings( FOdysseyVectorObject* iDestinationObject, ECopyFlags InCopyFlags );

        /**
         * @brief Add a child object.
         * @param iChild the child object.
         * @param iInsertAfter the object the new child object is inserted after. Can be nullptr.
         * @return Hierarchy status flags (for failure, success or prohibition. Cf flags)
         */
        virtual uint32 AddChild( FOdysseyVectorObject* iChild
                               , FOdysseyVectorObject* iInsertAfter );

        /**
         * @brief Add a child object at the end of the list.
         * @param iChild the child object.
         * @return Hierarchy status flags (for failure, success or prohibition. Cf flags)
         */
        uint32 AppendChild( FOdysseyVectorObject* iChild );

        /**
         * @brief bring the object forward (in the list of children it belongs to).
         */
        void BringForward();

        /**
         * @brief Recursively copy the object
         * @return a copy of the object with copied children as well.
         */
        FOdysseyVectorObject* Copy();

        FOdysseyVectorObject* Copy( ECopyFlags InCopyFlags
                                  , TFunction<ECopyFlags(FOdysseyVectorObject*,ECopyFlags)> iPreCallback
                                  , TFunction<ECopyFlags(FOdysseyVectorObject*
                                                       , FOdysseyVectorObject*,ECopyFlags)> iPostCallback );

        void RecursiveRemoveTagByType( uint32 iTagType
                                     , TArray<FOdysseyVectorTag*>& oRemovedTagList );

        /**
         * @brief Copy transformation to destination object passed as parameter.
                  Please call UpdateMatrix() afterwards.
         * @param iDestinationObject a reference to the object that will receive transformation values.
         */
        void CopyTransformation( FOdysseyVectorObject& iDestinationObject );

        /**
         * @brief Draw the object to the Blend2D context passed as parameter
         * @param iBLContext The Blend2D context to draw to
         * @param iInvalidationArea
         * @param iAncestorsOpacity The cumulated opacity from parent objects
         * @param iDrawingFlags drawing flags
         */
        virtual void Draw( BLContext* iBLContext
                         , FOdysseyVectorEngine* iEngine
                         , const FBox2D& iInvalidationArea
                         , double iAncestorsOpacity
                         , uint64 iDrawingFlags );

        /**
         * @brief Draw children objects
         * @param iBLContext The Blend2D context to draw to
         * @param iInvalidationArea
         * @param iCombinedOpacity The cumulated opacity from parent objects
         * @param iDrawingFlags drawing flags
         */
        virtual void DrawChildren( BLContext* iBLContext
                                 , FOdysseyVectorEngine* iEngine
                                 , const FBox2D& iInvalidationArea
                                 , double iCombinedOpacity
                                 , uint64 iDrawingFlags );

        /**
         * @brief Export object's param (color, opacity) to the destination object.
         * @param iDestinationObject
         * @param iInvalidate true or false.
         */
        virtual void ExportParam( FOdysseyVectorObject* iDestinationObject
                                , bool iInvalidate );

        /**
         * @brief Get the background bucket.
         * @return a reference to the background bucket.
         */
        FOdysseyVectorBucket& GetBackgroundBucket();

        /**
         * @brief Get the background color, i.e the solid color or the palettized color.
         * @return the color as a FColor
         */
        FColor GetBackgroundColor();

        /**
         * @brief Set the object's bounding box in local or world coordinates.
         * @param iWorld Local or world coordinates.
         * @return the bounding box.
         */
        FBox2D GetBBox( bool iInDepth, bool iWorld );

        /**
         * @brief Get the list of children objects.
         * @return a reference to the list of children objects.
         */
        TArray<FOdysseyVectorObject*>& GetChildrenList();

        TArray<FOdysseyVectorObject*>& GetInvalidatedChildren();

        /** Called by a tag when it is invalidated */
        void InvalidateTag( FOdysseyVectorTag* InTag );
        TArray<FOdysseyVectorTag*>& GetInvalidatedTags();

        /**
         * @brief Get the foreground bucket.
         * @return a reference to the foreground bucket.
         */
        FOdysseyVectorBucket& GetForegroundBucket();

        /**
         * @brief Get the foreground color, i.e the solid color or the palettized color.
         * @return the color as a FColor
         */
        FColor GetForegroundColor();

        /**
         * @brief Get the object's ID. Note, this ID is never guaranted to be consistent
         *        and is there only for being used as temporary index value when working
         *        with arrays for example.
         * @return the object's ID.
         */
        uint32 GetID();

        /**
         * @brief Get the inverse local matrix
         * @return a reference to the inverse local matrix.
         */
        BLMatrix2D& GetInverseLocalMatrix();

        /**
         * @brief Get the inverse world matrix
         * @return a reference to the inverse world matrix.
         */
        BLMatrix2D& GetInverseWorldMatrix();

        /**
         * @brief Get the object's last child in the list.
         * @return a pointer to the last child, nullptr if none.
         */
        FOdysseyVectorObject* GetLastChild();

        /**
         * @brief Get the local matrix
         * @return a reference to the local matrix.
         */
        BLMatrix2D& GetLocalMatrix();

        /**
         * @brief Get the object's name
         * @return a reference to the object's name.
         */
        FString& GetName();

        /**
         * @brief Get the object's opacity.
         * @return the object's opacity.
         */
        double GetOpacity();

        /**
         * @brief Get the object's parent.
         * @return a pointer to this object's parent.
         */
        FOdysseyVectorObject* GetParent();

        /**
         * @brief Get the object's former parent.
         * @return a pointer to this object's former parent.
         */
        FOdysseyVectorObject* GetOldParent();

        /**
         * @brief Get the child object that is before the one passed as a parameter.
         * @return a pointer to that child.
         */
        FOdysseyVectorObject* GetPreviousChild( FOdysseyVectorObject* iChild );

        /**
         * @brief Retrieve Translation/Rotation/Scaling values
         * @param oTranslationX a reference to store the translation value on the x-axis
         * @param oTranslationY a reference to store the translation value on the y-axis
         * @param oRotation a reference to store the rotation value (in degrees)
         * @param oScalingX a reference to store the scaling value on the x-axis
         * @param oScalingY a reference to store the scaling value on the y-axis
         */
        void GetTransform( double& oTranslationX
                         , double& oTranslationY
                         , double& oRotation
                         , double& oScalingX
                         , double& oScalingY
                         , double& oSkewX
                         , double& oSkewY );

        /**
         * @brief Get the object's translation value on x-axis.
         * @return the translation value on x-axis.
         */
        double GetTranslationX();

        /**
         * @brief Get the object's translation value on y-axis.
         * @return the translation value on y-axis.
         */
        double GetTranslationY();

        /**
         * @brief Get the object's rotation value.
         * @return the rotation.
         */
        double GetRotation();

        /**
         * @brief Get the object's scaling value on x-axis.
         * @return the scaling value on x-axis.
         */
        double GetScalingX();

        /**
         * @brief Get the object's scaling value on y-axis.
         * @return the scaling value on y-axis.
         */
        double GetScalingY();

        /**
         * @brief Get the object's skew value on x-axis.
         * @return the skew value on x-axis.
         */
        double GetSkewX();

        /**
         * @brief Get the object's skew value on y-axis.
         * @return the skew value on y-axis.
         */
        double GetSkewY();

        /**
         * @brief Retrieve the root object, i.e the top-most displayable object.
         * @return a pointer to the root object.
         */
        FOdysseyVectorGroupPaint* GetScene();

        /**
         * @brief Get the world matrix
         * @return a reference to the world matrix.
         */
        BLMatrix2D& GetWorldMatrix();

        /**
         * @brief check if the object passed as parameter is an ancestor of this object.
         * @return true or false
         */
        bool HasAncestor( FOdysseyVectorObject* iCandidateAncestor );

        /**
         * @brief Checks if the child passed as a parameter
         *        belongs to this object by iterating the children list.
         * @param iChild the child to check.
         * @return true or false.
         */
        bool HasChild( FOdysseyVectorObject* iChild );

        /**
         * @brief Invalidates the object and its ancestor objects as well
         * @param iInvalidationFlags
         */
        virtual void Invalidate( const FOdysseyVectorObjectInvalidationFlags& iInvalidationFlags );

        /**
         * @brief Get the expansion status
         * @return true or false
         */
        bool IsExpanded();

        /**
         * @brief Get the invalidation status.
         * @return  If any flag is set, it will return true, false otherwise.
         */
        bool IsInvalidated();

        /**
         * @brief Get the selection status, based on the selection flag.
         * @return true or false
         */
        bool IsSelected();

        /** true if one of the ancestors is selected */
        bool HasSelectedAncestor();

        /**
         * @brief Add a child object at the beggining of the list.
         * @param iChild the child object.
         * @return Hierarchy status flags (for failure, success or prohibition. Cf flags)
         */
        uint32 PrependChild( FOdysseyVectorObject* iChild );

        /**
         * @brief Remove a child object. Note: The object is not freed.
         * @param iChild the child to remove.
         * @return Hierarchy status flags (for failure, success or prohibition. Cf flags)
         */
        virtual uint32 RemoveChild( FOdysseyVectorObject* iChild );

        /**
         * @brief Removes all children objects. Note: The objects are not freed.
         * @return Hierarchy status flags (for failure, success or prohibition. Cf flags)
         */
        virtual uint32 RemoveAllChildren();

        /**
         * @brief Resets transformation to identity matrix.
         */
        void ResetTransform();

        /**
         * @brief Set values for rotation. A call to UpdateMatrix() is needed after that.
         * @param iAngle
         */
        void Rotate( double iAngle );

        /**
         * @brief Set values for scaling. A call to UpdateMatrix() is needed after that.
         * @param iX
         * @param iY
         */
        void Scale( double iX, double iY );

        /**
         * @brief Send the object backward (in the list of children it belongs to).
         */
        void SendBackward();

        /**
         * @brief Set the background bucket from the one passed as parameter
         * @param iBucket the bucket to copy values from.
         */
        void SetBackgroundBucket( const FOdysseyVectorBucket& iBucket );

        /**
         * @brief Set the background solid color
         * @param iR red
         * @param iG green
         * @param iB blue
         * @param iA alpha
         */
        void SetBackgroundSolidColor( uint8 iR, uint8 iG, uint8 iB, uint8 iA );

        /**
         * @brief Set the background solid color
         * @param iColor
         */
        void SetBackgroundSolidColor( FColor& iColor );

        /**
         * @brief Set the expansion flag (used by the hierarchy widget to display children or not)
         * @param iIsExpanded true or false
         */
        void SetExpanded( bool iIsExpanded );

        /**
         * @brief Set the foreground bucket from the one passed as parameter
         * @param iBucket the bucket to copy values from.
         */
        void SetForegroundBucket( const FOdysseyVectorBucket& iBucket );

        /**
         * @brief Set the foreground solid color
         * @param iR red
         * @param iG green
         * @param iB blue
         * @param iA alpha
         */
        void SetForegroundSolidColor( uint8 iR, uint8 iG, uint8 iB, uint8 iA );

        /**
         * @brief Set the foreground solid color
         * @param iColor
         */
        void SetForegroundSolidColor( FColor& iColor );

        /**
         * @brief Sets the object's ID. Note, this ID is never guaranted to be consistent
         *        and is there only for being used as temporary index value when working
         *        with arrays for example.
         * @param iID the desired ID.
         */
        void SetID( uint32 iID );

        /**
         * @brief Set object's opacity.
         * @param iOpacity the desired opacity.
         */
        void SetOpacity( double iOpacity );

        /**
         * @brief Set the object's parent. Note, this function does not technically add the object
         * to the parent's list of children. It only sets the member variable for convenience reasons.
         * Use AddChild, AppendChild or PrependChild if you want to alter the hierarchy.
         * @param iObject a pointer to the desired parent.
         */
        void SetParent( FOdysseyVectorObject* iObject );

        /**
         * @brief Set the selection flag. It DOES NOT actually select the object, only sets the flag.
         * @param iIsSelected the selection status, true or false.
         */
        void SetSelected( bool iIsSelected );

        /**
         * @brief Set Translation/Rotation/Scaling values
         * @param iTranslationX The translation value on the x-axis
         * @param iTranslationY The translation value on the y-axis
         * @param iRotation The rotation value (in degrees)
         * @param iScalingX The scaling value on the x-axis
         * @param iScalingY The scaling value on the y-axis
         */
        void SetTransform( double iTranslationX
                         , double iTranslationY
                         , double iRotation
                         , double iScalingX
                         , double iScalingY
                         , double iSkewX
                         , double iSkewY );

        /**
         * @brief Set values for skew. A call to UpdateMatrix() is needed after that.
         * @param iX
         * @param iY
         */
        void Skew( double iX, double iY );

        /**
         * @brief Transfer object to the coordinates system defined by the World matrix passed as parameter
         * @iMatrix The matrix representing the world coordinates system to put the object into
         */
        void Transfer( const BLMatrix2D& iMatrix );

        /**
         * @brief Transfer an object from its current parent to this object set as a parent.
         * @param InUpdateFlags
         * @param InUpdateFlags
         * @return Hierarchy status flags (for failure, success or prohibition. Cf flags)
         */
        virtual uint32 TransferChild( FOdysseyVectorObject* iFosterChild
                                    , FOdysseyVectorObject* iInsertAfter );

        /**
         * @brief Set values for translation. A call to UpdateMatrix() is needed after that.
         * @param iX
         * @param iY
         */
        void Translate( double iX, double iY );

        /**
         * @brief Recursively updates the object's matrix (world and local)
         */
        virtual void UpdateMatrix();

        /**
         * @brief Update the invalidated objects of the tree, then clear the invalidation
         *        unless EUpdateFlags::Interactive is set
         * @param InUpdateFlags
         */
        virtual void Update( EUpdateFlags InUpdateFlags );

        virtual void ApplyTransformations();
        virtual void ApplyMatrix( BLMatrix2D& iMatrix );
        void AddTag( FOdysseyVectorTag* iTag );
        void RemoveTag( FOdysseyVectorTag* iTag );
        void DrawTags( BLContext* iBLContext
                     , FOdysseyVectorEngine* iEngine
                     , const FBox2D& iInvalidationArea
                     , double iCombinedOpacity
                     , uint64 iFlags );
        FOdysseyVectorTag* GetTagByType( uint32 iTagClass );

        TArray<FOdysseyVectorTag*>& GetTagList();
        FOdysseyVectorLayer* GetLayer();
        virtual FOdysseyVectorObjectInvalidationFlags& GetInvalidationFlags();
        FOdysseyVectorCell* GetCell();
        virtual void Added();
        virtual void Removed();
        bool IsSystem();
        FOdysseyVectorObject* GetAncestorByClass( uint32 iClass, bool iBaseClass, bool iSelf );
        void LockDrawing();
        void UnlockDrawing();

        static void FlipObjects( const TArray<FOdysseyVectorObject*>& iObjectList
                               , double iXFactor
                               , double iYFactor );

        static void FlipObjectsHorizontal( const TArray<FOdysseyVectorObject*>& iObjectList );

        static void FlipObjectsVertical( const TArray<FOdysseyVectorObject*>& iObjectList );


        static FOdysseyVectorGroup* GroupObjects( FOdysseyVectorObject* iParent
                                                , const TArray<FOdysseyVectorObject*>& iObjectList
                                                , TArray<FOdysseyVectorObject*>& oObjectArray );

        static FOdysseyVectorGroupPaint* MakePaintGroupFromObjects( FOdysseyVectorObject* iParent
                                                                  , const TArray<FOdysseyVectorObject*>& iObjectList
                                                                  , TArray<FOdysseyVectorObject*>& oCubicPathArray
                                                                  , TArray<FOdysseyVectorBucket*>& oRemovedBucketArray );

        static FVector2D GetPositionFromObjects( const TArray<FOdysseyVectorObject*>& iObjectList );
        /**
         * @brief Run a function on each object of the object tree
         * @param TraversalPolicy all the children, or only the invalidated ones
         * @param Callback the function to run
         */
        static void Traverse( FOdysseyVectorObject* Object
                            , ETraversalPolicy TraversalPolicy
                            , TFunctionRef<ETraversalReturnValue(FOdysseyVectorObject*)> Callback );

        static void Traverse( TArray<FOdysseyVectorObject*>& Objects
                            , ETraversalPolicy TraversalPolicy
                            , TFunctionRef<ETraversalReturnValue(FOdysseyVectorObject*)> Callback );
        bool IsVisible( bool iHierarchical );
        void SetVisible( bool iVisible );
        void InvalidateTree( const FOdysseyVectorObjectInvalidationFlags& iInvalidationFlags );
        virtual FColor GetHUDColor();
        static void GetBucketsFromPaletteEntryRecursively( FOdysseyVectorObject* iObject
                                                         , UOdysseyPaletteEntry* iPaletteEntry
                                                         , TArray<FOdysseyVectorBucket*>& oBucketList );
        FOdysseyVectorObject* Pick( FOdysseyVectorGroup* iSelectionSpace
                                  , const FBox2D &iRoi
                                  , const BLImage& iMaskImage );
        FOdysseyVectorObject* GetAncestorByClassAndTag( uint32 iObjectClass
                                                      , bool iAsBaseObjectClass
                                                      , uint32 iTagClass
                                                      , bool iSelf );

    private:
        static ETraversalReturnValue Traverse_Private( FOdysseyVectorObject* Object
                                                     , ETraversalPolicy TraversalPolicy
                                                     , TFunctionRef<ETraversalReturnValue(FOdysseyVectorObject*)> Callback );

    protected:

        /** Update this object if invalidated: UpdateShape, the invalidated children, then PostUpdate */
        void Update_Private( EUpdateFlags InUpdateFlags );

        /** Called after the children were updated */
        virtual void PostUpdate( EUpdateFlags InUpdateFlags );

        /**
         * @brief Clear the invalidation flags and the invalidated children lists of the invalidated tree.
         *        Invalidate() opens an update transaction, Update_Private() recomputes the objects but keeps
         *        their flags so that the parents and the listeners can read what changed, and this function,
         *        called once at the root, closes the transaction.
         */
        void ClearInvalidation();

        virtual void UpdateShape( EUpdateFlags InUpdateFlags );
        virtual FOdysseyVectorObject* CopyShape( ECopyFlags InCopyFlags );
        virtual void DrawShape ( BLContext* iBLContext
                               , FOdysseyVectorEngine* iEngine
                               , const FBox2D& iInvalidationArea
                               , double iCombinedOpacity
                               , uint64 iFlags ){};
        virtual void InvalidateChild( FOdysseyVectorObject* Child );
        void Recurse( void (FOdysseyVectorObject::*Func)() );
        void MakeInDepthBBox();
        virtual void UpdateBBox();
        virtual bool PickShape( const FBox2D &iRoi
                              , const BLImage& iMaskImage );

    protected:
        BLMatrix2D mLocalMatrix;
        BLMatrix2D mInverseLocalMatrix;
        BLMatrix2D mWorldMatrix;
        BLMatrix2D mInverseWorldMatrix;
        TArray<FOdysseyVectorTag*> mTagList;
        TArray<FOdysseyVectorObject*> mChildrenList;
        TArray<FOdysseyVectorObject*> mInvalidatedChildrenList;
        TArray<FOdysseyVectorTag*> InvalidatedTags;
        FOdysseyVectorObject* mOldParent;
        FOdysseyVectorObject* mParent;
        bool bSelected;
        bool bExpanded;
        bool bSystem;
        bool bVisible;
        FBox2D mBBox = FBox2D( ForceInit );
        FBox2D mInDepthBBox = FBox2D( ForceInit );
        // Declared before the buckets: their constructor invalidates the owner, which needs the flags
        FOdysseyVectorObjectInvalidationFlags* InvalidationFlags; // owned, its type is given by the most derived class
        bool bInvalidatedInParent;
        FOdysseyVectorBucket mBackgroundBucket;
        FOdysseyVectorBucket mForegroundBucket;
        uint32 mID;

        FString mName;
        double mOpacity;
        double mTranslationX;
        double mTranslationY;
        double mRotation;
        double mScalingX;
        double mScalingY;
        double mSkewX;
        double mSkewY;
        std::mutex mDrawingMutex;
};
