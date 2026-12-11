// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyAnimationCellImageStagger.h"

#include "Misc/TransactionObjectEvent.h"

#include "OdysseyAnimationRenderContext.h"
#include "OdysseyLayer.h"
#include "OdysseyAnimationCellImageStaggerImport.h"
#include "OdysseyRenderContext.h"

void
UOdysseyAnimationCellImageStagger::OldSerialize(FArchive& Ar)
{
    Super::OldSerialize(Ar);
    if( Ar.IsLoading() )
    {
        if (!FOdysseyAnimationCellImageStaggerImport::Read( this, Ar ))
        {
            checkf(false, TEXT("Error while loading Stagger Cell"));
        }
    }
}

UOdysseyAnimationCell*
UOdysseyAnimationCellImageStagger::GetReferenceCellAtFrame(int Frame, bool Recursive) const
{
    int staggerFrame = GetReferenceFrameAtFrame(Frame);
    UOdysseyAnimationCell* referenceCell = Cast<UOdysseyAnimationCell>(GetLayer()->GetCellAtFrame(staggerFrame));
    if (!referenceCell)
        return nullptr;

    int frame = staggerFrame - referenceCell->GetFrameRange().GetLowerBoundValue();

    while(referenceCell->IsA<UOdysseyAnimationCellImageStagger>())
    {
        UOdysseyAnimationCellImageStagger* referenceStaggerCell = Cast<UOdysseyAnimationCellImageStagger>(referenceCell);
        staggerFrame = referenceStaggerCell->GetReferenceFrameAtFrame(frame);
        referenceCell = Cast<UOdysseyAnimationCell>(GetLayer()->GetCellAtFrame(staggerFrame));
        if (!referenceCell)
            return nullptr;

        frame = staggerFrame - referenceCell->GetFrameRange().GetLowerBoundValue();
    }
    return referenceCell;
}

int
UOdysseyAnimationCellImageStagger::GetReferenceFrameAtFrame(int iFrameIndex) const
{
    FInt32Range frameRange = GetFrameRange();
    if (frameRange.IsEmpty())
        return INDEX_NONE;

    int cellStartFrame = frameRange.GetLowerBoundValue();
    int frame = INDEX_NONE;
    switch(Behaviour)
    {
        case EOdysseyAnimationCellImageStaggerBehaviour::Loop:
        {
            int layerStartFrame = GetLayer()->GetFrameRange().GetLowerBoundValue();
            int startFrame = Reach <= 0 ? layerStartFrame : FMath::Max(layerStartFrame, int(cellStartFrame - Reach));
            if (cellStartFrame - startFrame <= 0)
                return INDEX_NONE;

            int offset = iFrameIndex % (cellStartFrame - startFrame);
            frame = startFrame + offset;
        }
        break;

        case EOdysseyAnimationCellImageStaggerBehaviour::PingPong:
        {
            int layerStartFrame = GetLayer()->GetFrameRange().GetLowerBoundValue();
            int startFrame = Reach <= 0 ? layerStartFrame : FMath::Max(layerStartFrame, int(cellStartFrame - Reach));

            if (cellStartFrame - startFrame <= 0)
                return INDEX_NONE;

            //If there is only one frame before the stagger cell,
            //we return that one frame because PingPong needs at least 2 frames to work properly
            if (cellStartFrame - startFrame == 1)
                return startFrame;

            int offset = (iFrameIndex % (cellStartFrame - startFrame - 1));
            int forwardFrame = startFrame + offset + 1;
            int backwardFrame = cellStartFrame - offset - 2;

            int direction = (iFrameIndex / (cellStartFrame - startFrame - 1)) % 2;
            frame = direction == 0 ? backwardFrame : forwardFrame;
        }
        break;

        case EOdysseyAnimationCellImageStaggerBehaviour::Random:
        {
            if( iFrameIndex >= 0 ) // for some reasons sometimes iFrameIndex is < 0
            {
                int layerStartFrame = GetLayer()->GetFrameRange().GetLowerBoundValue();
                int realReach = ( Reach <= 0 ) ? ( cellStartFrame - layerStartFrame ) : Reach;

                if( realReach )
                {
                    // this will update the array of random intergers only if the exposure changes or
                    // the reach changes
                    UpdateRandomIntegers( realReach );

                    int startFrame = FMath::Max(layerStartFrame, int(cellStartFrame - realReach));

                    if (cellStartFrame - startFrame <= 0)
                        return INDEX_NONE;

                    frame = startFrame + RandomIntegers[iFrameIndex];

                    // I don't know why but in some cases (drag), the frameRange changes with weird values,
                    // giving unwanted results that makes frame >= cellStartFrame, which should not be possible.
                    // it seems it's an update issue or something.
                    if( frame >= cellStartFrame )
                        return INDEX_NONE;
                }
            }
        }
        break;

        default:
            break;;
    }

    if (!GetLayer()->HasCellAtFrame(frame))
        return INDEX_NONE;

    return frame;
}

EOdysseyAnimationCellImageStaggerBehaviour
UOdysseyAnimationCellImageStagger::GetBehaviour() const
{
    return Behaviour;
}

int
UOdysseyAnimationCellImageStagger::GetReach() const
{
    return Reach;
}

void
UOdysseyAnimationCellImageStagger::SetBehaviour(EOdysseyAnimationCellImageStaggerBehaviour Value)
{
    Modify();
    Behaviour = Value;
    RenderingChanged(EOdysseyRenderingChangeType::Composition);
}

