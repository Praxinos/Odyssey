// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "CineCameraSettings.h"
#include "CoreMinimal.h"
#include "Evaluation/MovieSceneCompletionMode.h"
#include "Math/IntPoint.h"
#include "MovieSceneSequence.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

#include "ActorHelpers.h"
#include "Board/BoardSequence.h"
#include "ScalingComponent.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-001: the migration of the deprecated margin and scaling of a plane actor when it is loaded;
// - EPOS-BUG-002: the size of the view of a null camera, or of a camera with a null aspect ratio;
// - EPOS-BUG-003: the size of the view of a camera with a null or negative field of view;
// - EPOS-BUG-004: the depth (Z) of the scale computed with a safe margin: only its width and its height are asserted;
// - EPOS-BUG-005: the size of the texture of a view with a null height, and the texture height when it is not a multiple of 4 from 16 to 8192;
// - EPOS-BUG-007: the plane actor created without its mesh;
// - EPOS-BUG-194 (ScalingComponent.cpp:44): the texture width when the exact width has a fraction
//   (the fraction is dropped before the round up to a multiple of 4: 112.5 gives 112, while 113 gives 116).

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * Spawn a cine camera whose view depends only on the given values, not on the camera presets of the project.
 *
 * The lens is not anamorphic, accepts every focal length from 1 to 1000 mm, and the view has no crop and no overscan.
 *
 * @param Actors        The fixture owning the new camera.
 * @param SensorWidth   The width of the sensor, in mm.
 * @param SensorHeight  The height of the sensor, in mm.
 * @param FocalLength   The focal length, in mm.
 * @return              The new camera, or null if it is not spawned.
 */
