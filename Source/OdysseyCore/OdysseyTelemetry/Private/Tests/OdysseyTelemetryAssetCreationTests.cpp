// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Curves/CurveFloat.h"
#include "Curves/CurveVector.h"
#include "IAnalyticsProviderET.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"

#include "OdysseyTelemetry.h"
#include "OdysseyTelemetryModule.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

namespace Odyssey
{
namespace Telemetry
{
namespace Tests
{

static constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/**
 * Intercept the events recorded by the telemetry provider while in scope.
 *
 * All the events are rejected, so nothing is sent to the telemetry server during a test.
 */
class FScopedTelemetryEventCapture : FNoncopyable
{
public:
    ~FScopedTelemetryEventCapture()
    {
        if( Provider )
            Provider->SetShouldRecordEventFunc( nullptr );
    }

    FScopedTelemetryEventCapture()
    {
        Provider = StaticCastSharedPtr<IAnalyticsProviderET>( FOdysseyTelemetry::Get().GetProvider().Pin() );
        if( !Provider )
            return;

        Provider->SetShouldRecordEventFunc( [this]( const IAnalyticsProviderET& iProvider, const FString& iEventName )
                                            {
                                                EventNames.Add( iEventName );
                                                return false;
                                            } );

        // A provider without server acts as a null provider and never calls the function
        static const FString ProbeEventName = TEXT( "OdysseyTelemetryTests.Probe" );
        Provider->ShouldRecordEvent( ProbeEventName );
        bIsCapturing = EventNames.Remove( ProbeEventName ) > 0;
    }

public:
    /**
     * Check if the events can be observed.
     *
     * Return
     * True if the telemetry provider exists and calls the capture function.
     */
    bool IsCapturing() const
    {
        return bIsCapturing;
    }

    /**
     * Count the captured events with a name.
     *
     * Return
     * The number of events recorded with this name since the capture started.
     */
    int32 Count( const FString& iEventName ) const
    {
        int32 Result = 0;
        for( const FString& EventName : EventNames )
        {
            if( EventName == iEventName )
                Result++;
        }

        return Result;
    }

private:
    TSharedPtr<IAnalyticsProviderET> Provider;
    TArray<FString> EventNames;
    bool bIsCapturing = false;
};

/** Track the creation of a class while in scope, and restore the previous state after. */
class FScopedTrackedAssetClass : FNoncopyable
{
public:
    ~FScopedTrackedAssetClass()
    {
        if( !bWasTracked )
            FOdysseyTelemetryModule::Get().UnregisterAssetClassToTrackForCreation( Class );
    }

