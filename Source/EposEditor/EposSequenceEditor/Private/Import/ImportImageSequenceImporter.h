// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include "Import/ImportImageSequenceSettings.h"
#include "Import/ImportImageSequenceStruct.h"

//---

class UBoardSequence;

class FImportImageSequenceImporter
{
public:
    FImportImageSequenceImporter( const FImportImageSequenceOptions& iOptions, FString& oErrorMessage );

    const FImportImageSequenceStruct& GetImageSequenceStruct() const;

private:
    void Build( const FPatternKeywordLists& iPatternKeywordLists, FString& oErrorMessage );

private:
    FString mImageSequencePath;
    FString mImageSequenceFilePattern;
    TOptional<int32> mDurationOverride;

    FImportImageSequenceStruct    mImageSequenceStruct;

public:
    /** Access of the automation tests to the non-public members, defined in Private/Tests/Access. */
    class FTest;
};
