// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Layout/Margin.h"
#include "Types/SlateEnums.h"

#include "Import/SImportPanelTileView.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of SImportPanelTileView.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class SImportPanelTileView::FTest
{
public:
    /** Call the private SImportPanelTileView::GetTooltipText of the given tile. */
    static FText
    GetTooltipText( const SImportPanelTileView& Tile )
    {
        return Tile.GetTooltipText();
    }

    /** Call the private SImportPanelTileView::GetDurationText of the given tile. */
    static FText
    GetDurationText( const SImportPanelTileView& Tile )
    {
        return Tile.GetDurationText();
    }

    /** Call the private SImportPanelTileView::OnDurationTextCommitted of the given tile. */
    static void
    OnDurationTextCommitted( SImportPanelTileView& Tile, const FText& Text, ETextCommit::Type CommitType )
    {
        Tile.OnDurationTextCommitted( Text, CommitType );
    }

    /** Call the private SImportPanelTileView::OnDurationTextVerify of the given tile. */
    static bool
    OnDurationTextVerify( SImportPanelTileView& Tile, const FText& Text, FText& OutError )
    {
        return Tile.OnDurationTextVerify( Text, OutError );
    }

    /** Call the private SImportPanelTileView::IsBoardEven of the given tile. */
    static bool
    IsBoardEven( const SImportPanelTileView& Tile )
    {
        return Tile.IsBoardEven();
    }

    /** Call the private SImportPanelTileView::IsShotEven of the given tile. */
    static bool
    IsShotEven( const SImportPanelTileView& Tile )
    {
        return Tile.IsShotEven();
    }

    /** Call the private SImportPanelTileView::GetBoardPadding of the given tile. */
    static FMargin
    GetBoardPadding( const SImportPanelTileView& Tile )
    {
        return Tile.GetBoardPadding();
    }

    /** Call the private SImportPanelTileView::GetShotPadding of the given tile. */
    static FMargin
    GetShotPadding( const SImportPanelTileView& Tile )
    {
        return Tile.GetShotPadding();
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
