// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "Layout/Margin.h"
#include "Sections/ThumbnailSection.h"

#include "KeyThumbnail/TrackEditorKeyThumbnail.h"

class AActor;
class FMenuBuilder;
class FSequencerSectionPainter;
class FTrackEditorThumbnailPool;

/**
 * KeyThumbnail section, which paints and ticks the appropriate section.
   This class will duplicate the whole 3 functions (Tick/BuildSectionContextMenu/OnPaintSection) to be able to use its own KeyThumbnailCache
 */
class FKeyThumbnailSection
    : public FViewportThumbnailSection
{
public:
    /** Create and initialize a new instance. */
    FKeyThumbnailSection( TSharedPtr<ISequencer> InSequencer, TSharedPtr<FTrackEditorThumbnailPool> InThumbnailPool, UMovieSceneSection& InSection );

    /** Virtual destructor. */
    virtual ~FKeyThumbnailSection();

protected:
    /** Called to force a redraw of this section's thumbnails */
    void RedrawThumbnails();

public:
    // ISequencerSection interface
    virtual void Tick( const FGeometry& AllottedGeometry, const FGeometry& ClippedGeometry, const double InCurrentTime, const float InDeltaTime ) override;
    virtual void BuildSectionContextMenu( FMenuBuilder& MenuBuilder, const FGuid& ObjectBinding ) override;
    virtual int32 OnPaintSection( FSequencerSectionPainter& InPainter ) const override;

    virtual void BuildKeys();
    virtual void BuildThumbnailKeys() = 0;
    virtual TArray<double> GetThumbnailKeys() const = 0;

private:
    virtual void RebuildKeys( EMovieSceneDataChangeType iType );

    FDelegateHandle mRebuildKeysDelegateHandle;

protected:

    /** A list of all key thumbnails this section has.
        This list replace the original one inside FThumbnailSection
    */
    FTrackEditorKeyThumbnailCache KeyThumbnailCache;

public:
    /** Access of the automation tests to the non-public members, defined in Private/Tests/Access. */
    class FTest;
};
