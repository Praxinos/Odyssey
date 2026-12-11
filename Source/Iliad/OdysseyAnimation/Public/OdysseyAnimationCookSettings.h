// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "OdysseyAnimationCompression.h"

#include "OdysseyAnimationCookSettings.generated.h"

/**
 * Holds the texture compression a project cooks the images of its animations with on some platforms.
 *
 * The settings are those of the project, shared by its users. FOdysseyAnimationCookFormatResolver tells when an
 * animation uses them.
 */
UCLASS(config = Odyssey, defaultconfig, meta = (DisplayName = "Odyssey - Animation Cook"))
class ODYSSEYANIMATION_API UOdysseyAnimationCookSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    /** Returns the section of the project settings that shows these settings. */
    virtual FName GetCategoryName() const override;

#if WITH_EDITORONLY_DATA
    /**
     * The texture compression the images of the animations are cooked with on some platforms.
     *
     * A key is the name of a platform, such as Windows or Android, or of a group of platforms, such as Desktop or Mobile.
     * The entry of a platform is used before the entry of its group. An animation that has its own entry for the
     * platform, or for its group, does not use these; an animation uses its Default Compression on the platforms
     * that have no entry at all.
     */
    UPROPERTY(config, EditAnywhere, Category = "Compression")
    TMap<FName, FOdysseyAnimationCompression> PlatformCompression;
#endif
};