void
UOdysseyAnimationCellImageStagger::SetReach(int Value, bool IsInteractive)
{
    Modify();
    Reach = Value;
    EOdysseyRenderingChangeFlags ChangeFlags = EOdysseyRenderingChangeFlags::None;
    if (IsInteractive)
    {
        ChangeFlags = EOdysseyRenderingChangeFlags::Interactive;
    }
    RenderingChanged(EOdysseyRenderingChangeType::Composition, ChangeFlags);
}

void
UOdysseyAnimationCellImageStagger::PostTransacted(const FTransactionObjectEvent& iTransactionEvent)
{
    Super::PostTransacted(iTransactionEvent);

    if (iTransactionEvent.GetEventType() != ETransactionObjectEventType::UndoRedo)
    {
        return;
    }

    // Behaviour and Reach decide the replicated frames.
    const TConstArrayView<FName> changedPropertyNames = iTransactionEvent.GetChangedProperties();
    if (changedPropertyNames.Contains(GET_MEMBER_NAME_CHECKED(UOdysseyAnimationCellImageStagger, Behaviour))
        || changedPropertyNames.Contains(GET_MEMBER_NAME_CHECKED(UOdysseyAnimationCellImageStagger, Reach)))
    {
        RenderingChanged(EOdysseyRenderingChangeType::Composition);
    }
}

TArray<FOdysseyRenderingCompositionEntry>
UOdysseyAnimationCellImageStagger::GetRenderingComposition(uint64 iRenderType, int iFrameIndex) const
{
    TArray<FOdysseyRenderingCompositionEntry> idComposition = { GetRenderingCompositionEntry() };

    int staggerFrame = GetReferenceFrameAtFrame(iFrameIndex);
    if (staggerFrame == INDEX_NONE)
        return idComposition;

    UOdysseyAnimationCell* cell = Cast<UOdysseyAnimationCell>(GetLayer()->GetCellAtFrame(staggerFrame));
    if (!cell)
        return idComposition;

    int cellFrame = staggerFrame - cell->GetFrameRange().GetLowerBoundValue();
    idComposition.Append(cell->GetRenderingComposition(EOdysseyRenderingType::Render, cellFrame));

    return idComposition;
}

FIntRect
UOdysseyAnimationCellImageStagger::GetDefaultRenderRect() const
{
    return GetLayer()->GetDefaultRenderRect();
}

void
UOdysseyAnimationCellImageStagger::UpdateRandomIntegers( int iLimitValue ) const
{
    if( ( RandomIntegers.Num() != Exposure ) || ( RandomLimitValue != iLimitValue ) )
    {
        int randomRelativeIndex = 0, previousRandomRelativeIndex = randomRelativeIndex;

        RandomIntegers.Empty();
        RandomIntegers.Reserve( Exposure );

        for( int i = 0; i < Exposure; i++ )
        {
            srand( Seed + i );

            // we make predefined random indexes to ensure they always vary.
            // it would not be guaranteed if you just used rand() % x because then we can
            // end up with many similar return values for small values of x
            do
            {
                randomRelativeIndex = rand() % iLimitValue;
            } while( randomRelativeIndex == previousRandomRelativeIndex && iLimitValue != 1 ); // Also check the iLimitValue, otherwise if it is equal to 1, there is an infinite loop (as "%1" always returns 0)

            RandomIntegers.Push( randomRelativeIndex );

            previousRandomRelativeIndex = randomRelativeIndex;
        }

        RandomLimitValue = iLimitValue;
    }
}

UOdysseyAnimationCell*
UOdysseyAnimationCellImageStagger::Break(int Frame, bool bClear)
{
    if (Frame <= 0 || Frame >= Exposure)
        return nullptr;

    UOdysseyAnimationCell* cell = GetReferenceCellAtFrame(Frame);
    if (!cell)
        return nullptr;

    Modify();
    UOdysseyAnimationCell* newCell = nullptr;
    if (bClear)
    {
        newCell = GetLayer()->AddCell(cell->GetClass(), IndexInLayer + 1);
    }
    else
    {
        newCell = GetLayer()->CopyCell(cell, IndexInLayer + 1);
    }
    newCell->SetExposure(GetExposure() - Frame);
    SetExposure(Frame);

    return newCell;
}

bool
UOdysseyAnimationCellImageStagger::BuildRenderPipelineInternal(
    IOdysseyTextureRenderingAbility::FRenderFunction& oRenderFunction,
    const TArray<const IOdysseyTextureRenderingAbility*>& iParents, const FOdysseyRenderContext* RenderContext
) const
{
    const FOdysseyAnimationRenderContext* AnimationContext = RenderContext ? RenderContext->GetExtension<FOdysseyAnimationRenderContext>() : nullptr;
    const int32 GlobalFrame = AnimationContext ? AnimationContext->Frame.Get(FFrameNumber(0)).Value : GetFrameRange().GetLowerBoundValue();
    const int32 LocalFrame = GlobalFrame - GetFrameRange().GetLowerBoundValue();
    int staggerFrame = GetReferenceFrameAtFrame(LocalFrame);
    if ( staggerFrame == INDEX_NONE )
        return false;

    UOdysseyAnimationCell* cell = Cast<UOdysseyAnimationCell>(GetLayer()->GetCellAtFrame(staggerFrame));
    if ( !cell )
        return false;

    FOdysseyRenderContext ReferencedCellContext = RenderContext ? *RenderContext : FOdysseyRenderContext();
    ReferencedCellContext.FindOrAddExtension<FOdysseyAnimationRenderContext>().Frame = FFrameNumber(staggerFrame);
    return cell->BuildRenderPipeline(oRenderFunction, iParents, &ReferencedCellContext);
}

EOdysseyColorConversion
UOdysseyAnimationCellImageStagger::GetContentColorConversion(const FOdysseyRenderContext* RenderContext) const
{
    return EOdysseyColorConversion::None;
}