    explicit FScopedTrackedAssetClass( UClass* iClass )
        : Class( iClass )
    {
        FOdysseyTelemetryModule& TelemetryModule = FOdysseyTelemetryModule::Get();
        bWasTracked = TelemetryModule.IsAssetClassToTrackForCreation( Class );
        if( !bWasTracked )
            TelemetryModule.RegisterAssetClassToTrackForCreation( Class );
    }

private:
    UClass* Class = nullptr;
    bool bWasTracked = false;
};

/**
 * Create a public standalone asset in a new package under /Temp, without notifying the AssetRegistry.
 *
 * Return
 * The new asset.
 */
template<typename TAssetClass>
static TAssetClass*
NewTestAsset( const TCHAR* iName )
{
    const FString PackageName = FString::Printf( TEXT( "/Temp/OdysseyTelemetryTests/%s_%s" ), iName, *FGuid::NewGuid().ToString() );
    UPackage* Package = CreatePackage( *PackageName );

    return NewObject<TAssetClass>( Package, iName, RF_Public | RF_Standalone );
}

/** Remove a test asset from the AssetRegistry and let it be garbage collected. */
static void
DestroyTestAsset( UObject* iAsset )
{
    if( !iAsset )
        return;

    FAssetRegistryModule::AssetDeleted( iAsset );

    UPackage* Package = iAsset->GetPackage();
    iAsset->ClearFlags( RF_Public | RF_Standalone );
    iAsset->MarkAsGarbage();
    Package->MarkAsGarbage();
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FOdysseyTelemetryAssetCreationInMemoryTest, "Odyssey.Telemetry.AssetCreation.InMemoryCreationOfTrackedClassIsRecordedOnce", TestFlags )

bool
FOdysseyTelemetryAssetCreationInMemoryTest::RunTest( const FString& Parameters )
{
    FScopedTrackedAssetClass TrackedClass( UCurveFloat::StaticClass() );
    FScopedTelemetryEventCapture Capture;
    if( !Capture.IsCapturing() )
    {
        AddWarning( TEXT( "SKIPPED: the telemetry provider is not available or acts as a null provider (telemetry disabled, or not an editor run): events cannot be observed" ) );
        return true;
    }

    UCurveFloat* Asset = NewTestAsset<UCurveFloat>( TEXT( "TrackedCurve" ) );

    // Same notification as IAssetTools::CreateAsset(), DuplicateAsset() and imports
    FAssetRegistryModule::AssetCreated( Asset );

    TestEqual( TEXT( "An in-memory creation of a tracked class records exactly one AssetCreation event" ), Capture.Count( FAssetAdded_TelemetryFields::KeyName ), 1 );

    DestroyTestAsset( Asset );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FOdysseyTelemetryAssetCreationDiskDiscoveryTest, "Odyssey.Telemetry.AssetCreation.DiskDiscoveryOfTrackedClassIsIgnored", TestFlags )

bool
FOdysseyTelemetryAssetCreationDiskDiscoveryTest::RunTest( const FString& Parameters )
{
    FScopedTrackedAssetClass TrackedClass( UCurveFloat::StaticClass() );
    FScopedTelemetryEventCapture Capture;
    if( !Capture.IsCapturing() )
    {
        AddWarning( TEXT( "SKIPPED: the telemetry provider is not available or acts as a null provider (telemetry disabled, or not an editor run): events cannot be observed" ) );
        return true;
    }

    UCurveFloat* Asset = NewTestAsset<UCurveFloat>( TEXT( "DiscoveredCurve" ) );

    // An asset found on disk after the initial scan (source control sync, file copy, late mounted content, ...) only broadcasts OnAssetAdded()
    IAssetRegistry::GetChecked().OnAssetAdded().Broadcast( FAssetData( Asset ) );

    TestEqual( TEXT( "An asset discovered by the AssetRegistry records no AssetCreation event" ), Capture.Count( FAssetAdded_TelemetryFields::KeyName ), 0 );

    DestroyTestAsset( Asset );

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FOdysseyTelemetryAssetCreationUntrackedClassTest, "Odyssey.Telemetry.AssetCreation.InMemoryCreationOfUntrackedClassIsIgnored", TestFlags )

bool
FOdysseyTelemetryAssetCreationUntrackedClassTest::RunTest( const FString& Parameters )
{
    if( FOdysseyTelemetryModule::Get().IsAssetClassToTrackForCreation( UCurveVector::StaticClass() ) )
    {
        AddWarning( TEXT( "SKIPPED: UCurveVector is tracked by another module: the untracked case cannot be tested with it" ) );
        return true;
    }

    FScopedTelemetryEventCapture Capture;
    if( !Capture.IsCapturing() )
    {
        AddWarning( TEXT( "SKIPPED: the telemetry provider is not available or acts as a null provider (telemetry disabled, or not an editor run): events cannot be observed" ) );
        return true;
    }

    UCurveVector* Asset = NewTestAsset<UCurveVector>( TEXT( "UntrackedCurve" ) );

    FAssetRegistryModule::AssetCreated( Asset );

    TestEqual( TEXT( "An in-memory creation of an untracked class records no AssetCreation event" ), Capture.Count( FAssetAdded_TelemetryFields::KeyName ), 0 );

    DestroyTestAsset( Asset );

    return true;
}

} // namespace Tests
} // namespace Telemetry
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
