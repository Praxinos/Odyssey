// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include "OdysseyHUDElement.h"
#include "Engine/Texture.h"

/////////////////////////////////////////////////////
// FOdysseyHUDHandle
class ODYSSEYHUD_API FOdysseyHUDHandle : public FOdysseyHUDElement
{
public:
    // Destructor
    virtual ~FOdysseyHUDHandle();

    //Constructor
    FOdysseyHUDHandle( const FVector2D& iPosition );

//FOdysseyHUDElement overrides
public:
    virtual void DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& iParams) override;

public:
    //HitProxy version
    virtual bool OnMouseDown(const FOdysseyPoint& iPointInTexture, const FKey& iKey) override;
    virtual bool OnMouseUp(const FOdysseyPoint& iPointInTexture, const FKey& iKey) override;
    virtual void OnMouseEnter() override;
    virtual void OnMouseLeave() override;
    virtual void OnMouseDrag(const FOdysseyPoint& iPointInTexture) override;

public:
    bool IsInteractable() const;
    void IsInteractable(bool iIsInteractable);

    bool IsPositionLocked() const;
    void IsPositionLocked(bool iIsPositionLocked);

    bool IsHovered() const;

    void SetPosition(const FVector2D& iPosition);
    const FVector2D& GetPosition() const;
    /** Sets the color the handle texture is tinted with. */
    void SetColor(const FLinearColor& iColor);
    /** Returns the color the handle texture is tinted with. */
    const FLinearColor& GetColor() const;
    /** Sets the side of the handle square in screen pixels, clamped to zero or more. */
    void SetSize(float iSize);
    /** Returns the side of the handle square in screen pixels, when not hovered. */
    float GetSize() const;
    /** Sets the side of the handle square in screen pixels while hovered and interactable, clamped to zero or more. */
    void SetHoveredSize(float iSize);
    /** Returns the side of the handle square in screen pixels while hovered and interactable. */
    float GetHoveredSize() const;
    /** Sets the texture drawn for the handle. Nothing is drawn without texture. */
    void SetHandleTexture(UTexture* iTexture);
    /** Returns the texture drawn for the handle, T_HUD_Handle by default. */
    UTexture* GetHandleTexture() const;

    FSimpleMulticastDelegate& OnDragged();
    FSimpleMulticastDelegate& OnDragBegin();
    FSimpleMulticastDelegate& OnDragEnd();

protected:
    // FGCObject implementation
    virtual void AddReferencedObjects(FReferenceCollector& Collector) override;

private:
    FVector2D mPosition;
    /** Tint of the handle texture. */
    FLinearColor mColor = FLinearColor::Red;
    /** Side of the handle square in screen pixels. */
    float mSize = 10.f;
    /** Side of the handle square in screen pixels while hovered and interactable. */
    float mHoveredSize = 15.f;

    TObjectPtr<UTexture> mHandleTexture;
    FSimpleMulticastDelegate mOnDragged;
    FSimpleMulticastDelegate mOnDragBegin;
    FSimpleMulticastDelegate mOnDragEnd;

    bool mIsInteractable = true;
    bool mIsPositionLocked = false;
    bool mIsHovered = false;
};
