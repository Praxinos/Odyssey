// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Editor/EditorEngine.h"
#include "Editor/TransBuffer.h"
#include "UObject/ObjectPtr.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"

/** Fixtures shared by the automation tests of the OdysseyPaletteEditor module. */
namespace Odyssey::PaletteEditorTests
{
/** Gives a test its own undo history by making the editor record into a private transaction buffer while this object lives. Needs GEditor. */
class FScopedTestTransactionBuffer
{
public:
    /** Installs a new private buffer as the editor transaction buffer. */
    FScopedTestTransactionBuffer()
        : TestBuffer(CreateTransBuffer())
        , OriginalBuffer(GEditor->Trans.Get())
        , Guard(GEditor->Trans, TestBuffer.Get())
    {
    }

    UE_NONCOPYABLE(FScopedTestTransactionBuffer);

private:
    /** Creates an initialized transaction buffer in the transient package. */
    [[nodiscard]] static UTransBuffer* CreateTransBuffer()
    {
        UPackage* const TransientPackage = GetTransientPackage();
        UTransBuffer* Buffer = NewObject<UTransBuffer>(TransientPackage);
        Buffer->Initialize(1024 * 1024);
        return Buffer;
    }

private:
    /** The buffer the editor records into during the test. */
    TStrongObjectPtr<UTransactor> TestBuffer;
    /** Keeps the buffer of the user alive while the editor does not reference it. */
    TStrongObjectPtr<UTransactor> OriginalBuffer;
    /** Points GEditor->Trans at TestBuffer; its destruction restores OriginalBuffer. */
    TGuardValue<TObjectPtr<UTransactor>> Guard;
};
}

#endif