inline ACineCameraActor*
SpawnActorsTestCamera( FTestEditorActors& Actors, float SensorWidth, float SensorHeight, float FocalLength )
{
    ACineCameraActor* Camera = Actors.Spawn<ACineCameraActor>();
    if( !Camera )
    {
        return nullptr;
    }

    UCineCameraComponent* CameraComponent = Camera->GetCineCameraComponent();
    CameraComponent->SetOverscan( 0.f );
    CameraComponent->SetAsymmetricOverscan( FVector4f::Zero() );

    FPlateCropSettings CropSettings;
    CropSettings.AspectRatio = 0.f;
    CameraComponent->SetCropSettings( CropSettings );

    FCameraLensSettings LensSettings;
    LensSettings.MinFocalLength = 1.f;
    LensSettings.MaxFocalLength = 1000.f;
    LensSettings.SqueezeFactor = 1.f;
    CameraComponent->SetLensSettings( LensSettings );

    FCameraFilmbackSettings Filmback;
    Filmback.SensorWidth = SensorWidth;
    Filmback.SensorHeight = SensorHeight;
    CameraComponent->SetFilmback( Filmback );

    CameraComponent->SetCurrentFocalLength( FocalLength );

    return Camera;
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// ActorHelpers::ComputeSizeOfCameraView
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsCameraViewSizeWidthCoversHorizontalFieldOfViewTest, "Odyssey.Epos.Actors.CameraViewSize.WidthCoversHorizontalFieldOfView", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsCameraViewSizeWidthCoversHorizontalFieldOfViewTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // A sensor of 36 mm behind a focal length of 18 mm sees 90 degrees horizontally: at any distance, the view is twice as wide as the distance.
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnActorsTestCamera( Actors, 36.f, 18.f, 18.f );
    if( !TestNotNull( TEXT( "The camera is spawned in the world of the editor" ), Camera ) )
    {
        return false;
    }

    const FVector ViewSize = ActorHelpers::ComputeSizeOfCameraView( Camera, 100.f );

    TestEqual( TEXT( "The view of a camera seeing 90 degrees is twice as wide as its distance" ), ViewSize.X, 200.0, 0.01 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsCameraViewSizeHeightFollowsAspectRatioTest, "Odyssey.Epos.Actors.CameraViewSize.HeightFollowsAspectRatio", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsCameraViewSizeHeightFollowsAspectRatioTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // Width 200 as above; the sensor of 36 x 24 mm has an aspect ratio of 1.5: height = 200 / 1.5.
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnActorsTestCamera( Actors, 36.f, 24.f, 18.f );
    if( !TestNotNull( TEXT( "The camera is spawned in the world of the editor" ), Camera ) )
    {
        return false;
    }

    const FVector ViewSize = ActorHelpers::ComputeSizeOfCameraView( Camera, 100.f );

    TestEqual( TEXT( "The height of the view is its width divided by the aspect ratio of the camera" ), ViewSize.Y, 133.3333, 0.01 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsCameraViewSizeDepthIsOneTest, "Odyssey.Epos.Actors.CameraViewSize.DepthIsOne", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsCameraViewSizeDepthIsOneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnActorsTestCamera( Actors, 36.f, 18.f, 18.f );
    if( !TestNotNull( TEXT( "The camera is spawned in the world of the editor" ), Camera ) )
    {
        return false;
    }

    const FVector ViewSize = ActorHelpers::ComputeSizeOfCameraView( Camera, 100.f );

    TestEqual( TEXT( "The depth of the view, used as the scale of a flat actor, does not depend on the distance" ), ViewSize.Z, 1.0, 0.0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsCameraViewSizeIsProportionalToDistanceTest, "Odyssey.Epos.Actors.CameraViewSize.IsProportionalToDistance", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsCameraViewSizeIsProportionalToDistanceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // 90 degrees and an aspect ratio of 2: width = 2 x distance, height = distance.
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnActorsTestCamera( Actors, 36.f, 18.f, 18.f );
    if( !TestNotNull( TEXT( "The camera is spawned in the world of the editor" ), Camera ) )
    {
        return false;
    }

    const FVector ViewSize = ActorHelpers::ComputeSizeOfCameraView( Camera, 250.f );

    TestEqual( TEXT( "The view at 250 units is 2.5 times the view at 100 units" ), ViewSize, FVector( 500.0, 250.0, 1.0 ), 0.01f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsCameraViewSizeLongerFocalLengthNarrowsViewTest, "Odyssey.Epos.Actors.CameraViewSize.LongerFocalLengthNarrowsView", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsCameraViewSizeLongerFocalLengthNarrowsViewTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // Half width / distance = half sensor width / focal length = 18 / 36: width = 2 x 100 x 0.5.
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnActorsTestCamera( Actors, 36.f, 18.f, 36.f );
    if( !TestNotNull( TEXT( "The camera is spawned in the world of the editor" ), Camera ) )
    {
        return false;
    }

    const FVector ViewSize = ActorHelpers::ComputeSizeOfCameraView( Camera, 100.f );

    TestEqual( TEXT( "Doubling the focal length halves the width of the view" ), ViewSize.X, 100.0, 0.01 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsCameraViewSizeFollowsCropTest, "Odyssey.Epos.Actors.CameraViewSize.FollowsCrop", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsCameraViewSizeFollowsCropTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // A square crop of a sensor of 36 x 18 mm keeps 18 x 18 mm: half width / distance = 9 / 18, so width = 100, and height = width.
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnActorsTestCamera( Actors, 36.f, 18.f, 18.f );
    if( !TestNotNull( TEXT( "The camera is spawned in the world of the editor" ), Camera ) )
    {
        return false;
    }
    FPlateCropSettings CropSettings;
    CropSettings.AspectRatio = 1.f;
    Camera->GetCineCameraComponent()->SetCropSettings( CropSettings );

    const FVector ViewSize = ActorHelpers::ComputeSizeOfCameraView( Camera, 100.f );

    TestEqual( TEXT( "The view of a cropped camera is the view of the cropped part of its sensor" ), ViewSize, FVector( 100.0, 100.0, 1.0 ), 0.01f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsCameraViewSizeIgnoresCameraTransformTest, "Odyssey.Epos.Actors.CameraViewSize.IgnoresCameraTransform", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsCameraViewSizeIgnoresCameraTransformTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnActorsTestCamera( Actors, 36.f, 18.f, 18.f );
    if( !TestNotNull( TEXT( "The camera is spawned in the world of the editor" ), Camera ) )
    {
        return false;
    }
    Camera->SetActorLocationAndRotation( FVector( 1000.0, -500.0, 250.0 ), FRotator( 30.0, 45.0, 60.0 ) );
    Camera->SetActorScale3D( FVector( 2.0, 3.0, 4.0 ) );

    const FVector ViewSize = ActorHelpers::ComputeSizeOfCameraView( Camera, 100.f );

    TestEqual( TEXT( "The view of a moved, rotated and scaled camera has the size of the view of the same camera at the origin" ), ViewSize, FVector( 200.0, 100.0, 1.0 ), 0.01f );

    return true;
}

//---
// UScalingComponent: safe margin
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentSafeMarginInRangeIsKeptTest, "Odyssey.Epos.Actors.ScalingComponent.SafeMargin.InRangeIsKept", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentSafeMarginInRangeIsKeptTest::RunTest( const FString& Parameters )
{
    UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );

    ScalingComponent->SetSafeMargin( 35.f );

    TestEqual( TEXT( "A safe margin from 0 to 200 percent is kept as given" ), ScalingComponent->GetSafeMargin(), 35.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentSafeMarginNegativeIsClampedToZeroTest, "Odyssey.Epos.Actors.ScalingComponent.SafeMargin.NegativeIsClampedToZero", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentSafeMarginNegativeIsClampedToZeroTest::RunTest( const FString& Parameters )
{
    UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );
    ScalingComponent->SetSafeMargin( 35.f );

    ScalingComponent->SetSafeMargin( -5.f );

    TestEqual( TEXT( "A negative safe margin becomes 0 percent" ), ScalingComponent->GetSafeMargin(), 0.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentSafeMarginAboveMaximumIsClampedTest, "Odyssey.Epos.Actors.ScalingComponent.SafeMargin.AboveMaximumIsClamped", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentSafeMarginAboveMaximumIsClampedTest::RunTest( const FString& Parameters )
{
    UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );

    ScalingComponent->SetSafeMargin( 250.f );

    TestEqual( TEXT( "A safe margin above 200 percent becomes 200 percent" ), ScalingComponent->GetSafeMargin(), 200.f );

    return true;
}

//---
// UScalingComponent: relative scaling
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentRelativeScalingInRangeIsKeptTest, "Odyssey.Epos.Actors.ScalingComponent.RelativeScaling.InRangeIsKept", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentRelativeScalingInRangeIsKeptTest::RunTest( const FString& Parameters )
{
    UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );

    ScalingComponent->SetRelativeScaling( FVector2D( 50.0, 150.0 ) );

    const FVector2D RelativeScaling = ScalingComponent->GetRelativeScaling();
    TestEqual( TEXT( "A horizontal scaling from 0 to 200 percent is kept as given" ), RelativeScaling.X, 50.0 );
    TestEqual( TEXT( "A vertical scaling from 0 to 200 percent is kept as given" ), RelativeScaling.Y, 150.0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentRelativeScalingNegativeAxisIsClampedToZeroTest, "Odyssey.Epos.Actors.ScalingComponent.RelativeScaling.NegativeAxisIsClampedToZero", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentRelativeScalingNegativeAxisIsClampedToZeroTest::RunTest( const FString& Parameters )
{
    UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );

    ScalingComponent->SetRelativeScaling( FVector2D( -10.0, 150.0 ) );

    const FVector2D RelativeScaling = ScalingComponent->GetRelativeScaling();
    TestEqual( TEXT( "A negative horizontal scaling becomes 0 percent" ), RelativeScaling.X, 0.0 );
    TestEqual( TEXT( "The vertical scaling, in the limits, is not changed by the clamp of the horizontal one" ), RelativeScaling.Y, 150.0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentRelativeScalingAxisAboveMaximumIsClampedTest, "Odyssey.Epos.Actors.ScalingComponent.RelativeScaling.AxisAboveMaximumIsClamped", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentRelativeScalingAxisAboveMaximumIsClampedTest::RunTest( const FString& Parameters )
{
    UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );

    ScalingComponent->SetRelativeScaling( FVector2D( 50.0, 250.0 ) );

    const FVector2D RelativeScaling = ScalingComponent->GetRelativeScaling();
    TestEqual( TEXT( "The horizontal scaling, in the limits, is not changed by the clamp of the vertical one" ), RelativeScaling.X, 50.0 );
    TestEqual( TEXT( "A vertical scaling above 200 percent becomes 200 percent" ), RelativeScaling.Y, 200.0 );

    return true;
}

//---
// UScalingComponent::ComputeScaleWithScaleAndMargin
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentScaleDefaultsKeepViewSizeTest, "Odyssey.Epos.Actors.ScalingComponent.Scale.DefaultsKeepViewSize", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentScaleDefaultsKeepViewSizeTest::RunTest( const FString& Parameters )
{
    const UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );

    const FVector Scale = ScalingComponent->ComputeScaleWithScaleAndMargin( FVector( 200.0, 100.0, 1.0 ) );

    TestEqual( TEXT( "A new scaling component, without margin nor rescale, gives the size of the camera view as the scale" ), Scale, FVector( 200.0, 100.0, 1.0 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentScaleRelativeScalingAppliesPerAxisTest, "Odyssey.Epos.Actors.ScalingComponent.Scale.RelativeScalingAppliesPerAxis", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentScaleRelativeScalingAppliesPerAxisTest::RunTest( const FString& Parameters )
{
    // Width: 200 x 50% = 100. Height: 100 x 200% = 200. The depth has no scaling.
    UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );
    ScalingComponent->SetRelativeScaling( FVector2D( 50.0, 200.0 ) );

    const FVector Scale = ScalingComponent->ComputeScaleWithScaleAndMargin( FVector( 200.0, 100.0, 1.0 ) );

    TestEqual( TEXT( "Each of the width and the height of the view is multiplied by its own percentage, the depth is kept" ), Scale, FVector( 100.0, 200.0, 1.0 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentScaleSafeMarginEnlargesViewSizeTest, "Odyssey.Epos.Actors.ScalingComponent.Scale.SafeMarginEnlargesViewSize", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentScaleSafeMarginEnlargesViewSizeTest::RunTest( const FString& Parameters )
{
    // Width: 200 x (100% + 10%) = 220. Height: 100 x (100% + 10%) = 110. The depth is not asserted (EPOS-BUG-004).
    UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );
    ScalingComponent->SetSafeMargin( 10.f );

    const FVector Scale = ScalingComponent->ComputeScaleWithScaleAndMargin( FVector( 200.0, 100.0, 1.0 ) );

    TestEqual( TEXT( "A safe margin of 10 percent makes the scale 10 percent wider than the view" ), Scale.X, 220.0, 0.001 );
    TestEqual( TEXT( "A safe margin of 10 percent makes the scale 10 percent higher than the view" ), Scale.Y, 110.0, 0.001 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentScaleSafeMarginEnlargesRescaledSizeTest, "Odyssey.Epos.Actors.ScalingComponent.Scale.SafeMarginEnlargesRescaledSize", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentScaleSafeMarginEnlargesRescaledSizeTest::RunTest( const FString& Parameters )
{
    // Width: 200 x 50% x (100% + 50%) = 150. Height: 100 x 200% x (100% + 50%) = 300. The depth is not asserted (EPOS-BUG-004).
    UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );
    ScalingComponent->SetRelativeScaling( FVector2D( 50.0, 200.0 ) );
    ScalingComponent->SetSafeMargin( 50.f );

    const FVector Scale = ScalingComponent->ComputeScaleWithScaleAndMargin( FVector( 200.0, 100.0, 1.0 ) );

    TestEqual( TEXT( "The safe margin is a percentage of the rescaled width, not of the width of the view" ), Scale.X, 150.0, 0.001 );
    TestEqual( TEXT( "The safe margin is a percentage of the rescaled height, not of the height of the view" ), Scale.Y, 300.0, 0.001 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentScaleMaximumSafeMarginTriplesViewSizeTest, "Odyssey.Epos.Actors.ScalingComponent.Scale.MaximumSafeMarginTriplesViewSize", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentScaleMaximumSafeMarginTriplesViewSizeTest::RunTest( const FString& Parameters )
{
    // Width: 200 x (100% + 200%) = 600. Height: 100 x (100% + 200%) = 300. The depth is not asserted (EPOS-BUG-004).
    UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );
    ScalingComponent->SetSafeMargin( 200.f );

    const FVector Scale = ScalingComponent->ComputeScaleWithScaleAndMargin( FVector( 200.0, 100.0, 1.0 ) );

    TestEqual( TEXT( "The biggest safe margin accepted by the component, 200 percent, gives a scale 3 times wider than the view" ), Scale.X, 600.0, 0.001 );
    TestEqual( TEXT( "The biggest safe margin accepted by the component, 200 percent, gives a scale 3 times higher than the view" ), Scale.Y, 300.0, 0.001 );

    return true;
}

//---
// UScalingComponent::ComputeTextureSize
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentTextureSizeWidthFollowsViewRatioTest, "Odyssey.Epos.Actors.ScalingComponent.TextureSize.WidthFollowsViewRatio", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentTextureSizeWidthFollowsViewRatioTest::RunTest( const FString& Parameters )
{
    // 1080 x 16 / 9 = 1920, already a multiple of 4.
    const UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );

    const FIntPoint TextureSize = ScalingComponent->ComputeTextureSize( FVector( 16.0, 9.0, 1.0 ), 1080 );

    TestEqual( TEXT( "The texture of a 16:9 view, 1080 pixels high, is 1920 pixels wide" ), TextureSize.X, 1920 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentTextureSizeHeightIsTheRequestedHeightTest, "Odyssey.Epos.Actors.ScalingComponent.TextureSize.HeightIsTheRequestedHeight", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentTextureSizeHeightIsTheRequestedHeightTest::RunTest( const FString& Parameters )
{
    const UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );

    const FIntPoint TextureSize = ScalingComponent->ComputeTextureSize( FVector( 16.0, 9.0, 1.0 ), 1080 );

    TestEqual( TEXT( "A requested height which is a multiple of 4 from 16 to 8192 is the height of the texture" ), TextureSize.Y, 1080 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentTextureSizeWidthIsRoundedUpToMultipleOfFourTest, "Odyssey.Epos.Actors.ScalingComponent.TextureSize.WidthIsRoundedUpToMultipleOfFour", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentTextureSizeWidthIsRoundedUpToMultipleOfFourTest::RunTest( const FString& Parameters )
{
    // 100 x 5 / 4 = 125, and the next multiple of 4 is 128.
    const UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );

    const FIntPoint TextureSize = ScalingComponent->ComputeTextureSize( FVector( 5.0, 4.0, 1.0 ), 100 );

    TestEqual( TEXT( "A width of 125 pixels becomes the next multiple of 4" ), TextureSize.X, 128 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentTextureSizeNarrowWidthIsClampedToMinimumTest, "Odyssey.Epos.Actors.ScalingComponent.TextureSize.NarrowWidthIsClampedToMinimum", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentTextureSizeNarrowWidthIsClampedToMinimumTest::RunTest( const FString& Parameters )
{
    // 128 x 1 / 64 = 2, below the smallest width of a texture.
    const UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );

    const FIntPoint TextureSize = ScalingComponent->ComputeTextureSize( FVector( 1.0, 64.0, 1.0 ), 128 );

    TestEqual( TEXT( "The texture of a very narrow view is 16 pixels wide" ), TextureSize.X, 16 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposActorsScalingComponentTextureSizeWideWidthIsClampedToMaximumTest, "Odyssey.Epos.Actors.ScalingComponent.TextureSize.WideWidthIsClampedToMaximum", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposActorsScalingComponentTextureSizeWideWidthIsClampedToMaximumTest::RunTest( const FString& Parameters )
{
    // 1024 x 128 / 1 = 131072, above the biggest width of a texture.
    const UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( GetTransientPackage() );

    const FIntPoint TextureSize = ScalingComponent->ComputeTextureSize( FVector( 128.0, 1.0, 1.0 ), 1024 );

    TestEqual( TEXT( "The texture of a very wide view is 8192 pixels wide" ), TextureSize.X, 8192 );

    return true;
}

//---
// UEposMovieSceneSequence
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposMovieSceneSequenceSectionsRestoreStateByDefaultTest, "Odyssey.Epos.MovieScene.Sequence.SectionsRestoreStateByDefault", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposMovieSceneSequenceSectionsRestoreStateByDefaultTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UMovieSceneSequence* Board = Sequences.CreateBoard();

    TestTrue( TEXT( "The sections of a new Epos sequence left on the default of the project restore the state when they end" ), Board->DefaultCompletionMode == EMovieSceneCompletionMode::RestoreState );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
